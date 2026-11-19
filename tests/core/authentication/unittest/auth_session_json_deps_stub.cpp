/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

/*
 * Inert link-time stubs for the auth_session_json.c external dependencies that
 * the AuthPreLinkJsonTest closure does not carry: the tests only exercise the
 * UnpackDeviceIdJson pre-link path, so no stub below is expected to be called.
 */

#include "auth_deviceprofile.h"
#include "auth_hichain_adapter.h"
#include "auth_identity_service_adapter.h"
#include "auth_interface.h"
#include "auth_manager.h"
#include "auth_session_key.h"
#include "bus_center_manager.h"
#include "lnn_common_utils.h"
#include "lnn_device_info.h"
#include "lnn_feature_capability.h"
#include "lnn_local_net_ledger.h"
#include "lnn_node_info.h"
#include "lnn_ohos_account.h"
#include "lnn_ohos_account_adapter.h"
#include "lnn_settingdata_event_monitor.h"
#include "softbus_error_code.h"

extern "C" {
const NodeInfo *LnnGetLocalNodeInfo(void)
{
    return nullptr;
}

bool IsFeatureSupport(uint64_t feature, FeatureCapability capaBit)
{
    (void)feature;
    (void)capaBit;
    return false;
}

bool IsPotentialTrustedDevice(TrustedRelationIdType idType, const char *deviceId, bool isPrecise, bool isPointToPoint)
{
    (void)idType;
    (void)deviceId;
    (void)isPrecise;
    (void)isPointToPoint;
    return false;
}

bool GetSessionKeyProfile(int32_t sessionKeyId, uint8_t *sessionKey, uint32_t *length)
{
    (void)sessionKeyId;
    (void)sessionKey;
    (void)length;
    return false;
}

int32_t LnnGetLocalByteInfo(InfoKey key, uint8_t *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

bool LnnIsDefaultOhosAccount(void)
{
    return false;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t GetAllForegroundAccountIds(int32_t **userIds, uint32_t *userIdsLen)
{
    (void)userIds;
    (void)userIdsLen;
    return SOFTBUS_ERR;
}

char *IdServiceGetCredIdByCredType(int32_t localUserId, int32_t peerUserId, int32_t credType, const char *udidHash)
{
    (void)localUserId;
    (void)peerUserId;
    (void)credType;
    (void)udidHash;
    return nullptr;
}

int32_t LnnDecryptAesGcm(AesGcmInputParam *in, uint8_t **out, uint32_t *outLen)
{
    (void)in;
    (void)out;
    (void)outLen;
    return SOFTBUS_ERR;
}

void AuthGetLatestIdByUuid(const char *uuid, AuthLinkType type, bool isMeta, AuthHandle *authHandle)
{
    (void)uuid;
    (void)type;
    (void)isMeta;
    (void)authHandle;
}

AuthManager *GetAuthManagerByAuthId(int64_t authId)
{
    (void)authId;
    return nullptr;
}

int32_t GetLatestSessionKey(const SessionKeyList *list, AuthLinkType type, int32_t *index, SessionKey *key)
{
    (void)list;
    (void)type;
    (void)index;
    (void)key;
    return SOFTBUS_ERR;
}

void DelDupAuthManager(AuthManager *auth)
{
    (void)auth;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

void LnnDumpRemotePtk(const char *oldPtk, const char *newPtk, const char *log)
{
    (void)oldPtk;
    (void)newPtk;
    (void)log;
}

int32_t LnnConvertDeviceTypeToId(const char *deviceType, uint16_t *typeId)
{
    (void)deviceType;
    (void)typeId;
    return SOFTBUS_ERR;
}

void LnnDumpSparkCheck(const unsigned char *sparkCheck, const char *log)
{
    (void)sparkCheck;
    (void)log;
}

int32_t IsSKIdFindAclInfo(int32_t sessionKeyId, char *peerUdid)
{
    (void)sessionKeyId;
    (void)peerUdid;
    return SOFTBUS_ERR;
}

int32_t LnnGetDeviceDisplayName(const char *nickName, const char *defaultName, char *deviceName, uint32_t len)
{
    (void)nickName;
    (void)defaultName;
    (void)deviceName;
    (void)len;
    return SOFTBUS_ERR;
}
}
