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
#include "g_enhance_trans_func.h"

#include <dlfcn.h>
#include <stddef.h>

#include "comm_log.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_init_common.h"

TransEnhanceFuncList g_transEnhanceFuncList = { NULL };

TransEnhanceFuncList *TransEnhanceFuncListGet(void)
{
    return &g_transEnhanceFuncList;
}

/* Wrapper bodies are generated from g_enhance_trans_func_table.h; MANUAL rows
 * get no generated body, theirs (when present) is hand-written below. */
#define TRANS_ENHANCE_FUNC(member, sym, ret, params, args, fb)                                  \
    SOFTBUS_VISIBILITY ret sym##Packed params                                                   \
    {                                                                                           \
        TransEnhanceFuncList *pfnTransEnhanceFuncList = TransEnhanceFuncListGet();              \
        if (pfnTransEnhanceFuncList == NULL) {                                                  \
            return fb;                                                                          \
        }                                                                                       \
        if (SoftBusCheckFuncPointer((void *)(pfnTransEnhanceFuncList->member)) != SOFTBUS_OK) { \
            COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);            \
            return fb;                                                                          \
        }                                                                                       \
        return (pfnTransEnhanceFuncList->member)args;                                           \
    }
#define TRANS_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_trans_func_table.h"
#undef TRANS_ENHANCE_FUNC_MANUAL
#undef TRANS_ENHANCE_FUNC
#undef G_ENHANCE_TRANS_FUNC_TABLE_H

/* Registration is unrolled from g_enhance_trans_func_table.h (MANUAL rows
 * register the same way): one dlsym assignment per row. */
int32_t TransRegisterEnhanceFunc(void *soHandle)
{
#define TRANS_ENHANCE_FUNC(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_transEnhanceFuncList + offsetof(TransEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#define TRANS_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_transEnhanceFuncList + offsetof(TransEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#include "g_enhance_trans_func_table.h"
#undef TRANS_ENHANCE_FUNC_MANUAL
#undef TRANS_ENHANCE_FUNC
#undef G_ENHANCE_TRANS_FUNC_TABLE_H
    return SOFTBUS_OK;
}