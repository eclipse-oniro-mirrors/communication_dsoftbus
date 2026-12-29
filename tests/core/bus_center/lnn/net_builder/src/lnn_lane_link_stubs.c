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

#include "lnn_lane_link.h"
#include "lnn_lane_common.h"
#include "softbus_error_code.h"

uint64_t GenerateLaneId(const char *localUdid, const char *remoteUdid, LaneLinkType linkType)
{
    (void)localUdid;
    (void)remoteUdid;
    (void)linkType;
    return 0;
}

int32_t GetAllLinkWithDevId(const char *peerUdid, LaneLinkType **linkList, uint8_t *linkCnt)
{
    (void)peerUdid;
    if (linkList != NULL) {
        *linkList = NULL;
    }
    if (linkCnt != NULL) {
        *linkCnt = 0;
    }
    return SOFTBUS_NOT_FIND;
}

int32_t LaneInfoProcess(const LaneLinkInfo *linkInfo, LaneConnInfo *connInfo, LaneProfile *profile)
{
    (void)linkInfo;
    (void)connInfo;
    (void)profile;
    return SOFTBUS_NOT_IMPLEMENT;
}
