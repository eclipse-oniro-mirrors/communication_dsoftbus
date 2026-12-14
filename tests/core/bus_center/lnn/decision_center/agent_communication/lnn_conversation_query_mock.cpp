/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "lnn_conversation_query_mock.h"

#include <securec.h>
#include <cstring>

#include "auth_interface.h"
#include "auth_manager.h"
#include "bus_center_manager.h"
#include "lnn_bus_center_ipc.h"
#include "lnn_cloud_query_fragment.h"
#include "lnn_compress.h"
#include "lnn_device_cloud_convergence_struct.h"
#include "lnn_distributed_net_ledger.h"
#include "lnn_feature_capability.h"
#include "lnn_lane_interface.h"
#include "lnn_local_net_ledger.h"
#include "lnn_ohos_account.h"
#include "lnn_ohos_account_adapter.h"
#include "softbus_access_token_adapter.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_timer.h"
#include "softbus_bus_center.h"
#include "softbus_error_code.h"

static ConversationQueryMockFlags g_flags;
static NodeInfo g_mockRemoteNodeInfo;
static NodeInfo g_mockLocalNodeInfo;
static NodeInfo *g_mockRemoteDevInfo = nullptr;
static int32_t g_mockRemoteDevNum = 0;
static const uint64_t MOCK_SYS_TIME_MS = 1000;

void SetConversationQueryMockFlags(const ConversationQueryMockFlags *flags)
{
    if (flags == nullptr) {
        return;
    }
    g_flags = *flags;
}

