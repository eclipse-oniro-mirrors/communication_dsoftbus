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

#include "lnn_decision_db.h"
#include "bus_center_manager.h"
#include "lnn_local_net_ledger.h"
#include "softbus_error_code.h"

int32_t LnnGenerateCeParams(bool isUnlocked)
{
    (void)isUnlocked;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    (void)key;
    if (info && len > 0) { info[0] = '\0'; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx)
{
    (void)key; (void)ifIdx;
    if (info && len > 0) { info[0] = '\0'; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalNum16Info(InfoKey key, int16_t *info)
{
    (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalNumU32Info(InfoKey key, uint32_t *info)
{
    (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetLocalBoolInfo(InfoKey key, bool *info, uint32_t len)
{
    (void)key; (void)len;
    if (info) { *info = false; }
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t HandleDeviceInfoIfUdidChanged(void)
{
    return SOFTBUS_OK;
}
