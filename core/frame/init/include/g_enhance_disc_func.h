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
#ifndef G_ENHANCE_DISC_FUNC_H
#define G_ENHANCE_DISC_FUNC_H

#include <stdbool.h>
#include <stdint.h>

#include "broadcast_scheduler_type_struct.h"
#include "disc_ble_dispatcher.h"
#include "disc_ble_dispatcher_struct.h"
#include "disc_ble_utils_struct.h"
#include "disc_interface.h"
#include "disc_interface_struct.h"
#include "disc_manager.h"
#include "disc_manager_struct.h"
#include "disc_nfc_dispatcher.h"
#include "disc_nfc_dispatcher_struct.h"
#include "disc_usb_dispatcher.h"
#include "disc_usb_dispatcher_struct.h"
#include "disc_virlink_adapter_struct.h"
#include "nstackx.h"
#include "nstackx_struct.h"
#include "softbus_adapter_thread.h"
#include "softbus_broadcast_type.h"
#include "softbus_broadcast_type_struct.h"
#include "softbus_common.h"

/* Wrapper prototypes need C linkage in C++ TUs; spelled per declaration so that
 * no #include of the table header happens inside an extern "C" block. */
#ifdef __cplusplus
#define ENHANCE_FUNC_PROTO(ret, sym, params) extern "C" ret sym params
#else
#define ENHANCE_FUNC_PROTO(ret, sym, params) ret sym params
#endif

/* typedefs, struct members and wrapper prototypes are generated from
 * g_enhance_disc_func_table.h (single source of truth). */
#define DISC_ENHANCE_FUNC(member, sym, ret, params, args, fb)        typedef ret(*sym##Func) params
#define DISC_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) typedef ret(*sym##Func) params
#include "g_enhance_disc_func_table.h"
#undef DISC_ENHANCE_FUNC_MANUAL
#undef DISC_ENHANCE_FUNC
#undef G_ENHANCE_DISC_FUNC_TABLE_H

typedef struct TagDiscEnhanceFuncList {
#define DISC_ENHANCE_FUNC(member, sym, ret, params, args, fb)        sym##Func member
#define DISC_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) sym##Func member
#include "g_enhance_disc_func_table.h"
#undef DISC_ENHANCE_FUNC_MANUAL
#undef DISC_ENHANCE_FUNC
#undef G_ENHANCE_DISC_FUNC_TABLE_H
} DiscEnhanceFuncList;

/* Wrapper prototypes are generated from g_enhance_disc_func_table.h;
 * manual wrappers are declared below. The empty MANUAL expansion leaves a bare
 * row-terminating semicolon per manual row (an empty declaration). */
#define DISC_ENHANCE_FUNC(member, sym, ret, params, args, fb) ENHANCE_FUNC_PROTO(ret, sym##Packed, params)
#define DISC_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_disc_func_table.h"
#undef DISC_ENHANCE_FUNC_MANUAL
#undef DISC_ENHANCE_FUNC
#undef G_ENHANCE_DISC_FUNC_TABLE_H
#undef ENHANCE_FUNC_PROTO

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL)
/* Hand-written wrappers for MANUAL rows; implemented in g_enhance_disc_func.c. */
int32_t DiscCoapAssembleBdataPacked(
    const unsigned char *capabilityData, uint32_t dataLen, char *businessData, uint32_t businessDataLen);
#endif

DiscEnhanceFuncList *DiscEnhanceFuncListGet(void);
int32_t DiscRegisterEnhanceFunc(void *soHandle);

#ifdef __cplusplus
}
#endif

#endif /* G_ENHANCE_DISC_FUNC_H */