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

#include "fillp_input.h"
#include "fillp_output.h"
#include "opt.h"
#include "fillp.h"
#include "fillp_flow_control.h"
#include "log.h"
#include "net.h"
#include "fillp_common.h"
#include "fillp_output.h"
#include "fillp_mgt_msg_log.h"
#include "fillp_dfx.h"

#ifdef __cplusplus
extern "C" {
#endif
#define FILLP_HLEN_U        12u
#define FILLP_INTERVAL_RATE 4
#define FILLP_FACTOR_PAR    15
#define FILLP_JITTER_PAR    16

static FILLP_INT FillpHandlePackOpts(struct FillpPcb *pcb, struct FillpPktPack *pack);

/* this function use to update rbb when drop item (which has the max seq) from recv list, called by
 * FillpDoInputPktType */
static void UpdateRbbWhenDropRecvListTail(struct FillpPcb *pcb, const struct FillpPcbItem *item)
{
    FILLP_UINT32 seq = item->seqNum - item->dataLen;
    struct FillpBubbleNode *rbb = FILLP_NULL_PTR;
    struct HlistNode *tail = HLIST_TAIL(&pcb->recv.rbbList);
    if (tail == FILLP_NULL_PTR) {
        pcb->recv.endSeqNum = seq;
        return;
    }

    rbb = FillpBubbleNodeEntry(tail);
    if (rbb->endSeq == seq) {
        FILLP_LOGDBG("fillp_sock_id:%d, del bubble:(%u,%u]", FILLP_GET_SOCKET(pcb)->index, rbb->beginSeq, rbb->endSeq);
        pcb->recv.endSeqNum = rbb->beginSeq;
        HlistDelete(&pcb->recv.rbbList, tail);
        SpungeFree(rbb, SPUNGE_ALLOC_TYPE_CALLOC);
    } else {
        pcb->recv.endSeqNum = seq;
    }
}

static void SendAdhocpackToNotifyLastPkt(struct FillpPcb *pcb)
{
    FILLP_CHAR buf[sizeof(struct FillpPktPack) + FILLP_PACK_OPT_HLEN + sizeof(FillpPackOptionFrameRttInfo) + 1] = {0};
    struct FillpPktPack *pack = (struct FillpPktPack *)buf;
    struct FtSocket *ftSock = FILLP_NULL_PTR;
    FILLP_UINT16 dataLen = 0;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

    pack->rate = pcb->statistics.pack.periodRecvRate;
    pack->oppositeSetRate = 0;
    pack->flag = FILLP_PACK_FLAG_ADHOC;
    pack->flag |= FILLP_PACK_FLAG_CAL_COST;
    pack->pktLoss = 0;
    pack->reserved.timestamp = (FILLP_UINT32)((FILLP_ULLONG)curTime & 0xFFFFFFFF);
    pack->lostSeq = pcb->recv.seqNum;

    if (pcb->recv.fcRecv.minOwdPktRecvTs != 0 && curTime >= pcb->recv.fcRecv.minOwdPktRecvTs) {
        pack->owdPktSendTs = (FILLP_UINT32)((FILLP_ULLONG)pcb->recv.fcRecv.minOwdPktSendTs &
            0xFFFFFFFF); /* low 32bit of data packet send timestamp */
        pack->owdPackDelay = (FILLP_UINT32)(curTime - pcb->recv.fcRecv.minOwdPktRecvTs);
    }

    dataLen = FillpBuildPackOpts(pcb, FILLP_SUPPORT_PACK_WITH_FRAME_RTT, &buf[sizeof(struct FillpPktPack)],
        sizeof(buf) - sizeof(struct FillpPktPack));
    if (dataLen > 0) {
        pack->flag |= (FILLP_UINT16)FILLP_PACK_FLAG_OPTS;
        pack->optsOffset = (FILLP_UINT16)sizeof(struct FillpPktPack);
    }
    ftSock = FILLP_GET_SOCKET(pcb);
    FillpBuildAndSendPack(pcb, ftSock, pack, sizeof(struct FillpPktPack) + dataLen - FILLP_HLEN);
}

static void FillpCalRecvJitter(struct FtSocket *sock, FILLP_LLONG arrival, FILLP_LLONG receiveTransmit)
{
    FILLP_LLONG transmit = arrival - receiveTransmit;
    FILLP_LLONG delta = transmit - sock->transmit;
    double factor;
    double factorJitter;

    /* init the sock->transmit by current transmit when recv the fist data packet */
    if ((sock->transmit == 0) && (sock->jitter == 0)) {
        sock->transmit = transmit;
        return;
    }

    sock->transmit = transmit;
    if (delta < 0) {
        delta = -delta;
    }
    FILLP_LOGDBG("last jitter:%lld d:%lld", sock->jitter, delta);
    factor = (((double)1 / FILLP_JITTER_PAR) * (double)delta);
    factorJitter = (((double)FILLP_FACTOR_PAR / FILLP_JITTER_PAR) * (double)(sock->jitter));
    sock->jitter = (FILLP_LLONG)(factor + factorJitter);
    FILLP_LOGDBG("current jitter:%lld", sock->jitter);
}

static void FillpChangePackInteval(struct FillpPcb *pcb)
{
    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    if (pcb->packState == FILLP_PACK_STATE_KEEP_ALIVE ||
        (((struct FtSocket *)conn->sock)->resConf.common.enlargePackIntervalFlag == FILLP_TRUE &&
        pcb->packTimerNode.interval != pcb->statistics.pack.packIntervalBackup)) {
        FILLP_LOGDBG("FillpDataInput, change pack timer to working state with a new time interval %u, old %u",
            pcb->statistics.pack.packIntervalBackup, pcb->statistics.pack.packInterval);
        pcb->statistics.pack.packInterval = pcb->statistics.pack.packIntervalBackup;
        FillpDisablePackTimer(pcb);
        pcb->packTimerNode.interval = pcb->statistics.pack.packInterval;
        FillpEnablePackTimer(pcb);
        pcb->packState = FILLP_PACK_STATE_NORMAL;
    }
}

/* explanation of owd and queueingDelay
 *
 * This function will calculate one-way-delay of each data packet in every packInterval
 * then update current min one-way-delay of this packInterval and then record the target
 * packet's pktNum and send_timestamp. when pack with these information was sent to the
 * opposite,it will help to calculate the min rtt of this packInterval.
 *
 * The real one way delay is the data_packet's  arrival_timestamp - send_timestamp + delta_T,
 * delta_T is a constant which indicates the clock synchron of the two hosts.
 * The temporary owd here will calculate the value of each data_packet,
 * these value is optimized without delta_T  (owd =  arrival_timestamp - send_timestamp),
 * to find the minOwd in 1 (or more) PACK interval.
 *
 */
static void FillpCalOwd(struct FillpPcb *pcb, FILLP_CONST struct SpungeSubFlow *subFlow,
    FILLP_LLONG sendTimestamp, FILLP_LLONG recvTimestamp)
{
#ifdef FILLP_SUPPORT_MP
    /* only record the owd in master flow */
    if (pcb->mpPcb != NULL && subFlow != NULL && &pcb->mpPcb->masterFlow != subFlow) {
        return;
    }
#else
    (void)subFlow;
#endif

    struct FillpFlowControlRecv *fcRecv = &pcb->recv.fcRecv;
    FILLP_LLONG delta = recvTimestamp - sendTimestamp;

    if (fcRecv->owd == 0) {
        fcRecv->owd = delta;
    } else {
        fcRecv->owd *= FILLP_FC_OWD_OLD;
        fcRecv->owd += delta;
        fcRecv->owd /= FILLP_FC_OWD_DIVISOR;
    }

    /* update the max one-way-delay of past 10 s */
    if (fcRecv->maxOwd < fcRecv->owd) {
        fcRecv->maxOwd = fcRecv->owd;
    }

    /* update the min one-way-delay of past 10 s */
    if (fcRecv->minOwd > fcRecv->owd) {
        fcRecv->minOwd = fcRecv->owd;
    }

    /* update the max one-way-delay of current pack cycle */
    if (fcRecv->maxOwdCurPack < fcRecv->owd) {
        fcRecv->maxOwdCurPack = fcRecv->owd;
    }

    /* update the min one-way-delay of current pack cycle */
    if (fcRecv->minOwdCurPack >= fcRecv->owd) {
        fcRecv->minOwdCurPack = fcRecv->owd;
        fcRecv->minOwdPktSendTs = sendTimestamp;
        fcRecv->minOwdPktRecvTs = recvTimestamp;
    }
}

static FILLP_INT FillpProcessDataOptions(FillpDataOption *dataOption, struct FillpPcb *pcb,
    struct FillpPcbItem *item, FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_INT err = ERR_OK;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    switch (dataOption->type) {
        case FILLP_OPT_TIMESTAMP:
            if (dataOption->len == FILLP_OPT_TIMESTAMP_LEN) {
                FILLP_LLONG sendTimestamp = 0;
                FILLP_LLONG recvTimestamp = SYS_ARCH_GET_CUR_TIME_LONGLONG();
                err = memcpy_s(&sendTimestamp, sizeof(FILLP_LLONG), &(dataOption->value[0]), sizeof(FILLP_LLONG));
                if (err != EOK) {
                    FILLP_LOGERR("fillp_sock_id:%d, fillp_analysis_data_options memcpy_s failed : %d",
                        sock->index, err);
                    break;
                }
                sendTimestamp = (FILLP_LLONG)FILLP_NTOHLL((FILLP_ULLONG)sendTimestamp);
#ifdef FILLP_SUPPORT_BW_DET
                pcb->dataOptTxTimestamp = sendTimestamp;
#endif
                FillpCalRecvJitter(sock, recvTimestamp, sendTimestamp);
                FillpCalOwd(pcb, subFlow, sendTimestamp, recvTimestamp);
            } else {
                FILLP_LOGWAR("fillp_sock_id:%d, TIMESTAMP option length illegal, optLen %u != %u.",
                    FILLP_GET_SOCKET(pcb)->index, dataOption->len, FILLP_OPT_TIMESTAMP_LEN);
                err = FILLP_EINVAL;
            }
            break;
        case FILLP_OPT_FRAME_INFO:
            err = FillpFrameParseOption(&pcb->frameHandle, item, &dataOption->value[0], dataOption->len);
            break;
#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
        case FILLP_OPT_FRAME_TX_REAL_TIME:
            err = FillpFrameParseRealTimeOption(item, &dataOption->value[0], dataOption->len);
            break;
#endif
#ifdef FILLP_SUPPORT_MP
        case FILLP_OPT_MP:
            err = FillpMpAptSubFlowDataRecv(subFlow, item, &dataOption->value[0], dataOption->len);
            break;
#endif
        default:
            break; /* for downward compatibility, here should not think as an error when no option type to match */
    }
    FILLP_UNUSED_PARA(subFlow);
    return err;
}

static FILLP_INT FillpAnalysisDataOptions(struct FillpPcb *pcb, struct FillpPcbItem *item,
    FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_CHAR *datOptAddr = item->buf.p + FILLP_HLEN;
    FILLP_UINT16 datOptLen;
    FILLP_UINT16 curOptLen;
    FillpDataOption *dataOption = FILLP_NULL_PTR;
    FILLP_INT err = ERR_OK;

    if (item->buf.len < FILLP_DATA_OFFSET_LEN) {
        FILLP_LOGWAR("fillp_sock_id:%d, data option buffer len wrong, bufLen %d.", FILLP_GET_SOCKET(pcb)->index,
            item->buf.len);
        return FILLP_EINVAL;
    }

    datOptLen = *(FILLP_UINT16 *)datOptAddr;
    datOptLen = FILLP_NTOHS(datOptLen);
    item->dataOptLen = (FILLP_UINT16)(datOptLen + FILLP_DATA_OFFSET_LEN);
    *(FILLP_UINT16 *)datOptAddr = datOptLen;
    if (((FILLP_INT)datOptLen + FILLP_DATA_OFFSET_LEN) > item->buf.len) {
        FILLP_LOGWAR("fillp_sock_id:%d, data option total length illegal, optLen %u > bufLen %d.",
            FILLP_GET_SOCKET(pcb)->index, datOptLen, item->buf.len);
        return FILLP_EINVAL;
    }

    datOptAddr += (FILLP_UINT16)FILLP_DATA_OFFSET_LEN;
    while (datOptLen > 1) {
        dataOption = (FillpDataOption *)datOptAddr;
        curOptLen = (FILLP_UINT16)((FILLP_UINT16)dataOption->len + FILLP_DATA_OPT_HLEN);
        if (curOptLen > datOptLen) {
            FILLP_LOGWAR("fillp_sock_id:%d, current data option length illegal, optLen %u > remain optLen %u.",
                FILLP_GET_SOCKET(pcb)->index, dataOption->len, datOptLen);
            err = FILLP_EINVAL;
            break;
        }
        err = FillpProcessDataOptions(dataOption, pcb, item, subFlow);
        if (err != ERR_OK) {
            break;
        }
        datOptAddr += curOptLen;
        datOptLen -= curOptLen;
    }

    return err;
}

static void FillpHandleFirstAndLastPktFlag(struct FillpPcb *pcb, FILLP_UINT32 seqNum, FILLP_UINT16 flag)
{
    if (FILLP_PKT_GET_DAT_WITH_FIRST_FLAG(flag)) {
        FILLP_LOGINF("first flag: fillpSockId:%d, seqNum:%u, flag: 0x%4x",
            FILLP_GET_SOCKET(pcb)->index, seqNum, flag);
    }

    if (FILLP_PKT_GET_DAT_WITH_LAST_FLAG(flag)) {
        FILLP_LOGINF("last flag: fillpSockId:%d, seqNum:%u, flag: 0x%4x",
            FILLP_GET_SOCKET(pcb)->index, seqNum, flag);
        SendAdhocpackToNotifyLastPkt(pcb);
    }
}

static void FillpProcessItemData(struct FillpPcb *pcb, struct FillpPcbItem *item,
    FILLP_CONST struct FillpPktHead *pktHdr)
{
    FILLP_UINT32 seqNum = item->seqNum;
    FILLP_UINT16 pktFlag = pktHdr->flag;

    if ((FILLP_INT)item->dataLen + (FILLP_INT)item->dataOptLen != item->buf.len) {
        FILLP_LOGWAR(" fillp_sock_id:%d packet length err, dataLen:%u, option eare size:%u, buflen:%d ",
            FILLP_GET_SOCKET(pcb)->index, item->dataLen, item->dataOptLen, item->buf.len);
        FillpFreeBufItem(item);
        return;
    }
    if (!FillpNumIsbigger(item->seqNum, pcb->recv.seqNum)) {
        FILLP_LOGDBG("fillp_sock_id:%d seq Recved before: start %u, end: %u, pktNum: %u", FILLP_GET_SOCKET(pcb)->index,
            pcb->recv.seqNum, item->seqNum, item->pktNum);

        FillpFcDataInput(pcb, pktHdr);
        FillpFreeBufItem(item);
        FillpFcRecvDropOne(pcb);
        return;
    }
    if (g_resource.common.outOfOrderCacheEnable && (g_appResource.common.enableNackDelay == FILLP_FALSE)) {
        if (SkipListInsert(&pcb->recv.recvBoxPlaceInOrder, (void *)item, &item->skipListNode, FILLP_TRUE)) {
            FILLP_LOGDTL("fillp_sock_id:%d Failed to insert node in recvBoxPlaceInOrder",
                FILLP_GET_SOCKET(pcb)->index);
            FillpFreeBufItem(item);
            return;
        }

        if (pcb->recv.recvBoxPlaceInOrder.nodeNum >= g_resource.common.recvCachePktNumBufferSize) {
            struct FillpPcbItem *itemPre = SkipListPopValue(&pcb->recv.recvBoxPlaceInOrder);
            if (itemPre == FILLP_NULL_PTR) {
                FILLP_LOGDTL("fillp_sock_id:%d FillpDataInput: pcb  is NULL!!!", FILLP_GET_SOCKET(pcb)->index);
                return;
            }
            FillpDataToStack(pcb, itemPre);
        }
    } else {
        FillpDataToStack(pcb, item);
    }

    FillpHandleFirstAndLastPktFlag(pcb, seqNum, pktFlag);
}

#ifdef FILLP_SUPPORT_MP
void FillpMpProcessItemData(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    FILLP_CONST struct FillpPktHead *pktHdr = (struct FillpPktHead *)(void *)item->buf.p;
    FILLP_UINT32 seqNum = item->seqNum;
    FILLP_UINT16 pktFlag = pktHdr->flag;

    if (!FillpNumIsbigger(item->seqNum, pcb->recv.seqNum)) {
        FILLP_LOGDBG("fillp_sock_id:%d seq Recved before: start %u, end: %u, pktNum: %u", FILLP_GET_SOCKET(pcb)->index,
            pcb->recv.seqNum, item->seqNum, item->pktNum);
        FillpFcDataInput(pcb, (struct FillpPktHead *)(void *)item->buf.p);
        FillpFreeBufItem(item);
        FillpFcRecvDropOne(pcb);
        return;
    }

    FillpDataToStack(pcb, item);
    FillpHandleFirstAndLastPktFlag(pcb, seqNum, pktFlag);
}

static FILLP_INT FillpMpDataInput(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    item->fromMasterFlow = FILLP_TRUE;
    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_PKT_SUBFLOW)) {
        FILLP_INT ret = FillpMpAptDataRecv(pcb->mpPcb, item);
        if (ret < 0) {
            FillpFreeBufItem(item);
        }
        return ERR_OK;
    }

    return ERR_NULLPTR;
}
#endif

