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

#ifndef FILLP_CQE_H
#define FILLP_CQE_H

#ifdef FILLP_SUPPORT_CQE

#include "opt.h"
#include "fillp_pcb.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_JITTER_DET_INTERVAL       (100 * 1000)
#define FILLP_JITTER_DET_INIT_INTERVAL  1000

#define FILLP_CQE_SAMPLE_WIN_LEN  180
#define FILLP_CQE_THRESHOLD_COUNT  2
#define FILLP_CQE_THRESHOLD_DEFAULT_LOW  50
#define FILLP_CQE_THRESHOLD_DEFAULT_HIGH  120

#define FILLP_CQE_NO_DATA_TIME  (3 * 1000 * 1000)

typedef struct {
    FILLP_UINT8 evtStartupSent; /* the first event is sent at the start of algorithm. */
    FILLP_UINT8 followingFrame; /* only the following frame can be got the frame interval. */
    FILLP_UINT16 frameIntvlCnt; /* the total number in the frame interval array. */
    FILLP_UINT16 frameIntvlCursor; /* the free index of the frame interval array. */
    FILLP_UINT16 frameIntvlStage; /* the count of the frame interval array that stores the data. */
    struct FillpPcb *pcb;
    FILLP_UINT16 *frameIntvl; /* ms */
    FILLP_UINT32 lastFrameTxTimestamp; /* the tx timestamp of the last frame */
    FILLP_UINT32 frameLargerTxIntvlCnt; /* the count of the larger frame tx interval(>66ms) */
    FILLP_LLONG frameRecvTimestamp; /* the receive timestamp of the latest frame. */
    FILLP_LLONG eventTimestamp; /* the timestamp of jitter that is lower than the record one . */
    FillpJitterInfo info;
    FtCqeParams para;
} FtSockCqe;

void FillpSockCqeDisable(FtSockCqe *cqe);
FtSockCqe *FillpSockCqeEnable(FtSockCqe *cqe);
void FillpFrameRxhandle(void *cbArg, FILLP_CONST struct FillpFrameInfo *info);
void FillpCqeFrameIntvlEvent(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT32 jitter);
FILLP_INT FillpCqeAlgoInit(FtSockCqe *cqe, FtCqeParams *para);
void FillpCqeAlgoDeinit(FtSockCqe *cqe);
void FillpCqeAlgoRestart(FtSockCqe *cqe);

#ifdef __cplusplus
}
#endif

#endif /* FILLP_SUPPORT_CQE */

#endif

