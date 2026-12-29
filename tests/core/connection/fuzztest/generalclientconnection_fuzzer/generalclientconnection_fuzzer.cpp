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

#include "generalclientconnection_fuzzer.h"

#include "fuzzer/FuzzedDataProvider.h"

#include <cstdint>
#include <securec.h>
#include <string>

#include "general_client_connection.h"
#include "general_connection_server_proxy.h"
#include "softbus_connection.h"
#include "softbus_def.h"
#include "softbus_error_code.h"

namespace {
int32_t g_ipcRet = SOFTBUS_OK;
int32_t g_connectHandle = 1;
bool g_isEmulator = false;

const char *LIMIT_PKG_NAME = "ohos.distributedschedule.dms";
const uint8_t DEFAULT_PAYLOAD[] = "fuzz";
} // namespace

extern "C" {
int32_t InitSoftBus(const char *pkgName)
{
    (void)pkgName;
    return g_ipcRet;
}

int32_t ServerIpcCreateServer(const char *pkgName, const char *name)
{
    (void)pkgName;
    (void)name;
    return g_ipcRet;
}

int32_t ServerIpcRemoveServer(const char *pkgName, const char *name)
{
    (void)pkgName;
    (void)name;
    return g_ipcRet;
}

int32_t ServerIpcConnect(const char *pkgName, const char *name, const Address *address)
{
    (void)pkgName;
    (void)name;
    (void)address;
    return g_connectHandle;
}

int32_t ServerIpcDisconnect(uint32_t handle)
{
    (void)handle;
    return g_ipcRet;
}

int32_t ServerIpcSend(uint32_t handle, const uint8_t *data, uint32_t len)
{
    (void)handle;
    (void)data;
    (void)len;
    return g_ipcRet;
}

int32_t ServerIpcGetPeerDeviceId(uint32_t handle, char *deviceId, uint32_t len)
{
    (void)handle;
    if (deviceId != nullptr && len > 0) {
        (void)memset_s(deviceId, len, 0, len);
    }
    return g_ipcRet;
}

int32_t ServerIpcIsEmulator(bool *isEmulator)
{
    if (isEmulator != nullptr) {
        *isEmulator = g_isEmulator;
    }
    return g_ipcRet;
}
} // extern "C"

