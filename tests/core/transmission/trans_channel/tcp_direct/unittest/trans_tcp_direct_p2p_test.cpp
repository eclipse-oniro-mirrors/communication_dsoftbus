/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "gtest/gtest.h"
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <securec.h>
#include <unistd.h>

#include "auth_interface.h"
#include "dsoftbus_enhance_interface.h"
#include "g_enhance_lnn_func.h"
#include "softbus_app_info.h"
#include "softbus_conn_interface.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_trans_def.h"
#include "trans_auth_message.h"
#include "trans_tcp_direct_callback.h"
#include "trans_tcp_direct_common_mock.h"
#include "trans_tcp_direct_p2p.c"
#include "trans_tcp_direct_p2p.h"
#include "trans_tcp_direct_sessionconn.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {

#define TEST_CHANNEL_ID 1027
#define EOK 0
#define INVALID_VALUE (-1)
#define AUTH_TRANS_DATA_LEN 32
#define PKG_NAME_SIZE_MAX_LEN 65
#define SESSION_NAME_MAX_LEN 65
#define MY_IP "192.168.2.1"
#define HML_ADDR "172.30.2.1"
#define NOAMAL_SEQ 123
#define NORMAL_FD 151
#define MY_PORT 6000

static const char *g_addr = "192.168.8.119";
static const char *g_hmlAddr = "172.30.1.2";
static char g_ip[] = "192.168.8.1";
static char g_localIp[] = "127.0.0.1";
static int32_t g_port = 6000;
static const char *g_sessionName = "com.test.trans.auth.demo";
static const char *g_pkgName = "dms";
static const char *g_udid = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";
static const char *g_uuid = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";
static const char *g_peerUuid = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF01";
static IServerChannelCallBack g_testChannelCallBack;
class TransTcpDirectP2pTest : public testing::Test {
public:
    TransTcpDirectP2pTest()
    {}
    ~TransTcpDirectP2pTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransTcpDirectP2pTest::SetUpTestCase(void)
{
    int32_t ret = InitBaseListener();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = ConnInitSockets();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

void TransTcpDirectP2pTest::TearDownTestCase(void)
{
}

SessionConn *TestSetSessionConn()
{
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        return nullptr;
    }
    conn->serverSide = true;
    conn->channelId = 1;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->timeout = 0;
    conn->req = 1;
    conn->authHandle.authId = 1;
    conn->requestId = 1;
    conn->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    conn->appInfo.myData.pid = 1;
    conn->appInfo.routeType = WIFI_P2P;
    (void)memcpy_s(conn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    (void)memcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_MAX_LEN, g_sessionName, (strlen(g_sessionName) + 1));
    return conn;
}

static int32_t TestTransServerOnChannelOpened(const char *pkgName, int32_t pid, const char *sessionName,
    const ChannelInfo *channel)
{
    TRANS_LOGE(TRANS_QOS, "TransServerOnChannelOpened");
    return SOFTBUS_OK;
}

static int32_t TestTransServerOnChannelClosed(
    const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType, int32_t messageType)
{
    TRANS_LOGE(TRANS_QOS, "TransServerOnChannelClosed");
    return SOFTBUS_OK;
}

static int32_t TestTransServerOnChannelOpenFailed(const char *pkgName, int32_t pid, int32_t channelId,
    int32_t channelType, int32_t errCode)
{
    TRANS_LOGE(TRANS_QOS, "TransServerOnChannelOpenFailed");
    return SOFTBUS_OK;
}

static int32_t TestTransServerOnMsgReceived(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType,
    TransReceiveData *receiveData)
{
    TRANS_LOGE(TRANS_QOS, "TransServerOnChannelOpenFailed");
    return SOFTBUS_OK;
}

static int32_t TestTransServerOnQosEvent(const char *pkgName, const QosParam *param)
{
    TRANS_LOGE(TRANS_QOS, "TransServerOnChannelOpenFailed");
    return SOFTBUS_OK;
}

static int32_t TestTransGetPkgNameBySessionName(const char *sessionName, char *pkgName, uint16_t len)
{
    TRANS_LOGE(TRANS_QOS, "TransGetPkgNameBySessionName");
    return SOFTBUS_OK;
}

static int32_t TestTransGetUidAndPid(const char *sessionName, int32_t *uid, int32_t *pid)
{
    TRANS_LOGE(TRANS_QOS, "TransGetUidAndPid");
    return SOFTBUS_OK;
}

IServerChannelCallBack *TestTransServerGetChannelCb(void)
{
    g_testChannelCallBack.OnChannelOpened = TestTransServerOnChannelOpened;
    g_testChannelCallBack.OnChannelClosed = TestTransServerOnChannelClosed;
    g_testChannelCallBack.OnChannelOpenFailed = TestTransServerOnChannelOpenFailed;
    g_testChannelCallBack.OnDataReceived = TestTransServerOnMsgReceived;
    g_testChannelCallBack.OnQosEvent = TestTransServerOnQosEvent;
    g_testChannelCallBack.GetPkgNameBySessionName = TestTransGetPkgNameBySessionName;
    g_testChannelCallBack.GetUidAndPidBySessionName = TestTransGetUidAndPid;
    return &g_testChannelCallBack;
}

string TestGetMsgPack()
{
    cJSON *msg = cJSON_CreateObject();
    if (msg == nullptr) {
        cJSON_Delete(msg);
        return nullptr;
    }
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        cJSON_Delete(msg);
        return nullptr;
    }

