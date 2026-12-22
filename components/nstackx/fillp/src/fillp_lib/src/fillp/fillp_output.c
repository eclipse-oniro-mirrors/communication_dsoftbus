/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "fillp_output.h"
#include "opt.h"
#include "skiplist.h"
#include "log.h"
#include "fillp_buf_item.h"
#include "fillp.h"
#include "spunge_core.h"
#include "fillp_common.h"
#include "check_gso_support.h"

#ifdef __cplusplus
extern "C" {
#endif

static void FillpMoveRedundantItemToUnrecvList(struct FillpPcb *pcb)
{
    struct FillpPcbItem *item;
    struct FillpSendPcb *sendPcb = &pcb->send;
    item = (struct FillpPcbItem *)SkipListPopValue(&sendPcb->redunList);
    while (item != FILLP_NULL_PTR) {
        if (SkipListInsert(&sendPcb->unrecvList, item, &item->skipListNode, FILLP_TRUE) != ERR_OK) {
            FILLP_LOGERR("fillp_sock_id:%d Can't move redundant item <%u,%u> to unrecvList",
                FILLP_GET_SOCKET(pcb)->index, item->seqNum, item->dataLen);
            sendPcb->unrecvRedunListBytes -= item->dataLen;
            FillpFreeBufItem(item);
            (void)SYS_ARCH_ATOMIC_INC(&(FILLP_GET_SOCKET(pcb)->sendEventCount), 1);
#ifdef SOCK_SEND_SEM
            (void)SYS_ARCH_SEM_POST(&pcb->send.send_sem);
#endif /* SOCK_SEND_SEM */
            break;
        }
        item = (struct FillpPcbItem *)SkipListPopValue(&sendPcb->redunList);
    }
}

static FILLP_BOOL FillpSendItemComputeThreadCost(FILLP_CONST struct FillpPcb *pcb,
    FILLP_CONST struct FillpPcbItem *item)
{
    if (!FillpSemiReliEnabled(&pcb->send.semiReli) || item->frame == FILLP_NULL_PTR) {
        return UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT_FOR_CAL_COST);
    }

    return UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT);
}

static inline void FillpPrintItemInfo(FILLP_CONST struct FillpPcbItem *item)
{
    if (item->frame == FILLP_NULL_PTR || item->frame->info.frameType != VIDEO_I) {
        FILLP_LOGDTL("cost between thread: first seq:%u, last seq:%u, cost:%lld, size:%u, ptsToSend:%ld",
            item->seqNum, (item->seqNum + item->appSendSize - item->dataLen),
            (SYS_ARCH_GET_CUR_TIME_LONGLONG() - (FILLP_LLONG)item->appSendTimestamp), item->appSendSize,
            (item->frame != FILLP_NULL_PTR) ? item->frame->info.timestamp : 0);
        return;
    }
    FILLP_LOGINF("cost between thread: first seq:%u, last seq:%u, cost:%lld, size:%u, ptsToSend:%ld",
        item->seqNum, (item->seqNum + item->appSendSize - item->dataLen),
        (SYS_ARCH_GET_CUR_TIME_LONGLONG() - (FILLP_LLONG)item->appSendTimestamp), item->appSendSize,
        item->frame->info.timestamp);
}

IGNORE_OVERFLOW static struct FillpPcbItem *FillpGetSendItem(struct FillpSendPcb *sendPcb, struct FillpPcb *pcb)
{
    struct FillpPcbItem *item = (struct FillpPcbItem *)SkipListPopValue(&sendPcb->unrecvList);
    if (item != FILLP_NULL_PTR) {
        return item;
    }
    struct HlistNode *unsendNode = HLIST_FIRST(&sendPcb->unSendList);
    if (unsendNode == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }
    item = FillpPcbUnsendNodeEntry(unsendNode);
    if ((!sendPcb->differTransmit && FillpFrameCanSend(pcb, item)) ||
        FillpFcDifferTransmitCanSend(pcb, item)) {
        if (!sendPcb->differTransmit) {
            FillpFrameUpdateSendingFrame(pcb, item);
        }
        HlistDelete(&sendPcb->unSendList, unsendNode);
        if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START) ||
            UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAYER_FIRST_FRAG_START)) {
            FillpFrameSendingEvent(pcb, item);
        }
        FillpFrameIncSendingCnt(&pcb->frameHandle, item);
        FillpFrameDelItem(&pcb->frameHandle, item);
    } else {
        item = FILLP_NULL_PTR;
    }
    if (item == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }
    sendPcb->seqNum = sendPcb->seqNum + (FILLP_UINT32)item->dataLen;
    item->seqNum = pcb->send.seqNum;
    item->sendCount = 0;
    item->infCount = 0;
    item->resendTrigger = 0;
    item->redunCount = 0;
    item->rand = 0;
    item->redunState = FILLP_ITEM_NO_REDUN;

    if (FillpSendItemComputeThreadCost(pcb, item)) {
        FillpPrintItemInfo(item);
        FillpPrintFrameInfo(item->frame, FILLP_FALSE);
    } else if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAST_PKT_FOR_CAL_COST)) {
        FILLP_LOGINF("send expand: last seq:%u, cost:%lld, size:%u", item->seqNum,
            (SYS_ARCH_GET_CUR_TIME_LONGLONG() - (FILLP_LLONG)item->appSendTimestamp), item->appSendSize);
    }
    return item;
}

static FILLP_BOOL FillpIsAskMoreBuf(struct FillpSendPcb *sendPcb, struct FillpPcb *pcb)
{
    if (sendPcb->unackList.count < (FILLP_UINT32)DYMP_GET_CUR_SIZE(sendPcb->itemPool)) {
        return FILLP_FALSE;
    }
    int askMoreRet = FillpAskMoreBufItem(sendPcb->itemPool, FILLP_DYMM_INCREASE_STEP_SEND, FILLP_TRUE);
    if (askMoreRet <= 0) {
        return FILLP_FALSE;
    }
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
#ifdef SOCK_SEND_SEM
    for (int inx = 0; inx < askMoreRet; inx++) {
        (void)SYS_ARCH_SEM_POST(&sendPcb->send_sem);
    }
#endif /* SOCK_SEND_SEM */
    (void)SYS_ARCH_ATOMIC_INC(&sock->sendEventCount, askMoreRet);
    sendPcb->curItemCount = (FILLP_UINT32)DYMP_GET_CUR_SIZE(sendPcb->itemPool);
    FILLP_LOGDBG("Ask more buffer for send success, fillp_sock_id:%d", sock->index);
    return FILLP_TRUE;
}

