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

#ifndef FILLP_FC_ALG2_H
#define FILLP_FC_ALG2_H

#include "fillp/fillp_pcb.h"
#include "fillp/fillp.h"
#include "fillp_flow_control.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FC_MAX_RATE_DIVISOR 1 /* The  devisor of limited max rate */
#define FILLP_FC_MAX_RATE_BASE 1    /* The  devisor base of limited max rate */

#define FILLP_FC_STARTUP_RECV_RATE_LAST_RTT_GAIN 2

/* The base Divisor value for rate inrease gain */
#define FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_BASE 10
/* The send rate increase 50% every pack,the send rate expected increase 100% every rtt. */
#define FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1 5
/* The send rate increase 20% every pack,the send rate expected increase 130% every rtt. */
#define FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_2 2
/* The base Divisor value  for send increase */
#define FILLP_FC_STARTUP_RECV_SEND_INCREASE_BASE 100
/* When the send rate expected increase 100% every rtt,the actual increase gate is half(50%). */
#define FILLP_FC_STARTUP_RECV_SEND_INCREASE_LEVEL_1 150
/* When the send rate expected increase 130% every rtt,the actual increase gate is half(15%). */
#define FILLP_FC_STARTUP_RECV_SEND_INCREASE_LEVEL_2 115
#define FILLP_FC_STARTUP_SLOW_INCREASE_MAX_NUM 3
#define FILLP_FC_STARTUP_LOSS_THRESH 2

#define FILLP_FC_DRAIN_NUM 3
#define FILLP_FC_DRAIN_BASE 4
#define FILLP_FC_DRAIN_DIVISOR 1 // Grain radio is FILLP_FC_DRAIN_DIVISOR/FILLP_FC_DRAIN_BASE

#define FILLP_FC_PROBE_BASE 4    // This is the base Divisor of the drain value,CRUISE is 4/4 = 1
#define FILLP_FC_PROBE_GAIN 5    // GAIN is 5/4 = 1.25
#define FILLP_FC_PROBE_DRAIN 2   // DRAIN is 2/4 = 0.5
#define FILLP_FC_PROBE_BACKOFF 1 // BACKOFF is 1/4 = 0.25

#define FILLP_FC_PROBE_COMP_DIVISOR_1 1
#define FILLP_FC_PROBE_COMP_DIVISOR_2 1
#define FILLP_FC_PROBE_COMP_DIVISOR_3 1
#define FILLP_FC_PROBE_COMP_BASE 1

#define FILLP_FC_PROBE_HISTORY_WEIGHT_BASE 10 // History weight base
#define FILLP_FC_PROBE_HISTORY_WEIGHT 8       // History weight is 80%
#define FILLP_FC_PROBE_CURRENT_WEIGHT 2       // Current weight is 20%
#define FILLP_FC_PROBE_MAX_SMOTH 1            // same to enable else disable
#define FILLP_FC_PROBE_MAX_SMOTH_ENABLE 1     // 1:enable 0:disable

#define FILLP_FC_PROBE_LOSS_LEVEL 5  // 1:enable 0:disable
#define PKT_LOSS_LOW_LEVEL_ALLOW 5   // low level of packet loss allowed
#define PKT_LOSS_HIGH_LEVEL_ALLOW 20 // high level of packet loss allowed

#define FILLP_FC_MAX_PKT_LOSS_STRESH 20

enum FillpFcAlg2State {
    FILLP_FC_STATE_INIT,
    FILLP_FC_STATE_STARTUP, /* History_max_rate has calculated, just send. */
    FILLP_FC_STATE_DRAIN,   /* periodically detect , based on current rate; */
    FILLP_FC_STATE_BW_PROBE,
    FILLP_FC_STATE_BW_ERROR
};

enum FillpFc2GainBackupLevel {
    BACKOFF_LEVEL_1 = 0,
    BACKOFF_LEVEL_2,
    BACKOFF_LEVEL_3,
    BACKOFF_LEVEL_MAX,
};

#define FILLP_FC_PROBE_MAX_SAMPLE_NUM 3
#define FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM BACKOFF_LEVEL_MAX

#define FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN 16u
#define FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM 21
#define FILLP_FC_PROBE_GAIN_INDEX_OFFSET 2

#define FILLP_FC_PROBE_RTT_MAX_SAMPLE_NUM 500

struct FillpFlowControlAlg2 {
    struct FillpFlowControl *flowControl;
    FILLP_BOOL appDataMeetPackPeriodStatus;
    FILLP_BOOL appLimited;
    FILLP_UINT32 maxRecvRateSmothMark; /* kbps */
    FILLP_UINT32 maxRecvRate;          /* kbps */
    FILLP_UINT32 maxRecvRateGainIndex; /* kbps */
    FILLP_UINT32 maxRateAllowed;
    FILLP_UINT8 fcState; /* is rate detecting or stable */
    FILLP_UINT8 historyMaxRecvRateIndex;
    FILLP_UINT8 drainTimes;

    FILLP_UINT32 historyMaxRecvRateArr[FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM];
    struct FillpMaxRateSample historyMaxRecvRate; /* State for the parameterized max tracker */
    FILLP_UINT8 rateGainBackoff[FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM][FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN];
    FILLP_UINT8 sendRateComDevisor;
    FILLP_UINT32 baseSendRate;
    FILLP_UINT32 lossTooMuchCount;

    FILLP_UINT8 maxLossCount;
    FILLP_UINT8 maxLossCountLevel2; /* count of the times when loss rate is greater than 20% */
    FILLP_UINT8 rateGainBackoffLevel;

    /* Increase step */
    FILLP_UINT32 recvRateSumLastRtt;      /* The sum recv rate will reset every rtt and update when recv pack, kbps */
    FILLP_UINT32 recvRateAvgLastRtt;      /* The avg recv rate will reset every rtt and update when recv pack, kbps */
    FILLP_UINT8 recvRateNumLastRtt;       /* This is the num of recv rate */
    FILLP_UINT32 sendRateBaseLastSendRtt; /* kbps */
    FILLP_UINT32 sendRateBaseLastRecvRtt; /* kbps */
    FILLP_UINT8 sendRateIncreaseGain;
    FILLP_UINT8 sendRateIncreaseGainIndex;
    FILLP_UINT8 sendRateSlowIncreaseNum;
};

#ifdef __cplusplus
}
#endif

#endif
