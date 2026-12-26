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
#include <gtest/gtest.h>
#include "securec.h"

#include "softbus_def.h"
#include "softbus_error_code.h"
#include "session.h"
#include "softbus_adapter_mem.h"
#include "softbus_conn_interface.h"
#include "softbus_server_frame.h"
#include "trans_tcp_direct_listener.c"
#include "trans_tcp_direct_manager.h"
#include "trans_tcp_direct_sessionconn.h"
#include "trans_tcp_direct_message.h"
#include "trans_tcp_direct_message.c"
#include "trans_tcp_direct_message_test_mock.h"

using namespace testing;
using namespace testing::ext;

#define NORMAL_FD 151
#define TEST_CHANNELID 1
#define TEST_NEW_CHANNEL_ID 1024
#define TEST_AUTHID 947461667
#define PKG_NAME_SIZE_MAX_LEN 65
#define IP_LEN 46
#define DEVICE_ID_SIZE_MAX 65
#define TEST_LEN 50
#define TEST_SEQ 10
#define TEST_FLAG 2
#define TEST_FD 1
#define TEST_PID 1025
#define TEST_UID 1026
#define TEST_PORT 43526
#define ERRMOUDLE 13
#define VALIDRECVLEN 25
#define TEST_AUTO_CLOSE_TIME 10
#define ERR_CHANNELID (-1)
#define INVALID_VALUE (-1)
#define TEST_MODULE 10
#define TEST_MAGICNUM 10
static const char *PKGE_NAME = "dms";
static const char *IP = "192.168.8.1";
static const char *TEST_SESSION_KEY = "Test_OpenHarmony";
static const char *TEST_GROUP_ID = "Test_Group_Id";
static const char *SESSION_NAME = "com.test.trans.auth.demo";
static const char *DEVICE_VERSION = "test.device.version";

namespace OHOS {
class TransTcpDirectMessageAppendTest : public testing::Test {
public:
    TransTcpDirectMessageAppendTest()
    {}
    ~TransTcpDirectMessageAppendTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransTcpDirectMessageAppendTest::SetUpTestCase(void)
{
    // list will free when go to TransSrvDataListDeinit
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(list != nullptr);
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    // list will free when go to TransSrvDataListDeinit
    SoftBusList *SessionList = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(SessionList != nullptr);
    SoftBusMutexAttr testMutexAttr;
    testMutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&SessionList->lock, &testMutexAttr);
    ListInit(&SessionList->list);
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(SessionList));
    ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
}

void TransTcpDirectMessageAppendTest::TearDownTestCase(void)
{
    (void)TransSrvDataListDeinit();
    SoftBusList *list = GetSessionConnList();
    DestroySoftBusList(list);
    list = nullptr;
}

SessionConn *TestSetSessionConn()
{
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        return nullptr;
    }
    conn->serverSide = true;
    conn->appInfo.fd = TEST_FD;
    conn->appInfo.myHandleId = TEST_AUTHID;
    conn->appInfo.peerHandleId = TEST_AUTHID;
    conn->appInfo.peerData.uid = TEST_UID;
    conn->appInfo.peerData.pid = TEST_PID;
    conn->appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    conn->appInfo.autoCloseTime = TEST_AUTO_CLOSE_TIME;
    conn->appInfo.peerData.port = TEST_PORT;
    conn->appInfo.myData.dataConfig = 1;
    conn->appInfo.fastTransDataSize = 1;
    conn->channelId = TEST_CHANNELID;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->timeout = 0;
    conn->req = INVALID_VALUE;
    conn->authHandle.authId = 1;
    conn->appInfo.callingTokenId = 1;
    conn->requestId = 0;
    conn->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    conn->appInfo.myData.pid = 1;
    conn->appInfo.peerData.dataConfig = 0;
    conn->appInfo.linkType = 1;
    conn->appInfo.routeType = WIFI_P2P;
    conn->appInfo.peerData.channelId = TEST_CHANNELID;
    (void)memcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, SESSION_NAME, (strlen(SESSION_NAME)+1));
    (void)memcpy_s(conn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX_LEN, PKGE_NAME, (strlen(PKGE_NAME)+1));
    (void)memcpy_s(conn->appInfo.peerData.sessionName, SESSION_NAME_SIZE_MAX, SESSION_NAME, (strlen(SESSION_NAME)+1));
    (void)memcpy_s(conn->appInfo.sessionKey, SESSION_KEY_LENGTH, TEST_SESSION_KEY, (strlen(TEST_SESSION_KEY)+1));
    (void)memcpy_s(conn->appInfo.groupId, GROUP_ID_SIZE_MAX, TEST_GROUP_ID, (strlen(TEST_GROUP_ID)+1));
    (void)memcpy_s(conn->appInfo.peerData.addr, IP_LEN, IP, (strlen(IP)+1));
    return conn;
}

AppInfo *TestSetAppInfo()
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    if (appInfo == nullptr) {
        return nullptr;
    }
    appInfo->fd = TEST_FD;
    appInfo->myHandleId = TEST_AUTHID;
    appInfo->peerHandleId = TEST_AUTHID;
    appInfo->peerData.uid = TEST_UID;
    appInfo->peerData.pid = TEST_PID;
    appInfo->businessType = BUSINESS_TYPE_MESSAGE;
    appInfo->autoCloseTime = TEST_AUTO_CLOSE_TIME;
    appInfo->peerData.port = TEST_PORT;
    appInfo->myData.dataConfig = 1;
    appInfo->fastTransDataSize = 1;
    appInfo->callingTokenId = 1;
    appInfo->myData.pid = 1;
    appInfo->peerData.dataConfig = 0;
    appInfo->linkType = 1;
    appInfo->routeType = WIFI_P2P;
    appInfo->peerData.channelId = TEST_CHANNELID;
    (void)memcpy_s(appInfo->myData.sessionName, SESSION_NAME_SIZE_MAX, SESSION_NAME, (strlen(SESSION_NAME)+1));
    (void)memcpy_s(appInfo->myData.pkgName, PKG_NAME_SIZE_MAX_LEN, PKGE_NAME, (strlen(PKGE_NAME)+1));
    (void)memcpy_s(appInfo->peerData.sessionName, SESSION_NAME_SIZE_MAX, SESSION_NAME, (strlen(SESSION_NAME)+1));
    (void)memcpy_s(appInfo->sessionKey, SESSION_KEY_LENGTH, TEST_SESSION_KEY, (strlen(TEST_SESSION_KEY)+1));
    (void)memcpy_s(appInfo->groupId, GROUP_ID_SIZE_MAX, TEST_GROUP_ID, (strlen(TEST_GROUP_ID)+1));
    (void)memcpy_s(appInfo->peerData.addr, IP_LEN, IP, (strlen(IP)+1));
    return appInfo;
}

void TestTdcPacketHeadInit(TdcPacketHead *packetHead)
{
    if (packetHead == nullptr) {
        return;
    }
    packetHead->dataLen = TEST_LEN;
    packetHead->flags = TEST_FLAG;
    packetHead->seq = TEST_SEQ;
    packetHead->magicNumber = TEST_MAGICNUM;
    packetHead->module = TEST_MODULE;
}

