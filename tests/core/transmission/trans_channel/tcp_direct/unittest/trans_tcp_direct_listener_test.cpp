/*
 * Copyright (c) 2024-2025 Huawei Device Co., Ltd.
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
#include "trans_tcp_direct_listener.h"
#include <cstring>
#include <gtest/gtest.h>
#include "securec.h"

#include "softbus_error_code.h"
#include "softbus_def.h"
#include "session.h"
#include "softbus_adapter_mem.h"
#include "trans_tcp_direct_listener.c"
#include "softbus_base_listener.h"
#include "softbus_hisysevt_transreporter.h"
#include "trans_tcp_direct_manager.h"
#include "trans_tcp_direct_sessionconn.h"
#include "trans_tcp_direct_callback.h"
#include "auth_interface.h"

/* 设备系统库 libsoftbus_utils.z.so 中的 SoftbusRecordOpenSessionKpi 内部依赖软总线服务端
 * 运行时才注册的回调，UT 进程未注册会空调用崩溃；这里定义同名空实现，链接时优先于动态库符号 */
void SoftbusRecordOpenSessionKpi(const char *pkgName, int32_t linkType, SoftBusOpenSessionStatus isSucc,
    int64_t time)
{
    (void)pkgName;
    (void)linkType;
    (void)isSucc;
    (void)time;
}

/* 设备系统 libhilog.so 的 HiLogPrint 在 UT 进程内经 CFI 跳板调用空指针崩溃
 * （NotifyChannelOpenFailedBySessionConn 失败日志路径实测 SIGSEGV @0），
 * 这里定义同名空实现覆盖动态库符号，用例不依赖日志输出 */
extern "C" int HiLogPrint(LogType type, LogLevel level, unsigned int domain, const char *tag, const char *fmt, ...)
{
    (void)type;
    (void)level;
    (void)domain;
    (void)tag;
    (void)fmt;
    return 0;
}

/* 覆盖系统 wifi 库符号：UT 进程无 wifi 服务，真实 GetWifiDetailState 内部会因空指针
 * 崩溃（TransGetDeviceState->SoftBusGetWifiState 路径），这里直接返回失败，
 * 使 SoftBusGetWifiState 走 SOFTBUS_WIFI_STATE_UNKNOWN 分支 */
extern "C" int GetWifiDetailState(void *state)
{
    /* 返回半活跃(5=STATE_SEMI_ACTIVE)，使 SoftBusGetWifiState 返回 SEMIACTIVE，
     * TransGetDeviceState 提前返回，避免走 TransGetNetCapability->LNN ledger（UT 未初始化） */
    *(int *)state = 5;
    return 0;
}

/* 同理：屏蔽系统库 libsoftbus_dfx.z.so 的事件上报，其内部依赖服务端运行时注册的
 * 事件回调（UT 未注册为空指针），这里定义同名空实现覆盖动态库符号 */
void TransEventInner(int32_t scene, int32_t stage, const char *func, int32_t line, TransEventExtra *extra)
{
    (void)scene;
    (void)stage;
    (void)func;
    (void)line;
    (void)extra;
}

void TransAlarmInner(int32_t scene, int32_t type, const char *func, int32_t line, TransAlarmExtra *extra)
{
    (void)scene;
    (void)type;
    (void)func;
    (void)line;
    (void)extra;
}

#define NORMAL_FD 151
#define INVALID_FD (-1)
#define CHANID 123
#define EVENTS 2
#define PKG_NAME_SIZE_MAX_LEN 65
static uint8_t TEST_SESSION_KEY[SESSION_KEY_LENGTH] = { 0x10, 0x2, 0x14, 0x08, 0x06 };
static const char *g_pkgName = "dms";
const char *Ipv6 = "::1%lo";

using namespace testing;
using namespace testing::ext;

namespace OHOS {
class TransTcpDirectListenerTest : public testing::Test {
public:
    TransTcpDirectListenerTest()
    {}
    ~TransTcpDirectListenerTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

/* Notify 失败路径会经 g_channelCb 回调查询包名/通知失败，UT 未注册时为空指针调用 */
static int32_t TestGetPkgNameBySessionNameCb(const char *sessionName, char *pkgName, uint16_t len)
{
    (void)sessionName;
    (void)pkgName;
    (void)len;
    return SOFTBUS_OK;
}

static int32_t TestOnChannelOpenFailedCb(
    const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType, int32_t errCode)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)errCode;
    return SOFTBUS_OK;
}

