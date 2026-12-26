/*
 * Copyright (c) 2024-2026 Huawei Device Co., Ltd.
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
#include <gtest/gtest.h>
#include "securec.h"

#include "softbus_error_code.h"
#include "trans_auth_message.h"
#include "trans_tcp_direct_callback.h"
#include "trans_tcp_direct_p2p.h"
#include "trans_tcp_direct_p2p.c"
#include "trans_tcp_direct_p2p_test_mock.h"
#include "trans_tcp_direct_sessionconn.h"
#include "trans_event.h"
#include "softbus_hisysevt_transreporter.h"

/* 系统库 libsoftbus_dfx/libsoftbus_utils 的这三个函数内部依赖服务端运行时才注册的
 * 回调，UT 进程未注册会空调用崩溃；定义同名空实现，链接时优先于动态库符号 */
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
    *static_cast<int *>(state) = 5;
    return 0;
}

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

void SoftbusRecordOpenSessionKpi(const char *pkgName, int32_t linkType, SoftBusOpenSessionStatus isSucc,
    int64_t time)
{
    (void)pkgName;
    (void)linkType;
    (void)isSucc;
    (void)time;
}

using namespace testing;
using namespace testing::ext;

#define TEST_CHANNEL_ID 1
#define TEST_MODULE 20
#define TEST_PORT 43526
#define TEST_SEQ 123
#define TEST_LEN 20
#define TEST_FD 5
#define TEST_AUTHID 947251635
#define TEST_PID 2048
#define TEST_UID 4096
#define TEST_AUTO_CLOSE_TIME 5
#define INVALID_VALUE (-1)
#define TEST_REQ_ID 1234
#define INVALID_AUTH_LINK_TYPE 10
#define PKG_NAME_SIZE_MAX_LEN 65
#define P2P_PORT "P2P_PORT"
#define P2P_IP "P2P_IP"
#define ERR_CODE "ERR_CODE"
static char g_ip[] = "192.168.8.1";
static const char *MY_IP = "192.168.8.13";
static const char *DATA = "test_send_data";
static const char *SESSION_NAME = "com.test.trans.auth.demo";
static const char *PKGE_NAME = "dms";
static const char *TEST_SESSION_KEY = "Test_OpenHarmony";
static const char *TEST_GROUP_ID = "Test_Group_Id";
static const char *TEST_UDID = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";
static const char *TEST_UUID = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";

namespace OHOS {

class TransTcpDirectP2pMockTest : public testing::Test {
public:
    TransTcpDirectP2pMockTest()
    {}
    ~TransTcpDirectP2pMockTest()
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

void TransTcpDirectP2pMockTest::SetUpTestCase(void)
{
    IServerChannelCallBack cb = { 0 };
    cb.GetPkgNameBySessionName = TestGetPkgNameBySessionNameCb;
    cb.OnChannelOpenFailed = TestOnChannelOpenFailedCb;
    EXPECT_EQ(SOFTBUS_OK, TransTdcSetCallBack(&cb));
    // will free in TearDownTestCase
    SoftBusList *list = static_cast<SoftBusList *>(SoftBusCalloc(sizeof(SoftBusList)));
    ASSERT_TRUE(list != nullptr);
    // ClearAllHmlListener/ClearHmlListenerByUuid 持锁后会调用内部再次加锁的 StopHmlListener，
    // 默认 PTHREAD_MUTEX_NORMAL 会自死锁，故此处使用递归锁
    SoftBusMutexAttr mutexAttr = {SOFTBUS_MUTEX_RECURSIVE};
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, CreateSoftBusList).WillRepeatedly(Return(list));
    EXPECT_CALL(TcpP2pDirectMock, RegAuthTransListener).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineRegisterListener).WillOnce(Return(SOFTBUS_OK));
    ret = P2pDirectChannelInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    // will free in TearDownTestCase
    SoftBusList *SessionList = static_cast<SoftBusList *>(SoftBusCalloc(sizeof(SoftBusList)));
    ASSERT_TRUE(SessionList != nullptr);
    SoftBusMutexInit(&SessionList->lock, nullptr);
    ListInit(&SessionList->list);
    EXPECT_CALL(TcpP2pDirectMock, CreateSoftBusList).WillOnce(Return(SessionList));
    ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
}

void TransTcpDirectP2pMockTest::TearDownTestCase(void)
{
    TransSrvDataListDeinit();
    SoftBusList *list = GetSessionConnList();
    DestroySoftBusList(list);
    list = nullptr;
}

SessionConn *TestSetSessionConn()
{
    SessionConn *testConn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (testConn == nullptr) {
        return nullptr;
    }
    testConn->serverSide = true;
    testConn->appInfo.fd = TEST_FD;
    testConn->appInfo.myHandleId = TEST_AUTHID;
    testConn->appInfo.peerHandleId = TEST_AUTHID;
    testConn->appInfo.peerData.uid = TEST_UID;
    testConn->appInfo.peerData.pid = TEST_PID;
    testConn->appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    testConn->appInfo.autoCloseTime = TEST_AUTO_CLOSE_TIME;
    testConn->appInfo.peerData.port = TEST_PORT;
    testConn->appInfo.myData.dataConfig = 1;
    testConn->appInfo.fastTransDataSize = TEST_LEN;
    testConn->channelId = TEST_CHANNEL_ID;
    testConn->status = TCP_DIRECT_CHANNEL_STATUS_VERIFY_P2P;
    testConn->timeout = 0;
    testConn->req = TEST_SEQ;
    testConn->appInfo.myData.port = TEST_PORT;
    testConn->authHandle.authId = 1;
    testConn->appInfo.callingTokenId = 1;
    testConn->requestId = TEST_REQ_ID;
    testConn->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    testConn->appInfo.myData.pid = 1;
    testConn->appInfo.peerData.dataConfig = 0;
    testConn->appInfo.linkType = 1;
    testConn->appInfo.routeType = WIFI_P2P;
    testConn->appInfo.peerData.channelId = TEST_CHANNEL_ID;
    testConn->authHandle.type = AUTH_LINK_TYPE_WIFI;
    (void)memcpy_s(testConn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX,
        SESSION_NAME, (strlen(SESSION_NAME) + 1));
    (void)memcpy_s(testConn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX_LEN, PKGE_NAME, (strlen(PKGE_NAME) + 1));
    (void)memcpy_s(testConn->appInfo.peerData.sessionName,
        SESSION_NAME_SIZE_MAX, SESSION_NAME, (strlen(SESSION_NAME) + 1));
    (void)memcpy_s(testConn->appInfo.sessionKey, SESSION_KEY_LENGTH, TEST_SESSION_KEY, (strlen(TEST_SESSION_KEY) + 1));
    (void)memcpy_s(testConn->appInfo.groupId, GROUP_ID_SIZE_MAX, TEST_GROUP_ID, (strlen(TEST_GROUP_ID) + 1));
    (void)memcpy_s(testConn->appInfo.peerData.addr, IP_LEN, g_ip, (strlen(g_ip) + 1));
    (void)memcpy_s(testConn->appInfo.myData.addr, IP_LEN, g_ip, (strlen(g_ip) + 1));
    return testConn;
}

static cJSON *TestTransCreateJson(void)
{
    cJSON *json = cJSON_CreateObject();
    if (json == nullptr) {
        std::cout << "create json fail" << std::endl;
        return nullptr;
    }
    if (!AddNumberToJsonObject(json, P2P_PORT, TEST_PORT)) {
        std::cout << "add P2p port failed" << std::endl;
        cJSON_Delete(json);
        return nullptr;
    }
    if (!AddStringToJsonObject(json, P2P_IP, g_ip)) {
        std::cout << "add P2p port failed" << std::endl;
        cJSON_Delete(json);
        return nullptr;
    }
    return json;
}

