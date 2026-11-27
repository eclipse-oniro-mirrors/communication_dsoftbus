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
#include "g_enhance_auth_func.h"

#include <dlfcn.h>
#include <stddef.h>

#include "comm_log.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_init_common.h"

AuthEnhanceFuncList g_authEnhanceFuncList = { NULL };

AuthEnhanceFuncList *AuthEnhanceFuncListGet(void)
{
    return &g_authEnhanceFuncList;
}

/* Wrapper bodies are generated from g_enhance_auth_func_table.h; MANUAL rows
 * get no generated body, theirs (when present) is hand-written below. */
#define AUTH_ENHANCE_FUNC(member, sym, ret, params, args, fb)                                  \
    SOFTBUS_VISIBILITY ret sym##Packed params                                                  \
    {                                                                                          \
        AuthEnhanceFuncList *pfnAuthEnhanceFuncList = AuthEnhanceFuncListGet();                \
        if (pfnAuthEnhanceFuncList == NULL) {                                                  \
            return fb;                                                                         \
        }                                                                                      \
        if (SoftBusCheckFuncPointer((void *)(pfnAuthEnhanceFuncList->member)) != SOFTBUS_OK) { \
            COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);           \
            return fb;                                                                         \
        }                                                                                      \
        return (pfnAuthEnhanceFuncList->member)args;                                           \
    }
#define AUTH_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_auth_func_table.h"
#undef AUTH_ENHANCE_FUNC_MANUAL
#undef AUTH_ENHANCE_FUNC
#undef G_ENHANCE_AUTH_FUNC_TABLE_H

/* Registration is unrolled from g_enhance_auth_func_table.h (MANUAL rows
 * register the same way): one dlsym assignment per row. */
int32_t AuthRegisterEnhanceFunc(void *soHandle)
{
#define AUTH_ENHANCE_FUNC(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_authEnhanceFuncList + offsetof(AuthEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#define AUTH_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_authEnhanceFuncList + offsetof(AuthEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#include "g_enhance_auth_func_table.h"
#undef AUTH_ENHANCE_FUNC_MANUAL
#undef AUTH_ENHANCE_FUNC
#undef G_ENHANCE_AUTH_FUNC_TABLE_H
    return SOFTBUS_OK;
}