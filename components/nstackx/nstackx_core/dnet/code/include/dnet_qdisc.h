/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

#ifndef DNET_QDISC_H
#define DNET_QDISC_H
#include <stdint.h>
#include <stdbool.h>
#include "dnet.h"
#include "tx_bitrate.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DNET_MAX_QDISC_NAME_LEN IF_NAMESIZE

typedef enum {
    DNET_SCHED_RIPPLE_UNSPEC,
    DNET_SCHED_RIPPLE_CMD,
    DNET_SCHED_RIPPLE_BURST_MARK,
    DNET_SCHED_RIPPLE_FLOOD_MARK,
    DNET_SCHED_RIPPLE_BURST_MIN_INTERVAL,
    DNET_SCHED_RIPPLE_BURST_INTERVAL,
    DNET_SCHED_RIPPLE_FLOOD_CLOSE_TIME,
} DNetSchedRipplePara;

typedef enum {
    DNET_SCHED_UNSPEC,
    DNET_SCHED_MARK,
    DNET_SCHED_RIPPLE,
} DNetSchedType;

typedef enum {
    DNET_SCHED_CMD_UNSPEC = 0,
    DNET_SCHED_CMD_ADD = 1,
    DNET_SCHED_CMD_CHANGE = 2,
    DNET_SCHED_CMD_DELETE = 3,
    DNET_SCHED_CMD_MAX = 4,
} DNetSchedCmd;

typedef enum {
    DNET_QDISC_CMD_ADD = 1,
    DNET_QDISC_CMD_CHANGE = 2,
    DNET_QDISC_CMD_REPLACE = 3,
    DNET_QDISC_CMD_DELETE = 4,
} DNetQdiscCmd;

typedef enum {
    DNET_QDISC_STATE_INIT, /* qdisc not set */
    DNET_QDISC_STATE_ROOT, /* qdisc set, ripple not set */
    DNET_QDISC_STATE_RIPPLE, /* qdisc and ripple both set */
} DNetQdiscCmdState;

typedef struct {
    DNetQdiscCmd cmd;
    char ifName[IF_NAMESIZE];
    char qdiscName[DNET_MAX_QDISC_NAME_LEN];
    uint32_t parent;
} DNetQdiscBasic;

typedef struct {
    DNetQdiscBasic basic;
    uint32_t handle;
} DNetQdiscDef;

typedef struct {
    DNetQdiscBasic basic;
    uint32_t mark;
    DNetSchedCmd rippleCmd;
    uint32_t burstMark;
    uint32_t floodMark;
    uint32_t floodOpenTime; /* us */
    uint32_t burstMinInterval; /* us */
    uint32_t burstInterval; /* us */
    uint32_t floodCloseTime; /* us */
} DNetQdiscRipple;

typedef struct {
    uint32_t frameIntervalAvg;
    uint32_t jitterAvg;
    uint32_t frameLengthAvg;
    uint32_t floodCloseTime; /* us */
    uint32_t rootHandle;
    uint32_t burstParent;
    uint32_t floodParent;
    uint32_t burstMark;
    uint32_t floodMark;
    DNetPolicyRippleArgs info;
    TxBitrate bitrate;
    DNetQdiscCmdState state;
} DNetQdiscCmdInfo;

int32_t DNetQdiscCmdInit(const DNetPolicyArgs *args, void **cmd);
int32_t DNetQdiscCmdSerializer(const void *cmd, const DNetPolicyInput *input, uint8_t **data, uint32_t *len);
int32_t DNetQdiscCmdHandler(int32_t seq, const uint8_t *data, uint32_t dataLen);
void DNetQdiscCmdDeinit(void *cmd, uint8_t **data, uint32_t *len);
void DNetQdiscCmdReset(void);

#ifdef __cplusplus
}
#endif

#endif /* DNET_QDISC_H */