/*
 * @tc.name: StartNewP2pListenerTest001
 * @tc.desc: test StartNewP2pListener
 *           Should return SOFTBUS_OK when given valid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartNewP2pListenerTest001, TestSize.Level1)
{
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    int32_t ret = StartNewP2pListener(g_ip, &port);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    StopP2pSessionListener();
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    ret = StartNewP2pListener(g_ip, &port);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillOnce(Return(SOFTBUS_OK));
    StopP2pSessionListener();
}

/*
 * @tc.name: StartNewHmlListenerTest001
 * @tc.desc: test StartNewHmlListener
 *           Should return SOFTBUS_OK when given valid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartNewHmlListenerTest001, TestSize.Level1)
{
    ListenerModule moudleType;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    int32_t ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_IP, &port, &moudleType);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: StartHmlListenerTest001
 * @tc.desc: test StartHmlListener
 *           Should return SOFTBUS_OK when given valid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartHmlListenerTest001, TestSize.Level1)
{
    ListenerModule moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    int32_t ret = StartHmlListener(g_ip, &port, TEST_UDID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = StartHmlListener(g_ip, &port, TEST_UDID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    StopHmlListener(moudleType);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillOnce(Return(SOFTBUS_OK));
    StopHmlListener(moudleType);
}

/*
 * @tc.name: GetModuleByHmlIpTest001
 * @tc.desc: test GetModuleByHmlIp
 *           Should return SOFTBUS_OK when given valid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, GetModuleByHmlIpTest001, TestSize.Level1)
{
    ListenerModule moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    int32_t ret = StartHmlListener(g_ip, &port, TEST_UDID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    moudleType = GetModuleByHmlIp(nullptr);
    EXPECT_EQ(UNUSE_BUTT, moudleType);
    moudleType = GetModuleByHmlIp(g_ip);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_HML_START, moudleType);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillOnce(Return(SOFTBUS_OK));
    StopHmlListener(moudleType);
    ClearHmlListenerByUuid(nullptr);
    ClearHmlListenerByUuid(TEST_UDID);
}

/*
 * @tc.name: StartP2pListenerTest001
 * @tc.desc: test StartP2pListener
 *           Should return SOFTBUS_OK when given valid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartP2pListenerTest001, TestSize.Level1)
{
    int32_t port = TEST_PORT;
    int32_t ret = StartP2pListener(nullptr, &port, TEST_UUID);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(port));
    ret = StartP2pListener(g_ip, &port, TEST_UUID);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = StartP2pListener(g_ip, &port, TEST_UUID);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(port));
    ret = StartP2pListener(g_ip, &port, TEST_UUID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SendAuthDataTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when SendAuthData return SOFTBUS_OK
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM
 *           when AuthPostTransData return SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, SendAuthDataTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int32_t module = TEST_MODULE;
    int32_t flag = 1;
    int64_t seq = TEST_SEQ;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = SendAuthData(authHandle, module, flag, seq, DATA);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    ret = SendAuthData(authHandle, module, flag, seq, DATA);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: VerifyP2pTest001
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR
 *           when VerifyP2pPack return nullptr
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM
 *           when AuthPostTransData return SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, VerifyP2pTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int64_t seq = TEST_SEQ;
    int32_t port = TEST_PORT;
    // will free in VerifyP2p
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(nullptr));
    VerifyP2pInfo info;
    info.myIp = g_ip;
    info.peerIp = g_ip;
    info.myPort = port;
    info.protocol = LNN_PROTOCOL_IP;
    int32_t ret = VerifyP2p(authHandle, seq, &info);
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = VerifyP2p(authHandle, seq, &info);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    // will free in VerifyP2p
    char *testData = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(testData != nullptr);
    (void)memcpy_s(testData, TEST_LEN, DATA, TEST_LEN);
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(testData));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    ret = VerifyP2p(authHandle, seq, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnAuthConnOpenedTest001
 * @tc.desc: Test OnAuthConnOpened
 *           use different parameter types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnAuthConnOpenedTest001, TestSize.Level1)
{
    uint32_t requestId = TEST_REQ_ID;
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    int32_t reason = SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED;
    OnAuthConnOpened(requestId, authHandle);
    authHandle.type = INVALID_AUTH_LINK_TYPE;
    OnAuthConnOpened(requestId, authHandle);
    authHandle.type = AUTH_LINK_TYPE_WIFI;
    OnAuthConnOpened(requestId, authHandle);
    OnAuthConnOpenFailed(requestId, reason);
    // will free in OnAuthConnOpened--VerifyP2p
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);

    // will free in TearDownTestCase--GetSessionConnList--DestroySoftBusList
    SoftBusList *SessionList = static_cast<SoftBusList *>(SoftBusCalloc(sizeof(SoftBusList)));
    ASSERT_TRUE(SessionList != nullptr);
    SoftBusMutexInit(&SessionList->lock, nullptr);
    ListInit(&SessionList->list);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, CreateSoftBusList).WillOnce(Return(SessionList));
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    OnAuthConnOpened(requestId, authHandle);
    OnAuthConnOpenFailed(requestId, reason);
    // will free in OnAuthConnOpened--OnChannelOpenFail--TransDelSessionConnById
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillRepeatedly(Return(SOFTBUS_OK));
    OnAuthConnOpenFailed(requestId, reason);

    // will free in OnAuthConnOpened--OnChannelOpenFail--TransDelSessionConnById
    SessionConn *testConn = TestSetSessionConn();
    ASSERT_TRUE(testConn != nullptr);
    ret = TransTdcAddSessionConn(testConn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillRepeatedly(Return(SOFTBUS_OK));
    OnAuthConnOpened(requestId, authHandle);

    
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(nullptr));
    OnAuthConnOpened(requestId, authHandle);
}

/*
 * @tc.name: OpenAuthConnTest001
 * @tc.desc: Should return SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED
 *           when AuthOpenConn return error
 * @tc.desc: Should return SOFTBUS_OK
 *           when AuthOpenConn return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenAuthConnTest001, TestSize.Level1)
{
    uint32_t reqId = TEST_REQ_ID;
    bool isMeta = false;
    ConnectType type = CONNECT_HML;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = OpenAuthConn(g_ip, reqId, isMeta, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    ret = OpenAuthConn(g_ip, reqId, isMeta, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = CONNECT_P2P;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenAuthConn(g_ip, reqId, isMeta, type);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
}

/*
 * @tc.name: PackAndSendVerifyP2pRspTest001
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR
 *           when VerifyP2pPack return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, PackAndSendVerifyP2pRspTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    int64_t seq = TEST_SEQ;
    int32_t port = TEST_PORT;
    bool isAuthLink = false;
    // will free in PackAndSendVerifyP2pRsp
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);

    VerifyP2pInfo info;
    info.myIp = g_ip;
    info.myPort = port;
    info.protocol = LNN_PROTOCOL_IP;

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(nullptr));
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPackError).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_NOT_FIND));
    int32_t ret = PackAndSendVerifyP2pRsp(&info, seq, isAuthLink, authHandle);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    isAuthLink = true;
    char *testData = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(testData != nullptr);
    (void)memcpy_s(testData, TEST_LEN, DATA, TEST_LEN);
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(nullptr));
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPackError).WillOnce(Return(testData));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    ret = PackAndSendVerifyP2pRsp(&info, seq, isAuthLink, authHandle);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: PackAndSendVerifyP2pRspTest002
 * @tc.desc: Should return SOFTBUS_OK
 *           when AuthPostTransData return SOFTBUS_OK
 * @tc.desc: Should return SOFTBUS_NOT_FIND
 *           when TransProxyPipelineSendMessage return SOFTBUS_NOT_FIND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, PackAndSendVerifyP2pRspTest002, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    int64_t seq = TEST_SEQ;
    int32_t port = TEST_PORT;
    bool isAuthLink = false;
    // will free in PackAndSendVerifyP2pRsp
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);
    char *newData = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(newData != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);

    VerifyP2pInfo info;
    info.myIp = g_ip;
    info.myPort = port;
    info.protocol = LNN_PROTOCOL_IP;

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_NOT_FIND));
    int32_t ret = PackAndSendVerifyP2pRsp(&info, seq, isAuthLink, authHandle);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    isAuthLink = true;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(newData));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    ret = PackAndSendVerifyP2pRsp(&info, seq, isAuthLink, authHandle);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnVerifyP2pRequestTest001
 * @tc.desc: Should return SOFTBUS_TRANS_GET_P2P_INFO_FAILED
 *           when TransProxyPipelineSendMessage return error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pRequestTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    int64_t seq = TEST_SEQ;
    bool isAuthLink = false;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    // will free in VerifyP2pPackError
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);

    int32_t ret = OnVerifyP2pRequest(authHandle, seq, json, isAuthLink);
    EXPECT_EQ(SOFTBUS_NOT_IMPLEMENT, ret);

    cJSON_Delete(json);
}

/*
 * @tc.name: ConnectSocketDirectPeerTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when ConnOpenClientSocket return SOFTBUS_OK
 * @tc.desc: Should return error
 *           when ConnOpenClientSocket return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, ConnectSocketDirectPeerTest001, TestSize.Level1)
{
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillOnce(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    int32_t ret = ConnectSocketDirectPeer(g_ip, TEST_PORT, MY_IP, 0);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillOnce(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(SOFTBUS_OK));
    ret = ConnectSocketDirectPeer(g_ip, TEST_PORT, MY_IP, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: AddHmlTriggerTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when ConnOpenClientSocket return SOFTBUS_OK
 * @tc.desc: Should return error
 *           when ConnOpenClientSocket return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, AddHmlTriggerTest001, TestSize.Level1)
{
    int32_t port = TEST_PORT;
    int32_t fd = TEST_FD;
    int64_t seq = TEST_SEQ;
    int32_t ret = AddHmlTrigger(fd, g_ip, seq, port, TEST_UDID);
    EXPECT_EQ(SOFTBUS_TRANS_ADD_HML_TRIGGER_FAILED, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    ret = StartHmlListener(g_ip, &port, TEST_UDID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_NO_INIT));
    ret = AddHmlTrigger(fd, g_ip, seq, port, TEST_UDID);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_OK));
    ret = AddHmlTrigger(fd, g_ip, seq, port, TEST_UDID);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_OK));
    ret = AddHmlTrigger(fd, g_ip, seq, port, TEST_UDID);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: AddP2pOrHmlTriggerTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when AddTrigger return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, AddP2pOrHmlTriggerTest001, TestSize.Level1)
{
    int32_t fd = TEST_FD;
    int64_t seq = TEST_SEQ;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillOnce(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = AddP2pOrHmlTrigger(fd, g_ip, seq, 0, nullptr);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnVerifyP2pReplyTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when AddTrigger return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest001, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    // will free in OnVerifyP2pReply---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *testConn = TestSetSessionConn();
    ASSERT_TRUE(testConn != nullptr);
    int32_t ret = TransTdcAddSessionConn(testConn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_TRANS_VERIFY_P2P_FAILED, ret);

    // will free in OnVerifyP2pReply---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *newConn = TestSetSessionConn();
    ASSERT_TRUE(newConn != nullptr);
    ret = TransTdcAddSessionConn(newConn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(1));
    EXPECT_CALL(TcpP2pDirectMock, TransSrvAddDataBufNode).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_TRANS_VERIFY_P2P_FAILED, ret);

    // will free in OnVerifyP2pReply---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    cJSON *testJson = cJSON_CreateObject();
    ret = OnVerifyP2pReply(authId, seq, testJson);
    EXPECT_EQ(SOFTBUS_TRANS_VERIFY_P2P_FAILED, ret);

    cJSON_Delete(json);
    cJSON_Delete(testJson);
}

/*
 * @tc.name: OnVerifyP2pReplyTest002
 * @tc.desc: Should return SOFTBUS_OK
 *           when AddTrigger return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest002, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    // will free in OnVerifyP2pReply---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *NewConn = TestSetSessionConn();
    ASSERT_TRUE(NewConn != nullptr);
    int32_t ret = TransTdcAddSessionConn(NewConn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(1));
    EXPECT_CALL(TcpP2pDirectMock, TransSrvAddDataBufNode).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_TRANS_VERIFY_P2P_FAILED, ret);

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillRepeatedly(Return(SOFTBUS_OK));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_NE(SOFTBUS_INVALID_PARAM, ret);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnAuthDataRecvTest001
 * @tc.desc: Test OnAuthDataRecv
 *           use the wrong parms or normal parms
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnAuthDataRecvTest001, TestSize.Level1)
{
    // will free in OnAuthDataRecv
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = nullptr;
    data->len = 0;
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    OnAuthDataRecv(authHandle, nullptr);
    OnAuthDataRecv(authHandle, data);
    data->data = (const uint8_t *)str;
    OnAuthDataRecv(authHandle, data);
    data->len = TEST_LEN;
    OnAuthDataRecv(authHandle, data);
    authHandle.type = INVALID_AUTH_LINK_TYPE;
    OnAuthDataRecv(authHandle, data);
    authHandle.type = AUTH_LINK_TYPE_WIFI;
    OnAuthDataRecv(authHandle, data);
    data->module = MODULE_P2P_LISTEN;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(nullptr));
    OnAuthDataRecv(authHandle, data);
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(json));
    OnAuthDataRecv(authHandle, data);
}

/*
 * @tc.name: OnAuthChannelCloseTest001
 * @tc.desc: Should return SOFTBUS_OK
 *           when AddTrigger return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnAuthChannelCloseTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    OnAuthChannelClose(authHandle);
    OnAuthChannelClose(authHandle);
}

/*
 * @tc.name: OpenNewAuthConnTest001
 * @tc.desc: Should return SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED
 *           when AuthOpenConn return error
 * @tc.desc: Should return SOFTBUS_OK
 *           when AuthOpenConn return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenNewAuthConnTest001, TestSize.Level1)
{
    ConnectType type = CONNECT_HML;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = OpenNewAuthConn(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = CONNECT_P2P;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenNewAuthConn(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
    (void)TransDelSessionConnById(conn->channelId);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: OnP2pVerifyMsgReceivedTest001
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           use the wrong parms or normal parms
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnP2pVerifyMsgReceivedTest001, TestSize.Level1)
{
    cJSON *json = cJSON_CreateObject();
    ASSERT_TRUE(json != nullptr);
    cJSON *testJson = cJSON_CreateObject();
    ASSERT_TRUE(testJson != nullptr);
    cJSON *newJson = cJSON_CreateObject();
    ASSERT_TRUE(newJson != nullptr);
    int64_t msgType = P2P_VERIFY_REQUEST;
    char *data = reinterpret_cast<char *>(&msgType);
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t len = 1;
    OnP2pVerifyMsgReceived(channelId, nullptr, len);
    OnP2pVerifyMsgReceived(channelId, data, len);
    len = TEST_LEN;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(nullptr));
    OnP2pVerifyMsgReceived(channelId, data, len);
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(json));
    OnP2pVerifyMsgReceived(channelId, data, len);
    msgType = P2P_VERIFY_REPLY;
    data = reinterpret_cast<char *>(&msgType);
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(testJson));
    OnP2pVerifyMsgReceived(channelId, data, len);
    msgType = INVALID_AUTH_LINK_TYPE;
    data = reinterpret_cast<char *>(&msgType);
    EXPECT_CALL(TcpP2pDirectMock, cJSON_ParseWithLength).WillRepeatedly(Return(newJson));
    OnP2pVerifyMsgReceived(channelId, data, len);
}

/*
 * @tc.name: StartVerifyP2pInfoTest001
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           when TransProxyPipelineGetChannelIdByNetworkId return INVALID_CHANNEL_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_HML;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    uint32_t reqId = TEST_REQ_ID;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId).
        WillRepeatedly(Return(INVALID_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGenRequestId).WillRepeatedly(Return(reqId));
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = CONNECT_P2P_REUSE;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartVerifyP2pInfoTest002
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           when TransProxyPipelineGetChannelIdByNetworkId return VALID_CHANNEL_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_HML;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId).
        WillRepeatedly(Return(TEST_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyReuseByChannelId).WillOnce(Return(SOFTBUS_NO_INIT));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    EXPECT_CALL(TcpP2pDirectMock, TransProxyReuseByChannelId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineCloseChannelDelay).WillRepeatedly(Return(SOFTBUS_OK));
    ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartVerifyP2pInfoTest003
 * @tc.desc: Test StartVerifyP2pInfo
 *           use the wrong parms or normal parms
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_P2P_REUSE;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId).WillOnce(Return(INVALID_CHANNEL_ID));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartVerifyP2pInfoTest004
 * @tc.desc: Test StartVerifyP2pInfo
 *           use the wrong parms or normal parms
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest004, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_HML;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId).WillOnce(Return(INVALID_CHANNEL_ID));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartVerifyP2pInfoTest005
 * @tc.desc: Test StartVerifyP2pInfo
 *           use the wrong parms or normal parms
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest005, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_HML;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId).WillOnce(Return(TEST_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyReuseByChannelId).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: BuildSessionConnTest001
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           when TransProxyPipelineGetChannelIdByNetworkId return VALID_CHANNEL_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, BuildSessionConnTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, CreateNewSessinConn).WillOnce(Return(nullptr));
    int32_t ret = BuildSessionConn(appInfo, &conn);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
    appInfo->fastTransData = nullptr;
    EXPECT_CALL(TcpP2pDirectMock, CreateNewSessinConn).WillRepeatedly(Return(conn));
    ret = BuildSessionConn(appInfo, &conn);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);

    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartTransP2pDirectListenerTest001
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           when TransProxyPipelineGetChannelIdByNetworkId return VALID_CHANNEL_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartTransP2pDirectListenerTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectType type = CONNECT_HML;
    int32_t port = TEST_PORT;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    (void)memcpy_s(appInfo->peerData.deviceId, DEVICE_ID_SIZE_MAX, TEST_UUID, sizeof(TEST_UUID));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(port));
    int32_t ret = StartTransP2pDirectListener(type, conn, appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = CONNECT_P2P;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(port));
    ret = StartTransP2pDirectListener(type, conn, appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    ret = StartTransP2pDirectListener(type, conn, appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    ret = StartTransP2pDirectListener(type, conn, appInfo, true);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: OpenP2pDirectChannelTest001
 * @tc.desc: Test OnP2pVerifyMsgReceived
 *           when TransProxyPipelineGetChannelIdByNetworkId return VALID_CHANNEL_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenP2pDirectChannelTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ConnectOption *connInfo = static_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connInfo != nullptr);
    connInfo->type = CONNECT_TCP;
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    uint8_t *fastTransData = static_cast<uint8_t *>(SoftBusCalloc(appInfo->fastTransDataSize));
    ASSERT_TRUE(fastTransData != nullptr);
    appInfo->fastTransData = fastTransData;
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t ret = OpenP2pDirectChannel(appInfo, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = OpenP2pDirectChannel(nullptr, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = OpenP2pDirectChannel(appInfo, nullptr, &channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = OpenP2pDirectChannel(appInfo, connInfo, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    connInfo->type = CONNECT_P2P_REUSE;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, CreateNewSessinConn).WillRepeatedly(Return(nullptr));
    ret = OpenP2pDirectChannel(appInfo, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
    connInfo->type = CONNECT_HML;
    ret = OpenP2pDirectChannel(appInfo, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
    connInfo->type = CONNECT_P2P;
    ret = OpenP2pDirectChannel(appInfo, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);

    EXPECT_CALL(TcpP2pDirectMock, CreateNewSessinConn).WillRepeatedly(Return(conn));
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    ret = OpenP2pDirectChannel(appInfo, connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);

    FreeFastTransData(appInfo);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransStartTimeSyncTest003
 * @tc.desc: Should return SOFTBUS_OK without time sync when isFlashLight is true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransStartTimeSyncTest003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.isFlashLight = true;
    conn->appInfo.isLowLatency = true;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;

    int32_t ret = TransStartTimeSync(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransStartTimeSyncTest004
 * @tc.desc: Should return SOFTBUS_OK without time sync when isLowLatency is false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransStartTimeSyncTest004, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.isFlashLight = false;
    conn->appInfo.isLowLatency = false;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;

    int32_t ret = TransStartTimeSync(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransStartTimeSyncTest005
 * @tc.desc: Should return SOFTBUS_OK without time sync when businessType is not BUSINESS_TYPE_BYTE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransStartTimeSyncTest005, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.isFlashLight = false;
    conn->appInfo.isLowLatency = true;
    conn->appInfo.businessType = BUSINESS_TYPE_MESSAGE;

    int32_t ret = TransStartTimeSync(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransStartTimeSyncTest006
 * @tc.desc: Should return SOFTBUS_OK without time sync when my addr is not hml addr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransStartTimeSyncTest006, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.isFlashLight = false;
    conn->appInfo.isLowLatency = true;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillOnce(Return(false));
    int32_t ret = TransStartTimeSync(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: StartNewHmlListenerTest002
 * @tc.desc: Should return SOFTBUS_OK and set moudleType DIRECT_LOWLATENCY
 *           when protocol is LNN_PROTOCOL_HTP
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartNewHmlListenerTest002, TestSize.Level1)
{
    ListenerModule moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(TEST_PORT));
    // 设备上真实 getLocalAndRemoteMacByLocalIp 查询测试 g_ip 会失败，临时置空以跳过 MAC 查询，用例结束恢复
    struct WifiDirectManager *mgr = GetWifiDirectManager();
    ASSERT_TRUE(mgr != nullptr);
    auto savedGetMac = mgr->getLocalAndRemoteMacByLocalIp;
    mgr->getLocalAndRemoteMacByLocalIp = nullptr;
    int32_t ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_HTP, &port, &moudleType);
    mgr->getLocalAndRemoteMacByLocalIp = savedGetMac;
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_PORT, port);
    EXPECT_EQ(DIRECT_LOWLATENCY, moudleType);
}

/*
 * @tc.name: StartNewHmlListenerTest003
 * @tc.desc: Should return SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED
 *           when start htp hml listener fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartNewHmlListenerTest003, TestSize.Level1)
{
    ListenerModule moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(SOFTBUS_NO_INIT));
    // 设备上真实 getLocalAndRemoteMacByLocalIp 查询测试 g_ip 会失败，临时置空以跳过 MAC 查询，用例结束恢复
    struct WifiDirectManager *mgr = GetWifiDirectManager();
    ASSERT_TRUE(mgr != nullptr);
    auto savedGetMac = mgr->getLocalAndRemoteMacByLocalIp;
    mgr->getLocalAndRemoteMacByLocalIp = nullptr;
    int32_t ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_HTP, &port, &moudleType);
    mgr->getLocalAndRemoteMacByLocalIp = savedGetMac;
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);
}

/*
 * @tc.name: StartNewHmlListenerTest004
 * @tc.desc: Should retry every hml listener module and return result
 *           when protocol is not LNN_PROTOCOL_HTP
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartNewHmlListenerTest004, TestSize.Level1)
{
    ListenerModule moudleType = UNUSE_BUTT;
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener)
        .WillOnce(Return(SOFTBUS_NO_INIT))
        .WillOnce(Return(TEST_PORT));
    int32_t ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_IP, &port, &moudleType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_PORT, port);
    EXPECT_EQ((ListenerModule)(DIRECT_CHANNEL_SERVER_HML_START + 1), moudleType);

    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_IP, &port, &moudleType);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);
}

/*
 * @tc.name: StartP2pListenerTest002
 * @tc.desc: Should return failed or ok when start p2p listener with different addr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartP2pListenerTest002, TestSize.Level1)
{
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = StartP2pListener(g_ip, &port, TEST_UUID);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(SOFTBUS_NO_INIT));
    int32_t newPort = TEST_PORT;
    ret = StartP2pListener(MY_IP, &newPort, TEST_UUID);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);

    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    newPort = TEST_PORT;
    ret = StartP2pListener(g_ip, &newPort, TEST_UUID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnAuthConnOpenedTest002
 * @tc.desc: Should call OnChannelOpenFail when copy my addr fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnAuthConnOpenedTest002, TestSize.Level1)
{
    uint32_t requestId = TEST_REQ_ID + 1;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    // will free in OnAuthConnOpened---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->requestId = requestId;
    (void)memset_s(conn->appInfo.myData.addr, IP_LEN, 'a', IP_LEN);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillOnce(Return(SOFTBUS_OK));
    OnAuthConnOpened(requestId, authHandle);
}

/*
 * @tc.name: OpenAuthConnTest002
 * @tc.desc: Should return ok or failed when open auth conn with p2p or tcp type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenAuthConnTest002, TestSize.Level1)
{
    uint32_t reqId = TEST_REQ_ID;
    bool isMeta = false;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = OpenAuthConn(g_ip, reqId, isMeta, CONNECT_P2P);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenAuthConn(g_ip, reqId, isMeta, CONNECT_TCP);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
}

/*
 * @tc.name: SendVerifyP2pFailRspTest001
 * @tc.desc: Should return directly when pack error fail, and send rsp by auth link or pipeline
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, SendVerifyP2pFailRspTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int64_t seq = TEST_SEQ;
    int32_t code = 0;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPackError).WillOnce(Return(nullptr));
    SendVerifyP2pFailRsp(authHandle, seq, code, SOFTBUS_INVALID_PARAM, DATA, true);

    // will free in SendVerifyP2pFailRsp
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    ASSERT_TRUE(EOK == memcpy_s(data, TEST_LEN, DATA, TEST_LEN));
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPackError).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    SendVerifyP2pFailRsp(authHandle, seq, code, SOFTBUS_INVALID_PARAM, DATA, true);

    // will free in SendVerifyP2pFailRsp
    char *newData = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(newData != nullptr);
    ASSERT_TRUE(EOK == memcpy_s(newData, TEST_LEN, DATA, TEST_LEN));
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPackError).WillOnce(Return(newData));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_OK));
    SendVerifyP2pFailRsp(authHandle, seq, code, SOFTBUS_INVALID_PARAM, DATA, false);
}

/*
 * @tc.name: OnVerifyP2pReplyTest003
 * @tc.desc: Should return SOFTBUS_NOT_FIND when session conn not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest003, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ + 1;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnVerifyP2pReplyTest004
 * @tc.desc: Should return SOFTBUS_OK and degrade htp to g_ip when reply json protocol is g_ip
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest004, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ + 2;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    // will free in test
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->req = seq;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(TEST_FD));
    EXPECT_CALL(TcpP2pDirectMock, TransSrvAddDataBufNode).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnVerifyP2pReplyTest005
 * @tc.desc: Should return SOFTBUS_OK and stop mintp hml listener when peer not support mintp
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest005, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ + 3;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    // will free in test
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->req = seq;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    // add hml listener item matching conn, will free in OnVerifyP2pReply---StopHmlListener
    HmlListenerInfo *item = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item != nullptr);
    item->moudleType = conn->listenMod;
    item->protocol = conn->appInfo.fdProtocol;
    item->myPort = TEST_PORT;
    ASSERT_TRUE(EOK == memcpy_s(item->myIp, IP_LEN, g_ip, strlen(g_ip) + 1));
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListTailInsert(&g_hmlListenerList->list, &item->node);
    g_hmlListenerList->cnt++;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(TEST_FD));
    EXPECT_CALL(TcpP2pDirectMock, TransSrvAddDataBufNode).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnVerifyP2pReplyTest006
 * @tc.desc: Should return SOFTBUS_TRANS_VERIFY_P2P_FAILED when copy peer network id fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OnVerifyP2pReplyTest006, TestSize.Level1)
{
    int64_t authId = 1;
    int64_t seq = TEST_SEQ + 4;
    cJSON *json = TestTransCreateJson();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(TEST_CHANNEL_ID);
    // will free in OnVerifyP2pReply---OnChannelOpenFail---TransDelSessionConnById
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->req = seq;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_IP;
    (void)memset_s(conn->appInfo.peerNetWorkId, DEVICE_ID_SIZE_MAX, 'a', DEVICE_ID_SIZE_MAX);
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(TEST_FD));
    EXPECT_CALL(TcpP2pDirectMock, NotifyChannelOpenFailed).WillOnce(Return(SOFTBUS_OK));
    ret = OnVerifyP2pReply(authId, seq, json);
    EXPECT_EQ(SOFTBUS_TRANS_VERIFY_P2P_FAILED, ret);
    cJSON_Delete(json);
}

/*
 * @tc.name: StartTransP2pDirectListenerTest002
 * @tc.desc: Should return SOFTBUS_OK when start listener with mintp, lowlatency,
 *           flashlight and hml connect type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartTransP2pDirectListenerTest002, TestSize.Level1)
{
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));

    // isFlashLight 场景 HTP 降级前会查真实 getLocalAndRemoteMacByLocalIp（设备上对测试 g_ip 失败），
    // 临时置空以跳过 MAC 查询，用例结束恢复
    struct WifiDirectManager *mgr = GetWifiDirectManager();
    ASSERT_TRUE(mgr != nullptr);
    auto savedGetMac = mgr->getLocalAndRemoteMacByLocalIp;
    mgr->getLocalAndRemoteMacByLocalIp = nullptr;

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    conn->appInfo.osType = OH_OS_TYPE;
    int32_t ret = StartTransP2pDirectListener(CONNECT_P2P, conn, &conn->appInfo, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);

    conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    conn->appInfo.osType = OH_OS_TYPE;
    conn->appInfo.isLowLatency = true;
    port = TEST_PORT;
    ret = StartTransP2pDirectListener(CONNECT_P2P, conn, &conn->appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);
    SoftBusFree(conn);

    conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.isFlashLight = true;
    port = TEST_PORT;
    ret = StartTransP2pDirectListener(CONNECT_P2P, conn, &conn->appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);

    conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    port = TEST_PORT;
    ret = StartTransP2pDirectListener(CONNECT_HML, conn, &conn->appInfo, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);

    mgr->getLocalAndRemoteMacByLocalIp = savedGetMac;
    ClearAllHmlListener();
}

/*
 * @tc.name: ConnectSocketByProtocolTest001
 * @tc.desc: Should return fd and set fdProtocol by protocol when connect socket
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, ConnectSocketByProtocolTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    VerifyP2pInfo info = { 0 };
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, ConnOpenClientSocket).WillRepeatedly(Return(TEST_FD));
    int32_t fd = ConnectSocketByProtocol(nullptr, conn);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, fd);
    fd = ConnectSocketByProtocol(&info, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, fd);

    /* 设备上 GetWifiDirectManager()->getLocalAndRemoteMacByRemoteIp 对测试 g_ip 查询失败，
     * 会导致 HTP 分支提前返回 SOFTBUS_TRANS_GET_P2P_INFO_FAILED，临时置空该函数指针走直连逻辑 */
    struct WifiDirectManager *mgr = GetWifiDirectManager();
    ASSERT_TRUE(mgr != nullptr);
    auto savedGetRemoteMac = mgr->getLocalAndRemoteMacByRemoteIp;
    mgr->getLocalAndRemoteMacByRemoteIp = nullptr;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    fd = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(TEST_FD, fd);
    EXPECT_EQ(LNN_PROTOCOL_HTP, conn->appInfo.fdProtocol);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_IP;
    conn->appInfo.isLowLatency = true;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    info.protocol = LNN_PROTOCOL_DETTP;
    fd = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(TEST_FD, fd);
    EXPECT_EQ(LNN_PROTOCOL_DETTP, conn->appInfo.fdProtocol);

    conn->appInfo.isLowLatency = false;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    fd = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(TEST_FD, fd);
    EXPECT_EQ(LNN_PROTOCOL_MINTP, conn->appInfo.fdProtocol);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_IP;
    fd = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(TEST_FD, fd);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);
    mgr->getLocalAndRemoteMacByRemoteIp = savedGetRemoteMac;
    SoftBusFree(conn);
}

