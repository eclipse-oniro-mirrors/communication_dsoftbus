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

#include "fillp_frame.h"
#include "fillp_common.h"
#include "sockets.h"
#include "spunge_assist_msg_box.h"

#define FRAME_KEEP_CNT_MAX 99

#define FRAME_VIDEO_FRAME_TYPE_STR(_type) (((_type) == VIDEO_I) ? "I" : (((_type) == VIDEO_P_KEY) ? "KP" : "P"))
/* If the frame interval is greater than 100ms, video frame freezing occurs.
   When the number of sent frames is limited, to prevent frame freezing caused by PACK loss or delay,
   the PACK interval threshold is set to 80ms. */
#define FRAME_EVT_RECV_PACK_INTERVAL  (80 * 1000)

#ifdef __cplusplus
extern "C" {
#endif

static void FillpFrameCheckSemThreshold(struct FillpFrameHandle *h);
static void FillpFrameDelAllFrame(struct FillpFrameHandle *h);
typedef FILLP_INT (*FrameItemFilter)(struct FillpFrameItem *frame, FILLP_UINT32 startSeq,
    FILLP_UINT32 endSeq, FILLP_INT level);

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
static FILLP_UINT32 FillpFrameGetRealTimeUs(void);
#endif

FILLP_INT FillpFrameInit(struct FillpPcb *pcb)
{
    FILLP_INT ret;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    struct FillpFrameHandle *h = &pcb->frameHandle;

    (void)memset_s(h, sizeof(struct FillpFrameHandle), 0, sizeof(struct FillpFrameHandle));
    HLIST_INIT(&h->frameList);
    h->curSendingSeq = FRAME_INVALID_SEQ;
    ret = SYS_ARCH_SEM_INIT(&h->frameBlockSem, 0);
    if (ret != ERR_OK) {
        return ERR_NORES;
    }

    h->keyFrameMode = sock->keyFrameMode;
    h->frameInfoFeedback = sock->frameInfoFeedback;
    h->frameKeepNumDefault = sock->frameKeepNumDefault;
    h->dropFramesUntilNewIFrame = sock->dropFramesUntilNewIFrame;

    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameCnt, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemTotal, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->sendFrameCnt, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->sendFrameThreshold, 0);

#ifdef FILLP_SUPPORT_MP
    h->curFrame.mp.pre = &h->curFrame.mp.stats[0];
    h->curFrame.mp.cur = &h->curFrame.mp.stats[1];
#endif
    return ERR_OK;
}

void FillpFrameDeinit(struct FillpFrameHandle *h)
{
    (void)SYS_ARCH_SEM_DESTROY(&h->frameBlockSem);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameCnt, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemTotal, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->sendFrameCnt, 0);
    (void)SYS_ARCH_ATOMIC_SET(&h->sendFrameThreshold, 0);
}

static inline void FillpFrameItemHold(struct FillpFrameItem *frameItem)
{
    FILLP_INT refCnt = SYS_ARCH_ATOMIC_INC(&frameItem->refCnt, 1);
    FILLP_LOGDBG("item refcnt: %d, seq: %d", refCnt, frameItem->info.seqNum);
}

void FillpFrameItemPut(struct FillpFrameItem *frameItem)
{
    if (frameItem != FILLP_NULL_PTR) {
        if (SYS_ARCH_ATOMIC_DEC_AND_TEST(&frameItem->refCnt)) {
            FILLP_LOGDBG("free frame item of seq: %d", frameItem->info.seqNum);
            SpungeFree(frameItem, SPUNGE_ALLOC_TYPE_CALLOC);
        }
    }
}

static void FillpFrameItemInitWithExtInfo(FILLP_CONST struct FtFrameInfoExt *info,
    struct FillpFrameItem *frameItem)
{
    FILLP_UINT32 i;
    FILLP_UINT32 cnt = info->cnt;

    if (info->ext == FILLP_NULL_PTR) {
        return;
    }

    for (i = 0; i < cnt; i++) {
        if ((info->ext[i].type == FT_FRAME_INFO_FRAME_KEEP_NUM) && (info->ext[i].value > 0)
            && (info->ext[i].value < FRAME_KEEP_CNT_MAX)) {
            frameItem->frameKeepCnt = (FILLP_UINT16)info->ext[i].value;
            FILLP_LOGDBG("keep frame count %hu", frameItem->frameKeepCnt);
        }
    }
}

FILLP_BOOL FillpFrameReqWithSem(FILLP_CONST struct FtSocket *sock,
    struct FillpFrameItem *frame, FILLP_UINT32 dontWait)
{
    FILLP_INT err;
    struct FillpFrameHandle *h = &sock->netconn->pcb->fpcb.frameHandle;

    if (SYS_ARCH_ATOMIC_READ(&h->cachedFrameThreshold) <= 0) {
        return FILLP_TRUE;
    }

    err = SYS_ARCH_SEM_TRYWAIT(&h->frameBlockSem);
    if (err != ERR_OK) {
        if (SOCK_IS_NONBLOCKING(sock) || (dontWait != 0)) {
            return FILLP_FALSE;
        }
        SOCK_SEND_CPU_PAUSE();
        err = SYS_ARCH_SEM_WAIT(&h->frameBlockSem);
        if (err != ERR_OK) {
            FILLP_LOGERR("frame sem busy error");
            return FILLP_FALSE;
        }
    }

    frame->frameSemHold = FILLP_TRUE;
    (void)SYS_ARCH_ATOMIC_DEC(&h->cachedFrameCnt, 1);
    return FILLP_TRUE;
}

void FillpFrameForcePostSem(struct FillpFrameHandle *h)
{
    FILLP_INT cachedFrameThreshold = SYS_ARCH_ATOMIC_READ(&h->cachedFrameThreshold);
    if (cachedFrameThreshold <= 0) {
        return;
    }

    if (SYS_ARCH_SEM_POST(&h->frameBlockSem) != ERR_OK) {
        FILLP_LOGERR("post frame sem error");
        return;
    }
    (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameCnt, 1);
    (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameSemTotal, 1);
}

void FillpFramePostSem(struct FillpFrameHandle *h, FILLP_BOOL sem)
{
    FILLP_INT cachedFrameSemTotal = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemTotal);
    FILLP_INT cachedFrameSemRsv = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemRsv);
    FILLP_INT cachedFrameThreshold = SYS_ARCH_ATOMIC_READ(&h->cachedFrameThreshold);

    if (cachedFrameThreshold <= 0) {
        if (sem) {
            (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameSemRsv, 1);
        }
        return;
    }

    if (cachedFrameSemTotal - cachedFrameSemRsv > cachedFrameThreshold) {
        (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameSemRsv, 1);
        return;
    }

    if (SYS_ARCH_SEM_POST(&h->frameBlockSem) != ERR_OK) {
        FILLP_LOGERR("post frame sem error");
        (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameSemRsv, 1);
        return;
    }
    (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameCnt, 1);
}

