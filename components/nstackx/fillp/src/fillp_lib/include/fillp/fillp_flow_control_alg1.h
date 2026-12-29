/*
 * Copyright (c) 2015~2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_FC_ALG1_H
#define FILLP_FC_ALG1_H

#include "fillp_pcb.h"
#include "fillp.h"
#include "fillp_flow_control.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FC_AJUST_TYPE_FIRST_TIME 1
#define FILLP_FC_AJUST_TYPE_MAX_TIMES 2
/* Ranges when there is no packet loss */
#define FILLP_FC_SYNC_RATE_CONST 0.70
#define FILLP_FC_PKT_LOSS_OUT_THRESHOLD 24
#define FILLP_FC_PKT_LOSS_THRESHOLD_FACTOR 1.2
#define FILLP_NO_LOSS_RANGE_LCL 0.90
#define FILLP_NO_LOSS_RANGE_UCL 1.10
/* [VPPTECH-381][06-04-2017][Csec review fix round1 and round2] */
#define FILLP_SEND_RATE_UPPER_GUARD 0x1FFFFFFF
#define FILLP_FLOW_CONTROL_MULTI_NUM_LOWER_LIMIT 1.00
#define FILLP_FLOW_CONTROL_MULTI_NUM_UPPER_LIMIT 2.885

/* Ranges when the packet loss is within the threshold */
#define FILLP_LESS_PKT_LOSS_LCL 0.85
#define FILLP_LESS_PKT_LOSS_UCL(_maxLossAllow) (1.10 * (1 + (0.01 * (_maxLossAllow))))

/* Ranges when the packet loss is greater than the threshold */
#define FILLP_HIGH_PKT_LOSS_RANGE_LCL(_pktLoss) (0.85 * 0.01 * (_pktLoss))
#define FILLP_HIGH_PKT_LOSS_RANGE_UCL(_pktLoss) (1.10 * 0.01 * (_pktLoss))

enum FillpRateAdjustType {
    RATE_ADJUST_TYPE_NONE,
    RATE_ADJUST_TYPE_INCREASE,
    RATE_ADJUST_TYPE_DECREASE
};

#define FILLP_FC_ADJUST_ON_HIGH_RECV_RATE(_alg1, maxRateAllowed, pack_rate) \
    do {                                                                    \
        (_alg1)->flowControl->sendRate = pack_rate;                         \
        (_alg1)->lastAjustTypeCount = FILLP_NULL;                           \
        (_alg1)->lossTooMuchCount = FILLP_NULL;                             \
        (_alg1)->lastAjustType = RATE_ADJUST_TYPE_INCREASE;                 \
        (_alg1)->multiNumber = FILLP_FC_MULTI_ADJUST_CONST;                \
        (_alg1)->fc3DecreasStatusMaxRate = FILLP_DEFAULT_MIN_RATE;          \
        (_alg1)->fcDecreasStatusAvgRate = FILLP_NULL;                       \
    } while (0)

#define FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed) \
    do {                                                             \
        if ((flowControl)->sendRate > (maxRateAllowed)) {            \
            (flowControl)->sendRate = maxRateAllowed;                \
        }                                                            \
                                                                     \
        if ((flowControl)->sendRate < FILLP_DEFAULT_MIN_RATE) {      \
            (flowControl)->sendRate = FILLP_DEFAULT_MIN_RATE;        \
        }                                                            \
    } while (0)

struct FillpFlowControlAlg1 {
    struct FillpFlowControl *flowControl;
    double multiNumber; /* for flow control  sending_rate increasing */
    FILLP_UINT32 lossTooMuchCount;
    FILLP_UINT32 fc3DecreasStatusMaxRate;
    FILLP_UINT32 fcDecreasStatusAvgRate;
    FILLP_INT lastAjustType;        /* maintain the flow control status */
    FILLP_UINT8 lastAjustTypeCount; /* how many times enter this FC branch */
    FILLP_UINT8 fcPktLossProbeThresholdNow;
    FILLP_UINT8 fcPktLossContinueInTheRangeCount;
    FILLP_UINT8 pad[1];
};

#ifdef __cplusplus
}
#endif

#endif
