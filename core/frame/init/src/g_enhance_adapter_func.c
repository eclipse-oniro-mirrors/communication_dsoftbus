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
#include "g_enhance_adapter_func.h"

#include <dlfcn.h>
#include <stddef.h>

#include "comm_log.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_init_common.h"

/*
 * Weak fallbacks for the open-source implementations referenced by the fb
 * field of the table. This TU is reused by several so targets, some of which
 * do not link the real implementation; targets that do provide it override
 * these stubs.
 */
#ifndef DSOFTBUS_TEST_BUILD
__attribute__((weak)) void SoftbusBleAdapterInit(void) { }
__attribute__((weak)) void SoftbusBleAdapterDeInit(void) { }
#else
void SoftbusBleAdapterInit(void);
void SoftbusBleAdapterDeInit(void);
#endif
AdapterEnhanceFuncList g_adapterEnhanceFuncList = { NULL };

AdapterEnhanceFuncList *AdapterEnhanceFuncListGet(void)
{
    return &g_adapterEnhanceFuncList;
}

/* Wrapper bodies are generated from g_enhance_adapter_func_table.h; MANUAL rows
 * get no generated body, theirs (when present) is hand-written below. */
#define ADAPTER_ENHANCE_FUNC(member, sym, ret, params, args, fb)                                  \
    SOFTBUS_VISIBILITY ret sym##Packed params                                                     \
    {                                                                                             \
        AdapterEnhanceFuncList *pfnAdapterEnhanceFuncList = AdapterEnhanceFuncListGet();          \
        if (pfnAdapterEnhanceFuncList == NULL) {                                                  \
            return fb;                                                                            \
        }                                                                                         \
        if (AdapterCheckFuncPointer((void *)(pfnAdapterEnhanceFuncList->member)) != SOFTBUS_OK) { \
            COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);              \
            return fb;                                                                            \
        }                                                                                         \
        return (pfnAdapterEnhanceFuncList->member)args;                                           \
    }
#define ADAPTER_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_adapter_func_table.h"
#undef ADAPTER_ENHANCE_FUNC_MANUAL
#undef ADAPTER_ENHANCE_FUNC
#undef G_ENHANCE_ADAPTER_FUNC_TABLE_H

/* Manual wrapper (MANUAL row in the table): only provided for DISC_COMMUNITY
 * targets, as before the table-driven refactor. */
#ifdef DISC_COMMUNITY
SOFTBUS_VISIBILITY int SoftBusGetBlePowerPacked(int8_t *power)
{
    AdapterEnhanceFuncList *pfnAdapterEnhanceFuncList = AdapterEnhanceFuncListGet();
    if (AdapterCheckFuncPointer((void *)(pfnAdapterEnhanceFuncList->softBusGetBlePower)) != SOFTBUS_OK) {
        COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", "SoftBusGetBlePower");
        return SoftBusGetBlePower(power);
    }
    return pfnAdapterEnhanceFuncList->softBusGetBlePower(power);
}
#endif /* DISC_COMMUNITY */

/* Registration is unrolled from g_enhance_adapter_func_table.h (MANUAL rows
 * register the same way): one dlsym assignment per row. */
SOFTBUS_SYMBOL_EXPORT SOFTBUS_VISIBILITY int32_t AdapterRegisterEnhanceFunc(void *soHandle)
{
#define ADAPTER_ENHANCE_FUNC(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_adapterEnhanceFuncList + offsetof(AdapterEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#define ADAPTER_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_adapterEnhanceFuncList + offsetof(AdapterEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#include "g_enhance_adapter_func_table.h"
#undef ADAPTER_ENHANCE_FUNC_MANUAL
#undef ADAPTER_ENHANCE_FUNC
#undef G_ENHANCE_ADAPTER_FUNC_TABLE_H
    return SOFTBUS_OK;
}