void FillpFrameItemPostSem(struct FillpFrameHandle *h, struct FillpFrameItem *frameItem)
{
    if ((frameItem == FILLP_NULL_PTR) || (frameItem->frameSemHold == FILLP_FALSE)) {
        return;
    }
    frameItem->frameSemHold = FILLP_FALSE;
    FillpFramePostSem(h, FILLP_TRUE);
}

void FillpFrameIncSendingCnt(struct FillpFrameHandle *h, struct FillpPcbItem *item)
{
    if ((item->frame == FILLP_NULL_PTR) || (item->frame->frameSending == FILLP_TRUE) ||
        !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
        return;
    }

    item->frame->frameSending = FILLP_TRUE;
    (void)SYS_ARCH_ATOMIC_INC(&h->sendFrameCnt, 1);
}

void FillpFrameDecSendingCnt(struct FillpFrameHandle *h, struct FillpPcbItem *item)
{
    if ((item->frame == FILLP_NULL_PTR) || (item->frame->frameSending == FILLP_FALSE) ||
        !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
        return;
    }
    item->frame->frameSending = FILLP_FALSE;
    (void)SYS_ARCH_ATOMIC_DEC(&h->sendFrameCnt, 1);
}

struct FillpFrameItem *FillpFrameItemAlloc(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct FrameInfo *frame)
{
    struct FillpFrameItem *frameItem = FILLP_NULL_PTR;

    if (frame != FILLP_NULL_PTR) {
        frameItem = SpungeAlloc(1, sizeof(struct FillpFrameItem), SPUNGE_ALLOC_TYPE_CALLOC);
        if (frameItem == FILLP_NULL_PTR) {
            FILLP_LOGERR("alloc frame item failed, seq: %d", frame->seqNum);
        } else {
            frameItem->info = *frame;
            frameItem->frameSemHold = FILLP_FALSE;
            frameItem->frameSending = FILLP_FALSE;
            frameItem->frameEvtSend = FILLP_FALSE;
            frameItem->frameKeepCnt = pcb->frameHandle.frameKeepNumDefault;
            if (UTILS_FLAGS_CHECK(frame->bitMap, FRAME_INFO_BITMAP_EXT)) {
                FillpFrameItemInitWithExtInfo((FILLP_CONST struct FtFrameInfoExt *)frame, frameItem);
            }
            /* hold the frame item until the sending of socket app ended */
            FillpFrameItemHold(frameItem);
            FILLP_LOGDBG("alloc frame item succeeded, seq: %d", frame->seqNum);
        }
    }

    return frameItem;
}

void FillpFrameItemReference(struct FillpPcbItem *item, struct FillpFrameItem *frameItem)
{
    if (frameItem != FILLP_NULL_PTR) {
        FillpFrameItemHold(frameItem);
        item->frame = frameItem;
    } else {
        item->frame = FILLP_NULL_PTR;
    }
}

static inline void FillpFrameDropItem(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    HlistDelNode(&item->unsendNode);
    FillpFreeItemAndEvent(pcb, item);
}

static void FillpFrameDropFrameItem(struct FillpPcb *pcb, struct FillpPcbItem *item)
{
    FILLP_UINT32 delCnt = 0;
    struct FrameInfo info = item->frame->info;
    FILLP_UINT32 size = 0;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    struct HlistNode *pos = &item->unsendNode;
    struct HlistNode *next = FILLP_NULL_PTR;
    struct FillpPcbItem *tmpItem = FILLP_NULL_PTR;
    HLIST_FOREACH_AT_SAFE(pos, next) {
        tmpItem = FillpPcbUnsendNodeEntry(pos);
        if (tmpItem->frame == FILLP_NULL_PTR) {
            continue;
        }

        if (tmpItem->frame->info.seqNum != info.seqNum) {
            break;
        }

        if ((tmpItem->frame->info.level != info.level) && (delCnt > 0)) {
            FILLP_LOGINF("del %u item of the frame, frame type: %d, seq: %d, level %d, size: %u",
                delCnt, info.frameType, info.seqNum, info.level, size);
            FillpFrameEvtSend(pcb, &info, FT_FRAME_DROPPED, curTime - item->appSendTimestamp);
            delCnt = 0;
            size = 0;
            info = tmpItem->frame->info;
        }

        size += tmpItem->dataLen;
        FillpFrameDropItem(pcb, tmpItem);
        delCnt++;
    }

    if (delCnt > 0) {
        FillpFrameEvtSend(pcb, &info, FT_FRAME_DROPPED, curTime - item->appSendTimestamp);
    }

    FILLP_LOGINF("del %u item of the frame, frame type: %d, seq: %d, level %d, size: %u",
        delCnt, info.frameType, info.seqNum, info.level, size);
}

static void FillpFrameAddItemStats(struct FillpFrameHandle *h, FILLP_INT frameType,
    FILLP_UINT32 size, FILLP_BOOL newFrame)
{
    if (frameType == VIDEO_I) {
        if (newFrame) {
            h->stats.iFrameCount++;
        }
        h->stats.iFrameTotalSize += size;
    } else {
        if (newFrame) {
            h->stats.pFrameCount++;
        }
        h->stats.pFrameTotalSize += size;
    }
}

static inline void FillpFrameKeyPFrameProcess(struct FillpFrameHandle *h, FILLP_CONST struct FillpPcbItem *item)
{
    struct FillpPcb *pcb = (struct FillpPcb *)item->fpcb;
    FILLP_UINT32 pktCnt = FillpPcbGetTotalPktCnt(pcb);
    if (pktCnt == pcb->send.curItemCount) {
        FillpSemiReliKpDrop(h, FILLP_NULL_PTR, &pcb->send.semiReli);
    }
}

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
static void FillpFrameSendFinCheck(const struct FillpPcbItem *item)
{
    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_LAST_FRAG_END) &&
        ((struct FillpPcb *)item->fpcb)->frameTrafficEventOn) {
        struct FillpPcb *pcb = (struct FillpPcb *)item->fpcb;
        pcb->send.sendFrameFin = 1;
    }
}
#endif

FILLP_INT FillpFrameAddItem(struct FillpFrameHandle *h, struct FillpPcbItem *item)
{
    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_DEL_FRAME_LIST)) {
        FILLP_LOGINF("del all frame in frame list when DEL_FRAME_LIST is set");
        FillpFrameDelAllFrame(h);
    }

    if (h->keyFrameMode == FT_KEY_FRAME_MODE_P_FRAME) {
        FillpFrameKeyPFrameProcess(h, item);
    }

    if (item->frame == FILLP_NULL_PTR || !FILLP_FRAME_IS_VIDEO(item->frame->info.frameType)) {
        return NONE;
    }

    struct FrameInfo *info = &item->frame->info;

    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT)) {
        FillpFrameAddItemStats(h, info->frameType, item->frame->fragSize,
            UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START));
    }

    if (h->dropAllUntilNextIFrame) {
        /* drop until the first pkt of the I frame comes, maybe the timer drop parts of the last I frame */
        if (info->frameType != VIDEO_I || !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
            FILLP_LOGDBG("drop item of %s(seq: %d, subSeq: %d) when waiting for i",
                FRAME_VIDEO_FRAME_TYPE_STR(info->frameType), info->seqNum, info->subSeqNum);
            if (info->frameType == VIDEO_I) {
                FILLP_LOGWAR("drop an I frame!!!");
            }
            FillpFrameDropItem((struct FillpPcb *)item->fpcb, item);
            return NONE;
        }

        h->dropAllUntilNextIFrame = FILLP_FALSE;
    }

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
    FillpFrameSendFinCheck(item);