IGNORE_OVERFLOW static void FillpDataInput(struct FillpPcb *pcb, struct FillpPcbItem *item, FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_CONST struct FillpPktHead *pktHdr = (struct FillpPktHead *)(void *)item->buf.p;
    FILLP_UINT32 privRecvCacheSize = 0;

    FillpChangePackInteval(pcb);

    item->fpcb = pcb;
    item->pktNum = pktHdr->pktNum;
    item->seqNum = pktHdr->seqNum;
    item->dataLen = pktHdr->dataLen;

#ifdef FILLP_POWER_SAVE
    // If the timer is disarmed for power saving, rearm it when packet is coming
    pcb->recv.lastAppLimitedPack.count = 1;
#endif

    if (FillpNumIsbigger(item->seqNum, (pcb->recv.seqNum + pcb->recv.pktRecvCache + privRecvCacheSize))) {
        FILLP_LOGWAR("fillp_sock_id:%d, seqnum received = %u from the peer is not in the send window range = %u",
            FILLP_GET_SOCKET(pcb)->index, item->seqNum,
            (pcb->recv.seqNum + pcb->recv.pktRecvCache + privRecvCacheSize));

        FillpFreeBufItem(item);
        return;
    }

    if (FILLP_PKT_GET_DAT_WITH_OPTION(pktHdr->flag)) {
        if (FillpAnalysisDataOptions(pcb, item, subFlow) != ERR_OK) {
            FILLP_LOGWAR("fillp_sock_id:%d Failed to analysis data options.", FILLP_GET_SOCKET(pcb)->index);
            FillpFreeBufItem(item);
            return;
        }
    } else {
        item->dataOptLen = 0;
    }

#ifdef FILLP_SUPPORT_MP
    FILLP_INT ret = FillpMpDataInput(pcb, item);
    if (ret == ERR_OK) {
        return;
    }
#endif

    FillpProcessItemData(pcb, item, pktHdr);
}

static void ProcessPcbItem(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *buf, struct FillpPcbItem *pcbBuf,
    FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_CONST struct FillpPktHead *pktHdr = (struct FillpPktHead *)(void *)buf->p;
    if (pcbBuf != FILLP_NULL_PTR) {
        pcbBuf->rxTimeStamp = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        pcbBuf->frame = FILLP_NULL_PTR;
        UTILS_FLAGS_RESET(pcbBuf->flags);
        /* We can't use mem copy here , which will rewrite the buf->p */
        pcbBuf->buf.addr = buf->addr;
        pcbBuf->buf.len = buf->len;
        FillpErrorType err = memcpy_s(pcbBuf->buf.p, (FILLP_UINT32)(pcb->pktSize + FILLP_HLEN), buf->p,
            (FILLP_UINT32)(buf->len + FILLP_HLEN));
        if (err != EOK) {
            FILLP_LOGERR("fillp_do_input_pkt_type memcpy_s failed: %d, fillp_sock_id:%d",
                err, FILLP_GET_SOCKET(pcb)->index);
            return;
        }
        FillpDataInput(pcb, pcbBuf, subFlow);
    } else {
        struct SkipListNode *node;
        node = SkipListGetPop(&pcb->recv.recvList);
        struct FillpPcbItem *item = FILLP_NULL_PTR;
        FILLP_UINT32 lostSeqNum = pcb->recv.seqNum;
        if (node != FILLP_NULL_PTR) {
            item = (struct FillpPcbItem *)node->item;
            lostSeqNum = (item->seqNum - item->dataLen);
        }
        FILLP_LOGDTL("can not alloc recv buffer, drop it!!!!!,fillp_sock_id:%d, seqNum:%u, pktNum:%u, "
            "recv.seqNum:%u, lostSeqNum:%u, recvList:%u, recvBoxPlaceInOrder:%u, recvBox:%lu, "
            "mpRecvSize:%u, curItemCount:%u",
            FILLP_GET_SOCKET(pcb)->index, pktHdr->seqNum, pktHdr->pktNum, pcb->recv.seqNum, lostSeqNum,
            pcb->recv.recvList.nodeNum, pcb->recv.recvBoxPlaceInOrder.nodeNum,
            FillpQueueValidOnes(pcb->recv.recvBox), pcb->mpRecvSize, pcb->recv.curItemCount);
    }
}

static void FillpHdlDataInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *buf,
    FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_CONST struct FillpPktHead *pktHdr = (struct FillpPktHead *)(void *)buf->p;
    struct FillpPcbItem *pcbBuf = FILLP_NULL_PTR;
    int netconnState = NETCONN_GET_STATE(FILLP_GET_CONN(pcb));
    if ((netconnState != CONN_STATE_CLOSING) && (netconnState != CONN_STATE_CONNECTED)) {
        // Drop it silently
        FILLP_LOGDBG("not connected or connecting, drop it!!!!!");
        FillpDfxPktNotify(FILLP_GET_SOCKET(pcb)->index, FILLP_DFX_PKT_PARSE_FAIL, 1U);
        return;
    }

    (void)FillpMallocBufItem(pcb->recv.itemPool, (void **)&pcbBuf, FILLP_FALSE);
    if (pcbBuf == FILLP_NULL_PTR) {
        if (FillpAskMoreBufItem(pcb->recv.itemPool, FILLP_DYMM_INCREASE_STEP_RECV, FILLP_FALSE) > 0) {
            (void)FillpMallocBufItem(pcb->recv.itemPool, (void **)&pcbBuf, FILLP_FALSE);
            pcb->recv.curItemCount = (FILLP_UINT32)DYMP_GET_CUR_SIZE(pcb->recv.itemPool);
        }
    }

    if (pcbBuf == FILLP_NULL_PTR) {
        /* items inst recv cache are all using, try to replace the max seq item in recvList */
        struct FillpPcbItem *item = FILLP_NULL_PTR;
        struct SkipListNode *node = SkipListGetTail(&pcb->recv.recvList);
        if (node != FILLP_NULL_PTR) {
            item = (struct FillpPcbItem *)node->item;
        }
        if ((item != FILLP_NULL_PTR) && FillpNumIsbigger(item->seqNum, pktHdr->seqNum) &&
            FillpNumIsbigger(pktHdr->seqNum, pcb->recv.seqNum)) {
            item = (struct FillpPcbItem *)SkipListPopTail(&pcb->recv.recvList);
            UpdateRbbWhenDropRecvListTail(pcb, item);
            FillpSendNack(pcb, (FILLP_UINT32)(item->pktNum - 1), (FILLP_UINT32)(item->pktNum + 1));
            pcbBuf = item;
            FILLP_LOGDTL("replace big seq item, fillp_sock_id:%d, seqNum:%u replace seqNum:%u",
                FILLP_GET_SOCKET(pcb)->index, pktHdr->seqNum, item->seqNum);
        }
    }
    ProcessPcbItem(pcb, buf, pcbBuf, subFlow);
}

