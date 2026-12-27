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

#include <stdbool.h>
#include <unistd.h>
#include "securec.h"
#include "dlog.h"
#include "dnet_qdisc.h"
#include "dnet_cmd.h"

typedef int32_t (*DNetCmdInitCb)(const DNetPolicyArgs *args, void **cmd);
typedef int32_t (*DNetCmdSerializerCb)(const void *cmd, const DNetPolicyInput *input, uint8_t **data, uint32_t *len);
typedef int32_t (*DNetCmdHandlerCb)(int32_t seq, const uint8_t *data, uint32_t len);
typedef void (*DNetCmdDeinitCb)(void *cmd, uint8_t **data, uint32_t *len);
typedef void (*DNetCmdResetCb)(void);
typedef void (*DNetCmdResultCb)(void *cmd, const DNetCmdResult *result, uint8_t **data, uint32_t *len);

typedef struct {
    DNetCmdInitCb init;
    DNetCmdSerializerCb serializer;
    DNetCmdHandlerCb handler;
    DNetCmdDeinitCb deinit;
    DNetCmdResetCb reset;
    DNetCmdResultCb result;
} DNetCmdController;

static DNetPolicyRuleHandler g_policyRuleHandler = NULL;

static DNetCmdComplete g_cmdCompleteCb = NULL;
static DNetCmdEvent g_cmdEvtCb = NULL;

static DNetCmdController g_cmdHandlers[DNET_CMD_TYPE_MAX] = {
    [DNET_CMD_TYPE_RIPPLE] = {
        .init = DNetQdiscCmdInit,
        .serializer = DNetQdiscCmdSerializer,
        .handler = DNetQdiscCmdHandler,
        .deinit = DNetQdiscCmdDeinit,
        .reset = DNetQdiscCmdReset,
        .result = NULL,
    },
};

/* this function will be called only when DNetCmdHandler return 0 */
void DNetCmdCompleteNotify(int32_t seq, int32_t retCode, const uint8_t *data, uint32_t dataLen)
{
    if (g_cmdCompleteCb != NULL) {
        g_cmdCompleteCb(seq, retCode, data, dataLen);
    }
}

void DNetCmdEventNotify(const uint8_t *data, uint32_t dataLen)
{
    if (g_cmdEvtCb != NULL) {
        g_cmdEvtCb(SOFTBUS_MODULE_DNET, data, dataLen);
    }
}

static void DNetCmdReset(void)
{
    uint32_t cmdType;

    DNET_LOGI("do reset");
    for (cmdType = 0; cmdType < DNET_CMD_TYPE_MAX; cmdType++) {
        if (g_cmdHandlers[cmdType].reset == NULL) {
            continue;
        }
        g_cmdHandlers[cmdType].reset();
    }
}

int32_t DNetCmdHandler(int32_t seq, const uint8_t *data, uint32_t dataLen)
{
    DNetCmdType cmd;
    const uint8_t *dataPtr = data;
    uint32_t off = 0;
    int32_t ret = DNET_UNSUPPORT;

    if ((data == NULL) || (dataLen < sizeof(cmd))) {
        DNET_LOGE("invalid param dataLen %u cmdTypeLen %zd", dataLen, sizeof(cmd));
        return DNET_INVALID_ARGUMENT;
    }
    (void)memcpy_s(&cmd, sizeof(cmd), dataPtr, sizeof(cmd));
    DNET_BUF_OFFSET(off, dataPtr, sizeof(cmd));
    if (cmd == DNET_CMD_TYPE_RESET) {
        DNET_LOGI("cmd reset");
        DNetCmdReset();
        DNetCmdCompleteNotify(seq, DNET_OK, NULL, 0);
        return DNET_OK;
    }
    if (cmd >= DNET_CMD_TYPE_MAX) {
        DNET_LOGE("invalid cmdType %u", cmd);
        return DNET_INVALID_ARGUMENT;
    }

    if (g_cmdHandlers[cmd].handler != NULL) {
        /* as cmd handler may be sync or async, completeCb will be called by each cmd handler */
        ret = g_cmdHandlers[cmd].handler(seq, dataPtr, (uint32_t)(dataLen - off));
    }
    return ret;
}

int32_t DNetCmdInit(DNetCmdComplete completeCb, DNetCmdEvent evtCb)
{
    DNET_LOGI("Call");
    if (completeCb == NULL) {
        DNET_LOGE("nul completeCb");
        return DNET_INVALID_ARGUMENT;
    }
    g_cmdCompleteCb = completeCb;
    g_cmdEvtCb = evtCb;
    return DNET_OK;
}

void DNetCmdDeinit(void)
{
    DNET_LOGI("Call");
    DNetCmdReset();
    g_cmdCompleteCb = NULL;
    g_cmdEvtCb = NULL;
}