    appInfo->appType = APP_TYPE_NOT_CARE;
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->myData.channelId = 1;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->peerData.port = g_port;
    (void)memcpy_s(appInfo->myData.sessionName, SESSION_NAME_MAX_LEN, g_sessionName, (strlen(g_sessionName) + 1));
    (void)memcpy_s(appInfo->myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    (void)memcpy_s(appInfo->myData.addr, IP_LEN, g_addr, (strlen(g_addr) + 1));
    if (TransAuthChannelMsgPack(msg, appInfo) != SOFTBUS_OK) {
        cJSON_Delete(msg);
        SoftBusFree(appInfo);
        return nullptr;
    }
    string data = cJSON_PrintUnformatted(msg);
    cJSON_Delete(msg);
    SoftBusFree(appInfo);
    return data;
}

/*
 * @tc.name: StartNewP2pListenerTest001
 * @tc.desc: test StartNewP2pListener
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartNewP2pListenerTest001, TestSize.Level1)
{
    CreateP2pListenerList();
    int32_t ret = StartNewP2pListener(nullptr, &g_port);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);

    ret = StartNewP2pListener(g_ip, &g_port);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);

    ret = StartNewP2pListener(g_localIp, &g_port);
    EXPECT_EQ(ret, SOFTBUS_OK);
    StopP2pSessionListener();
}

/*
 * @tc.name: NotifyP2pSessionConnClearTest001
 * @tc.desc: test NotifyP2pSessionConnClear
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, NotifyP2pSessionConnClearTest001, TestSize.Level1)
{
    IServerChannelCallBack *testCallBack = TestTransServerGetChannelCb();
    ASSERT_NE(testCallBack, nullptr);
    int32_t ret = TransTdcSetCallBack(testCallBack);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = 1;
    // will free in ClearP2pSessionConn
    ListNode *sessionConnList = (ListNode *)SoftBusMalloc(sizeof(ListNode));
    ASSERT_NE(sessionConnList, nullptr);
    NotifyP2pSessionConnClear(nullptr);
    ClearP2pSessionConn();
    ListNode *testsessionConnList = (ListNode *)SoftBusMalloc(sizeof(ListNode));
    ASSERT_NE(testsessionConnList, nullptr);
    ret = CreatSessionConnList();
    ASSERT_EQ(ret, SOFTBUS_OK);

    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);

    ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ClearP2pSessionConn();
    (void)TransDelSessionConnById(channelId);

    SoftBusFree(sessionConnList);
    SoftBusFree(testsessionConnList);
}

/*
 * @tc.name: P2pDirectChannelInitTest001
 * @tc.desc: test P2pDirectChannelInit
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, P2pDirectChannelInitTest001, TestSize.Level1)
{
    CheckAndAddPeerDeviceInfo(g_uuid);
    int32_t ret = CreateP2pListenerList();
    CheckAndAddPeerDeviceInfo(g_uuid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: StartP2pListenerTest001
 * @tc.desc: test StartP2pListener
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartP2pListenerTest001, TestSize.Level1)
{
    StopP2pSessionListener();
    int32_t ret = StartP2pListener(nullptr, &g_port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = StartP2pListener(g_ip, &g_port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);

    ret = StartP2pListener(g_ip, &g_port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);

    ret = StartP2pListener(g_localIp, &g_port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = 1;
    int32_t errCode = SOFTBUS_OK;
    OnChannelOpenFail(channelId, errCode);

    StopP2pSessionListener();
}

/*
 * @tc.name: VerifyP2pTest001
 * @tc.desc: test VerifyP2p
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, VerifyP2pTest001, TestSize.Level1)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->authMetaPostTransData = AuthMetaPostTransData;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int64_t seq = 1;
    VerifyP2pInfo info;
    info.myIp = nullptr;
    info.peerIp = nullptr;
    info.myPort = 0;
    info.protocol = LNN_PROTOCOL_IP;
    int32_t ret = VerifyP2p(authHandle, seq, &info);
    ASSERT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);

    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillOnce(Return(SOFTBUS_LOCK_ERR));
    int32_t port = MY_PORT;
    info.myIp = g_ip;
    info.myPort = port;
    ret = VerifyP2p(authHandle, seq, &info);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
}

/*
 * @tc.name: OpenAuthConnTest001
 * @tc.desc: test OpenAuthConn
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OpenAuthConnTest001, TestSize.Level1)
{
    int32_t reqId = 1;
    ConnectType type = CONNECT_TCP;
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret = OpenAuthConn(nullptr, reqId, true, type);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);

    ret = OpenAuthConn(nullptr, reqId, false, type);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);

    ret = OpenAuthConn(g_udid, reqId, true, type);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);
}

/*
 * @tc.name: OnVerifyP2pRequestTest001
 * @tc.desc: test OnVerifyP2pRequest
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pRequestTest001, TestSize.Level1)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->authMetaPostTransData = AuthMetaPostTransData;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int64_t seq = 1;
    int32_t code = CODE_VERIFY_P2P;
    int32_t errCode = SOFTBUS_INVALID_PARAM;
    const char *errDesc = "OnVerifyP2pRequest unpack fail";
    string msg = TestGetMsgPack();
    cJSON *json = cJSON_Parse(msg.c_str());
    EXPECT_TRUE(json != nullptr);
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));
    SendVerifyP2pFailRsp(authHandle, seq, code, errCode, nullptr, true);

    SendVerifyP2pFailRsp(authHandle, seq, code, errCode, errDesc, true);
    int32_t ret = OnVerifyP2pRequest(authHandle, seq, nullptr, true);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = OnVerifyP2pRequest(authHandle, seq, json, true);
    EXPECT_EQ(ret, SOFTBUS_PARSE_JSON_ERR);

    OnAuthChannelClose(authHandle);
}

/*
 * @tc.name: ConnectSocketDirectPeerTest004
 * @tc.desc: test ConnectSocketDirectPeer
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ConnectSocketDirectPeerTest001, TestSize.Level1)
{
    int32_t ret = ConnectSocketDirectPeer(g_addr, g_port, g_ip, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: OnAuthDataRecvTest001
 * @tc.desc: test OnAuthDataRecv
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecvTest001, TestSize.Level1)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->authMetaPostTransData = AuthMetaPostTransData;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int64_t seq = 1;
    int32_t flags = MSG_FLAG_REQUEST;
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = AUTH_TRANS_DATA_LEN;
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = OnVerifyP2pRequest(authHandle, seq, nullptr, true);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    OnAuthMsgProc(authHandle, flags, seq, nullptr);

    flags = MES_FLAG_REPLY;
    OnAuthMsgProc(authHandle, flags, seq, nullptr);

    OnAuthDataRecv(authHandle, nullptr);
    OnAuthDataRecv(authHandle, data);

    SoftBusFree(data);
}

/*
 * @tc.name: OpenAuthConntest002
 * @tc.desc: Testing the scenario where authentication connection fails
 *           during direct P2P communication over TCP
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OpenAuthConntest002, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        return ;
    }
    int32_t reason = 1;
    uint32_t requestId = 1;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    bool isMeta = 1;
    ConnectType type = CONNECT_TCP;

    (void)memcpy_s(appInfo->peerData.deviceId, DEVICE_ID_SIZE_MAX, "test", DEVICE_ID_SIZE_MAX);
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));

    OnAuthConnOpenFailed(requestId, reason);
    OnAuthConnOpened(requestId, authHandle);
    int32_t ret = OpenAuthConn(appInfo->peerData.deviceId, requestId, isMeta, type);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);

    SoftBusFree(appInfo);
    appInfo = nullptr;
}

/*
 * @tc.name: SendVerifyP2pRsp003
 * @tc.desc: Test the function of sending and verifying P2P responses in direct TCP P2P communication
 *           including handing both successful and failed scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, SendVerifyP2pRsp003, TestSize.Level1)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->authMetaPostTransData = AuthMetaPostTransData;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    int32_t ret;
    int32_t errCode = SOFTBUS_NO_INIT;
    int64_t seq = 1;
    bool isAuthLink = true;
    bool notAuthLink = false;
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillOnce(Return(SOFTBUS_OK));
    SendVerifyP2pFailRsp(authHandle, seq, CODE_VERIFY_P2P, errCode, "pack reply failed", isAuthLink);
    SendVerifyP2pFailRsp(authHandle, seq, CODE_VERIFY_P2P, errCode, "pack reply failed", notAuthLink);

    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillOnce(Return(SOFTBUS_LOCK_ERR));
    ret = SendVerifyP2pRsp(authHandle, MODULE_P2P_LISTEN, MES_FLAG_REPLY, seq, "pack reply failed", isAuthLink);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    SendVerifyP2pFailRsp(authHandle, seq, CODE_VERIFY_P2P, errCode, "pack reply failed", notAuthLink);
    ret = SendVerifyP2pRsp(authHandle, MODULE_P2P_LISTEN, MES_FLAG_REPLY, seq, "pack reply failed", notAuthLink);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_INVALID_CHANNEL_ID);
}

/*
 * @tc.name: OpenNewAuthConn004
 * @tc.desc: Test whether opening a new authenticated connection fails
 *           under specific conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OpenNewAuthConn004, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        return ;
    }
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        SoftBusFree(appInfo);
        appInfo = nullptr;
        return ;
    }
    int32_t ret;
    ConnectType type = CONNECT_P2P;

    ret = OpenNewAuthConn(appInfo, nullptr, type);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));

    (void)memcpy_s(appInfo->peerData.deviceId, DEVICE_ID_SIZE_MAX, "test", DEVICE_ID_SIZE_MAX);
    ret = OpenNewAuthConn(appInfo, conn, type);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);

    SoftBusFree(appInfo);
    appInfo = nullptr;
    SoftBusFree(conn);
    conn = nullptr;
}

/*
 * @tc.name: StartVerifyP2pInfo005
 * @tc.desc: Test whether the return value of the StartVerifyP2pInfo function meets expectations
 *           under different authId conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartVerifyP2pInfo005, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        return ;
    }
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        SoftBusFree(appInfo);
        appInfo = nullptr;
        return ;
    }
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret;
    ConnectType type = CONNECT_P2P;

    conn->authHandle.authId = AUTH_INVALID_ID;
    ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    conn->authHandle.authId = 1;
    ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    SoftBusFree(appInfo);
    appInfo = nullptr;
    SoftBusFree(conn);
    conn = nullptr;
}

/*
 * @tc.name: StartNewHmlListenerTest001
 * @tc.desc: test StartNewHmlListener
 *           use the wrong parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartNewHmlListenerTest001, TestSize.Level1)
{
    ListenerModule moduleType = UNUSE_BUTT;
    int32_t ret = StartNewHmlListener(nullptr, LNN_PROTOCOL_IP, &g_port, &moduleType);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);

    ret = StartNewHmlListener(g_ip, LNN_PROTOCOL_IP, &g_port, &moduleType);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);

    ret = StartNewHmlListener(g_localIp, LNN_PROTOCOL_IP, &g_port, &moduleType);
    EXPECT_EQ(ret, SOFTBUS_OK);
    for (int32_t i = DIRECT_CHANNEL_SERVER_HML_START; i <= DIRECT_CHANNEL_SERVER_HML_END; i++) {
        StopHmlListener((ListenerModule)i);
    }
}

/*
 * @tc.name: StartHmlListenerTest001
 * @tc.desc: test StartHmlListener
 *           ListenerList not init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartHmlListenerTest001, TestSize.Level1)
{
    int32_t ret = StartHmlListener(g_ip, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
}

/*
 * @tc.name: StartHmlListenerTest002
 * @tc.desc: test StartHmlListener
             ListenerList is init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartHmlListenerTest002, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = StartHmlListener(g_ip, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);

    ListenerModule moduleType = GetModuleByHmlIp(g_ip);
    EXPECT_EQ(moduleType, UNUSE_BUTT);

    for (int32_t i = DIRECT_CHANNEL_SERVER_HML_START; i <= DIRECT_CHANNEL_SERVER_HML_END; i++) {
        DelHmlListenerByMoudle((ListenerModule)i);
    }
}

/*
 * @tc.name: StartHmlListenerTest003
 * @tc.desc: test StartHmlListener
 *           ListenerList is init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartHmlListenerTest003, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = StartHmlListener(g_ip, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);
    for (int32_t i = DIRECT_CHANNEL_SERVER_HML_START; i <= DIRECT_CHANNEL_SERVER_HML_END; i++) {
        StopHmlListener((ListenerModule)i);
    }
}

/*
 * @tc.name: StartHmlListenerTest004
 * @tc.desc: test StartHmlListener
 *           try listener
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartHmlListenerTest004, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = StartHmlListener(g_localIp, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = StartHmlListener(g_localIp, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_OK);
    for (int32_t i = DIRECT_CHANNEL_SERVER_HML_START; i <= DIRECT_CHANNEL_SERVER_HML_END; i++) {
        StopHmlListener((ListenerModule)i);
    }
}

/*
 * @tc.name: StartVerifyP2pInfoTest001
 * @tc.desc: Test the behavior of the StartVerifyP2pInfo function under specific conditions
 *           particularly when the input connection type is CONNECT_P2P to verify whether it returns
 *           the expected error code SOFTBUS_LOCK_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartVerifyP2pInfoTest001, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_NE(appInfo, nullptr);

    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        SoftBusFree(appInfo);
        appInfo = nullptr;
    }
    EXPECT_NE(conn, nullptr);
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransTcpDirectP2pMock, AuthMetaPostTransData).WillRepeatedly(Return(SOFTBUS_OK));

    ConnectType type = CONNECT_P2P;

    int32_t ret = StartVerifyP2pInfo(appInfo, conn, type);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    SoftBusFree(appInfo);
    appInfo = nullptr;
    SoftBusFree(conn);
    conn = nullptr;
}

/*
 * @tc.name: OnP2pVerifyChannelClosedTest001
 * @tc.desc: Test the function of verifying channel closure
 *           in direct TCP P2P communication
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnP2pVerifyChannelClosedTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    OnP2pVerifyChannelClosed(channelId);
    EXPECT_TRUE(1);
}

/*
 * @tc.name: AddP2pOrHmlTriggerTest001
 * @tc.desc: test AddP2pOrHmlTrigger
 *           use hml addr, not found hml ip
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, AddP2pOrHmlTriggerTest001, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t fd = NORMAL_FD;
    const char *myAddr = HML_ADDR;
    int32_t seq = NOAMAL_SEQ;
    ret = AddP2pOrHmlTrigger(fd, myAddr, seq, 0, nullptr);
    EXPECT_EQ(SOFTBUS_TRANS_ADD_HML_TRIGGER_FAILED, ret);
}

/*
 * @tc.name: AddP2pOrHmlTriggerTest002
 * @tc.desc: test AddP2pOrHmlTrigger
 *           not use hml addr, enter AddTrigger return fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, AddP2pOrHmlTriggerTest002, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    int32_t fd = NORMAL_FD;
    const char *myAddr = MY_IP;
    int32_t seq = NOAMAL_SEQ;
    ret = AddP2pOrHmlTrigger(fd, myAddr, seq, 0, nullptr);
    EXPECT_EQ(SOFTBUS_CONN_FAIL, ret);
}

/*
 * @tc.name: TransProxyGetAuthIdByUuidTest001
 * @tc.desc: test TransProxyGetAuthIdByUuid
 *           Test whether the function of obtaining the authentication ID via UUID fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransProxyGetAuthIdByUuidTest001, TestSize.Level1)
{
    SessionConn *conn = reinterpret_cast<SessionConn *>(SoftBusCalloc(sizeof(SessionConn)));
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransProxyGetAuthIdByUuid(conn);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: StopP2pListenerByRemoteUuidTest001
 * @tc.desc: Test the functionality of stopping the P2P listener
 *           particularly stopping the listener via a remote UUID
 *           and verify the correctness of the related operations
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StopP2pListenerByRemoteUuidTest001, TestSize.Level1)
{
    StopP2pListenerByRemoteUuid(nullptr);
    StopP2pListenerByRemoteUuid(g_uuid);
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    StopP2pListenerByRemoteUuid(g_uuid);
    CheckAndAddPeerDeviceInfo(g_uuid);
    StopP2pListenerByRemoteUuid(g_uuid);
}

static void ClearTestP2pListenerList(void)
{
    if (g_p2pSessionInfo.peerDeviceInfoList == nullptr) {
        TRANS_LOGE(TRANS_CTRL, "peerDeviceInfoList is null");
        return;
    }
    int32_t ret = SoftBusMutexLock(&g_p2pSessionInfo.peerDeviceInfoList->lock);
    if (ret != SOFTBUS_OK) {
        TRANS_LOGE(TRANS_CTRL, "lock failed, ret=%{public}d", ret);
        return;
    }
    P2pListenerInfo *item = nullptr;
    P2pListenerInfo *nextItem = nullptr;
    LIST_FOR_EACH_ENTRY_SAFE(item, nextItem, &g_p2pSessionInfo.peerDeviceInfoList->list, P2pListenerInfo, node) {
        ListDelete(&item->node);
        SoftBusFree(item);
    }
    g_p2pSessionInfo.peerDeviceInfoList->cnt = 0;
    (void)SoftBusMutexUnlock(&g_p2pSessionInfo.peerDeviceInfoList->lock);
}

/*
 * @tc.name: TransStopP2pListenerHandleTest001
 * @tc.desc: test TransStopP2pListenerHandle with null info and mismatched event,
 *           listener list is not changed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransStopP2pListenerHandleTest001, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ClearTestP2pListenerList();
    CheckAndAddPeerDeviceInfo(g_uuid);
    EXPECT_EQ(1, g_p2pSessionInfo.peerDeviceInfoList->cnt);
    TransStopP2pListenerHandle(nullptr);
    LnnEventBasicInfo mismatchedInfo = { };
    mismatchedInfo.event = LNN_EVENT_NODE_ONLINE_STATE_CHANGED;
    TransStopP2pListenerHandle(&mismatchedInfo);
    EXPECT_EQ(1, g_p2pSessionInfo.peerDeviceInfoList->cnt);
}

/*
 * @tc.name: TransStopP2pListenerHandleTest002
 * @tc.desc: test TransStopP2pListenerHandle with empty uuid,
 *           only the listener registered by metaNodeId is stopped
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransStopP2pListenerHandleTest002, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ClearTestP2pListenerList();
    CheckAndAddPeerDeviceInfo(g_uuid);
    EXPECT_EQ(1, g_p2pSessionInfo.peerDeviceInfoList->cnt);
    LnnHaLeaveMetaNodeEvent leaveEvent = { };
    leaveEvent.basic.event = LNN_EVENT_HA_LEAVE_META_NODE;
    (void)strcpy_s(leaveEvent.metaNodeId, NETWORK_ID_BUF_LEN, g_uuid);
    TransStopP2pListenerHandle(&leaveEvent.basic);
    EXPECT_EQ(0, g_p2pSessionInfo.peerDeviceInfoList->cnt);
}

/*
 * @tc.name: TransStopP2pListenerHandleTest003
 * @tc.desc: test TransStopP2pListenerHandle with non-empty uuid,
 *           listeners registered by both metaNodeId and uuid are stopped
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransStopP2pListenerHandleTest003, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ClearTestP2pListenerList();
    CheckAndAddPeerDeviceInfo(g_uuid);
    CheckAndAddPeerDeviceInfo(g_peerUuid);
    EXPECT_EQ(2, g_p2pSessionInfo.peerDeviceInfoList->cnt);
    LnnHaLeaveMetaNodeEvent leaveEvent = { };
    leaveEvent.basic.event = LNN_EVENT_HA_LEAVE_META_NODE;
    (void)strcpy_s(leaveEvent.metaNodeId, NETWORK_ID_BUF_LEN, g_uuid);
    (void)strcpy_s(leaveEvent.uuid, UUID_BUF_LEN, g_peerUuid);
    TransStopP2pListenerHandle(&leaveEvent.basic);
    EXPECT_EQ(0, g_p2pSessionInfo.peerDeviceInfoList->cnt);
}

/*
 * @tc.name: ClearHmlListenerByUuidTest001
 * @tc.desc: Test the functionality of clearing UUID-based HML listeners and verify the behavior of starting
 *           HML listeners under different scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ClearHmlListenerByUuidTest001, TestSize.Level1)
{
    ClearHmlListenerByUuid(nullptr);
    ClearHmlListenerByUuid(g_uuid);
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = StartHmlListener(g_ip, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);
    ClearHmlListenerByUuid(g_uuid);
    ret = StartHmlListener(g_localIp, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ClearHmlListenerByUuid(g_uuid);
    AnonymizeIp(g_ip, (char *)g_ip, g_port);
    OutputAnonymizeIpAddress(g_ip, g_ip);
}

/*
 * @tc.name: OnAuthConnOpenedTest001
 * @tc.desc: Testing the scenario of authenticating connection establishment
 *           in direct TCP P2P connections
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthConnOpenedTest001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    conn->requestId = requestId;
    conn->channelId = channelId;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_MAX };
    OnAuthConnOpened(requestId, authHandle);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: OnAuthConnOpenedTest002
 * @tc.desc: Test the behavior of the OnAuthConnOpened function under specific conditions
 *           particularly when the input requestId and authHandle parameters are provided
 *           to verify whether it can correctly handle and release resources
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthConnOpenedTest002, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    conn->requestId = requestId;
    conn->channelId = channelId;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_BR };
    // fail auto free conn
    OnAuthConnOpened(requestId, authHandle);
}

/*
 * @tc.name: OnAuthConnOpenFailedTest001
 * @tc.desc: Test the handling logic in TCP direct P2P communication
 *           when the authentication connection fails to open
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthConnOpenFailedTest001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    conn->requestId = requestId;
    conn->channelId = channelId;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    // fail auto free conn
    OnAuthConnOpenFailed(requestId, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);
}

/*
 * @tc.name: PackAndSendVerifyP2pRspTest001
 * @tc.desc: test PackAndSendVerifyP2pRsp
 *           ip is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, PackAndSendVerifyP2pRspTest001, TestSize.Level1)
{
    int32_t seq = 0;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_MAX };
    VerifyP2pInfo info;
    info.myIp = nullptr;
    info.myPort = g_port;
    info.protocol = LNN_PROTOCOL_IP;
    int32_t ret = PackAndSendVerifyP2pRsp(&info, seq, true, authHandle);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: PackAndSendVerifyP2pRspTest002
 * @tc.desc: Test whether the return value of the PackAndSendVerifyP2pRsp function meets
 *           expectations under different parameter conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, PackAndSendVerifyP2pRspTest002, TestSize.Level1)
{
    int64_t seq = 0;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_MAX };
    VerifyP2pInfo info;
    info.myIp = g_ip;
    info.myPort = g_port;
    info.protocol = LNN_PROTOCOL_IP;
    int32_t ret = PackAndSendVerifyP2pRsp(&info, seq, true, authHandle);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackAndSendVerifyP2pRsp(&info, seq, false, authHandle);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_INVALID_CHANNEL_ID, ret);
}

/*
 * @tc.name: TransGetRemoteUuidByAuthHandleTest001
 * @tc.desc: Test whether the function of obtaining the UUID of a remote device through
 *           the authentication handle works properly
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransGetRemoteUuidByAuthHandleTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_BLE };
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthGetDeviceUuid).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransGetRemoteUuidByAuthHandle(authHandle, (char *)g_uuid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    authHandle.type = AUTH_INVALID_ID;
    ret = TransGetRemoteUuidByAuthHandle(authHandle, (char *)g_uuid);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: AddHmlTriggerTest001
 * @tc.desc: Test whether the function of adding HML triggers
 *           under specific conditions meets expectations
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, AddHmlTriggerTest001, TestSize.Level1)
{
    int32_t fd = 1;
    int64_t seq = 1;
    int32_t ret = StartHmlListener(g_localIp, &g_port, g_udid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = AddHmlTrigger(fd, g_ip, seq, 0, nullptr);
    EXPECT_NE(SOFTBUS_OK, ret);
    ClearHmlListenerByUuid(g_uuid);
}

/*
 * @tc.name: OnVerifyP2pReplyTest001
 * @tc.desc: Test whether the OnVerifyP2pReply function behaves as expected
 *           under specific conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pReplyTest001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    int64_t req = 1234;
    conn->requestId = requestId;
    conn->channelId = channelId;
    conn->req = req;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int64_t authId = 1234;
    string msg = TestGetMsgPack();
    cJSON *json = cJSON_Parse(msg.c_str());
    EXPECT_TRUE(json != nullptr);
    ret = OnVerifyP2pReply(authId, req, json);
    EXPECT_NE(ret, SOFTBUS_OK);
    cJSON_Delete(json);
    (void)TransDelSessionConnById(channelId);
}

/**
 * @tc.name: OnVerifyP2pReplyTest002
 * @tc.desc: OnVerifyP2pReply.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pReplyTest002, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    int64_t req = 1234;
    conn->requestId = requestId;
    conn->channelId = channelId;
    conn->req = req;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int64_t authId = 1234;
    char myIp[] = "192.168.8.1";
    char peerIp[] = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF01";
    VerifyP2pInfo info = {
        .myIp = myIp,
        .peerIp = peerIp,
        .myPort = g_port,
        .myUid = 0,
        .protocol = LNN_PROTOCOL_MINTP,
        .isMinTp = true,
    };
    char* pack = VerifyP2pPack(&info);
    EXPECT_TRUE(pack != nullptr);
    cJSON *json = cJSON_Parse(pack);
    EXPECT_TRUE(json != nullptr);
    ret = OnVerifyP2pReply(authId, req, json);
    EXPECT_NE(ret, SOFTBUS_OK);
    cJSON_Delete(json);
    (void)TransDelSessionConnById(channelId);
}

/**
 * @tc.name: OnVerifyP2pReplyTest003
 * @tc.desc: OnVerifyP2pReply.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pReplyTest003, TestSize.Level1)
{
    SessionConn *conn = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    uint32_t requestId = 12;
    int32_t channelId = 123;
    int64_t req = 1234;
    conn->requestId = requestId;
    conn->channelId = channelId;
    conn->req = req;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int64_t authId = 1234;
    char myIp[] = "192.168.8.1";
    char peerIp[] = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF01";
    VerifyP2pInfo info = {
        .myIp = myIp,
        .peerIp = peerIp,
        .myPort = g_port,
        .myUid = 0,
        .protocol = LNN_PROTOCOL_MINTP,
        .isMinTp = false,
    };
    char* pack = VerifyP2pPack(&info);
    EXPECT_TRUE(pack != nullptr);
    cJSON *json = cJSON_Parse(pack);
    EXPECT_TRUE(json != nullptr);
    ret = OnVerifyP2pReply(authId, req, json);
    EXPECT_NE(ret, SOFTBUS_OK);
    cJSON_Delete(json);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: GetModuleByHmlIp001
 * @tc.desc: Test whether the IP address acquisition module functions
 *           properly and verify that the processes of creating starting and
 *           stopping related listeners work as expected
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, GetModuleByHmlIp001, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = StartHmlListener(g_ip, &g_port, g_peerUuid, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);
    ret = GetModuleByHmlIp(g_ip);
    EXPECT_EQ(UNUSE_BUTT, ret);
    StopHmlListener(DIRECT_CHANNEL_SERVER_HML_START);
}

/*
 * @tc.name: ConnectSocketDirectPeerTest002
 * @tc.desc: Test whether the ConnectSocketDirectPeer interface in the direct TCP P2P connection function
 *           can correctly process parameters and return the expectd results
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ConnectSocketDirectPeerTest002, TestSize.Level1)
{
    int32_t ret = ConnectSocketDirectPeer(g_hmlAddr, g_port, g_localIp, 0);
    EXPECT_NE(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: OnAuthDataRecv001
 * @tc.desc: Test the behavior of the OnAuthDataRecv function
 *           when receiving specific authentication data
 *           particularly the handling logic when the data length is a negative value
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = -1;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecv002
 * @tc.desc: Test the processing logic for receiving authentication response data from the P2P module
 *           under the WiFi authentication link type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv002, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecv003
 * @tc.desc: Test the behavior of the OnAuthDataRecv function under specific conditions
 *           particularly the handling logic when the type of authHandle is AUTH_LINK_TYPE_WIFI -1
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv003, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI -1 };
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecv004
 * @tc.desc: Test the behavior of the OnAuthDataRecv function
 *           under specific conditions to verify its ability to process authentication data
 *           for the P2P link module
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv004, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_MAX };
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LINK;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecv005
 * @tc.desc: Test the behavior of the OnAuthDataRecv function
 *           under specific conditions to verify its ability to process authentication data
 *           for the P2P listening module
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv005, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_MAX };
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_P2P_LISTEN;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecv006
 * @tc.desc: Test the behavior of the OnAuthDataRecv function
 *           under specific conditions to verify whether its logic for processing
 *           authentication data is correct
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecv006, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_MAX };
    const char *str = "data";
    AuthTransData *data = (AuthTransData*)SoftBusCalloc(sizeof(AuthTransData));
    ASSERT_TRUE(data != nullptr);
    data->module = MODULE_SESSION_KEY_AUTH;
    data->flag = FLAG_REPLY;
    data->seq = 1;
    data->data = (const uint8_t *)str;
    data->len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(authHandle, data);
    SoftBusFree(data);
}

/*
 * @tc.name: TransProxyGetAuthIdByUuid001
 * @tc.desc: Test whether the function of obtaining the authentication ID
 *           using the device UUID has failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransProxyGetAuthIdByUuid001, TestSize.Level1)
{
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_TRUE(conn != nullptr);
    (void)memcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, g_peerUuid, DEVICE_ID_SIZE_MAX);
    conn->authHandle.authId = 1;
    int32_t ret = TransProxyGetAuthIdByUuid(conn);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
}

/**
 * @tc.name: SetProtocolStartListener
 * @tc.desc: test SetProtocolStartListener001
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, SetProtocolStartListener001, TestSize.Level1)
{
    VerifyP2pInfo info = { 0 };
    int32_t seq = 0;
    int32_t ret = SetProtocolStartListener(nullptr, nullptr, seq, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    int32_t myPort = 0;
    info.peerUid = 0;
    info.protocol = LNN_PROTOCOL_HTP;
    info.isMinTp = true;
    ret = SetProtocolStartListener(&info, g_hmlAddr, seq, g_uuid, &myPort);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);
    ClearHmlListenerByUuid(g_uuid);
}

/**
 * @tc.name: ConnectSocketByProtocol
 * @tc.desc: test ConnectSocketByProtocol001
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ConnectSocketByProtocol001, TestSize.Level1)
{
    VerifyP2pInfo info = { 0 };
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);

    int32_t ret = ConnectSocketByProtocol(nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    info.protocol = LNN_PROTOCOL_IP;
    DegradeToTcpListener(&info, conn);
    ret = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_DETTP;
    conn->appInfo.isLowLatency = true;
    info.protocol = LNN_PROTOCOL_DETTP;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    ret = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    info.isMinTp = false;
    DegradeToTcpListener(&info, conn);
    ret = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    conn->appInfo.fdProtocol = LNN_PROTOCOL_IP;
    ret = ConnectSocketByProtocol(&info, conn);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(conn);
}

/**
 * @tc.name: CheckIsSupportMintp001
 * @tc.desc: Test that the function returns true when businessType is BUSINESS_TYPE_BYTE,
 *           conn.appInfo.myData.addr is of IPv4 type and conn.appInfo.osType is OH_OS_TYPE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, CheckIsSupportMintp001, TestSize.Level1)
{
    SessionConn conn = { 0 };

    conn.appInfo.businessType = BUSINESS_TYPE_BYTE;
    ASSERT_TRUE(EOK == memcpy_s(conn.appInfo.myData.addr, IP_LEN, g_hmlAddr, (strlen(g_hmlAddr) + 1)));
    conn.appInfo.osType = OH_OS_TYPE;

    int32_t ret = CheckIsSupportMintp(&conn);
    EXPECT_NE(INVALID_VALUE, ret);
}

/**
 * @tc.name: CheckIsSupportMintp002
 * @tc.desc: Test the behavior of the CheckIsSupportMintp function abnormal
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, CheckIsSupportMintp002, TestSize.Level1)
{
    SessionConn conn = { 0 };

    conn.appInfo.businessType = BUSINESS_TYPE_BYTE;
    int32_t ret = CheckIsSupportMintp(&conn);
    EXPECT_EQ(false, ret);

    ASSERT_TRUE(EOK == memcpy_s(conn.appInfo.myData.addr, IP_LEN, g_hmlAddr, (strlen(g_hmlAddr) + 1)));
    conn.appInfo.osType = HO_OS_TYPE;
    ret = CheckIsSupportMintp(&conn);
    EXPECT_EQ(false, ret);

#define DFS_SESSIONNAME "DistributedFileService/mnt/hmdfs/100/account"
    ASSERT_TRUE(EOK ==
        memcpy_s(
            conn.appInfo.myData.sessionName, SESSION_NAME_MAX_LEN, DFS_SESSIONNAME, (strlen(DFS_SESSIONNAME) + 1)));
    ret = CheckIsSupportMintp(&conn);
    EXPECT_EQ(false, ret);

    conn.appInfo.businessType = BUSINESS_TYPE_BUTT;
    ret = CheckIsSupportMintp(&conn);
    EXPECT_EQ(false, ret);
}

/**
 * @tc.name: UpdateHmlModule001
 * @tc.desc: Test the function UpdateHmlModule abnormal
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, UpdateHmlModule001, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = StartHmlListener(g_ip, &g_port, g_peerUuid, LNN_PROTOCOL_IP);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED, ret);
    ListenerModule moduleType = UNUSE_BUTT;
    UpdateHmlModule(g_ip, g_peerUuid, &moduleType);
    EXPECT_EQ(UNUSE_BUTT, moduleType);
    UpdateHmlModule(g_ip, g_peerUuid, nullptr);
    EXPECT_EQ(UNUSE_BUTT, moduleType);
    UpdateHmlModule(g_ip, nullptr, &moduleType);
    EXPECT_EQ(UNUSE_BUTT, moduleType);
    UpdateHmlModule(nullptr, g_peerUuid, &moduleType);
    EXPECT_EQ(UNUSE_BUTT, moduleType);
    StopHmlListener(DIRECT_CHANNEL_SERVER_HML_START);
}

/**
 * @tc.name: CheckNeedStopMintp001
 * @tc.desc: Test the function CheckNeedStopMintp abnormal
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, CheckNeedStopMintp001, TestSize.Level1)
{
    SessionConn conn = { 0 };
    int32_t ret = CheckNeedStopMintp(&conn);
    EXPECT_FALSE(ret);
    ret = CheckNeedStopMintp(nullptr);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: FillVerifyP2pInfo001
 * @tc.desc: test FillVerifyP2pInfo
 *           Should return directly when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, FillVerifyP2pInfo001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    char myIp[IP_LEN] = MY_IP;
    char peerIp[IP_LEN] = "192.168.8.1";
    VerifyP2pInfo info = { 0 };

    FillVerifyP2pInfo(nullptr, myIp, peerIp, MY_PORT, &info);
    FillVerifyP2pInfo(conn, nullptr, peerIp, MY_PORT, &info);
    FillVerifyP2pInfo(conn, myIp, nullptr, MY_PORT, &info);
    FillVerifyP2pInfo(conn, myIp, peerIp, MY_PORT, nullptr);
    EXPECT_EQ(info.myIp, nullptr);
    EXPECT_EQ(info.peerIp, nullptr);
    SoftBusFree(conn);
}

/*
 * @tc.name: FillVerifyP2pInfo002
 * @tc.desc: test FillVerifyP2pInfo
 *           Should fill peerIp and degrade protocol to LNN_PROTOCOL_IP when peer osType is OH_OS_TYPE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, FillVerifyP2pInfo002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->appInfo.osType = OH_OS_TYPE;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_MINTP;
    char myIp[IP_LEN] = MY_IP;
    char peerIp[IP_LEN] = "192.168.8.1";
    VerifyP2pInfo info = { 0 };

    FillVerifyP2pInfo(conn, myIp, peerIp, MY_PORT, &info);
    EXPECT_EQ(info.myIp, myIp);
    EXPECT_EQ(info.myPort, MY_PORT);
    EXPECT_EQ(info.peerIp, peerIp);
    EXPECT_EQ(info.protocol, LNN_PROTOCOL_IP);
    EXPECT_EQ(info.myUid, conn->appInfo.myData.uid);
    SoftBusFree(conn);
}

/*
 * @tc.name: FillVerifyP2pInfo003
 * @tc.desc: test FillVerifyP2pInfo
 *           Should fill peerIp with null when peer osType is OTHER_OS_TYPE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, FillVerifyP2pInfo003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->appInfo.osType = OTHER_OS_TYPE;
    conn->appInfo.fdProtocol = LNN_PROTOCOL_HTP;
    char myIp[IP_LEN] = MY_IP;
    char peerIp[IP_LEN] = "192.168.8.1";
    VerifyP2pInfo info = { 0 };

    FillVerifyP2pInfo(conn, myIp, peerIp, MY_PORT, &info);
    EXPECT_EQ(info.myIp, myIp);
    EXPECT_EQ(info.peerIp, nullptr);
    EXPECT_EQ(info.protocol, LNN_PROTOCOL_HTP);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransStartTimeSync001
 * @tc.desc: test TransStartTimeSync
 *           Should return SOFTBUS_OK without time sync when peer not support deterministic trans
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, TransStartTimeSync001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->appInfo.isFlashLight = false;
    conn->appInfo.isLowLatency = true;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    (void)memcpy_s(conn->appInfo.myData.addr, IP_LEN, HML_ADDR, strlen(HML_ADDR) + 1);

    int32_t ret = TransStartTimeSync(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(conn);
}

/*
 * @tc.name: ClearP2pSessionConn001
 * @tc.desc: test ClearP2pSessionConn
 *           Should keep session conn when status connected or routeType is not WIFI_P2P
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ClearP2pSessionConn001, TestSize.Level1)
{
    IServerChannelCallBack *testCallBack = TestTransServerGetChannelCb();
    ASSERT_NE(testCallBack, nullptr);
    int32_t ret = TransTdcSetCallBack(testCallBack);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = CreatSessionConnList();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = TEST_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = channelId;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_CONNECTED;
    conn->appInfo.routeType = WIFI_P2P;
    ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(ret, SOFTBUS_OK);

    SessionConn *conn2 = TestSetSessionConn();
    ASSERT_NE(conn2, nullptr);
    conn2->channelId = channelId + 1;
    conn2->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn2->appInfo.routeType = WIFI_STA;
    ret = TransTdcAddSessionConn(conn2);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ClearP2pSessionConn();
    SessionConn *connOut = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_NE(connOut, nullptr);
    ret = GetSessionConnById(channelId, connOut);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = GetSessionConnById(channelId + 1, connOut);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(connOut);
    (void)TransDelSessionConnById(channelId);
    (void)TransDelSessionConnById(channelId + 1);
}

/*
 * @tc.name: ClearP2pSessionConn002
 * @tc.desc: test ClearP2pSessionConn
 *           Should clear session conn when status not connected and routeType is WIFI_P2P
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ClearP2pSessionConn002, TestSize.Level1)
{
    IServerChannelCallBack *testCallBack = TestTransServerGetChannelCb();
    ASSERT_NE(testCallBack, nullptr);
    int32_t ret = TransTdcSetCallBack(testCallBack);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = CreatSessionConnList();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = TEST_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = channelId;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->appInfo.routeType = WIFI_P2P;
    ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ClearP2pSessionConn();
    SessionConn *connOut = (SessionConn *)SoftBusCalloc(sizeof(SessionConn));
    ASSERT_NE(connOut, nullptr);
    ret = GetSessionConnById(channelId, connOut);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(connOut);
}

/*
 * @tc.name: GetModuleByHmlIpTest002
 * @tc.desc: test GetModuleByHmlIp with null ip and unmatched ip in the hml listener list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, GetModuleByHmlIpTest002, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    /* ip is null */
    EXPECT_EQ(GetModuleByHmlIp(nullptr), UNUSE_BUTT);
    /* no item matched in the list */
    EXPECT_EQ(GetModuleByHmlIp("1.2.3.4"), UNUSE_BUTT);
}