static int FillpCheckNackPacket(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p)
{
    /* We should check for minimum length because of optional parameter total length may be more, which can be added in
       future version of stack, current version just ignore optlen as none is defined */
    if (p->len < (FILLP_INT)(sizeof(struct FillpPktNackWithRandnum) - FILLP_HLEN)) {
        FILLP_LOGWAR("fillp_sock_id:%d, Invalid nack request, len = %d", FILLP_GET_SOCKET(pcb)->index, p->len);
        return -1;
    }

    FILLP_UINT8 connState = FILLP_GET_CONN_STATE(pcb);
    if ((CONN_STATE_CLOSING != connState) && (CONN_STATE_CONNECTED != connState)) {
        FILLP_LOGINF("netconn state not correct for NACK, state:%u", connState);
        return -1;
    }
    return 0;
}

IGNORE_OVERFLOW static int FillpCheckNackSeq(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct FillpPktHead *pktHdr,
    FILLP_CONST struct FillpSeqPktNum *seqPktNum)
{
    if (FillpNumIsbigger(pktHdr->seqNum, pcb->send.seqNum) ||
        FillpNumIsbigger(pcb->send.seqNum, (pktHdr->seqNum + pcb->send.pktSendCache))) {
        FILLP_LOGDTL("fillp_sock_id:%d Invalid NACK sequence number. seqNum = %u, pcb->send.seqNum = %u",
            FILLP_GET_SOCKET(pcb)->index, pktHdr->seqNum, pcb->send.seqNum);
        return -1;
    }

    /* use to ignore the redundant nack packet */
    if ((pcb->send.nackPktStartNum == seqPktNum->beginPktNum) &&
        (pcb->send.nackPktEndNum == seqPktNum->endPktNum)) {
        return -1;
    }
    return 0;
}

static void FillpNackInputTrace(FILLP_CONST struct FtSocket *sock, FILLP_CONST struct FillpPktNack *nack,
    FILLP_CONST struct FillpPktHead *pktHdr)
{
    struct FillpPktNack tmpNack;
    struct FillpPktHead *tmpHead = (struct FillpPktHead *)(void *)tmpNack.head;
    FillpTraceDescriptSt fillpTrcDesc;
    if ((sock != FILLP_NULL_PTR) && (sock->traceFlag >= FILLP_TRACE_DIRECT_NETWORK)) {
        /* Recovert the header to NETWORK byte order to provide indication */
        tmpHead->flag = FILLP_HTONS(pktHdr->flag);
        tmpHead->dataLen = FILLP_HTONS(pktHdr->dataLen);
        tmpHead->pktNum = FILLP_HTONL(pktHdr->pktNum);
        tmpHead->seqNum = FILLP_HTONL(pktHdr->seqNum);

        /* Below field is already in NETWORK byte order */
        tmpNack.lastPktNum = nack->lastPktNum;

        FILLP_LM_FILLPMSGTRACE_OUTPUT_WITHOUT_FT_TRACE_ENABLE_FLAG(FILLP_TRACE_DIRECT_NETWORK, sock->traceHandle,
            sizeof(struct FillpPktNack), sock->index, fillpTrcDesc, (FILLP_CHAR *)(&tmpNack));
    }
}

static void UpdateNackHistoryInterval(struct FillpNackHistoryStastics *nackHistory,
    FILLP_UINT32 lostPktGap, long long timestamp, long long interval)
{
    if (nackHistory->nackHistoryNum == 1) {
        nackHistory->historyMinLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = lostPktGap;
        nackHistory->historyMaxLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = lostPktGap;
        nackHistory->historyAvgLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = lostPktGap;
        return;
    }
    FILLP_UINT32 min = lostPktGap;
    FILLP_UINT32 max = lostPktGap;
    FILLP_ULLONG total = (FILLP_ULLONG)lostPktGap;
    FILLP_UINT32 intervalNum = 1;
    FILLP_LLONG nackHistoryNodeTs;
    FILLP_UINT32 i;
    for (i = 0; i < (nackHistory->nackHistoryNum - 1); i++) {
        nackHistoryNodeTs = nackHistory->nackHistoryArr[i].timestamp;
        if ((timestamp - nackHistoryNodeTs) <= interval) {
            total = (FILLP_ULLONG)(total + (FILLP_ULLONG)(nackHistory->nackHistoryArr[i].lostPktGap));
            intervalNum++;

            if (min > nackHistory->nackHistoryArr[i].lostPktGap) {
                min = nackHistory->nackHistoryArr[i].lostPktGap;
            }

            if (max < nackHistory->nackHistoryArr[i].lostPktGap) {
                max = nackHistory->nackHistoryArr[i].lostPktGap;
            }
        }
    }
    nackHistory->historyAvgLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = (FILLP_UINT32)(total / intervalNum);
    nackHistory->historyMaxLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = max;
    nackHistory->historyMinLostPktGap[NACK_HISTORY_BY_TIME_INDEX] = min;
}

static void FillpNackHistorySticsUpdate(struct FillpPcb *pcb, FILLP_UINT32 lostPktGap, FILLP_LLONG timestamp)
{
    struct FillpNackHistoryStastics *nackHistory = FILLP_NULL_PTR;
    if (lostPktGap == 0) {
        return;
    }

    nackHistory = &(pcb->statistics.nackHistory);
    if (nackHistory->nackHistoryNum < FILLP_NACK_HISTORY_NUM) {
        nackHistory->nackHistoryArr[nackHistory->nackHistoryNum].lostPktGap = lostPktGap;
        nackHistory->nackHistoryArr[nackHistory->nackHistoryNum].timestamp = timestamp;
        nackHistory->nackHistoryNum++;
    } else {
        FILLP_UINT32 i;
        FILLP_UINT32 next;
        for (i = 0; i < (FILLP_NACK_HISTORY_NUM - 1); i++) {
            next = i + 1;
            nackHistory->nackHistoryArr[i].lostPktGap = nackHistory->nackHistoryArr[next].lostPktGap;
            nackHistory->nackHistoryArr[i].timestamp = nackHistory->nackHistoryArr[next].timestamp;
        }
        nackHistory->nackHistoryArr[FILLP_NACK_HISTORY_NUM - 1].lostPktGap = lostPktGap;
        nackHistory->nackHistoryArr[FILLP_NACK_HISTORY_NUM - 1].timestamp = timestamp;
    }

    if (nackHistory->nackHistoryNum == 1) {
        nackHistory->historyAvgLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] = lostPktGap;
        nackHistory->historyMaxLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] = lostPktGap;
        nackHistory->historyMinLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] = lostPktGap;
    } else {
        FILLP_UINT32 i;
        FILLP_ULLONG total = (FILLP_ULLONG)0;
        FILLP_UINT32 min = lostPktGap;
        FILLP_UINT32 max = lostPktGap;

        for (i = 0; i < nackHistory->nackHistoryNum; i++) {
            if (min > nackHistory->nackHistoryArr[i].lostPktGap) {
                min = nackHistory->nackHistoryArr[i].lostPktGap;
            }

            if (max < nackHistory->nackHistoryArr[i].lostPktGap) {
                max = nackHistory->nackHistoryArr[i].lostPktGap;
            }
            total = (FILLP_ULLONG)(total + nackHistory->nackHistoryArr[i].lostPktGap);
        }
        nackHistory->historyAvgLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] =
            (FILLP_UINT32)(total / nackHistory->nackHistoryNum);
        nackHistory->historyMinLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] = min;
        nackHistory->historyMaxLostPktGap[NACK_HISTORY_BY_MEMBER_INDEX] = max;
    }

    /* we now use alg3, and 4 use in alg1, do not use in alg3, please ignore it */
    UpdateNackHistoryInterval(nackHistory, lostPktGap, timestamp,
        ((FILLP_LLONG)FILLP_INTERVAL_RATE) * (FILLP_LLONG)(pcb->statistics.pack.packInterval));

    FILLP_LOGDBG("fillp_sock_id:%d recv one nack, lost pkts gap:%u timestamp:%lld",
        FILLP_GET_SOCKET(pcb)->index, lostPktGap, timestamp);
}

static FILLP_INT FillpGetSeqFromPktSeqHash(FILLP_UINT32 pktNum, FILLP_CONST struct FillpHashLlist *mapList,
    struct FillpPcbItem **outItem)
{
    FILLP_UINT32 hashIndex = (FILLP_UINT32)(pktNum & mapList->hashModSize);
    struct Hlist *list = &mapList->hashMap[hashIndex];
    struct HlistNode *pos = HLIST_FIRST(list);
    struct FillpPcbItem *item = FILLP_NULL_PTR;

    while (pos != FILLP_NULL_PTR) {
        item = FillpPcbPktSeqMapNodeEntry(pos);

        if (item->pktNum == pktNum) {
            *outItem = item;
            return FILLP_OK;
        } else if (FillpNumIsbigger(item->pktNum, pktNum)) {
            return FILLP_ERR_VAL;
        }
        pos = pos->next;
    }

    return FILLP_ERR_VAL;
}

static FILLP_UINT32 ProtectLongLoopRun(struct FillpPcb *pcb, FILLP_UINT32 identifyGap,
    struct FillpSeqPktNum *seqPktNum, FILLP_INT *isUsed)
{
    FILLP_UINT32 pktIndex;
    FILLP_UINT32 protectLoopCounter;
    FILLP_UINT32 startLoop = seqPktNum->beginPktNum + 1;
    FILLP_UINT32 lostPktGap = 0;
    struct FillpSendPcb *sendPcb = &pcb->send;
    for (pktIndex = startLoop, protectLoopCounter = 0;
        (FillpNumIsbigger(seqPktNum->endPktNum, pktIndex)) && (protectLoopCounter <= identifyGap);
        pktIndex++, protectLoopCounter++) {
        /* Check if pktNum still in unAck table */
        struct FillpPcbItem *unackItem = FILLP_NULL_PTR;
        if (FillpGetSeqFromPktSeqHash(pktIndex, &sendPcb->pktSeqMap, &unackItem)) {
            continue; /* Not Found, skip it */
        }

        if (unackItem->seqNum <= seqPktNum->beginSeqNum) {
            FILLP_LOGBUTT("FILLP_UINT32, unackItem->seqNum: %u, beginSeqNum: %u",
                unackItem->seqNum, seqPktNum->beginSeqNum);
            continue;
        }

        /* Query Success , delete pkt-seq map */
        HlistDelNode(&unackItem->pktSeqMapNode);
        HlistDelNode(&unackItem->node);
        lostPktGap++;
        if (pcb->send.unackList.count > 0) {
            pcb->send.unackList.count--;
        }

        pcb->send.inSendBytes -= (FILLP_ULLONG)unackItem->dataLen;
        unackItem->infCount--;
        if (identifyGap > FILLP_MAX_LOST_NUM_FOR_REDUN) {
            UTILS_FLAGS_CLEAN(unackItem->flags, FILLP_ITEM_FLAGS_REDUNDANT);
        }
        if (SkipListInsert(&pcb->send.unrecvList, unackItem, &unackItem->skipListNode, FILLP_TRUE)) {
            InsertUnrecvListFail(pcb, unackItem);
            /* Inserting ack item to SkipList failed, skip and continue */
            continue;
        }

        pcb->send.unrecvRedunListBytes += unackItem->dataLen;
        unackItem->sendCount++;
        unackItem->resendTrigger = (FILLP_UINT8)FILLP_ITEM_RESEND_TRIGGER_HNACK;
        pcb->statistics.appFcStastics.periodSendLostPkts++;
        if (isUsed != FILLP_NULL_PTR) {
            *isUsed = 1;
        }
    }
    return lostPktGap;
}

