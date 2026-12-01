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

#include "bus_center_manager.h"
#include "lnn_distributed_net_ledger_struct.h"
#include "auth_manager.h"
#include "auth_session_key.h"
#include "auth_deviceprofile.h"
#include "auth_session_fsm.h"
#include "auth_device.h"
#include "softbus_error_code.h"

int32_t LnnConvertDlId(const char *srcId, IdCategory srcType, IdCategory dstType, char *dstId, uint32_t len)
{
    (void)srcId; (void)srcType; (void)dstType;
    if (dstId && len > 0) { dstId[0] = '\0'; }
    return SOFTBUS_NOT_FIND;
}

int32_t LnnGetRemoteNumU32Info(const char *networkId, InfoKey key, uint32_t *info)
{
    (void)networkId; (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnRetrieveDeviceInfoByNetworkIdPacked(const char *networkId, NodeInfo *info)
{
    (void)networkId; (void)info;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t AuthDeviceSetIsCreatedSessionKey(int64_t authId, const bool isCreatedSessionKey)
{
    (void)authId; (void)isCreatedSessionKey;
    return SOFTBUS_OK;
}

void DelDupAuthManager(AuthManager *auth) { (void)auth; }

AuthManager *GetAuthManagerByAuthId(int64_t authId)
{
    (void)authId;
    return NULL;
}

int32_t GetSessionKeyByIndex(const SessionKeyList *list, int32_t index, AuthLinkType type, SessionKey *key)
{
    (void)list; (void)index; (void)type; (void)key;
    return SOFTBUS_NOT_FIND;
}

void UpdateGroupShareToDp(SoftBusAclInfo *peerAclInfo, int32_t creIdType, SessionKey sessionKey, bool isNeedUpdateDk)
{
    (void)peerAclInfo; (void)creIdType; (void)sessionKey; (void)isNeedUpdateDk;
}

int32_t AuthRegisterToDpDelay(void) { return SOFTBUS_OK; }

void AuthRemoveDeviceKeyByUdidPacked(const char *udidOrHash) { (void)udidOrHash; }

int32_t AuthSessionProcessAuthDataByconnId(uint64_t connId, int64_t authSeq, const uint8_t *data, uint32_t len)
{
    (void)connId; (void)authSeq; (void)data; (void)len;
    return SOFTBUS_OK;
}
