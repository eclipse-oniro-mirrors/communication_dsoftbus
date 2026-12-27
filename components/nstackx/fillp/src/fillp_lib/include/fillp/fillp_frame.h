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

#ifndef FILLP_FRAME_H
#define FILLP_FRAME_H

#include "hlist.h"
#include "fillptypes.h"
#include "log.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FRAME_IS_VIDEO(_type) ((_type) == VIDEO_I || (_type) == VIDEO_P || (_type) == VIDEO_P_KEY)
#define FILLP_FRAME_VIDEO_IS_KEY(_type) ((_type) == VIDEO_I || (_type) == VIDEO_P_KEY)
#define FRAME_INVALID_SEQ 0xffffffffU

#pragma pack(1)
struct FillpFrameDataOption {
    FILLP_UINT8 frameType;
    FILLP_UINT8 level;
    FILLP_UINT16 seqNum;
    FILLP_UINT8 subSeqNum;
    FILLP_UINT8 bitMap;
    FILLP_UINT32 fragSize; /* the size of the fragment to which the pkt belongs */
    FILLP_UINT32 txTimestamp; /* tx timestamp of the frame in struct FrameInfo */
};
#pragma pack()

struct FillpFrag {
    FILLP_UINT32 size; /* size of the fragment */
    FILLP_UINT32 procSize; /* current size of received data of this fragment,
                              procSize == size means the slice is completed */
    FILLP_UINT32 seqNum; /* fragment sequence number of the frame */
};

struct FillpFrameInfo {
    FILLP_UINT32 seqNum;
    FILLP_INT type; /* frame type, I or P */
    FILLP_UINT32 size; /* frame size */
    FILLP_UINT32 fragCnt; /* fragment count of the frame */
    FILLP_UINT32 totalItemCnt; /* packet count of the frame */
    FILLP_UINT32 txTimestamp; /* tx timestamp of the frame in struct FrameInfo */
    FILLP_LLONG firstPktRxTime; /* rx time of the first pkt of the frame */
    FILLP_LLONG lastPktRxTime; /* rx time of the last pkt of the frame */
    FILLP_INT level;

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
    FILLP_UINT32 frameTxStartRealTime; /* real time of the start tx of the frame */
#endif
};

#ifdef FILLP_SUPPORT_MP
#define FILLP_FRAME_MP_STATS_CNT 2

struct FillpFrameMpStats {
    FILLP_UINT32 frameSeq;
    FILLP_UINT32 pktStartSeq;
    FILLP_UINT32 pktEndSeq;
    FILLP_LLONG firstPktTs;
    FILLP_LLONG lastPktTs;

    FILLP_LLONG masterFlowFirstPktTs;
    FILLP_LLONG masterFlowLastPktTs;
};
#endif

struct FillpFrame {
    struct FillpFrameInfo info;
    struct FillpFrag curFrag;
    FILLP_BOOL rxStarted; /* first pkt of the first fragment has been received */
    FILLP_BOOL lastFragRecvd; /* the last fragment has been received */

#ifdef FILLP_SUPPORT_MP
    struct {
        struct FillpFrameMpStats *pre;
        struct FillpFrameMpStats *cur;
        struct FillpFrameMpStats stats[FILLP_FRAME_MP_STATS_CNT];
    } mp;
#endif
};

typedef void (*FillpFrameRxCompleteCb)(void *cbArg, FILLP_CONST struct FillpFrameInfo *rxInfo);

struct FillpFrameStats {
    FILLP_UINT32 iFrameCount;
    FILLP_ULLONG iFrameTotalSize;

    FILLP_UINT32 pFrameCount;
    FILLP_ULLONG pFrameTotalSize;

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
    union {
        FILLP_INT32 frameInterval; // use when fps is set
        FILLP_INT32 frameIntervalSmooth; // use when fps is not set
    };
    FILLP_INT32 frameIntervalCnt;
    FILLP_INT32 frameIntervalDev;
    FILLP_UINT32 frameSizeSmooth;
    FILLP_UINT32 frameSizeLast;
#endif
};