static void FillpDoneSendAllData(struct FillpSendPcb *sendPcb, struct FillpPcb *pcb,
    FILLP_UINT32 sentBytes, FILLP_UINT32 sendPktNum)
{
    /* Done sending all data */
    if (sendPcb->preItem != FILLP_NULL_PTR) {
        struct FillpPcbItem *item = (struct FillpPcbItem *)sendPcb->preItem;
        UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_APP_LIMITED);
        FILLP_LOGDBG("fillp_sock_id:%d, appLimited triggle, pktNum:%u, seqNum:%u, sc:%u, "
            "unSendList:%u, unackList:%u, unrecvList:%u, redunList:%u, itemWaitTokenLists:%u, "
            "curItemCount:%u",
            FILLP_GET_SOCKET(pcb)->index, item->pktNum, item->seqNum, item->sendCount,
            pcb->send.unSendList.size, pcb->send.unackList.count, pcb->send.unrecvList.nodeNum,
            pcb->send.redunList.nodeNum, pcb->send.itemWaitTokenLists.nodeNum,
            pcb->send.curItemCount);
    }
    sendPcb->appLimited = FILLP_TRUE;

    FILLP_LOGDBG("fillp_sock_id:%d NO_ENOUGH_DATA, expected_send:%u, actual_send:%u, set to appLimited",
        FILLP_GET_SOCKET(pcb)->index, sendPktNum, (sentBytes / (FILLP_UINT32)pcb->pktSize));
    sendPcb->flowControl.lastCycleNoEnoughData = FILLP_TRUE;
    sendPcb->flowControl.remainBytes = FILLP_NULL;
    sendPcb->flowControl.sendOneNoData = FILLP_TRUE;
#ifdef FILLP_SUPPORT_MP
    if ((pcb->mpPcb != FILLP_NULL_PTR) && (pcb->mpPcb->enable == FILLP_TRUE)) {
        pcb->sendMpFunc(FILLP_NULL_PTR, FILLP_NULL_PTR, 0, pcb);
        return;
    }
#endif

#ifdef FILLP_SUPPORT_GSO
    if (g_gsoSupport == FILLP_TRUE && pcb->sendmsgEio == FILLP_FALSE) {
        pcb->sendmsgFunc(FILLP_NULL_PTR, FILLP_NULL_PTR, 0, pcb);
    }
#endif
}

static FILLP_UINT32 FillpBeforeSendItem(struct FillpPcbItem *item, struct FillpPcb *pcb,
    FILLP_UINT32 sentBytes, FILLP_UINT32 totalBytes)
{
    struct FillpSendPcb *sendPcb = &pcb->send;
    if (item->sendCount > 0) { /* resend item */
        sendPcb->unrecvRedunListBytes -= item->dataLen;
    }
    /*
    * 1) no matter the number of need_send_count, we just add one time for send_cycle
    * 2) we should always add one time to the send_cycle even if it send fail
    * for flowControl, we must care the real_send_bytes
    * so we should add all the packets be sent into the packIntervalSendPkt
    */
    sentBytes = (sentBytes + (FILLP_UINT32)item->dataLen);
    if (sendPcb->appLimited) {
        UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_APP_LIMITED);
    } else {
        UTILS_FLAGS_CLEAN(item->flags, FILLP_ITEM_FLAGS_APP_LIMITED);
    }
    sendPcb->appLimited = FILLP_FALSE;
    if ((sentBytes >= totalBytes) || (item->resendTrigger == FILLP_ITEM_RESEND_TRIGGER_HNACK) ||
        UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAST_PKT)) {
        pcb->isLast = FILLP_TRUE;
    } else {
        pcb->isLast = FILLP_FALSE;
    }
    return sentBytes;
}

static FILLP_BOOL FillpInsertRedun(struct FillpPcbItem *item, struct FillpSendPcb *sendPcb, struct FillpPcb *pcb)
{
    item->rand--;
    if (SkipListInsert(&sendPcb->redunList, (void *)item, &item->skipListNode, FILLP_TRUE) == ERR_OK) {
        return FILLP_TRUE;
    }
    FILLP_LOGERR("fillp_sock_id:%d Can't add redundant item <%u,%u> to redunList",
        FILLP_GET_SOCKET(pcb)->index, item->seqNum, item->dataLen);
    sendPcb->unrecvRedunListBytes -= item->dataLen;
    FillpFreeBufItem(item);

    (void)SYS_ARCH_ATOMIC_INC(&(FILLP_GET_SOCKET(pcb)->sendEventCount), 1);
#ifdef SOCK_SEND_SEM
    (void)SYS_ARCH_SEM_POST(&pcb->send.send_sem);
#endif /* SOCK_SEND_SEM */

    return FILLP_FALSE;
}

FILLP_UINT32 FillpSendOne(struct FillpPcb *pcb, FILLP_UINT32 totalBytes, FILLP_UINT32 sendPktNum)
{
    FILLP_INT ret;
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    struct FillpSendPcb *sendPcb = &pcb->send;
    FILLP_UINT32 sentBytes = FILLP_NULL;

    FillpMoveRedundantItemToUnrecvList(pcb);
    /* We don't ack all the data in unSendPCB when received ack, because that may costs big time
     * and make the send period not sending enough data out
     *
     * So here we ack the unackList every beginning of send
     *
     * Don't need to ack in when send buffer is less than FILLP_MAXIMAL_ACK_NUM_LIMITATION,
     * because the items could be fully acked in recv pack
     */
    if (pcb->mpSendSize > FILLP_MAXIMAL_ACK_NUM_LIMITATION) {
        FillpAckSendPcb(pcb, (FILLP_INT)UTILS_MAX(sendPktNum << 1, FILLP_SEND_ONE_ACK_NUM));
    }

    while (sentBytes <= totalBytes) {
        item = FillpGetSendItem(sendPcb, pcb);
        if (item == FILLP_NULL_PTR) {
            if (FillpIsAskMoreBuf(sendPcb, pcb) == FILLP_TRUE) {
                continue;
            }
            FillpDoneSendAllData(sendPcb, pcb, sentBytes, sendPktNum);
            return sentBytes;
        }
        sendPcb->flowControl.sendOneNoData = FILLP_FALSE;
        if (item->rand == 0) {
            sentBytes = FillpBeforeSendItem(item, pcb, sentBytes, totalBytes);
            ret = SpungeItemRouteByToken(item, pcb);
            if (ret != ERR_OK) {
                break;
            }
#ifdef FILLP_POWER_SAVE
            FillpEnableRtoTimer(pcb);
#endif
        } else {
            if (FillpInsertRedun(item, sendPcb, pcb) == FILLP_FALSE) {
                break;
            }
        }
    }
    return sentBytes;
}

