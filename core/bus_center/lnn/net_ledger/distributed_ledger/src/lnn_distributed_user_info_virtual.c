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

#include "lnn_distributed_user_info.h"

#include "lnn_log.h"
#include "softbus_error_code.h"
#include "softbus_def.h"

int32_t LnnInitDistributedUserLedger(void)
{
    LNN_LOGI(LNN_INIT, "init virtual distribute user ledger");
    return SOFTBUS_OK;
}

void LnnDeinitDistributedUserLedger(void)
{
}

SOFTBUS_VISIBILITY void LnnRemoveUserInfoNode(const char *udid)
{
    (void)udid;
}

int32_t LnnUpdateDistributedUserInfo(const UserInfo *userInfo, const char *udid, bool isCloudSync)
{
    (void)userInfo;
    (void)udid;
    (void)isCloudSync;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnSetUserOfflineByUdid(const char *udid, int32_t localUserId, int32_t peerUserId)
{
    (void)udid;
    (void)localUserId;
    (void)peerUserId;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnFindUserByBothUserIds(const char *udid, int32_t localUserId, int32_t peerUserId, UserInfo *outUserInfo)
{
    (void)udid;
    (void)localUserId;
    (void)peerUserId;
    (void)outUserInfo;
    return SOFTBUS_NOT_IMPLEMENT;
}