/**
 * Query SEQNUM in unackList, move item to unrecvList if query success.Then delete pkt-seq map relation
 */
static void FillpNackInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p)
{
    struct FtSocket *ftSock = (struct FtSocket *)FILLP_GET_CONN(pcb)->sock;
    FILLP_UINT32 identifyGap = 0;
    struct FillpSeqPktNum seqPktNum;

    if (FillpCheckNackPacket(pcb, p) != 0) {
        FillpDfxPktNotify(ftSock->index, FILLP_DFX_PKT_PARSE_FAIL, 1U);
        return;
    }

    struct FillpPktNackWithRandnum *nackReq = (struct FillpPktNackWithRandnum *)(void *)p->p;
    struct FillpPktNack *nack = &nackReq->nack;

    /* Header fields are already converted in FillpDoInput, and hence here
       should not be converted again
    */
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)nack->head;
    seqPktNum.endPktNum = FILLP_NTOHL(nack->lastPktNum);
    seqPktNum.beginPktNum = pktHdr->pktNum;
    seqPktNum.beginSeqNum = pktHdr->seqNum;
    if (FillpCheckNackSeq(pcb, pktHdr, &seqPktNum) != 0) {
        return;
    }
    pcb->send.nackPktStartNum =  seqPktNum.beginPktNum;
    pcb->send.nackPktEndNum = seqPktNum.endPktNum;

    FILLP_LOGDBG("recv NACK sockId:%d,seqNum:%u,startPKTNum:%u,endPktNum:%u,gap:%u,unrecvList:%u,unackList:%u",
        FILLP_GET_SOCKET(pcb)->index, pktHdr->seqNum, pktHdr->pktNum, seqPktNum.endPktNum, seqPktNum.endPktNum -
        (seqPktNum.beginPktNum + 1), pcb->send.unrecvList.nodeNum, pcb->send.unackList.count);

    FillpNackInputTrace(ftSock, nack, pktHdr);
    FILLP_LOGDBG("recv NACK send seqnum = %u,send pkt = %u", pcb->send.seqNum, pcb->send.pktNum);
    FILLP_UINT32 startLoop = seqPktNum.beginPktNum + 1;
    if (FillpNumIsbigger(seqPktNum.endPktNum, startLoop)) {
        identifyGap = (seqPktNum.endPktNum - startLoop);
    } else {
        FILLP_LOGDTL("curPktNum(%u) is smaller than lastPktNum(%u)", seqPktNum.endPktNum, seqPktNum.beginPktNum);
        return;
    }

    if (identifyGap >= pcb->mpSendSize) {
        identifyGap = pcb->mpSendSize;
    }
    /* protection for LONG_LOOP_RUN issue */
    FILLP_UINT32 lostPktGap = ProtectLongLoopRun(pcb, identifyGap, &seqPktNum, FILLP_NULL);
    if (g_resource.flowControl.fecEnable) {
        FillpNackHistorySticsUpdate(pcb, lostPktGap, pcb->pcbInst->curTime);
    }
    if (pcb->send.unrecvList.nodeNum) {
        FillpEnableSendTimer(pcb);
    }
    if (FillpNumIsbigger(seqPktNum.beginSeqNum, pcb->send.maxAckNumFromReceiver)) {
        pcb->send.maxAckNumFromReceiver = seqPktNum.beginSeqNum;
    }
    pcb->statistics.debugPcb.nackRcv++;
#ifdef FILLP_SUPPORT_WIFI_RATE
    FillpFcNackInput(pcb, nack);
#endif
}

static int FillpNackInputSingle(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p,
    FILLP_CONST struct FillpPktSingleNack *nack, FILLP_UINT32 seqNum)
{
    FILLP_UINT32 identifyGap = 0;
    FILLP_UINT32 startLoop;
    FILLP_UINT32 lostPktGap = 0;
    FILLP_INT isUsed = 0;
    struct FillpSeqPktNum seqPktNum;

    FILLP_UNUSED_PARA(p);
    FILLP_UNUSED_PARA(seqNum);

    seqPktNum.beginPktNum = nack->startPktNum;
    seqPktNum.endPktNum = nack->endPktNum;
    seqPktNum.beginSeqNum = 0;

    startLoop = seqPktNum.beginPktNum + 1;
    if (FillpNumIsbigger(seqPktNum.endPktNum, startLoop)) {
        identifyGap = (seqPktNum.endPktNum - startLoop);
    } else {
        FILLP_LOGDTL("curPktNum(%u) is smaller than lastPktNum(%u)", seqPktNum.endPktNum, seqPktNum.beginPktNum);
        return 0;
    }

    if (identifyGap >= pcb->mpSendSize) {
        identifyGap = pcb->mpSendSize;
    }

    /* protection for LONG_LOOP_RUN issue */
    lostPktGap = ProtectLongLoopRun(pcb, identifyGap, &seqPktNum, &isUsed);

    if (g_resource.flowControl.fecEnable && (lostPktGap > 0)) {
        FillpNackHistorySticsUpdate(pcb, lostPktGap, pcb->pcbInst->curTime);
    }

    if (pcb->send.unrecvList.nodeNum > 0) {
        FillpEnableSendTimer(pcb);
    }

    return isUsed;
}

static void FillpNackTraceLog(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p,
    FILLP_UINT32 curNackPktNum, FILLP_CONST struct FtSocket *ftSock)
{
    struct FillpPktHistoryNack *historyNack = (struct FillpPktHistoryNack *)(void *)p->p;
    struct FillpPktHead *historyNackHead = (struct FillpPktHead *)historyNack->head;
    struct FillpPktHistoryNack traceHistoryNack;
    struct FillpPktHead *tmpHead = FILLP_NULL_PTR;
    FillpTraceDescriptSt fillpTrcDesc;
    FILLP_UINT32 i;
    FILLP_UINT32 traceMsgLen = (FILLP_UINT32)FILLP_HLEN;

    (void)memset_s(&traceHistoryNack, sizeof(struct FillpPktHistoryNack), 0,
            sizeof(struct FillpPktHistoryNack));
    tmpHead = (struct FillpPktHead *)(void *)traceHistoryNack.head;

    /* Recovert the header to NETWORK byte order to provide indication */
    tmpHead->flag = FILLP_HTONS(historyNackHead->flag);
    tmpHead->dataLen = FILLP_HTONS(historyNackHead->dataLen);
    tmpHead->pktNum = FILLP_HTONL(historyNackHead->pktNum);
    tmpHead->seqNum = FILLP_HTONL(historyNackHead->seqNum);

    /* If the curNackPktNum is less than the FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM, then
        the remaining elements in traceHistoryNack[i] is set to 0, user should consider these elements as void and
        ignore it
    */
    for (i = 0; i < curNackPktNum; i++) {
        (void)memcpy_s(&traceHistoryNack.nackArr[i], sizeof(struct FillpPktSingleNack),
            &(historyNack->nackArr[i]), sizeof(struct FillpPktSingleNack));
        traceMsgLen = (FILLP_UINT32)(traceMsgLen + sizeof(struct FillpPktSingleNack));
    }

    FILLP_LM_FILLPMSGTRACE_OUTPUT_WITHOUT_FT_TRACE_ENABLE_FLAG(FILLP_TRACE_DIRECT_NETWORK, ftSock->traceHandle,
        traceMsgLen, FILLP_GET_SOCKET(pcb)->index, fillpTrcDesc, (FILLP_CHAR *)(&traceHistoryNack));
}

static void FillpHistoryNackInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p)
{
    struct FillpPktSingleNack *singleNack = FILLP_NULL_PTR;
    FILLP_UINT32 i;
    struct FtSocket *ftSock = (struct FtSocket *)FILLP_GET_CONN(pcb)->sock;
    FILLP_UINT8 connState = FILLP_GET_CONN_STATE(pcb);

    if ((CONN_STATE_CLOSING != connState) && (CONN_STATE_CONNECTED != connState)) {
        FILLP_LOGWAR("netconn state not correct for History-NACK, state:%u", connState);
        return;
    }

    struct FillpPktHistoryNack * historyNack = (struct FillpPktHistoryNack *)(void *)p->p;
    struct FillpPktHead * historyNackHead = (struct FillpPktHead *)historyNack->head;
    FILLP_UINT32 seqNum = historyNackHead->seqNum;
    FILLP_UINT32 curNackPktNum = UTILS_MIN(historyNackHead->pktNum, FILLP_DEFAULT_HISTORY_NACK_PKT_NACK_NUM);

    if (p->len < (FILLP_INT)((sizeof(struct FillpPktSingleNack) * curNackPktNum) + sizeof(FILLP_LLONG))) {
        FILLP_LOGWAR("fillp_sock_id:%d Invalid NACK length. len = %d, nack length = %zu, nack_cnt = %u",
            FILLP_GET_SOCKET(pcb)->index, p->len,
            ((sizeof(struct FillpPktSingleNack) * curNackPktNum) + sizeof(FILLP_LLONG)), curNackPktNum);
        return;
    }

    if (FillpNumIsbigger(seqNum, pcb->send.seqNum) ||
        FillpNumIsbigger(pcb->send.seqNum, seqNum + pcb->send.pktSendCache)) {
        FILLP_LOGDTL("fillp_sock_id:%d Invalid NACK sequence number. seqNum = %u, pcb->send.seqNum = %u",
            FILLP_GET_SOCKET(pcb)->index, seqNum, pcb->send.seqNum);
        return;
    }

    if ((ftSock != FILLP_NULL_PTR) && (ftSock->traceFlag >= FILLP_TRACE_DIRECT_NETWORK)) {
        FillpNackTraceLog(pcb, p, curNackPktNum, ftSock);
    }

    for (i = 0; i < curNackPktNum; i++) {
        singleNack = &(historyNack->nackArr[i]);
        singleNack->endPktNum = FILLP_NTOHL(singleNack->endPktNum);
        singleNack->startPktNum = FILLP_NTOHL(singleNack->startPktNum);
        (void)FillpNackInputSingle(pcb, p, singleNack, seqNum);
    }

    if (FillpNumIsbigger(seqNum, pcb->send.maxAckNumFromReceiver)) {
        pcb->send.maxAckNumFromReceiver = seqNum;
    }

    pcb->statistics.debugPcb.nackRcv++;
}