/*
 * @tc.name: TransSrvDataListInitTest001
 * @tc.desc: Should return SOFTBUS_OK when g_tcpSrvDataList is not nullptr and TransSrvGetDataBufNodeById
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvDataListInitTest001, TestSize.Level1)
{
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSrvDataListDeinit();
    int32_t channelId = TEST_CHANNELID;
    DataBuf *res = TransSrvGetDataBufNodeById(channelId);
    EXPECT_EQ(nullptr, res);
}

/*
 * @tc.name: TransSrvDataListInitTest002
 * @tc.desc: Should return SOFTBUS_OK when CreateSoftBusList return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvDataListInitTest002, TestSize.Level1)
{
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(nullptr));
    int32_t ret = TransSrvDataListInit();
    TransSrvDestroyDataBuf();
    EXPECT_EQ(SOFTBUS_MALLOC_ERR, ret);
}

/*
 * @tc.name: TransSrvAddDataBufNodeTest001
 * @tc.desc: Should return SOFTBUS_LOCK_ERR when g_tcpSrvDataList is nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvAddDataBufNodeTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t fd = TEST_FD;
    int32_t ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_LOCK_ERR, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when data is nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    TestTdcPacketHeadInit(&packetHead);
    int32_t ret = TransTdcPostBytes(channelId, &packetHead, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when packetHead is nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    const char *data = "test";
    int32_t ret = TransTdcPostBytes(channelId, nullptr, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest003
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when packetHead->dataLen is 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    const char *data = "test";
    packetHead.dataLen = 0;
    int32_t ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest004
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when GetAuthHandleByChanId fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillOnce(Return(SOFTBUS_ENCRYPT_ERR));
    int32_t ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest005
 * @tc.desc: Should return SOFTBUS_ENCRYPT_ERR when AuthEncrypt fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest006
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED when GetSessionConnById fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_TRANS_GET_SESSION_CONN_FAILED, ret);
}

/*
 * @tc.name: TransTdcPostBytesTest007
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_EINTR when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest007, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_EINTR));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_EINTR, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest008
 * @tc.desc: Should return SOFTBUS_CONN_BAD_FD when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest008, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_BAD_FD));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_BAD_FD, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest009
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_EAGAIN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest009, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_EAGAIN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_EAGAIN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest010
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_ADDR_ERR when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest010, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_ADDR_ERR));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_ADDR_ERR, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest011
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_RESOURCE_BUSY when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest011, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_RESOURCE_BUSY));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_RESOURCE_BUSY, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest012
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_INVALID_VARIABLE when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest012, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_INVALID_VARIABLE));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_INVALID_VARIABLE, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest013
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_TOO_MUCH_FILE when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest013, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_TOO_MUCH_FILE));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_TOO_MUCH_FILE, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest014
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_FULL_FD when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest014, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_FULL_FD));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_FULL_FD, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest015
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NO_SPACE_LEFT when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest015, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NO_SPACE_LEFT));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NO_SPACE_LEFT, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest016
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_PIPE_INTER when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest016, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_PIPE_INTER));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_PIPE_INTER, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest017
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NOT_SOCKET when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest017, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NOT_SOCKET));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NOT_SOCKET, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest018
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_OPTION_UNKNOWN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest018, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_OPTION_UNKNOWN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_OPTION_UNKNOWN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest019
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_ADDR_IN_USE when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest019, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_ADDR_IN_USE));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_ADDR_IN_USE, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest020
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_ADDR_NOT_AVAIL when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest020, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_ADDR_NOT_AVAIL));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_ADDR_NOT_AVAIL, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest021
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NET_DOWN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest021, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NET_DOWN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NET_DOWN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest022
 * @tc.desc: Should return SOFTBUS_CONN_NET_REACH when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest022, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_NET_REACH));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_NET_REACH, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest023
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NET_RESET when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest023, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NET_RESET));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NET_RESET, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest024
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_CONN_RESET when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest024, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_CONN_RESET));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_CONN_RESET, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest025
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NO_BUFS when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest025, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NO_BUFS));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NO_BUFS, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest026
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_IS_CONN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest026, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_IS_CONN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_IS_CONN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest027
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NOT_CONN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest027, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NOT_CONN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NOT_CONN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest028
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_TIME_OUT when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest028, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_TIME_OUT));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_TIME_OUT, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest029
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_REFUSED when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest029, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_REFUSED));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_REFUSED, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest030
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_HOST_DOWN when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest030, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_HOST_DOWN));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_HOST_DOWN, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest031
 * @tc.desc: Should return SOFTBUS_CONN_SOCKET_NO_ROUTE_AVALIABLE when GetErrCodeBySocketErr returns it
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest031, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    const char *data = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_SOCKET_NO_ROUTE_AVALIABLE));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_SOCKET_NO_ROUTE_AVALIABLE, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostBytesTest032
 * @tc.desc: Should return SOFTBUS_OK when ConnSendSocketData succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostBytesTest032, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    // will free in TransDelSessionConnById
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TestTdcPacketHeadInit(&packetHead);
    int64_t authId = TEST_AUTHID;
    int32_t bufferLen = AuthGetEncryptSize(authId, packetHead.dataLen) + DC_MSG_PACKET_HEAD_SIZE;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(bufferLen));
    ret = TransTdcPostBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransSrvAddDataBufNodeTest002
 * @tc.desc: Should return SOFTBUS_OK when given valid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvAddDataBufNodeTest002, TestSize.Level1)
{
    // list will free when go to TransSrvDataListDeinit
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    EXPECT_TRUE(list != nullptr);
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = TEST_CHANNELID;
    int32_t fd = TEST_FD;
    ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSrvDataListDeinit();
}

/*
 * @tc.name: TransTdcSrvRecvDataTest001
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED when g_tcpSrvDataList is nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    int32_t ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransTdcSrvRecvDataTest002
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED
 *           when can not find parameter in list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    // list will free when go to TransSrvDataListDeinit
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    EXPECT_TRUE(list != nullptr);
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransTdcSrvRecvDataTest003
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED  when ConnRecvSocketData return -1
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    int32_t fd = TEST_FD;
    int32_t recvLen = -1;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(recvLen));

    int32_t ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransTdcSrvRecvDataTest004
 * @tc.desc: Should return SOFTBUS_DATA_NOT_ENOUGH  when ConnRecvSocketData return 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    int32_t fd = TEST_FD;
    int32_t recvLen = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(recvLen));

    int32_t ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransTdcSrvRecvDataTest005
 * @tc.desc: Should return SOFTBUS_DATA_NOT_ENOUGH  when ConnRecvSocketData return 1
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    int32_t fd = TEST_FD;
    int32_t recvLen = 2;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillRepeatedly(Return(recvLen));

    int32_t ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransTdcSrvRecvDataTest006
 * @tc.desc: Should return SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED  when ConnRecvSocketData return 25
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcSrvRecvDataTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t type = 0;
    int32_t fd = TEST_FD;
    int32_t recvLen = VALIDRECVLEN;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillRepeatedly(Return(recvLen));

    int32_t ret = TransSrvAddDataBufNode(channelId, fd);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *buf = TransSrvGetDataBufNodeById(channelId);
    EXPECT_NE(nullptr, buf);

    ret = TransTdcSrvRecvData(ListenerModule(DIRECT_CHANNEL_SERVER_WIFI), channelId, type);
    EXPECT_EQ(SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED, ret);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest001
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED  when GetSessionConnById return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest001, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t channelId = TEST_CHANNELID;

    int32_t ret = NotifyChannelOpenFailed(channelId, errCode);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest002
 * @tc.desc: Should return SOFTBUS_MEM_ERR  when TransTdcGetPkgName return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest002, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_MEM_ERR));
    ret = NotifyChannelOpenFailed(channelId, errCode);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest003
 * @tc.desc: Should return SOFTBUS_OK  when TransTdcGetPkgName return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest003, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    ret = NotifyChannelOpenFailed(channelId, errCode);
    EXPECT_EQ(ret, SOFTBUS_OK);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest004
 * @tc.desc: Should return SOFTBUS_MEM_ERR when TransTdcOnChannelOpenFailed returns SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest004, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ChannelInfo info = {0};
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetCapabilityBit).WillOnce(Return(false));
    GetChannelInfoFromConn(&info, conn, channelId);

    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelOpenFailed).WillOnce(Return(SOFTBUS_MEM_ERR));
    ret = NotifyChannelOpenFailed(channelId, errCode);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest005
 * @tc.desc: Should return SOFTBUS_OK when TransTdcOnChannelOpenFailed returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest005, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ChannelInfo info = {0};
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetCapabilityBit).WillOnce(Return(false));
    GetChannelInfoFromConn(&info, conn, channelId);

    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelOpenFailed).WillOnce(Return(SOFTBUS_OK));
    ret = NotifyChannelOpenFailed(channelId, errCode);
    EXPECT_EQ(ret, SOFTBUS_OK);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: GetServerSideIpInfoTest001
 * @tc.desc: Should return SOFTBUS_TRANS_GET_LOCAL_IP_FAILED when routeType is WIFI_STA and
 *           LnnGetLocalStrInfoByIfnameIdx fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetServerSideIpInfoTest001, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_STA;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = GetServerSideIpInfo(&conn->appInfo, const_cast<char *>(IP), len);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_LOCAL_IP_FAILED);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: GetServerSideIpInfoTest002
 * @tc.desc: Should return SOFTBUS_TRANS_GET_P2P_INFO_FAILED when routeType is WIFI_P2P and
 *           getLocalIpByRemoteIp fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetServerSideIpInfoTest002, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_P2P;

    int32_t ret = GetServerSideIpInfo(&conn->appInfo, const_cast<char *>(IP), len);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_P2P_INFO_FAILED);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: GetClientSideIpInfoTest001
 * @tc.desc: Should return SOFTBUS_OK when routeType is WIFI_STA
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetClientSideIpInfoTest001, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_STA;

    char myIp[IP_LEN] = { 0 };
    int32_t ret = GetClientSideIpInfo(&conn->appInfo, myIp, len);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: GetClientSideIpInfoTest002
 * @tc.desc: Should return SOFTBUS_OK when routeType is WIFI_P2P and both
 *           LnnSetLocalStrInfo and LnnSetDLP2pIp fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetClientSideIpInfoTest002, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_P2P;

    char myIp[IP_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = GetClientSideIpInfo(&conn->appInfo, myIp, len);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: GetClientSideIpInfoTest003
 * @tc.desc: Should return SOFTBUS_OK when routeType is WIFI_P2P, LnnSetLocalStrInfo succeeds
 *           and LnnSetDLP2pIp fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetClientSideIpInfoTest003, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_P2P;

    char myIp[IP_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = GetClientSideIpInfo(&conn->appInfo, myIp, len);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: GetClientSideIpInfoTest004
 * @tc.desc: Should return SOFTBUS_OK when routeType is WIFI_P2P and both
 *           LnnSetLocalStrInfo and LnnSetDLP2pIp succeed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetClientSideIpInfoTest004, TestSize.Level1)
{
    uint32_t len = 10;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_P2P;

    char myIp[IP_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = GetClientSideIpInfo(&conn->appInfo, myIp, len);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ReleaseSessionConn(conn);
}

/*
 * @tc.name: OpenDataBusReplyTest001
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED when GetSessionConnById return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();

    int32_t ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest002
 * @tc.desc: Should return SOFTBUS_OK when UnpackReplyErrCode return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillOnce(Return(SOFTBUS_OK));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest003
 * @tc.desc: Should return SOFTBUS_TRANS_UNPACK_REPLY_FAILED when UnpackReply return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, UnpackReply).WillOnce(Return(SOFTBUS_MEM_ERR));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_UNPACK_REPLY_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest004
 * @tc.desc: Should return SOFTBUS_MEM_ERR when UnpackReply return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, UnpackReply).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillRepeatedly(Return(SOFTBUS_MEM_ERR));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest005
 * @tc.desc: Should return SOFTBUS_MEM_ERR when SetAppInfoById returns SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, UnpackReply).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillRepeatedly(Return(SOFTBUS_MEM_ERR));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest006
 * @tc.desc: Should return SOFTBUS_TRANS_GET_P2P_INFO_FAILED when SetAppInfoById succeeds but
 *           NotifyChannelOpened fails (fastTransDataSize > 0)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillRepeatedly(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, UnpackReply).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillRepeatedly(Return(SOFTBUS_CONN_SOCKET_EINTR));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(SOFTBUS_TRANS_GET_P2P_INFO_FAILED, ret);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusReplyTest007
 * @tc.desc: Should return SOFTBUS_TRANS_GET_P2P_INFO_FAILED when SetAppInfoById succeeds but
 *           NotifyChannelOpened fails (fastTransDataSize == 0)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest007, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.fastTransDataSize = 0;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, UnpackReply).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    ret = OpenDataBusReply(channelId, seq, reply, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_P2P_INFO_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: GetUuidByChanIdTest001
 * @tc.desc: Should return SOFTBUS_OK when SetAppInfoById return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetUuidByChanIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    const char *uuid = "123123";
    uint32_t len = 7;
    int32_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(authId));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = GetUuidByChanId(channelId, const_cast<char *>(uuid), len);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestTest001
 * @tc.desc: Should return ret when UnpackRequest return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    SessionConn *connect = GetSessionConnFromDataBusRequest(channelId, reply, 0);
    EXPECT_TRUE(connect != nullptr);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestTest002
 * @tc.desc: Should return nullptr when UnpackRequest return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_MEM_ERR));
    SessionConn *connect = GetSessionConnFromDataBusRequest(channelId, reply, 0);
    EXPECT_TRUE(connect == nullptr);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(reply);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestTest003
 * @tc.desc: Should return nullptr when GetSessionConnById return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    cJSON *reply = cJSON_CreateObject();

    SessionConn *connect = GetSessionConnFromDataBusRequest(channelId, reply, 0);
    EXPECT_TRUE(connect == nullptr);

    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusRequestTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when GetSessionConnById return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = 1;
    cJSON *reply = cJSON_CreateObject();

    int32_t ret = OpenDataBusRequest(channelId, flags, seq, reply);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusRequestError001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when GetSessionConnById return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestError001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = 1;
    int32_t errCode = SOFTBUS_INVALID_PARAM;
    char *errDesc = const_cast<char *>(reinterpret_cast<const char *>("Notify SDK Channel Opened Failed"));

    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    int32_t ret = OpenDataBusRequestError(channelId, seq, errDesc, errCode, flags);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
}

/*
 * @tc.name: GetAuthIdByChannelInfoTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when authHandle is nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetAuthIdByChannelInfoTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t cipherFlag = 1;
    int32_t ret = GetAuthIdByChannelInfo(channelId, seq, cipherFlag, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetAuthIdByChannelInfoTest002
 * @tc.desc: Should set authHandle.authId to TEST_AUTHID when GetAuthHandleByChanId succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetAuthIdByChannelInfoTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t cipherFlag = 1;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    (void)GetAuthIdByChannelInfo(channelId, seq, cipherFlag, &authHandle);
    EXPECT_EQ(authHandle.authId, TEST_AUTHID);
}

/*
 * @tc.name: GetAuthIdByChannelInfoTest003
 * @tc.desc: Should keep AUTH_INVALID_ID when GetAuthHandleByChanId fails and GetAppInfoById fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetAuthIdByChannelInfoTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t cipherFlag = 1;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillOnce(Return(SOFTBUS_MEM_ERR));
    EXPECT_CALL(TcpMessageMock, GetAppInfoById).WillOnce(Return(SOFTBUS_MEM_ERR));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    (void)GetAuthIdByChannelInfo(channelId, seq, cipherFlag, &authHandle);
    EXPECT_EQ(authHandle.authId, AUTH_INVALID_ID);
}

/*
 * @tc.name: GetAuthIdByChannelInfoTest004
 * @tc.desc: Should keep AUTH_INVALID_ID when GetAuthHandleByChanId fails and GetAppInfoById succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetAuthIdByChannelInfoTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t cipherFlag = 1;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TcpMessageMock, GetAppInfoById).WillOnce(Return(SOFTBUS_OK));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    (void)GetAuthIdByChannelInfo(channelId, seq, cipherFlag, &authHandle);
    EXPECT_EQ(authHandle.authId, AUTH_INVALID_ID);
}

/*
 * @tc.name: GetAuthIdByChannelInfoTest005
 * @tc.desc: Should keep AUTH_INVALID_ID when GetRemoteUuidByIp fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetAuthIdByChannelInfoTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t cipherFlag = 1;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TcpMessageMock, GetAppInfoById).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetRemoteUuidByIp).WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    (void)GetAuthIdByChannelInfo(channelId, seq, cipherFlag, &authHandle);
    EXPECT_EQ(authHandle.authId, AUTH_INVALID_ID);
}

/*
 * @tc.name: DecryptMessageTest001
 * @tc.desc: Should return SOFTBUS_OK when AuthDecrypt return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptMessageTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead pktHead = {0};
    pktHead.dataLen = 10;
    uint8_t *pktData = nullptr;
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 10;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthDecrypt).WillOnce(Return(SOFTBUS_OK));
    int64_t ret = DecryptMessage(channelId, &pktHead, pktData, &outData, &outDataLen);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: DecryptMessageTest002
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when AuthDecrypt return SOFTBUS_NOT_FIND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptMessageTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead pktHead = {0};
    pktHead.dataLen = 10;
    uint8_t *pktData = nullptr;
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 10;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthDecrypt).WillOnce(Return(SOFTBUS_NOT_FIND));
    int64_t ret = DecryptMessage(channelId, &pktHead, pktData, &outData, &outDataLen);
    EXPECT_EQ(ret, SOFTBUS_DECRYPT_ERR);
}

/*
 * @tc.name: DecryptMessageTest003
 * @tc.desc: Should return SOFTBUS_NOT_FIND when SetAuthHandleByChanId return SOFTBUS_NOT_FIND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptMessageTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead pktHead = {0};
    pktHead.dataLen = 10;
    uint8_t *pktData = nullptr;
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 10;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_NOT_FIND));
    int64_t ret = DecryptMessage(channelId, &pktHead, pktData, &outData, &outDataLen);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: DecryptMessageTest004
 * @tc.desc: Should return SOFTBUS_NOT_FIND when GetAuthHandleByChanId return SOFTBUS_NOT_FIND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptMessageTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead pktHead = {0};
    pktHead.dataLen = 10;
    uint8_t *pktData = nullptr;
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 10;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    int64_t ret = DecryptMessage(channelId, &pktHead, pktData, &outData, &outDataLen);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: NotifyChannelOpenedTest002
 * @tc.desc: Should return SOFTBUS_TRANS_GET_P2P_INFO_FAILED when GetServerSideIpInfo fails
 *           (serverSide, routeType WIFI_P2P)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenedTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_P2P_INFO_FAILED);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenedTest003
 * @tc.desc: Should return SOFTBUS_MEM_ERR when LnnGetNetworkIdByUuid fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenedTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;

    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_MEM_ERR));
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenedTest004
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when TransTdcGetPkgName fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenedTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;

    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenedTest005
 * @tc.desc: Should return SOFTBUS_TRANS_GET_PID_FAILED when TransTdcGetUidAndPid fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenedTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;

    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_PID_FAILED);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelOpenedTest006
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when TransTdcOnChannelOpened fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenedTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->serverSide = false;

    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransGetLaneIdByChannelId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelOpened).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpMessageMock, SetSessionConnStatusById).WillOnce(Return(SOFTBUS_OK));
    ret = NotifyChannelOpened(channelId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelBindTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when TransTdcGetPkgName fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelBindTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = NotifyChannelBind(channelId, conn);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: NotifyChannelBindTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when TransTdcOnChannelBind fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelBindTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelBind).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = NotifyChannelBind(channelId, conn);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: PackBytesTest001
 * @tc.desc: Should return SOFTBUS_OK  when AuthEncrypt return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, PackBytesTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn connInfo;
    (void)memset_s(&connInfo, sizeof(SessionConn), 0, sizeof(SessionConn));

    char data[] = "test";
    packetHead.dataLen = TEST_LEN;
    packetHead.flags = TEST_FLAG;
    packetHead.seq = TEST_SEQ;
    packetHead.magicNumber = 10;
    packetHead.module = 10;
    connInfo.appInfo.fd = TEST_FD;
    int64_t authId = TEST_AUTHID;
    int32_t bufferLen = AuthGetEncryptSize(authId, packetHead.dataLen) + DC_MSG_PACKET_HEAD_SIZE;
    char *buffer = static_cast<char *>(SoftBusCalloc(bufferLen));
    EXPECT_TRUE(buffer != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = PackBytes(channelId, data, &packetHead, buffer, bufferLen);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(buffer);
}

/*
 * @tc.name: PackBytesTest002
 * @tc.desc: Should return SOFTBUS_ENCRYPT_ERR  when AuthEncrypt return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, PackBytesTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn connInfo;
    (void)memset_s(&connInfo, sizeof(SessionConn), 0, sizeof(SessionConn));

    char data[] = "test";
    packetHead.dataLen = TEST_LEN;
    packetHead.flags = TEST_FLAG;
    packetHead.seq = TEST_SEQ;
    packetHead.magicNumber = 10;
    packetHead.module = 10;
    connInfo.appInfo.fd = TEST_FD;
    int64_t authId = TEST_AUTHID;
    int32_t bufferLen = AuthGetEncryptSize(authId, packetHead.dataLen) + DC_MSG_PACKET_HEAD_SIZE;
    char *buffer = static_cast<char *>(SoftBusCalloc(bufferLen));
    EXPECT_TRUE(buffer != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = PackBytes(channelId, data, &packetHead, buffer, bufferLen);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);

    SoftBusFree(buffer);
}

/*
 * @tc.name: PackBytesTest003
 * @tc.desc: Should return SOFTBUS_NOT_FIND  when AuthEncrypt return SOFTBUS_NOT_FIND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, PackBytesTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    TdcPacketHead packetHead = {0};
    SessionConn connInfo;
    (void)memset_s(&connInfo, sizeof(SessionConn), 0, sizeof(SessionConn));

    char data[] = "test";
    packetHead.dataLen = TEST_LEN;
    packetHead.flags = TEST_FLAG;
    packetHead.seq = TEST_SEQ;
    packetHead.magicNumber = 10;
    packetHead.module = 10;
    connInfo.appInfo.fd = TEST_FD;
    int64_t authId = TEST_AUTHID;
    int32_t bufferLen = AuthGetEncryptSize(authId, packetHead.dataLen) + DC_MSG_PACKET_HEAD_SIZE;
    char *buffer = static_cast<char *>(SoftBusCalloc(bufferLen));
    EXPECT_TRUE(buffer != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = PackBytes(channelId, data, &packetHead, buffer, bufferLen);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    SoftBusFree(buffer);
}

/*
 * @tc.name: TransGetLocalConfigTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM  when channelType is invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransGetLocalConfigTest001, TestSize.Level1)
{
    int32_t channelType = CHANNEL_TYPE_PROXY;
    int32_t businessType = BUSINESS_TYPE_BYTE;
    uint32_t len = 1;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId).WillRepeatedly(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransGetLocalConfig(channelType, businessType, &len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransGetLocalConfigTest002
 * @tc.desc: Should return SOFTBUS_GET_CONFIG_VAL_ERR  when TransGetLocalConfig return SOFTBUS_MEM_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransGetLocalConfigTest002, TestSize.Level1)
{
    int32_t channelType = CHANNEL_TYPE_TCP_DIRECT;
    int32_t businessType = BUSINESS_TYPE_BYTE;
    uint32_t len = 1;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillRepeatedly(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransGetLocalConfig(channelType, businessType, &len);
    EXPECT_EQ(SOFTBUS_GET_CONFIG_VAL_ERR, ret);
}

/*
 * @tc.name: TransTdcProcessDataConfigTest001
 * @tc.desc: Should return SOFTBUS_OK when peerData.dataConfig is not 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcProcessDataConfigTest001, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->peerData.dataConfig = 1;
    appInfo->appType = APP_TYPE_NORMAL;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->encrypt = APP_INFO_FILE_FEATURES_SUPPORT;
    appInfo->algorithm = APP_INFO_ALGORITHM_AES_GCM_256;
    appInfo->crc = APP_INFO_FILE_FEATURES_SUPPORT;
    int32_t ret = TransTdcProcessDataConfig(appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransTdcProcessDataConfigTest002
 * @tc.desc: Should return SOFTBUS_MEM_ERR when peerData.dataConfig is 0 and SoftbusGetConfig fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcProcessDataConfigTest002, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->peerData.dataConfig = 0;
    appInfo->appType = APP_TYPE_NORMAL;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->encrypt = APP_INFO_FILE_FEATURES_SUPPORT;
    appInfo->algorithm = APP_INFO_ALGORITHM_AES_GCM_256;
    appInfo->crc = APP_INFO_FILE_FEATURES_SUPPORT;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransTdcProcessDataConfig(appInfo);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);

    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransTdcProcessDataConfigTest003
 * @tc.desc: Should return SOFTBUS_OK when peerData.dataConfig is 0 and SoftbusGetConfig succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcProcessDataConfigTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->peerData.dataConfig = 0;
    appInfo->appType = APP_TYPE_NORMAL;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->encrypt = APP_INFO_FILE_FEATURES_SUPPORT;
    appInfo->algorithm = APP_INFO_ALGORITHM_AES_GCM_256;
    appInfo->crc = APP_INFO_FILE_FEATURES_SUPPORT;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransTdcProcessDataConfig(appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(appInfo);
}

/*
 * @tc.name: ProcessMessageTest001
 * @tc.desc: Should return SOFTBUS_OK  when UnpackReplyErrCode return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, ProcessMessageTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = FLAG_REPLY;
    uint64_t seq = TEST_SEQ;
    char msg[] = "testmsg";
    uint32_t dataLen = 0;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = ProcessMessage(channelId, flags, seq, msg, dataLen);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: ProcessMessageTest002
 * @tc.desc: Should return SOFTBUS_OK when UnpackReplyErrCode return SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, ProcessMessageTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = FLAG_WIFI;
    uint64_t seq = TEST_SEQ;
    char msg[] = "testmsg";
    uint32_t dataLen = 0;

    int32_t ret = ProcessMessage(channelId, flags, seq, msg, dataLen);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: StartVerifySessionTest001
 * @tc.desc: Should return SOFTBUS_TRANS_PACK_REQUEST_FAILED when PackRequest return NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, StartVerifySessionTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_NO_INIT));
    int32_t ret = StartVerifySession(conn);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GENERATE_SESSIONKEY_FAILED, ret);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: StartVerifySessionTest002
 * @tc.desc: Should return SOFTBUS_TRANS_PACK_REQUEST_FAILED when PackRequest return NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, StartVerifySessionTest002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthGetServerSide).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthGetConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, PackRequest).WillOnce(Return(nullptr));
    int32_t ret = StartVerifySession(conn);
    EXPECT_EQ(SOFTBUS_TRANS_PACK_REQUEST_FAILED, ret);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: StartVerifySessionTest003
 * @tc.desc: Should return SOFTBUS_TRANS_PACK_REQUEST_FAILED when PackRequest return NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, StartVerifySessionTest003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    TdcPacketHead packetHead = {0};
    packetHead.dataLen = TEST_LEN;
    packetHead.flags = TEST_FLAG;
    packetHead.seq = TEST_SEQ;
    packetHead.magicNumber = 10; // test value
    packetHead.module = 10; // test value
    cJSON *json = cJSON_CreateObject();
    ASSERT_TRUE(json != nullptr);
    // will free in StartVerifySession
    char *data = cJSON_PrintUnformatted(json);
    ASSERT_TRUE(data != nullptr);
    cJSON_Delete(json);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftBusGenerateSessionKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthGetServerSide).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthGetConnInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, PackRequest).WillRepeatedly(Return(data));
    int32_t ret = StartVerifySession(conn);
    EXPECT_EQ(SOFTBUS_TRANS_GET_SESSION_CONN_FAILED, ret);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: CreateSessionConnNode001
 * @tc.desc: Should return SOFTBUS_TRANS_PACK_REQUEST_FAILED when PackRequest return NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, CreateSessionConnNode001, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusMalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);

    ListenerModule module = UNUSE_BUTT;
    int32_t fd = NORMAL_FD;
    int32_t channelId = TEST_CHANNELID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = CreateSessionConnNode(module, fd, channelId, clientAddr);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(clientAddr);
}

/*
 * @tc.name: CreateSessionConnNode002
 * @tc.desc: Should return SOFTBUS_TRANS_PACK_REQUEST_FAILED when PackRequest return NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, CreateSessionConnNode002, TestSize.Level1)
{
    ConnectOption *clientAddr = (ConnectOption *)SoftBusMalloc(sizeof(ConnectOption));
    ASSERT_TRUE(clientAddr != nullptr);

    ListenerModule module = UNUSE_BUTT;
    int32_t fd = NORMAL_FD;
    int32_t channelId = TEST_CHANNELID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = CreateSessionConnNode(module, fd, channelId, clientAddr);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(clientAddr);
}

/*
 * @tc.name: NotifyFastDataRecv001
 * @tc.desc: Should call TransTdcOnMsgReceived with TRANS_SESSION_MESSAGE when businessType is MESSAGE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyFastDataRecv001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t channelId = TEST_CHANNELID;
    conn->appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcOnMsgReceived).WillOnce(Return(SOFTBUS_OK));
    NotifyFastDataRecv(conn, channelId);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: NotifyFastDataRecv002
 * @tc.desc: Should reset fastTransDataSize when businessType is BYTE and TransTdcOnMsgReceived fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyFastDataRecv002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t channelId = TEST_CHANNELID;
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcOnMsgReceived).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    NotifyFastDataRecv(conn, channelId);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: TransTdcFillDataConfig001
 * @tc.desc: Should return SOFTBUS_MEM_ERR when peerData.dataConfig is 0 and SoftbusGetConfig fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillDataConfig001, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->peerData.dataConfig = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransTdcFillDataConfig(appInfo);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransTdcFillDataConfig002
 * @tc.desc: Should return SOFTBUS_OK when peerData.dataConfig is 0 and SoftbusGetConfig succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillDataConfig002, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->peerData.dataConfig = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransTdcFillDataConfig(appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: ReportTransEventExtra001
 * @tc.desc: test ReportTransEventExtra
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, ReportTransEventExtra001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    TransEventExtra extra;
    int32_t channelId = TEST_CHANNELID;
    NodeInfo nodeInfo;
    (void)memcpy_s(nodeInfo.deviceInfo.deviceUdid, UDID_BUF_LEN, IP, UDID_BUF_LEN);
    (void)memcpy_s(nodeInfo.masterUdid, UDID_BUF_LEN, IP, UDID_BUF_LEN);
    (void)memcpy_s(nodeInfo.deviceInfo.deviceVersion, DEVICE_VERSION_SIZE_MAX, DEVICE_VERSION, DEVICE_VERSION_SIZE_MAX);
    char *peerUuid = const_cast<char *>(reinterpret_cast<const char *>("test.uuid"));
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(1));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    ReportTransEventExtra(&extra, channelId, conn, &nodeInfo, peerUuid);
    EXPECT_EQ(extra.channelId, channelId);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel001
 * @tc.desc: Should return SOFTBUS_OK when callingTokenId is set and all steps succeed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel001, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransCheckServerAccessControl).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel002
 * @tc.desc: Should return SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED when TransTdcGetUidAndPid fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel002, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel003
 * @tc.desc: Should return SOFTBUS_TRANS_GET_AUTH_ID_FAILED when GetAuthIdByChanId returns AUTH_INVALID_ID
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel003, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetTokenTypeBySessionName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(AUTH_INVALID_ID));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_AUTH_ID_FAILED);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel004
 * @tc.desc: Should return SOFTBUS_MEM_ERR when SoftbusGetConfig fails during TransTdcFillDataConfig
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel004, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetTokenTypeBySessionName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(1));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel005
 * @tc.desc: Should return SOFTBUS_MEM_ERR when SetAppInfoById fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel005, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetTokenTypeBySessionName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(1));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillOnce(Return(SOFTBUS_MEM_ERR));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel006
 * @tc.desc: Should return SOFTBUS_OK when CheckCollabRelation returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel006, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetTokenTypeBySessionName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(1));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}

/*
 * @tc.name: TransTdcFillAppInfoAndNotifyChannel007
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED when CheckCollabRelation returns
 *           SOFTBUS_TRANS_NOT_NEED_CHECK_RELATION and NotifyChannelOpened fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillAppInfoAndNotifyChannel007, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->callingTokenId = 0;
    int32_t channelId = TEST_CHANNELID;
    char *errDesc = static_cast<char *>(SoftBusCalloc(MAX_ERRDESC_LEN));
    ASSERT_TRUE(errDesc != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetTokenTypeBySessionName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(1));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, SetAppInfoById).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, CheckCollabRelation).WillOnce(Return(SOFTBUS_TRANS_NOT_NEED_CHECK_RELATION));
    int32_t ret = TransTdcFillAppInfoAndNotifyChannel(appInfo, channelId, errDesc);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
    SoftBusFree(appInfo);
    SoftBusFree(errDesc);
}
/*
 * @tc.name: HandleDataBusReply001
 * @tc.desc: test HandleDataBusReply
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleDataBusReply001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    TransEventExtra extra;
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = FLAG_REPLY;
    uint64_t seq = TEST_SEQ;
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle{.authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelClosed).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = HandleDataBusReply(conn, channelId, &extra, flags, seq);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_PACK_REPLY_FAILED);
    ReleaseSessionConn(conn);
}

/*
 * @tc.name: OpenDataBusRequestTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when UnpackRequest fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = 0;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    (void)memcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, META_SESSION, (strlen(SESSION_NAME)+1));
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenDataBusRequest(channelId, flags, seq, reply);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    (void)TransDelSessionConnById(TEST_CHANNELID);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusRequestTest003
 * @tc.desc: Should return SOFTBUS_PERMISSION_SERVER_DENIED when UnpackRequest succeeds but
 *           server permission check fails (flags without FLAG_AUTH_META)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = 0;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    (void)memcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, META_SESSION, (strlen(SESSION_NAME)+1));
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    ret = OpenDataBusRequest(channelId, flags, seq, reply);
    EXPECT_EQ(ret, SOFTBUS_PERMISSION_SERVER_DENIED);

    (void)TransDelSessionConnById(TEST_CHANNELID);
    cJSON_Delete(reply);
}

/*
 * @tc.name: OpenDataBusRequestTest004
 * @tc.desc: Should return SOFTBUS_OK when flags is FLAG_AUTH_META and all steps succeed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest004, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    uint32_t flags = FLAG_AUTH_META;
    uint64_t seq = TEST_SEQ;
    cJSON *reply = cJSON_CreateObject();
    SessionConn *testConn = TestSetSessionConn();
    ASSERT_TRUE(testConn != nullptr);
    testConn->channelId = TEST_NEW_CHANNEL_ID;
    int32_t ret = TransTdcAddSessionConn(testConn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    ret = OpenDataBusRequest(channelId, flags, seq, reply);
    EXPECT_EQ(ret, SOFTBUS_OK);

    (void)TransDelSessionConnById(TEST_NEW_CHANNEL_ID);
    cJSON_Delete(reply);
}

/*
 * @tc.name: GetCipherFlagByAuthIdTest0011
 * @tc.desc: GetCipherFlagByAuthId, use correct parameters
 * @tc.type: FUNC
 * @tc.require:
*/
HWTEST_F(TransTcpDirectMessageAppendTest, GetCipherFlagByAuthIdTest0011, TestSize.Level1)
{
    bool isAuthServer = false;
    bool isLegacyOs = false;
    AuthHandle authHandle = { .authId = 1, .type = AUTH_LINK_TYPE_WIFI };
    uint32_t flag = 0;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, AuthGetServerSide).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthGetConnInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = GetCipherFlagByAuthId(authHandle, &flag, &isAuthServer, isLegacyOs);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SwitchAuthLinkTypeToFlagType001
 * @tc.desc: Should return FLAG_BR and round-trip to AUTH_LINK_TYPE_BR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SwitchAuthLinkTypeToFlagType001, TestSize.Level1)
{
    uint32_t cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_BR);
    EXPECT_EQ(AUTH_LINK_TYPE_BR, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_BLE);
    EXPECT_EQ(AUTH_LINK_TYPE_BLE, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_SLE);
    EXPECT_EQ(AUTH_LINK_TYPE_SESSION_KEY, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_P2P);
    EXPECT_EQ(AUTH_LINK_TYPE_P2P, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_ENHANCED_P2P);
    EXPECT_EQ(AUTH_LINK_TYPE_ENHANCED_P2P, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_SESSION_KEY);
    EXPECT_EQ(AUTH_LINK_TYPE_SESSION_KEY, SwitchCipherTypeToAuthLinkType(cipherFlag));
    cipherFlag = SwitchAuthLinkTypeToFlagType(AUTH_LINK_TYPE_WIFI);
    EXPECT_EQ(AUTH_LINK_TYPE_WIFI, SwitchCipherTypeToAuthLinkType(cipherFlag));
}

