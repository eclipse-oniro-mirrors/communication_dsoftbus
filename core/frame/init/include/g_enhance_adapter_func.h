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
#ifndef G_ENHANCE_ADAPTER_FUNC_H
#define G_ENHANCE_ADAPTER_FUNC_H

#include <stdbool.h>
#include <stdint.h>

#include "softbus_adapter_range.h"
#include "softbus_adapter_sle_common_struct.h"
#include "softbus_config_type.h"

/* Wrapper prototypes need C linkage in C++ TUs; spelled per declaration so that
 * no #include of the table header happens inside an extern "C" block. */
#ifdef __cplusplus
#define ENHANCE_FUNC_PROTO(ret, sym, params) extern "C" ret sym params
#else
#define ENHANCE_FUNC_PROTO(ret, sym, params) ret sym params
#endif

/* typedefs, struct members and wrapper prototypes are generated from
 * g_enhance_adapter_func_table.h (single source of truth). */
#define ADAPTER_ENHANCE_FUNC(member, sym, ret, params, args, fb)        typedef ret(*sym##Func) params
#define ADAPTER_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) typedef ret(*sym##Func) params
#include "g_enhance_adapter_func_table.h"
#undef ADAPTER_ENHANCE_FUNC_MANUAL
#undef ADAPTER_ENHANCE_FUNC
#undef G_ENHANCE_ADAPTER_FUNC_TABLE_H

typedef struct TagAdapterEnhanceFuncList {
#define ADAPTER_ENHANCE_FUNC(member, sym, ret, params, args, fb)        sym##Func member
#define ADAPTER_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) sym##Func member
#include "g_enhance_adapter_func_table.h"
#undef ADAPTER_ENHANCE_FUNC_MANUAL
#undef ADAPTER_ENHANCE_FUNC
#undef G_ENHANCE_ADAPTER_FUNC_TABLE_H
} AdapterEnhanceFuncList;

/* Wrapper prototypes are generated from g_enhance_adapter_func_table.h;
 * manual wrappers are declared below. The empty MANUAL expansion leaves a bare
 * row-terminating semicolon per manual row (an empty declaration). */
#define ADAPTER_ENHANCE_FUNC(member, sym, ret, params, args, fb) ENHANCE_FUNC_PROTO(ret, sym##Packed, params)
#define ADAPTER_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_adapter_func_table.h"
#undef ADAPTER_ENHANCE_FUNC_MANUAL
#undef ADAPTER_ENHANCE_FUNC
#undef G_ENHANCE_ADAPTER_FUNC_TABLE_H
#undef ENHANCE_FUNC_PROTO

#ifdef __cplusplus
extern "C" {
#endif

/* Hand-written wrapper for the MANUAL row; implemented in g_enhance_adapter_func.c. */
#ifdef DISC_COMMUNITY
int SoftBusGetBlePowerPacked(int8_t *power);
#endif /* DISC_COMMUNITY */

AdapterEnhanceFuncList *AdapterEnhanceFuncListGet(void);
int32_t AdapterRegisterEnhanceFunc(void *soHandle);

#ifdef __cplusplus
}
#endif

#endif /* G_ENHANCE_ADAPTER_FUNC_H */