/*
 * @tc.name: ClearAllHmlListenerTest001
 * @tc.desc: test ClearAllHmlListener with empty list and with one created hml listener
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ClearAllHmlListenerTest001, TestSize.Level1)
{
    int32_t ret = CreatHmlListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    /* empty list: loop body is not executed */
    ClearAllHmlListener();
    /* create one hml listener then clear all */
    int32_t port = g_port;
    ret = StartHmlListener(g_localIp, &port, g_peerUuid, LNN_PROTOCOL_IP);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_NE(GetModuleByHmlIp(g_localIp), UNUSE_BUTT);
    ClearAllHmlListener();
    EXPECT_EQ(GetModuleByHmlIp(g_localIp), UNUSE_BUTT);
}

/*
 * @tc.name: StartP2pListenerTest002
 * @tc.desc: test StartP2pListener when session ip changed,
 *           old listener is stopped and session conn is cleared
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartP2pListenerTest002, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    StopP2pSessionListener();
    int32_t port = g_port;
    ret = StartP2pListener(g_localIp, &port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_p2pSessionInfo.p2pSessionPort, port);
    /* ip changed: clear session conn, stop old listener, then start new listener fail */
    int32_t newPort = g_port;
    ret = StartP2pListener(g_ip, &newPort, g_peerUuid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);
    EXPECT_EQ(g_p2pSessionInfo.p2pSessionPort, -1);
    /* old peer device info is cleared, only the new peerUuid is added */
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 1);
    StopP2pSessionListener();
}