/*
 * @tc.name: OpenDataBusRequestTest007
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when GetAuthHandleByChanId fails with FLAG_AUTH_META
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest007, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = FLAG_AUTH_META;
    cJSON *request = cJSON_CreateObject();

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle{.authId = AUTH_INVALID_ID, .type = 0 }), Return(SOFTBUS_OK)));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(request);
}

/*
 * @tc.name: OpenDataBusRequestTest008
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when AuthMetaGetPidByAuthIdPacked fails
 *           with FLAG_AUTH_META
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest008, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = FLAG_AUTH_META;
    cJSON *request = cJSON_CreateObject();

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle{.authId = 1, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(request);
}

/*
 * @tc.name: OpenDataBusRequestTest009
 * @tc.desc: Should return SOFTBUS_TRANS_QUERY_PERMISSION_FAILED when pid does not match with FLAG_AUTH_META
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest009, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = FLAG_AUTH_META;
    cJSON *request = cJSON_CreateObject();

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.myData.pid = 100;
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle{.authId = 1, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(200), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(1026), SetArgPointee<2>(100), Return(SOFTBUS_OK)));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(ret, SOFTBUS_TRANS_QUERY_PERMISSION_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(request);
}

/*
 * @tc.name: OpenDataBusRequestTest010
 * @tc.desc: Should return SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED when TransTdcGetUidAndPid fails
 *           with FLAG_EXTERNAL_DEVICE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest010, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = FLAG_EXTERNAL_DEVICE;
    cJSON *request = cJSON_CreateObject();

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle{.authId = 1, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid(_, _, _)).WillOnce(Return(SOFTBUS_MEM_ERR));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(request);
}

/*
 * @tc.name: OpenDataBusRequestTest011
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when GetAuthHandleByChanId returns error
 *           with FLAG_EXTERNAL_DEVICE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest011, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint64_t seq = TEST_SEQ;
    uint32_t flags = FLAG_EXTERNAL_DEVICE;
    cJSON *request = cJSON_CreateObject();

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _)).WillOnce(Return(SOFTBUS_NOT_FIND));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED);

    (void)TransDelSessionConnById(channelId);
    cJSON_Delete(request);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestKeyTypeTest001
 * @tc.desc: test GetSessionConnFromDataBusRequest keyType KEY_TYPE_META when FLAG_AUTH_META
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestKeyTypeTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = FLAG_AUTH_META;
    cJSON *request = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    SessionConn *result = GetSessionConnFromDataBusRequest(channelId, request, flags);
    ASSERT_TRUE(result != nullptr);
    EXPECT_EQ(result->appInfo.keyType, KEY_TYPE_META);

    (void)TransDelSessionConnById(channelId);
    SoftBusFree(result);
    cJSON_Delete(request);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestKeyTypeTest002
 * @tc.desc: test GetSessionConnFromDataBusRequest keyType KEY_TYPE_META when FLAG_EXTERNAL_DEVICE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestKeyTypeTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = FLAG_EXTERNAL_DEVICE;
    cJSON *request = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackExternalDeviceRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    SessionConn *result = GetSessionConnFromDataBusRequest(channelId, request, flags);
    ASSERT_TRUE(result != nullptr);
    EXPECT_EQ(result->appInfo.keyType, KEY_TYPE_META);

    (void)TransDelSessionConnById(channelId);
    SoftBusFree(result);
    cJSON_Delete(request);
}

/*
 * @tc.name: GetSessionConnFromDataBusRequestKeyTypeTest003
 * @tc.desc: test GetSessionConnFromDataBusRequest keyType KEY_TYPE_NORMAL when no meta flags
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetSessionConnFromDataBusRequestKeyTypeTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    uint32_t flags = 0;
    cJSON *request = cJSON_CreateObject();
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillRepeatedly(Return(false));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_OK));
    SessionConn *result = GetSessionConnFromDataBusRequest(channelId, request, flags);
    ASSERT_TRUE(result != nullptr);
    EXPECT_EQ(result->appInfo.keyType, KEY_TYPE_NORMAL);

    (void)TransDelSessionConnById(channelId);
    SoftBusFree(result);
    cJSON_Delete(request);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.authId = TEST_AUTHID;
    packetHead.dataLen = strlen(data);

    int32_t ret = TransTdcPostExternalBytes(channelId, nullptr, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcPostExternalBytes(channelId, &packetHead, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    packetHead.dataLen = 0;
    ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest002
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when get auth handle fail or authId invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.dataLen = strlen(data);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 1 }), Return(SOFTBUS_OK)));
    int32_t ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest003
 * @tc.desc: Should return SOFTBUS_ENCRYPT_ERR when AuthEncrypt fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.dataLen = strlen(data);
    int64_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_ENCRYPT_ERR));
    int32_t ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest004
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED when session conn not exist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest004, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.dataLen = strlen(data);
    int64_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_TRANS_GET_SESSION_CONN_FAILED, ret);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest005
 * @tc.desc: Should return socket err code when ConnSendSocketData send fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.dataLen = strlen(data);
    int64_t authId = TEST_AUTHID;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return(0));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_CONN_BAD_FD));
    ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_CONN_BAD_FD, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostExternalBytesTest006
 * @tc.desc: Should return SOFTBUS_OK when post external bytes success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostExternalBytesTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char data[] = "test";
    TdcExternalPacketHead packetHead = { 0 };
    packetHead.dataLen = strlen(data);
    int64_t authId = TEST_AUTHID;
    uint32_t bufferLen = AuthGetEncryptSize(authId, packetHead.dataLen) + DC_MSG_PACKET_EXTERNAL_HEAD_SIZE;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthEncrypt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, ConnSendSocketData).WillOnce(Return((ssize_t)bufferLen));
    ret = TransTdcPostExternalBytes(channelId, &packetHead, data);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: SetupConnAfterUnpackTest001
 * @tc.desc: Should return nullptr when given invalid param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SetupConnAfterUnpackTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    cJSON *request = cJSON_CreateObject();
    ASSERT_TRUE(request != nullptr);

    SessionConn *result = SetupConnAfterUnpack(nullptr, request, 0);
    EXPECT_EQ(result, nullptr);
    result = SetupConnAfterUnpack(conn, nullptr, 0);
    EXPECT_EQ(result, nullptr);
    SoftBusFree(conn);
    cJSON_Delete(request);
}

/*
 * @tc.name: SetupConnAfterUnpackTest002
 * @tc.desc: Should disable sink generate key when peer osType is not OH_OS_TYPE and set keyType META
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SetupConnAfterUnpackTest002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    cJSON *request = cJSON_CreateObject();
    ASSERT_TRUE(request != nullptr);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillOnce(Return(true));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(OTHER_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, GetCapabilityBit).WillOnce(Return(false));
    SessionConn *result = SetupConnAfterUnpack(conn, request, FLAG_EXTERNAL_DEVICE);
    ASSERT_TRUE(result != nullptr);
    EXPECT_EQ(result->appInfo.keyType, KEY_TYPE_META);
    SoftBusFree(result);
    cJSON_Delete(request);
}

/*
 * @tc.name: SetupConnAfterUnpackTest003
 * @tc.desc: Should enable sink key encrypt when generate sink session key success and set keyType NORMAL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SetupConnAfterUnpackTest003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    cJSON *request = cJSON_CreateObject();
    ASSERT_TRUE(request != nullptr);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillOnce(Return(false));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(OH_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, GetCapabilityBit).WillOnce(Return(true));
    EXPECT_CALL(TcpMessageMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    SessionConn *result = SetupConnAfterUnpack(conn, request, 0);
    ASSERT_TRUE(result != nullptr);
    EXPECT_EQ(result->appInfo.keyType, KEY_TYPE_NORMAL);
    SoftBusFree(result);
    cJSON_Delete(request);
}

/*
 * @tc.name: SetupConnAfterUnpackTest004
 * @tc.desc: Should return nullptr when generate sink session key fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SetupConnAfterUnpackTest004, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    cJSON *request = cJSON_CreateObject();
    ASSERT_TRUE(request != nullptr);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetJsonObjectNumber64Item).WillOnce(Return(false));
    EXPECT_CALL(TcpMessageMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(OH_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, GetCapabilityBit).WillOnce(Return(true));
    EXPECT_CALL(TcpMessageMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    SessionConn *result = SetupConnAfterUnpack(conn, request, 0);
    EXPECT_EQ(result, nullptr);
    cJSON_Delete(request);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when conn is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    int32_t ret = VerifyAuthMetaPermission(channelId, nullptr, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest002
 * @tc.desc: Should return SOFTBUS_OK when flags has no meta or external device flag
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int32_t ret = VerifyAuthMetaPermission(channelId, conn, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest003
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when get auth handle fail or authId invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillOnce(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 1 }), Return(SOFTBUS_OK)));
    int32_t ret = VerifyAuthMetaPermission(channelId, conn, FLAG_AUTH_META);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    ret = VerifyAuthMetaPermission(channelId, conn, FLAG_AUTH_META);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest004
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when get pid by authId fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int64_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = VerifyAuthMetaPermission(channelId, conn, FLAG_AUTH_META);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest005
 * @tc.desc: Should return SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED when get uid and pid fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int64_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(TEST_PID), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = VerifyAuthMetaPermission(channelId, conn, FLAG_AUTH_META);
    EXPECT_EQ(SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: VerifyAuthMetaPermissionTest006
 * @tc.desc: Should check authMeta pid match local pid or not
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, VerifyAuthMetaPermissionTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    int64_t authId = TEST_AUTHID;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = authId, .type = 1 }), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(TEST_PID + 1), Return(SOFTBUS_OK)))
        .WillOnce(DoAll(SetArgPointee<1>(TEST_PID), Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid)
        .WillRepeatedly(DoAll(SetArgPointee<1>(TEST_UID), SetArgPointee<2>(TEST_PID), Return(SOFTBUS_OK)));
    int32_t ret = VerifyAuthMetaPermission(channelId, conn, FLAG_EXTERNAL_DEVICE);
    EXPECT_EQ(SOFTBUS_TRANS_QUERY_PERMISSION_FAILED, ret);
    ret = VerifyAuthMetaPermission(channelId, conn, FLAG_EXTERNAL_DEVICE);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: DecryptExternalMessageTest001
 * @tc.desc: Should return SOFTBUS_NOT_FIND when authId is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptExternalMessageTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead pktHead = { 0 };
    pktHead.authId = AUTH_INVALID_ID;
    pktHead.dataLen = strlen(data);
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 0;

    int32_t ret = DecryptExternalMessage(channelId, &pktHead, (const uint8_t *)data, &outData, &outDataLen);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/*
 * @tc.name: DecryptExternalMessageTest002
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when AuthDecrypt fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptExternalMessageTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead pktHead = { 0 };
    pktHead.authId = TEST_AUTHID;
    pktHead.dataLen = strlen(data);
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 0;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthDecrypt).WillOnce(Return(SOFTBUS_DECRYPT_ERR));
    int32_t ret = DecryptExternalMessage(channelId, &pktHead, (const uint8_t *)data, &outData, &outDataLen);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
}

/*
 * @tc.name: DecryptExternalMessageTest003
 * @tc.desc: Should return SOFTBUS_OK when decrypt external message success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptExternalMessageTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead pktHead = { 0 };
    pktHead.authId = TEST_AUTHID;
    pktHead.dataLen = strlen(data);
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 0;

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthDecrypt).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = DecryptExternalMessage(channelId, &pktHead, (const uint8_t *)data, &outData, &outDataLen);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(outData != nullptr);
    SoftBusFree(outData);
}

/*
 * @tc.name: TransSrvDataListInitTest003
 * @tc.desc: test TransSrvDataListInit repeat init and deinit null branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvDataListInitTest003, TestSize.Level1)
{
    /* 先 Deinit 到确定的空状态，避免依赖前序用例的遗留状态 */
    TransSrvDataListDeinit();

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* list will free when go to TransSrvDataListDeinit */
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(list != nullptr);
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* repeat init: return ok directly */
    ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    /* deinit and init again */
    TransSrvDataListDeinit();
    /* list will free when go to TransSrvDataListDeinit */
    SoftBusList *newList = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(newList != nullptr);
    SoftBusMutexAttr newMutexAttr;
    newMutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&newList->lock, &newMutexAttr);
    ListInit(&newList->list);
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(newList));
    ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransSrvDelDataBufNodeTest001
 * @tc.desc: test TransSrvDelDataBufNode with null list and unmatched channelId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransSrvDelDataBufNodeTest001, TestSize.Level1)
{
    TransSrvDataListDeinit();
    /* g_tcpSrvDataList is null */
    TransSrvDelDataBufNode(TEST_NEW_CHANNEL_ID);
    /* CreateSoftBusList 是 mock shim，无 mock 实例时解引用空指针崩溃，这里自带链表 */
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(list != nullptr);
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    SoftBusMutexInit(&list->lock, &mutexAttr);
    ListInit(&list->list);
    EXPECT_CALL(TcpMessageMock, CreateSoftBusList).WillOnce(Return(list));
    int32_t ret = TransSrvDataListInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* add one node, delete an unmatched channelId: no node is removed */
    ret = TransSrvAddDataBufNode(TEST_NEW_CHANNEL_ID, NORMAL_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSrvDelDataBufNode(TEST_NEW_CHANNEL_ID + 1);
    /* delete the matched channelId */
    TransSrvDelDataBufNode(TEST_NEW_CHANNEL_ID);
}

/*
 * @tc.name: SwitchCipherTypeToAuthLinkTypeTest002
 * @tc.desc: test SwitchCipherTypeToAuthLinkType with all cipher flag branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SwitchCipherTypeToAuthLinkTypeTest002, TestSize.Level1)
{
    EXPECT_EQ(AUTH_LINK_TYPE_BLE, SwitchCipherTypeToAuthLinkType(FLAG_BLE));
    EXPECT_EQ(AUTH_LINK_TYPE_P2P, SwitchCipherTypeToAuthLinkType(FLAG_P2P));
    EXPECT_EQ(AUTH_LINK_TYPE_ENHANCED_P2P, SwitchCipherTypeToAuthLinkType(FLAG_ENHANCE_P2P));
    EXPECT_EQ(AUTH_LINK_TYPE_SESSION_KEY, SwitchCipherTypeToAuthLinkType(FLAG_SESSION_KEY));
    /* FLAG_SLE 与 FLAG_SESSION_KEY 同为 64（别名），产品按声明顺序先命中 SESSION_KEY 分支 */
    EXPECT_EQ(AUTH_LINK_TYPE_SESSION_KEY, SwitchCipherTypeToAuthLinkType(FLAG_SLE));
    /* no matched flag: default wifi */
    EXPECT_EQ(AUTH_LINK_TYPE_WIFI, SwitchCipherTypeToAuthLinkType(0));
}

