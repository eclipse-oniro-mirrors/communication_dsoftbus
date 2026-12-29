/*
 * Copyright (c) 2019~2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_FC_ALG3_H
#define FILLP_FC_ALG3_H

#include "fillp/fillp_pcb.h"
#include "fillp/fillp.h"
#include "fillp_flow_control.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FC3_INIT_STARTUP_GAIN 3

#define FILLP_FC3_STARTUP_INCREASE_BASE 4
#define FILLP_FC3_STARTUP_INCREASE_LEVEL 5
#define FILLP_FC3_STARTUP_MEET_BW_THRESH 6
#define FILLP_FC3_STARTUP_SRTT_OVER_RTT_THRESH 5

#define FILLP_FC3_DRAIN_NUM 3
#define FILLP_FC3_DRAIN_BASE 4
#define FILLP_FC3_DRAIN_DIVISOR 1 // drain ratio is FILLP_FC3_DRAIN_DIVISOR/FILLP_FC3_DRAIN_BASE

#define FILLP_FC3_PROBE_BASE 4  // This is the base Divisor of the drain value,CRUISE is  4/4=1
#define FILLP_FC3_PROBE_GAIN 5  // GAIN is 5/4 = 1.25
#define FILLP_FC3_PROBE_DRAIN 3 // DRAIN is 3/4 = 0.75
/* When srtt is 3/5/7 times than min rtt in FC_PROBE, then to adjust baseSendRate. chenshengjun@2018.10.18. */
#define FILLP_FC3_PROBE_RTT_INCREASE_RATIO_THRESHOLD 150
#define FILLP_FC3_PROBE_PKT_LOSS_STRESH 10 /* if pack-pktloss > 10 in FC_PROBE,then enter to adjust baseSendRate. */
/* reset the baseSendRate to the 13th max rate in the history 21 rate's list */
#define FILLP_FC3_PROBE_RTT_BASE_SEND_RATE_RATIO 9
#define FILLP_FC3_PROBE_RTT_BASE_SEND_RATE_DIVISOR 10 /* 0.9 */
#define FILLP_FC3_PROBE_RECV_RATE_THRESHOLD 5

#define FILLP_FC3_STARTUP_CAP_GAIN 2 /* 2 BDP */
#define FILLP_FC3_PROBE_CAP_GAIN 2   /* 2 BDP */

/* minRtt window is 11s, make sure that minRtt window contains at least one probe_rtt(every 10 second) */
#define FILLP_FC3_HISTORY_RTT_EXPIRE_TIME (11 * 1000 * 1000)

/* the default value below equals  FILLP_FC3_HISTORY_RTT_EXPIRE_TIME/minPackInterval  */
#define FILLP_FC3_PROBE_RTT_MAX_SAMPLE_NUM 550 /* (FILLP_FC3_HISTORY_RTT_EXPIRE_TIME/FILLP_MIN_PACK_INTERVAL) */

#define FILLP_FC3_PROBE_BW_PERIOD (10 * 1000 * 1000) /* 10s */
#define FILLP_FC3_BACKOFF_PERIOD (200 * 1000)        /* 200ms */
#define FILLP_FC3_PACK_RECV_INTERVAL_SAMPLE_NUM 20   /* num of the interval in two adjacent PACK received  */

enum FillpFcAlg3State {
    FILLP_FC3_STATE_INIT,
    FILLP_FC3_STATE_STARTUP, /* History_max_rate has calculated, just send. */
    FILLP_FC3_STATE_DRAIN,   /* periodically detect , based on current rate; */
    FILLP_FC3_STATE_BW_PROBE,
    FILLP_FC3_STATE_RTT_PROBE,
    FILLP_FC3_STATE_BW_ERROR
};

struct FillpRttSample {
    FILLP_LLONG t; /* rtt time */
    FILLP_LLONG v; /* rtt value */
};

#define FILLP_FC3_PROBE_MAX_SAMPLE_NUM 3
#define FILLP_FC3_PROBE_GAIN_BACKOFF_LEVEL_NUM 3
#define FILLP_FC3_PROBE_MAX_SAMPLE_NUM_END 2

#define FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX 8
#define FILLP_FC3_PROBE_GAIN_INDEX_OFFSET 2
#define FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_NUM 11
#define FILLP_FC3_PROBE_HISTORY_PACK_MID_SAMPLE_NUM 3

struct FillpFlowControlAlg3 {
    struct FillpFlowControl *flowControl;
    FILLP_BOOL appLimited;
    FILLP_UINT32 maxRecvRate;          /* kbps */
    FILLP_UINT32 maxRecvRateGainIndex; /* kbps */
    FILLP_UINT32 maxRateAllowed;
    FILLP_UINT32 lastPackRcvRate;
    FILLP_UINT32 rcvRateMeetBwCount; /* recv rate can't inc count, when threshold, change to BW_PROBE state */
    FILLP_UINT8 fcState;             /* is rate detecting or stable */
    FILLP_UINT8 gainIndexFull;
    FILLP_UINT8 historyMaxRecvRateIndex;
    FILLP_UINT8 drainTimes;
    FILLP_BOOL drainStatus;
    struct FillpMaxRateSample historyMaxRecvRate; /* State for the parameterized max tracker */
    FILLP_UINT8 rateGainBackoffLevelArray[FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX];
    FILLP_UINT8 sendRateIncreaseGainIndex;
    FILLP_LLONG probeBwStm;  /* start time of probe bw */
    FILLP_LLONG probeRttStm; /* start time of probe rtt */
    struct FillpRttSample historyRttSample[FILLP_FC3_PROBE_RTT_MAX_SAMPLE_NUM];
    FILLP_LLONG minRtt;
    FILLP_LLONG periodMinRtt;
    FILLP_LLONG minOwdPackDelay;
    FILLP_LLONG minOwdPackArriveTime;
    FILLP_LLONG srtt;
    FILLP_UINT32 infCapTarget;      /* infight cap 1 bdp */
    FILLP_UINT32 infCapGain;        /* infight cap gain */
    FILLP_UINT32 infCap;            /* infight cap */
    FILLP_UINT32 infBytes;          /* infight number */
    FILLP_UINT32 peerRcvlistBytes;  /* data in bytes of peer recvList */
    FILLP_UINT32 peerRcvlistAckSeq; /* corresponding ack_seq of peerRcvlistBytes */
    FILLP_UINT32 drainBytes;        /* bytes need to drain in last send cycle */
    FILLP_LLONG drainTs;            /* timestamp of calc drainBytes */

    FILLP_UINT32 maxPackDeltaUs;
    FILLP_UINT32 packDeltaUsArrayIndex;
    FILLP_UINT32 packDeltaUsArray[FILLP_FC3_PACK_RECV_INTERVAL_SAMPLE_NUM];
};

#ifdef __cplusplus
}
#endif

#endif