static FILLP_UINT16 FillpBuildTimestamp(FILLP_CHAR *dataOptionPtr)
{
    FillpErrorType err;
    FillpDataOption *dataOption = FILLP_NULL_PTR;

    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    curTime = (FILLP_LLONG)FILLP_HTONLL((FILLP_ULLONG)curTime);
    dataOption = (FillpDataOption *)dataOptionPtr;
    dataOption->type = FILLP_OPT_TIMESTAMP;
    dataOption->len = FILLP_OPT_TIMESTAMP_LEN;
    err = memcpy_s(&(dataOption->value[0]), sizeof(FILLP_LLONG), &curTime, sizeof(FILLP_LLONG));
    if (err != EOK) {
        FILLP_LOGERR("fillp_build_pkt_data_options memcpy_s failed:%d", err);
    }

    return (FILLP_UINT16)(FILLP_DATA_OPT_HLEN + FILLP_OPT_TIMESTAMP_LEN);
}

static void FillpBuildPktDataOptions(FILLP_CONST struct FillpPcb *pcb,
    struct FillpPcbItem *item, FILLP_CHAR *dataOptionAddr)
{
    FILLP_UINT16 offset = 0;
    FILLP_CHAR *option = dataOptionAddr + FILLP_DATA_OFFSET_LEN;

    if (UTILS_FLAGS_CHECK(item->dataOptFlag, FILLP_OPT_FLAG_TIMESTAMP)) {
        offset += FillpBuildTimestamp(option);
    }

    if (UTILS_FLAGS_CHECK(item->dataOptFlag, FILLP_OPT_FLAG_FRAME_INFO)) {
        offset += FillpFrameBuildOption(item, (FILLP_UINT8 *)&option[offset]);
#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
        if (UTILS_FLAGS_CHECK(item->dataOptFlag, FILLP_OPT_FLAG_FRAME_TX_REAL_TIME)) {
            offset += FillpFrameBuildRealTimeOption(item, (FILLP_UINT8 *)&option[offset]);
        }
#endif
    }

#ifdef FILLP_SUPPORT_MP
    if (UTILS_FLAGS_CHECK(item->dataOptFlag, FILLP_OPT_FLAG_MP)) {
        offset += FillpMpBuildOption(pcb, (FILLP_UINT8 *)&option[offset]);
    }
#endif

    *(FILLP_UINT16 *)(dataOptionAddr) = FILLP_HTONS(offset);
    FILLP_UNUSED_PARA(pcb);
}

static FILLP_BOOL FillpBuildDataPktCheckLastFlag(FILLP_CONST struct FillpPcb *pcb,
    FILLP_CONST struct FillpPcbItem *item)
{
    FILLP_CONST struct FrameInfo *frameInfo = FILLP_NULL_PTR;
    if (!FillpSemiReliEnabled(&pcb->send.semiReli) || (item->frame == FILLP_NULL_PTR)) {
        return UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAST_PKT_FOR_CAL_COST);
    }

    frameInfo = &item->frame->info;
    return UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAST_PKT) &&
        (UTILS_FLAGS_CHECK(frameInfo->bitMap, FRAME_INFO_BITMAP_FRAME_END) ||
         UTILS_FLAGS_CHECK(frameInfo->bitMap, FRAME_INFO_BITMAP_LAYER_END));
}

static void FillpBuildDataPkt(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    struct NetBuf *sendBuf;
    struct FillpPktHead *pktHdr;
    struct FillpSendPcb *sendPcb = &pcb->send;
    FILLP_UINT16 flag = 0;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FillpTraceDescriptSt fillpTrcDesc;

    sendBuf = &item->buf;
    pktHdr = (struct FillpPktHead *)(void *)sendBuf->p;

    item->pktNum = ++sendPcb->pktNum;

    FILLP_HEADER_SET_PKT_TYPE(flag, FILLP_PKT_TYPE_DATA);
    FILLP_HEADER_SET_PROTOCOL_VERSION(flag, FILLP_PROTOCOL_VERSION_NUMBER);
    if (item->dataOptFlag && item->dataOptLen) {
        FILLP_HEADER_SET_DAT_WITH_OPTION(flag);
        FillpBuildPktDataOptions(pcb, item, sendBuf->p + (FILLP_UINT16)FILLP_HLEN);
    }

    if (FillpBuildDataPktCheckLastFlag(pcb, item)) {
        FILLP_HEADER_SET_DAT_WITH_LAST_FLAG(flag);
    } else if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT_FOR_CAL_COST)) {
        FILLP_HEADER_SET_DAT_WITH_FIRST_FLAG(flag);
    }
    pktHdr->flag = FILLP_HTONS(flag);

    pktHdr->pktNum = FILLP_HTONL(item->pktNum);
    pktHdr->seqNum = FILLP_HTONL(item->seqNum);
    pktHdr->dataLen = FILLP_HTONS(item->dataLen);

    /* Log the first data sending out of this connection */
    if (pcb->statistics.traffic.totalSend == 0) {
        FILLP_LOGINF("FirstData!!! fillp_sock_id:%d send seq num:%u, send pkt num:%u", sock->index, pcb->send.seqNum,
            pcb->send.pktNum);
    }

    FILLP_LM_TRACE_SEND_MSG(sock->traceFlag, FILLP_TRACE_DIRECT_NETWORK, sock->traceHandle, FILLP_HLEN, sock->index,
        fillpTrcDesc, (FILLP_CHAR *)pktHdr);
}

static void UpdateStatisticsWhenSendOne(struct FillpStatisticsPcb *stats, FILLP_UINT32 bufLen)
{
    stats->debugPcb.packIntervalSendBytes += bufLen;
    stats->debugPcb.packIntervalSendPkt++;
    stats->traffic.totalSend++;
    stats->traffic.totalSendBytes += bufLen;

    stats->appFcStastics.periodSendPkts++;
    stats->appFcStastics.periodSendBits += (FILLP_ULLONG)FILLP_FC_VAL_IN_BITS(((FILLP_ULLONG)bufLen));
}