/* the sizeof FillpTrafficModel should be FILLP_TRAFFIC_LEN bytes */
#define FILLP_TRAFFIC_RESERVERD_SIZE 20
typedef struct {
    FILLP_UINT32 frameMeanInterval;
    FILLP_UINT32 frameIntervalSigma;
    FILLP_UINT32 frameMeanLen;
    FILLP_UINT8 reserved[FILLP_TRAFFIC_RESERVERD_SIZE];
} FillpTrafficModel;

struct FillpFrameHandle {
    FillpFrameRxCompleteCb rxCb;
    void *rxCbArg;

    struct Hlist frameList;
    SYS_ARCH_SEM frameBlockSem;
    SysArchAtomic cachedFrameCnt;
    SysArchAtomic cachedFrameSemTotal;
    SysArchAtomic cachedFrameSemRsv;
    SysArchAtomic cachedFrameThreshold;
    SysArchAtomic sendFrameCnt;
    SysArchAtomic sendFrameThreshold;
    FILLP_UINT16 frameKeepNumDefault;
    FILLP_UINT16 frameInListCnt;
    FILLP_UINT8 keyFrameMode;
    FILLP_BOOL frameInfoFeedback;
    FILLP_BOOL dropFramesUntilNewIFrame;
    FILLP_BOOL dropAllUntilNextIFrame;
    struct FillpFrame curFrame; /* for sending, store the frame from uplayer,
                                 * used to recognize the boundary of the frame.
                                 * warning: should be only accessed in the FtSendFrame */
    FILLP_UINT32 lastFrameRecSeq;
    FILLP_LLONG firstUnackFrameSendTs;
#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
    FILLP_BOOL frameTxRealTimeSwitch; /* switch to add real time option of the first pkt in the frame */
#endif

    FILLP_UINT32 curSendingSeq;

    struct FillpFrameStats stats;
};

struct FillpPcbItem;
struct FillpPcb;
struct FtSocket;

/* frame info shared by all the items in same frame fragment */
struct FillpFrameItem {
    struct HlistNode frameNode;
    struct FillpPcbItem *firstItem;
    struct FrameInfo info;
    FILLP_UINT32 fragSize; /* size of the fragment the item belongs to */
    SysArchAtomic refCnt;
    FILLP_UINT16 frameKeepCnt;
    FILLP_BOOL frameSemHold;
    FILLP_BOOL frameSending;
    FILLP_BOOL frameEvtSend;
#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
    FILLP_UINT32 frameTxStartRealTime; /* real time of the start tx of the frame */
#endif
};

static inline void FillpFrameSetRxCb(struct FillpFrameHandle *h,
    FillpFrameRxCompleteCb cb, void *cbArg)
{
    if (h != FILLP_NULL_PTR) {
        h->rxCb = cb;
        h->rxCbArg = cbArg;
    }
}

static inline FILLP_BOOL FillpFrameIsSameFrameToSend(const struct FillpFrameHandle *h, FILLP_UINT32 seq)
{
    return (h->curSendingSeq == seq) ? FILLP_TRUE : FILLP_FALSE;
}

static inline void FillpPrintFrameInfo(FILLP_CONST struct FillpFrameItem *frameItem, FILLP_BOOL recv)
{
    if (frameItem == FILLP_NULL_PTR) {
        return;
    }

    if (frameItem->info.frameType != VIDEO_I) {
        FILLP_LOGDTL("type:%d, frameNum:%d, frameLevel:%d, %s:%ld",
            frameItem->info.frameType, frameItem->info.seqNum, frameItem->info.level,
            recv ? "ptsRecvAck" : "ptsToSend", frameItem->info.timestamp);
        return;
    }

    FILLP_LOGINF("type:%d, frameNum:%d, frameLevel:%d, %s:%ld",
        frameItem->info.frameType, frameItem->info.seqNum, frameItem->info.level,
        recv ? "ptsRecvAck" : "ptsToSend", frameItem->info.timestamp);
}

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
static inline void FillpFrameSetTxRealTimeSwitch(struct FillpFrameHandle *frame, FILLP_BOOL frameTxRealTime)
{
    frame->frameTxRealTimeSwitch = frameTxRealTime;
}
#endif

