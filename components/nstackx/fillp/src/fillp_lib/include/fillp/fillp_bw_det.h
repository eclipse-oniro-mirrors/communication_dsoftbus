/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_BW_DET_H
#define FILLP_BW_DET_H

#ifdef FILLP_SUPPORT_BW_DET

#include "opt.h"
#include "fillp_pcb.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_BW_DET_INTERVAL           (1000 * 1000)
#define FILLP_BW_DET_INIT_INTERVAL      1000

#define FILLP_BW_DET_PKT_SAMPLE_WIN_LEN  1000
#define FILLP_BW_DET_PKT_INTVL_MIN_NUM  900
#define FILLP_BW_DET_PKT_MEAN_THRESHOLD_DEFAULT  400
#define FILLP_BW_DET_PKT_VAR_THRESHOLD_COUNT  1
#define FILLP_BW_DET_PKT_VAR_THRESHOLD_DEFAULT  1500000
#define FILLP_BW_DET_RATE_SAMPLE_WIN_LEN  100

#define FILLP_BW_DET_DATA_TIME  (10 * 1000 * 1000)
#define FILLP_BW_DET_NO_DATA_TIME  (5 * 1000 * 1000)

#define FILLP_BW_DET_RATE_TIME  (2 * 1000 * 1000)
#define FILLP_BW_DET_RATE_MIN_CNT  10

typedef struct {
    FILLP_UINT16 intvl;
    FILLP_LLONG timestamp;
} FtSockBwDetPkt;

typedef struct {
    FILLP_UINT32 rate;
    FILLP_LLONG timestamp;
} FtSockBwDetRate;

typedef struct {
    FILLP_UINT32 maxJitter;
    FILLP_UINT32 curJitter;
    FILLP_UINT32 winJitter;
    FILLP_LLONG maxJitterTimestamp;
    FILLP_LLONG winJitterTimestamp;
    FILLP_LLONG rxTimestamp;
    FILLP_LLONG kernRxTimestamp;
    FILLP_LLONG txTimestamp;
} FtBwDetFrameJitter;

typedef struct {
    FILLP_UINT8 type; /* TX or RX */
    FILLP_UINT8 kernTimeUsing;
    FILLP_UINT8 followingPkt; /* only the following packet can be got the packet interval. */
    FILLP_UINT8 pktIntvlVarReady; /* indicate the packet interval have been handled, the variance is ready to send */
    FILLP_UINT16 pktIntvlCnt; /* the total number in the packet interval array. */
    FILLP_UINT16 pktIntvlCursor; /* the free index of the packet interval array. */
    FILLP_UINT16 pktIntvlStage; /* the count of the packet interval array that stores the data. */
    FILLP_UINT16 pktIntvlVarSeq; /* the sequence number that the timer handle the packet interval */
    FILLP_UINT16 pktIntvlRecvSeq; /* the sequence number recorded by the sender when received a PACK with ivar option */
    FILLP_UINT16 pktIntvlMean; /* the mean value of the packet interval array */
    FILLP_UINT16 pktIntvlAccumMean; /* the accumulated mean value of the packet interval */
    FILLP_UINT16 pktIntvlGradient; /* the gradient of the variance of the packet interval */
    FILLP_UINT32 pktIntvlVar; /* the variance of the packet interval array */
    FILLP_UINT32 pktIntvlAccumVar; /* the accumulated variance of the packet interval array */
    FtSockBwDetPkt *pktIntvl; /* the packet interval array */
    FtBwDetFrameJitter jitter;
    FILLP_UINT16 rateCursor; /* the free index of the rate array. */
    FILLP_UINT16 rateStage; /* the count of the rate array that stores the data. */
    FILLP_UINT16 rateCnt; /* the total number in the rate array. */
    FILLP_UINT32 meanRate; /* the mean value of the rate array */
    FtSockBwDetRate *rate; /* the rate array */
    FILLP_LLONG rateRecvTimestamp; /* the receive timestamp of the latest pack. */
    FILLP_LLONG pktRecvTimestamp; /* the receive timestamp of the latest packet. */
    FILLP_LLONG pktKernRecvTimestamp; /* the receive timestamp of the latest packet in the kernel. */
    FILLP_LLONG pktEvtTimestamp; /* the timestamp that the event is sent. */
    struct FillpPcb *pcb;
    FillpBwInfo info;
    FtBwDetParams para;
} FtSockBwDet;

void FillpBwDetDisable(FtSockBwDet *bwDet);
FtSockBwDet *FillpBwDetRxEnable(FtSockBwDet *bwDet);
FtSockBwDet *FillpBwDetTxEnable(FtSockBwDet *bwDet);
FILLP_INT FillpBwDetEnable(struct FtSocket *sock, FILLP_INT type);
FILLP_INT FillpBwDetAlgoInit(FtSockBwDet *bwDet, FtBwDetParams *para);
void FillpBwDetAlgoDeinit(FtSockBwDet *bwDet);
void FillpBwDetUpdatePktInfo(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item);
void FillpBwDetUpdateRateInfo(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT32 rate);
void FillpBwDetPktAlgoRestart(FtSockBwDet *bwDet);
void FillpBwDetRateAlgoRestart(FtSockBwDet *bwDet);
void FillpBwDetUpdateMaxJitterInfo(FtSockBwDet *bwDet);
FILLP_UINT16 FillpBwDetBuildPackOptPktIvar(struct FillpPcb *pcb, char *buf, FILLP_UINT16 bufLen);
FILLP_INT FillpBwDetHandlePackOptPktIvar(struct FillpPcb *pcb, FILLP_CONST FILLP_UINT8 *buf, FILLP_UINT16 len);

#ifdef __cplusplus
}
#endif

#endif /* FILLP_SUPPORT_BW_DET */

#endif /* FILLP_BW_DET_H */

