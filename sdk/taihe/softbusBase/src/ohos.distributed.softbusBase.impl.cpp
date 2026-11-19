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

#include "ohos.distributed.softbusBase.impl.hpp"
#include <securec.h>
#include <mutex>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
#include <functional>
#include "ipc_skeleton.h"
#include "tokenid_kit.h"
#include "socket.h"
#include "trans_log.h"
#include "softbus_callback_info.h"
#include "taihe/runtime.hpp"

#if __has_include(<ani.h>)
#include <ani.h>
#elif __has_include(<ani/ani.h>)
#include <ani/ani.h>
#endif

// All implementations reside in the OHOS::DistributedSchedule namespace
namespace OHOS {
namespace DistributedSchedule {

using EventCallbackView = ::taihe::callback_view<
    void(::ohos::distributed::softbusBase::EventCallbackInfo const& info)>;
using EventCallbackOpt = ::taihe::optional_view<::taihe::callback<
    void(::ohos::distributed::softbusBase::EventCallbackInfo const& info)>>;
using ConnectionConfigView = ::taihe::array_view<
    ::ohos::distributed::softbusBase::ConnectionConfig>;

// ============================================================================
// Internal data structures
// ============================================================================
static constexpr size_t K_EVENT_TYPE_COUNT = 3;
static constexpr size_t K_ANI_LOCAL_SCOPE_CAPACITY = 16;
static constexpr int32_t K_TAIHE_ENUM_DEFAULT_KEY = 0;
static constexpr int32_t K_DEFAULT_DATA_TYPE_BYTES = 2;  // TransDataType::DATA_TYPE_BYTES

class SoftbusChannelManager {
public:
    static SoftbusChannelManager& GetInstance()
    {
        static SoftbusChannelManager instance;
        return instance;
    }

    int32_t InitSocket(SocketInfo info);
    int32_t Listen(int32_t socketId, std::vector<QosTV> qosTVs);
    int32_t Bind(int32_t socketId, std::vector<QosTV> qosTVs);
    void Close(int32_t socketId);

    static void OnBytes(int32_t socketId, const void *data, const uint32_t dataLen);
    static void OnBind(int32_t socketId, PeerSocketInfo info);
    static void OnClose(int32_t socketId, ShutdownReason reason);

    void RegisterEventCallback(CallbackEventType type,
                               std::function<void(const SoftbusCallbackInfo&)> callback);
    void UnregisterEventCallback(CallbackEventType type);

private:
    SoftbusChannelManager() = default;
    ~SoftbusChannelManager() = default;
    SoftbusChannelManager(const SoftbusChannelManager&) = delete;
    SoftbusChannelManager& operator=(const SoftbusChannelManager&) = delete;