/*
 * @tc.name: CheckNeedStopMintpTest001
 * @tc.desc: Should return false or true by hml listener list when check need stop mintp
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, CheckNeedStopMintpTest001, TestSize.Level1)
{
    EXPECT_EQ(false, CheckNeedStopMintp(nullptr));
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    EXPECT_EQ(false, CheckNeedStopMintp(conn));

    HmlListenerInfo *item = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item != nullptr);
    item->moudleType = conn->listenMod;
    item->protocol = conn->appInfo.fdProtocol;
    item->myPort = TEST_PORT;
    ASSERT_TRUE(EOK == memcpy_s(item->myIp, IP_LEN, g_ip, strlen(g_ip) + 1));
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListTailInsert(&g_hmlListenerList->list, &item->node);
    g_hmlListenerList->cnt++;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    EXPECT_EQ(true, CheckNeedStopMintp(conn));

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListDelete(&item->node);
    g_hmlListenerList->cnt--;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    SoftBusFree(item);
    SoftBusFree(conn);
}

/*
 * @tc.name: DegradeToTcpListenerTest001
 * @tc.desc: Should degrade htp or mintp protocol to g_ip when peer not support
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, DegradeToTcpListenerTest001, TestSize.Level1)
{
    VerifyP2pInfo info = { 0 };
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    DegradeToTcpListener(nullptr, conn);
    DegradeToTcpListener(&info, nullptr);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    conn->appInfo.isFlashLight = true;
    info.protocol = LNN_PROTOCOL_IP;
    DegradeToTcpListener(&info, conn);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);
    EXPECT_EQ(false, conn->appInfo.isFlashLight);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    info.isMinTp = false;
    DegradeToTcpListener(&info, conn);
    EXPECT_EQ(LNN_PROTOCOL_IP, conn->appInfo.fdProtocol);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    info.isMinTp = true;
    DegradeToTcpListener(&info, conn);
    EXPECT_EQ(LNN_PROTOCOL_MINTP, conn->appInfo.fdProtocol);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    info.protocol = LNN_PROTOCOL_HTP;
    info.isMinTp = false;
    DegradeToTcpListener(&info, conn);
    EXPECT_EQ(LNN_PROTOCOL_HTP, conn->appInfo.fdProtocol);
    SoftBusFree(conn);
}

/*
 * @tc.name: UpdateHmlModuleTest001
 * @tc.desc: Should return directly when param invalid or g_ip is not hml addr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, UpdateHmlModuleTest001, TestSize.Level1)
{
    ListenerModule listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    UpdateHmlModule(nullptr, TEST_UDID, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);
    UpdateHmlModule(g_ip, nullptr, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);
    UpdateHmlModule(g_ip, TEST_UDID, nullptr);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);
    UpdateHmlModule(g_ip, TEST_UDID, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);
}

/*
 * @tc.name: UpdateHmlModuleTest002
 * @tc.desc: Should set listenMod when hml listener match, keep when not match
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, UpdateHmlModuleTest002, TestSize.Level1)
{
    const char *otherUuid = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF01";
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    HmlListenerInfo *item = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item != nullptr);
    item->moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    item->protocol = LNN_PROTOCOL_IP;
    item->myPort = TEST_PORT;
    ASSERT_TRUE(EOK == memcpy_s(item->myIp, IP_LEN, g_ip, strlen(g_ip) + 1));
    ASSERT_TRUE(EOK == memcpy_s(item->peerUuid, UUID_BUF_LEN, TEST_UDID, strlen(TEST_UDID) + 1));
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListTailInsert(&g_hmlListenerList->list, &item->node);
    g_hmlListenerList->cnt++;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);

    ListenerModule listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    UpdateHmlModule(g_ip, TEST_UDID, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_HML_START, listenMod);

    listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    UpdateHmlModule(MY_IP, TEST_UDID, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);

    listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    UpdateHmlModule(g_ip, otherUuid, &listenMod);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_WIFI, listenMod);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListDelete(&item->node);
    g_hmlListenerList->cnt--;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    SoftBusFree(item);
}

/*
 * @tc.name: StopP2pListenerByRemoteUuidTest001
 * @tc.desc: test StopP2pListenerByRemoteUuid
 *           Should return directly when given nullptr
 *           Should delete matched node and clear session info when list becomes empty
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StopP2pListenerByRemoteUuidTest001, TestSize.Level1)
{
    /* reset to a known state: clear nodes left by previous cases */
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_p2pSessionInfo.peerDeviceInfoList->lock));
    P2pListenerInfo *preItem = NULL;
    P2pListenerInfo *preNext = NULL;
    LIST_FOR_EACH_ENTRY_SAFE(preItem, preNext, &g_p2pSessionInfo.peerDeviceInfoList->list, P2pListenerInfo, node) {
        ListDelete(&preItem->node);
        SoftBusFree(preItem);
    }
    g_p2pSessionInfo.peerDeviceInfoList->cnt = 0;
    (void)SoftBusMutexUnlock(&g_p2pSessionInfo.peerDeviceInfoList->lock);
    g_p2pSessionInfo.p2pSessionPort = -1;
    StopP2pListenerByRemoteUuid(nullptr);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    /* empty list branch: stop p2p session listener and clear session info */
    StopP2pListenerByRemoteUuid(TEST_UUID);
    /* add two nodes then delete one by one */
    P2pListenerInfo *item1 = static_cast<P2pListenerInfo *>(SoftBusCalloc(sizeof(P2pListenerInfo)));
    ASSERT_TRUE(item1 != nullptr);
    P2pListenerInfo *item2 = static_cast<P2pListenerInfo *>(SoftBusCalloc(sizeof(P2pListenerInfo)));
    ASSERT_TRUE(item2 != nullptr);
    ASSERT_EQ(EOK, strcpy_s(item1->peerUuid, UUID_BUF_LEN, TEST_UUID));
    ASSERT_EQ(EOK, strcpy_s(item2->peerUuid, UUID_BUF_LEN, TEST_UDID));
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_p2pSessionInfo.peerDeviceInfoList->lock));
    ListAdd(&g_p2pSessionInfo.peerDeviceInfoList->list, &item1->node);
    ListAdd(&g_p2pSessionInfo.peerDeviceInfoList->list, &item2->node);
    g_p2pSessionInfo.peerDeviceInfoList->cnt += 2;
    (void)SoftBusMutexUnlock(&g_p2pSessionInfo.peerDeviceInfoList->lock);
    int32_t cntBefore = g_p2pSessionInfo.peerDeviceInfoList->cnt;
    /* not found branch */
    StopP2pListenerByRemoteUuid("uuid-not-exist-xxxx");
    EXPECT_EQ(cntBefore, g_p2pSessionInfo.peerDeviceInfoList->cnt);
    StopP2pListenerByRemoteUuid(TEST_UUID);
    EXPECT_EQ(cntBefore - 1, g_p2pSessionInfo.peerDeviceInfoList->cnt);
    StopP2pListenerByRemoteUuid(TEST_UDID);
    EXPECT_EQ(0, g_p2pSessionInfo.peerDeviceInfoList->cnt);
}