static FILLP_BOOL FillpCheckPackInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p)
{
    FILLP_UINT8 connState = FILLP_GET_CONN_STATE(pcb);
    if ((connState != CONN_STATE_CLOSING) && (connState != CONN_STATE_CONNECTED)) {
        /* Changed the log level from WAR to INFO, because peer would have sent the outstanding
            packs at the time when local side connection is closed.
        */
        FILLP_LOGINF("netconn state not correct for PACK,state:%hhu", connState);
        return FILLP_FALSE;
    }
    /* We should check for minimum length because of optional parameter total length may be more, which can be added in
       future version of stack, current version just ignore optlen as none is defined */
    if (p->len < (FILLP_INT)(FILLP_PACK_MIN_LEN - FILLP_HLEN)) {
        FILLP_LOGWAR("fillp_sock_id:%d, Invalid pack request, len = %d", FILLP_GET_SOCKET(pcb)->index, p->len);
        return FILLP_FALSE;
    }
    return FILLP_TRUE;
}

static void FillpPackInputSendMsgTrace(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct FillpPktHead *pktHdr,
    FILLP_CONST struct FillpPktPack *pack)
{
    struct FtSocket *ftSock;
    FillpTraceDescriptSt fillpTrcDesc;

    ftSock = FILLP_GET_SOCKET(pcb);
    if (ftSock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is NULL");
        return;
    }

    if (ftSock->traceFlag >= FILLP_TRACE_DIRECT_NETWORK) {
        struct FillpPktPack tmpPack;
        struct FillpPktHead *tmpHead = (struct FillpPktHead *)(void *)tmpPack.head;
        FILLP_UINT16 traceMsgLen = sizeof(struct FillpPktPack);

        /* Recovert the header to NETWORK byte order to provide indication */
        tmpHead->flag = FILLP_HTONS(pktHdr->flag);
        tmpHead->dataLen = FILLP_HTONS(pktHdr->dataLen);
        tmpHead->pktNum = FILLP_HTONL(pktHdr->pktNum);
        tmpHead->seqNum = FILLP_HTONL(pktHdr->seqNum);

        /* Below field is already in NETWORK byte order */
        tmpPack.flag = pack->flag;
        tmpPack.pktLoss = pack->pktLoss;
        tmpPack.rate = pack->rate;
        tmpPack.oppositeSetRate = pack->oppositeSetRate;
        tmpPack.lostSeq = pack->lostSeq;
        tmpPack.bgnPktNum = pack->bgnPktNum;
        tmpPack.endPktNum = pack->endPktNum;
        tmpPack.optsOffset = pack->optsOffset;
        tmpPack.rcvListBytes = pack->rcvListBytes;
        tmpPack.owdPktSendTs = pack->owdPktSendTs;
        tmpPack.owdPackDelay = pack->owdPackDelay;
        tmpPack.queueingDelay = pack->queueingDelay;

        if ((FILLP_NTOHS(pack->flag) & FILLP_PACK_FLAG_WITH_RTT) &&
            (!(pktHdr->dataLen < (FILLP_PACK_MIN_LEN - FILLP_HLEN))) && (!pcb->rtt)) {
            tmpPack.reserved.rtt = pack->reserved.rtt;
        } else {
            tmpPack.reserved.rtt = 0;
        }

        if (traceMsgLen > (pktHdr->dataLen + (FILLP_UINT16)FILLP_HLEN)) {
            traceMsgLen = pktHdr->dataLen + (FILLP_UINT16)FILLP_HLEN;
        }

        FILLP_LM_FILLPMSGTRACE_OUTPUT_WITHOUT_FT_TRACE_ENABLE_FLAG(FILLP_TRACE_DIRECT_NETWORK, ftSock->traceHandle,
            (FILLP_UINT32)traceMsgLen, FILLP_GET_SOCKET(pcb)->index, fillpTrcDesc, (FILLP_CHAR *)(&tmpPack));
    }
}

IGNORE_OVERFLOW static FILLP_BOOL FillpCheckPackNumber(struct FillpPcb *pcb, struct FillpPktPack *pack,
    FILLP_UINT32 ackSeqNum, FILLP_UINT32 lostSeqNum)
{
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;
    if (FillpNumIsbigger(ackSeqNum, pcb->send.seqNum) ||
        FillpNumIsbigger(pcb->send.seqNum, (ackSeqNum + pcb->send.pktSendCache))) {
        FILLP_LOGERR("fillp_sock_id:%d, error:ack seqnum:%u send seqnum:%u, ackSeqNum:%u unSendList:%u, unRecvList:%u,"
            "unAckList:%u, itemWaitTokenLists:%u, redunList:%u, curItemCount:%u, mpSendSize:%u",
            FILLP_GET_SOCKET(pcb)->index, ackSeqNum, pcb->send.seqNum, pcb->send.ackSeqNum,
            pcb->send.unSendList.size, pcb->send.unrecvList.nodeNum, pcb->send.unackList.count,
            pcb->send.itemWaitTokenLists.nodeNum, pcb->send.redunList.nodeNum, pcb->send.curItemCount,
            pcb->mpSendSize);
        return FILLP_FALSE;
    }

    if (FillpNumIsbigger(pktHdr->pktNum, pcb->send.pktNum)) {
        FILLP_LOGDBG("error: ack pktnum =%u sendpktnum = %u", pktHdr->pktNum, pcb->send.pktNum);
        return FILLP_FALSE;
    }

    if (FillpNumIsbigger(ackSeqNum, lostSeqNum)) {
        FILLP_LOGERR("error: ackSeqNum:%u, lost pktnum:%u", ackSeqNum, lostSeqNum);
        return FILLP_FALSE;
    }

    FILLP_LOGDBG("fillp_sock_id:%d loss:%u,rate:%u,seq:%u,pkt:%u,flag:%u,oppRate:%u,lostSeq:%u",
        FILLP_GET_SOCKET(pcb)->index, FILLP_NTOHS(pack->pktLoss),
        FILLP_NTOHL(pack->rate), pktHdr->seqNum, pktHdr->pktNum,
        FILLP_NTOHS(pack->flag), FILLP_NTOHL(pack->oppositeSetRate), lostSeqNum);

    FILLP_LOGDTL("fillp_sock_id:%d, unSendList:%u,unackList:%u,unrecvList:%u, itemWaitTokenLists:%u, "
        "total:%u,curMemSize:%u,maxACKSeq:%u,ackSeqNum:%u,curSeq:%u",
        FILLP_GET_SOCKET(pcb)->index, pcb->send.unSendList.size, pcb->send.unackList.count,
        pcb->send.unrecvList.nodeNum, pcb->send.itemWaitTokenLists.nodeNum,
        (FILLP_UINT32)(pcb->send.unSendList.size + pcb->send.redunList.nodeNum + pcb->send.unackList.count +
        pcb->send.unrecvList.nodeNum + pcb->send.itemWaitTokenLists.nodeNum),
        pcb->send.curItemCount, pcb->send.maxAckNumFromReceiver, pcb->send.ackSeqNum, pcb->send.seqNum);
    return FILLP_TRUE;
}

static void FillpHandleAdhockWithLastFlag(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    FILLP_LLONG rtt, timeCost, quality;
    FILLP_UINT32 seq = pack->lostSeq;
    FILLP_UINT32 seqIndex = FILLP_UNACKLIST_HASHINDEX(seq, pcb);
    struct HlistNode *pos = FILLP_NULL_PTR;
    struct Hlist *list = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;

    list = &pcb->send.unackList.hashMap[seqIndex & pcb->send.unackList.hashModSize];
    pos = HLIST_TAIL(list);

    while (pos != FILLP_NULL_PTR) {
        item = FillpPcbEntry(pos);
        if (item->seqNum == seq) {
            timeCost = curTime - (FILLP_LLONG)item->appSendTimestamp;
            rtt = curTime - item->firstSendTimestamp;
            quality = curTime - FILLP_NTOHL(pack->reserved.timestamp);
            FILLP_LOGINF("cost. size: %u, time cost:%lld, rtt:%lld, network quality:%lld, seq:%u, ptsRecvAck:%ld",
                item->appSendSize, timeCost, rtt, quality, item->seqNum,
                (item->frame != FILLP_NULL_PTR) ? item->frame->info.timestamp : 0);
            FillpPrintFrameInfo(item->frame, FILLP_TRUE);
            return;
        }

        pos = (struct HlistNode *)(void *)pos->pprev;
        if (pos == &list->head) { // Back to the head, no more data
            pos = FILLP_NULL_PTR;
        }
    }
}

static void FillpHandleAdhocpackFlag(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    if (pack->flag & FILLP_PACK_FLAG_REQURE_RTT) {
        struct FillpPktPack tmpPack;
        struct FtSocket *ftSock = FILLP_NULL_PTR;

        (void)memset_s(&tmpPack, sizeof(tmpPack), 0, sizeof(tmpPack));
        tmpPack.rate = pcb->statistics.pack.periodRecvRate;
        tmpPack.oppositeSetRate = 0;
        tmpPack.flag = FILLP_NULL_NUM;
        tmpPack.flag |= FILLP_PACK_FLAG_ADHOC;
        tmpPack.flag |= FILLP_PACK_FLAG_WITH_RTT;
        tmpPack.pktLoss = 0;
        tmpPack.reserved.rtt = FILLP_NTOHL(pack->reserved.rtt);
        tmpPack.lostSeq = pcb->recv.seqNum;

        ftSock = FILLP_GET_SOCKET(pcb);
        pcb->adhocPackReplied = FILLP_TRUE;
        FillpBuildAndSendPack(pcb, ftSock, &tmpPack, sizeof(struct FillpPktPack) - FILLP_HLEN);
#ifdef FILLP_POWER_SAVE
        /* To be compatible with oldversion, We need to send PACK with NO_DATA_FLAG to trigger
        the peer to enter powersave. After version B062 FILLP_PACK_FLAG_POWER_SAVE is enabled,
        this trigger is no longer required */
        if (pcb->packState == FILLP_PACK_STATE_KEEP_ALIVE &&
            !(pack->flag & FILLP_PACK_FLAG_POWER_SAVE)) {
            (void)memset_s(&tmpPack, sizeof(tmpPack), 0, sizeof(tmpPack));

            /* Return value Indicates if we should send next PACK doesn't matter in this context */
            (void)FillpSendPack(pcb, &tmpPack, FILLP_FALSE);
        }
#endif
    }

    if (pack->flag & FILLP_PACK_FLAG_WITH_RTT) {
        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

        pack->reserved.rtt = FILLP_NTOHL(pack->reserved.rtt);
        /* rtt isn't much large, so only use the low 32bit is ok */
        pcb->statistics.appFcStastics.periodRtt =
            FILLP_UTILS_US2MS(((FILLP_UINT32)((FILLP_ULLONG)curTime & 0xFFFFFFFF) - pack->reserved.rtt));
        FILLP_LOGDBG("fillp_sock_id:%d, rtt = %u", FILLP_GET_SOCKET(pcb)->index,
            pcb->statistics.appFcStastics.periodRtt);
    }

    if (pcb->algFuncs.hdlPackFlag != FILLP_NULL_PTR) {
        pcb->algFuncs.hdlPackFlag(pcb, pack);
    }
}