#endif
    /* check FRAME_FLAGS_FIRST_FRAG_START after FRAME_FLAGS_FIRST_FRAG_PKT to statistics the fragment */
    if (!UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START) &&
        !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_LAYER_FIRST_FRAG_START)) {
        return NONE;
    }

    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
        FILLP_INT refCnt = SYS_ARCH_ATOMIC_READ(&h->cachedFrameCnt);
        h->frameInListCnt++;
        FILLP_LOGDBG("sem free cnt:%d, seq:%d, frameInListCnt:%hu, sendFrameCnt:%d", refCnt,
            item->frame->info.seqNum, h->frameInListCnt, SYS_ARCH_ATOMIC_READ(&h->sendFrameCnt));

#ifdef FILLP_SUPPORT_MP
        FillpMpNotifyFrameTxStart((struct FillpPcb *)item->fpcb, (FILLP_UINT16)item->frame->info.seqNum);
#endif
    }
    FillpFrameCheckSemThreshold(h);
    item->frame->firstItem = item;
    HlistAddTail(&h->frameList, &item->frame->frameNode);
    UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_IN_FRAME_LIST);
    return info->frameType;
}

void FillpFrameDelItem(struct FillpFrameHandle *h, struct FillpPcbItem *item)
{
    if (!UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_IN_FRAME_LIST)) {
        return;
    }

    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
        h->frameInListCnt--;
    }

    HlistDelete(&h->frameList, &item->frame->frameNode);
    UTILS_FLAGS_CLEAN(item->flags, FILLP_ITEM_FLAGS_IN_FRAME_LIST);
}

void FillpFrameFreeItem(struct FillpPcbItem *item)
{
    struct FillpPcb *fpcb = (struct FillpPcb *)item->fpcb;
    if (fpcb != FILLP_NULL_PTR) {
        FillpFrameDelItem(&fpcb->frameHandle, item);
        FillpFrameItemPostSem(&fpcb->frameHandle, item->frame);
        FillpFrameDecSendingCnt(&fpcb->frameHandle, item);
        if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
            fpcb->frameHandle.firstUnackFrameSendTs = item->appSendTimestamp;
        }
    }
    FillpFrameItemPut(item->frame);
    item->frame = FILLP_NULL_PTR;
}

void FillpFrameUpdateSendingFrame(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item)
{
    if (item->frame != FILLP_NULL_PTR && FILLP_FRAME_IS_VIDEO(item->frame->info.frameType)) {
        pcb->frameHandle.curSendingSeq = (FILLP_UINT32)item->frame->info.seqNum;
        if (pcb->frameHandle.firstUnackFrameSendTs == 0) {
            pcb->frameHandle.firstUnackFrameSendTs = item->appSendTimestamp;
        }
    }
}

static inline struct FillpPcbItem *FillpFrameGetItem(const struct HlistNode *node)
{
    struct FillpFrameItem *frameItem =
        (struct FillpFrameItem *)((char *)node  - (char *)(&(((struct FillpFrameItem *)0)->frameNode)));
    return frameItem->firstItem;
}

static void FillpFrameDelAllFrame(struct FillpFrameHandle *h)
{
    struct HlistNode *pos = FILLP_NULL_PTR;
    struct HlistNode *next = FILLP_NULL_PTR;
    FILLP_INT cnt = 0;
    HLIST_FOREACH_SAFE(pos, next, &h->frameList) {
        FillpFrameDelItem(h, FillpFrameGetItem(pos));
        cnt++;
    }

    FILLP_LOGINF("del %d frame from the frame list", cnt);
}

static FILLP_UINT32 FillpFrameDropUnsentFrameImpl(struct FillpFrameHandle *h, FILLP_UINT32 startSeq,
    FILLP_UINT32 endSeq, FILLP_INT level, FrameItemFilter filter)
{
    FILLP_INT ret;
    FILLP_UINT32 dropCnt = 0;
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    struct HlistNode *pos = FILLP_NULL_PTR;
    struct HlistNode *next = FILLP_NULL_PTR;
    struct FillpPcbItem *sameFrameItem = FILLP_NULL_PTR;

    if (startSeq > endSeq) {
        return 0;
    }

    HLIST_FOREACH_SAFE(pos, next, &h->frameList) {
        item = FillpFrameGetItem(pos);
        ret = filter(item->frame, startSeq, endSeq, level);
        if (ret > 0) {
            continue;
        }

        if (ret < 0) {
            break;
        }

        FillpFrameDelItem(h, item);

        if (sameFrameItem == FILLP_NULL_PTR) {
            sameFrameItem = item;
        } else if (sameFrameItem->frame->info.seqNum == item->frame->info.seqNum) {
            continue;
        } else {
            FillpFrameDropFrameItem((struct FillpPcb *)sameFrameItem->fpcb, sameFrameItem);
            dropCnt++;
            sameFrameItem = item;
        }
    }

    if (sameFrameItem != FILLP_NULL_PTR) {
        FillpFrameDropFrameItem((struct FillpPcb *)sameFrameItem->fpcb, sameFrameItem);
        dropCnt++;
    }

    return dropCnt;
}

static FILLP_INT FillpFrameItemFilter(struct FillpFrameItem *frame, FILLP_UINT32 startSeq,
    FILLP_UINT32 endSeq, FILLP_INT level)
{
    if ((FILLP_UINT32)frame->info.seqNum <= startSeq) {
        return 1;
    }

    if ((FILLP_UINT32)frame->info.seqNum >= endSeq) {
        return -1;
    }

    FILLP_UNUSED_PARA(level);

    return 0;
}

FILLP_UINT32 FillpFrameDropUnsentFrame(struct FillpFrameHandle *h, FILLP_UINT32 startSeq, FILLP_UINT32 endSeq)
{
    FILLP_LOGINF("try to drop frame from %u to %u", startSeq, endSeq);
    return FillpFrameDropUnsentFrameImpl(h, startSeq, endSeq, 0, FillpFrameItemFilter);
}

static FILLP_INT FillpFrameItemLevelFilter(struct FillpFrameItem *frame, FILLP_UINT32 startSeq,
    FILLP_UINT32 endSeq, FILLP_INT level)
{
    if (((FILLP_UINT32)frame->info.seqNum < startSeq) ||
        (((FILLP_UINT32)frame->info.seqNum == startSeq) && (frame->info.level < level))) {
        return 1;
    }

    if ((FILLP_UINT32)frame->info.seqNum > startSeq) {
        return -1;
    }

    FILLP_UNUSED_PARA(endSeq);

    return 0;
}