/*
 * @tc.name: CheckAndAddPeerDeviceInfoTest001
 * @tc.desc: test CheckAndAddPeerDeviceInfo with duplicated uuid and null list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, CheckAndAddPeerDeviceInfoTest001, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ClearTestP2pListenerList();
    CheckAndAddPeerDeviceInfo(g_uuid);
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 1);
    /* duplicated uuid is not added again */
    CheckAndAddPeerDeviceInfo(g_uuid);
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 1);
    /* peerDeviceInfoList is null: return directly */
    DestroySoftBusList(g_p2pSessionInfo.peerDeviceInfoList);
    g_p2pSessionInfo.peerDeviceInfoList = nullptr;
    CheckAndAddPeerDeviceInfo(g_uuid);
    /* restore list for following cases */
    ret = CreateP2pListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: StopP2pListenerByRemoteUuidTest002
 * @tc.desc: test StopP2pListenerByRemoteUuid when peerUuid is not found
 *           and when list count is still above zero after deleting
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StopP2pListenerByRemoteUuidTest002, TestSize.Level1)
{
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    StopP2pSessionListener();
    int32_t port = g_port;
    ret = StartP2pListener(g_localIp, &port, g_uuid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    CheckAndAddPeerDeviceInfo(g_peerUuid);
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 2);
    /* peerUuid not found in the list */
    /* g_udid 与 g_uuid 取值相同会误删节点，改用链表中不存在的 uuid */
    StopP2pListenerByRemoteUuid("ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF02");
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 2);
    /* matched but count is still above zero: listener keeps running */
    StopP2pListenerByRemoteUuid(g_peerUuid);
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 1);
    EXPECT_GT(g_p2pSessionInfo.p2pSessionPort, 0);
    /* matched and count becomes zero: stop listener and clear session info */
    StopP2pListenerByRemoteUuid(g_uuid);
    EXPECT_EQ(g_p2pSessionInfo.peerDeviceInfoList->cnt, 0);
    EXPECT_EQ(g_p2pSessionInfo.p2pSessionPort, -1);
}

