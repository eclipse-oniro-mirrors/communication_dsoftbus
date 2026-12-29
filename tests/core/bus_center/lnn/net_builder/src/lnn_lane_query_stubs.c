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
#include "lnn_lane_link_conflict.h"
#include "lnn_select_rule.h"
#include "lnn_lane_dfx.h"
#include "lnn_lane_link_ledger.h"
#include "lnn_lane_model.h"
#include "lnn_lane_listener.h"
#include "lnn_async_callback_utils.h"
#include "lnn_trans_lane.h"
#include "lnn_distributed_net_ledger.h"

#include "softbus_error_code.h"

int32_t LnnAsyncCallbackDelayHelper(SoftBusLooper *looper, LnnAsyncCallbackFunc callback,
    void *param, uint64_t delay)
{
    (void)looper; (void)callback; (void)param; (void)delay;
    return SOFTBUS_OK;
}

LaneInterface *TransLaneGetInstance(void) { return NULL; }

int32_t InitLaneEvent(void) { return SOFTBUS_OK; }
void DeinitLaneEvent(void) {}
int32_t InitLaneLink(void) { return SOFTBUS_OK; }
void DeinitLaneLink(void) {}
int32_t InitLaneLinkConflict(void) { return SOFTBUS_OK; }
void DeinitLaneLinkConflict(void) {}
int32_t InitLaneModel(void) { return SOFTBUS_OK; }
void DeinitLaneModel(void) {}
int32_t InitLaneSelectRule(void) { return SOFTBUS_OK; }
void DeinitLaneSelectRule(void) {}
int32_t InitLinkLedger(void) { return SOFTBUS_OK; }
void DeinitLinkLedger(void) {}
int32_t InitLaneListener(void) { return SOFTBUS_OK; }
void DeinitLaneListener(void) {}
int32_t RegisterLaneListener(LaneType type, const LaneStatusListener *listener)
{
    (void)type; (void)listener;
    return SOFTBUS_OK;
}
int32_t UnRegisterLaneListener(LaneType type)
{
    (void)type;
    return SOFTBUS_OK;
}
int32_t LnnGetRemoteNumInfo(const char *networkId, InfoKey key, int32_t *info)
{
    (void)networkId; (void)key;
    if (info) { *info = 0; }
    return SOFTBUS_NOT_IMPLEMENT;
}
