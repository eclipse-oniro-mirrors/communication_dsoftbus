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

#include <stdint.h>
#include "bus_center_manager.h"
#include "lnn_distributed_net_ledger_struct.h"
#include "softbus_def.h"
#include "softbus_error_code.h"

int32_t LnnConvertDlId(const char *srcId, IdCategory srcType, IdCategory dstType, char *dstId, uint32_t len)
{
    (void)srcId;
    (void)srcType;
    (void)dstType;
    if (dstId && len > 0) { dstId[0] = '\0'; }
    return SOFTBUS_NOT_FIND;
}

int32_t LnnGetRemoteNumU32Info(const char *networkId, InfoKey key, uint32_t *info)
{
    (void)networkId;
    (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetRemoteStrInfo(const char *networkId, InfoKey key, char *info, uint32_t len)
{
    (void)networkId;
    (void)key;
    if (info && len > 0) { info[0] = '\0'; }
    return SOFTBUS_NOT_IMPLEMENT;
}

SOFTBUS_VISIBILITY int32_t LnnGetOhosAccountInfoByUserId(int32_t userId, uint8_t *accountHash, uint32_t len)
{
    (void)userId;
    if (accountHash && len > 0) { accountHash[0] = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

SOFTBUS_VISIBILITY int32_t LnnGetAccountIdByUserId(int32_t userId, int64_t *accountId,
    uint8_t *accountHash, uint32_t len)
{
    (void)userId;
    if (accountId) { *accountId = 0; }
    if (accountHash && len > 0) { accountHash[0] = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

SOFTBUS_VISIBILITY bool SpecifiedAccountIsDefaultAccount(uint8_t *accountHash)
{
    (void)accountHash;
    return false;
}
