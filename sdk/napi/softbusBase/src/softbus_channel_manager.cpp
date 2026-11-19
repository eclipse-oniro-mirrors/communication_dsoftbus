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

#include <mutex>
#include <memory>

#include "softbus_callback_info.h"
#include "softbus_channel_manager.h"
#include "trans_log.h"

namespace OHOS {
namespace DistributedCollab {
namespace {
static const std::string TAG = "DSoftbusChannelManager";
}

SoftbusChannelManager &SoftbusChannelManager::GetInstance()
{
    static auto instance = new SoftbusChannelManager();
    return *instance;
}

ISocketListener channelManagerListener = {
    .OnBind = SoftbusChannelManager::OnBind,
    .OnShutdown = SoftbusChannelManager::OnClose,
    .OnBytes = SoftbusChannelManager::OnBytes,
};

int32_t SoftbusChannelManager::InitSocket(SocketInfo info)
{
    TRANS_LOGI(TRANS_SDK, "start create server socket");
    int32_t socket = ::Socket(info);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", socket);
    return socket;
}

int32_t SoftbusChannelManager::Listen(int32_t sessionId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start listen server socket");
    int32_t ret = ::Listen(sessionId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

int32_t SoftbusChannelManager::Bind(int32_t sessionId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start bind server socket");
    int32_t ret = ::Bind(sessionId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

void SoftbusChannelManager::Close(int32_t sessionId)
{
    TRANS_LOGI(TRANS_SDK, "start close server socket");
    ::Shutdown(sessionId);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", sessionId);
}

void SoftbusChannelManager::NotifyListeners(const SoftbusCallbackInfo &callbackInfo)
{
    // copy tsfn snapshots
    std::vector<napi_threadsafe_function> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto &listeners = listeners_.listeners[static_cast<int32_t>(callbackInfo.eventType)];
        if (listeners.empty()) {
            TRANS_LOGE(TRANS_SDK,
                       "no matching listener for event type %{public}d",
                       static_cast<int32_t>(callbackInfo.eventType));
            return;
        }
        snapshot.reserve(listeners.size());
        for (auto &listener : listeners) {
            snapshot.push_back(listener->GetCallbackCtx().tsfn);
        }
    }

    for (auto tsfn : snapshot) {
        if (tsfn == nullptr) {
            continue;
        }
        auto *payload = new SoftbusCallbackInfo(std::move(callbackInfo));
        napi_status status = napi_call_threadsafe_function(tsfn, payload, napi_tsfn_nonblocking);
        if (status != napi_ok) {
            TRANS_LOGE(TRANS_SDK, "call tsfn failed: %{public}d", status);
            delete payload;
        }
    }
}

void SoftbusChannelManager::OnBind(int32_t socketId, PeerSocketInfo info)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusSocketInfo socketInfo{info.name, info.networkId, info.pkgName, info.dataType};
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BIND, socketInfo);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

void SoftbusChannelManager::OnBytes(int32_t socketId, const void *data, const uint32_t dataLen)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    std::shared_ptr<BytesDataBuffer> buffer = std::make_shared<BytesDataBuffer>(data, dataLen);
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BYTES, buffer);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

void SoftbusChannelManager::OnClose(int32_t socketId, ShutdownReason reason)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_CLOSE);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

bool SoftbusChannelManager::RegisterEventCallback(CallbackEventType type, std::shared_ptr<NapiSoftbusListener> listener)
{
    TRANS_LOGI(TRANS_SDK, "RegisterEventCallback begin");
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto idx = static_cast<size_t>(type);
        if (listeners_.listeners[idx].size() >= kMaxCallbacksPerEvent) {
            TRANS_LOGE(TRANS_SDK,
                       "Callback limit reached for event type: %{public}zu, max: %{public}zu",
                       idx,
                       kMaxCallbacksPerEvent);
            return false;
        }
        listeners_.listeners[idx].push_back(listener);
        TRANS_LOGI(TRANS_SDK,
                   "Register listener, event type: %{public}zu, n callbacks: %{public}zu",
                   idx,
                   listeners_.listeners[idx].size());
    }
    TRANS_LOGI(TRANS_SDK, "RegisterEventCallback end");
    return true;
}
void SoftbusChannelManager::UnregisterEventCallback(CallbackEventType type, napi_value target)
{
    TRANS_LOGI(TRANS_SDK, "UNRegisterEventCallback begin type=%d", static_cast<int>(type));

    // G.FUD.05: branch helpers as in-function lambdas (no header declaration needed).
    auto unregisterAllTypes = [this]() {
        std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto &vec : listeners_.listeners) {
                for (auto &listener : vec) {
                    toDelete.push_back(listener);
                }
                vec.clear();
            }
            TRANS_LOGI(TRANS_SDK, "DEFAULT: collected %zu listeners", toDelete.size());
        }
        toDelete.clear();
        TRANS_LOGI(TRANS_SDK, "DEFAULT: all listeners destroyed");
    };

    auto unregisterAllOfType = [this](size_t idx) {
        std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto &vec = listeners_.listeners[idx];
            for (auto &listener : vec) {
                toDelete.push_back(listener);
            }
            vec.clear();
            TRANS_LOGI(TRANS_SDK, "Cleared all listeners for event type: %{public}zu", idx);
        }
        toDelete.clear();
        TRANS_LOGI(TRANS_SDK, "All listeners destroyed for event type");
    };

    auto unregisterMatching = [this](size_t idx, napi_value target) {
        std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto &vec = listeners_.listeners[idx];
            TRANS_LOGI(TRANS_SDK, "Before erase: vec size=%zu", vec.size());
            for (auto &listener : vec) {
                napi_value stored = nullptr;
                CallbackContext ctx = listener->GetCallbackCtx();
                if (napi_get_reference_value(ctx.env, ctx.callbackRef, &stored) != napi_ok) {
                    continue;
                }
                bool equal = false;
                napi_strict_equals(ctx.env, stored, target, &equal);
                if (equal) {
                    toDelete.push_back(listener);
                }
            }
            vec.erase(std::remove_if(vec.begin(),
                                     vec.end(),
                                     [&](const std::shared_ptr<NapiSoftbusListener> &listener) {
                                         napi_value stored = nullptr;
                                         CallbackContext ctx = listener->GetCallbackCtx();
                                         if (napi_get_reference_value(ctx.env, ctx.callbackRef, &stored) != napi_ok) {
                                             return false;
                                         }
                                         bool equal = false;
                                         napi_strict_equals(ctx.env, stored, target, &equal);
                                         return equal;
                                     }),
                      vec.end());
            TRANS_LOGI(TRANS_SDK, "After erase: vec size=%zu, removed=%zu", vec.size(), toDelete.size());
        }
        toDelete.clear();
        TRANS_LOGI(TRANS_SDK, "Matched listeners destroyed");
    };

    if (type == CallbackEventType::DEFAULT) {
        unregisterAllTypes();
        return;
    }
    auto idx = static_cast<size_t>(type);
    if (idx >= kEventTypeCount) {
        return;
    }
    if (target == nullptr) {
        unregisterAllOfType(idx);
        return;
    }
    unregisterMatching(idx, target);
}

void SoftbusChannelManager::DumpRegisteredCallbacks()
{
    std::lock_guard<std::mutex> lock(mutex_);
    TRANS_LOGI(TRANS_SDK, "========== DumpRegisteredCallbacks ==========");
    const auto &listeners = listeners_.listeners;
    for (size_t i = 0; i < listeners.size(); ++i) {
        const auto &vec = listeners[i];
        TRANS_LOGI(TRANS_SDK, "  EventType[%{public}zu]: %{public}zu callbacks", i, vec.size());
        for (size_t j = 0; j < vec.size(); ++j) {
            TRANS_LOGI(TRANS_SDK, "    Callback %{public}zu: %{public}p", j, vec[j].get());
        }
    }
    TRANS_LOGI(TRANS_SDK, "========== DumpRegisteredCallbacks end ==========");
}

}  // namespace DistributedCollab
}  // namespace OHOS