/*
 * @tc.name: ClearHmlListenerByUuidTest001
 * @tc.desc: test ClearHmlListenerByUuid
 *           Should return directly when given nullptr, traverse without match when uuid not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, ClearHmlListenerByUuidTest001, TestSize.Level1)
{
    /* 前序用例可能残留 peerUuid=TEST_UUID 的监听，ClearHmlListenerByUuid 命中后会走 StopBaseListener，
     * 必须在首次调用前就创建好 mock，否则 shim 解引用空实例崩溃 */
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    ClearHmlListenerByUuid(nullptr);
    HmlListenerInfo *item = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item != nullptr);
    ASSERT_EQ(EOK, strcpy_s(item->myIp, IP_LEN, g_ip));
    ASSERT_EQ(EOK, strcpy_s(item->peerUuid, UUID_BUF_LEN, TEST_UDID));
    item->myPort = TEST_PORT;
    item->moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    item->protocol = LNN_PROTOCOL_IP;
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListAdd(&g_hmlListenerList->list, &item->node);
    g_hmlListenerList->cnt++;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    /* unmatched uuid: no listener is stopped */
    ClearHmlListenerByUuid(TEST_UUID);
    StopHmlListener(DIRECT_CHANNEL_SERVER_HML_START);
}

/*
 * @tc.name: ClearAllHmlListenerTest001
 * @tc.desc: test ClearAllHmlListener with empty hml listener list, no crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, ClearAllHmlListenerTest001, TestSize.Level1)
{
    /* ensure list is empty to keep away from stopping listener while holding lock */
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    HmlListenerInfo *item = NULL;
    HmlListenerInfo *next = NULL;
    LIST_FOR_EACH_ENTRY_SAFE(item, next, &g_hmlListenerList->list, HmlListenerInfo, node) {
        ListDelete(&item->node);
        SoftBusFree(item);
    }
    g_hmlListenerList->cnt = 0;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    ClearAllHmlListener();
}

