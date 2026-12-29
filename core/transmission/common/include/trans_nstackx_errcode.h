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

#ifndef TRANS_NSTACKX_ERRCODE_H
#define TRANS_NSTACKX_ERRCODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Convert a nstackx Listener-callback error code into a SoftBus error code.
 *
 * Valid magnitudes [1, SOFTBUS_TRANS_NSTACKX_ERR_MAX_OFFSET] map to
 * base+|errCode|; 0 and out-of-range values map to the reserved base (base+0),
 * so the raw nstackx value never leaks to the application layer.
 *
 * @param errCode nstackx error code (non-positive; 0 is success, handled by caller).
 * @return SoftBus error code within the nstackx sub-module range.
 * @since 7.1
 */
int32_t TransConvertNstackxErrCode(int32_t errCode);

#ifdef __cplusplus
}
#endif

#endif // TRANS_NSTACKX_ERRCODE_H