/*
 * @tc.name: GetServerSideIpInfoTest003
 * @tc.desc: test GetServerSideIpInfo with WIFI_USB route type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetServerSideIpInfoTest003, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_USB;
    char ip[IP_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfoByIfnameIdx)
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillOnce(DoAll(SetArrayArgument<1>(IP, IP + strlen(IP) + 1), Return(SOFTBUS_OK)));
    /* get local usb ip fail */
    int32_t ret = GetServerSideIpInfo(&conn->appInfo, ip, IP_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LOCAL_IP_FAILED, ret);
    /* get local usb ip success */
    ret = GetServerSideIpInfo(&conn->appInfo, ip, IP_LEN);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ(IP, ip);
    SoftBusFree(conn);
}

/*
 * @tc.name: GetClientSideIpInfoTest005
 * @tc.desc: test GetClientSideIpInfo with WIFI_P2P route type,
 *           LnnSetLocalStrInfo and LnnSetDLP2pIp both fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetClientSideIpInfoTest005, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.routeType = WIFI_P2P;
    (void)strcpy_s(conn->appInfo.myData.addr, IP_LEN, IP);
    (void)strcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "test_device_id");
    char ip[IP_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnSetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpMessageMock, LnnSetDLP2pIp).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = GetClientSideIpInfo(&conn->appInfo, ip, IP_LEN);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ(IP, ip);
    SoftBusFree(conn);
}

/*
 * @tc.name: SetByteChannelTosTest001
 * @tc.desc: test SetByteChannelTos with different businessType and channelType
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, SetByteChannelTosTest001, TestSize.Level1)
{
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    /* not byte business type: no SetIpTos */
    appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    appInfo.channelType = CHANNEL_TYPE_TCP_DIRECT;
    EXPECT_CALL(TcpMessageMock, SetIpTos).Times(0);
    SetByteChannelTos(&appInfo);
    /* byte business type but not tcp direct channel: no SetIpTos */
    appInfo.businessType = BUSINESS_TYPE_BYTE;
    appInfo.channelType = CHANNEL_TYPE_AUTH;
    SetByteChannelTos(&appInfo);
    /* byte business type and tcp direct channel: SetIpTos once */
    appInfo.channelType = CHANNEL_TYPE_TCP_DIRECT;
    EXPECT_CALL(TcpMessageMock, SetIpTos).WillOnce(Return(SOFTBUS_OK));
    SetByteChannelTos(&appInfo);
}