FILLP_UINT32 FillpFrameDropLastHighLevelFrame(struct FillpFrameHandle *h,
    FILLP_UINT32 seqNum, FILLP_INT level)
{
    FILLP_LOGINF("try to drop the level frame %u, level: %d", seqNum, level);
    return FillpFrameDropUnsentFrameImpl(h, seqNum, seqNum, level, FillpFrameItemLevelFilter);
}

static FILLP_INT FillpFrameItemPFrameFilter(struct FillpFrameItem *frame, FILLP_UINT32 startSeq,
    FILLP_UINT32 endSeq, FILLP_INT level)
{
    if (((FILLP_UINT32)frame->info.seqNum < endSeq) &&
        FILLP_FRAME_VIDEO_IS_KEY(frame->info.frameType)) {
        return 1;
    }

    if ((FILLP_UINT32)frame->info.seqNum >= endSeq) {
        return -1;
    }

    FILLP_UNUSED_PARA(startSeq);
    FILLP_UNUSED_PARA(level);

    return 0;
}

FILLP_UINT32 FillpFrameDropAllPFrame(struct FillpFrameHandle *h, FILLP_UINT32 endSeq)
{
    FILLP_LOGINF("try to drop all the p frame to %u", endSeq);
    return FillpFrameDropUnsentFrameImpl(h, 0, endSeq, 0, FillpFrameItemPFrameFilter);
}

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
#define DNET_BURST_TX_ALIVE (10 * 1024) // bytes
#define FILLP_FRAME_MAX_INTERVAL (100 * 1000) // 100ms
#define FILLP_TRAFFIC_EVENT_MAX_INTERVAL (1 * 1000 * 1000) // 1s
#define FILLP_TRAFFIC_SAMPLE_MIN 4
#define FILLP_SHIFT_8X 3
#define FILLP_SHIFT_16X 4

static void FillpFrameStatEvtSend(struct FillpPcb *fpcb, const struct FillpFrameStats *stats)
{
    struct FtSocket *sock = FILLP_NULL_PTR;
    FtEventCbkInfo event;
    FillpTrafficModel model;

    if (fpcb->miracastVideoInfo.fps == 0) {
        model.frameMeanInterval = stats->frameIntervalSmooth >> FILLP_SHIFT_8X;
    } else {
        model.frameMeanInterval = stats->frameInterval;
    }
    model.frameIntervalSigma = stats->frameIntervalDev >> FILLP_SHIFT_16X;
    model.frameMeanLen = stats->frameSizeSmooth >> FILLP_SHIFT_8X;
    sock = FILLP_GET_SOCKET(fpcb);
    event.evt = FT_EVT_TRAFFIC_DATA;
    int ret = memcpy_s(event.info.trafficData.stats, sizeof(event.info.trafficData.stats), &model, sizeof(model));
    if (ret != EOK) {
        FILLP_LOGERR("memcpy_s fail, ret %d", ret);
        return;
    }
    FILLP_LOGINF("frame traffic event send: frameMeanInterval %u frameIntervalSigma %u frameMeanLen %u",
        model.frameMeanInterval, model.frameIntervalSigma, model.frameMeanLen);
    SockEventSend(sock, &event);
}

static void FillpFrameTxStatCalc(struct FillpPcb *fpcb, struct FillpFrameStats *stats, FILLP_INT32 curInterval)
{
    FILLP_INT dev;
    if (fpcb->miracastVideoInfo.fps == 0) {
        if (stats->frameIntervalSmooth != 0) {
            /* dev is now error in rtt est */
            dev = curInterval - (stats->frameIntervalSmooth >> FILLP_SHIFT_8X);
            stats->frameIntervalSmooth += dev; /* frameIntervalSmooth = 7/8 frameIntervalSmooth + 1/8 new */
        } else {
            stats->frameIntervalSmooth = curInterval << FILLP_SHIFT_8X;
            dev = 0;
        }
    } else {
        stats->frameInterval = FILLP_SECOND_IN_US / fpcb->miracastVideoInfo.fps;
        dev = curInterval - stats->frameInterval; /* dev is now error in rtt est */
    }

    if (dev < 0) {
        dev = -dev; /* dev is now abs(dev) */
    }
    dev -= ((FILLP_UINT32)stats->frameIntervalDev >> FILLP_SHIFT_16X);
    stats->frameIntervalDev += dev; /* frameIntervalDev = 15/16 frameIntervalDev + 1/16 new */
    FILLP_LOGDBG("curInterval %d frameIntervalAvg %d frameIntervalDevAvg %d", curInterval,
        (fpcb->miracastVideoInfo.fps == 0) ? stats->frameIntervalSmooth >> FILLP_SHIFT_8X : stats->frameInterval,
        stats->frameIntervalDev >> FILLP_SHIFT_16X);
}

static void FillpFrameTxStat(struct FillpPcb *fpcb, struct FillpFrameStats *stats, FILLP_UINT32 fragSize,
    FILLP_LLONG sendTime)
{
    FILLP_UINT32 frameSizeLast = stats->frameSizeLast;
    if (fpcb == NULL) {
        return;
    }

    if (fpcb->frameTrafficEventOn != FILLP_TRUE) {
        return;
    }

    stats->frameSizeLast = fragSize;
    if (fragSize < DNET_BURST_TX_ALIVE) {
        return;
    }

    if (stats->frameSizeSmooth == 0) {
        stats->frameSizeSmooth = fragSize << FILLP_SHIFT_8X;
    } else {
        /* frameSizeSmooth = 7/8 * frameSizeSmooth + fragSize */
        stats->frameSizeSmooth -= (stats->frameSizeSmooth >> FILLP_SHIFT_8X);
        stats->frameSizeSmooth += fragSize;
    }
    FILLP_LOGDBG("frameSizeAvg %u fragSize %u", stats->frameSizeSmooth >> FILLP_SHIFT_8X, fragSize);

    FILLP_LLONG curInterval = sendTime - fpcb->frameSendTime;
    fpcb->frameSendTime = sendTime;
    if (curInterval > FILLP_FRAME_MAX_INTERVAL || frameSizeLast < DNET_BURST_TX_ALIVE) {
        return;
    }

    FillpFrameTxStatCalc(fpcb, stats, (FILLP_INT32)curInterval);
    if (stats->frameIntervalCnt < FILLP_TRAFFIC_SAMPLE_MIN) {
        stats->frameIntervalCnt++;
        return;
    }

    if ((sendTime - fpcb->frameTrafficEventSendTime) > FILLP_TRAFFIC_EVENT_MAX_INTERVAL) {
        FillpFrameStatEvtSend(fpcb, stats);
        fpcb->frameTrafficEventSendTime = sendTime;
    }
}
#endif