/*
 * @tc.name: NotifyP2pSessionConnClearTest002
 * @tc.desc: test NotifyP2pSessionConnClear to traverse the list,
 *           notify open failed and free each session conn
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, NotifyP2pSessionConnClearTest002, TestSize.Level1)
{
    IServerChannelCallBack *testCallBack = TestTransServerGetChannelCb();
    ASSERT_NE(testCallBack, nullptr);
    ASSERT_EQ(TransTdcSetCallBack(testCallBack), SOFTBUS_OK);
    ListNode head;
    ListInit(&head);
    SessionConn *connFirst = TestSetSessionConn();
    ASSERT_NE(connFirst, nullptr);
    connFirst->channelId = 135;
    SessionConn *connSecond = TestSetSessionConn();
    ASSERT_NE(connSecond, nullptr);
    connSecond->channelId = 136;
    ListAdd(&head, &connFirst->node);
    ListAdd(&head, &connSecond->node);
    NotifyP2pSessionConnClear(&head);
    /* 产品 NotifyP2pSessionConnClear 只释放节点内存、不从 head 摘链，调用后 head 仍非空 */
    EXPECT_FALSE(IsListEmpty(&head));
}

/*
 * @tc.name: OpenAuthConnTest003
 * @tc.desc: test OpenAuthConn with CONNECT_HML,
 *           AuthGetHmlConnInfo fails and fallback AuthGetPreferConnInfoWithoutSle fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OpenAuthConnTest003, TestSize.Level1)
{
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    uint32_t reqId = 2;
    int32_t ret = OpenAuthConn(g_uuid, reqId, false, CONNECT_HML);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);
}

/*
 * @tc.name: OnAuthConnOpenedTest003
 * @tc.desc: test OnAuthConnOpened when no session conn matches the requestId,
 *           early exit without open fail callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthConnOpenedTest003, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    OnAuthConnOpened(999999, authHandle);
}

/*
 * @tc.name: OnAuthConnOpenFailedTest002
 * @tc.desc: test OnAuthConnOpenFailed when no session conn matches the requestId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthConnOpenFailedTest002, TestSize.Level1)
{
    OnAuthConnOpenFailed(999998, SOFTBUS_TRANS_OPEN_AUTH_CONN_FAILED);
}

/*
 * @tc.name: OnVerifyP2pRequestTest002
 * @tc.desc: test OnVerifyP2pRequest when unpack success
 *           but getting remote uuid by auth handle fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pRequestTest002, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, AuthGetDeviceUuid).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    VerifyP2pInfo info = { 0 };
    info.myIp = g_localIp;
    info.myPort = g_port;
    info.peerIp = g_ip;
    info.protocol = LNN_PROTOCOL_IP;
    info.myUid = 1;
    char *msg = VerifyP2pPack(&info);
    ASSERT_TRUE(msg != nullptr);
    cJSON *json = cJSON_Parse(msg);
    cJSON_free(msg);
    ASSERT_TRUE(json != nullptr);
    /* unpack success, fail to get remote uuid */
    int32_t ret = OnVerifyP2pRequest(authHandle, 1, json, true);
    EXPECT_NE(ret, SOFTBUS_OK);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnVerifyP2pReplyTest004
 * @tc.desc: test OnVerifyP2pReply when no session conn matches the seq
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pReplyTest004, TestSize.Level1)
{
    cJSON *json = cJSON_CreateObject();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = OnVerifyP2pReply(1, 88887777, json);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnVerifyP2pReplyTest005
 * @tc.desc: test OnVerifyP2pReply when VerifyP2pUnPack fails,
 *           channel open fail is notified and session conn is deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnVerifyP2pReplyTest005, TestSize.Level1)
{
    IServerChannelCallBack *testCallBack = TestTransServerGetChannelCb();
    ASSERT_NE(testCallBack, nullptr);
    ASSERT_EQ(TransTdcSetCallBack(testCallBack), SOFTBUS_OK);
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    int32_t channelId = 137;
    int64_t req = 6666;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = channelId;
    conn->req = req;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);
    cJSON *json = cJSON_CreateObject();
    ASSERT_TRUE(json != nullptr);
    int32_t ret = OnVerifyP2pReply(1, req, json);
    EXPECT_EQ(ret, SOFTBUS_TRANS_VERIFY_P2P_FAILED);
    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(GetSessionConnById(channelId, &check), SOFTBUS_OK);
    cJSON_Delete(json);
}

