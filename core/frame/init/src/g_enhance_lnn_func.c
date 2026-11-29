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
#include "g_enhance_lnn_func.h"

#include <dlfcn.h>
#include <stddef.h>

#include "comm_log.h"
#include "lnn_heartbeat_medium_mgr.h"
#include "softbus_adapter_mem.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_init_common.h"

#define VIRTUAL_DEFAULT_SCORE 60

#ifdef ENABLE_FEATURE_LNN_BLE
static int32_t InitBleHeartbeat(const LnnHeartbeatMediumMgrCb *callback)
{
    (void)callback;

    LNN_LOGI(LNN_INIT, "ble heartbeat stub impl init");
    return SOFTBUS_OK;
}

static int32_t BleHeartbeatOnceBegin(const LnnHeartbeatSendBeginData *custData)
{
    (void)custData;

    LNN_LOGI(LNN_HEART_BEAT, "ble heartbeat stub impl beat once");
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleHeartbeatOnceEnd(const LnnHeartbeatSendEndData *custData)
{
    (void)custData;

    LNN_LOGI(LNN_HEART_BEAT, "ble heartbeat stub impl beat end");
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t SetBleMediumParam(const LnnHeartbeatMediumParam *param)
{
    (void)param;

    LNN_LOGI(LNN_HEART_BEAT, "ble heartbeat stub impl set medium param");
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UpdateBleSendInfo(LnnHeartbeatUpdateInfoType type)
{
    (void)type;

    LNN_LOGI(LNN_HEART_BEAT, "ble heartbeat stub impl update send info");
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t StopBleHeartbeat(void)
{
    LNN_LOGI(LNN_HEART_BEAT, "ble heartbeat stub impl beat stop");
    return SOFTBUS_NOT_IMPLEMENT;
}

static void DeinitBleHeartbeat(void)
{
    LNN_LOGI(LNN_INIT, "ble heartbeat stub impl deinit");
}

static LnnHeartbeatMediumMgr g_bleMgr = {
    .supportType = HEARTBEAT_TYPE_BLE_V0 | HEARTBEAT_TYPE_BLE_V1,
    .init = InitBleHeartbeat,
    .onSendOneHbBegin = BleHeartbeatOnceBegin,
    .onSendOneHbEnd = BleHeartbeatOnceEnd,
    .onSetMediumParam = SetBleMediumParam,
    .onUpdateSendInfo = UpdateBleSendInfo,
    .onStopHbByType = StopBleHeartbeat,
    .deinit = DeinitBleHeartbeat,
};
#endif /* ENABLE_FEATURE_LNN_BLE */

LnnEnhanceFuncList g_lnnEnhanceFuncList = { NULL };

SOFTBUS_VISIBILITY LnnEnhanceFuncList *LnnEnhanceFuncListGet(void)
{
    return &g_lnnEnhanceFuncList;
}

/* Wrapper bodies are generated from g_enhance_lnn_func_table.h; MANUAL rows
 * get no generated body, theirs (when present) is hand-written below. */
#define LNN_ENHANCE_FUNC(member, sym, ret, params, args, fb)                                  \
    SOFTBUS_VISIBILITY ret sym##Packed params                                                 \
    {                                                                                         \
        LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();                  \
        if (pfnLnnEnhanceFuncList == NULL) {                                                  \
            return fb;                                                                        \
        }                                                                                     \
        if (SoftBusCheckFuncPointer((void *)(pfnLnnEnhanceFuncList->member)) != SOFTBUS_OK) { \
            COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);          \
            return fb;                                                                        \
        }                                                                                     \
        return (pfnLnnEnhanceFuncList->member)args;                                           \
    }
#define LNN_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_lnn_func_table.h"
#undef LNN_ENHANCE_FUNC_MANUAL
#undef LNN_ENHANCE_FUNC
#undef G_ENHANCE_LNN_FUNC_TABLE_H

/* Hand-written wrappers for MANUAL rows (special fallback logic or
 * non-conventional wrapper name); registration still comes from the table. */
SOFTBUS_VISIBILITY int32_t LnnGetOOBEStatePacked(SoftBusOOBEState *state)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    if (SoftBusCheckFuncPointer((void *)pfnLnnEnhanceFuncList->lnnGetOOBEState) != SOFTBUS_OK) {
        if (state == NULL) {
            return SOFTBUS_INVALID_PARAM;
        }

        *state = SOFTBUS_OOBE_END;
        return SOFTBUS_OK;
    }
    return pfnLnnEnhanceFuncList->lnnGetOOBEState(state);
}

SOFTBUS_VISIBILITY int32_t LnnRegistBleHeartbeatMediumMgrPacked(void)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    if (SoftBusCheckFuncPointer((void *)pfnLnnEnhanceFuncList->lnnRegistBleHeartbeatMediumMgr) != SOFTBUS_OK) {
#ifdef ENABLE_FEATURE_LNN_BLE
        return LnnRegistHeartbeatMediumMgr(&g_bleMgr);
#else
        return SOFTBUS_OK;
#endif
    }
    return pfnLnnEnhanceFuncList->lnnRegistBleHeartbeatMediumMgr();
}

SOFTBUS_VISIBILITY void SendDeviceStateToMlpsPacked(void *para)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    if (SoftBusCheckFuncPointer((void *)pfnLnnEnhanceFuncList->sendDeviceStateToMlps) != SOFTBUS_OK) {
        SoftBusFree(para);
        return;
    }
    return pfnLnnEnhanceFuncList->sendDeviceStateToMlps(para);
}

SOFTBUS_VISIBILITY void LnnSendDeviceStateToMcuPacked(void *para)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    if (pfnLnnEnhanceFuncList == NULL) {
        SoftBusFree(para);
        return;
    }
    if (SoftBusCheckFuncPointer((void *)pfnLnnEnhanceFuncList->lnnSendDeviceStateToMcu) != SOFTBUS_OK) {
        SoftBusFree(para);
        return;
    }
    return pfnLnnEnhanceFuncList->lnnSendDeviceStateToMcu(para);
}

/* Registration is unrolled from g_enhance_lnn_func_table.h (MANUAL rows
 * register the same way): one dlsym assignment per row. */
int32_t LnnRegisterEnhanceFunc(void *soHandle)
{
#define LNN_ENHANCE_FUNC(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_lnnEnhanceFuncList + offsetof(LnnEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#define LNN_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_lnnEnhanceFuncList + offsetof(LnnEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#include "g_enhance_lnn_func_table.h"
#undef LNN_ENHANCE_FUNC_MANUAL
#undef LNN_ENHANCE_FUNC
#undef G_ENHANCE_LNN_FUNC_TABLE_H
    return SOFTBUS_OK;
}