static int32_t DNetPolicyTypeToCmdType(DNetPolicyType type, DNetCmdType *cmdType)
{
    int32_t ret = DNET_OK;

    switch (type) {
        case DNET_POLICY_RIPPLE:
            *cmdType = DNET_CMD_TYPE_RIPPLE;
            break;
        default:
            ret = DNET_FAILED;
            break;
    }
    return ret;
}

static int32_t DNetPolicyCmdInit(const DNetPolicyArgs *args, DNetCmd *cmdPtr)
{
    DNetCmdType cmdType;
    int32_t ret = DNetPolicyTypeToCmdType(cmdPtr->type, &cmdType);
    if (ret == DNET_FAILED) {
        DNET_LOGE("invalid policyType %u", cmdPtr->type);
        return DNET_FAILED;
    }
    if (g_cmdHandlers[cmdType].init != NULL) {
        return g_cmdHandlers[cmdType].init(args, &cmdPtr->cmdPtr);
    }
    return DNET_OK;
}

static int32_t DNetPolicyCmdSerializer(DNetCmd *cmdPtr, const DNetPolicyInput *input, uint8_t **data, uint32_t *len)
{
    DNetCmdType cmdType;
    int32_t ret = DNetPolicyTypeToCmdType(cmdPtr->type, &cmdType);
    if (ret == DNET_FAILED) {
        DNET_LOGE("invalid policyType %u", cmdPtr->type);
        return DNET_FAILED;
    }
    if (g_cmdHandlers[cmdType].serializer != NULL) {
        return g_cmdHandlers[cmdType].serializer(cmdPtr->cmdPtr, input, data, len);
    }
    return DNET_OK;
}

static void DNetPolicyCmdDeinit(DNetCmd *cmdPtr, uint8_t **data, uint32_t *len)
{
    DNetCmdType cmdType;
    int32_t ret = DNetPolicyTypeToCmdType(cmdPtr->type, &cmdType);
    if (ret == DNET_FAILED) {
        DNET_LOGE("invalid policyType %u", cmdPtr->type);
        return;
    }
    if (g_cmdHandlers[cmdType].deinit != NULL) {
        g_cmdHandlers[cmdType].deinit(cmdPtr->cmdPtr, data, len);
    }
}

static void DNetPolicyCmdBasicInit(const DNetPolicyArgs *args, DNetCmd *cmdPtr)
{
    cmdPtr->type = args->type;
    cmdPtr->cb = args->cb;
    cmdPtr->obj = args->obj;
}

static void DNetPolicyCmdBasicDeinit(DNetCmd *cmdPtr)
{
    cmdPtr->type = DNET_POLICY_MAX;
    cmdPtr->cb = NULL;
    cmdPtr->obj = NULL;
}

int32_t DNetCreatePolicy(const DNetPolicyArgs *args, void **policy)
{
    DNetCmd *cmdPtr = NULL;
    if (policy == NULL) {
        DNET_LOGE("nul policy");
        return DNET_INVALID_ARGUMENT;
    }
    *policy = NULL;
    if (args == NULL) {
        DNET_LOGE("nul args");
        return DNET_INVALID_ARGUMENT;
    }
    if (args->cb == NULL) {
        DNET_LOGE("nul cb");
        return DNET_INVALID_ARGUMENT;
    }
    if ((args->type < DNET_POLICY_RIPPLE) || (args->type >= DNET_POLICY_MAX)) {
        DNET_LOGE("invalid policy type %u", args->type);
        return DNET_INVALID_ARGUMENT;
    }
    cmdPtr = (DNetCmd *)calloc(1, sizeof(DNetCmd));
    if (cmdPtr == NULL) {
        DNET_LOGE("alloc policy fail");
        return DNET_NO_MEM;
    }

    DNetPolicyCmdBasicInit(args, cmdPtr);
    if (DNetPolicyCmdInit(args, cmdPtr) != DNET_OK) {
        DNET_LOGE("policy %u cmd init fail", args->type);
        goto FAIL;
    }

    DNET_LOGD("policy %u create succ", args->type);
    *policy = cmdPtr;
    return DNET_OK;
FAIL:
    DNetPolicyCmdBasicDeinit(cmdPtr);
    free(cmdPtr);
    return DNET_FAILED;
}

/* data is free here */
static int32_t DNetPolicyCallback(const DNetCmd *cmdPtr, uint8_t *data, uint32_t len)
{
    uint8_t *dataRet = NULL;
    uint32_t dataLen;
    DNetCmdType cmdType;

    if (!data) {
        return DNET_FAILED;
    }
    /* dataLen never be greater than UINT32_MAX */
    dataLen = (uint32_t)(len + sizeof(cmdType));
    dataRet = (uint8_t *)malloc(dataLen);
    if (dataRet == NULL) {
        free(data);
        DNET_LOGE("alloc %u fail", dataLen);
        return DNET_NO_MEM;
    }

    (void)DNetPolicyTypeToCmdType(cmdPtr->type, &cmdType);
    (void)memcpy_s(dataRet, sizeof(cmdType), &cmdType, sizeof(cmdType));
    (void)memcpy_s(dataRet + sizeof(cmdType), len, data, len);
    cmdPtr->cb(cmdPtr->obj, cmdPtr->type, dataRet, dataLen);
    free(data);
    free(dataRet);
    return DNET_OK;
}

