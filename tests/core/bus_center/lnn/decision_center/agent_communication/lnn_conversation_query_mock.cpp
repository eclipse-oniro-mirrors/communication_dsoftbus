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
#include <string>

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
#include "lnn_select_rule.h"
#include "lnn_sync_info_manager.h"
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
static uint32_t g_syncInfoMsgCallCount = 0;
static LnnSyncInfoType g_lastSyncInfoMsgType = LNN_INFO_TYPE_CAPABILITY;
static std::string g_lastSyncInfoMsgNetworkId;
static uint32_t g_onRecvMsgCallCount = 0;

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
    g_flags.syncInfoSendRet = SOFTBUS_OK;
    g_flags.laneCheckLinkValidRet = SOFTBUS_OK;
    g_flags.regSyncInfoHandlerRet = SOFTBUS_OK;
    g_flags.dataSliceRet = SOFTBUS_OK;
    g_flags.fragmentWriteRet = SOFTBUS_OK;
    g_flags.fragmentParseRet = SOFTBUS_OK;
    g_flags.aggregateComplete = false;
    g_flags.aggregateMsgId = 1;
    (void)memset_s(&g_mockRemoteNodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    (void)memset_s(&g_mockLocalNodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    g_syncInfoMsgCallCount = 0;
    g_lastSyncInfoMsgType = LNN_INFO_TYPE_CAPABILITY;
    g_lastSyncInfoMsgNetworkId.clear();
    g_onRecvMsgCallCount = 0;
}

ConversationQueryMockFlags GetConversationQueryMockFlags(void)
{
    return g_flags;
}

uint32_t GetSyncInfoMsgCallCount(void)
{
    return g_syncInfoMsgCallCount;
}

LnnSyncInfoType GetLastSyncInfoMsgType(void)
{
    return g_lastSyncInfoMsgType;
}

const char *GetLastSyncInfoMsgNetworkId(void)
{
    return g_lastSyncInfoMsgNetworkId.c_str();
}

uint32_t GetOnRecvMsgCallCount(void)
{
    return g_onRecvMsgCallCount;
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

static AuthManager g_mockAuthManager;
static bool g_mockAuthManagerValid = false;

void SetMockAuthManager(const AuthManager *auth)
{
    if (auth != nullptr) {
        g_mockAuthManager = *auth;
        g_mockAuthManagerValid = true;
    } else {
        g_mockAuthManagerValid = false;
    }
}

AuthManager *GetAuthManagerByAuthId(int64_t authId)
{
    if (!g_mockAuthManagerValid) {
        return nullptr;
    }
    return &g_mockAuthManager;
}

void DelDupAuthManager(AuthManager *auth)
{
    (void)auth;
}

int32_t LnnGetNetworkIdByUdid(const char *udid, char *networkId, uint32_t len)
{
    if (udid == nullptr || networkId == nullptr || len == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (!g_mockAuthManagerValid) {
        return SOFTBUS_NOT_FIND;
    }
    (void)strcpy_s(networkId, len, "mock_disconnect_nid");
    return SOFTBUS_OK;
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

extern "C" int32_t LnnSendSyncInfoMsg(LnnSyncInfoType type, const char *networkId,
    const uint8_t *msg, uint32_t len, LnnSyncInfoMsgComplete complete)
{
    (void)msg;
    (void)len;
    (void)complete;
    g_syncInfoMsgCallCount++;
    g_lastSyncInfoMsgType = type;
    if (networkId != nullptr) {
        g_lastSyncInfoMsgNetworkId = networkId;
    }
    return g_flags.syncInfoSendRet;
}

extern "C" int32_t LnnRegSyncInfoHandler(LnnSyncInfoType type, LnnSyncInfoMsgHandler handler)
{
    (void)type;
    (void)handler;
    return g_flags.regSyncInfoHandlerRet;
}

extern "C" int32_t LnnUnregSyncInfoHandler(LnnSyncInfoType type, LnnSyncInfoMsgHandler handler)
{
    (void)type;
    (void)handler;
    return SOFTBUS_OK;
}

extern "C" int32_t LaneCheckLinkValid(const char *networkId, LaneLinkType linkType, LaneTransType transType)
{
    (void)networkId;
    (void)linkType;
    (void)transType;
    return g_flags.laneCheckLinkValidRet;
}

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

extern "C" bool IsNeedSpecifiedMainScreenPacked(const char *bundleName)
{
    (void)bundleName;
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

static void WriteBe32(uint8_t *buf, uint32_t value)
{
    buf[0] = static_cast<uint8_t>(value >> 24);
    buf[1] = static_cast<uint8_t>(value >> 16);
    buf[2] = static_cast<uint8_t>(value >> 8);
    buf[3] = static_cast<uint8_t>(value);
}

static uint32_t ReadBe32(const uint8_t *buf)
{
    return (static_cast<uint32_t>(buf[0]) << 24) | (static_cast<uint32_t>(buf[1]) << 16) |
        (static_cast<uint32_t>(buf[2]) << 8) | static_cast<uint32_t>(buf[3]);
}

static constexpr uint32_t FRAGMENT_MSG_ID_POS = 0;
static constexpr uint32_t FRAGMENT_SIZE_POS = 1;
static constexpr uint32_t FRAGMENT_OFFSET_POS = 2;
static constexpr uint32_t FRAGMENT_TOTAL_POS = 3;

int32_t WriteFragmentHeader(uint8_t *buffer, uint32_t bufferLen, const DataFragmentInfo *header)
{
    if (g_flags.fragmentWriteRet != SOFTBUS_OK) {
        return g_flags.fragmentWriteRet;
    }
    if (buffer == nullptr || header == nullptr || bufferLen < FRAGMENT_HEADER_LEN) {
        return SOFTBUS_INVALID_PARAM;
    }
    WriteBe32(buffer + FRAGMENT_MSG_ID_POS * sizeof(uint32_t), header->msgId);
    WriteBe32(buffer + FRAGMENT_SIZE_POS * sizeof(uint32_t), header->size);
    WriteBe32(buffer + FRAGMENT_OFFSET_POS * sizeof(uint32_t), header->offset);
    WriteBe32(buffer + FRAGMENT_TOTAL_POS * sizeof(uint32_t), header->total);
    return SOFTBUS_OK;
}

int32_t ParseFragmentHeader(const uint8_t *data, uint32_t dataLen, DataFragmentInfo *header)
{
    if (g_flags.fragmentParseRet != SOFTBUS_OK) {
        return g_flags.fragmentParseRet;
    }
    if (data == nullptr || header == nullptr || dataLen < FRAGMENT_HEADER_LEN) {
        return SOFTBUS_INVALID_PARAM;
    }
    header->msgId = ReadBe32(data + FRAGMENT_MSG_ID_POS * sizeof(uint32_t));
    header->size = ReadBe32(data + FRAGMENT_SIZE_POS * sizeof(uint32_t));
    header->offset = ReadBe32(data + FRAGMENT_OFFSET_POS * sizeof(uint32_t));
    header->total = ReadBe32(data + FRAGMENT_TOTAL_POS * sizeof(uint32_t));
    return SOFTBUS_OK;
}

bool IsFeatureSupport(uint64_t feature, FeatureCapability capaBit)
{
    return ((feature & (1ULL << static_cast<uint64_t>(capaBit))) != 0);
}

int32_t DataSlice(const char *udid, const DataFragmentMsgInfo *info, LnnEventExtra *extra, bool isAckMsg)
{
    (void)udid;
    (void)info;
    (void)extra;
    (void)isAckMsg;
    return g_flags.dataSliceRet;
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
    g_onRecvMsgCallCount++;
}

int32_t DataAggregate(
    const uint8_t *data, uint32_t dataLen, uint8_t **assembledData, uint32_t *assembledLen, uint32_t *msgId)
{
    if (assembledData == nullptr || assembledLen == nullptr || msgId == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (!g_flags.aggregateComplete || data == nullptr || dataLen < FRAGMENT_HEADER_LEN) {
        return SOFTBUS_OK;
    }
    uint32_t payloadLen = dataLen - FRAGMENT_HEADER_LEN;
    *assembledData = static_cast<uint8_t *>(SoftBusCalloc(payloadLen));
    if (*assembledData == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    if (payloadLen > 0 && memcpy_s(*assembledData, payloadLen, data + FRAGMENT_HEADER_LEN, payloadLen) != EOK) {
        SoftBusFree(*assembledData);
        *assembledData = nullptr;
        return SOFTBUS_MEM_ERR;
    }
    *assembledLen = payloadLen;
    *msgId = g_flags.aggregateMsgId;
    return SOFTBUS_OK;
}