static FillpErrorType FillpAddtoListBySeqNum(struct Hlist *list, struct FillpPcbItem *item)
{
    struct HlistNode *pos = FILLP_NULL_PTR;
    struct FillpPcbItem *posItem = FILLP_NULL_PTR;
    if (HLIST_EMPTY(list)) {
        HlistAddHead(list, &item->node);
        return ERR_OK;
    }

    pos = HLIST_TAIL(list);
    posItem = FILLP_NULL_PTR;

    while (pos != FILLP_NULL_PTR) {
        posItem = FillpPcbEntry(pos);
        if (posItem->seqNum == item->seqNum) {
            return ERR_COMM;
        } else if (FillpNumIsbigger(posItem->seqNum, item->seqNum)) {
            pos = (struct HlistNode *)(void *)pos->pprev;
            if (pos == &list->head) { // Back to the head, no more data
                pos = FILLP_NULL_PTR;
            }
        } else {
            break; /* Insert before pos */
        }
    }

    if (pos != FILLP_NULL_PTR) {
        HlistAddAfter(list, pos, &item->node);
    } else {
        /* Smaller than the first one */
        HlistAddHead(list, &item->node);
    }

    return ERR_OK;
}

static FillpErrorType FillpAddToUnackList(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    FILLP_UINT32 unackIndex = FILLP_UNACKLIST_HASHINDEX(item->seqNum, pcb);
    if (FillpAddtoListBySeqNum(&pcb->send.unackList.hashMap[unackIndex], item) != ERR_OK) {
        if (SkipListInsert(&pcb->send.unrecvList, item, &item->skipListNode, FILLP_TRUE) != ERR_OK) {
            FILLP_LOGERR("fillp_sock_id:%d Can't add send ones to SkipList", FILLP_GET_SOCKET(pcb)->index);
            return ERR_NOBUFS;
        }
        if (item->sendCount > 0) {
            pcb->send.unrecvRedunListBytes += item->dataLen;
        }
        FillpEnableSendTimer(pcb);
    } else {
        pcb->send.unackList.count++;
    }
    return ERR_OK;
}

static void FillpAddToPktSeqHash(FILLP_CONST struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    struct Hlist *list = &pcb->send.pktSeqMap.hashMap[item->pktNum & pcb->send.pktSeqMap.hashModSize];
    HlistAddTail(list, &item->pktSeqMapNode);
}

static FILLP_INT FillpItemRetrans(struct FillpPcbItem *item, struct FillpPcb *fpcb, struct FillpSendPcb *sendPcb)
{
    /* First retransmit packet which sent but not received */
    if ((item->sendCount > 0) && (item->redunState != FILLP_ITEM_IN_REDUN)) {
        fpcb->statistics.traffic.totalRetryed++; /* resend count not include the redun resend count */
        if (fpcb->algFuncs.getRedunCount != FILLP_NULL_PTR) {
            item->redunCount = fpcb->algFuncs.getRedunCount((void *)fpcb, (void *)item);
        }
        FILLP_LOGDTL("fillp_sock_id:%d, unrecv item in redundant state, seqNum:%u, resendTrigger %u,"
            "sendCount:%u, redun count %u",
            FILLP_GET_SOCKET(fpcb)->index, item->seqNum, item->resendTrigger, item->sendCount, item->redunCount);
    }

    sendPcb->lastSendTs = fpcb->pcbInst->curTime;
    item->infCount++;
    sendPcb->inSendBytes += item->dataLen;
    if (item->redunCount > 1) { /* in redun resend status */
        item->redunCount--;
        item->redunState = FILLP_ITEM_IN_REDUN;
        item->rand = (FILLP_RAND() % FILLP_FEC_RAND_DELAY);
        sendPcb->unrecvRedunListBytes += item->dataLen;

        if (SkipListInsert(&sendPcb->redunList, item, &item->skipListNode, FILLP_TRUE) != ERR_OK) {
            FILLP_LOGERR("fillp_sock_id:%d Can't add redundant item <%u,%u> to redunList",
                FILLP_GET_SOCKET(fpcb)->index, item->seqNum, item->dataLen);
            sendPcb->unrecvRedunListBytes -= item->dataLen;
            FillpFreeItemAndEvent(fpcb, item);
        }
        FillpEnableSendTimer(fpcb);
        return ERR_OK;
    }

    item->rand = 0;
    item->redunCount = 0;
    item->redunState = FILLP_ITEM_NO_REDUN;

    if (FillpAddToUnackList(fpcb, item) != ERR_OK) {
        FILLP_LOGERR("FillpAddToUnackList error!seqNum:%u,insert to redunList, redundant state %u, redun count %u",
            item->seqNum, item->redunState, item->redunCount);
        /* fillp_add_to_unAckList will fail is seq number matches so calling SkipListInsert for unrecv list will again
        fail, so just free and continue, if lucky peer will receive this packet will be permantly lost, application need
        to recreate connection this failure should not happen until some bug in code */
        FillpFreeItemAndEvent(fpcb, item);
    } else {
        fpcb->send.preItem = (void *)item;
        FillpAddToPktSeqHash(fpcb, item);
    }
    return ERR_OK;
}

#ifdef FILLP_SUPPORT_GSO
static FILLP_INT FillpSendItemByGso(struct FtNetconn *conn, FILLP_CONST struct FillpPcbItem *item,
    struct FillpPcb *fpcb)
{
#ifdef FILLP_SUPPORT_MP
    if ((fpcb->mpPcb != FILLP_NULL_PTR)) {
        FillpMpNotifyPacketTx(fpcb->mpPcb);
        if (fpcb->mpPcb->enable == FILLP_TRUE) {
            return fpcb->sendMpFunc(conn, (void *)item->buf.p, (FILLP_INT)(item->buf.len + FILLP_HLEN), fpcb);
        }
    }
#endif

    if (g_gsoSupport == FILLP_FALSE || fpcb->sendmsgEio == FILLP_TRUE) {
        return fpcb->sendFunc(conn, (void *)item->buf.p, (FILLP_INT)(item->buf.len + FILLP_HLEN), fpcb->spcb);
    }

    return fpcb->sendmsgFunc(conn, (void *)item->buf.p, (FILLP_INT)(item->buf.len + FILLP_HLEN), fpcb);
}
#endif