/*
 * @tc.name: GetModuleByHmlIpTest002
 * @tc.desc: test GetModuleByHmlIp
 *           Should return matched module when g_ip exist, return UNUSE_BUTT when g_ip not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, GetModuleByHmlIpTest002, TestSize.Level1)
{
    HmlListenerInfo *item1 = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item1 != nullptr);
    ASSERT_EQ(EOK, strcpy_s(item1->myIp, IP_LEN, "192.168.9.10"));
    ASSERT_EQ(EOK, strcpy_s(item1->peerUuid, UUID_BUF_LEN, TEST_UUID));
    item1->myPort = TEST_PORT;
    item1->moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    item1->protocol = LNN_PROTOCOL_IP;
    HmlListenerInfo *item2 = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item2 != nullptr);
    ASSERT_EQ(EOK, strcpy_s(item2->myIp, IP_LEN, "192.168.9.11"));
    ASSERT_EQ(EOK, strcpy_s(item2->peerUuid, UUID_BUF_LEN, TEST_UDID));
    item2->myPort = TEST_PORT;
    item2->moudleType = DIRECT_CHANNEL_SERVER_P2P;
    item2->protocol = LNN_PROTOCOL_IP;
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListAdd(&g_hmlListenerList->list, &item1->node);
    ListAdd(&g_hmlListenerList->list, &item2->node);
    g_hmlListenerList->cnt += 2;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_HML_START, GetModuleByHmlIp("192.168.9.10"));
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_P2P, GetModuleByHmlIp("192.168.9.11"));
    EXPECT_EQ(UNUSE_BUTT, GetModuleByHmlIp("192.168.9.12"));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    StopHmlListener(DIRECT_CHANNEL_SERVER_HML_START);
    StopHmlListener(DIRECT_CHANNEL_SERVER_P2P);
}

/*
 * @tc.name: StartHmlListenerTest002
 * @tc.desc: test StartHmlListener
 *           Should reuse the existing listener when g_ip, uuid and protocol are all matched
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartHmlListenerTest002, TestSize.Level1)
{
    const char *hmlIp = "192.168.9.20";
    int32_t port = TEST_PORT;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillOnce(Return(TEST_PORT));
    int32_t ret = StartHmlListener(hmlIp, &port, TEST_UUID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_PORT, port);
    /* matched listener exists, reuse it without starting a new one */
    int32_t reusePort = 0;
    ret = StartHmlListener(hmlIp, &reusePort, TEST_UUID, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_PORT, reusePort);
    ListenerModule module = GetModuleByHmlIp(hmlIp);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    StopHmlListener(module);
}