namespace OHOS {
static int32_t FuzzOnAcceptConnect(const char *name, uint32_t handle)
{
    (void)name;
    (void)handle;
    return 0;
}

static int32_t FuzzOnConnectionStateChange(uint32_t handle, int32_t state, int32_t reason)
{
    (void)handle;
    (void)state;
    (void)reason;
    return 0;
}

static void FuzzOnDataReceived(uint32_t handle, const uint8_t *data, uint32_t len)
{
    (void)handle;
    (void)data;
    (void)len;
}

static void FuzzOnServiceDied(void) {}

static void FuzzOnServiceStopped(const char *name)
{
    (void)name;
}

static IGeneralListener g_fullListener = {
    .OnAcceptConnect = FuzzOnAcceptConnect,
    .OnConnectionStateChange = FuzzOnConnectionStateChange,
    .OnDataReceived = FuzzOnDataReceived,
    .OnServiceDied = FuzzOnServiceDied,
    .OnServiceStopped = FuzzOnServiceStopped,
};

void ListenerNotifyTest(FuzzedDataProvider &provider)
{
    uint32_t handle = provider.ConsumeIntegral<uint32_t>();
    int32_t state = provider.ConsumeIntegral<int32_t>();
    int32_t reason = provider.ConsumeIntegral<int32_t>();
    uint32_t len = provider.ConsumeIntegralInRange<uint32_t>(0, GENERAL_SEND_DATA_MAX_LEN);
    auto payload = provider.ConsumeBytes<uint8_t>(len);
    std::string name = provider.ConsumeRandomLengthString(SESSION_NAME_SIZE_MAX - 1);

    (void)ConnectionStateChange(handle, state, reason);
    (void)AcceptConnect(name.c_str(), handle);
    DataReceived(handle, payload.data(), payload.size());
    ConnectionDeathNotify();
    (void)ServerStopped(name.c_str());
    (void)ServerStopped(nullptr);
}

void ListenerLifecycleTest(FuzzedDataProvider &provider)
{
    (void)GeneralRegisterListener(nullptr);

    IGeneralListener partial = {};
    uint8_t mask = provider.ConsumeIntegral<uint8_t>();
    if ((mask & 0x01) != 0) {
        partial.OnAcceptConnect = FuzzOnAcceptConnect;
    }
    if ((mask & 0x02) != 0) {
        partial.OnConnectionStateChange = FuzzOnConnectionStateChange;
    }
    if ((mask & 0x04) != 0) {
        partial.OnDataReceived = FuzzOnDataReceived;
    }
    if ((mask & 0x08) != 0) {
        partial.OnServiceDied = FuzzOnServiceDied;
    }
    if ((mask & 0x10) != 0) {
        partial.OnServiceStopped = FuzzOnServiceStopped;
    }
    (void)GeneralRegisterListener(&partial);

    (void)GeneralRegisterListener(&g_fullListener);

    ListenerNotifyTest(provider);

    (void)GeneralUnregisterListener();
    (void)GeneralUnregisterListener();

    ListenerNotifyTest(provider);
}

void CreateServerTest(FuzzedDataProvider &provider)
{
    std::string fuzzName = provider.ConsumeRandomLengthString(SESSION_NAME_SIZE_MAX - 1);
    std::string fuzzPkg = provider.ConsumeRandomLengthString(PKG_NAME_SIZE_MAX - 1);
    const char *validName = fuzzName.empty() ? "fuzzServerName" : fuzzName.c_str();
    std::string tooLongName(SESSION_NAME_SIZE_MAX, 'a');
    std::string tooLongPkg(PKG_NAME_SIZE_MAX, 'b');

    (void)GeneralCreateServer(nullptr, nullptr);
    (void)GeneralCreateServer(LIMIT_PKG_NAME, nullptr);
    (void)GeneralCreateServer(nullptr, validName);
    (void)GeneralCreateServer(LIMIT_PKG_NAME, "");
    (void)GeneralCreateServer(LIMIT_PKG_NAME, tooLongName.c_str());
    (void)GeneralCreateServer(tooLongPkg.c_str(), validName);
    (void)GeneralCreateServer(fuzzPkg.c_str(), fuzzName.c_str());

    g_ipcRet = SOFTBUS_OK;
    (void)GeneralCreateServer(LIMIT_PKG_NAME, validName);
    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralCreateServer(LIMIT_PKG_NAME, validName);
    g_ipcRet = SOFTBUS_SERVER_NOT_INIT;
    (void)GeneralCreateServer(LIMIT_PKG_NAME, validName);
    int32_t fuzzErr = provider.ConsumeIntegral<int32_t>();
    g_ipcRet = (fuzzErr == SOFTBUS_OK) ? SOFTBUS_IPC_ERR : fuzzErr;
    (void)GeneralCreateServer(LIMIT_PKG_NAME, validName);
}

void RemoveServerTest(FuzzedDataProvider &provider)
{
    std::string fuzzName = provider.ConsumeRandomLengthString(SESSION_NAME_SIZE_MAX - 1);
    std::string fuzzPkg = provider.ConsumeRandomLengthString(PKG_NAME_SIZE_MAX - 1);
    const char *validName = fuzzName.empty() ? "fuzzServerName" : fuzzName.c_str();
    std::string tooLongName(SESSION_NAME_SIZE_MAX, 'a');
    std::string tooLongPkg(PKG_NAME_SIZE_MAX, 'b');

    (void)GeneralRemoveServer(nullptr, nullptr);
    (void)GeneralRemoveServer(LIMIT_PKG_NAME, nullptr);
    (void)GeneralRemoveServer(LIMIT_PKG_NAME, "");
    (void)GeneralRemoveServer(LIMIT_PKG_NAME, tooLongName.c_str());
    (void)GeneralRemoveServer(tooLongPkg.c_str(), validName);
    (void)GeneralRemoveServer(fuzzPkg.c_str(), fuzzName.c_str());

    g_ipcRet = SOFTBUS_OK;
    (void)GeneralRemoveServer(LIMIT_PKG_NAME, validName);
    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralRemoveServer(LIMIT_PKG_NAME, validName);
}

void ConnectTest(FuzzedDataProvider &provider)
{
    std::string fuzzName = provider.ConsumeRandomLengthString(SESSION_NAME_SIZE_MAX - 1);
    const char *validName = fuzzName.empty() ? "fuzzClientName" : fuzzName.c_str();

    Address address = {};
    std::string mac = provider.ConsumeRandomLengthString(BT_MAC_LEN - 1);
    if (strcpy_s(address.addr.ble.mac, BT_MAC_LEN, mac.c_str()) != EOK) {
        (void)memset_s(address.addr.ble.mac, BT_MAC_LEN, 0, BT_MAC_LEN);
    }
    address.addrType = CONNECTION_ADDR_BLE;

    (void)GeneralConnect(nullptr, nullptr, nullptr);
    (void)GeneralConnect(LIMIT_PKG_NAME, nullptr, &address);
    (void)GeneralConnect(LIMIT_PKG_NAME, validName, nullptr);

    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralConnect(LIMIT_PKG_NAME, validName, &address);

    g_ipcRet = SOFTBUS_OK;
    g_connectHandle = provider.ConsumeIntegral<int32_t>();
    if (g_connectHandle <= 0) {
        g_connectHandle = 1;
    }
    (void)GeneralConnect(LIMIT_PKG_NAME, validName, &address);
    g_connectHandle = provider.ConsumeIntegral<int32_t>();
    if (g_connectHandle > 0) {
        g_connectHandle = 0;
    }
    (void)GeneralConnect(LIMIT_PKG_NAME, validName, &address);
}

void DisconnectTest(FuzzedDataProvider &provider)
{
    uint32_t handle = provider.ConsumeIntegral<uint32_t>();

    (void)GeneralDisconnect(0);
    g_ipcRet = SOFTBUS_OK;
    (void)GeneralDisconnect(handle | 1);
    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralDisconnect(handle | 1);
}

void SendTest(FuzzedDataProvider &provider)
{
    uint32_t handle = provider.ConsumeIntegral<uint32_t>();
    uint32_t len = provider.ConsumeIntegralInRange<uint32_t>(0, GENERAL_SEND_DATA_MAX_LEN);
    auto payload = provider.ConsumeBytes<uint8_t>(len);
    const uint8_t *data = payload.empty() ? DEFAULT_PAYLOAD : payload.data();
    uint32_t validLen = payload.empty() ? sizeof(DEFAULT_PAYLOAD) - 1 : static_cast<uint32_t>(payload.size());

    (void)GeneralSend(0, data, validLen);
    (void)GeneralSend(handle | 1, nullptr, validLen);
    (void)GeneralSend(handle | 1, data, 0);
    (void)GeneralSend(handle | 1, data, GENERAL_SEND_DATA_MAX_LEN + 1);
    g_ipcRet = SOFTBUS_OK;
    (void)GeneralSend(handle | 1, data, validLen);
    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralSend(handle | 1, data, validLen);
}

void GetPeerDeviceIdTest(FuzzedDataProvider &provider)
{
    uint32_t handle = provider.ConsumeIntegral<uint32_t>();
    char deviceId[BT_MAC_LEN] = { 0 };

    (void)GeneralGetPeerDeviceId(0, deviceId, BT_MAC_LEN);
    (void)GeneralGetPeerDeviceId(handle | 1, nullptr, BT_MAC_LEN);
    (void)GeneralGetPeerDeviceId(handle | 1, deviceId, 0);
    (void)GeneralGetPeerDeviceId(handle | 1, deviceId, BT_MAC_LEN + 1);
    g_ipcRet = SOFTBUS_OK;
    (void)GeneralGetPeerDeviceId(handle | 1, deviceId, BT_MAC_LEN);
    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralGetPeerDeviceId(handle | 1, deviceId, BT_MAC_LEN);
}

void EmulatorEnvTest(FuzzedDataProvider &provider)
{
    g_isEmulator = provider.ConsumeBool();

    g_ipcRet = SOFTBUS_IPC_ERR;
    (void)GeneralIsEmulatorEnv();

    g_ipcRet = SOFTBUS_OK;
    (void)GeneralIsEmulatorEnv();

    (void)GeneralIsEmulatorEnv();
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    OHOS::ListenerLifecycleTest(provider);
    OHOS::CreateServerTest(provider);
    OHOS::RemoveServerTest(provider);
    OHOS::ConnectTest(provider);
    OHOS::DisconnectTest(provider);
    OHOS::SendTest(provider);
    OHOS::GetPeerDeviceIdTest(provider);
    OHOS::EmulatorEnvTest(provider);
    return 0;
}
