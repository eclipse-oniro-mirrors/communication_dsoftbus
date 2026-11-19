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
 * Inert link-time stubs for the auth_session_json.c dependencies whose real
 * implementations cannot join the AuthPreLinkJsonTest closure:
 * - the local net ledger getters live in lnn_local_net_ledger.c, which drags in
 *   the whole ledger subsystem (file storage, cloud sync, capabilities);
 * - GetConnId lives in auth_connection.c together with GetFd, which the mock
 *   must keep overriding for the gmock seam.
 */

#include "auth_connection.h"
#include "bus_center_manager.h"
#include "lnn_local_net_ledger.h"
#include "softbus_error_code.h"

extern "C" {
const NodeInfo *LnnGetLocalNodeInfo(void)
{
    return nullptr;
}

int32_t LnnGetLocalByteInfo(InfoKey key, uint8_t *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

uint32_t GetConnId(uint64_t connId)
{
    (void)connId;
    return 0;
}
}