static FILLP_INT FillpSendItemBySysio(struct FtNetconn *conn, struct FillpPcbItem *item, struct FillpPcb *fpcb)
{
    FILLP_INT ret;
#ifdef FILLP_SUPPORT_GSO
    ret = FillpSendItemByGso(conn, item, fpcb);
#else
    ret = fpcb->sendFunc(conn, (void *)item->buf.p, (FILLP_INT)(item->buf.len + FILLP_HLEN), fpcb->spcb);
#endif
#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
    if (conn->pcb->fpcb.send.sendFrameFin && conn->pcb->fpcb.send.unSendList.size == 0) {
        /* send a zero length udp packet to kernel's dnet qdisc, this will resume the flood stream sending */
        if (conn->pcb->fpcb.sendFunc(conn, NULL, 0, conn->pcb) == -1) {
            FILLP_LOGERR("sendFrameFin fail errno %d", errno);
        }
        conn->pcb->fpcb.send.sendFrameFin = 0;
    }
#endif
    return ret;
}

FILLP_INT FillpSendItem(struct FillpPcbItem *item, struct FillpPcb *fpcb)
{
    struct FtNetconn *conn = (struct FtNetconn *)FILLP_GET_CONN(fpcb);
    struct FillpStatisticsPcb *stats = &(fpcb->statistics);
    struct FillpSendPcb *sendPcb = &fpcb->send;
    FILLP_INT sentBytes;

    if (item->sendCount == 0) {
        item->firstSendTimestamp = fpcb->pcbInst->curTime;
        item->lastSendTimestamp = item->firstSendTimestamp;
    } else {
        item->lastSendTimestamp = fpcb->pcbInst->curTime;
        if (item->sendCount > stats->debugPcb.onePktMaxSendCount) {
            stats->debugPcb.onePktMaxSendCount = item->sendCount;
        }
    }

    FillpBuildDataPkt(fpcb, item);

    /*
     * for flowControl, we must care the real_send_bytes
     * so we should add all the packets be sent into the packIntervalSendPkt
     */
    UpdateStatisticsWhenSendOne(stats, (FILLP_UINT32)item->dataLen);

    /*
     * calculate loss rate by pktNum at recv endpoint,
     * so pktNum should be incresed when need_send_count more than 1
     */
    sentBytes = FillpSendItemBySysio(conn, item, fpcb);
    if (sentBytes <= 0) {
        stats->traffic.totalSendFailed++;
        /* Add to unrecvList */
        if (SkipListInsert(&sendPcb->unrecvList, (void *)item, &item->skipListNode, FILLP_TRUE) != ERR_OK) {
            InsertUnrecvListFail(fpcb, item);
        } else {
            if (item->sendCount > 0) {
                sendPcb->unrecvRedunListBytes += item->dataLen;
            }
        }
        /*
         * this is used to roll-back the pktNum which increased in func FillpBuildDataPkt,
         * if the increase role for sendPcb->pktNum or role to set item->pktNum is changed
         * this roll-back operation should be pay attention to
         */
        sendPcb->pktNum--;
        FillpEnableSendTimer(fpcb);
        return -1;
    }
    return FillpItemRetrans(item, fpcb, sendPcb);
}

void FillpSendAdhocpackToDetectRtt(struct FillpPcb *pcb)
{
    struct FillpPktPack pack;
    struct FtSocket *ftSock = FILLP_NULL_PTR;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

    (void)memset_s(&pack, sizeof(pack), 0, sizeof(pack));
    pack.rate = pcb->statistics.pack.periodRecvRate;
    pack.oppositeSetRate = 0;
    pack.flag = FILLP_PACK_FLAG_ADHOC;
    pack.flag |= FILLP_PACK_FLAG_REQURE_RTT;
#ifdef FILLP_POWER_SAVE
    pack.flag |= FILLP_PACK_FLAG_POWER_SAVE;
#endif
    pack.pktLoss = 0;
    pack.reserved.rtt =
        (FILLP_UINT32)((FILLP_ULLONG)curTime & 0xFFFFFFFF); /* rtt isn't much large, so only use the low 32bit is ok */
    pack.lostSeq = pcb->recv.seqNum;

    ftSock = FILLP_GET_SOCKET(pcb);
    FillpBuildAndSendPack(pcb, ftSock, &pack, sizeof(struct FillpPktPack) - FILLP_HLEN);
}

static void FillpSetSimplePack(FILLP_CONST struct FillpPcb *pcb, struct FillpPktPack *pack,
    FILLP_CONST struct FtSocket *ftSock)
{
    (void)memset_s(pack, sizeof(struct FillpPktPack), 0, sizeof(struct FillpPktPack));
    pack->rate = pcb->statistics.pack.periodRecvRate;
    pack->oppositeSetRate = 0;
    pack->flag = FILLP_NULL_NUM;
#ifdef FILLP_SUPPORT_WIFI_RATE
    pack->oppositeSetRate = pcb->selfWifiRxRate;
#else
    pack->oppositeSetRate = pcb->recv.oppositeSetRate;
#endif
    if (pack->oppositeSetRate != 0) {
        pack->flag |= FILLP_PACK_FLAG_WITH_RATE_LIMIT;
    }

    if (ftSock->resConf.common.enlargePackIntervalFlag) {
        if (!(FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->sendTimerNode)) &&
            (!pcb->send.unackList.count)) {
            pack->flag |= FILLP_PACK_FLAG_NO_DATA_SEND;
        }
    }
    pack->pktLoss = pcb->statistics.pack.periodRecvPktLoss;

    pack->reserved.rtt = 0;
    if ((!pcb->statistics.pack.peerRtt) && pcb->rtt) {
        pack->flag |= FILLP_PACK_FLAG_WITH_RTT;
        pack->reserved.rtt = (FILLP_UINT32)pcb->rtt;
    }

    if (!pcb->rtt) {
        pack->flag |= FILLP_PACK_FLAG_REQURE_RTT;
    }
        /* Get the begin  and end packet number  of this PACK period */
    if (FillpNumIsbigger(pcb->recv.pktNum, pcb->recv.prePackPktNum)) {
        pack->flag |= FILLP_PACK_FLAG_PKT_NUM_SEG;
        pack->bgnPktNum = pcb->recv.prePackPktNum;
        pack->endPktNum = pcb->recv.pktNum;
    }

    pack->flag |= FILLP_PACK_FLAG_RCV_LIST_BYTES;
    /* byte in recvList will not larger than UINT32 for now */
    pack->rcvListBytes = (FILLP_UINT32)pcb->recv.recvBytes;
}

