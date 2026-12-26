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

#include <gtest/gtest.h>
#include "securec.h"

#include "softbus_adapter_mem.h"
#include "softbus_adapter_thread.h"
#include "softbus_error_code.h"
#include "trans_tcp_direct_manager_test_mock.h"
#include "trans_tcp_direct_manager.c"

using namespace testing;
using namespace testing::ext;

namespace OHOS {

#define TEST_MGR_CHANNEL_ID 400
#define TEST_MGR_AUTH_ID 1
#define TEST_MGR_REQUEST_ID 1234
#define TEST_MGR_FD 5

#ifndef INVALID_VALUE
#define INVALID_VALUE (-1)
#endif

constexpr int32_t THIRD_ARG_INDEX = 2;

static const char *TEST_PKG_NAME = "dms";
static const char *TEST_SESSION_NAME = "com.test.trans.manager.mock";
static const char *TEST_LOCAL_IP = "10.50.30.11";
static const char *TEST_PEER_IP = "192.168.8.1";

static SoftBusList *g_managerSessionList = nullptr;

class TransTcpDirectManagerMockTest : public testing::Test {
public:
    TransTcpDirectManagerMockTest()
    {}
    ~TransTcpDirectManagerMockTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override;
    void TearDown() override;

    NiceMock<TransTcpDirectManagerInterfaceMock> mock_;
};

void TransTcpDirectManagerMockTest::SetUpTestCase(void)
{
    g_managerSessionList = static_cast<SoftBusList *>(SoftBusCalloc(sizeof(SoftBusList)));
    ASSERT_TRUE(g_managerSessionList != nullptr);
    ASSERT_EQ(SoftBusMutexInit(&g_managerSessionList->lock, nullptr), SOFTBUS_OK);
    ListInit(&g_managerSessionList->list);
    g_managerSessionList->cnt = 0;
}

void TransTcpDirectManagerMockTest::TearDownTestCase(void)
{
    if (g_managerSessionList != nullptr) {
        SoftBusMutexDestroy(&g_managerSessionList->lock);
        SoftBusFree(g_managerSessionList);
        g_managerSessionList = nullptr;
    }
}

void TransTcpDirectManagerMockTest::SetUp(void)
{
    ON_CALL(mock_, P2pDirectChannelInit()).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, OpenP2pDirectChannel(_, _, _))
        .WillByDefault(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    ON_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillByDefault(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    ON_CALL(mock_, IsHmlIpAddr(_)).WillByDefault(Return(false));
    ON_CALL(mock_, TransSrvDataListInit()).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, TransTdcSetCallBack(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, RegisterTimeoutCallback(_, _)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, UnRegisterTimeoutCallback(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, CreatSessionConnList()).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, CreateTcpChannelInfoList()).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, GetSessionConnList()).WillByDefault(Return(g_managerSessionList));
    ON_CALL(mock_, GetSessionConnLock()).WillByDefault(Invoke([]() {
        return SoftBusMutexLock(&g_managerSessionList->lock);
    }));
    ON_CALL(mock_, ReleaseSessionConnLock()).WillByDefault(Invoke([]() {
        (void)SoftBusMutexUnlock(&g_managerSessionList->lock);
    }));
    ON_CALL(mock_, GetSessionConnById(_, _))
        .WillByDefault(Invoke([](int32_t channelId, SessionConn *conn) -> int32_t {
            if (g_managerSessionList == nullptr || conn == nullptr) {
                return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED;
            }
            SessionConn *item = nullptr;
            LIST_FOR_EACH_ENTRY(item, &g_managerSessionList->list, SessionConn, node) {
                if (item->channelId == channelId) {
                    (void)memcpy_s(conn, sizeof(SessionConn), item, sizeof(SessionConn));
                    return SOFTBUS_OK;
                }
            }
            return SOFTBUS_TRANS_GET_SESSION_CONN_FAILED;
        }));
    ON_CALL(mock_, LnnGetLocalStrInfo(_, _, _))
        .WillByDefault(Invoke([](InfoKey key, char *info, uint32_t len) -> int32_t {
            (void)key;
            return (strcpy_s(info, len, TEST_LOCAL_IP) == EOK) ? SOFTBUS_OK : SOFTBUS_STRCPY_ERR;
        }));
    ON_CALL(mock_, LnnGetLocalStrInfoByIfnameIdx(_, _, _, _))
        .WillByDefault(Invoke([](InfoKey key, char *info, uint32_t len, int32_t ifIdx) -> int32_t {
            (void)key;
            (void)ifIdx;
            return (strcpy_s(info, len, TEST_LOCAL_IP) == EOK) ? SOFTBUS_OK : SOFTBUS_STRCPY_ERR;
        }));
    ON_CALL(mock_, TransGetDeviceState(_)).WillByDefault(Return(DEVICE_STATE_NOT_CARE));
    ON_CALL(mock_, TransTdcOnChannelOpenFailed(_, _, _, _)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(mock_, DelTrigger(_, _, _)).WillByDefault(Return(SOFTBUS_OK));
}

void TransTcpDirectManagerMockTest::TearDown(void)
{
    if (g_managerSessionList == nullptr) {
        return;
    }
    /* free conns that are not cleaned by the tested function */
    SessionConn *item = nullptr;
    SessionConn *nextItem = nullptr;
    LIST_FOR_EACH_ENTRY_SAFE(item, nextItem, &g_managerSessionList->list, SessionConn, node) {
        ListDelete(&item->node);
        g_managerSessionList->cnt--;
        SoftBusFree(item);
    }
    g_managerSessionList->cnt = 0;
}

static SessionConn *TestAddManagerSessionConn(int32_t channelId, ListenerModule listenMod, int32_t fd)
{
    SessionConn *conn = static_cast<SessionConn *>(SoftBusCalloc(sizeof(SessionConn)));
    if (conn == nullptr) {
        return nullptr;
    }
    conn->serverSide = false;
    conn->channelId = channelId;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_CONNECTING;
    conn->timeout = 0;
    conn->req = INVALID_VALUE;
    conn->authHandle.authId = TEST_MGR_AUTH_ID;
    conn->requestId = TEST_MGR_REQUEST_ID;
    conn->listenMod = listenMod;
    conn->appInfo.fd = fd;
    conn->appInfo.myData.pid = 1;
    (void)strcpy_s(conn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME);
    (void)strcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, TEST_SESSION_NAME);
    (void)strcpy_s(conn->appInfo.peerData.addr, IP_LEN, TEST_PEER_IP);
    ListAdd(&g_managerSessionList->list, &conn->node);
    g_managerSessionList->cnt++;
    return conn;
}

static AppInfo *TestCreateAppInfo(void)
{
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    if (appInfo == nullptr) {
        return nullptr;
    }
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->appType = APP_TYPE_NORMAL;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->osType = OH_OS_TYPE;
    return appInfo;
}

/*
 * @tc.name: TransTcpDirectInitMockTest001
 * @tc.desc: TransTcpDirectInit returns error when P2pDirectChannelInit fails with
 *           a real error (not SOFTBUS_FUNC_NOT_SUPPORT)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest001, TestSize.Level1)
{
    EXPECT_CALL(mock_, P2pDirectChannelInit()).WillOnce(Return(SOFTBUS_ERR));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_ERR);
}

/*
 * @tc.name: TransTcpDirectInitMockTest002
 * @tc.desc: TransTcpDirectInit continues when P2pDirectChannelInit returns
 *           SOFTBUS_FUNC_NOT_SUPPORT and succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest002, TestSize.Level1)
{
    EXPECT_CALL(mock_, P2pDirectChannelInit()).WillOnce(Return(SOFTBUS_FUNC_NOT_SUPPORT));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransTcpDirectDeinit();
}

/*
 * @tc.name: TransTcpDirectInitMockTest003
 * @tc.desc: TransTcpDirectInit returns error when TransSrvDataListInit fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest003, TestSize.Level1)
{
    EXPECT_CALL(mock_, TransSrvDataListInit()).WillOnce(Return(SOFTBUS_MEM_ERR));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
}

/*
 * @tc.name: TransTcpDirectInitMockTest004
 * @tc.desc: TransTcpDirectInit returns error when TransTdcSetCallBack fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest004, TestSize.Level1)
{
    EXPECT_CALL(mock_, TransTdcSetCallBack(_)).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransTcpDirectInitMockTest005
 * @tc.desc: TransTcpDirectInit returns error when RegisterTimeoutCallback fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest005, TestSize.Level1)
{
    EXPECT_CALL(mock_, RegisterTimeoutCallback(_, _)).WillOnce(Return(SOFTBUS_ERR));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_ERR);
}

/*
 * @tc.name: TransTcpDirectInitMockTest006
 * @tc.desc: TransTcpDirectInit returns error when CreatSessionConnList fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest006, TestSize.Level1)
{
    EXPECT_CALL(mock_, CreatSessionConnList()).WillOnce(Return(SOFTBUS_MEM_ERR));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
}

/*
 * @tc.name: TransTcpDirectInitMockTest007
 * @tc.desc: TransTcpDirectInit returns error when CreateTcpChannelInfoList fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTcpDirectInitMockTest007, TestSize.Level1)
{
    EXPECT_CALL(mock_, CreateTcpChannelInfoList()).WillOnce(Return(SOFTBUS_MEM_ERR));
    IServerChannelCallBack cb;
    (void)memset_s(&cb, sizeof(IServerChannelCallBack), 0, sizeof(IServerChannelCallBack));
    int32_t ret = TransTcpDirectInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest001
 * @tc.desc: TransOpenDirectChannel else direct branch (CONNECT_TCP, WIFI module),
 *           success chain with GetSessionConnById found fills event extra
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest001, TestSize.Level1)
{
    SessionConn *conn = TestAddManagerSessionConn(TEST_MGR_CHANNEL_ID, DIRECT_CHANNEL_SERVER_WIFI, TEST_MGR_FD);
    ASSERT_TRUE(conn != nullptr);

    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_WIFI;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, TEST_MGR_CHANNEL_ID);
    EXPECT_EQ(appInfo->routeType, WIFI_STA);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest002
 * @tc.desc: TransOpenDirectChannel else direct branch with USB module sets WIFI_USB,
 *           GetSessionConnById not found skips event extra fields
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest002, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_USB;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    /* no matching conn in list, GetSessionConnById returns not found */
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, TEST_MGR_CHANNEL_ID);
    EXPECT_EQ(appInfo->routeType, WIFI_USB);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest003
 * @tc.desc: TransOpenDirectChannel CONNECT_P2P_REUSE success and IsHmlIpAddr is true,
 *           connType is converted to CONNECT_HML
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest003, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_P2P_REUSE;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_P2P;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock_, IsHmlIpAddr(_)).WillOnce(Return(true));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, TEST_MGR_CHANNEL_ID);
    EXPECT_EQ(appInfo->routeType, WIFI_P2P_REUSE);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest004
 * @tc.desc: TransOpenDirectChannel CONNECT_P2P_REUSE success and IsHmlIpAddr is false,
 *           connType is converted to CONNECT_P2P
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest004, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_P2P_REUSE;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_P2P;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock_, IsHmlIpAddr(_)).WillOnce(Return(false));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, TEST_MGR_CHANNEL_ID);
    EXPECT_EQ(appInfo->routeType, WIFI_P2P_REUSE);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest005
 * @tc.desc: TransOpenDirectChannel CONNECT_P2P branch success via OpenP2pDirectChannel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest005, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_P2P;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_P2P;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenP2pDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID), Return(SOFTBUS_OK)));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(channelId, TEST_MGR_CHANNEL_ID);
    EXPECT_EQ(appInfo->routeType, WIFI_P2P);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransOpenDirectChannelMockTest006
 * @tc.desc: TransOpenDirectChannel fails when OpenTcpDirectChannel fails in else branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransOpenDirectChannelMockTest006, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_WIFI;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, OpenTcpDirectChannel(_, _, _))
        .WillOnce(DoAll(SetArgPointee<THIRD_ARG_INDEX>(TEST_MGR_CHANNEL_ID),
            Return(SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED)));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_START_SESSION_LISTENER_FAILED);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUpdateAppInfoMockTest001
 * @tc.desc: TransUpdateAppInfo returns SOFTBUS_TRANS_GET_LOCAL_IP_FAILED when
 *           LnnGetLocalStrInfo fails on the LNN_PROTOCOL_NIP branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransUpdateAppInfoMockTest001, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_NIP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_WIFI;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, LnnGetLocalStrInfo(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_LOCAL_IP_FAILED);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUpdateAppInfoMockTest002
 * @tc.desc: TransUpdateAppInfo returns SOFTBUS_TRANS_GET_LOCAL_IP_FAILED when
 *           LnnGetLocalStrInfoByIfnameIdx fails on the CONNECT_TCP else branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransUpdateAppInfoMockTest002, TestSize.Level1)
{
    AppInfo *appInfo = TestCreateAppInfo();
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt.socketOption.moduleId = DIRECT_CHANNEL_SERVER_WIFI;
    int32_t channelId = 0;

    EXPECT_CALL(mock_, LnnGetLocalStrInfoByIfnameIdx(_, _, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenDirectChannel(appInfo, &connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_LOCAL_IP_FAILED);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransTdcStopSessionProcMockTest001
 * @tc.desc: TransTdcStopSessionProc returns directly when session conn list is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTdcStopSessionProcMockTest001, TestSize.Level1)
{
    EXPECT_CALL(mock_, GetSessionConnList()).WillOnce(Return(nullptr));
    EXPECT_CALL(mock_, TransCancelEdcaParam(_, _)).Times(0);
    TransTdcStopSessionProc(DIRECT_CHANNEL_SERVER_WIFI);
}

/*
 * @tc.name: TransTdcStopSessionProcMockTest002
 * @tc.desc: TransTdcStopSessionProc returns directly when getting session conn lock fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTdcStopSessionProcMockTest002, TestSize.Level1)
{
    EXPECT_CALL(mock_, GetSessionConnLock()).WillOnce(Return(SOFTBUS_LOCK_ERR));
    EXPECT_CALL(mock_, TransCancelEdcaParam(_, _)).Times(0);
    TransTdcStopSessionProc(DIRECT_CHANNEL_SERVER_WIFI);
}

/*
 * @tc.name: TransTdcStopSessionProcMockTest003
 * @tc.desc: TransTdcStopSessionProc removes matched listenMod conn with invalid fd,
 *           skips DelTrigger/TransTdcSocketReleaseFd and notifies open fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTdcStopSessionProcMockTest003, TestSize.Level1)
{
    SessionConn *conn = TestAddManagerSessionConn(TEST_MGR_CHANNEL_ID, DIRECT_CHANNEL_SERVER_WIFI, INVALID_VALUE);
    ASSERT_TRUE(conn != nullptr);

    EXPECT_CALL(mock_, TransCancelEdcaParam(_, _)).Times(1);
    EXPECT_CALL(mock_, TransSrvDelDataBufNode(TEST_MGR_CHANNEL_ID)).Times(1);
    EXPECT_CALL(mock_, DelTrigger(_, _, _)).Times(0);
    EXPECT_CALL(mock_, TransTdcSocketReleaseFd(_, _)).Times(0);
    EXPECT_CALL(mock_, TransTdcOnChannelOpenFailed(_, _, _, _)).WillOnce(Return(SOFTBUS_OK));
    TransTdcStopSessionProc(DIRECT_CHANNEL_SERVER_WIFI);
    EXPECT_EQ(g_managerSessionList->cnt, 0);
}

/*
 * @tc.name: TransTdcStopSessionProcMockTest004
 * @tc.desc: TransTdcStopSessionProc removes matched listenMod conn with valid fd,
 *           DelTrigger and TransTdcSocketReleaseFd are called
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTdcStopSessionProcMockTest004, TestSize.Level1)
{
    SessionConn *conn = TestAddManagerSessionConn(TEST_MGR_CHANNEL_ID, DIRECT_CHANNEL_SERVER_WIFI, TEST_MGR_FD);
    ASSERT_TRUE(conn != nullptr);

    EXPECT_CALL(mock_, DelTrigger(DIRECT_CHANNEL_SERVER_WIFI, TEST_MGR_FD, RW_TRIGGER)).Times(1);
    EXPECT_CALL(mock_, TransTdcSocketReleaseFd(DIRECT_CHANNEL_SERVER_WIFI, TEST_MGR_FD)).Times(1);
    EXPECT_CALL(mock_, TransTdcOnChannelOpenFailed(_, _, _, _)).WillOnce(Return(SOFTBUS_OK));
    TransTdcStopSessionProc(DIRECT_CHANNEL_SERVER_WIFI);
    EXPECT_EQ(g_managerSessionList->cnt, 0);
}

/*
 * @tc.name: TransTdcStopSessionProcMockTest005
 * @tc.desc: TransTdcStopSessionProc keeps conn whose listenMod does not match
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectManagerMockTest, TransTdcStopSessionProcMockTest005, TestSize.Level1)
{
    SessionConn *conn = TestAddManagerSessionConn(TEST_MGR_CHANNEL_ID, DIRECT_CHANNEL_CLIENT, TEST_MGR_FD);
    ASSERT_TRUE(conn != nullptr);

    /* listenMod does not match, conn is kept */
    EXPECT_CALL(mock_, TransCancelEdcaParam(_, _)).Times(0);
    EXPECT_CALL(mock_, DelTrigger(_, _, _)).Times(0);
    TransTdcStopSessionProc(DIRECT_CHANNEL_SERVER_WIFI);
    EXPECT_EQ(g_managerSessionList->cnt, 1);

    /* matched listenMod cleans the conn */
    EXPECT_CALL(mock_, TransCancelEdcaParam(_, _)).Times(1);
    EXPECT_CALL(mock_, DelTrigger(DIRECT_CHANNEL_CLIENT, TEST_MGR_FD, RW_TRIGGER)).Times(1);
    EXPECT_CALL(mock_, TransTdcSocketReleaseFd(DIRECT_CHANNEL_CLIENT, TEST_MGR_FD)).Times(1);
    EXPECT_CALL(mock_, TransTdcOnChannelOpenFailed(_, _, _, _)).WillOnce(Return(SOFTBUS_OK));
    TransTdcStopSessionProc(DIRECT_CHANNEL_CLIENT);
    EXPECT_EQ(g_managerSessionList->cnt, 0);
}
}