    void NotifyListeners(const SoftbusCallbackInfo &callbackInfo);
    std::mutex mutex_;
    std::array<std::vector<std::function<void(const SoftbusCallbackInfo&)>>, K_EVENT_TYPE_COUNT> listeners_;
};

// ============================================================================
// Helper functions
// ============================================================================
static void SetBusinessError(int32_t errCode)
{
    if (errCode == 0) {
        return;
    }
    int32_t bizCode = MapToBusinessError(errCode);
    std::string errMsg = GetBusinessErrorMessage(bizCode);
    taihe::set_business_error(bizCode, errMsg.c_str());
}

static bool IsSystemApp()
{
    static bool isSystemApp = []() {
        uint64_t tokenId = OHOS::IPCSkeleton::GetSelfTokenID();
        return OHOS::Security::AccessToken::TokenIdKit::IsSystemAppByFullTokenID(tokenId);
    }();
    return isSystemApp;
}

static void ReleaseSocketInfo(SocketInfo &socketInfo)
{
    if (socketInfo.peerNetworkId != nullptr) {
        delete[] socketInfo.peerNetworkId;
        socketInfo.peerNetworkId = nullptr;
    }
    if (socketInfo.pkgName != nullptr) {
        delete[] socketInfo.pkgName;
        socketInfo.pkgName = nullptr;
    }
    if (socketInfo.name != nullptr) {
        delete[] socketInfo.name;
        socketInfo.name = nullptr;
    }
    if (socketInfo.peerName != nullptr) {
        delete[] socketInfo.peerName;
        socketInfo.peerName = nullptr;
    }
}

static SocketInfo ConvertToInternalSocketInfo(
    const ::ohos::distributed::softbusBase::SocketInfo& info)
{
    SocketInfo native{};
    TRANS_LOGI(TRANS_SDK,
        "ConvertToInternalSocketInfo# enter: name=%{public}s, peerName=%{public}s, "
        "packageName=%{public}s, dataType_key=%{public}d",
        info.name.c_str(), info.peerName.c_str(), info.packageName.c_str(),
        static_cast<int>(info.dataType.get_key()));
    auto copyStr = [](const ::taihe::string& src) -> char* {
        if (src.empty()) {
            return nullptr;
        }
        char* dst = new char[src.size() + 1];
        if (strcpy_s(dst, src.size() + 1, src.c_str()) != 0) {
            delete[] dst;
            return nullptr;
        }
        return dst;
    };
    native.name = copyStr(info.name);
    native.peerName = copyStr(info.peerName);
    native.peerNetworkId = info.peerNetworkId.has_value() ? copyStr(info.peerNetworkId.value()) : nullptr;
    native.pkgName = copyStr(info.packageName);
    int32_t dtKey = static_cast<int>(info.dataType.get_key());
    native.dataType = static_cast<TransDataType>(dtKey == K_TAIHE_ENUM_DEFAULT_KEY ? K_DEFAULT_DATA_TYPE_BYTES : dtKey);
    TRANS_LOGI(TRANS_SDK, "ConvertToInternalSocketInfo# done: dataType=%{public}d, peerNetworkId=%{public}s",
        static_cast<int>(native.dataType), native.peerNetworkId != nullptr ? "set" : "NULL");
    return native;
}

static std::vector<QosTV> ConvertConnectionConfig(
    ::taihe::array_view<::ohos::distributed::softbusBase::ConnectionConfig> connectionConfig)
{
    std::vector<QosTV> qosList;
    qosList.reserve(connectionConfig.size());
    for (const auto& opt : connectionConfig) {
        QosTV tv;
        tv.qos = static_cast<QosType>(opt.qos.get_key());
        tv.value = opt.value;
        qosList.push_back(tv);
    }
    return qosList;
}

// ============================================================================
// TaiHe adaptation: convert callback_view to std::function
// ============================================================================
static std::function<void(const SoftbusCallbackInfo&)> MakeCppCallback(
    ::taihe::callback_view<void(const ::ohos::distributed::softbusBase::EventCallbackInfo&)> callback)
{
    auto cb = std::make_shared<::taihe::callback<
        void(const ::ohos::distributed::softbusBase::EventCallbackInfo&)>>(callback);
    return [cb](const SoftbusCallbackInfo& info) {
        ::ohos::distributed::softbusBase::EventCallbackInfo taiheInfo;
        taiheInfo.socketId = info.socketId;

        if (!info.socketInfo.name.empty() || !info.socketInfo.networkId.empty()) {
            taiheInfo.peerSocketInfo.emplace(
                ::ohos::distributed::softbusBase::PeerSocketInfo{
                    info.socketInfo.name,
                    info.socketInfo.networkId,
                    info.socketInfo.packageName,
                    ::ohos::distributed::softbusBase::TransDataType(
                        static_cast<::ohos::distributed::softbusBase::TransDataType::key_t>(info.socketInfo.dataType)
                    )
                }
            );
        }

        if (info.data != nullptr && info.data->Data() != nullptr) {
            std::vector<uint8_t> buffer(
                info.data->Data(),
                info.data->Data() + info.data->Size()
            );
            taiheInfo.data.emplace(
                ::taihe::array<uint8_t>(buffer)
            );
        }

        ani_vm *vm = static_cast<ani_vm *>(GetAniVm());
        if (vm == nullptr) {
            TRANS_LOGE(TRANS_SDK, "g_ani_vm is null, cannot call callback");
            return;
        }

        ani_env *env = nullptr;
        ani_options aniArgs {0, nullptr};
        ani_status status = vm->AttachCurrentThread(&aniArgs, ANI_VERSION_1, &env);
        if (status != ANI_OK) {
            TRANS_LOGE(TRANS_SDK, "AttachCurrentThread failed: %{public}d", static_cast<int>(status));
            return;
        }

        env->CreateLocalScope(K_ANI_LOCAL_SCOPE_CAPACITY);

        (*cb)(taiheInfo);

        env->DestroyLocalScope();
        vm->DetachCurrentThread();
    };
}

// ============================================================================
// SoftbusChannelManager implementation
// ============================================================================
static ISocketListener channelManagerListener = {
    .OnBind = SoftbusChannelManager::OnBind,
    .OnShutdown = SoftbusChannelManager::OnClose,
    .OnBytes = SoftbusChannelManager::OnBytes,
};

void SoftbusChannelManager::NotifyListeners(const SoftbusCallbackInfo &callbackInfo)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(callbackInfo.eventType);
    for (auto& cb : listeners_[idx]) {
        if (cb) cb(callbackInfo);
    }
}

int32_t SoftbusChannelManager::InitSocket(SocketInfo info)
{
    TRANS_LOGI(TRANS_SDK, "start  ZWJ Taihe create server socket");
    int32_t socket = ::Socket(info);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", socket);
    return socket;
}

int32_t SoftbusChannelManager::Listen(int32_t socketId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start listen server socket");
    int32_t ret = ::Listen(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

int32_t SoftbusChannelManager::Bind(int32_t socketId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start bind server socket");
    int32_t ret = ::Bind(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

void SoftbusChannelManager::Close(int32_t socketId)
{
    TRANS_LOGI(TRANS_SDK, "start close server socket");
    ::Shutdown(socketId);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", socketId);
}

void SoftbusChannelManager::OnBind(int32_t socketId, PeerSocketInfo info)
{
    if (socketId <= 0) {
        TRANS_LOGI(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusSocketInfo socketInfo { info.name, info.networkId, info.pkgName, info.dataType };
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BIND, socketInfo);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
}

void SoftbusChannelManager::OnBytes(int32_t socketId, const void* data, const uint32_t dataLen)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    std::shared_ptr<BytesDataBuffer> buffer = std::make_shared<BytesDataBuffer>(data, dataLen);
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BYTES, buffer);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
}

void SoftbusChannelManager::OnClose(int32_t socketId, ShutdownReason reason)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_CLOSE);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
}

void SoftbusChannelManager::RegisterEventCallback(CallbackEventType type,
                                                  std::function<void(const SoftbusCallbackInfo&)> callback)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(type);
    listeners_[idx].push_back(callback);
    TRANS_LOGI(TRANS_SDK, "Register listener, event type: %{public}zu, n callbacks: %{public}zu",
               idx, listeners_[idx].size());
}

void SoftbusChannelManager::UnregisterEventCallback(CallbackEventType type)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(type);
    listeners_[idx].clear();
    TRANS_LOGI(TRANS_SDK, "Unregister listeners, event type: %{public}zu", idx);
}