static void FillpCalQueueingDelay(struct FillpPcb *pcb)
{
    struct FillpFlowControlRecv *fcRecv = &pcb->recv.fcRecv;
    FILLP_LLONG minOwdOfLastTwoPack = UTILS_MIN(fcRecv->minOwdCurPack, fcRecv->minOwdLastPack);
    FILLP_LLONG queDelay = minOwdOfLastTwoPack - fcRecv->minOwd;

    if (queDelay < 0) {
        queDelay = 0;
    }

    fcRecv->queueingDelay = (FILLP_UINT32)queDelay;
    FILLP_LOGDBG("fillp_sock_id:%d, queueingDelay:%u, minOwdCurPack:%lld, minOwdLastPack:%lld, minOwd:%lld",
        FILLP_GET_SOCKET(pcb)->index, fcRecv->queueingDelay, fcRecv->minOwdCurPack, fcRecv->minOwdLastPack,
        fcRecv->minOwd);
}

static void FillpUpdateHistoryOwd(struct FillpPcb *pcb)
{
    struct FillpFlowControlRecv *fcRecv = &pcb->recv.fcRecv;
    FILLP_UINT16 i;
    FILLP_LLONG minOwd = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;
    FILLP_LLONG maxOwd = (FILLP_LLONG)FILLP_MIN_LLONG_VALUE;

    /* insert the new owd */
    fcRecv->owdSample[fcRecv->owdSampleIndex].maxOwd = fcRecv->maxOwdCurPack;
    fcRecv->owdSample[fcRecv->owdSampleIndex].minOwd = fcRecv->minOwdCurPack;
    fcRecv->owdSampleIndex = (fcRecv->owdSampleIndex + 1) % FILLP_HISTORY_OWD_MAX_SAMPLE_NUM;

    /* update the global min/max owd with each pack cycle's min/max owd of past 10 second */
    for (i = 0; i < FILLP_HISTORY_OWD_MAX_SAMPLE_NUM; i++) {
        if (minOwd > fcRecv->owdSample[i].minOwd) {
            minOwd = fcRecv->owdSample[i].minOwd;
        }

        if (maxOwd < fcRecv->owdSample[i].maxOwd) {
            maxOwd = fcRecv->owdSample[i].maxOwd;
        }
    }

    fcRecv->minOwd = minOwd;
    fcRecv->maxOwd = maxOwd;
}