static void FillpTryAckSendPcbByPackInfo(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT32 ackSeqNum, FILLP_UINT32 lostSeqNum)
{
    if (FillpNumIsbigger(ackSeqNum, pcb->send.ackSeqNum)) {
        if (FillpNumIsbigger(ackSeqNum, pcb->send.maxAckNumFromReceiver)) {
            pcb->send.maxAckNumFromReceiver = ackSeqNum;
            if (lostSeqNum != ackSeqNum) {
                FILLP_LOGDBG("fillp_sock_id:%d PACK: %u ~ %u, rate : %ukbps, Lost :%u unackcount:%u",
                    FILLP_GET_SOCKET(pcb)->index, ackSeqNum, lostSeqNum, pack->rate, pack->pktLoss,
                    FillpGetSendpcbUnackListPktNum(&(pcb->send)));
            }
        }
        FillpAckSendPcb(pcb, FILLP_MAXIMAL_ACK_NUM_LIMITATION);
#ifdef FILLP_POWER_SAVE
        FillpDisableRtoTimer(pcb);
        if (pcb->send.unackList.count > 0) {
            FillpEnableRtoTimer(pcb);
        }
#endif
    }
}

static FILLP_INT FillpAdhocPackSeqCheck(FILLP_UINT32 nowRecSeq, FILLP_UINT32 curSeq,
    FILLP_UINT32 lastSeq)
{
    if (curSeq == FRAME_INVALID_SEQ) {
        return FILLP_EINVAL;
    }
    if (lastSeq <= curSeq) {
        if (nowRecSeq <= lastSeq || nowRecSeq > curSeq) {
            return FILLP_EINVAL;
        }
    } else {
        if (nowRecSeq > FILLP_MAX_INT_VALUE || (nowRecSeq > curSeq && nowRecSeq <= lastSeq)) {
            return FILLP_EINVAL;
        }
    }
    return ERR_OK;
}

static FILLP_INT FillpAdhocPackFrameCheck(struct FillpPcb *pcb, FILLP_UINT32 nowRecSeq,
    FILLP_UINT32 nowRecCost)
{
    struct FillpFrameHandle *h = &pcb->frameHandle;
    if (FillpAdhocPackSeqCheck(nowRecSeq, h->curSendingSeq, h->lastFrameRecSeq) != ERR_OK) {
        FILLP_LOGERR("frame rtt is invalid now seq %u, send seq %u last seq %u", nowRecSeq,
            pcb->frameHandle.curSendingSeq, h->lastFrameRecSeq);
        return FILLP_EINVAL;
    }

    FILLP_LLONG curTime = pcb->pcbInst->curTime;
    if (curTime < h->firstUnackFrameSendTs || (((FILLP_ULLONG)curTime & 0xFFFFFFFF) -
        ((FILLP_ULLONG)(h->firstUnackFrameSendTs) & 0xFFFFFFFF)) < nowRecCost) {
        FILLP_LOGERR("rtt send time err: recvCost %u, cur time %lld, sendTs %lld",
            nowRecCost, curTime, h->firstUnackFrameSendTs);
        return FILLP_EINVAL;
    }
    h->lastFrameRecSeq = nowRecSeq;
    return ERR_OK;
}

/**
 * FrameRtt send msg to callback user function when recv ADHOC Pack
 */
static void FillpFrameRttEvtSend(struct FillpPcb *pcb,
    FillpPackOptionFrameRttInfo *rttInfo, struct FillpPktPack *pack)
{
    if (pcb->pcbInst == FILLP_NULL_PTR) {
        FILLP_LOGERR("pcb instance is null!");
        return;
    }
    struct FtSocket *sock = FILLP_NULL_PTR;
    FtEventCbkInfo event;
    FILLP_LLONG curTime = pcb->pcbInst->curTime;
    FILLP_LLONG owdRtt = 0;

    pack->owdPktSendTs = FILLP_NTOHL(pack->owdPktSendTs);
    pack->owdPackDelay = FILLP_NTOHL(pack->owdPackDelay);
    if (pack->owdPktSendTs != 0 && ((FILLP_ULLONG)curTime & 0xFFFFFFFF) >= pack->owdPktSendTs) {
        owdRtt = (FILLP_LLONG)((((FILLP_ULLONG)curTime & 0xFFFFFFFF) - pack->owdPktSendTs) -
            pack->owdPackDelay);
        if (owdRtt < 0) {
            FILLP_LOGERR("frame rtt owd is negative:%lld", owdRtt);
            return;
        }
        rttInfo->frameSeq = FILLP_NTOHL(rttInfo->frameSeq);
        rttInfo->recvCost = FILLP_NTOHL(rttInfo->recvCost);
        if (FillpAdhocPackFrameCheck(pcb, rttInfo->frameSeq, rttInfo->recvCost) != ERR_OK) {
            FILLP_LOGERR("AdhocPackFrameCheck fail!");
            return;
        }

        sock = FILLP_GET_SOCKET(pcb);
        (void)memset_s(&event, sizeof(FtEventCbkInfo), 0, sizeof(FtEventCbkInfo));
        event.evt = FT_EVT_FRAME_RTT;
        event.info.frameRttInfo.seq = rttInfo->frameSeq;
        event.info.frameRttInfo.rtt = (FILLP_UINT)(FILLP_ULLONG)owdRtt;
        event.info.frameRttInfo.recvCost = rttInfo->recvCost;
        /* we only need frame one way rtt = owdRtt / 2 */
        event.info.frameRttInfo.frameRtt = rttInfo->recvCost + (FILLP_UINT32)(owdRtt / 2);
        SockEventSend(sock, &event);
    } else {
        FILLP_LOGERR("frame rtt is negative owdPktSendTs:%u, curTime:%llu", pack->owdPktSendTs,
            ((FILLP_ULLONG)curTime & 0xFFFFFFFF));
    }
}

static FILLP_INT FillpHandlePackOptFrameRtt(struct FillpPcb *pcb, FILLP_UINT8 *buf,
    FILLP_UINT16 len, struct FillpPktPack *pack)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    if (!sock->rttFrameEventOn) {
        return ERR_OK;
    }

    if (len != sizeof(FillpPackOptionFrameRttInfo)) {
        FILLP_LOGERR("opt len is wrong:%hu", len);
        return FILLP_EINVAL;
    }

    FillpPackOptionFrameRttInfo *rtt = (FillpPackOptionFrameRttInfo *)buf;
    FillpFrameRttEvtSend(pcb, rtt, pack);
    return ERR_OK;
}

static void FillpHdlAdhocpack(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;

    if ((pack->flag & FILLP_PACK_FLAG_CAL_COST) != 0) {
        FillpHandleAdhockWithLastFlag(pcb, pack);
        if (pack->flag & FILLP_PACK_FLAG_OPTS) {
            (void)FillpHandlePackOpts(pcb, pack);
        }
        return;
    }

    FillpHandleAdhocpackFlag(pcb, pack);
    FillpTryAckSendPcbByPackInfo(pcb, pack, pktHdr->seqNum, pack->lostSeq);
}

static void FillpChangePackInterval(struct FillpPcb *pcb, FILLP_CONST struct FtSocket *sock,
    FILLP_CONST struct FillpPktPack *pack)
{
#ifdef FILLP_POWER_SAVE
    // This flag cannot really guarantee there is no data followed, With Power Save there is mechnism to
    // Enlarge the pack interval, So we don't changed the interval here
    pcb->statistics.pack.packInterval = pcb->statistics.pack.packIntervalBackup;
    (void)sock;
    (void)pack;
#else
    // It need to cancel if receiving any data from peer
    if (sock->resConf.common.enlargePackIntervalFlag && (pack->flag & FILLP_PACK_FLAG_NO_DATA_SEND)) {
        pcb->statistics.pack.packInterval = FILLP_NODATARECV_PACK_INTERVAL;
    } else {
        pcb->statistics.pack.packInterval = pcb->statistics.pack.packIntervalBackup;
    }
#endif
}

static FILLP_INT FillpHandlePackFlag(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;

    if ((pack->flag & FILLP_PACK_FLAG_WITH_RTT) && (!pcb->rtt)) {
        pack->reserved.rtt = FILLP_NTOHL(pack->reserved.rtt);
        pcb->rtt = pack->reserved.rtt;
        if (pcb->rtt > 0) {
            FillpAdjustFcParamsByRtt(pcb);
        }
    }

    if ((!pcb->statistics.pack.peerRtt) && (!(pack->flag & FILLP_PACK_FLAG_REQURE_RTT))) {
        pcb->statistics.pack.peerRtt = FILLP_TRUE;
    }

    if (pack->flag & FILLP_PACK_FLAG_PKT_NUM_SEG) {
        if (pktHdr->dataLen < (FILLP_PACK_NUM_SEG_LEN - FILLP_HLEN)) {
            FILLP_LOGWAR("fillp_sock_id:%d. It is wrong packet(with NUM_SEG flag).", FILLP_GET_SOCKET(pcb)->index);

            return -1; /* It is a wrong packet; */
        }
        pack->bgnPktNum = FILLP_NTOHL(pack->bgnPktNum);
        pack->endPktNum = FILLP_NTOHL(pack->endPktNum);
    }

    if (pack->flag & FILLP_PACK_FLAG_RCV_LIST_BYTES) {
        if (pktHdr->dataLen < (FILLP_PACK_RCV_LIST_BYTES_LEN - FILLP_HLEN)) {
            FILLP_LOGWAR("FillpPackInput: fillp_sock_id:%d. It is wrong packet(with NUM_SEG flag).",
                FILLP_GET_SOCKET(pcb)->index);

            return -1; /* It is a wrong packet; */
        }
        pack->rcvListBytes = FILLP_NTOHL(pack->rcvListBytes);
    }

    if (pack->flag & FILLP_PACK_FLAG_OWD) {
        if (pktHdr->dataLen < (FILLP_PACK_OWD_LEN - FILLP_HLEN)) {
            FILLP_LOGWAR("FillpPackInput: fillp_sock_id:%d. It is wrong packet(with OWD flag).",
                FILLP_GET_SOCKET(pcb)->index);

            return -1; /* It is a wrong packet; */
        }
        pack->owdPktSendTs = FILLP_NTOHL(pack->owdPktSendTs);
        pack->owdPackDelay = FILLP_NTOHL(pack->owdPackDelay);
        pack->queueingDelay = FILLP_NTOHL(pack->queueingDelay);
    }

    struct FtSocket *sock = (struct FtSocket *)FILLP_GET_CONN(pcb)->sock;
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is null");
        return -1;
    }
    FillpChangePackInterval(pcb, sock, pack);

    pcb->packTimerNode.interval = pcb->statistics.pack.packInterval;

    if (pcb->algFuncs.hdlPackFlag != FILLP_NULL_PTR) {
        pcb->algFuncs.hdlPackFlag(pcb, pack);
    }

    return ERR_OK;
}

static void FillpMoveOneNodeByRbb(struct FillpPcb *pcb, struct Hlist *list, FILLP_UINT32 beginSeq, FILLP_UINT32 endSeq)
{
    struct FillpHashLlist *unackList = &pcb->send.unackList;
    struct HlistNode *node = HLIST_FIRST(list);
    while (node != FILLP_NULL_PTR) {
        struct FillpPcbItem *unackItem = FillpPcbEntry(node);
        FILLP_LLONG gap;
        node = node->next;
        /* seqNum <= beginSeq */
        if (!FillpNumIsbigger(unackItem->seqNum, beginSeq)) {
            continue;
        }

        /* seqNum > endSeq */
        if (FillpNumIsbigger(unackItem->seqNum, endSeq)) {
            break;
        }

        /* gap < rto */
        gap = pcb->pcbInst->curTime - unackItem->lastSendTimestamp;
        if ((FILLP_ULLONG)gap < pcb->send.retransmitRto) {
            continue;
        }

        HlistDelNode(&unackItem->pktSeqMapNode);
        HlistDelete(list, &unackItem->node);
        if (unackList->count > 0) {
            unackList->count--;
        }

        pcb->send.inSendBytes -= (FILLP_ULLONG)unackItem->dataLen;
        unackItem->infCount--;
        if (SkipListInsert(&pcb->send.unrecvList, (void *)unackItem, &unackItem->skipListNode, FILLP_TRUE) !=
            ERR_OK) {
            InsertUnrecvListFail(pcb, unackItem);
            FILLP_LOGERR("fillp_sock_id:%d, Can't move %u to unrecvList from unackList !!!",
                FILLP_GET_SOCKET(pcb)->index, unackItem->seqNum);
            continue;
        }

        pcb->send.unrecvRedunListBytes += unackItem->dataLen;
        unackItem->sendCount++;
        unackItem->resendTrigger = (FILLP_UINT8)FILLP_ITEM_RESEND_TRIGGER_PACK;
        pcb->statistics.appFcStastics.periodSendLostPkts++;
    }
}