void ResetConversationQueryMockFlags(void)
{
    (void)memset_s(&g_flags, sizeof(g_flags), 0, sizeof(g_flags));
    g_flags.msgId = 1;
    g_flags.onlineState = false;
    g_flags.isDefaultAccount = true;
    g_flags.judgeUserRet = 0;
    g_flags.dataCompressRet = SOFTBUS_OK;
    g_flags.regAuthTransRet = SOFTBUS_OK;
    g_flags.remoteStrRet = SOFTBUS_OK;
    g_flags.authId = -1;
    g_flags.getAllRemoteDevRet = SOFTBUS_NOT_IMPLEMENT;
    g_flags.remoteDevNum = 0;
    g_flags.getAllDevicesUdidRet = SOFTBUS_NOT_IMPLEMENT;
    g_flags.udidCount = 0;
    g_flags.laneManagerNull = true;
    (void)memset_s(&g_mockRemoteNodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    (void)memset_s(&g_mockLocalNodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
}

ConversationQueryMockFlags GetConversationQueryMockFlags(void)
{
    return g_flags;
}

void SetMockRemoteNodeInfo(const NodeInfo *info)
{
    if (info != nullptr) {
        g_mockRemoteNodeInfo = *info;
    }
}

void SetMockLocalNodeInfo(const NodeInfo *info)
{
    if (info != nullptr) {
        g_mockLocalNodeInfo = *info;
    }
}

void SetMockRemoteDevInfo(NodeInfo *info, int32_t num)
{
    g_mockRemoteDevInfo = info;
    g_mockRemoteDevNum = num;
    g_flags.getAllRemoteDevRet = (num > 0) ? SOFTBUS_OK : SOFTBUS_NOT_IMPLEMENT;
    g_flags.remoteDevNum = num;
}

bool LnnGetOnlineStateById(const char *id, IdCategory type)
{
    return g_flags.onlineState;
}

int32_t LnnGetRemoteNodeInfoById(const char *id, IdCategory type, NodeInfo *info)
{
    if (id == nullptr || info == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.remoteNodeInfoRet != SOFTBUS_OK) {
        return g_flags.remoteNodeInfoRet;
    }
    if (type == CATEGORY_NETWORK_ID && strcmp(id, g_mockRemoteNodeInfo.networkId) == 0) {
        *info = g_mockRemoteNodeInfo;
        return SOFTBUS_OK;
    }
    if (type == CATEGORY_UDID && strcmp(id, g_mockRemoteNodeInfo.deviceInfo.deviceUdid) == 0) {
        *info = g_mockRemoteNodeInfo;
        return SOFTBUS_OK;
    }
    return SOFTBUS_ERR;
}

int32_t LnnGetRemoteStrInfo(const char *networkId, InfoKey key, char *info, uint32_t len)
{
    if (info == nullptr || networkId == nullptr || len == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.remoteStrRet != SOFTBUS_OK) {
        return g_flags.remoteStrRet;
    }
    if (key == STRING_KEY_UUID) {
        (void)strcpy_s(info, len, "mock_uuid");
    } else if (key == STRING_KEY_DEV_UDID) {
        (void)strcpy_s(info, len, "mock_udid");
    }
    return SOFTBUS_OK;
}

int32_t LnnGetLocalNodeInfoSafe(NodeInfo *info)
{
    if (info == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.localNodeInfoRet == SOFTBUS_OK) {
        *info = g_mockLocalNodeInfo;
    }
    return g_flags.localNodeInfoRet;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    if (info == nullptr || len == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    return SOFTBUS_OK;
}

int32_t LnnGetLocalNum64Info(InfoKey key, int64_t *info)
{
    if (info == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.localNum64Ret != SOFTBUS_OK) {
        return g_flags.localNum64Ret;
    }
    *info = g_flags.localAccountId;
    return SOFTBUS_OK;
}

int32_t LnnSetLocalNum64Info(InfoKey key, int64_t info)
{
    return SOFTBUS_OK;
}

int32_t LnnInitLocalLedger(void)
{
    return SOFTBUS_OK;
}

void LnnDeinitLocalLedger(void) { }

bool LnnIsDefaultOhosAccount(void)
{
    return g_flags.isDefaultAccount;
}

bool SoftBusCheckIsAccessAndRecordAccessToken(uint64_t tokenId, const char *permission)
{
    return g_flags.udidAuthorized;
}

int32_t JudgeDeviceTypeAndGetOsAccountIds(void)
{
    return g_flags.judgeUserRet;
}

uint32_t GenerateMsgId(void)
{
    return g_flags.msgId;
}

void AuthDeviceGetLatestIdByUuid(const char *uuid, AuthLinkType type, AuthHandle *authHandle)
{
    if (authHandle != nullptr) {
        authHandle->authId = g_flags.authId;
    }
}

int32_t DataCompress(uint8_t *in, uint32_t inLen, uint8_t **out, uint32_t *outLen)
{
    if (out == nullptr || outLen == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.dataCompressRet != SOFTBUS_OK) {
        return g_flags.dataCompressRet;
    }
    *out = static_cast<uint8_t *>(SoftBusMalloc(inLen));
    if (*out == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    (void)memcpy_s(*out, inLen, in, inLen);
    *outLen = inLen;
    return SOFTBUS_OK;
}

int32_t RegAuthTransListener(int32_t module, const AuthTransListener *listener)
{
    return g_flags.regAuthTransRet;
}

void UnregAuthTransListener(int32_t module) { }

void DataFragmentInit(void) { }

uint64_t SoftBusGetSysTimeMs(void)
{
    return MOCK_SYS_TIME_MS;
}

uint64_t SoftBusGetTimeMs(void)
{
    return MOCK_SYS_TIME_MS;
}

LnnLaneManager *GetLaneManager(void)
{
    if (g_flags.laneManagerNull) {
        return nullptr;
    }
    static LnnLaneManager mgr;
    return &mgr;
}

extern "C" int32_t LnnGetAllRemoteDevInfoPacked(NodeInfo **info, int32_t *nums)
{
    if (info == nullptr || nums == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.getAllRemoteDevRet != SOFTBUS_OK) {
        *info = nullptr;
        *nums = 0;
        return g_flags.getAllRemoteDevRet;
    }
    *nums = g_mockRemoteDevNum;
    if (g_mockRemoteDevNum <= 0) {
        *info = nullptr;
        return SOFTBUS_OK;
    }
    *info = static_cast<NodeInfo *>(SoftBusCalloc(sizeof(NodeInfo) * g_mockRemoteDevNum));
    if (*info == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    for (int32_t i = 0; i < g_mockRemoteDevNum; i++) {
        (*info)[i] = g_mockRemoteDevInfo[i];
    }
    return SOFTBUS_OK;
}

extern "C" int32_t LnnGetAllDevicesUdidPacked(bool isCloud, char (**udidList)[UDID_BUF_LEN], uint32_t *count)
{
    if (udidList == nullptr || count == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (g_flags.getAllDevicesUdidRet != SOFTBUS_OK || g_flags.udidCount == 0) {
        *udidList = nullptr;
        *count = 0;
        return g_flags.getAllDevicesUdidRet;
    }
    *count = g_flags.udidCount;
    *udidList = static_cast<char (*)[UDID_BUF_LEN]>(SoftBusCalloc(sizeof(char[UDID_BUF_LEN]) * g_flags.udidCount));
    if (*udidList == nullptr) {
        *count = 0;
        return SOFTBUS_MALLOC_ERR;
    }
    for (uint32_t i = 0; i < g_flags.udidCount; i++) {
        if (strcpy_s((*udidList)[i], UDID_BUF_LEN, g_mockRemoteDevInfo[i].deviceInfo.deviceUdid) != EOK) {
            SoftBusFree(*udidList);
            *udidList = nullptr;
            *count = 0;
            return SOFTBUS_MEM_ERR;
        }
    }
    return SOFTBUS_OK;
}

extern "C" int32_t LnnRetrieveDeviceInfoByNetworkIdPacked(const char *networkId, NodeInfo *info)
{
    (void)networkId;
    (void)info;
    return SOFTBUS_NOT_IMPLEMENT;
}

extern "C" int32_t LnnRetrieveDeviceInfoByUdidPacked(const char *udid, NodeInfo *deviceInfo)
{
    (void)udid;
    (void)deviceInfo;
    return SOFTBUS_NOT_IMPLEMENT;
}

extern "C" bool IsMultiScreenDevicePacked(void)
{
    return false;
}

extern "C" int32_t PostLnnCloudEventPacked(
    LnnCloudMsgType event, LnnCloudHandler handler, const void *obj, uint32_t size, uint64_t delayMs)
{
    (void)event;
    (void)handler;
    (void)obj;
    (void)size;
    (void)delayMs;
    return SOFTBUS_OK;
}

extern "C" int32_t RemoveLnnCloudEventPacked(LnnCloudMsgType event, LnnCloudRemoveCompareFunc func, void *param)
{
    (void)event;
    (void)func;
    (void)param;
    return SOFTBUS_OK;
}

extern "C" void AntiSleepHoldRunningLockPacked(int32_t timeOutMs)
{
    (void)timeOutMs;
}

extern "C" void AntiSleepUnHoldRunningLockPacked(void) { }

int32_t AuthPostTransData(AuthHandle authHandle, const AuthTransData *dataInfo)
{
    (void)authHandle;
    (void)dataInfo;
    return SOFTBUS_OK;
}

int32_t WriteFragmentHeader(uint8_t *buffer, uint32_t bufferLen, const DataFragmentInfo *header)
{
    (void)buffer;
    (void)bufferLen;
    (void)header;
    return SOFTBUS_OK;
}

bool IsFeatureSupport(uint64_t feature, FeatureCapability capaBit)
{
    return ((feature & (1ULL << (uint64_t)capaBit)) != 0);
}

int32_t DataSlice(const char *udid, const DataFragmentMsgInfo *info, LnnEventExtra *extra, bool isAckMsg)
{
    (void)udid;
    (void)info;
    (void)extra;
    (void)isAckMsg;
    return SOFTBUS_OK;
}

int32_t DataDecompress(uint8_t *in, uint32_t inLen, uint8_t **out, uint32_t *outLen)
{
    if (in == nullptr || out == nullptr || outLen == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    *out = static_cast<uint8_t *>(SoftBusMalloc(inLen));
    if (*out == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    if (memcpy_s(*out, inLen, in, inLen) != EOK) {
        SoftBusFree(*out);
        *out = nullptr;
        return SOFTBUS_MEM_ERR;
    }
    *outLen = inLen;
    return SOFTBUS_OK;
}

void OnConversationRecvMsg(const ConversationBusiness *info, const char *deviceId, const char *data, uint32_t dataLen)
{
    (void)info;
    (void)deviceId;
    (void)data;
    (void)dataLen;
}

int32_t DataAggregate(
    const uint8_t *data, uint32_t dataLen, uint8_t **assembledData, uint32_t *assembledLen, uint32_t *msgId)
{
    (void)data;
    (void)dataLen;
    (void)assembledData;
    (void)assembledLen;
    (void)msgId;
    return SOFTBUS_OK;
}
