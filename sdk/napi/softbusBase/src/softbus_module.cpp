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

#include "native_engine/native_engine.h"
#include "softbus_communicator.h"

// static napi_module _module = {
//     .nm_filename = nullptr,
//     .nm_register_func = OHOS::DistributedSchedule::RegisterNodeModule,
//     .nm_modname = "distributed.softbusbase",
// };

/* Module registration is handled by napi_softbus_base.cpp's RegisterSoftbusBaseModule,
   which calls RegisterNodeModule to export both socket and perception APIs together.
   Do NOT add __attribute__((constructor)) here: a second constructor registering the
   same nm_modname would override the real Init and break NAPI module loading. */
// static void RegisterEntryModule()
// {
//     (void)_module;
// }