/*
 * @tc.name: StartP2pListenerTest003
 * @tc.desc: test StartP2pListener
 *           Should return SOFTBUS_STRCPY_ERR when g_ip length exceeds IP_LEN
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartP2pListenerTest003, TestSize.Level1)
{
    char longIp[IP_LEN + 10];
    (void)memset_s(longIp, sizeof(longIp), '1', sizeof(longIp) - 1);
    longIp[sizeof(longIp) - 1] = '\0';
    int32_t port = 0;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = StartP2pListener(longIp, &port, TEST_UDID);
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);
}

/*
 * @tc.name: StopP2pSessionListenerTest001
 * @tc.desc: test StopP2pSessionListener
 *           Should only clear session info when port <= 0
 *           Should stop base listener and clear session info when port > 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StopP2pSessionListenerTest001, TestSize.Level1)
{
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    g_p2pSessionInfo.p2pSessionPort = -1;
    StopP2pSessionListener();
    g_p2pSessionInfo.p2pSessionPort = TEST_PORT;
    StopP2pSessionListener();
    EXPECT_EQ(-1, g_p2pSessionInfo.p2pSessionPort);
}

/*
 * @tc.name: OpenAuthConnTest003
 * @tc.desc: test OpenAuthConn
 *           Should return SOFTBUS_OK when p2p conn info fails but prefer conn info succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenAuthConnTest003, TestSize.Level1)
{
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = OpenAuthConn(TEST_UDID, TEST_REQ_ID, false, CONNECT_P2P);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OpenAuthConnTest004
 * @tc.desc: test OpenAuthConn
 *           Should return SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED when all conn infos and AuthOpenConn fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenAuthConnTest004, TestSize.Level1)
{
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = OpenAuthConn(TEST_UDID, TEST_REQ_ID, false, CONNECT_HML);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenAuthConn(TEST_UDID, TEST_REQ_ID, false, CONNECT_P2P);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
}

/*
 * @tc.name: SendVerifyP2pRspTest001
 * @tc.desc: test SendVerifyP2pRsp
 *           Should return SOFTBUS_OK when send reply success via auth link and proxy pipeline
 *           Should return error when TransProxyPipelineSendMessage fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, SendVerifyP2pRspTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    const char *reply = "{\"CODE\":1}";
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AuthPostTransData).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = SendVerifyP2pRsp(authHandle, 0, 0, TEST_SEQ, reply, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_OK));
    ret = SendVerifyP2pRsp(authHandle, 0, 0, TEST_SEQ, reply, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = SendVerifyP2pRsp(authHandle, 0, 0, TEST_SEQ, reply, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: PackAndSendVerifyP2pRspTest003
 * @tc.desc: test PackAndSendVerifyP2pRsp
 *           Should return SOFTBUS_OK when pack and send reply success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, PackAndSendVerifyP2pRspTest003, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = 0 };
    int64_t seq = TEST_SEQ;
    bool isAuthLink = false;
    /* will free in PackAndSendVerifyP2pRsp */
    char *data = static_cast<char *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(data != nullptr);
    (void)memcpy_s(data, TEST_LEN, DATA, TEST_LEN);
    VerifyP2pInfo info;
    info.myIp = g_ip;
    info.myPort = TEST_PORT;
    info.protocol = LNN_PROTOCOL_IP;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, VerifyP2pPack).WillOnce(Return(data));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineSendMessage).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = PackAndSendVerifyP2pRsp(&info, seq, isAuthLink, authHandle);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransGetLocalIpTest001
 * @tc.desc: test TransGetLocalIp
 *           Should return SOFTBUS_INVALID_PARAM when given nullptr
 *           Should return error when wifi direct manager is not initialized
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransGetLocalIpTest001, TestSize.Level1)
{
    char myIp[IP_LEN] = { 0 };
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransGetLocalIp(nullptr, g_ip, TEST_UDID));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransGetLocalIp(myIp, nullptr, TEST_UDID));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransGetLocalIp(myIp, g_ip, nullptr));
    int32_t ret = TransGetLocalIp(myIp, g_ip, TEST_UDID);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SetProtocolStartListenerTest001
 * @tc.desc: test SetProtocolStartListener
 *           Should return SOFTBUS_INVALID_PARAM when given nullptr
 *           Should degrade to tcp protocol when start htp channel failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, SetProtocolStartListenerTest001, TestSize.Level1)
{
    VerifyP2pInfo info = { 0 };
    int32_t port = 0;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SetProtocolStartListener(nullptr, g_ip, TEST_SEQ, TEST_UDID, &port));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SetProtocolStartListener(&info, nullptr, TEST_SEQ, TEST_UDID, &port));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SetProtocolStartListener(&info, g_ip, TEST_SEQ, nullptr, &port));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SetProtocolStartListener(&info, g_ip, TEST_SEQ, TEST_UDID, nullptr));
    /* htp degrade branch */
    info.protocol = LNN_PROTOCOL_HTP;
    /* peerUid 为 -1 时跳过权限检查，设备上 ServerOpenHtpChannelPacked 真实实现可能成功
     * 而不降级；改为无 htp 权限的 uid，经 CheckHtpPermissionPacked 失败触发降级 */
    info.peerUid = 1;
    info.peerIp = g_ip;
    info.isMinTp = false;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = SetProtocolStartListener(&info, g_ip, TEST_SEQ, TEST_UDID, &port);
    EXPECT_NE(SOFTBUS_OK, ret);
    EXPECT_EQ(LNN_PROTOCOL_IP, info.protocol);
}