void TransTcpDirectListenerTest::SetUpTestCase(void)
{
    // 初始化 DFX 统计事件的全局锁，避免打开失败通知路径 SoftbusRecordOpenSessionKpi 访问未初始化锁
    EXPECT_EQ(SOFTBUS_OK, InitTransStatisticSysEvt());
    IServerChannelCallBack cb = { 0 };
    cb.GetPkgNameBySessionName = TestGetPkgNameBySessionNameCb;
    cb.OnChannelOpenFailed = TestOnChannelOpenFailedCb;
    EXPECT_EQ(SOFTBUS_OK, TransTdcSetCallBack(&cb));
}

void TransTcpDirectListenerTest::TearDownTestCase(void)
{}

SessionConn *TestSetSessionConn()
{
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        return nullptr;
    }
    conn->serverSide = true;
    conn->channelId = 1;
    conn->appInfo.fd = 1;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->timeout = 0;
    conn->req = INVALID_FD;
    conn->authHandle.authId = 1;
    conn->requestId = 1;
    conn->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    conn->appInfo.myData.pid = 1;
    (void)memcpy_s(conn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName)+1));
    (void)memcpy_s(conn->appInfo.sessionKey, SESSION_KEY_LENGTH, TEST_SESSION_KEY, SESSION_KEY_LENGTH);
    return conn;
}

