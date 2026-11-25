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

#ifndef SOFTBUS_BASE_CHANNEL_MANAGER_H
#define SOFTBUS_BASE_CHANNEL_MANAGER_H

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include "socket.h"
#include "napi_softbus_listener.h"

namespace OHOS {
namespace DistributedCollab {
using namespace DistributedSchedule;

static constexpr size_t kEventTypeCount = 3;
static constexpr size_t kMaxCallbacksPerEvent = 10;
struct SocketListeners {
    std::array<std::vector<std::shared_ptr<NapiSoftBusListener>>, kEventTypeCount> listeners;
};

class SoftBusChannelManager final {
public:
    static SoftBusChannelManager &GetInstance();

    int32_t InitSocket(SocketInfo info);

    int32_t Listen(int32_t sessionId, std::vector<QosTV> qosTVs);

    int32_t Bind(int32_t sessionId, std::vector<QosTV> qosTVs);

    void Close(int32_t sessionId);

    static void OnBytes(int32_t socketId, const void *data, const uint32_t dataLen);

    static void OnBind(int32_t socketId, PeerSocketInfo info);

    static void OnClose(int32_t socketId, ShutdownReason reason);

    bool RegisterEventCallback(CallbackEventType callbackEventType, std::shared_ptr<NapiSoftBusListener> listener);

    void UnregisterEventCallback(CallbackEventType type, napi_value target);

    void UnregisterAllTypes();
    void UnregisterAllOfType(size_t idx);
    void UnregisterMatching(size_t idx, napi_value target);

    static bool IsListenerMatching(const std::shared_ptr<NapiSoftBusListener> &listener, napi_value target);

    void NotifyListeners(const SoftBusCallbackInfo &callbackInfo);
    void DumpRegisteredCallbacks();

private:
    SoftBusChannelManager() = default;
    ~SoftBusChannelManager() = default;
    SoftBusChannelManager(const SoftBusChannelManager &) = delete;
    SoftBusChannelManager &operator=(const SoftBusChannelManager &) = delete;
    SoftBusChannelManager(SoftBusChannelManager &&) = delete;
    SoftBusChannelManager &operator=(SoftBusChannelManager &&) = delete;

    std::mutex mutex_;
    SocketListeners listeners_;
};
}  // namespace DistributedCollab
}  // namespace OHOS

#endif  // SOFTBUS_BASE_CHANNEL_MANAGER_H