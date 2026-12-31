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

#include "generalconnectionserverproxy_fuzzer.h"

#include "fuzzer/FuzzedDataProvider.h"

#include <cstdint>
#include <securec.h>
#include <string>

#include "general_connection_server_proxy.h"
#include "softbus_connection.h"
#include "softbus_def.h"

namespace OHOS {
void GeneralConnectionServerIpcTest(FuzzedDataProvider &provider)
{
    std::string pkgName = provider.ConsumeRandomLengthString(PKG_NAME_SIZE_MAX - 1);
    std::string name = provider.ConsumeRandomLengthString(SESSION_NAME_SIZE_MAX - 1);
    uint32_t handle = provider.ConsumeIntegral<uint32_t>();
    uint32_t dataLen = provider.ConsumeIntegralInRange<uint32_t>(0, GENERAL_SEND_DATA_MAX_LEN);
    auto payload = provider.ConsumeBytes<uint8_t>(dataLen);
    char deviceId[BT_MAC_LEN] = { 0 };
    uint32_t deviceIdLen = provider.ConsumeIntegralInRange<uint32_t>(0, BT_MAC_LEN);

    Address address = {};
    std::string mac = provider.ConsumeRandomLengthString(BT_MAC_LEN - 1);
    if (strcpy_s(address.addr.ble.mac, BT_MAC_LEN, mac.c_str()) != EOK) {
        (void)memset_s(address.addr.ble.mac, BT_MAC_LEN, 0, BT_MAC_LEN);
    }
    address.addrType = CONNECTION_ADDR_BLE;

    (void)ServerIpcCreateServer(pkgName.c_str(), name.c_str());
    (void)ServerIpcCreateServer(nullptr, nullptr);

    (void)ServerIpcRemoveServer(pkgName.c_str(), name.c_str());
    (void)ServerIpcRemoveServer(nullptr, nullptr);

    (void)ServerIpcConnect(pkgName.c_str(), name.c_str(), &address);
    (void)ServerIpcConnect(pkgName.c_str(), name.c_str(), nullptr);
    (void)ServerIpcConnect(nullptr, nullptr, nullptr);

    (void)ServerIpcDisconnect(handle);
    (void)ServerIpcDisconnect(0);

    (void)ServerIpcSend(handle, payload.data(), payload.size());
    (void)ServerIpcSend(handle, nullptr, 0);

    (void)ServerIpcGetPeerDeviceId(handle, deviceId, deviceIdLen);
    (void)ServerIpcGetPeerDeviceId(handle, nullptr, 0);
}

void ServerIpcIsEmulatorTest(void)
{
    bool isEmulator = false;
    (void)ServerIpcIsEmulator(nullptr);
    (void)ServerIpcIsEmulator(&isEmulator);
}

} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static bool isInit = false;
    if (!isInit) {
        FuzzedDataProvider preProvider(data, size);
        OHOS::GeneralConnectionServerIpcTest(preProvider);
        OHOS::ServerIpcIsEmulatorTest();
        (void)ConnectionServerProxyInit();
        (void)ConnectionServerProxyInit();
        (void)ConnectionServerProxyDeInit();
        (void)ConnectionServerProxyDeInit();
        (void)ConnectionServerProxyInit();
        isInit = true;
    }
    FuzzedDataProvider provider(data, size);
    OHOS::GeneralConnectionServerIpcTest(provider);
    OHOS::ServerIpcIsEmulatorTest();
    return 0;
}
