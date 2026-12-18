/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include "trans_nstackx_errcode.h"

#include "softbus_error_code.h"

/* nstackx error codes are non-positive values; take the absolute value so the
 * offset added to the base is always non-negative. nstackx error codes are
 * small values and never reach INT32_MIN, so this boundary is not handled. */
int32_t TransConvertNstackxErrCode(int32_t errCode)
{
    if (errCode >= 0) {
        return SOFTBUS_TRANS_NSTACKX_ERR_BASE + errCode;
    }
    return SOFTBUS_TRANS_NSTACKX_ERR_BASE + (-errCode);
}