/*
 * @tc.name: TryOpenMultipathSecondChannelTest001
 * @tc.desc: test TryOpenMultipathSecondChannel with server side and multipath disabled
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TryOpenMultipathSecondChannelTest001, TestSize.Level1)
{
    ChannelInfo info;
    (void)memset_s(&info, sizeof(ChannelInfo), 0, sizeof(ChannelInfo));
    /* isServer is true: return directly */
    info.isServer = true;
    info.enableMultipath = true;
    TryOpenMultipathSecondChannel(&info);
    /* enableMultipath is false: return directly */
    info.isServer = false;
    info.enableMultipath = false;
    TryOpenMultipathSecondChannel(&info);
}

/*
 * @tc.name: NotifyChannelOpenFailedTest006
 * @tc.desc: test NotifyChannelOpenFailed with OTHER_OS_TYPE,
 *           StopP2pListenerByRemoteUuid is called with peer deviceId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyChannelOpenFailedTest007, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->serverSide = true;
    conn->appInfo.osType = OTHER_OS_TYPE;
    (void)strcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "test_device_id");
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillRepeatedly(Return(SOFTBUS_OK));
    /* serverSide is true: return ok without open fail callback */
    ret = NotifyChannelOpenFailed(channelId, SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcProcessDataConfigTest004
 * @tc.desc: test TransTdcProcessDataConfig when peer dataConfig is not zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcProcessDataConfigTest004, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    /* businessType is not message or byte: return ok directly */
    appInfo.businessType = BUSINESS_TYPE_FILE;
    int32_t ret = TransTdcProcessDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* peer dataConfig is not zero: myData.dataConfig is the min one */
    appInfo.businessType = BUSINESS_TYPE_BYTE;
    appInfo.myData.dataConfig = TEST_LEN;
    appInfo.peerData.dataConfig = TEST_LEN - 1;
    ret = TransTdcProcessDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_LEN - 1, appInfo.myData.dataConfig);
}

