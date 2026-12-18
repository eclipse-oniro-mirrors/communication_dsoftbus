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

/*
 * Stub implementation used when dsoftbus_feature_compile_guard is enabled: the transport
 * capability is not built into the product, so every socket API reports 801
 * (capability not supported) instead of pulling in the real implementation.
 */

#include "ohos.distributed.softbusBase.proj.hpp"
#include "ohos.distributed.softbusBase.impl.hpp"
#include "taihe/runtime.hpp"

#define SOFTBUSBASE_NOT_SUPPORT        801
#define SOFTBUSBASE_NOT_SUPPORT_DESC   "device not support"

namespace OHOS {
namespace Softbus {

using EventCallbackView = ::taihe::callback_view<
    void(::ohos::distributed::softbusBase::EventCallbackInfo const& info)>;
using EventCallbackOpt = ::taihe::optional_view<::taihe::callback<
    void(::ohos::distributed::softbusBase::EventCallbackInfo const& info)>>;
using ConnectionConfigView = ::taihe::array_view<
    ::ohos::distributed::softbusBase::ConnectionConfig>;

static void ThrowNotSupport(void)
{
    taihe::set_business_error(SOFTBUSBASE_NOT_SUPPORT, SOFTBUSBASE_NOT_SUPPORT_DESC);
}

// NOLINTBEGIN
int32_t createSocket(::ohos::distributed::softbusBase::SocketInfo const& info)
{
    (void)info;
    ThrowNotSupport();
    return SOFTBUSBASE_NOT_SUPPORT;
}

int32_t connect(int32_t socketId, ConnectionConfigView connectionConfig,
                ::taihe::optional_view<::taihe::array<uint8_t>> userData)
{
    (void)socketId;
    (void)connectionConfig;
    (void)userData;
    ThrowNotSupport();
    return SOFTBUSBASE_NOT_SUPPORT;
}

void listen(int32_t socketId, ConnectionConfigView connectionConfig)
{
    (void)socketId;
    (void)connectionConfig;
    ThrowNotSupport();
}

int32_t sendBytes(int32_t socketId, ::taihe::array_view<uint8_t> data)
{
    (void)socketId;
    (void)data;
    ThrowNotSupport();
    return SOFTBUSBASE_NOT_SUPPORT;
}

void close(int32_t socketId)
{
    (void)socketId;
    ThrowNotSupport();
}

void onConnect(int32_t socket, EventCallbackView callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}

void offConnect(int32_t socket, EventCallbackOpt callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}

void onReceiveBytes(int32_t socket, EventCallbackView callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}

void offReceiveBytes(int32_t socket, EventCallbackOpt callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}

void onClose(int32_t socket, EventCallbackView callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}

void offClose(int32_t socket, EventCallbackOpt callback)
{
    (void)socket;
    (void)callback;
    ThrowNotSupport();
}
// NOLINTEND

} // namespace Softbus
} // namespace OHOS

TH_EXPORT_CPP_API_createSocket(OHOS::Softbus::createSocket);
TH_EXPORT_CPP_API_connect(OHOS::Softbus::connect);
TH_EXPORT_CPP_API_listen(OHOS::Softbus::listen);
TH_EXPORT_CPP_API_sendBytes(OHOS::Softbus::sendBytes);
TH_EXPORT_CPP_API_close(OHOS::Softbus::close);
TH_EXPORT_CPP_API_onConnect(OHOS::Softbus::onConnect);
TH_EXPORT_CPP_API_offConnect(OHOS::Softbus::offConnect);
TH_EXPORT_CPP_API_onReceiveBytes(OHOS::Softbus::onReceiveBytes);
TH_EXPORT_CPP_API_offReceiveBytes(OHOS::Softbus::offReceiveBytes);
TH_EXPORT_CPP_API_onClose(OHOS::Softbus::onClose);
TH_EXPORT_CPP_API_offClose(OHOS::Softbus::offClose);