static void FillpMovUnackToUnrecvByRbb(struct FillpPcb *pcb, FILLP_UINT32 beginSeq, FILLP_UINT32 endSeq)
{
    struct Hlist *list = FILLP_NULL_PTR;
    struct FillpHashLlist *unackList = &pcb->send.unackList;
    FILLP_UINT32 beginHashIndex;
    FILLP_UINT32 endHashIndex;
    FILLP_UINT32 loopCount;
    FILLP_UINT32 i, hashIndex;

    /* endSeq > pcb->send.seqNum or endSeq <= pcb->send.maxAckNumFromReceiver */
    if ((!FillpNumIsbigger(endSeq, beginSeq)) || FillpNumIsbigger(endSeq, pcb->send.seqNum) ||
        FillpNumIsbigger(pcb->send.maxAckNumFromReceiver, beginSeq)) {
        return;
    }

    beginHashIndex = FILLP_UNACKLIST_HASHINDEX(beginSeq, pcb);
    endHashIndex = FILLP_UNACKLIST_HASHINDEX(endSeq, pcb);
    loopCount = (FILLP_UINT32)((endHashIndex + unackList->size - beginHashIndex) & unackList->hashModSize);
    if ((endSeq - beginSeq) / FILLP_UNACK_HASH_MOD >= unackList->size) {
        loopCount = unackList->size;
    }

    for (i = 0; i <= loopCount; i++) {
        hashIndex = (FILLP_UINT32)((i + beginHashIndex) & unackList->hashModSize);
        list = &unackList->hashMap[hashIndex];
        FillpMoveOneNodeByRbb(pcb, list, beginSeq, endSeq);
    }

    if (pcb->send.unrecvList.nodeNum > 0) {
        FillpEnableSendTimer(pcb);
    }
}