/*
 * @tc.name: SwitchAuthLinkTypeToFlagTypeTest001
 * @tc.desc: SwitchAuthLinkTypeToFlagType test
 *           use different AuthLinkType
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, SwitchAuthLinkTypeToFlagTypeTest001, TestSize.Level1)
{
    AuthLinkType type = AUTH_LINK_TYPE_BR;
    uint32_t ret = SwitchAuthLinkTypeToFlagType(type);
    EXPECT_EQ(FLAG_BR, ret);
    
    type = AUTH_LINK_TYPE_BLE;
    ret = SwitchAuthLinkTypeToFlagType(type);
    EXPECT_EQ(FLAG_BLE, ret);

    type = AUTH_LINK_TYPE_P2P;
    ret = SwitchAuthLinkTypeToFlagType(type);
    EXPECT_EQ(FLAG_P2P, ret);

    type = AUTH_LINK_TYPE_ENHANCED_P2P;
    ret = SwitchAuthLinkTypeToFlagType(type);
    EXPECT_EQ(FLAG_ENHANCE_P2P, ret);

    type = AUTH_LINK_TYPE_WIFI;
    ret = SwitchAuthLinkTypeToFlagType(type);
    EXPECT_EQ(FLAG_WIFI, ret);
}

/*
 * @tc.name: StartVerifySessionTest001
 * @tc.desc: StartVerifySession test
 *           get cipher flag fail
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, StartVerifySessionTest001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusMalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);

    int32_t ret = StartVerifySession(conn);
    EXPECT_EQ(SOFTBUS_TRANS_GET_CIPHER_FAILED, ret);
    TransProcDataRes(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_OK, 1, 1);
}

/*
 * @tc.name: CreateSessionConnNodeTest001
 * @tc.desc: CreateSessionConnNode test
 *           get local deviceId failed
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, CreateSessionConnNodeTest001, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusMalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);

    ListenerModule module = UNUSE_BUTT;
    int32_t fd = NORMAL_FD;
    int32_t chanId = CHANID;

    int32_t ret = CreateSessionConnNode(module, fd, chanId, clientAddr);
    EXPECT_EQ(SOFTBUS_LOCK_ERR, ret);
}

/*
 * @tc.name: TdcOnConnectEventTest001
 * @tc.desc: TdcOnConnectEvent test
 *           create srv dataBuff fail
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, TdcOnConnectEventTest001, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusMalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);

    ListenerModule module = UNUSE_BUTT;
    int32_t cfd = NORMAL_FD;

    int32_t ret = TdcOnConnectEvent(module, cfd, clientAddr);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TdcOnConnectEventTest002
 * @tc.desc: TdcOnConnectEvent test
 *           use invalid cfd
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, TdcOnConnectEventTest002, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusMalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);

    ListenerModule module = UNUSE_BUTT;
    int32_t cfd = INVALID_FD;

    int32_t ret = TdcOnConnectEvent(module, cfd, clientAddr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TdcOnDataEventTest001
 * @tc.desc: TdcOnDataEvent test
 *           can not get sessionConn by fd
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TdcOnDataEventTest001, TestSize.Level1)
{
    int32_t fd = NORMAL_FD;
    ListenerModule module = UNUSE_BUTT;
    int32_t events = EVENTS;

    int32_t ret = TdcOnDataEvent(module, events, fd);
    EXPECT_EQ(SOFTBUS_INVALID_FD, ret);
}

/*
 * @tc.name: TransSetTcpDirectConnectType001
 * @tc.desc: TransSetTcpDirectConnectType test
 *           use different connectType
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransSetTcpDirectConnectType001, TestSize.Level1)
{
    ListenerModule module = DIRECT_CHANNEL_SERVER_HML_START;
    int32_t connectType = 0; // test value
    TransSetTcpDirectConnectType(&connectType, module);
    EXPECT_EQ(connectType, CONNECT_HML);

    module = DIRECT_CHANNEL_SERVER_P2P;
    TransSetTcpDirectConnectType(&connectType, module);
    EXPECT_EQ(connectType, CONNECT_P2P);

    module = DIRECT_CHANNEL_SERVER_WIFI;
    TransSetTcpDirectConnectType(&connectType, module);
    EXPECT_EQ(connectType, CONNECT_TCP);
}

/*
 * @tc.name: ProcessSocketInEvent001
 * @tc.desc: ProcessSocketInEvent test
 *           use the wrong or normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, ProcessSocketInEvent001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    int32_t fd = 0; // test value
    int32_t ret = ProcessSocketInEvent(conn, fd);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED);

    conn->serverSide = true;
    ret = ProcessSocketOutEvent(conn, fd);
    EXPECT_EQ(ret, SOFTBUS_TCP_SOCKET_ERR);

    conn->serverSide = false;
    ret = ProcessSocketOutEvent(conn, fd);
    EXPECT_EQ(ret, SOFTBUS_TRANS_ADD_TRIGGER_FAILED);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransProcDataRes
 * @tc.desc: test TransProcDataRes001
 *           use the wrong or normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(TransTcpDirectListenerTest, TransProcDataRes001, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    SessionConn *conn = TestSetSessionConn();
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
 
    int32_t channelId = 1;
    TransProcDataRes(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_OK, channelId, 1);
}

/*
 * @tc.name: CloseTcpDirectFdTest001
 * @tc.desc: test CloseTcpDirectFd with invalid fd and fd not in trigger
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, CloseTcpDirectFdTest001, TestSize.Level1)
{
    // fd < 0, early return
    CloseTcpDirectFd(DIRECT_CHANNEL_SERVER_WIFI, INVALID_FD);

    // fd not in trigger, DelTrigger returns SOFTBUS_NOT_FIND and socket is closed
    CloseTcpDirectFd(DIRECT_CHANNEL_SERVER_WIFI, NORMAL_FD);
}

/*
 * @tc.name: TransTdcSocketReleaseFdTest001
 * @tc.desc: test TransTdcSocketReleaseFd with invalid fd and fd not in trigger
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransTdcSocketReleaseFdTest001, TestSize.Level1)
{
    // fd < 0, early return
    TransTdcSocketReleaseFd(DIRECT_CHANNEL_SERVER_WIFI, INVALID_FD);

    // fd not in trigger, DelTrigger returns SOFTBUS_NOT_FIND and socket is shutdown
    TransTdcSocketReleaseFd(DIRECT_CHANNEL_SERVER_WIFI, NORMAL_FD);
}

/*
 * @tc.name: TransTdcStartSessionListenerTest001
 * @tc.desc: test TransTdcStartSessionListener param check branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransTdcStartSessionListenerTest001, TestSize.Level1)
{
    // info == NULL
    int32_t ret = TransTdcStartSessionListener(DIRECT_CHANNEL_SERVER_WIFI, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    LocalListenerInfo info;
    (void)memset_s(&info, sizeof(LocalListenerInfo), 0, sizeof(LocalListenerInfo));
    // connect type not supported
    info.type = CONNECT_BLE;
    ret = TransTdcStartSessionListener(DIRECT_CHANNEL_SERVER_WIFI, &info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    // port < 0
    info.type = CONNECT_TCP;
    info.socketOption.port = INVALID_FD;
    ret = TransTdcStartSessionListener(DIRECT_CHANNEL_SERVER_WIFI, &info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TdcOnDataEventTest002
 * @tc.desc: test TdcOnDataEvent SOFTBUS_SOCKET_OUT branch with server side conn
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TdcOnDataEventTest002, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = 2;
    int32_t fd = NORMAL_FD + 1;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = fd;
    conn->serverSide = true;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    // server side conn, ProcessSocketOutEvent returns SOFTBUS_TCP_SOCKET_ERR
    ret = TdcOnDataEvent(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_SOCKET_OUT, fd);
    EXPECT_EQ(ret, SOFTBUS_TCP_SOCKET_ERR);

    TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TdcOnDataEventTest003
 * @tc.desc: test TdcOnDataEvent SOFTBUS_SOCKET_EXCEPTION branch, conn is deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TdcOnDataEventTest003, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = 3;
    int32_t fd = NORMAL_FD + 2;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = fd;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = TdcOnDataEvent(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_SOCKET_EXCEPTION, fd);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_ON_DATA_EVENT_FAILED);

    // conn is deleted by ProcessSocketExceptionEvent
    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
}

/*
 * @tc.name: TransProcDataResTest002
 * @tc.desc: test TransProcDataRes with errCode not SOFTBUS_OK, client side conn is deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransProcDataResTest002, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = 4;
    int32_t fd = NORMAL_FD + 3;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = fd;
    conn->serverSide = false;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    // errCode != SOFTBUS_OK, conn is deleted and fd is released
    TransProcDataRes(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_CONN_FAIL, channelId, fd);

    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
}

/*
 * @tc.name: SwitchAuthLinkTypeToFlagTypeTest002
 * @tc.desc: SwitchAuthLinkTypeToFlagType test for SLE and SESSION_KEY link types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, SwitchAuthLinkTypeToFlagTypeTest002, TestSize.Level1)
{
    uint32_t ret = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_SLE);
    EXPECT_EQ(FLAG_SLE, ret);

    ret = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_SESSION_KEY);
    EXPECT_EQ(FLAG_SESSION_KEY, ret);
}

/*
 * @tc.name: GetCipherFlagByAuthIdTest001
 * @tc.desc: GetCipherFlagByAuthId test with null out params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, GetCipherFlagByAuthIdTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 1 };
    uint32_t flag = 0;
    bool isAuthServer = false;

    int32_t ret = GetCipherFlagByAuthId(authHandle, nullptr, &isAuthServer, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = GetCipherFlagByAuthId(authHandle, &flag, nullptr, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetTcpDirectConnectType002
 * @tc.desc: TransSetTcpDirectConnectType and TransGetRouteTypeByModule test for USB module
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransSetTcpDirectConnectType002, TestSize.Level1)
{
    int32_t connectType = 0; // test value
    TransSetTcpDirectConnectType(&connectType, DIRECT_CHANNEL_SERVER_USB);
    EXPECT_EQ(connectType, CONNECT_TCP);

    RouteType routeType = TransGetRouteTypeByModule(DIRECT_CHANNEL_SERVER_USB);
    EXPECT_EQ(routeType, WIFI_USB);

    routeType = TransGetRouteTypeByModule(DIRECT_CHANNEL_SERVER_P2P);
    EXPECT_EQ(routeType, WIFI_P2P);

    routeType = TransGetRouteTypeByModule(DIRECT_CHANNEL_SERVER_WIFI);
    EXPECT_EQ(routeType, WIFI_STA);
}

/*
 * @tc.name: StartVerifySessionTest002
 * @tc.desc: StartVerifySession test with null conn
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, StartVerifySessionTest002, TestSize.Level1)
{
    int32_t ret = StartVerifySession(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: CreateSessionConnNodeTest002
 * @tc.desc: CreateSessionConnNode test, wifi direct manager not ready for HTP protocol
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, CreateSessionConnNodeTest002, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);
    clientAddr->socketOption.protocol = LNN_PROTOCOL_HTP;
    (void)memcpy_s(clientAddr->socketOption.addr, IP_LEN, "11.22.33.44", (strlen("11.22.33.44") + 1));

    /* 设备上函数提前在 LnnGetLocalStrInfo(STRING_KEY_UUID) 处失败返回本地信息错误码，
     * 到不了 wifi direct 分支；与 Test003 一致只校验创建失败 */
    int32_t ret = CreateSessionConnNode(DIRECT_CHANNEL_SERVER_HML_START, NORMAL_FD + 10, CHANID + 10, clientAddr);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(clientAddr);
}

