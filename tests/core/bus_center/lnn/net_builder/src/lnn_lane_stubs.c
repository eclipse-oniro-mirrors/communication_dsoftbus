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

#include "lnn_distributed_net_ledger.h"
#include "lnn_connection_addr_utils.h"
#include "lnn_file_utils.h"
#include "softbus_error_code.h"
#include "softbus_bus_center.h"
#include "lnn_lane_link.h"

void LnnUpdateDistributedUserInfoOnOnline(const NodeInfo *info)
{
    (void)info;
}

bool LnnIsConnectionAddrInvalid(const ConnectionAddr *addr)
{
    (void)addr;
    return false;
}

int32_t LnnSetUserOfflineByUdid(const char *udid, int32_t localUserId, int32_t peerUserId)
{
    (void)udid;
    (void)localUserId;
    (void)peerUserId;
    return SOFTBUS_NOT_IMPLEMENT;
}

int32_t LnnGetFullStoragePath(LnnFileId id, char *path, uint32_t len)
{
    (void)id;
    (void)path;
    (void)len;
    return SOFTBUS_NOT_IMPLEMENT;
}

void NotifyLinkFailForForceDown(uint32_t requestId, int32_t reason)
{
    (void)requestId;
    (void)reason;
}

void RecycleP2pLinkedReqByLinkType(const char *peerNetworkId, LaneLinkType linkType)
{
    (void)peerNetworkId;
    (void)linkType;
}

int32_t WifiDirectReconnectDevice(uint32_t p2pRequestId)
{
    (void)p2pRequestId;
    return SOFTBUS_NOT_IMPLEMENT;
}
