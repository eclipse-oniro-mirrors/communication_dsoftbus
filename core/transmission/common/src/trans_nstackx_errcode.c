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

#include "trans_nstackx_errcode.h"

#include "softbus_error_code.h"

/* Out-of-range magnitudes (0, >limit, or INT32_MIN whose abs is unrepresentable)
 * map to the reserved base; valid magnitudes map to base + |errCode|. */
int32_t TransConvertNstackxErrCode(int32_t errCode)
{
    int32_t absErr = (errCode >= 0) ? errCode : -errCode;
    if (absErr < 1 || absErr > SOFTBUS_TRANS_NSTACKX_ERR_MAX_OFFSET) {
        return SOFTBUS_TRANS_NSTACKX_ERR_BASE;
    }
    return SOFTBUS_TRANS_NSTACKX_ERR_BASE + absErr;
}
