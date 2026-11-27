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
#ifndef G_ENHANCE_LNN_FUNC_H
#define G_ENHANCE_LNN_FUNC_H

#include <stdbool.h>
#include <stdint.h>

#include "auth_attest_interface_struct.h"
#include "auth_device_common_key_struct.h"
#include "auth_interface_struct.h"
#include "ble_range.h"
#include "bus_center_event_struct.h"
#include "cJSON.h"
#include "lnn_ble_lpdevice_struct.h"
#include "lnn_cipherkey_manager_struct.h"
#include "lnn_data_cloud_sync_struct.h"
#include "lnn_decision_center_struct.h"
#include "lnn_device_cloud_convergence_struct.h"
#include "lnn_device_info_recovery_struct.h"
#include "lnn_fast_offline_struct.h"
#include "lnn_heartbeat_medium_mgr_struct.h"
#include "lnn_heartbeat_utils_struct.h"
#include "lnn_lane_interface_struct.h"
#include "lnn_lane_link_struct.h"
#include "lnn_lane_power_control_struct.h"
#include "lnn_lane_qos_struct.h"
#include "lnn_lane_score_struct.h"
#include "lnn_lane_vap_info_struct.h"
#include "lnn_log.h"
#include "lnn_node_info_struct.h"
#include "lnn_perception.h"
#include "lnn_ranging_manager.h"
#include "lnn_secure_storage_struct.h"
#include "lnn_sync_info_manager_struct.h"
#include "lnn_time_sync_impl_struct.h"
#include "lnn_trans_lane_struct.h"
#include "softbus_adapter_crypto.h"
#include "softbus_broadcast_type_struct.h"
#include "softbus_bus_center.h"

/* Wrapper prototypes need C linkage in C++ TUs; spelled per declaration so that
 * no #include of the table header happens inside an extern "C" block. */
#ifdef __cplusplus
#define ENHANCE_FUNC_PROTO(ret, sym, params) extern "C" ret sym params
#else
#define ENHANCE_FUNC_PROTO(ret, sym, params) ret sym params
#endif

/* typedefs, struct members and wrapper prototypes are generated from
 * g_enhance_lnn_func_table.h (single source of truth). */
#define LNN_ENHANCE_FUNC(member, sym, ret, params, args, fb)        typedef ret(*sym##Func) params
#define LNN_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) typedef ret(*sym##Func) params
#include "g_enhance_lnn_func_table.h"
#undef LNN_ENHANCE_FUNC_MANUAL
#undef LNN_ENHANCE_FUNC
#undef G_ENHANCE_LNN_FUNC_TABLE_H

typedef struct TagLnnEnhanceFuncList {
#define LNN_ENHANCE_FUNC(member, sym, ret, params, args, fb)        sym##Func member
#define LNN_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) sym##Func member
#include "g_enhance_lnn_func_table.h"
#undef LNN_ENHANCE_FUNC_MANUAL
#undef LNN_ENHANCE_FUNC
#undef G_ENHANCE_LNN_FUNC_TABLE_H
} LnnEnhanceFuncList;

/* Wrapper prototypes are generated from g_enhance_lnn_func_table.h;
 * manual wrappers are declared below. The empty MANUAL expansion leaves a bare
 * row-terminating semicolon per manual row (an empty declaration). */
#define LNN_ENHANCE_FUNC(member, sym, ret, params, args, fb) ENHANCE_FUNC_PROTO(ret, sym##Packed, params)
#define LNN_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_lnn_func_table.h"
#undef LNN_ENHANCE_FUNC_MANUAL
#undef LNN_ENHANCE_FUNC
#undef G_ENHANCE_LNN_FUNC_TABLE_H
#undef ENHANCE_FUNC_PROTO

#ifdef __cplusplus
extern "C" {
#endif

/* Hand-written wrappers for MANUAL rows (special fallback logic or
 * non-conventional wrapper name); implemented in g_enhance_lnn_func.c. */
int32_t LnnGetOOBEStatePacked(SoftBusOOBEState *state);
int32_t LnnRegistBleHeartbeatMediumMgrPacked(void);
void SendDeviceStateToMlpsPacked(void *para);
void LnnSendDeviceStateToMcuPacked(void *para);

LnnEnhanceFuncList *LnnEnhanceFuncListGet(void);
int32_t LnnRegisterEnhanceFunc(void *soHandle);

#ifdef __cplusplus
}
#endif

#endif /* G_ENHANCE_LNN_FUNC_H */