/*
 * @tc.name: OnP2pVerifyMsgReceivedTest002
 * @tc.desc: test OnP2pVerifyMsgReceived with invalid data, invalid length,
 *           parse json fail and invalid msgType
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnP2pVerifyMsgReceivedTest002, TestSize.Level1)
{
    int32_t channelId = 1;
    /* data is null and len is too small */
    OnP2pVerifyMsgReceived(channelId, nullptr, 0);
    char small[sizeof(int64_t)] = { 0 };
    OnP2pVerifyMsgReceived(channelId, small, sizeof(small));
    /* parse json fail */
    char raw[sizeof(int64_t) + sizeof(int64_t) + 8] = { 0 };
    int64_t msgType = P2P_VERIFY_REPLY;
    (void)memcpy_s(raw, sizeof(raw), &msgType, sizeof(int64_t));
    (void)memcpy_s(raw + sizeof(int64_t) + sizeof(int64_t), 8, "not json", 8);
    OnP2pVerifyMsgReceived(channelId, raw, sizeof(raw));
    /* invalid msgType */
    cJSON *json = cJSON_CreateObject();
    ASSERT_TRUE(json != nullptr);
    char *str = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    ASSERT_TRUE(str != nullptr);
    uint32_t len = sizeof(int64_t) + sizeof(int64_t) + strlen(str) + 1;
    char *data = static_cast<char *>(SoftBusCalloc(len));
    ASSERT_TRUE(data != nullptr);
    int64_t invalidType = 99;
    (void)memcpy_s(data, len, &invalidType, sizeof(int64_t));
    (void)strcpy_s(data + sizeof(int64_t) + sizeof(int64_t), len - sizeof(int64_t) - sizeof(int64_t), str);
    cJSON_free(str);
    OnP2pVerifyMsgReceived(channelId, data, len);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthDataRecvTest002
 * @tc.desc: test OnAuthDataRecv with data length less than one,
 *           authHandle type out of range, unmatched module and parse json fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OnAuthDataRecvTest002, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    AuthHandle invalidHandle = { .authId = 1, .type = AUTH_LINK_TYPE_MAX };
    const char *str = "data";
    AuthTransData data = {
        .module = MODULE_P2P_LISTEN,
        .flag = FLAG_REPLY,
        .seq = 1,
        .len = 0,
        .data = (const uint8_t *)str,
    };
    /* data len < 1 */
    OnAuthDataRecv(authHandle, &data);
    /* authHandle type out of range */
    data.len = AUTH_TRANS_DATA_LEN;
    OnAuthDataRecv(invalidHandle, &data);
    /* module is not MODULE_P2P_LISTEN and MODULE_SESSION_KEY_AUTH */
    data.module = -1;
    OnAuthDataRecv(authHandle, &data);
    /* parse json fail */
    data.module = MODULE_P2P_LISTEN;
    OnAuthDataRecv(authHandle, &data);
}