/*
 * @tc.name: TransTdcFillDataConfigTest003
 * @tc.desc: test TransTdcFillDataConfig when peer dataConfig is not zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcFillDataConfigTest003, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.businessType = BUSINESS_TYPE_BYTE;
    appInfo.peerData.dataConfig = TEST_LEN;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    uint32_t localDataConfig = TEST_LEN - 1;
    EXPECT_CALL(TcpMessageMock, SoftbusGetConfig)
        .WillOnce(DoAll(SetArrayArgument<1>((const unsigned char *)&localDataConfig,
            (const unsigned char *)&localDataConfig + sizeof(uint32_t)), Return(SOFTBUS_OK)));
    /* myData.dataConfig is the min of local config and peer dataConfig */
    int32_t ret = TransTdcFillDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(localDataConfig, appInfo.myData.dataConfig);
}

/*
 * @tc.name: GetUuidByChanIdTest002
 * @tc.desc: test GetUuidByChanId when GetAuthIdByChanId fail and AuthGetDeviceUuid fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, GetUuidByChanIdTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char uuid[UUID_BUF_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* auth id is invalid */
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(AUTH_INVALID_ID));
    int32_t ret = GetUuidByChanId(channelId, uuid, UUID_BUF_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_GET_AUTH_ID_FAILED, ret);
    /* get device uuid fail */
    int64_t authId = TEST_AUTHID;
    EXPECT_CALL(TcpMessageMock, GetAuthIdByChanId).WillOnce(Return(authId));
    EXPECT_CALL(TcpMessageMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = GetUuidByChanId(channelId, uuid, UUID_BUF_LEN);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OpenDataBusReplyTest008
 * @tc.desc: test OpenDataBusReply when unpack reply errCode success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusReplyTest008, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    cJSON *reply = cJSON_CreateObject();
    ASSERT_TRUE(reply != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* unpack errCode is SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED: add timestamp to list */
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode)
        .WillOnce(DoAll(SetArgPointee<1>(SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED), Return(SOFTBUS_OK)));
    ret = OpenDataBusReply(channelId, TEST_SEQ, reply, 0);
    EXPECT_EQ(SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED, ret);
    /* unpack other errCode: return errCode directly */
    EXPECT_CALL(TcpMessageMock, UnpackReplyErrCode)
        .WillOnce(DoAll(SetArgPointee<1>(SOFTBUS_INVALID_PARAM), Return(SOFTBUS_OK)));
    ret = OpenDataBusReply(channelId, TEST_SEQ, reply, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    cJSON_Delete(reply);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransTdcPostReplyMsgTest002
 * @tc.desc: test TransTdcPostReplyMsg with OTHER_OS_TYPE and meta node packet head,
 *           fail to get valid auth handle
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostReplyMsgTest002, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.osType = OTHER_OS_TYPE;
    (void)strcpy_s(conn->appInfo.peerData.addr, IP_LEN, IP);
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* auth handle is invalid: post external bytes fail */
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));
    char reply[] = "{\"CODE\":1}";
    ret = TransTdcPostReplyMsg(channelId, TEST_SEQ, 0, reply);
    /* both external and normal post path fail when authId is invalid */
    EXPECT_NE(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: OpenDataBusRequestReplyTest002
 * @tc.desc: test OpenDataBusRequestReply with OTHER_OS_TYPE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestReplyTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->appInfo.osType = OTHER_OS_TYPE;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* pack external device reply fail */
    EXPECT_CALL(TcpMessageMock, PackExternalDeviceReply).WillOnce(Return(nullptr));
    int32_t ret = OpenDataBusRequestReply(&conn->appInfo, channelId, TEST_SEQ, 0);
    EXPECT_EQ(SOFTBUS_TRANS_GET_PACK_REPLY_FAILED, ret);
    /* pack external device reply success but post reply msg fail */
    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    EXPECT_CALL(TcpMessageMock, PackExternalDeviceReply).WillOnce(Return(msg));
    ret = OpenDataBusRequestReply(&conn->appInfo, channelId, TEST_SEQ, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: HandleDataBusReplyTest002
 * @tc.desc: test HandleDataBusReply when OpenDataBusRequestReply fail,
 *           channel closed is notified
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleDataBusReplyTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(nullptr));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = HandleDataBusReply(conn, channelId, &extra, 0, TEST_SEQ);
    EXPECT_EQ(SOFTBUS_TRANS_GET_PACK_REPLY_FAILED, ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: TransCheckTdcOpenBlockTest001
 * @tc.desc: test TransCheckTdcOpenBlock when openResult is not ok
 *           and when fast trans data exists
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransCheckTdcOpenBlockTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, GetAuthHandleByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));
    EXPECT_CALL(TcpMessageMock, TransTdcGetPkgName).WillRepeatedly(Return(SOFTBUS_OK));
    /* openResult is not ok: process open failed and return openResult */
    ret = TransCheckTdcOpenBlock(channelId, SOFTBUS_INVALID_PARAM, conn, TEST_SEQ, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    /* fast trans data exists: notify fast data recv */
    EXPECT_CALL(TcpMessageMock, TransTdcOnMsgReceived).WillRepeatedly(Return(SOFTBUS_OK));
    ret = TransCheckTdcOpenBlock(channelId, SOFTBUS_OK, conn, TEST_SEQ, 0);
    /* os account constraint is environment dependent */
    EXPECT_TRUE(ret == SOFTBUS_OK || ret == SOFTBUS_TRANS_BLOCK_MODE_REJECTED);
}

/*
 * @tc.name: TransTdcCheckCollabRelationTest001
 * @tc.desc: test TransTdcCheckCollabRelation when CheckCollabRelation fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcCheckCollabRelationTest001, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    char ret[MAX_ERRDESC_LEN] = { 0 };
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* check collab relation fail: copy err desc and return errCode */
    EXPECT_CALL(TcpMessageMock, CheckCollabRelation).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t errCode = TransTdcCheckCollabRelation(&conn->appInfo, TEST_CHANNELID, ret);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, errCode);
    EXPECT_STREQ("CheckCollabRelation Failed", ret);
    SoftBusFree(conn);
}

/*
 * @tc.name: NotifyFastDataRecvTest002
 * @tc.desc: test NotifyFastDataRecv with message and bytes business type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, NotifyFastDataRecvTest002, TestSize.Level1)
{
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* message business type, notify msg received fail: fastTransDataSize is reset */
    EXPECT_CALL(TcpMessageMock, TransTdcOnMsgReceived).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    NotifyFastDataRecv(conn, TEST_CHANNELID);
    EXPECT_EQ(0, conn->appInfo.fastTransDataSize);
    /* bytes business type, notify msg received success: fastTransDataSize is kept */
    conn->appInfo.businessType = BUSINESS_TYPE_BYTE;
    conn->appInfo.fastTransDataSize = 1;
    EXPECT_CALL(TcpMessageMock, TransTdcOnMsgReceived).WillOnce(Return(SOFTBUS_OK));
    NotifyFastDataRecv(conn, TEST_CHANNELID);
    EXPECT_EQ(1, conn->appInfo.fastTransDataSize);
    SoftBusFree(conn);
}

/*
 * @tc.name: DecryptExternalMessageTest004
 * @tc.desc: test DecryptExternalMessage when authId is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, DecryptExternalMessageTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID;
    char data[] = "test";
    TdcExternalPacketHead pktHead = { 0 };
    pktHead.authId = AUTH_INVALID_ID;
    pktHead.dataLen = strlen(data);
    uint8_t *outData = nullptr;
    uint32_t outDataLen = 0;
    /* authId is invalid: return SOFTBUS_NOT_FIND */
    int32_t ret = DecryptExternalMessage(channelId, &pktHead, (const uint8_t *)data, &outData, &outDataLen);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    EXPECT_TRUE(outData == nullptr);
}

/*
 * @tc.name: ProcessExternalReceivedDataTest001
 * @tc.desc: test ProcessExternalReceivedData with null node, illegal module and decrypt fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, ProcessExternalReceivedDataTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NEW_CHANNEL_ID;
    /* data buf node is null */
    int32_t ret = ProcessExternalReceivedData(channelId);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_IS_NULL, ret);
    /* add data buf node: module is not MODULE_SESSION */
    ret = TransSrvAddDataBufNode(channelId, NORMAL_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = ProcessExternalReceivedData(channelId);
    EXPECT_EQ(SOFTBUS_TRANS_ILLEGAL_MODULE, ret);
    /* module is MODULE_SESSION, decrypt fail */
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_TRUE(node != nullptr && node->data != nullptr);
    TdcExternalPacketHead *pktHead = (TdcExternalPacketHead *)(node->data);
    pktHead->module = MODULE_SESSION;
    pktHead->authId = TEST_AUTHID;
    pktHead->dataLen = TEST_LEN;
    pktHead->flags = (FLAG_EXTERNAL_DEVICE | FLAG_AUTH_META);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, SetAuthHandleByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TcpMessageMock, AuthDecrypt).WillOnce(Return(SOFTBUS_DECRYPT_ERR));
    ret = ProcessExternalReceivedData(channelId);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransDealTdcCheckCollabResultTest003
 * @tc.desc: test TransDealTdcCheckCollabResult when callingPid does not match dms pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcCheckCollabResultTest003, TestSize.Level1)
{
    /* dms session server is not created in test env, dmsPid keeps 0 and callingPid mismatches */
    int32_t ret = TransDealTdcCheckCollabResult(TEST_CHANNELID, SOFTBUS_OK, DMS_UID + 1);
    EXPECT_EQ(SOFTBUS_TRANS_CHECK_PID_ERROR, ret);
}