void FillpFrameTxInitItem(struct FillpFrameHandle *h, struct FillpPcbItem *item,
    const struct FrameInfo *info, FILLP_UINT32 fragSize, FILLP_BOOL firstPkt)
{
    if (item->frame == FILLP_NULL_PTR || info == FILLP_NULL_PTR || !FILLP_FRAME_IS_VIDEO(info->frameType)) {
        return;
    }

    item->frame->fragSize = fragSize;

    if (!firstPkt) {
        return;
    }

    if (h->curFrame.info.size == 0 || (FILLP_UINT32)info->seqNum != h->curFrame.info.seqNum) {
        FILLP_LOGDBG("start sending a new frame, seq: %d", info->seqNum);
        UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START);
        h->curFrame.info.type = info->frameType;
        h->curFrame.info.seqNum = (FILLP_UINT32)info->seqNum;
        h->curFrame.info.size = fragSize;
        h->curFrame.info.fragCnt = 1;
        h->curFrame.info.level = info->level;

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
        if (h->frameTxRealTimeSwitch) {
            item->frame->frameTxStartRealTime = FillpFrameGetRealTimeUs();
            UTILS_FLAGS_SET(item->dataOptFlag, FILLP_OPT_FLAG_FRAME_TX_REAL_TIME);
        }
#endif

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
        FillpFrameTxStat((struct FillpPcb *)item->fpcb, &h->stats, fragSize, item->appSendTimestamp);
#endif
    } else if (info->level != h->curFrame.info.level) {
        UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_LAYER_FIRST_FRAG_START);
        h->curFrame.info.size += fragSize;
        h->curFrame.info.fragCnt++;
        h->curFrame.info.level = info->level;
    } else {
        h->curFrame.info.size += fragSize;
        h->curFrame.info.fragCnt++;
    }

    if (UTILS_FLAGS_CHECK(info->bitMap, FRAME_INFO_BITMAP_FRAME_END)) {
        UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_FRAME_LAST_FRAG_START);
        FILLP_LOGDBG("frame %d end, total size: %u", info->seqNum, h->curFrame.info.size);
    }

    UTILS_FLAGS_SET(item->dataOptFlag, FILLP_OPT_FLAG_FRAME_INFO);
    FILLP_LOGDBG("set the first pkt flag of seq: %d, seqNo %d", info->seqNum, info->subSeqNum);
}

FILLP_UINT32 FillpFrameGetPktDataOptLen(FILLP_UINT32 flag, FILLP_UINT32 pktDataOptLen)
{
    FILLP_UINT32 optLen = pktDataOptLen;
    if (UTILS_FLAGS_CHECK(flag, FILLP_OPT_FLAG_FRAME_INFO)) {
        optLen = UTILS_MAX(pktDataOptLen, FILLP_DATA_OFFSET_LEN);
        optLen += FILLP_OPT_FRAME_INFO_LEN + FILLP_DATA_OPT_HLEN;
        if (UTILS_FLAGS_CHECK(flag, FILLP_OPT_FLAG_FRAME_TX_REAL_TIME)) {
            optLen += FILLP_OPT_FRAME_TX_REAL_TIME_LEN + FILLP_DATA_OPT_HLEN;
        }
    }

    return optLen;
}

FILLP_UINT16 FillpFrameBuildOption(const struct FillpPcbItem *item, FILLP_UINT8 *option)
{
    const struct FrameInfo *info = FILLP_NULL_PTR;
    FillpDataOption *dataOpt = FILLP_NULL_PTR;
    struct FillpFrameDataOption *frameOpt = FILLP_NULL_PTR;

    info = &item->frame->info;
    dataOpt = (FillpDataOption *)option;
    dataOpt->type = FILLP_OPT_FRAME_INFO;
    dataOpt->len = FILLP_OPT_FRAME_INFO_LEN;

    frameOpt = (struct FillpFrameDataOption *)&dataOpt->value[0];
    frameOpt->frameType = (FILLP_UINT8)info->frameType;
    frameOpt->level = (FILLP_UINT8)info->level;
    frameOpt->seqNum = FILLP_HTONS((FILLP_UINT16)info->seqNum);
    frameOpt->subSeqNum = (FILLP_UINT8)info->subSeqNum;
    frameOpt->bitMap = (FILLP_UINT8)(item->flags & FILLP_ITEM_FLAGS_FRAME_OPT_BITMAP_MASK);
    frameOpt->fragSize = FILLP_HTONL(item->frame->fragSize);
    frameOpt->txTimestamp = FILLP_HTONL((FILLP_UINT32)info->timestamp);

    FILLP_LOGDTL("fill option of frame %s, seq: %d, seqNo: %d, bitmap: 0x%x",
        FRAME_VIDEO_FRAME_TYPE_STR(info->frameType), info->seqNum, info->subSeqNum, frameOpt->bitMap);

    return (FILLP_UINT16)(FILLP_DATA_OPT_HLEN + FILLP_OPT_FRAME_INFO_LEN);
}

FILLP_INT FillpFrameParseOption(struct FillpFrameHandle *h,
    struct FillpPcbItem *item, FILLP_UINT8 *option, FILLP_UINT8 optLen)
{
    struct FillpFrameDataOption *frameOpt = FILLP_NULL_PTR;
    struct FillpFrameItem *frameItem = FILLP_NULL_PTR;
    struct FrameInfo info;

    if (optLen < FILLP_OPT_FRAME_INFO_LEN) {
        FILLP_LOGERR("invalid frame info len %u, seqNum: %u, pktNum: %u", optLen, item->seqNum, item->pktNum);
        return FILLP_EINVAL;
    }

    frameOpt = (struct FillpFrameDataOption *)option;

    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    info.frameType = frameOpt->frameType;
    info.level = frameOpt->level;
    info.seqNum = FILLP_NTOHS(frameOpt->seqNum);
    info.subSeqNum = frameOpt->subSeqNum;
    info.timestamp = FILLP_NTOHL(frameOpt->txTimestamp);

    frameItem = FillpFrameItemAlloc((struct FillpPcb *)item->fpcb, &info);
    if (frameItem == FILLP_NULL_PTR) {
        FILLP_LOGERR("alloc frame item failed, reset the rx status! seq: %d", info.seqNum);
        h->curFrame.rxStarted = FILLP_FALSE;
        return FILLP_OK;
    }

    frameItem->fragSize = FILLP_NTOHL(frameOpt->fragSize);
    FILLP_LOGDBG("get a fragment, seq: %d, fragment seq: %d, size: %u, timestamp: %ld, bitmap: 0x%x",
        frameItem->info.seqNum, frameItem->info.subSeqNum, frameItem->fragSize,
        frameItem->info.timestamp, frameOpt->bitMap);

