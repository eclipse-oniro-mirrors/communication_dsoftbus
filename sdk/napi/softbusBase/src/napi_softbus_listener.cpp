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

#include "napi_softbus_listener.h"

#include <securec.h>

#include "trans_log.h"

namespace OHOS {
namespace DistributedSchedule {
using namespace OHOS::AbilityRuntime;
namespace {
const std::string TAG = "JsSoftBusListener";
}  // namespace

NapiSoftBusListener::NapiSoftBusListener(napi_value callback, const CallbackContext &ctx)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    callbackContext_.emplace(std::move(ctx));
    napi_value resourceName = nullptr;
    napi_env env = callbackContext_->env;
    if (env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "env is nullptr");
        return;
    }
    napi_create_string_utf8(env, "Tsfn", NAPI_AUTO_LENGTH, &resourceName);
    napi_create_threadsafe_function(env,
                                    callback,
                                    nullptr,
                                    resourceName,
                                    0,
                                    1,
                                    nullptr,
                                    nullptr,
                                    nullptr,
                                    NapiSoftBusListener::CallJsMethod,
                                    &callbackContext_->threadSafeFunc);
}

NapiSoftBusListener::~NapiSoftBusListener()
{
    TRANS_LOGI(TRANS_SDK, "called.");
}

CallbackContext NapiSoftBusListener::GetCallbackCtx()
{
    return callbackContext_.value();
}

void NapiSoftBusListener::CallJsMethod(napi_env env, napi_value callback, void * /* context */, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    auto *callbackInfo = static_cast<SoftBusCallbackInfo *>(data);
    if (callbackInfo == nullptr) {
        TRANS_LOGE(TRANS_SDK, "callbackInfo is nullptr!");
        return;
    }
    if (env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "Invalid env");
        return;
    }

    napi_value argv[] = {WrapSoftBusCallbackInfo(env, *callbackInfo)};
    napi_status status = napi_call_function(env, CreateJsUndefined(env), callback, ArraySize(argv), argv, nullptr);
    if (status != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to call JS function, status is %{public}d", static_cast<int32_t>(status));
    }
    TRANS_LOGI(TRANS_SDK, "end.");
}

napi_value NapiSoftBusListener::WrapTransDataBuffer(napi_env &env, const std::shared_ptr<BytesDataBuffer> &dataBuffer)
{
    size_t dataSize = dataBuffer->Size();
    uint8_t *data = dataBuffer->Data();

    napi_value arrayBuffer;
    void *arrayBufferData;
    if (napi_create_arraybuffer(env, dataSize, &arrayBufferData, &arrayBuffer) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_create_arraybuffer(env, dataSize, &arrayBufferData, &arrayBuffer)");
        return nullptr;
    }

    int32_t ret = memcpy_s(arrayBufferData, dataSize, data, dataSize);
    if (ret != EOK) {
        TRANS_LOGE(TRANS_SDK, "memory copy failed, ret %{public}d", ret);
        return nullptr;
    }
    return arrayBuffer;
}

napi_value NapiSoftBusListener::WrapSoftBusCallbackInfo(napi_env &env, const SoftBusCallbackInfo &eventCallbackInfo)
{
    napi_value jsObject;
    napi_create_object(env, &jsObject);

    napi_value jsSocketId;
    napi_create_int32(env, eventCallbackInfo.sessionId, &jsSocketId);
    napi_set_named_property(env, jsObject, "socketId", jsSocketId);

    if (eventCallbackInfo.data != nullptr) {
        napi_value jsDataBuffer = WrapTransDataBuffer(env, eventCallbackInfo.data);
        napi_set_named_property(env, jsObject, "data", jsDataBuffer);
    }

    // parse peer socket info
    napi_value jsPeerSocketInfoObject;
    napi_create_object(env, &jsPeerSocketInfoObject);
    if (!eventCallbackInfo.socketInfo.name.empty()) {
        napi_value jsName;
        napi_create_string_utf8(env, eventCallbackInfo.socketInfo.name.c_str(), NAPI_AUTO_LENGTH, &jsName);
        napi_set_named_property(env, jsPeerSocketInfoObject, "name", jsName);
    }

    if (!eventCallbackInfo.socketInfo.networkId.empty()) {
        napi_value jsNetworkId;
        napi_create_string_utf8(env, eventCallbackInfo.socketInfo.networkId.c_str(), NAPI_AUTO_LENGTH, &jsNetworkId);
        napi_set_named_property(env, jsPeerSocketInfoObject, "networkId", jsNetworkId);
    }

    if (!eventCallbackInfo.socketInfo.packageName.empty()) {
        napi_value jsPackageName;
        napi_create_string_utf8(
            env, eventCallbackInfo.socketInfo.packageName.c_str(), NAPI_AUTO_LENGTH, &jsPackageName);
        napi_set_named_property(env, jsPeerSocketInfoObject, "packageName", jsPackageName);
    }

    napi_value jsDataType;
    napi_create_int32(env, eventCallbackInfo.socketInfo.dataType, &jsDataType);
    napi_set_named_property(env, jsPeerSocketInfoObject, "dataType", jsDataType);

    napi_set_named_property(env, jsObject, "peerSocketInfo", jsPeerSocketInfoObject);
    return jsObject;
}
}  // namespace DistributedSchedule
}  // namespace OHOS