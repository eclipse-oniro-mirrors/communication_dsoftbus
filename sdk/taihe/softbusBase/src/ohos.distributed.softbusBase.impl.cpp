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
#include <array>
#include <memory>
#include <mutex>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include "ipc_skeleton.h"
#include "tokenid_kit.h"
#include "access_token.h"
#include "accesstoken_kit.h"
#include "softbus_common.h"
#include "socket.h"
#include "trans_log.h"
#include "softbus_callback_info.h"
#include "taihe/runtime.hpp"

#if __has_include(<ani.h>)
#include <ani.h>
#elif __has_include(<ani/ani.h>)
#include <ani/ani.h>
#endif

/* Permission required by @ohos.distributed.softbusBase; keep the same fallback as the NAPI side. */
#ifndef OHOS_PERMISSION_ACCESS_SOFTBUS_SYS_HAP
#define OHOS_PERMISSION_ACCESS_SOFTBUS_SYS_HAP "ohos.permission.ACCESS_SOFTBUS_SYS_HAP"
#endif
#ifndef OHOS_PERMISSION_DISTRIBUTED_DATASYNC
#define OHOS_PERMISSION_DISTRIBUTED_DATASYNC "ohos.permission.DISTRIBUTED_DATASYNC"
#endif

// All implementations reside in the OHOS::Softbus namespace
namespace OHOS {
namespace Softbus {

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

    bool RegisterEventCallback(int32_t socketId, CallbackEventType type,
                               std::function<void(const SoftbusCallbackInfo&)> callback);
    void UnregisterEventCallback(int32_t socketId, CallbackEventType type);
    void UnregisterAllOfSocket(int32_t socketId);

private:
    SoftbusChannelManager() = default;
    ~SoftbusChannelManager() = default;
    SoftbusChannelManager(const SoftbusChannelManager&) = delete;
    SoftbusChannelManager& operator=(const SoftbusChannelManager&) = delete;

    void NotifyListeners(const SoftbusCallbackInfo &callbackInfo);

    /* The IDL addresses callbacks by socket (onConnect(socket, cb)), so registrations are
       keyed by socket id first and by event type second. A flat per-event array would push
       one socket's events to every socket of the app and make offConnect(socketA) clear
       socketB's callbacks. */
    using EventCallbackList = std::array<std::vector<std::function<void(const SoftbusCallbackInfo&)>>,
                                        K_EVENT_TYPE_COUNT>;

    std::mutex mutex_;
    std::map<int32_t, EventCallbackList> listeners_;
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

/* Mirrors CheckPermission() of the NAPI implementation: both permissions are required. */
static bool CheckPermission()
{
    uint32_t tokenId = static_cast<uint32_t>(OHOS::IPCSkeleton::GetSelfTokenID());
    if (OHOS::Security::AccessToken::AccessTokenKit::VerifyAccessToken(
            tokenId, OHOS_PERMISSION_ACCESS_SOFTBUS_SYS_HAP) !=
        OHOS::Security::AccessToken::PERMISSION_GRANTED) {
        TRANS_LOGE(TRANS_SDK, "permission %{public}s denied", OHOS_PERMISSION_ACCESS_SOFTBUS_SYS_HAP);
        return false;
    }
    if (OHOS::Security::AccessToken::AccessTokenKit::VerifyAccessToken(
            tokenId, OHOS_PERMISSION_DISTRIBUTED_DATASYNC) !=
        OHOS::Security::AccessToken::PERMISSION_GRANTED) {
        TRANS_LOGE(TRANS_SDK, "permission %{public}s denied", OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
        return false;
    }
    return true;
}

/* Same authorization semantics as the NAPI PreCheck(): 202 for non-system app, 201 for
   a system app that has not been granted the required permissions. */
static bool PreCheck()
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "not system app");
        SetBusinessError(SOFTBUSBASE_NOT_SYSTEM_APP);
        return false;
    }
    if (!CheckPermission()) {
        SetBusinessError(SOFTBUSBASE_PERMISSION_DENIED);
        return false;
    }
    return true;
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
    /* Copy the matching callbacks out under the lock and invoke them after unlocking:
       these callbacks attach the ANI VM and run user ArkTS code, which may be slow or even
       call back into offBytes/onBytes. Running them under mutex_ would serialize every
       receiver thread behind one slow callback and self-deadlock on re-registration. */
    std::vector<std::function<void(const SoftbusCallbackInfo&)>> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto idx = static_cast<size_t>(callbackInfo.eventType);
        if (idx >= K_EVENT_TYPE_COUNT) {
            TRANS_LOGE(TRANS_SDK, "invalid event type: %{public}zu", idx);
            return;
        }
        auto it = listeners_.find(callbackInfo.socketId);
        if (it == listeners_.end() || it->second[idx].empty()) {
            TRANS_LOGD(TRANS_SDK, "no listener for socket=%{public}d, event=%{public}zu",
                       callbackInfo.socketId, idx);
            return;
        }
        snapshot = it->second[idx];
    }

    for (auto& cb : snapshot) {
        if (cb) {
            cb(callbackInfo);
        }
    }
}