// ============================================================================
// TaiHe API implementation
// ============================================================================
int32_t createSocket(::ohos::distributed::softbusBase::SocketInfo const& info)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return SOFTBUSBASE_NOT_SYSTEM_APP;
    }
    SocketInfo nativeInfo = ConvertToInternalSocketInfo(info);
    int32_t socketId = SoftbusChannelManager::GetInstance().InitSocket(nativeInfo);
    ReleaseSocketInfo(nativeInfo);
    if (socketId < 0) {
        TRANS_LOGE(TRANS_SDK, "InitSocket failed, errorCode: %{public}d", socketId);
        SetBusinessError(socketId);
        return socketId;
    }
    return socketId;
}

int32_t connect(int32_t socketId, ConnectionConfigView connectionConfig,  // NOLINT(readability-identifier-naming)
                ::taihe::optional_view<::taihe::array<uint8_t>> userData)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return SOFTBUSBASE_NOT_SYSTEM_APP;
    }
    std::vector<QosTV> qos = ConvertConnectionConfig(connectionConfig);
    int32_t ret = SoftbusChannelManager::GetInstance().Bind(socketId, qos);
    if (ret != 0) {
        TRANS_LOGE(TRANS_SDK, "Bind failed, errorCode: %{public}d", ret);
        SetBusinessError(ret);
        return ret;
    }
    (void)userData;
    return ret;
}

