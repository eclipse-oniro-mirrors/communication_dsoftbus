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

#ifndef NSTACKX_DFILE_RETRY_H
#define NSTACKX_DFILE_RETRY_H

#include <stdint.h>
#include "nstackx_dfile_transfer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* for P2P */
#define NSTACKX_P2P_RETRY_FIRST_LEVEL_DROP_PACKET 1000
#define NSTACKX_P2P_RETRY_SECOND_LEVEL_DROP_PACKET 3000 /* after first and before second is stable level */
#define NSTACKX_P2P_RETRY_LAST_LEVEL_DROP_PACKET 10000
#define NSTACKX_P2P_RETRY_DECREASE_LAST_RATIO_DIVISOR 1
/* for WLAN */
#define NSTACKX_WLAN_RETRY_FIRST_LEVEL_DROP_PACKET 10
#define NSTACKX_WLAN_RETRY_SECOND_LEVEL_DROP_PACKET 1000 /* after first and before second is stable level */
#define NSTACKX_WLAN_RETRY_LAST_LEVEL_DROP_PACKET 20000

// Parameters of WLAN congestion control
#define NSTACKX_WLAN_CC_LOSS_RATE_THR 0.1
#define NSTACKX_WLAN_CC_PI_CONTROL_KP 0.3
#define NSTACKX_WLAN_CC_PI_CONTROL_KT 0.1
#define NSTACKX_WLAN_CC_MIN_SENDRATE 2
#define NSTACKX_WLAN_CC_MAX_SENDRATE_THR 0.90
#define NSTACKX_WLAN_CC_MID_SENDRATE_THR (0.8 * NSTACKX_WLAN_CC_MAX_SENDRATE_THR)
#define NSTACKX_WLAN_CC_FAST_START_TIME 8 // unit=ack interval
#define NSTACKX_WLAN_CC_FAST_START_INC_FACTOR 2
#define NSTACKX_WLAN_CC_INC_FACTOR 4
#define NSTACKX_WLAN_CC_CARRY 0.5
#define NSTACKX_DOUBLE_EPS 1e-15
#define NSTACKX_WLAN_CC_LOSS_RATE 0.8
#define NSTACKX_WLAN_CC_PI_INCREASE_THR 0.1

#define NSTACKX_RETRY_DROP_TIMES 2
#define NSTACKX_RETRY_INCREASE_INIT_RATIO_DIVISOR 5
#define NSTACKX_RETRY_INCREASE_NEXT_RATIO_DIVISOR 10
#define NSTACKX_RETRY_INCREASE_MAX_STEP_ONCETIME 3
#define NSTACKX_RETRY_INCREASE_SPEED_NETSTAT_BEST 1
#define NSTACKX_RETRY_INCREASE_SPEED_NETSTAT_BETTER 2
#define NSTACKX_RETRY_INCREASE_SPEED_NETSTAT_STABLE 3
#define NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES 5
#define NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_HIGHSPEED 18
#define NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_DECREASE 9
#define NSTACKX_RATE_UNIT 15
#define NSTACKX_FIRST_RATE_STEP 32
#define NSTACKX_SECOND_RATE_STEP 24
#define NSTACKX_THIRD_RATE_STEP 16
#define NSTACKX_RATE_STEP_EXTRA 4
#define NSTACKX_RETRY_LEAST_SENDRATE 3
#define NSTACKX_RETRY_LEAST_SENDRATE_P2P 10
#define NSTACKX_RETRY_LEAST_SENDRATE_P2P_DIVISOR 10
#define NSTACKX_RETRY_DECREASE_GRADE_LENGTH 1000
#define NSTACKX_LOCATION_HISTORY_DATA_ADDITION 1

#define NSTACKX_SECOND_RATE_RATIO 8
#define NSTACKX_THIRD_RATE_RATIO 9
#define NSTACKX_RATE_DIVISOR 10

#define NSTACKX_LIMIT_RATE_RATIO 2

#define NSTACKX_NORATE_LIMIT_RATIO 5 // limit sendrate no more than 5 * sendframerate or recvframerate
#define NSTACKX_NORATE_DIVISOR 10 // sendrate divisor
#define NSTACKX_OVERIO_DIVISOR 2 // when overio phase, sendrate / 2 every ackinterval
#define NSTACKX_FASTINC_FACTOR 15 // in fast increase phase, the sendrate increase by 15 / 10 times
#define NSTACKX_STEPINC_FACTOR 12 // in step increase phase, the sendrate increase by 12 / 10 times

/* for function */
void AdjustClientSendRate(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback);
void AdjustClientSendRateV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback);
void AdjustClientSendRateByAckDrop(PeerInfo *peerInfo, uint8_t lostAckCnt);
void AdjustAckInterval(PeerInfo *peerInfo);
#ifdef __cplusplus
}
#endif

#endif  /* #ifndef NSTACKX_DFILE_RETRY_H */
