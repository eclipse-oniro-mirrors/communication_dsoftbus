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

#ifndef TRANS_NSTACKX_ERRCODE_H
#define TRANS_NSTACKX_ERRCODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Convert a nstackx error code notified in the DFile Listener callback
 *        into a SoftBus standard error code.
 *
 * The nstackx error code is a non-positive value. The conversion uses the
 * arithmetic formula `SOFTBUS_TRANS_NSTACKX_ERR_BASE + |errCode|`, mapping all
 * nstackx errors into the nstackx sub-module (sub-module 15) of the Trans
 * module so that the original nstackx value is never leaked to the application
 * layer.
 *
 * @param errCode nstackx error code notified by the DFile Listener callback.
 * @return SoftBus standard error code in the Trans nstackx sub-module range.
 * @since 7.1
 */
int32_t TransConvertNstackxErrCode(int32_t errCode);

#ifdef __cplusplus
}
#endif

#endif // TRANS_NSTACKX_ERRCODE_H