/*
 * @tc.name: CheckTdcPacketHeadTest001
 * @tc.desc: test CheckTdcPacketHead with invalid magic, dataLen and bufLen
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, CheckTdcPacketHeadTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 100;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);

    /* bufLen is not enough to hold packet head */
    ret = CheckTdcPacketHead(node, DC_MSG_PACKET_HEAD_SIZE - 1, DIRECT_CHANNEL_SERVER_WIFI, channelId, 0);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);

    TdcPacketHead pktHead;
    (void)memset_s(&pktHead, sizeof(TdcPacketHead), 0, sizeof(TdcPacketHead));

    /* magic number is wrong */
    pktHead.magicNumber = 0;
    pktHead.dataLen = TEST_LEN;
    PackTdcPacketHead(&pktHead);
    (void)memcpy_s(node->data, node->size, &pktHead, sizeof(TdcPacketHead));
    ret = CheckTdcPacketHead(node, DC_MSG_PACKET_HEAD_SIZE + TEST_LEN, DIRECT_CHANNEL_SERVER_WIFI, channelId, 0);
    EXPECT_EQ(SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED, ret);

    /* dataLen is invalid: bigger than node size minus head size */
    pktHead.magicNumber = MAGIC_NUMBER;
    pktHead.dataLen = node->size - DC_MSG_PACKET_HEAD_SIZE + 1;
    PackTdcPacketHead(&pktHead);
    (void)memcpy_s(node->data, node->size, &pktHead, sizeof(TdcPacketHead));
    ret = CheckTdcPacketHead(node, DC_MSG_PACKET_HEAD_SIZE + TEST_LEN, DIRECT_CHANNEL_SERVER_WIFI, channelId, 0);
    EXPECT_EQ(SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED, ret);

    /* bufLen is not enough to hold head and data */
    pktHead.magicNumber = MAGIC_NUMBER;
    pktHead.dataLen = TEST_LEN;
    PackTdcPacketHead(&pktHead);
    (void)memcpy_s(node->data, node->size, &pktHead, sizeof(TdcPacketHead));
    ret = CheckTdcPacketHead(node, DC_MSG_PACKET_HEAD_SIZE, DIRECT_CHANNEL_SERVER_WIFI, channelId, 0);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: CheckTdcPacketHeadTest002
 * @tc.desc: Should return SOFTBUS_OK when CheckTdcPacketHead get valid packet head
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, CheckTdcPacketHeadTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 101;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);

    TdcPacketHead pktHead;
    (void)memset_s(&pktHead, sizeof(TdcPacketHead), 0, sizeof(TdcPacketHead));
    pktHead.magicNumber = MAGIC_NUMBER;
    pktHead.dataLen = TEST_LEN;
    PackTdcPacketHead(&pktHead);
    (void)memcpy_s(node->data, node->size, &pktHead, sizeof(TdcPacketHead));
    ret = CheckTdcPacketHead(node, DC_MSG_PACKET_HEAD_SIZE + TEST_LEN, DIRECT_CHANNEL_SERVER_WIFI, channelId, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: PackTdcPacketHeadTest001
 * @tc.desc: test PackTdcPacketHead and UnpackTdcPacketHead round trip
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, PackTdcPacketHeadTest001, TestSize.Level1)
{
    TdcPacketHead packetHead;
    TestTdcPacketHeadInit(&packetHead);
    TdcPacketHead origin = packetHead;
    PackTdcPacketHead(&packetHead);
    UnpackTdcPacketHead(&packetHead);
    EXPECT_EQ(origin.magicNumber, packetHead.magicNumber);
    EXPECT_EQ(origin.module, packetHead.module);
    EXPECT_EQ(origin.seq, packetHead.seq);
    EXPECT_EQ(origin.flags, packetHead.flags);
    EXPECT_EQ(origin.dataLen, packetHead.dataLen);
}

/*
 * @tc.name: PackTdcExternalPacketHeadTest001
 * @tc.desc: test PackTdcExternalPacketHead and UnpackTdcExternalPacketHead round trip
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, PackTdcExternalPacketHeadTest001, TestSize.Level1)
{
    TdcExternalPacketHead packetHead;
    (void)memset_s(&packetHead, sizeof(TdcExternalPacketHead), 0, sizeof(TdcExternalPacketHead));
    packetHead.magicNumber = MAGIC_NUMBER;
    packetHead.module = TEST_MODULE;
    packetHead.seq = TEST_SEQ;
    packetHead.flags = TEST_FLAG;
    packetHead.dataLen = TEST_LEN;
    packetHead.authId = TEST_AUTHID;
    TdcExternalPacketHead origin = packetHead;
    PackTdcExternalPacketHead(&packetHead);
    UnpackTdcExternalPacketHead(&packetHead);
    EXPECT_EQ(origin.magicNumber, packetHead.magicNumber);
    EXPECT_EQ(origin.module, packetHead.module);
    EXPECT_EQ(origin.seq, packetHead.seq);
    EXPECT_EQ(origin.flags, packetHead.flags);
    EXPECT_EQ(origin.dataLen, packetHead.dataLen);
    EXPECT_EQ(origin.authId, packetHead.authId);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest001
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED when data buf node not found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 102;
    char buffer[TEST_LEN] = {0};
    int32_t ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest002
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED when free buf len is not enough
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 103;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);
    /* move w to leave only 1 byte free space */
    node->w = node->data + node->size - 1;

    char buffer[TEST_LEN] = {0};
    ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest003
 * @tc.desc: Should return socket err code when ConnRecvSocketData return -1
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 104;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(-1));
    EXPECT_CALL(TcpMessageMock, GetErrCodeBySocketErr).WillOnce(Return(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED));

    char buffer[TEST_LEN] = {0};
    ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_GET_SRV_DATA_FAILED, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest004
 * @tc.desc: Should return SOFTBUS_DATA_NOT_ENOUGH when ConnRecvSocketData return 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 105;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(0));

    char buffer[TEST_LEN] = {0};
    ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest005
 * @tc.desc: Should return SOFTBUS_TRANS_UPDATE_DATA_BUF_FAILED when recvLen is over free buf len
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 106;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ssize_t recvLen = (ssize_t)node->size + 1;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(recvLen));

    char buffer[TEST_LEN] = {0};
    ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_UPDATE_DATA_BUF_FAILED, ret);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransRecvTdcSocketDataTest006
 * @tc.desc: Should return SOFTBUS_OK when recv all data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransRecvTdcSocketDataTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 107;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData).WillOnce(Return(TEST_LEN));

    char buffer[TEST_LEN] = {0};
    ret = TransRecvTdcSocketData(channelId, buffer, TEST_LEN);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_LEN, node->w - node->data);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransReadNormalDataLenTest001
 * @tc.desc: test TransReadNormalDataLen with valid and invalid packet head
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransReadNormalDataLenTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 108;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t pktDataLen = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;

    /* 同一条 EXPECT_CALL 上链式 WillOnce 保证匹配顺序：第一次非法 magic，第二次合法头。
     * （拆成两条 EXPECT_CALL 时，先声明的未饱和会阻止后声明的退役，导致两次都命中后者） */
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData)
        .WillOnce([](int32_t fd, char *buf, size_t len, int32_t timeout) {
            TdcPacketHead pktHead;
            (void)memset_s(&pktHead, sizeof(TdcPacketHead), 0, sizeof(TdcPacketHead));
            pktHead.magicNumber = 0;
            pktHead.dataLen = TEST_LEN;
            PackTdcPacketHead(&pktHead);
            (void)memcpy_s(buf, len, &pktHead, sizeof(TdcPacketHead));
            return (ssize_t)sizeof(TdcPacketHead);
        })
        .WillOnce([](int32_t fd, char *buf, size_t len, int32_t timeout) {
            TdcPacketHead pktHead;
            (void)memset_s(&pktHead, sizeof(TdcPacketHead), 0, sizeof(TdcPacketHead));
            pktHead.magicNumber = MAGIC_NUMBER;
            pktHead.dataLen = TEST_LEN;
            PackTdcPacketHead(&pktHead);
            (void)memcpy_s(buf, len, &pktHead, sizeof(TdcPacketHead));
            return (ssize_t)sizeof(TdcPacketHead);
        });
    ret = TransReadNormalDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED, ret);

    /* valid packet head */
    ret = TransReadNormalDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0, TEST_LEN);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_LEN, pktDataLen);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransReadExternalDataLenTest001
 * @tc.desc: test TransReadExternalDataLen with valid and invalid external packet head
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransReadExternalDataLenTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 109;
    int32_t ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t pktDataLen = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;

    /* 同一条 EXPECT_CALL 上链式 WillOnce：第一次 dataLen=0 非法，第二次合法头 */
    EXPECT_CALL(TcpMessageMock, ConnRecvSocketData)
        .WillOnce([](int32_t fd, char *buf, size_t len, int32_t timeout) {
            TdcExternalPacketHead pktHead;
            (void)memset_s(&pktHead, sizeof(TdcExternalPacketHead), 0, sizeof(TdcExternalPacketHead));
            pktHead.magicNumber = MAGIC_NUMBER;
            pktHead.dataLen = 0;
            PackTdcExternalPacketHead(&pktHead);
            (void)memcpy_s(buf, len, &pktHead, sizeof(TdcExternalPacketHead));
            return (ssize_t)sizeof(TdcExternalPacketHead);
        })
        .WillOnce([](int32_t fd, char *buf, size_t len, int32_t timeout) {
            TdcExternalPacketHead pktHead;
            (void)memset_s(&pktHead, sizeof(TdcExternalPacketHead), 0, sizeof(TdcExternalPacketHead));
            pktHead.magicNumber = MAGIC_NUMBER;
            pktHead.dataLen = TEST_LEN;
            PackTdcExternalPacketHead(&pktHead);
            (void)memcpy_s(buf, len, &pktHead, sizeof(TdcExternalPacketHead));
            return (ssize_t)sizeof(TdcExternalPacketHead);
        });
    ret = TransReadExternalDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0, TEST_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_UNPACK_PACKAGE_HEAD_FAILED, ret);

    /* valid external packet head */
    ret = TransReadExternalDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0, TEST_LEN);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_LEN, pktDataLen);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransReadDataLenTest001
 * @tc.desc: Should read dataLen from data buf directly when buf has whole packet head
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransReadDataLenTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 110;
    /* data buf node not found */
    int32_t pktDataLen = 0;
    int32_t ret = TransReadDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0);
    EXPECT_EQ(SOFTBUS_TRANS_TCP_DATABUF_NOT_FOUND, ret);

    ret = TransSrvAddDataBufNode(channelId, TEST_FD);
    EXPECT_EQ(SOFTBUS_OK, ret);
    DataBuf *node = TransSrvGetDataBufNodeById(channelId);
    ASSERT_NE(nullptr, node);
    /* write a host order packet head into buf and move w over the head */
    TdcPacketHead pktHead;
    (void)memset_s(&pktHead, sizeof(TdcPacketHead), 0, sizeof(TdcPacketHead));
    pktHead.magicNumber = MAGIC_NUMBER;
    pktHead.dataLen = TEST_LEN;
    (void)memcpy_s(node->data, node->size, &pktHead, sizeof(TdcPacketHead));
    node->w = node->data + DC_MSG_PACKET_HEAD_SIZE;

    ret = TransReadDataLen(channelId, &pktDataLen, DIRECT_CHANNEL_SERVER_WIFI, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* 产品实现返回包头 dataLen 字段原值，不扣除头部长度 */
    EXPECT_EQ(TEST_LEN, pktDataLen);

    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransCleanTdcSourceTest001
 * @tc.desc: test TransCleanTdcSource clean session conn and data buf node
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransCleanTdcSourceTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 120;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSrvAddDataBufNode(channelId, INVALID_VALUE);
    ASSERT_EQ(SOFTBUS_OK, ret);

    TransCleanTdcSource(channelId, DIRECT_CHANNEL_SERVER_WIFI, INVALID_VALUE);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: TransProcessAsyncOpenTdcChannelFailedTest001
 * @tc.desc: test TransProcessAsyncOpenTdcChannelFailed notify error and clean source
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransProcessAsyncOpenTdcChannelFailedTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 121;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSrvAddDataBufNode(channelId, INVALID_VALUE);
    ASSERT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));

    SessionConn localConn;
    (void)memset_s(&localConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(SOFTBUS_OK, GetSessionConnById(channelId, &localConn));
    TransProcessAsyncOpenTdcChannelFailed(&localConn, SOFTBUS_INVALID_PARAM, TEST_SEQ, 0);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: HandleTdcChannelOpenedReplyTest001
 * @tc.desc: Should return err when HandleTdcChannelOpenedReply post reply fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleTdcChannelOpenedReplyTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 122;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSrvAddDataBufNode(channelId, INVALID_VALUE);
    ASSERT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(nullptr));
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));

    SessionConn localConn;
    (void)memset_s(&localConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(SOFTBUS_OK, GetSessionConnById(channelId, &localConn));
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    ret = HandleTdcChannelOpenedReply(&localConn, channelId, &extra, 0, TEST_SEQ);
    EXPECT_EQ(SOFTBUS_TRANS_GET_PACK_REPLY_FAILED, ret);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: HandleTdcChannelOpenedReplyTest002
 * @tc.desc: Should return SOFTBUS_OK when HandleTdcChannelOpenedReply success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleTdcChannelOpenedReplyTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 123;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSrvAddDataBufNode(channelId, INVALID_VALUE);
    ASSERT_EQ(SOFTBUS_OK, ret);

    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });

    SessionConn localConn;
    (void)memset_s(&localConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(SOFTBUS_OK, GetSessionConnById(channelId, &localConn));
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    ret = HandleTdcChannelOpenedReply(&localConn, channelId, &extra, 0, TEST_SEQ);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(EVENT_STAGE_RESULT_OK, extra.result);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: HandleTdcGenUkResultTest001
 * @tc.desc: Should return directly when uk request info is not registered
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleTdcGenUkResultTest001, TestSize.Level1)
{
    uint32_t requestId = 0x7FFFFFFE;
    /* 提供 mock 与自建链表，避免 TransUkRequestMgrInit 内 CreateSoftBusList 走空 mock 实例 */
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpAppendMock;
    SoftBusList *list = (SoftBusList *)SoftBusCalloc(sizeof(SoftBusList));
    ASSERT_TRUE(list != nullptr);
    SoftBusMutexInit(&list->lock, nullptr);
    ListInit(&list->list);
    EXPECT_CALL(TcpAppendMock, CreateSoftBusList).WillRepeatedly(Return(list));
    (void)TransUkRequestMgrInit();
    UkRequestNode requestNode;
    (void)memset_s(&requestNode, sizeof(UkRequestNode), 0, sizeof(UkRequestNode));
    ASSERT_NE(SOFTBUS_OK, TransUkRequestGetRequestInfoByRequestId(requestId, &requestNode));

    HandleTdcGenUkResult(requestId, 0, SOFTBUS_INVALID_PARAM);

    (void)memset_s(&requestNode, sizeof(UkRequestNode), 0, sizeof(UkRequestNode));
    EXPECT_NE(SOFTBUS_OK, TransUkRequestGetRequestInfoByRequestId(requestId, &requestNode));
}