static FILLP_INT FillpHandlePackOptHrbb(struct FillpPcb *pcb, FILLP_UINT8 *buf, FILLP_UINT16 len)
{
    FILLP_UINT32 rbb[FILLP_BUBBLE_SEQ_NUM];
    FILLP_UINT32 beginSeq;
    FILLP_UINT32 endSeq;
    FILLP_UINT16 offset = 0;
    FILLP_UINT16 rbbCount = len / ((FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH);
    FillpErrorType err;

    if ((((FILLP_UINT32)rbbCount * FILLP_BUBBLE_SEQ_LENGTH) != (FILLP_UINT32)len) ||
        (rbbCount > FILLP_DEFAULT_PACK_HRBB_LIST_MAX_CNT)) {
        FILLP_LOGERR("fillp_sock_id:%d, pack hrbb option with wrong len %u", FILLP_GET_SOCKET(pcb)->index, len);
        return FILLP_EINVAL;
    }

    while (rbbCount > 0) {
        if (len < ((FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH)) {
            break;
        }

        err = memcpy_s(&rbb[0], sizeof(rbb), &buf[offset], FILLP_BUBBLE_SEQ_LENGTH);
        if (err != EOK) {
            FILLP_LOGERR("fillp_sock_id:%d, fillp_handle_pack_opt_hrbb memcpy_s rbb failed:%d",
                FILLP_GET_SOCKET(pcb)->index, err);
            return FILLP_ERR_VAL;
        }
        offset += (FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH;
        len -= (FILLP_UINT16)FILLP_BUBBLE_SEQ_LENGTH;
        rbbCount--;
        beginSeq = FILLP_NTOHL(rbb[0]);
        endSeq = FILLP_NTOHL(rbb[1]);

        FillpMovUnackToUnrecvByRbb(pcb, beginSeq, endSeq);
    }

    return ERR_OK;
}

static FILLP_INT FillpPackOptsCheck(FILLP_CONST struct FillpPcb *pcb,
    struct FillpPktPack *pack, FILLP_UINT16 dataLen)
{
    if (dataLen <= (FILLP_PACK_OPTS_OFFSET_LEN - FILLP_HLEN)) {
        FILLP_LOGWAR("FillpPackInput: fillp_sock_id:%d. It is wrong packet(with OPTS flag).",
            FILLP_GET_SOCKET(pcb)->index);

        return FILLP_EINVAL; /* It is a wrong packet; */
    }

    pack->optsOffset = FILLP_NTOHS(pack->optsOffset);
    if ((pack->optsOffset < (FILLP_UINT16)FILLP_PACK_OPTS_OFFSET_LEN) ||
        (pack->optsOffset >= (dataLen + FILLP_HLEN))) {
        FILLP_LOGERR("fillp_sock_id:%d, pack option optsOffset wrong %u",
            FILLP_GET_SOCKET(pcb)->index, pack->optsOffset);
        return FILLP_EINVAL;
    }

    return ERR_OK;
}

static FILLP_INT FillpHandlePackOpts(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    FILLP_UINT8 *optAddr = FILLP_NULL_PTR;
    FillpPackOption *opt = FILLP_NULL_PTR;
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;
    FILLP_UINT32 optsLen;
    FILLP_UINT32 curOptLen;
    FILLP_INT err = ERR_OK;

    if (FillpPackOptsCheck(pcb, pack, pktHdr->dataLen) != ERR_OK) {
        return FILLP_EINVAL;
    }

    optsLen = pktHdr->dataLen + FILLP_HLEN_U - pack->optsOffset;
    optAddr = (FILLP_UINT8 *)((void *)pack) + pack->optsOffset;
    while (optsLen >= (FILLP_UINT32)FILLP_PACK_OPT_HLEN) {
        opt = (FillpPackOption *)optAddr;
        opt->len = FILLP_NTOHS(opt->len);
        curOptLen = (FILLP_UINT32)opt->len + FILLP_PACK_OPT_HLEN;
        if (curOptLen > optsLen) {
            FILLP_LOGERR("fillp_sock_id:%d, current pack option length illegal, optLen %u > remain optsLen %u",
                FILLP_GET_SOCKET(pcb)->index, curOptLen, optsLen);
            err = FILLP_EINVAL;
            break;
        }

        switch (opt->type) {
            case FILLP_PACK_OPT_HRBB:
                err = FillpHandlePackOptHrbb(pcb, &opt->value[0], opt->len);
                break;
#ifdef FILLP_SUPPORT_BW_DET
            case FILLP_PACK_OPT_PKT_IVAR:
                err = FillpBwDetHandlePackOptPktIvar(pcb, &opt->value[0], opt->len);
                break;
#endif
            case FILLP_PACK_OPT_FRAME_RTT:
                err = FillpHandlePackOptFrameRtt(pcb, &opt->value[0], opt->len, pack);
                break;
            default:
                break; /* for downward compatibility, here should not think as an error when no option type to match */
        }

        if (err != ERR_OK) {
            break;
        }
        optAddr += curOptLen;
        optsLen -= curOptLen;
    }

    return err;
}

static void MoveUnackToUnrecvByPackInfo(struct FillpPcb *pcb, const struct FtSocket *sock,
    FILLP_UINT32 ackSeqNum, FILLP_UINT32 lostSeqNum)
{
    /* for leibniz and gts FILLP_RETRANSMIT_CMP_TIME_EXT is 0, packet item resend is controlled by pack cnt with same
     * ackSeqNum */
    if (g_resource.retransmitCmpTime) {
        FillpMoveUnackToUnrecv(ackSeqNum, lostSeqNum, pcb, FILLP_TRUE);
        return;
    }

    if (ackSeqNum == pcb->send.lastPackAckSeq) {
        FILLP_UINT8 cmp_threshold = pcb->send.packMoveToUnrecvThreshold;
        if (sock->resConf.common.fecRedundancyLevel == FILLP_FEC_REDUNDANCY_LEVEL_MID) {
            if (cmp_threshold > 1) {
                cmp_threshold = (FILLP_UINT8)(cmp_threshold - 1);
            }
        }

        pcb->send.packSameAckNum++;
        if (pcb->send.packSameAckNum >= cmp_threshold) {
            FillpMoveUnackToUnrecv(ackSeqNum, lostSeqNum, pcb, FILLP_TRUE);
            pcb->send.packSameAckNum = 0;
        }
    } else {
        pcb->send.lastPackAckSeq = ackSeqNum;
        pcb->send.packSameAckNum = 0;
    }
}

static void FillpPackInputLog(FILLP_CONST struct FillpPcb *pcb)
{
    FILLP_LOGDBG("fillp_sock_id:%d nackSend:%u,nackFailed:%u,nackRcv:%u,packSend:%u,packFailed:%u,packRcv:%u",
        FILLP_GET_SOCKET(pcb)->index, pcb->statistics.debugPcb.nackSend, pcb->statistics.debugPcb.nackFailed,
        pcb->statistics.debugPcb.nackRcv, pcb->statistics.debugPcb.packSend, pcb->statistics.debugPcb.packFailed,
        pcb->statistics.debugPcb.packRcv);

    FILLP_LOGDBG("fillp_sock_id:%d totalSend:%u,total_send_fail:%u,total_send_success:%u,"
        "totalSendBytes:%u totalRetryed:%u",
        FILLP_GET_SOCKET(pcb)->index, pcb->statistics.traffic.totalSend, pcb->statistics.traffic.totalSendFailed,
        pcb->statistics.traffic.totalSend - pcb->statistics.traffic.totalSendFailed,
        pcb->statistics.traffic.totalSendBytes, pcb->statistics.traffic.totalRetryed);

    FILLP_LOGDBG("fillp_sock_id:%d packIntervalSendPkt:%u,total_recv_bytes:%u,self_period_recv_rate:%u,"
        "last_Pack_input_time:%lld",
        FILLP_GET_SOCKET(pcb)->index, pcb->statistics.debugPcb.packIntervalSendPkt,
        pcb->statistics.traffic.totalRecved, pcb->statistics.pack.periodRecvRate,
        pcb->statistics.debugPcb.packRecvedTimeInterval);

    FILLP_LOGDBG("fillp_sock_id:%d After_Pack_input, unackList:%u,unrecvList:%u, itemWaitTokenLists:%u",
        FILLP_GET_SOCKET(pcb)->index, pcb->send.unackList.count, pcb->send.unrecvList.nodeNum,
        pcb->send.itemWaitTokenLists.nodeNum);
}

static void FillpCalFcAppSendStastics(struct FillpPcb *pcb, FILLP_LLONG curTime)
{
    if (pcb->packRecvTimestamp == 0) {
        return;
    }
    struct FillAppFcStastics *appFcStastics = &pcb->statistics.appFcStastics;
    if ((appFcStastics->periodSendPkts == 0) ||
        (appFcStastics->periodSendPkts < appFcStastics->periodSendLostPkts)) {
        appFcStastics->periodSendPktLossHighPrecision = 0;
    } else {
        appFcStastics->periodSendPktLossHighPrecision = appFcStastics->periodSendLostPkts *
            FILLP_RECV_PKT_LOSS_H_PERCISION * FILLP_RECV_PKT_LOSS_MAX / appFcStastics->periodSendPkts;
    }

    if (curTime > pcb->packRecvTimestamp) {
        appFcStastics->periodSendRateBps =
            (FILLP_ULLONG)((appFcStastics->periodSendBits * FILLP_UTILS_MS2US(FILLP_ONE_SECOND)) /
            (FILLP_ULLONG)(curTime - pcb->packRecvTimestamp));
    }

    appFcStastics->periodSendLostPkts = 0;
    appFcStastics->periodSendPkts = 0;
    appFcStastics->periodSendBits = 0;
    FILLP_LOGDBG("fillp_sock_id:%d periodSendRate: <%llu>, period_send_pkt_loss: %u",
        FILLP_GET_SOCKET(pcb)->index, appFcStastics->periodSendRateBps,
        appFcStastics->periodSendPktLossHighPrecision);
}

static void FillpPackInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p)
{
    struct FillpPktPack *pack = FILLP_NULL_PTR;
    struct FillpPktHead *pktHdr = FILLP_NULL_PTR;
    FILLP_UINT32 ackSeqNum;
    FILLP_UINT32 lostSeqNum;

    if (FillpCheckPackInput(pcb, p) == FILLP_FALSE) {
        return;
    }

    /* Header fields are already converted in FillpDoInput, and hence here
       should not be converted again
    */
    pack = (struct FillpPktPack *)(void *)p->p;
    pktHdr = (struct FillpPktHead *)pack->head;
    pack->flag = FILLP_NTOHS(pack->flag);
    ackSeqNum = pktHdr->seqNum;
    pack->lostSeq = FILLP_NTOHL(pack->lostSeq);
    lostSeqNum = pack->lostSeq;
    if (FillpCheckPackNumber(pcb, pack, ackSeqNum, lostSeqNum) == FILLP_FALSE) {
        return;
    }

    /* send pack message maintenance info */
    FillpPackInputSendMsgTrace(pcb, pktHdr, pack);

    pack->pktLoss = FILLP_NTOHS(pack->pktLoss);
    pack->rate = FILLP_NTOHL(pack->rate);
    pack->oppositeSetRate = FILLP_NTOHL(pack->oppositeSetRate);
#ifdef FILLP_SUPPORT_WIFI_RATE
    pcb->peerWifiRate = pack->oppositeSetRate;
#endif

    if (pack->flag & FILLP_PACK_FLAG_ADHOC) {
        FILLP_LOGDBG("Adhoc Pack, ackSeqNum:%u, flag:%u", ackSeqNum, pack->flag);
        FillpHdlAdhocpack(pcb, pack);
        return;
    }

    if (FillpHandlePackFlag(pcb, pack) != ERR_OK) {
        return;
    }

    FillpTryAckSendPcbByPackInfo(pcb, pack, ackSeqNum, lostSeqNum);

    if (pack->flag & FILLP_PACK_FLAG_OPTS) {
        if (FillpHandlePackOpts(pcb, pack) != ERR_OK) {
            return;
        }
    }

#ifdef FILLP_SUPPORT_BW_DET
    FillpBwDetUpdateRateInfo(pcb, pack->rate);
#endif

    /* move item from unack list to unrecv list by the lostSeqNum */
    MoveUnackToUnrecvByPackInfo(pcb, FILLP_GET_SOCKET(pcb), ackSeqNum, lostSeqNum);
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    FillpCalFcAppSendStastics(pcb, curTime);
    pcb->statistics.debugPcb.packRcv++;
    pcb->packRecvTimestamp = curTime;
    FillpPackInputLog(pcb);
    FillpFcPackInput(pcb, pack);
}

#ifdef FILLP_SUPPORT_MP
static void FillpCtrlInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *p,
    FILLP_CONST struct SpungeSubFlow *subFlow)
{
    struct FillpPktCtrl *ctrl = (struct FillpPktCtrl *)(void *)p->p;
    struct FillpPktHead *pktHdr = (struct FillpPktHead *)ctrl->head;

    if (pktHdr->dataLen < (FILLP_INT)(sizeof(struct FillpPktCtrl) - FILLP_HLEN)) {
        FILLP_LOGERR("the ctrl len is too small. len:%d", p->len);
        return;
    }

    if (FillpNumIsbigger(pktHdr->seqNum, pcb->send.seqNum) ||
        FillpNumIsbigger(pcb->send.seqNum, pktHdr->seqNum + pcb->send.pktSendCache)) {
        FILLP_LOGDTL("fillp_sock_id:%d Invalid Ctrl sequence number. seqNum = %u, pcb->send.seqNum = %u",
            FILLP_GET_SOCKET(pcb)->index, pktHdr->seqNum, pcb->send.seqNum);
        return;
    }

    ctrl->type = FILLP_NTOHS(ctrl->type);
    ctrl->flags = FILLP_NTOHS(ctrl->flags);

    if (ctrl->type == FILLP_CTRL_TYPE_MP) {
        FILLP_CHAR *buf = p->p + sizeof(struct FillpPktCtrl);
        FILLP_UINT16 len = (FILLP_UINT16)(pktHdr->dataLen - sizeof(struct FillpPktCtrl) + FILLP_HLEN);
        FillpMpAptCtrlRecv(pcb, subFlow, buf, len);
        return;
    }
}
#endif

static void FillpHdlConnect(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *buf, struct SpungeInstance *inst,
    FILLP_UINT16 flag)
{
    switch (flag) {
        case FILLP_PKT_TYPE_CONN_REQ:
#ifdef FILLP_SERVER_SUPPORT
            FillpConnReqInput(pcb, buf);
#else
            FILLP_LOGINF("FILLP_SERVER_SUPPORT is NOT enabled and received conn_req packet from peer "
                         "fillp_sock_id:%d", FILLP_GET_SOCKET(pcb)->index);
#endif
            break;
        case FILLP_PKT_TYPE_CONN_REQ_ACK:
            FillpConnReqAckInput(pcb, buf);
            break;
        case FILLP_PKT_TYPE_CONN_CONFIRM:
#ifdef FILLP_SERVER_SUPPORT
            FillpConnConfirmInput(pcb, buf, inst);
#else
            FILLP_LOGDBG("FILLP_SERVER_SUPPORT is NOT enabled and received conn_confirm packet from peer "
                         "fillp_sock_id:%d", FILLP_GET_SOCKET(pcb)->index);
#endif
            break;
        case FILLP_PKT_TYPE_CONN_CONFIRM_ACK:
            /*
                client sends connection request
                server directly sends CONFIRM ACK

                Our fillp server cannot do this. attacker does this .

                --- At client side, if we have not sent CONFIRM and get the CONFIRM ACK
                    then silently discard the message. We will not close the socket
                    here, socket close will happen when connectTimeout is expired.
            */
            if (FILLP_CLIENT_FOUR_HANDSHAKE_STATE_CONFIRM_SENT == FILLP_GET_CONN(pcb)->clientFourHandshakeState) {
                FillpConnConfirmAckInput(pcb, buf);
            }
            break;
        default:
            break;
    }
}

static void FillpDoInputPktType(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *buf, struct SpungeInstance *inst,
    FILLP_UINT16 flag, FILLP_CONST struct SpungeSubFlow *subFlow)
{
    FILLP_BOOL validPkt = FILLP_TRUE;
    switch (flag) {
        case FILLP_PKT_TYPE_DATA:
            FillpHdlDataInput(pcb, buf, subFlow);
            break;
        case FILLP_PKT_TYPE_NACK:
            FillpNackInput(pcb, buf);
            break;
        case FILLP_PKT_TYPE_HISTORY_NACK:
            FillpHistoryNackInput(pcb, buf);
            break;
        case FILLP_PKT_TYPE_PACK:
            FillpPackInput(pcb, buf);
            break;
        case FILLP_PKT_TYPE_FIN: {
            FILLP_BOOL pcbFreed = FILLP_FALSE;
            FillpFinInput(pcb, buf, &pcbFreed);
            /* If PCB is freed then no need to update stats */
            if (pcbFreed) {
                validPkt = FILLP_FALSE;
            }
            break;
        }
#ifdef FILLP_SUPPORT_MP
        case FILLP_PKT_TYPE_CTRL:
            FillpCtrlInput(pcb, buf, subFlow);
            break;
#endif
        default:
            FillpHdlConnect(pcb, buf, inst, flag);
            validPkt = FILLP_FALSE;
            break;
    }
    if (validPkt) {
        pcb->statistics.keepAlive.lastRecvTime = pcb->pcbInst->curTime;
    }
}

void FillpDoInput(struct FillpPcb *pcb, FILLP_CONST struct NetBuf *buf, struct SpungeInstance *inst,
    FILLP_CONST struct SpungeSubFlow *subFlow)
{
    struct FillpPktHead *head = (struct FillpPktHead *)(void *)buf->p;
    FillpTraceDescriptSt fillpTrcDesc;
    struct FtSocket *ftSock = FILLP_GET_SOCKET(pcb);
    FILLP_UCHAR packetType;

    if (ftSock->traceFlag >= FILLP_TRACE_DIRECT_NETWORK) {
        /* Check for DATA message and all other fillp-control mesasge which has
           only header as the message and provide indication

           IMPORTANT: DATA message check SHOULD be the first check considering performance
           aspect, otherwise it results in multiple OR condition check
        */
        packetType = (FILLP_UCHAR)FILLP_PKT_GET_TYPE(FILLP_NTOHS(head->flag));
        if (packetType == FILLP_PKT_TYPE_DATA) {
            struct FillpPktHead tmpHead;

            tmpHead.dataLen = head->dataLen;
            tmpHead.flag = head->flag;
            tmpHead.pktNum = head->pktNum;
            tmpHead.seqNum = head->seqNum;

            FILLP_LM_FILLPMSGTRACE_OUTPUT_WITHOUT_FT_TRACE_ENABLE_FLAG(FILLP_TRACE_DIRECT_NETWORK,
                ftSock->traceHandle, FILLP_HLEN, ftSock->index, fillpTrcDesc, (FILLP_CHAR *)&tmpHead);
        }
    }

    /* convert pkt head structure from network to hex format */
    head->flag = FILLP_NTOHS(head->flag);
    head->dataLen = FILLP_NTOHS(head->dataLen);
    head->pktNum = FILLP_NTOHL(head->pktNum);
    head->seqNum = FILLP_NTOHL(head->seqNum);

    FILLP_PKT_SIMPLE_LOG(ftSock->index, head, FILLP_DIRECTION_RX);

    if (buf->len > (FILLP_INT)pcb->pktSize) {
        /* format specifier %zu is used for size_t variable */
        FILLP_LOGINF("FillpDoInput: recv buffer length incorrect, dataLen = %d is greater than pktSize = %zu,"
                     "flag:%u, pktNum:%u, seqNum:%u",
                     buf->len, pcb->pktSize, head->flag, head->pktNum, head->seqNum);
        FillpDfxPktNotify(ftSock->index, FILLP_DFX_PKT_PARSE_FAIL, 1U);
        return;
    }

    if ((FILLP_INT)head->dataLen > buf->len) {
        FILLP_LOGINF("FillpDoInput: fillp_sock_id:%d protocol head incorrect. "
                     "dataLen = %u greater than buflen = %d, flag:%u, pktNum:%u, seqNum:%u",
                     ftSock->index, head->dataLen, buf->len, head->flag, head->pktNum, head->seqNum);
        FillpDfxPktNotify(ftSock->index, FILLP_DFX_PKT_PARSE_FAIL, 1U);
        return;
    }

    FillpDoInputPktType(pcb, buf, inst, (FILLP_UINT16)FILLP_PKT_GET_TYPE(head->flag), subFlow);
}

#ifdef __cplusplus
}
#endif