/*
 * @tc.name: AddHmlTriggerTest002
 * @tc.desc: test AddHmlTrigger
 *           Should return SOFTBUS_TRANS_ADD_HML_TRIGGER_FAILED when no matched hml listener
 *           Should return error when AddTrigger fail, return SOFTBUS_NOT_FIND when session not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, AddHmlTriggerTest002, TestSize.Level1)
{
    int64_t seq = 999999;
    int32_t ret = AddHmlTrigger(TEST_FD, "10.10.10.10", seq, TEST_PORT + 100, "uuid-addhml-nomatch");
    EXPECT_EQ(SOFTBUS_TRANS_ADD_HML_TRIGGER_FAILED, ret);
    HmlListenerInfo *item = static_cast<HmlListenerInfo *>(SoftBusCalloc(sizeof(HmlListenerInfo)));
    ASSERT_TRUE(item != nullptr);
    ASSERT_EQ(EOK, strcpy_s(item->myIp, IP_LEN, "10.10.10.11"));
    ASSERT_EQ(EOK, strcpy_s(item->peerUuid, UUID_BUF_LEN, TEST_UUID));
    item->myPort = TEST_PORT + 101;
    item->moudleType = DIRECT_CHANNEL_SERVER_HML_START;
    item->protocol = LNN_PROTOCOL_IP;
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_hmlListenerList->lock));
    ListAdd(&g_hmlListenerList->list, &item->node);
    g_hmlListenerList->cnt++;
    (void)SoftBusMutexUnlock(&g_hmlListenerList->lock);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = AddHmlTrigger(TEST_FD, "10.10.10.11", seq, TEST_PORT + 101, TEST_UUID);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_OK));
    ret = AddHmlTrigger(TEST_FD, "10.10.10.11", seq, TEST_PORT + 101, TEST_UUID);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    StopHmlListener(DIRECT_CHANNEL_SERVER_HML_START);
}

/*
 * @tc.name: AddP2pOrHmlTriggerTest002
 * @tc.desc: test AddP2pOrHmlTrigger with none hml g_ip
 *           Should return error when AddTrigger fail, return SOFTBUS_OK when AddTrigger success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, AddP2pOrHmlTriggerTest002, TestSize.Level1)
{
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = AddP2pOrHmlTrigger(TEST_FD, g_ip, TEST_SEQ, TEST_PORT, TEST_UDID);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    EXPECT_CALL(TcpP2pDirectMock, AddTrigger).WillOnce(Return(SOFTBUS_OK));
    ret = AddP2pOrHmlTrigger(TEST_FD, g_ip, TEST_SEQ, TEST_PORT, TEST_UDID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransGetRemoteUuidByAuthHandleTest001
 * @tc.desc: test TransGetRemoteUuidByAuthHandle
 *           Should return error when get device uuid fail via wifi and ble auth link
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransGetRemoteUuidByAuthHandleTest001, TestSize.Level1)
{
    char peerUuid[UUID_BUF_LEN] = { 0 };
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int32_t ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUuid);
    EXPECT_NE(SOFTBUS_OK, ret);
    authHandle.type = AUTH_LINK_TYPE_BLE;
    ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUuid);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: FillVerifyP2pInfoTest001
 * @tc.desc: test FillVerifyP2pInfo
 *           Should return directly when given nullptr
 *           Should fill peerIp with nullptr when os type is OTHER_OS_TYPE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, FillVerifyP2pInfoTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    VerifyP2pInfo info = { 0 };
    FillVerifyP2pInfo(nullptr, g_ip, g_ip, TEST_PORT, &info);
    FillVerifyP2pInfo(conn, nullptr, g_ip, TEST_PORT, &info);
    FillVerifyP2pInfo(conn, g_ip, nullptr, TEST_PORT, &info);
    FillVerifyP2pInfo(conn, g_ip, g_ip, TEST_PORT, nullptr);
    conn->appInfo.osType = OTHER_OS_TYPE;
    FillVerifyP2pInfo(conn, g_ip, g_ip, TEST_PORT, &info);
    EXPECT_EQ(nullptr, info.peerIp);
    EXPECT_STREQ(g_ip, info.myIp);
    EXPECT_EQ(TEST_PORT, info.myPort);
    conn->appInfo.osType = 0;
    (void)memset_s(&info, sizeof(VerifyP2pInfo), 0, sizeof(VerifyP2pInfo));
    FillVerifyP2pInfo(conn, g_ip, g_ip, TEST_PORT, &info);
    EXPECT_STREQ(g_ip, info.peerIp);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransProxyGetAuthIdByUuidTest001
 * @tc.desc: test TransProxyGetAuthIdByUuid
 *           Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when all auth link types fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransProxyGetAuthIdByUuidTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransProxyGetAuthIdByUuid(conn);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: StartVerifyP2pInfoTest006
 * @tc.desc: test StartVerifyP2pInfo
 *           Should return SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED when open new auth conn fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest006, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId)
        .WillRepeatedly(Return(INVALID_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGenRequestId).WillRepeatedly(Return(TEST_REQ_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, CONNECT_P2P);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: StartVerifyP2pInfoTest007
 * @tc.desc: test StartVerifyP2pInfo
 *           Should return SOFTBUS_OK when open hml auth conn success after hml conn info fallback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, StartVerifyP2pInfoTest007, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId)
        .WillRepeatedly(Return(INVALID_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGenRequestId).WillRepeatedly(Return(TEST_REQ_ID));
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillOnce(Return(true));
    EXPECT_CALL(TcpP2pDirectMock, AuthGetHmlConnInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = StartVerifyP2pInfo(appInfo, conn, CONNECT_P2P_REUSE);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: OpenP2pDirectChannelTest002
 * @tc.desc: test OpenP2pDirectChannel
 *           Should return SOFTBUS_OK and set channel id when open channel success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, OpenP2pDirectChannelTest002, TestSize.Level1)
{
    int32_t channelId = 0;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    ASSERT_EQ(EOK, strcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, TEST_UDID));
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memcpy_s(appInfo, sizeof(AppInfo), &conn->appInfo, sizeof(AppInfo));
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_P2P;
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, CreateNewSessinConn).WillOnce(Return(conn));
    EXPECT_CALL(TcpP2pDirectMock, IsHmlIpAddr).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpP2pDirectMock, TransTdcStartSessionListener).WillRepeatedly(Return(TEST_PORT));
    EXPECT_CALL(TcpP2pDirectMock, TransProxyPipelineGetChannelIdByNetworkId)
        .WillRepeatedly(Return(INVALID_CHANNEL_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGenRequestId).WillRepeatedly(Return(TEST_REQ_ID));
    EXPECT_CALL(TcpP2pDirectMock, AuthGetP2pConnInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, AuthOpenConn).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpP2pDirectMock, TransGetAuthTypeByNetWorkId).WillRepeatedly(Return(false));
    int32_t ret = OpenP2pDirectChannel(appInfo, &connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(conn->channelId, channelId);
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    StopP2pListenerByRemoteUuid(TEST_UDID);
    (void)TransDelSessionConnById(channelId);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: ClearP2pSessionConnTest001
 * @tc.desc: test ClearP2pSessionConn
 *           Should clear wifi p2p session conn which is not connected
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, ClearP2pSessionConnTest001, TestSize.Level1)
{
    /* 提供 mock 实例，NotifyChannelOpenFailedBySessionConn 内部走 mock 函数需实例存在 */
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pMock;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = TEST_CHANNEL_ID + 1000;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    SessionConn *conn2 = TestSetSessionConn();
    ASSERT_TRUE(conn2 != nullptr);
    conn2->channelId = TEST_CHANNEL_ID + 1001;
    conn2->status = TCP_DIRECT_CHANNEL_STATUS_CONNECTED;
    conn2->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn2));
    ClearP2pSessionConn();
    SessionConn tmp;
    (void)memset_s(&tmp, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(TEST_CHANNEL_ID + 1000, &tmp));
    EXPECT_EQ(SOFTBUS_OK, GetSessionConnById(TEST_CHANNEL_ID + 1001, &tmp));
    (void)TransDelSessionConnById(TEST_CHANNEL_ID + 1001);
}