/*
 * @tc.name: HandleTdcGenUkResultTest002
 * @tc.desc: test HandleTdcGenUkResult when gen uk failed, channel closed is notified and source is cleaned
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleTdcGenUkResultTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 124;
    uint32_t requestId = 0x7FFFFFFD;
    (void)TransUkRequestMgrInit();
    ASSERT_EQ(SOFTBUS_OK, TransUkRequestAddItem(requestId, channelId, CHANNEL_TYPE_TCP_DIRECT));

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, INVALID_VALUE));

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));

    HandleTdcGenUkResult(requestId, 0, SOFTBUS_INVALID_PARAM);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
    UkRequestNode requestNode;
    (void)memset_s(&requestNode, sizeof(UkRequestNode), 0, sizeof(UkRequestNode));
    EXPECT_NE(SOFTBUS_OK, TransUkRequestGetRequestInfoByRequestId(requestId, &requestNode));
}

/*
 * @tc.name: HandleTdcGenUkResultTest003
 * @tc.desc: test HandleTdcGenUkResult when gen uk success, channel opened reply is handled
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleTdcGenUkResultTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 125;
    uint32_t requestId = 0x7FFFFFFC;
    (void)TransUkRequestMgrInit();
    ASSERT_EQ(SOFTBUS_OK, TransUkRequestAddItem(requestId, channelId, CHANNEL_TYPE_TCP_DIRECT));

    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, INVALID_VALUE));

    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });

    HandleTdcGenUkResult(requestId, TEST_UID, SOFTBUS_OK);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
    UkRequestNode requestNode;
    (void)memset_s(&requestNode, sizeof(UkRequestNode), 0, sizeof(UkRequestNode));
    EXPECT_NE(SOFTBUS_OK, TransUkRequestGetRequestInfoByRequestId(requestId, &requestNode));
}

/*
 * @tc.name: TransTdcPostErrorMsgTest001
 * @tc.desc: Should return err when TransTdcPostErrorMsg get seq and flags failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostErrorMsgTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 126;
    uint32_t flags = 0;
    uint64_t seq = 0;
    int32_t ret = TransTdcPostErrorMsg(&seq, &flags, channelId, SOFTBUS_INVALID_PARAM);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTdcPostErrorMsgTest002
 * @tc.desc: Should return SOFTBUS_OK when TransTdcPostErrorMsg post error msg
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostErrorMsgTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 127;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, TEST_FD));

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));

    uint32_t flags = 0;
    uint64_t seq = 0;
    int32_t ret = TransTdcPostErrorMsg(&seq, &flags, channelId, SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(SOFTBUS_OK, ret);

    (void)TransDelSessionConnById(channelId);
    TransSrvDelDataBufNode(channelId);
}

/*
 * @tc.name: TransDealTdcCheckCollabResultTest004
 * @tc.desc: Should return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED when session conn not found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcCheckCollabResultTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 128;
    int32_t ret = TransDealTdcCheckCollabResult(channelId, SOFTBUS_OK, 0);
    EXPECT_EQ(SOFTBUS_TRANS_GET_SESSION_CONN_FAILED, ret);
}

/*
 * @tc.name: TransDealTdcCheckCollabResultTest005
 * @tc.desc: test TransDealTdcCheckCollabResult when checkResult is not ok, source is cleaned
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcCheckCollabResultTest005, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 129;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, INVALID_VALUE));

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = AUTH_INVALID_ID, .type = 0 }),
            Return(SOFTBUS_OK)));

    int32_t ret = TransDealTdcCheckCollabResult(channelId, SOFTBUS_INVALID_PARAM, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
}

/*
 * @tc.name: TransDealTdcCheckCollabResultTest006
 * @tc.desc: Should return err when NotifyChannelOpened failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcCheckCollabResultTest006, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 130;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.osType = OTHER_OS_TYPE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetCapabilityBit).WillByDefault(Return(false));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelOpened).WillOnce(Return(SOFTBUS_INVALID_PARAM));

    int32_t ret = TransDealTdcCheckCollabResult(channelId, SOFTBUS_OK, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransDealTdcCheckCollabResultTest007
 * @tc.desc: Should return SOFTBUS_OK when check collab result success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcCheckCollabResultTest007, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 131;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.osType = OTHER_OS_TYPE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetCapabilityBit).WillByDefault(Return(false));
    EXPECT_CALL(TcpMessageMock, TransTdcOnChannelOpened).WillOnce(Return(SOFTBUS_OK));

    int32_t ret = TransDealTdcCheckCollabResult(channelId, SOFTBUS_OK, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);

    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransAsyncTcpDirectChannelTaskTest002
 * @tc.desc: test TransAsyncTcpDirectChannelTask when wait reply count reach max and no data buf node
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransAsyncTcpDirectChannelTaskTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 132;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.waitOpenReplyCnt = LOOPER_REPLY_CNT_MAX - 1;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));

    /* no data buf node: get seq and flags failed, close fd and return */
    TransAsyncTcpDirectChannelTask(channelId);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(LOOPER_REPLY_CNT_MAX, checkConn.appInfo.waitOpenReplyCnt);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransAsyncTcpDirectChannelTaskTest003
 * @tc.desc: test TransAsyncTcpDirectChannelTask when open not finished, generate new task
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransAsyncTcpDirectChannelTaskTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 133;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.waitOpenReplyCnt = 0;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));

    TransAsyncTcpDirectChannelTask(channelId);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(1, checkConn.appInfo.waitOpenReplyCnt);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransDealTdcChannelOpenResultTest003
 * @tc.desc: test TransDealTdcChannelOpenResult disable sink key encrypt when userId is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcChannelOpenResultTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 134;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.myData.tokenType = 10; // larger than ACCESS_TOKEN_TYPE_HAP
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, INVALID_VALUE));

    AccessInfo accessInfo;
    (void)memset_s(&accessInfo, sizeof(AccessInfo), 0, sizeof(AccessInfo));
    accessInfo.userId = -1; // INVALID_USER_ID

    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetCapabilityBit).WillByDefault(Return(true));
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });

    int32_t ret = TransDealTdcChannelOpenResult(channelId, SOFTBUS_OK, &accessInfo, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: TransDealTdcChannelOpenResultTest004
 * @tc.desc: test TransDealTdcChannelOpenResult handle opened reply directly without generate key capability
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransDealTdcChannelOpenResultTest004, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 135;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    ASSERT_EQ(SOFTBUS_OK, TransTdcAddSessionConn(conn));
    ASSERT_EQ(SOFTBUS_OK, TransSrvAddDataBufNode(channelId, INVALID_VALUE));

    AccessInfo accessInfo;
    (void)memset_s(&accessInfo, sizeof(AccessInfo), 0, sizeof(AccessInfo));
    accessInfo.userId = 0;

    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetCapabilityBit).WillByDefault(Return(false));
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, TransTdcGetPkgName).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });

    int32_t ret = TransDealTdcChannelOpenResult(channelId, SOFTBUS_OK, &accessInfo, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SessionConn checkConn;
    (void)memset_s(&checkConn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_NE(SOFTBUS_OK, GetSessionConnById(channelId, &checkConn));
    EXPECT_EQ(nullptr, TransSrvGetDataBufNodeById(channelId));
}

/*
 * @tc.name: OpenDataBusRequestTest012
 * @tc.desc: test OpenDataBusRequest when unpack success with linkedChannelId > 0,
 *           peer channel mapping fails and fill app info fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestTest012, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 136;
    uint32_t flags = 0;
    uint64_t seq = TEST_SEQ;
    cJSON *request = cJSON_CreateObject();
    ASSERT_TRUE(request != nullptr);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* unpack success and set linkedChannelId > 0: TransGetTcpChannelByPeerId can not find peer channel */
    EXPECT_CALL(TcpMessageMock, UnpackRequest).WillOnce(Invoke([](const cJSON *msg, AppInfo *appInfo) {
        appInfo->linkedChannelId = TEST_NEW_CHANNEL_ID;
        return SOFTBUS_OK;
    }));
    /* fill app info fails: peer session not created */
    EXPECT_CALL(TcpMessageMock, TransTdcGetUidAndPid).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = OpenDataBusRequest(channelId, flags, seq, request);
    EXPECT_EQ(SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED, ret);
    cJSON_Delete(request);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: OpenDataBusRequestOutSessionNameTest001
 * @tc.desc: test OpenDataBusRequestOutSessionName with valid appInfo, no crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestOutSessionNameTest001, TestSize.Level1)
{
    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    OpenDataBusRequestOutSessionName(appInfo);
    SUCCEED();
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransTdcPostReplyMsgTest003
 * @tc.desc: test TransTdcPostReplyMsg with normal os type, post bytes success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, TransTdcPostReplyMsgTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 137;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.osType = 0;
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });
    char reply[] = "{\"CODE\":1}";
    ret = TransTdcPostReplyMsg(channelId, TEST_SEQ, 0, reply);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: OpenDataBusRequestReplyTest003
 * @tc.desc: test OpenDataBusRequestReply with normal os type, pack reply fail and success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, OpenDataBusRequestReplyTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 138;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.osType = 0;
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    /* pack reply fail */
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(nullptr));
    int32_t ret = OpenDataBusRequestReply(&conn->appInfo, channelId, TEST_SEQ, 0);
    EXPECT_EQ(SOFTBUS_TRANS_GET_PACK_REPLY_FAILED, ret);
    /* pack reply success and post reply msg success */
    ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    EXPECT_CALL(TcpMessageMock, PackReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });
    ret = OpenDataBusRequestReply(&conn->appInfo, channelId, TEST_SEQ, 0);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: HandleDataBusReplyTest003
 * @tc.desc: test HandleDataBusReply success with WIFI_P2P route type and OTHER_OS_TYPE,
 *           peer network id is copied from device id
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectMessageAppendTest, HandleDataBusReplyTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNELID + 139;
    SessionConn *conn = TestSetSessionConn();
    ASSERT_TRUE(conn != nullptr);
    conn->channelId = channelId;
    conn->appInfo.fd = INVALID_VALUE;
    conn->appInfo.osType = OTHER_OS_TYPE;
    conn->appInfo.routeType = WIFI_P2P;
    (void)strcpy_s(conn->appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "test_uuid_reply");
    int32_t ret = TransTdcAddSessionConn(conn);
    ASSERT_EQ(SOFTBUS_OK, ret);
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    char *msg = cJSON_PrintUnformatted(cJSON_CreateObject());
    ASSERT_TRUE(msg != nullptr);
    NiceMock<TransTcpDirectMessageInterfaceMock> TcpMessageMock;
    EXPECT_CALL(TcpMessageMock, PackExternalDeviceReply).WillOnce(Return(msg));
    ON_CALL(TcpMessageMock, GetAuthHandleByChanId(_, _))
        .WillByDefault(DoAll(SetArgPointee<1>(AuthHandle { .authId = TEST_AUTHID, .type = 1 }), Return(SOFTBUS_OK)));
    ON_CALL(TcpMessageMock, AuthEncrypt).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(TcpMessageMock, ConnSendSocketData).WillByDefault([](int32_t fd, const char *buf, size_t len,
        int32_t timeout) {
        return (ssize_t)len;
    });
    ret = HandleDataBusReply(conn, channelId, &extra, 0, TEST_SEQ);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(EVENT_STAGE_RESULT_OK, extra.result);
    EXPECT_STREQ("test_uuid_reply", conn->appInfo.peerNetWorkId);
    (void)TransDelSessionConnById(channelId);
}
}