    item->frame = frameItem;
    UTILS_FLAGS_RESET(item->flags);
    UTILS_FLAGS_SET(item->flags, (FILLP_UINT32)frameOpt->bitMap | FILLP_ITEM_FLAGS_FIRST_PKT);
    return ERR_OK;
}

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
static FILLP_UINT32 FillpFrameGetRealTimeUs(void)
{
    struct timespec ts = {0, 0};
    (void)clock_gettime(CLOCK_REALTIME, &ts);
    return (FILLP_UINT32)(FILLP_UTILS_S2US((FILLP_ULLONG)ts.tv_sec) + (FILLP_ULLONG)FILLP_UTILS_NS2US(ts.tv_nsec));
}

FILLP_UINT16 FillpFrameBuildRealTimeOption(const struct FillpPcbItem *item, FILLP_UINT8 *option)
{
    FILLP_UINT32 realTime;
    if (item->frame != FILLP_NULL_PTR) {
        realTime = item->frame->frameTxStartRealTime;
    } else {
        realTime = FillpFrameGetRealTimeUs();
    }
    realTime = FILLP_HTONL(realTime);

    FillpDataOption *dataOpt = (FillpDataOption *)option;
    dataOpt->type = FILLP_OPT_FRAME_TX_REAL_TIME;
    dataOpt->len = FILLP_OPT_FRAME_TX_REAL_TIME_LEN;
    if (memcpy_s(&dataOpt->value[0], sizeof(FILLP_UINT32), &realTime, sizeof(FILLP_UINT32)) != EOK) {
        FILLP_LOGWAR("memcpy_s failed");
    }

    return (FILLP_UINT16)(FILLP_DATA_OPT_HLEN + FILLP_OPT_FRAME_TX_REAL_TIME_LEN);
}

FILLP_INT FillpFrameParseRealTimeOption(struct FillpPcbItem *item, FILLP_UINT8 *option, FILLP_UINT8 optLen)
{
    if (optLen < FILLP_OPT_FRAME_TX_REAL_TIME_LEN) {
        FILLP_LOGERR("invalid frame tx real time len %u, seqNum: %u, pktNum: %u", optLen, item->seqNum, item->pktNum);
        return FILLP_EINVAL;
    }

    if (item->frame == FILLP_NULL_PTR) {
        FILLP_LOGWAR("frame info is not allocated");
        return ERR_OK;
    }

    if (memcpy_s(&item->frame->frameTxStartRealTime, sizeof(FILLP_UINT32), option, sizeof(FILLP_UINT32)) != EOK) {
        item->frame->frameTxStartRealTime = 0;
        FILLP_LOGWAR("memcpy_s failed");
    }
    item->frame->frameTxStartRealTime = FILLP_NTOHL(item->frame->frameTxStartRealTime);

    return ERR_OK;
}

static void FillpFrameE2EDelayStats(const struct FillpFrame *frame)
{
    if (frame->info.frameTxStartRealTime == 0) {
        return;
    }

    FILLP_UINT32 currentTime = FillpFrameGetRealTimeUs();
    FILLP_LOGBUTT("FrameE2EDelay: frameSeq = %d, size = %u, currentTime = %u, frameTxStartTime = %u, delay = %lld",
        frame->info.seqNum, frame->info.size, currentTime, frame->info.frameTxStartRealTime,
        ((FILLP_LLONG)currentTime - frame->info.frameTxStartRealTime));
}
#endif

#ifdef FILLP_SUPPORT_MP
#define FILLP_MP_MAX_GAIN 65535

static void FillpFrameRxMpCalcGain(struct FillpPcb *pcb, FILLP_CONST struct FillpFrameMpStats *frame)
{
    if (frame->masterFlowFirstPktTs == 0 || frame->masterFlowLastPktTs == 0) {
        return;
    }

    FILLP_LLONG maxTs = UTILS_MAX(frame->masterFlowFirstPktTs, frame->masterFlowLastPktTs);
    FILLP_UINT32 gain = (FILLP_UINT32)(maxTs - frame->lastPktTs);
    FILLP_UINT32 cost = (FILLP_UINT32)(frame->lastPktTs - frame->firstPktTs);
    FILLP_LOGDBG("frame %u first pkt ts: %lld, last pkt ts: %lld,"
        " master flow first pkt ts: %lld, master flow last pkt ts: %lld, gain: %u us, rcv cost: %u us",
        frame->frameSeq, frame->firstPktTs, frame->lastPktTs,
        frame->masterFlowFirstPktTs, frame->masterFlowLastPktTs, gain, cost);

    FillpMpNotifyFrameRxInfo(pcb, (FILLP_UINT16)frame->frameSeq, gain, cost);
}

static void FillpFrameRxMpCompleted(struct FillpPcb *pcb,
    struct FillpFrame *frame, const struct FillpPcbItem *item)
{
    FILLP_LLONG cur = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    frame->mp.cur->lastPktTs = cur;
    frame->mp.cur->pktEndSeq = item->seqNum;

    FILLP_LOGDBG("frame %u got last pkt first time, seq %u", frame->info.seqNum, item->seqNum);

    if (item->fromMasterFlow) {
        frame->mp.cur->masterFlowLastPktTs = cur;
        FillpFrameRxMpCalcGain(pcb, frame->mp.cur);
    }

    struct FillpFrameMpStats *tmp = frame->mp.pre;
    frame->mp.pre = frame->mp.cur;
    frame->mp.cur = tmp;

    /*
     * before clean the pre frame record, check the situation that the first pkt is received,
     * but the last pkt not received, which means the frame delay in primary flow is big
     */
    if (frame->mp.cur->masterFlowFirstPktTs != 0 && frame->mp.cur->masterFlowLastPktTs == 0) {
        FILLP_LOGWAR("frame %u, frist pkt recv ts: %lld, but last pkt not received",
            frame->mp.cur->frameSeq, frame->mp.cur->masterFlowFirstPktTs);
        frame->mp.cur->masterFlowLastPktTs = frame->mp.cur->masterFlowFirstPktTs + FILLP_MP_MAX_GAIN;
        FillpFrameRxMpCalcGain(pcb, frame->mp.cur);
    }

    (void)memset_s(frame->mp.cur, sizeof(struct FillpFrameMpStats), 0, sizeof(struct FillpFrameMpStats));
}

static void FillpFrameRxMpStart(struct FillpFrame *frame, const struct FillpPcbItem *item)
{
    FILLP_LLONG cur = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    frame->mp.cur->frameSeq = frame->info.seqNum;
    frame->mp.cur->pktStartSeq = item->seqNum;
    frame->mp.cur->firstPktTs = cur;

    if (item->fromMasterFlow) {
        frame->mp.cur->masterFlowFirstPktTs = cur;
    }
}

