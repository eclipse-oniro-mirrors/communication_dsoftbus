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

#ifndef DNET_H
#define DNET_H
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <net/if.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DNET_EXPORT __attribute__((visibility("default")))

/* error code */
#define DNET_OK        0
#define DNET_FAILED    (-1)
#define DNET_UNSUPPORT (-2)
#define DNET_INVALID_ARGUMENT (-3)
#define DNET_NO_WORKING_CHLOAD (-4)
#define DNET_UNINIT (-5)
#define DNET_ALREADY_INITED (-6)
#define DNET_NO_MEM (-7)
#define DNET_NUM_LIMIT (-8)

typedef enum {
    DNET_LOG_OFF     = 0,
    DNET_LOG_FATAL   = 1,
    DNET_LOG_ERROR   = 2,
    DNET_LOG_WARNING = 3,
    DNET_LOG_INFO    = 4,
    DNET_LOG_DEBUG   = 5
} DNetLogLevel;

typedef enum {
    DNET_DEVICE_HISI = 1,
    DNET_DEVICE_QCOM = 2,
    DNET_DEVICE_MTK = 3
} DNetDeviceType;

typedef enum {
    DNET_CMD_TYPE_RIPPLE = 0,
    DNET_CMD_TYPE_MAX,
    DNET_CMD_TYPE_RESET,
} DNetCmdType;

typedef enum {
    DNET_QDISC_TYPE_DEF = 1,
    DNET_QDISC_TYPE_RIPPLE = 2,
    DNET_QDISC_TYPE_STATS = 3, /* used by softbus */
} DNetQdiscType;

#pragma pack(1)
/* must be same as the structure defined in netd */
typedef struct {
    uint32_t qdiscId;
    uint32_t packets; /* number of enqueued packets   */
    uint64_t bytes; /* number of enqueued bytes */
    uint32_t drops; /* Packets dropped because of lack of resources */
    uint32_t overlimits; /* number of enqueues over the limit */
    uint32_t requeues; /* number of requeues */
} DNetQdiscHandleStats;
#pragma pack()

typedef struct {
    int reserved;
} DNetInitArgs;

typedef struct {
    DNetDeviceType type;
    union {
        struct {
            const char *ifName;
        } hisiArgs;

        struct {
            const char *ifName;
        } qcomArgs;

        struct {
            const char *ifName;
        } mtkArgs;
    };
} DNetOpenDeviceArgs;

typedef struct {
    uint32_t freq;
    uint32_t chload;
    int noise;
    int isWorkingChannel;
} DNetChannel;

typedef void (*DNetChannelHandler)(void *obj, const DNetChannel *channels, uint32_t channelNum);
typedef void (*DNetErrorHandler)(void *obj, int error);
typedef int (*DNetLogPrint)(int prio, const char *tag, const char *fmt, va_list ap);

DNET_EXPORT int DNetInit(const DNetInitArgs *args);
DNET_EXPORT int DNetDeinit(void);
DNET_EXPORT int DNetSetLogLevel(DNetLogLevel level);
DNET_EXPORT int DNetOpenDevice(const DNetOpenDeviceArgs *args, void **device);
DNET_EXPORT int DNetCloseDevice(void *device);
DNET_EXPORT int DNetStartGetWorkingChannel(void *device);
DNET_EXPORT int DNetStopGetWorkingChannel(void *device);
DNET_EXPORT int DNetGetWorkingChannel(void *device, DNetChannel *channel);
DNET_EXPORT int DNetGetAllChannel(void *device, DNetChannel *channel, uint32_t *channelNum);
DNET_EXPORT int DNetSetChannelHandler(void *device, const DNetChannelHandler handler, void *obj);
DNET_EXPORT int DNetSetErrorHandler(void *device, const DNetErrorHandler handler, void *obj);
DNET_EXPORT int DNetLogInit(const DNetLogPrint handler);

#define DNET_MAX_IFNAME_LEN IF_NAMESIZE

typedef enum {
    DNET_POLICY_RIPPLE = 1,
    DNET_POLICY_MAX,
} DNetPolicyType;

typedef struct {
    char devName[IF_NAMESIZE];
    DNetDeviceType chipType;
} DNetPolicyRippleArgs;

typedef void (*DNetPolicyRuleHandler)(void *obj, DNetPolicyType type, const uint8_t *data, uint32_t dataLen);

typedef struct {
    DNetPolicyType type;
    DNetPolicyRuleHandler cb;
    void *obj;
    union {
        DNetPolicyRippleArgs rippleArgs;
    };
} DNetPolicyArgs;

typedef struct {
    bool enabled;
    const uint8_t *data;
    uint32_t dataLen;
} DNetPolicyRippleInput;

typedef struct {
    union {
        DNetPolicyRippleInput rippleInput;
    };
} DNetPolicyInput;

typedef struct {
    DNetPolicyRuleHandler cb;
} DNetPolicyInitArgs;

DNET_EXPORT int32_t DNetInitPolicy(const DNetPolicyInitArgs *args);
DNET_EXPORT void DNetDeinitPolicy(void);
DNET_EXPORT int32_t DNetCreatePolicy(const DNetPolicyArgs *args, void **policy);
DNET_EXPORT int32_t DNetUpdatePolicy(void *policy, const DNetPolicyInput *input);
DNET_EXPORT int32_t DNetPolicyResult(void *policy, int32_t retCode, const uint8_t *data, uint32_t dataLen);
DNET_EXPORT void DNetDestroyPolicy(void *policy);

typedef void (*DNetCmdComplete)(int32_t seq, int32_t retCode, const uint8_t *data, uint32_t dataLen);
typedef void (*DNetCmdEvent)(int32_t module, const uint8_t *data, uint32_t dataLen);

DNET_EXPORT int32_t DNetCmdInit(DNetCmdComplete completeCb, DNetCmdEvent evtCb);
DNET_EXPORT void DNetCmdDeinit(void);
DNET_EXPORT int32_t DNetCmdHandler(int32_t seq, const uint8_t *data, uint32_t dataLen);

#ifdef __cplusplus
}
#endif

#endif