/*
 * @tc.name: ConnectSocketDirectPeerTest003
 * @tc.desc: test ConnectSocketDirectPeer with too long addr and htp protocol
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, ConnectSocketDirectPeerTest003, TestSize.Level1)
{
    /* addr is too long: strcpy_s fail */
    char longAddr[IP_LEN + 1];
    (void)memset_s(longAddr, sizeof(longAddr), 'A', IP_LEN);
    longAddr[IP_LEN] = '\0';
    int32_t ret = ConnectSocketDirectPeer(longAddr, g_port, g_ip, 0);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
    /* htp protocol: get mac fail or connect fail */
    ret = ConnectSocketDirectPeer(g_ip, g_port, g_localIp, LNN_PROTOCOL_HTP);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: StartTransP2pDirectListenerTest002
 * @tc.desc: test StartTransP2pDirectListener with CONNECT_P2P of non-hml addr,
 *           CONNECT_HML and isFlashLight degrade branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, StartTransP2pDirectListenerTest002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    (void)strcpy_s(conn->appInfo.myData.addr, IP_LEN, g_ip);
    conn->appInfo.myData.port = g_port;
    (void)strcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, g_uuid);
    /* CONNECT_P2P with non-hml addr: start p2p listener fail */
    int32_t ret = StartTransP2pDirectListener(CONNECT_P2P, conn, &conn->appInfo, false);
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(conn->appInfo.fdProtocol, LNN_PROTOCOL_IP);
    /* CONNECT_HML: start hml listener fail */
    ret = StartTransP2pDirectListener(CONNECT_HML, conn, &conn->appInfo, false);
    EXPECT_NE(ret, SOFTBUS_OK);
    /* isFlashLight: ClientOpenHtpChannelPacked result then degrade, start listener fail */
    conn->appInfo.isFlashLight = true;
    ret = StartTransP2pDirectListener(CONNECT_P2P, conn, &conn->appInfo, false);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(conn);
}

