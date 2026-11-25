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
#ifndef SOFTBUS_BASE_NAPI_LISTENER_H
#define SOFTBUS_BASE_NAPI_LISTENER_H

#include <optional>

#include "js_runtime_utils.h"
#include "napi/native_common.h"
#include "napi/native_node_api.h"
#include "softbus_callback_info.h"

namespace OHOS {
namespace DistributedSchedule {
namespace {
const std::string EVENT_CONNECT = "onconnect";
const std::string EVENT_BYTES = "onbytes";
const std::string EVENT_CLOSE = "onclose";
}  // namespace
struct CallbackContext {
    napi_env env;
    napi_ref callbackRef;
    napi_threadsafe_function threadSafeFunc;
    CallbackEventType eventType;

    explicit CallbackContext(napi_env env_, napi_ref callbackRef_, CallbackEventType eventType_)
        : env(env_), callbackRef(callbackRef_), eventType(eventType_)
    {}
};

class NapiSoftBusListener {
public:
    explicit NapiSoftBusListener(napi_value callback, const CallbackContext &ctx);
    ~NapiSoftBusListener();

    CallbackContext GetCallbackCtx();

private:
    std::optional<CallbackContext> callbackContext_;

    static void CallJsMethod(napi_env env, napi_value callback, void * /* context */, void *data);
    static napi_value WrapTransDataBuffer(napi_env &env, const std::shared_ptr<BytesDataBuffer> &dataBuffer);
    static napi_value WrapSoftBusCallbackInfo(napi_env &env, const SoftBusCallbackInfo &eventCallbackInfo);
};

}  // namespace DistributedSchedule
}  // namespace OHOS

#endif  // SOFTBUS_BASE_NAPI_LISTENER_H