void FillpFrameRxMpPktStats(struct FillpPcb *pcb, FILLP_UINT32 seq, FILLP_BOOL fromMasterFlow)
{
    struct FillpFrame *frame = &pcb->frameHandle.curFrame;
    if (!fromMasterFlow) {
        return;
    }

    if (seq == frame->mp.pre->pktEndSeq) {
        if (frame->mp.pre->masterFlowLastPktTs != 0) {
            return;
        }
        frame->mp.pre->masterFlowLastPktTs = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        FILLP_LOGDBG("frame %u got last pkt 2nd time from master flow, seq %u", frame->mp.pre->frameSeq, seq);

        FillpFrameRxMpCalcGain(pcb, frame->mp.pre);
    } else if (seq == frame->mp.pre->pktStartSeq) {
        if (frame->mp.pre->masterFlowFirstPktTs != 0) {
            return;
        }
        frame->mp.pre->masterFlowFirstPktTs = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        FILLP_LOGDBG("frame %u got 1st pkt 2nd time from master flow, seq %u", frame->mp.pre->frameSeq, seq);

        FillpFrameRxMpCalcGain(pcb, frame->mp.pre);
    }
}
#endif

static void FillpFrameRxNewFrag(struct FillpFrame *frame, const struct FillpPcbItem *item)
{
    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START)) {
        frame->rxStarted = FILLP_TRUE;
        frame->lastFragRecvd = FILLP_FALSE;
        frame->info.firstPktRxTime = item->rxTimeStamp;
        frame->info.lastPktRxTime = item->rxTimeStamp;
        frame->info.size = 0;
        frame->info.fragCnt = 0;
        frame->info.totalItemCnt = 0;
        frame->info.seqNum = (FILLP_UINT32)item->frame->info.seqNum;
        frame->info.type = item->frame->info.frameType;
        frame->info.txTimestamp = (FILLP_UINT32)item->frame->info.timestamp;

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
        frame->info.frameTxStartRealTime = item->frame->frameTxStartRealTime;
#endif

#ifdef FILLP_SUPPORT_MP
        FillpFrameRxMpStart(frame, item);
#endif
    }

    if (!frame->rxStarted) {
        FILLP_LOGERR("first fragment is NOT received!!!");
        return;
    }

    frame->info.size += item->frame->fragSize;
    frame->info.fragCnt++;

    if (UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_LAST_FRAG_START)) {
        frame->lastFragRecvd = FILLP_TRUE;
    }

    frame->curFrag.size = item->frame->fragSize;
    frame->curFrag.procSize = 0;
    frame->curFrag.seqNum = (FILLP_UINT32)item->frame->info.subSeqNum;
}

static inline void FillpFrameStatistics(struct FillpFrameHandle *h)
{
    if (h->curFrame.info.type == VIDEO_I) {
        h->stats.iFrameTotalSize += h->curFrame.info.size;
        h->stats.iFrameCount++;
    } else {
        h->stats.pFrameTotalSize += h->curFrame.info.size;
        h->stats.pFrameCount++;
    }
}

static void FillpFrameRxUpdateAndNotify(struct FillpFrameHandle *h, const struct FillpPcbItem *item,
    struct FillpPcb *pcb)
{
    h->curFrame.info.totalItemCnt++;
    h->curFrame.info.firstPktRxTime = UTILS_MIN(h->curFrame.info.firstPktRxTime, item->rxTimeStamp);
    h->curFrame.info.lastPktRxTime = UTILS_MAX(h->curFrame.info.lastPktRxTime, item->rxTimeStamp);

    h->curFrame.curFrag.procSize += item->dataLen;
    if (h->curFrame.curFrag.size == h->curFrame.curFrag.procSize) {
        if (h->curFrame.lastFragRecvd) {
            FILLP_LOGINF("recv a %s frame, seq: %u, frame size: %u, fragment cnt: %u, total pkt cnt: %u,"
                " first pkt rx time: %lld, last pkt rx time: %lld",
                FRAME_VIDEO_FRAME_TYPE_STR(h->curFrame.info.type), h->curFrame.info.seqNum,
                h->curFrame.info.size, h->curFrame.info.fragCnt, h->curFrame.info.totalItemCnt,
                h->curFrame.info.firstPktRxTime, h->curFrame.info.lastPktRxTime);

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
            FillpFrameE2EDelayStats(&h->curFrame);
#endif

            if (h->rxCb != FILLP_NULL_PTR) {
                h->rxCb(h->rxCbArg, &h->curFrame.info);
            }

#ifdef FILLP_SUPPORT_MP
            FillpFrameRxMpCompleted(pcb, &h->curFrame, item);
#else
            FILLP_UNUSED_PARA(pcb);
#endif

            FillpFrameStatistics(h);
            h->curFrame.rxStarted = FILLP_FALSE;
        } else {
            FILLP_LOGDBG("recv a fragment of %s frame, seq: %u, fragment seq: %u, size: %u",
                FRAME_VIDEO_FRAME_TYPE_STR(h->curFrame.info.type),
                h->curFrame.info.seqNum, h->curFrame.curFrag.seqNum, h->curFrame.curFrag.size);
        }
    }
}

void FillpFrameRx(struct FillpPcb *pcb, const struct FillpPcbItem *item)
{
    struct FillpFrameHandle *h = &pcb->frameHandle;
    if (item->frame != FILLP_NULL_PTR && UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT)) {
        FillpFrameRxNewFrag(&h->curFrame, item);
    }

    if (!h->curFrame.rxStarted) {
        return;
    }

    FillpFrameRxUpdateAndNotify(h, item, pcb);
}

#ifndef FILLP_FRAME_THRESHOLD_PACK_IRRELEVANT
static FILLP_BOOL FillpIsRecvPackIntervalLarge(struct FillpPcb *pcb)
{
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    if (curTime - pcb->packRecvTimestamp > FRAME_EVT_RECV_PACK_INTERVAL) {
        return FILLP_TRUE;
    }

    return FILLP_FALSE;
}
#endif

FILLP_BOOL FillpFrameCanSend(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item)
{
    FILLP_INT cnt;
    struct FillpFrameHandle *h = &pcb->frameHandle;
    FILLP_INT threshold = SYS_ARCH_ATOMIC_READ(&h->sendFrameThreshold);
    if ((item->frame == FILLP_NULL_PTR) || (threshold <= 0) ||
        !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FRAME_FIRST_FRAG_START) ||
        FILLP_FRAME_VIDEO_IS_KEY(item->frame->info.frameType) ||
        !FILLP_FRAME_IS_VIDEO(item->frame->info.frameType)) {
        return FILLP_TRUE;
    }

    cnt = SYS_ARCH_ATOMIC_READ(&h->sendFrameCnt);
    if (cnt >= threshold) {
#ifndef FILLP_FRAME_THRESHOLD_PACK_IRRELEVANT
        if (FillpIsRecvPackIntervalLarge(pcb)) {
            return FILLP_TRUE;
        }
#endif
        return FILLP_FALSE;
    }

    return FILLP_TRUE;
}

static FILLP_INT FillpFrameSemPostCnt(struct FillpFrameHandle *h, FILLP_INT cnt)
{
    int i;
    int num = 0;
    for (i = 0; i < cnt; i++) {
        if (SYS_ARCH_SEM_POST(&h->frameBlockSem) == ERR_OK) {
            (void)SYS_ARCH_ATOMIC_INC(&h->cachedFrameCnt, 1);
            num++;
        }
    }
    return num;
}

