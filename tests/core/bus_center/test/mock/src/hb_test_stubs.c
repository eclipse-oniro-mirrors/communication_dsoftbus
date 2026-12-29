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

#include "softbus_error_code.h"
#include "softbus_bus_center.h"
#include "lnn_net_ledger.h"
#include "lnn_distributed_user_info.h"
#include "auth_interface.h"
#include "auth_deviceprofile.h"
#include "softbus_conn_interface.h"
#include "securec.h"

struct WifiDirectManager;

bool AuthIsCarPeerMultiUserPotentialTrusted(const DeviceInfo *device, bool isOnlyPointToPoint)
{
    (void)device;
    (void)isOnlyPointToPoint;
    return false;
}

bool CheckActiveConnection(const ConnectOption *option, bool needOccupy)
{
    (void)option;
    (void)needOccupy;
    return false;
}

struct WifiDirectManager *GetWifiDirectManager(void)
{
    return NULL;
}

int32_t JudgeDeviceTypeAndGetOsAccountIds(const NodeInfo *info, int32_t *localUserId, int32_t *peerUserId)
{
    (void)info;
    if (localUserId != NULL) {
        *localUserId = 0;
    }
    if (peerUserId != NULL) {
        *peerUserId = 0;
    }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetAllOnlineNodeNum(int32_t *nodeNum)
{
    if (nodeNum != NULL) {
        *nodeNum = 0;
    }
    return SOFTBUS_OK;
}

int32_t LnnGetRemoteNumU64Info(const char *netWorkId, InfoKey key, uint64_t *info)
{
    (void)netWorkId;
    (void)key;
    if (info != NULL) {
        *info = 0;
    }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetRemoteStrInfo(const char *netWorkId, InfoKey key, char *info, uint32_t len)
{
    (void)netWorkId;
    (void)key;
    if (info != NULL && len > 0) {
        info[0] = '\0';
    }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t GetDpPointToPointLocalUserIdByFilter(const char *peerUdid, int32_t peerUserId, HbLocalUserIdFilter filter)
{
    (void)peerUdid;
    (void)peerUserId;
    (void)filter;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnFindUserByBothUserIds(const char *udid, int32_t localUserId, int32_t peerUserId, UserInfo *outUserInfo)
{
    (void)udid;
    (void)localUserId;
    (void)peerUserId;
    if (outUserInfo != NULL) {
        (void)memset_s(outUserInfo, sizeof(UserInfo), 0, sizeof(UserInfo));
    }
    return SOFTBUS_NOT_IMPLEMENT;
}