void listen(int32_t socketId, ConnectionConfigView connectionConfig)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return;
    }
    std::vector<QosTV> qos = ConvertConnectionConfig(connectionConfig);
    int32_t ret = SoftbusChannelManager::GetInstance().Listen(socketId, qos);
    if (ret != 0) {
        TRANS_LOGE(TRANS_SDK, "Listen failed, errorCode: %{public}d", ret);
        SetBusinessError(ret);
    }
}

int32_t sendBytes(int32_t socketId, ::taihe::array_view<uint8_t> data)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return SOFTBUSBASE_NOT_SYSTEM_APP;
    }
    int32_t ret = ::SendBytes(socketId, data.data(), static_cast<uint32_t>(data.size()));
    if (ret != 0) {
        TRANS_LOGE(TRANS_SDK, "SendBytes failed, errorCode: %{public}d", ret);
        SetBusinessError(ret);
        return ret;
    }
    return ret;
}

void close(int32_t socketId)  // NOLINT(readability-identifier-naming)
{
    SoftbusChannelManager::GetInstance().Close(socketId);
}

void onConnect(int32_t socket, EventCallbackView callback)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    SoftbusChannelManager::GetInstance()
        .RegisterEventCallback(CallbackEventType::ON_BIND, cppFunc);
}

void offConnect(int32_t socket, EventCallbackOpt callback)  // NOLINT(readability-identifier-naming)
{
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(CallbackEventType::ON_BIND);
}

void onBytes(int32_t socket, EventCallbackView callback)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    SoftbusChannelManager::GetInstance()
        .RegisterEventCallback(CallbackEventType::ON_BYTES, cppFunc);
}

void offBytes(int32_t socket, EventCallbackOpt callback)  // NOLINT(readability-identifier-naming)
{
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(CallbackEventType::ON_BYTES);
}

void onClose(int32_t socket, EventCallbackView callback)  // NOLINT(readability-identifier-naming)
{
    if (!IsSystemApp()) {
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    SoftbusChannelManager::GetInstance()
        .RegisterEventCallback(CallbackEventType::ON_CLOSE, cppFunc);
}

void offClose(int32_t socket, EventCallbackOpt callback)  // NOLINT(readability-identifier-naming)
{
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(CallbackEventType::ON_CLOSE);
}

} // namespace DistributedSchedule
} // namespace OHOS

// ============================================================================
// TaiHe macro exports (must be outside namespace)
// ============================================================================
// NOLINTBEGIN
TH_EXPORT_CPP_API_createSocket(OHOS::DistributedSchedule::createSocket);
TH_EXPORT_CPP_API_connect(OHOS::DistributedSchedule::connect);
TH_EXPORT_CPP_API_listen(OHOS::DistributedSchedule::listen);
TH_EXPORT_CPP_API_sendBytes(OHOS::DistributedSchedule::sendBytes);
TH_EXPORT_CPP_API_close(OHOS::DistributedSchedule::close);
TH_EXPORT_CPP_API_onConnect(OHOS::DistributedSchedule::onConnect);
TH_EXPORT_CPP_API_offConnect(OHOS::DistributedSchedule::offConnect);
TH_EXPORT_CPP_API_onBytes(OHOS::DistributedSchedule::onBytes);
TH_EXPORT_CPP_API_offBytes(OHOS::DistributedSchedule::offBytes);
TH_EXPORT_CPP_API_onClose(OHOS::DistributedSchedule::onClose);
TH_EXPORT_CPP_API_offClose(OHOS::DistributedSchedule::offClose);
// NOLINTEND