int32_t DNetUpdatePolicy(void *policy, const DNetPolicyInput *input)
{
    DNetCmd *cmdPtr = (DNetCmd *)policy;
    uint8_t *data = NULL;
    uint32_t len = 0;
    int32_t ret;

    if (policy == NULL) {
        DNET_LOGE("nul policy");
        return DNET_INVALID_ARGUMENT;
    }
    if (input == NULL) {
        DNET_LOGE("nul input");
        return DNET_INVALID_ARGUMENT;
    }
    if (DNetPolicyCmdSerializer(cmdPtr, input, &data, &len) != DNET_OK) {
        DNET_LOGE("policy %u serializer fail", cmdPtr->type);
        return DNET_FAILED;
    }
    if (len == 0) {
        DNET_LOGD("policy %u update succ, no data", cmdPtr->type);
        return DNET_OK;
    }
    ret = DNetPolicyCallback(cmdPtr, data, len);
    if (ret == DNET_OK) {
        DNET_LOGD("policy %u update succ, with data", cmdPtr->type);
    } else {
        DNET_LOGE("policy %u update fail, with data", cmdPtr->type);
    }
    return ret;
}

void DNetDestroyPolicy(void *policy)
{
    DNetCmd *cmdPtr = (DNetCmd *)policy;
    uint8_t *data = NULL;
    uint32_t len = 0;
    int32_t ret;

    if (policy == NULL) {
        DNET_LOGE("nul policy");
        return;
    }
    DNetPolicyCmdDeinit(cmdPtr, &data, &len);
    if (len != 0) {
        ret = DNetPolicyCallback(cmdPtr, data, len);
        if (ret == DNET_OK) {
            DNET_LOGD("policy %u callback succ", cmdPtr->type);
        } else {
            DNET_LOGE("policy %u callback fail", cmdPtr->type);
        }
    }
    DNetPolicyCmdBasicDeinit(cmdPtr);
    DNET_LOGD("policy %u destroy done", cmdPtr->type);
    free(policy);
}

/* The return *data should be free in DNetPolicyCallback() */
static void DNetPolicyCmdResult(DNetCmd *cmdPtr, const DNetCmdResult *result, uint8_t **data, uint32_t *len)
{
    DNetCmdType cmdType;
    int32_t ret = DNetPolicyTypeToCmdType(cmdPtr->type, &cmdType);
    if (ret == DNET_FAILED) {
        DNET_LOGE("invalid policyType %u", cmdPtr->type);
        return;
    }
    if (g_cmdHandlers[cmdType].result != NULL) {
        g_cmdHandlers[cmdType].result(cmdPtr->cmdPtr, result, data, len);
    }
}

int32_t DNetPolicyResult(void *policy, int32_t retCode, const uint8_t *data, uint32_t dataLen)
{
    DNetCmd *cmdPtr = (DNetCmd *)policy;
    DNetCmdResult result = {
        .retCode = retCode,
        .data = data,
        .dataLen = dataLen,
    };
    uint8_t *dataRet = NULL;
    uint32_t len = 0;
    int32_t ret;
    if (policy == NULL) {
        DNET_LOGE("nul policy");
        return DNET_INVALID_ARGUMENT;
    }

    DNetPolicyCmdResult(cmdPtr, &result, &dataRet, &len);
    if (len == 0) {
        DNET_LOGD("policy %u handle result succ, no data", cmdPtr->type);
        return DNET_OK;
    }
    ret = DNetPolicyCallback(cmdPtr, dataRet, len);
    if (ret == DNET_OK) {
        DNET_LOGD("policy %u result callback succ", cmdPtr->type);
    } else {
        DNET_LOGE("policy %u result callback fail", cmdPtr->type);
    }
    return ret;
}

static void DNetPolicyReset(void)
{
    if (g_policyRuleHandler == NULL) {
        DNET_LOGE("nul policyRuleHandler");
        return;
    }
    DNetCmdType cmd = DNET_CMD_TYPE_RESET;
    g_policyRuleHandler(NULL, DNET_POLICY_RIPPLE, (const uint8_t *)&cmd, sizeof(cmd));
}

int32_t DNetInitPolicy(const DNetPolicyInitArgs *args)
{
    DNET_LOGI("Call");
    if (args == NULL) {
        DNET_LOGE("nul args");
        return DNET_INVALID_ARGUMENT;
    }
    if (args->cb == NULL) {
        DNET_LOGE("nul cb");
        return DNET_INVALID_ARGUMENT;
    }
    g_policyRuleHandler = args->cb;
    return DNET_OK;
}

void DNetDeinitPolicy(void)
{
    DNET_LOGI("Call");
    DNetPolicyReset();
    g_policyRuleHandler = NULL;
    return;
}