/*
 * @tc.name: OpenP2pDirectChannelTest002
 * @tc.desc: test OpenP2pDirectChannel with keyType KEY_TYPE_META,
 *           StartVerifyP2pInfo fails and session conn is cleaned up
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectP2pTest, OpenP2pDirectChannelTest002, TestSize.Level1)
{
    NiceMock<TransTcpDirectCommonInterfaceMock> TransTcpDirectP2pMock;
    EXPECT_CALL(TransTcpDirectP2pMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = CreateP2pListenerList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    (void)strcpy_s(appInfo->myData.addr, IP_LEN, g_localIp);
    appInfo->myData.pid = 1;
    appInfo->myData.uid = 1;
    (void)strcpy_s(appInfo->myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName);
    (void)strcpy_s(appInfo->myData.sessionName, SESSION_NAME_MAX_LEN, g_sessionName);
    (void)strcpy_s(appInfo->peerData.deviceId, DEVICE_ID_SIZE_MAX, "device_not_exist");
    appInfo->keyType = KEY_TYPE_META;
    appInfo->routeType = WIFI_P2P;
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_P2P;
    int32_t channelId = 0;
    ret = OpenP2pDirectChannel(appInfo, &connInfo, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, 0);
    SoftBusFree(appInfo);
    StopP2pSessionListener();
}
}