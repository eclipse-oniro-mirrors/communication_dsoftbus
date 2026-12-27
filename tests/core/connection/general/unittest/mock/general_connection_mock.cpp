/*
* Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include "general_connection_mock.h"

#include "softbus_conn_general_connection.h"
#include "softbus_tcp_connect_manager.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
void *g_connectionGeneralInterface;
static ConnectCallback g_connectCallback = {0};
static ConnectResult g_connectResult = {0};

GeneralConnectionInterfaceMock::GeneralConnectionInterfaceMock()
{
    g_connectionGeneralInterface = reinterpret_cast<void *>(this);
}

GeneralConnectionInterfaceMock::~GeneralConnectionInterfaceMock()
{
    g_connectionGeneralInterface = nullptr;
}

ConnectCallback *GeneralConnectionInterfaceMock::GetConnectCallbackMock()
{
    return &g_connectCallback;
}

ConnectResult *GeneralConnectionInterfaceMock::GetConnectResultMock()
{
    return &g_connectResult;
}

static GeneralConnectionInterface *GetGeneralConnectionInterface()
{
    return reinterpret_cast<GeneralConnectionInterface *>(g_connectionGeneralInterface);
}

extern "C" {
void ConnBleCancelIdleTimeout(ConnBleConnection *connection)
{
    (void)connection;
    return;
}

void ConnBleReturnConnection(ConnBleConnection **connection)
{
    (void)connection;
    return;
}

int32_t ClientIpcOnConnectionStateChange(
    const char *pkgName, int32_t pid, uint32_t handle, int32_t state, int32_t reason)
{
    (void)pkgName;
    (void)pid;
    (void)handle;
    (void)state;
    (void)reason;
    return SOFTBUS_OK;
}

int32_t ClientIpcOnAcceptConnect(const char *pkgName, int32_t pid, const char *name, uint32_t handle)
{
    (void)pkgName;
    (void)pid;
    (void)name;
    (void)handle;
    return SOFTBUS_OK;
}

int32_t ClientIpcOnDataReceived(const char *pkgName, int32_t pid, uint32_t handle, const uint8_t *data, uint32_t len)
{
    (void)pkgName;
    (void)pid;
    (void)handle;
    (void)data;
    (void)len;
    return SOFTBUS_OK;
}

int32_t ClientIpcOnServerStopped(const char *pkgName, int32_t pid, const char *name)
{
    (void)pkgName;
    (void)pid;
    (void)name;
    return SOFTBUS_OK;
}

ConnBleConnection *ConnBleGetConnectionById(uint32_t connectionId)
{
    static ConnBleConnection connection = {
        .featureBitSet = 0,
        .protocol = BLE_COC,
    };

    (void)memcpy_s(connection.networkId, UDID_BUF_LEN, "testNetworkId", UDID_BUF_LEN);
    (void)memcpy_s(connection.udid, UDID_BUF_LEN, "testnetUdid", UDID_BUF_LEN);
    const char *addr = "11:22:33:44:55:66";
    (void)memcpy_s(connection.addr, BT_MAC_LEN, addr, BT_MAC_LEN);
    return &connection;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    return SOFTBUS_INVALID_PARAM;
}

ConnectFuncInterface *ConnInitTcp(const ConnectCallback *callback)
{
    (void)callback;
    return NULL;
}

ConnectFuncInterface *ConnInitBr(const ConnectCallback *callback)
{
    (void)callback;
    return NULL;
}

ConnectFuncInterface *ConnSleInit(const ConnectCallback *callback)
{
    (void)callback;
    return NULL;
}

ConnectFuncInterface *ConnSleInitPacked(const ConnectCallback *callback)
{
    (void)callback;
    return NULL;
}

int32_t ProxyChannelManagerInit(void)
{
    return SOFTBUS_OK;
}

const BleUnifyInterface *ConnBleGetUnifyInterface(BleProtocolType type)
{
    return nullptr;
}

int32_t BleConnectDeviceMock(const ConnectOption *option, uint32_t requestId, const ConnectResult *result)
{
    g_connectResult = *result;
    return GetGeneralConnectionInterface()->BleConnectDeviceMock(option, requestId, result);
}

int32_t ConnBlePostBytesMock(
    uint32_t connectionId, uint8_t *data, uint32_t dataLen, int32_t pid, int32_t flag, int32_t module, int64_t seq)
{
    return GetGeneralConnectionInterface()->ConnBlePostBytesMock(connectionId, data, dataLen, pid, flag, module, seq);
}

bool LnnIsOsAccountConstraint(void)
{
    return GetGeneralConnectionInterface()->LnnIsOsAccountConstraint();
}

int32_t LnnRegisterEventHandler(LnnEventType event, LnnEventHandler handler)
{
    return GetGeneralConnectionInterface()->LnnRegisterEventHandler(event, handler);
}

ConnectFuncInterface *ConnInitBle(const ConnectCallback *callback)
{
    static ConnectFuncInterface bleFuncInterface = {
        .ConnectDevice = BleConnectDeviceMock,
        .PostBytes = ConnBlePostBytesMock,
    };
    g_connectCallback= *callback;
    return &bleFuncInterface;
}

// The fake manager is only for test targets that do NOT compile the real
// softbus_conn_general_connection.c. Targets that compile the real
// implementation must define ENABLE_REAL_GENERAL_CONNECTION to avoid the
// strong fake overriding the weak real one (which causes a crash on
// calling function pointers of an all-zero manager).
#ifndef ENABLE_REAL_GENERAL_CONNECTION
static GeneralConnectionManager g_generalConnectionManager = {0};

GeneralConnectionManager *GetGeneralConnectionManager(void)
{
    return &g_generalConnectionManager;
}

int32_t InitGeneralConnectionManager(void)
{
    return SOFTBUS_OK;
}
#endif

int32_t TcpConnSetKeepalive(int32_t fd, bool needKeepalive)
{
    (void)fd;
    (void)needKeepalive;
    return SOFTBUS_OK;
}
}
}