FILLP_INT FillpFrameInit(struct FillpPcb *pcb);
void FillpFrameDeinit(struct FillpFrameHandle *h);
FILLP_UINT32 FillpFrameDropUnsentFrame(struct FillpFrameHandle *h, FILLP_UINT32 startSeq, FILLP_UINT32 endSeq);
void FillpFrameFreeItem(struct FillpPcbItem *item);
void FillpFrameDelItem(struct FillpFrameHandle *h, struct FillpPcbItem *item);
FILLP_INT FillpFrameAddItem(struct FillpFrameHandle *h, struct FillpPcbItem *item);
void FillpFrameItemPut(struct FillpFrameItem *frameItem);
struct FillpFrameItem *FillpFrameItemAlloc(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct FrameInfo *frame);
void FillpFrameItemReference(struct FillpPcbItem *item, struct FillpFrameItem *frameItem);
void FillpFrameTxInitItem(struct FillpFrameHandle *h, struct FillpPcbItem *item,
    const struct FrameInfo *info, FILLP_UINT32 sliceSize, FILLP_BOOL firstPkt);
FILLP_UINT32 FillpFrameGetPktDataOptLen(FILLP_UINT32 flag, FILLP_UINT32 pktDataOptLen);
FILLP_UINT16 FillpFrameBuildOption(const struct FillpPcbItem *item, FILLP_UINT8 *option);
FILLP_INT FillpFrameParseOption(struct FillpFrameHandle *h,
    struct FillpPcbItem *item, FILLP_UINT8 *option, FILLP_UINT8 optLen);
void FillpFrameRx(struct FillpPcb *pcb, const struct FillpPcbItem *item);
void FillpFrameEvtSend(struct FillpPcb *pcb, FILLP_CONST struct FrameInfo *info,
    FILLP_INT32 status, FILLP_LLONG interval);
FILLP_BOOL FillpFrameCanSend(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item);
FILLP_UINT32 FillpFrameDropAllPFrame(struct FillpFrameHandle *h, FILLP_UINT32 endSeq);
FILLP_UINT32 FillpFrameDropLastHighLevelFrame(struct FillpFrameHandle *h,
    FILLP_UINT32 seqNum, FILLP_INT level);
FILLP_BOOL FillpFrameReqWithSem(FILLP_CONST struct FtSocket *sock,
    struct FillpFrameItem *frame, FILLP_UINT32 dontWait);
void FillpFrameForcePostSem(struct FillpFrameHandle *h);
void FillpFramePostSem(struct FillpFrameHandle *h, FILLP_BOOL sem);
void FillpFrameItemPostSem(struct FillpFrameHandle *h, struct FillpFrameItem *frameItem);
void FillpFrameIncSendingCnt(struct FillpFrameHandle *h, struct FillpPcbItem *item);
void FillpFrameDecSendingCnt(struct FillpFrameHandle *h, struct FillpPcbItem *item);
FILLP_INT FillpFrameSetCacheThreshold(struct FillpFrameHandle *h, FILLP_INT threshold);
void FillpFrameSendingEvent(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item);
void FillpFrameUpdateSendingFrame(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item);

#ifdef FILLP_SUPPORT_MP
void FillpFrameRxMpPktStats(struct FillpPcb *pcb, FILLP_UINT32 seq, FILLP_BOOL fromMasterFlow);
#endif

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
FILLP_UINT16 FillpFrameBuildRealTimeOption(const struct FillpPcbItem *item, FILLP_UINT8 *option);
FILLP_INT FillpFrameParseRealTimeOption(struct FillpPcbItem *item, FILLP_UINT8 *option, FILLP_UINT8 optLen);
#endif

#ifdef __cplusplus
}
#endif

#endif /* FILLP_FRAME_H */