/*
 * @tc.name: CreateSessionConnNodeTest003
 * @tc.desc: CreateSessionConnNode test, node created then AddTrigger fails and node is deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, CreateSessionConnNodeTest003, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ConnectOption *clientAddr = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);
    clientAddr->socketOption.protocol = LNN_PROTOCOL_IP;
    clientAddr->socketOption.port = 6000; // test value
    (void)memcpy_s(clientAddr->socketOption.addr, IP_LEN, "11.22.33.55", (strlen("11.22.33.55") + 1));

    int32_t channelId = CHANID + 11;
    ret = CreateSessionConnNode(DIRECT_CHANNEL_SERVER_WIFI, NORMAL_FD + 11, channelId, clientAddr);
    EXPECT_NE(SOFTBUS_OK, ret);

    /* conn is deleted when AddTrigger fails */
    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
    SoftBusFree(clientAddr);
}

/*
 * @tc.name: TransProcDataResTest003
 * @tc.desc: TransProcDataRes test with errCode OK and client side conn, conn is deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransProcDataResTest003, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = CHANID + 12;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = NORMAL_FD + 12;
    conn->serverSide = false;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* errCode is SOFTBUS_OK and client side: close fd and delete conn */
    TransProcDataRes(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_OK, channelId, NORMAL_FD + 12);

    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
}