/*
 * @tc.name: TransStopP2pListenerHandleTest001
 * @tc.desc: test TransStopP2pListenerHandle
 *           Should return directly when info is nullptr or event is not meta node leave
 *           Should stop p2p listener by meta node id and uuid when event matched
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pMockTest, TransStopP2pListenerHandleTest001, TestSize.Level1)
{
    TransStopP2pListenerHandle(nullptr);
    LnnEventBasicInfo basicInfo = { };
    basicInfo.event = (LnnEventType)(LNN_EVENT_HA_LEAVE_META_NODE + 1);
    TransStopP2pListenerHandle(&basicInfo);
    NiceMock<TransTcpDirectP2pInterfaceMock> TcpP2pDirectMock;
    EXPECT_CALL(TcpP2pDirectMock, StopBaseListener).WillRepeatedly(Return(SOFTBUS_OK));
    LnnHaLeaveMetaNodeEvent eventInfo;
    (void)memset_s(&eventInfo, sizeof(LnnHaLeaveMetaNodeEvent), 0, sizeof(LnnHaLeaveMetaNodeEvent));
    eventInfo.basic.event = LNN_EVENT_HA_LEAVE_META_NODE;
    ASSERT_EQ(EOK, strcpy_s(eventInfo.metaNodeId, NETWORK_ID_BUF_LEN, "meta_node_id_test"));
    ASSERT_EQ(EOK, strcpy_s(eventInfo.uuid, UUID_BUF_LEN, TEST_UDID));
    TransStopP2pListenerHandle((const LnnEventBasicInfo *)&eventInfo);
}
}