FILLP_INT FillpFrameSetCacheThreshold(struct FillpFrameHandle *h, FILLP_INT threshold)
{
    FILLP_INT ret;
    FILLP_INT cnt;
    FILLP_INT cachedFrameSemTotal = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemTotal);
    FILLP_INT cachedFrameSemRsv = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemRsv);
    if (threshold <= 0) {
        (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, threshold);
        return ERR_OK;
    }

    if (cachedFrameSemTotal >= threshold) {
        if (cachedFrameSemTotal - cachedFrameSemRsv >= threshold) {
            FILLP_LOGINF("sem total:%d, sem threshold:%d, rsv:%d", cachedFrameSemTotal, threshold, cachedFrameSemRsv);
            (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, threshold);
            return ERR_OK;
        }

        cnt = threshold - (cachedFrameSemTotal - cachedFrameSemRsv);
        ret = FillpFrameSemPostCnt(h, cnt);
        if (ret != cnt) {
            FILLP_LOGERR("sem total:%d, rsv:%d", cachedFrameSemTotal, cachedFrameSemRsv - ret);
            (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, cachedFrameSemRsv - ret);
            return ERR_FAILURE;
        }
        FILLP_LOGINF("sem total:%d, sem threshold:%d, rsv:%d", cachedFrameSemTotal, threshold, cachedFrameSemRsv - cnt);
        (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, threshold);
        (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, cachedFrameSemRsv - cnt);
        return ERR_OK;
    }

    ret = FillpFrameSemPostCnt(h, cachedFrameSemRsv);
    if (ret != cachedFrameSemRsv) {
        FILLP_LOGERR("sem total:%d, rsv:%d", cachedFrameSemTotal, cachedFrameSemRsv - ret);
        (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, cachedFrameSemRsv - ret);
        return ERR_FAILURE;
    }

    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, 0);

    cnt = threshold - cachedFrameSemTotal;
    ret = FillpFrameSemPostCnt(h, cnt);
    if (ret != cnt) {
        FILLP_LOGERR("sem total:%d, sem threshold:%d, rsv:0", cachedFrameSemTotal + ret, threshold);
        (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemTotal, cachedFrameSemTotal + ret);
        return ERR_FAILURE;
    }

    FILLP_LOGINF("sem total:%d, sem threshold:%d, rsv:0", threshold, threshold);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameThreshold, threshold);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemTotal, threshold);
    return ERR_OK;
}

static void FillpFrameCheckSemThreshold(struct FillpFrameHandle *h)
{
    FILLP_INT ret;
    FILLP_INT cnt;
    FILLP_INT cachedFrameSemTotal = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemTotal);
    FILLP_INT cachedFrameSemRsv = SYS_ARCH_ATOMIC_READ(&h->cachedFrameSemRsv);
    FILLP_INT cachedFrameThreshold = SYS_ARCH_ATOMIC_READ(&h->cachedFrameThreshold);

    if (cachedFrameThreshold <= 0) {
        return;
    }

    if (cachedFrameSemTotal < cachedFrameThreshold) {
        FILLP_LOGERR("sem error cachedFrameSemTotal %d, cachedFrameThreshold %d",
            cachedFrameSemTotal, cachedFrameThreshold);
        return;
    }

    if (cachedFrameSemTotal - cachedFrameSemRsv >= cachedFrameThreshold) {
        return;
    }
    cnt = cachedFrameThreshold - (cachedFrameSemTotal - cachedFrameSemRsv);
    ret = FillpFrameSemPostCnt(h, cnt);
    (void)SYS_ARCH_ATOMIC_SET(&h->cachedFrameSemRsv, cachedFrameSemRsv - ret);
    FILLP_LOGINF("sem total:%d, sem rsv:%d, sem threshold:%d, post sem cnt:%d",
        cachedFrameSemTotal, cachedFrameSemRsv, cachedFrameThreshold, ret);
}

static FILLP_UINT32 FillpFrameGetSendQueuePercent(FILLP_CONST struct FillpPcb *pcb)
{
    FILLP_UINT32 pktCnt;
    FILLP_LLONG percent;

    if (pcb->send.curItemCount == 0) {
        return 0;
    }

    pktCnt = FillpPcbGetTotalPktCnt(pcb);
    percent = pktCnt * FILLP_PERSENT_NUM;
    percent /= pcb->send.curItemCount;
    FILLP_LOGDTL("%u item is used, max item: %u, percent :%lld", pktCnt, pcb->send.curItemCount, percent);

    return (FILLP_UINT32)percent;
}

static inline FILLP_UINT32 FillpFrameGetCachedFrameSize(struct FillpFrameHandle *h)
{
    return (FILLP_UINT32)h->frameInListCnt + (FILLP_UINT32)SYS_ARCH_ATOMIC_READ(&h->sendFrameCnt);
}

void FillpFrameEvtSend(struct FillpPcb *pcb, FILLP_CONST struct FrameInfo *info,
    FILLP_INT32 status, FILLP_LLONG interval)
{
    struct FtSocket *sock = FILLP_NULL_PTR;
    FtEventCbkInfo event;

    if ((info == FILLP_NULL_PTR) || (pcb->frameHandle.frameInfoFeedback == FILLP_FALSE)) {
        return;
    }

    sock = FILLP_GET_SOCKET(pcb);
    event.evt = FT_EVT_FRAME_SENT;
    event.info.frameSentInfo.seq = info->seqNum;
    event.info.frameSentInfo.level = info->level;
    event.info.frameSentInfo.subSeqNum = info->subSeqNum;
    event.info.frameSentInfo.status = status;
    event.info.frameSentInfo.interval = interval > FILLP_INVALID_UINT32 ? FILLP_INVALID_UINT32 : (FILLP_UINT32)interval;
    event.info.frameSentInfo.pcbStat.queueUsage = FillpFrameGetSendQueuePercent(pcb);
    event.info.frameSentInfo.pcbStat.cachedFrameCnt = FillpFrameGetCachedFrameSize(&pcb->frameHandle);
    FILLP_LOGINF("frame event send, seq:%u, subseq:%d, level:%d, type:%d, status:%d, interval:%u, queueUsage:%u,"
        " cachedFrameCnt:%u", info->seqNum, info->subSeqNum, info->level, info->frameType, status,
        event.info.frameSentInfo.interval, event.info.frameSentInfo.pcbStat.queueUsage,
        event.info.frameSentInfo.pcbStat.cachedFrameCnt);

    SockEventSend(sock, &event);
}

void FillpFrameSendingEvent(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item)
{
    struct FillpFrameItem *frameItem = item->frame;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    if ((frameItem == FILLP_NULL_PTR) || (frameItem->frameEvtSend == FILLP_TRUE)) {
        return;
    }

    frameItem->frameEvtSend = FILLP_TRUE;
    FillpFrameEvtSend(pcb, &frameItem->info, FT_FRAME_SENDING, curTime - item->appSendTimestamp);
}

#ifdef __cplusplus
}
#endif