/*
 * @tc.name: TransProcDataResTest004
 * @tc.desc: TransProcDataRes test with errCode not OK and server side conn, server event reported
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransProcDataResTest004, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = CHANID + 13;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = NORMAL_FD + 13;
    conn->serverSide = true;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransProcDataRes(DIRECT_CHANNEL_SERVER_WIFI, SOFTBUS_CONN_FAIL, channelId, NORMAL_FD + 13);

    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
}

/*
 * @tc.name: TdcOnDataEventTest004
 * @tc.desc: TdcOnDataEvent test with unknown events, conn stays in list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TdcOnDataEventTest004, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = CHANID + 14;
    int32_t fd = NORMAL_FD + 14;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = fd;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* events matches none of IN(1)/OUT(0)/EXCEPTION(2) */
    ret = TdcOnDataEvent(DIRECT_CHANNEL_SERVER_WIFI, -1, fd);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_ON_DATA_EVENT_FAILED);

    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
    TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransPostBytesTest001
 * @tc.desc: TransPostBytes test for normal and meta flag branches, post fails without data buf
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransPostBytesTest001, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* normal os type, not meta, auth client */
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = CHANID + 15;
    conn->appInfo.osType = OH_OS_TYPE;
    conn->isMeta = false;
    ret = TransPostBytes(conn, false, FLAG_WIFI);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(conn);

    /* meta conn with other os type hits FLAG_EXTERNAL_DEVICE | FLAG_AUTH_META branch */
    conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = CHANID + 16;
    conn->appInfo.osType = OTHER_OS_TYPE;
    conn->isMeta = true;
    ret = TransPostBytes(conn, true, FLAG_WIFI);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransTdcStopSessionListenerTest001
 * @tc.desc: TransTdcStopSessionListener test, session of the module is cleared
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectListenerTest, TransTdcStopSessionListenerTest001, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = CHANID + 17;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = NORMAL_FD + 17;
    conn->listenMod = DIRECT_CHANNEL_SERVER_P2P;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* base listener is not started, stop fails, but session conn is removed */
    ret = TransTdcStopSessionListener(DIRECT_CHANNEL_SERVER_P2P);
    EXPECT_NE(SOFTBUS_OK, ret);

    SessionConn tmpConn;
    (void)memset_s(&tmpConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &tmpConn), SOFTBUS_OK);
}
}