int32_t SoftbusChannelManager::InitSocket(SocketInfo info)
{
    return ::Socket(info);
}

int32_t SoftbusChannelManager::Listen(int32_t socketId, std::vector<QosTV> qosTVs)
{
    return ::Listen(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
}

int32_t SoftbusChannelManager::Bind(int32_t socketId, std::vector<QosTV> qosTVs)
{
    return ::Bind(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
}

void SoftbusChannelManager::Close(int32_t socketId)
{
    ::Shutdown(socketId);
    /* Release the callbacks bound to this socket; they can never fire again. */
    SoftbusChannelManager::GetInstance().UnregisterAllOfSocket(socketId);
}

void SoftbusChannelManager::OnBind(int32_t socketId, PeerSocketInfo info)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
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

bool SoftbusChannelManager::RegisterEventCallback(int32_t socketId, CallbackEventType type,
                                                  std::function<void(const SoftbusCallbackInfo&)> callback)
{
    if (socketId < 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socket id: %{public}d", socketId);
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(type);
    if (idx >= K_EVENT_TYPE_COUNT) {
        TRANS_LOGE(TRANS_SDK, "invalid event type: %{public}zu", idx);
        return false;
    }
    listeners_[socketId][idx].push_back(callback);
    return true;
}

void SoftbusChannelManager::UnregisterEventCallback(int32_t socketId, CallbackEventType type)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(type);
    if (idx >= K_EVENT_TYPE_COUNT) {
        TRANS_LOGE(TRANS_SDK, "invalid event type: %{public}zu", idx);
        return;
    }
    auto it = listeners_.find(socketId);
    if (it == listeners_.end()) {
        return;
    }
    it->second[idx].clear();
}

void SoftbusChannelManager::UnregisterAllOfSocket(int32_t socketId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    listeners_.erase(socketId);
}

// ============================================================================
// TaiHe API implementation
// Function names are mandated by the TaiHe IDL (ohos.distributed.softbusBase.taihe)
// and cannot be renamed to CamelCase. Suppress identifier-naming checks for this section.
// NOLINTBEGIN
int32_t createSocket(::ohos::distributed::softbusBase::SocketInfo const& info)
{
    if (!PreCheck()) {
        return SOFTBUSBASE_PERMISSION_DENIED;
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

int32_t connect(int32_t socketId, ConnectionConfigView connectionConfig,
                ::taihe::optional_view<::taihe::array<uint8_t>> userData)
{
    if (!PreCheck()) {
        return SOFTBUSBASE_PERMISSION_DENIED;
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

void listen(int32_t socketId, ConnectionConfigView connectionConfig)
{
    if (!PreCheck()) {
        return;
    }
    std::vector<QosTV> qos = ConvertConnectionConfig(connectionConfig);
    int32_t ret = SoftbusChannelManager::GetInstance().Listen(socketId, qos);
    if (ret != 0) {
        TRANS_LOGE(TRANS_SDK, "Listen failed, errorCode: %{public}d", ret);
        SetBusinessError(ret);
    }
}

int32_t sendBytes(int32_t socketId, ::taihe::array_view<uint8_t> data)
{
    if (!PreCheck()) {
        return SOFTBUSBASE_PERMISSION_DENIED;
    }
    int32_t ret = ::SendBytes(socketId, data.data(), static_cast<uint32_t>(data.size()));
    if (ret != 0) {
        TRANS_LOGE(TRANS_SDK, "SendBytes failed, errorCode: %{public}d", ret);
        SetBusinessError(ret);
        return ret;
    }
    return ret;
}

void close(int32_t socketId)
{
    if (!PreCheck()) {
        return;
    }
    SoftbusChannelManager::GetInstance().Close(socketId);
}

void onConnect(int32_t socket, EventCallbackView callback)
{
    if (!PreCheck()) {
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    if (!SoftbusChannelManager::GetInstance().RegisterEventCallback(
            socket, CallbackEventType::ON_BIND, cppFunc)) {
        SetBusinessError(SOFTBUSBASE_INVALID_PARAMS);
    }
}

void offConnect(int32_t socket, EventCallbackOpt callback)
{
    if (!PreCheck()) {
        return;
    }
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(socket, CallbackEventType::ON_BIND);
}

void onBytes(int32_t socket, EventCallbackView callback)
{
    if (!PreCheck()) {
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    if (!SoftbusChannelManager::GetInstance().RegisterEventCallback(
            socket, CallbackEventType::ON_BYTES, cppFunc)) {
        SetBusinessError(SOFTBUSBASE_INVALID_PARAMS);
    }
}

void offBytes(int32_t socket, EventCallbackOpt callback)
{
    if (!PreCheck()) {
        return;
    }
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(socket, CallbackEventType::ON_BYTES);
}

void onClose(int32_t socket, EventCallbackView callback)
{
    if (!PreCheck()) {
        return;
    }
    auto cppFunc = MakeCppCallback(callback);
    if (!SoftbusChannelManager::GetInstance().RegisterEventCallback(
            socket, CallbackEventType::ON_CLOSE, cppFunc)) {
        SetBusinessError(SOFTBUSBASE_INVALID_PARAMS);
    }
}

void offClose(int32_t socket, EventCallbackOpt callback)
{
    if (!PreCheck()) {
        return;
    }
    SoftbusChannelManager::GetInstance()
        .UnregisterEventCallback(socket, CallbackEventType::ON_CLOSE);
}

} // namespace Softbus
} // namespace OHOS

// ============================================================================
// TaiHe macro exports (must be outside namespace)
// ============================================================================
TH_EXPORT_CPP_API_createSocket(OHOS::Softbus::createSocket);
TH_EXPORT_CPP_API_connect(OHOS::Softbus::connect);
TH_EXPORT_CPP_API_listen(OHOS::Softbus::listen);
TH_EXPORT_CPP_API_sendBytes(OHOS::Softbus::sendBytes);
TH_EXPORT_CPP_API_close(OHOS::Softbus::close);
TH_EXPORT_CPP_API_onConnect(OHOS::Softbus::onConnect);
TH_EXPORT_CPP_API_offConnect(OHOS::Softbus::offConnect);
TH_EXPORT_CPP_API_onBytes(OHOS::Softbus::onBytes);
TH_EXPORT_CPP_API_offBytes(OHOS::Softbus::offBytes);
TH_EXPORT_CPP_API_onClose(OHOS::Softbus::onClose);
TH_EXPORT_CPP_API_offClose(OHOS::Softbus::offClose);
// NOLINTEND