static FILLP_UINT16 FillpBuildPackOptHrbb(struct FillpPcb *pcb, char *buf, FILLP_UINT16 bufLen)
{
    struct HlistNode *node = FILLP_NULL_PTR;
    struct FillpBubbleNode *rbb = FILLP_NULL_PTR;
    FillpPackOption *opt = (FillpPackOption *)buf;
    FILLP_UINT32 *rbbSeq = FILLP_NULL_PTR;
    FILLP_UINT16 rbbCount = 0;
    FILLP_UINT16 offset = 0;

    if (bufLen <= FILLP_PACK_OPT_HLEN) {
        return 0;
    }

    bufLen -= FILLP_PACK_OPT_HLEN;
    offset += FILLP_PACK_OPT_HLEN;
    node = HLIST_FIRST(&pcb->recv.rbbList);
    while (node != FILLP_NULL_PTR) {
        if ((rbbCount >= FILLP_DEFAULT_PACK_HRBB_LIST_MAX_CNT) || (bufLen < ((FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH))) {
            break;
        }

        rbb = FillpBubbleNodeEntry(node);
        node = node->next;
        /* the first rbb will be carried by pack' seqNum and lostSeq */
        if (rbb->beginSeq == pcb->recv.seqNum) {
            continue;
        }

        rbbSeq = (FILLP_UINT32 *)&buf[offset];
        rbbSeq[0] = FILLP_HTONL(rbb->beginSeq);
        rbbSeq[1] = FILLP_HTONL(rbb->endSeq);
        rbbCount++;
        offset += (FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH;
        bufLen -= (FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH;
    }

    if (rbbCount == 0) {
        return 0;
    }

    opt->type = FILLP_PACK_OPT_HRBB;
    opt->len = (FILLP_UINT16)(rbbCount * FILLP_BUBBLE_SEQ_LENGTH);
    opt->len = FILLP_HTONS(opt->len);
    FILLP_LOGDBG("fillp_sock_id:%d, hrbb_opt_len %u", FILLP_GET_SOCKET(pcb)->index, offset);

    return offset;
}

static FILLP_UINT16 FillpBuildPackOptFrameRtt(struct FillpPcb *pcb, FILLP_CHAR *buf, FILLP_UINT16 bufLen)
{
    FillpPackOption *opt = (FillpPackOption *)buf;
    FillpPackOptionFrameRttInfo *rttInfo = FILLP_NULL_PTR;
    FILLP_UINT16 offset = 0;
    FILLP_LLONG firstPktRxTime = pcb->frameHandle.curFrame.info.firstPktRxTime;
    FILLP_LLONG lastPktRxTime = pcb->frameHandle.curFrame.info.lastPktRxTime;

    if (bufLen < FILLP_PACK_OPT_HLEN + sizeof(FillpPackOptionFrameRttInfo)) {
        return 0;
    }

    opt->type = FILLP_PACK_OPT_FRAME_RTT;
    opt->len = (FILLP_UINT16)(sizeof(FillpPackOptionFrameRttInfo));
    opt->len = FILLP_HTONS(opt->len);
    offset += FILLP_PACK_OPT_HLEN;
    rttInfo = (FillpPackOptionFrameRttInfo *)&buf[offset];
    rttInfo->frameSeq = pcb->frameHandle.curFrame.info.seqNum;
    rttInfo->frameSeq = FILLP_HTONL(rttInfo->frameSeq);
    rttInfo->recvCost = (FILLP_UINT32)(FILLP_ULLONG)(lastPktRxTime - firstPktRxTime);
    rttInfo->recvCost = FILLP_HTONL(rttInfo->recvCost);
    offset += (FILLP_UINT16)(sizeof(FillpPackOptionFrameRttInfo));

    return offset;
}

FILLP_UINT16 FillpBuildPackOpts(struct FillpPcb *pcb, FILLP_UINT32 characters, FILLP_CHAR *buf, FILLP_UINT16 bufLen)
{
    FILLP_UINT32 offset = 0;

    /* send HRBB list in pack packet */
    if ((characters & FILLP_SUPPORT_PACK_WITH_HRBB) != 0) {
        offset += FillpBuildPackOptHrbb(pcb, &buf[offset], (FILLP_UINT16)(bufLen - offset));
    }

#ifdef FILLP_SUPPORT_BW_DET
    if ((characters & FILLP_SUPPORT_PACK_WITH_PKT_IVAR) != 0) {
        offset += FillpBwDetBuildPackOptPktIvar(pcb, &buf[offset], (FILLP_UINT16)(bufLen - offset));
    }
#endif

    if ((characters & FILLP_SUPPORT_PACK_WITH_FRAME_RTT) != 0) {
        offset += FillpBuildPackOptFrameRtt(pcb, &buf[offset], (FILLP_UINT16)(bufLen - offset));
    }
    return (FILLP_UINT16)offset;
}

#ifdef FILLP_POWER_SAVE
static FILLP_BOOL FillpShouldSendNextPack(struct FillpPcb *pcb)
{
    struct AppLimitedPackInfo *packInfo = &(pcb->recv.lastAppLimitedPack);
    if (packInfo->lastSeq != pcb->recv.seqNum) {
        packInfo->lastSeq = pcb->recv.seqNum;
        packInfo->count = 1;
        return FILLP_TRUE;
    }

    packInfo->count++;

    if (packInfo->count > FILLP_APP_LIMITED_PACK_THRESHOLD) {
        // Count won't turn around
        packInfo->count = FILLP_APP_LIMITED_PACK_THRESHOLD;
        return FILLP_FALSE;
    }
    return FILLP_TRUE;
}
#endif

FILLP_BOOL FillpSendPack(struct FillpPcb *pcb, struct FillpPktPack *pack, FILLP_BOOL optEnable)
{
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    struct SkipListNode *node = FILLP_NULL_PTR;
    FILLP_CHAR *buf = (FILLP_CHAR *)pack;
    FILLP_UINT16 dataLen = 0;

    struct FtSocket *ftSock = FILLP_GET_SOCKET(pcb);
    if (ftSock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is NULL");
        return FILLP_TRUE;
    }

    FillpSetSimplePack(pcb, pack, ftSock);
    node = SkipListGetPop(&pcb->recv.recvList);
    if (node != FILLP_NULL_PTR) {
        item = (struct FillpPcbItem *)node->item;
        pack->lostSeq = (item->seqNum - item->dataLen);
    } else {
        pack->lostSeq = pcb->recv.seqNum;
    }

    if (pcb->recv.fcRecv.minOwdPktRecvTs != 0) {
        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        pack->flag |= FILLP_PACK_FLAG_OWD;
        pack->owdPktSendTs = (FILLP_UINT32)((FILLP_ULLONG)pcb->recv.fcRecv.minOwdPktSendTs &
            0xFFFFFFFF); /* low 32bit of data packet send timestamp */
        pack->owdPackDelay = (FILLP_UINT32)(curTime - pcb->recv.fcRecv.minOwdPktRecvTs);

        FillpCalQueueingDelay(pcb);
        pack->queueingDelay = pcb->recv.fcRecv.queueingDelay;
    }
    pcb->recv.fcRecv.minOwdLastPack = pcb->recv.fcRecv.minOwdCurPack;
    FillpUpdateHistoryOwd(pcb);
    pcb->recv.fcRecv.minOwdPktRecvTs = 0;
    pcb->recv.fcRecv.maxOwdCurPack = (FILLP_LLONG)FILLP_MIN_LLONG_VALUE;
    pcb->recv.fcRecv.minOwdCurPack = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;

    if (optEnable == FILLP_TRUE) {
        dataLen = FillpBuildPackOpts(pcb, pcb->characters, &buf[sizeof(struct FillpPktPack)],
            FILLP_MAX_PKT_SIZE - sizeof(struct FillpPktPack));
        if (dataLen > 0) {
            pack->flag |= (FILLP_UINT16)FILLP_PACK_FLAG_OPTS;
            pack->optsOffset = (FILLP_UINT16)sizeof(struct FillpPktPack);
        }
    }
    dataLen = sizeof(struct FillpPktPack) + dataLen - FILLP_HLEN;
    FillpBuildAndSendPack(pcb, ftSock, pack, dataLen);
#ifdef FILLP_POWER_SAVE
    if (node == FILLP_NULL_PTR) {
        return FillpShouldSendNextPack(pcb);
    }
#endif

    return FILLP_TRUE;
}

FILLP_BOOL FillpSendPackWithPcbBuffer(struct FillpPcb *pcb)
{
    FILLP_CHAR *buf = pcb->pcbInst->tmpBuf[0];
    struct FillpPktPack *pack = (struct FillpPktPack *)buf;

    return FillpSendPack(pcb, pack, FILLP_TRUE);
}

static FILLP_UINT16 FillpBuildHistoryNackHead(struct FillpPcb *pcb, struct FillpPktHead *historyNackHead,
    struct FillpPktHistoryNack *historyNack)
{
    int i, j;
    FILLP_UINT16 sendQueueNum = pcb->statistics.nack.nackHistorySendQueueNum;
    FILLP_UINT16 curHistoryNackNum = pcb->statistics.nack.currentHistoryNackNum;
    FILLP_UINT16 cycleNum =
        (FILLP_UINT16)(pcb->statistics.nack.historyNackQueueLen / FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM);
    historyNackHead->flag = 0;
    FILLP_HEADER_SET_PKT_TYPE(historyNackHead->flag, FILLP_PKT_TYPE_HISTORY_NACK);
    FILLP_HEADER_SET_PROTOCOL_VERSION(historyNackHead->flag, FILLP_PROTOCOL_VERSION_NUMBER);
    historyNackHead->flag = FILLP_HTONS(historyNackHead->flag);
    historyNackHead->seqNum = FILLP_HTONL(pcb->recv.seqNum);

    FILLP_UINT16 sendStartNum = (FILLP_UINT16)(sendQueueNum * FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM);
    FILLP_UINT16 expectSendEndNum = (FILLP_UINT16)((sendQueueNum + 1) * FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM);
    FILLP_UINT16 sendEndNum;
    if (curHistoryNackNum <= sendStartNum) {
        pcb->statistics.nack.nackHistorySendQueueNum = 1;
        sendStartNum = 0;
        if (curHistoryNackNum < FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM) {
            sendEndNum = curHistoryNackNum;
        } else {
            sendEndNum = FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM;
        }
    } else if (curHistoryNackNum < expectSendEndNum) {
        sendEndNum = curHistoryNackNum;
        pcb->statistics.nack.nackHistorySendQueueNum = 0;
    } else {
        sendEndNum = expectSendEndNum;
        pcb->statistics.nack.nackHistorySendQueueNum++;
    }

    if (pcb->statistics.nack.nackHistorySendQueueNum == cycleNum) {
        pcb->statistics.nack.nackHistorySendQueueNum = 0;
    }
    FILLP_UINT32 sendCap = (FILLP_UINT32)(sendEndNum - sendStartNum);
    historyNackHead->pktNum = FILLP_HTONL(sendCap);

    for (i = sendStartNum, j = 0; i < sendEndNum && j < FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM; i++) {
        struct FillpPktNack *nack = pcb->send.retryNackQueue[i];
        struct FillpPktHead *pktHead = (struct FillpPktHead *)(nack->head);
        historyNack->nackArr[j].startPktNum = pktHead->pktNum;
        historyNack->nackArr[j].endPktNum = nack->lastPktNum;
        j++;
    }

    FILLP_UINT16 realCarryNackNum =
        (FILLP_UINT16)UTILS_MIN((FILLP_UINT16)(sendEndNum - sendStartNum), FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM);
    return realCarryNackNum;
}

void FillpSendHistoryNack(struct FillpPcb *pcb)
{
    struct FillpPktHistoryNack historyNack;
    FillpTraceDescriptSt fillpTrcDesc;
    struct FtSocket *ftSock = FILLP_NULL_PTR;
    FILLP_UINT16 j;
    FILLP_UINT16 realCarryNackNum;
    FILLP_INT realSendSize;
    FILLP_INT ret;
    struct FillpPktHistoryNackWithRandnum hisNackWithRand;

    if (pcb->statistics.nack.currentHistoryNackNum == 0) {
        return;
    }

    struct FillpPktHead *historyNackHead = (struct FillpPktHead *)historyNack.head;
    realCarryNackNum = FillpBuildHistoryNackHead(pcb, historyNackHead, &historyNack);

    realSendSize = (FILLP_INT)(FILLP_HLEN + realCarryNackNum * sizeof(struct FillpPktSingleNack));
    for (j = realCarryNackNum; j < FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM; j++) {
        historyNack.nackArr[j].startPktNum = 0;
        historyNack.nackArr[j].endPktNum = 0;
    }

    historyNackHead->dataLen = (FILLP_UINT16)(realSendSize - FILLP_HLEN + (FILLP_INT)sizeof(FILLP_LLONG));

    historyNackHead->dataLen = FILLP_HTONS(historyNackHead->dataLen);

    (void)memcpy_s(&hisNackWithRand.historyNack, sizeof(struct FillpPktHistoryNack),
        &historyNack, sizeof(struct FillpPktHistoryNack));
    *(FILLP_LLONG *)((char *)&hisNackWithRand + realSendSize) =
        (FILLP_LLONG)FILLP_HTONLL(pcb->send.nackRandomNum + (FILLP_UINT32)FILLP_RAND());
    pcb->send.nackRandomNum++;

    fillpTrcDesc.traceDirection = FILLP_TRACE_DIRECT_SEND;
    ftSock = (struct FtSocket *)FILLP_GET_CONN(pcb)->sock;
    ret = pcb->sendFunc(FILLP_GET_CONN(pcb), (char *)&hisNackWithRand,
        (FILLP_INT)(realSendSize + (FILLP_INT)sizeof(FILLP_LLONG)), FILLP_GET_CONN(pcb)->pcb);
    if (ret <= 0) {
        pcb->statistics.debugPcb.nackFailed++;
    } else {
        /* provide trace without random number, receiver has no logic with this number as it is just added to deceive
            firewall dropping same packet in short duration */
        FILLP_LM_FILLPMSGTRACE_OUTPUT(ftSock->traceFlag, FILLP_TRACE_DIRECT_NETWORK, ftSock->traceHandle,
            (FILLP_UINT32)realSendSize, FILLP_GET_SOCKET(pcb)->index, (FILLP_UINT8 *)(void *)&fillpTrcDesc,
            (FILLP_CHAR *)(&hisNackWithRand));

        pcb->statistics.debugPcb.nackSend++;
    }
}

FILLP_UINT32 FillpDifferentiatedTransmit(struct FillpPcb *pcb)
{
    FILLP_UINT32 sendingCnt = pcb->send.unSendList.size + pcb->send.unrecvList.nodeNum +
        pcb->send.itemWaitTokenLists.nodeNum + pcb->send.redunList.nodeNum;
    if (sendingCnt != 0) {
        return FillpSendOne(pcb, FILLP_UNLIMIT_BYTES, sendingCnt);
    }

    return 0;
}

#ifdef FILLP_SUPPORT_MP
void FillpBuildCtrlMpMsg(const struct FillpPcb *pcb, struct FillpPktCtrl *msg, FILLP_UINT16 len)
{
    struct FillpPktHead *pktHead = (struct FillpPktHead *)msg->head;

    (void)memset_s(msg, sizeof(struct FillpPktCtrl), 0, sizeof(struct FillpPktCtrl));

    pktHead->flag = 0;
    FILLP_HEADER_SET_PKT_TYPE(pktHead->flag, FILLP_PKT_TYPE_CTRL);
    FILLP_HEADER_SET_PROTOCOL_VERSION(pktHead->flag, FILLP_PROTOCOL_VERSION_NUMBER);
    pktHead->flag = FILLP_HTONS(pktHead->flag);
    pktHead->dataLen = (FILLP_UINT16)(len + sizeof(struct FillpPktCtrl) - FILLP_HLEN);
    pktHead->dataLen = FILLP_HTONS(pktHead->dataLen);

    pktHead->seqNum = FILLP_HTONL(pcb->recv.seqNum);
    pktHead->pktNum = FILLP_HTONL(pcb->recv.pktNum);

    msg->type = FILLP_HTONS(FILLP_CTRL_TYPE_MP);
}
#endif

#ifdef __cplusplus
}
#endif
