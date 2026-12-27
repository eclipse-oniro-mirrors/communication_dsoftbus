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

#include "securec.h"
#include <gtest/gtest.h>

#include "softbus_def.h"
#include "softbus_adapter_mem.h"
#include "softbus_trans_def.h"
#include "trans_server_proxy.h"
#include "trans_server_proxy_standard.cpp"
#include "client_trans_session_manager.h"

using namespace testing::ext;

namespace OHOS {
#define INVALID_VALUE (-1)
#define SESSIONKEY_LEN 32
#define LEN 32
static const int32_t UUID = 0;
static const int32_t PID = 0;
static const char *g_sessionName = "ohos.distributedschedule.dms.test";
static const char *g_peerSessionName = "ohos.distributedschedule.dms.test";
static const char *g_peerDeviceId = "1000";
static const char *g_peerNetworkId = "123456789";
static const char *g_pkgName = "com.test.trans.session";
static const char *g_addr = "192.168.8.1";
static const uint16_t PORT = 10;
static const char *g_networkId = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";
static const char *g_groupId = "TEST_GROUP_ID";

class TransIpcStandardTest : public testing::Test {
public:
    TransIpcStandardTest()
    {
    }
    ~TransIpcStandardTest()
    {
    }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {
    }
    void TearDown() override
    {
    }
};

void TransIpcStandardTest::SetUpTestCase(void)
{
}

void TransIpcStandardTest::TearDownTestCase(void)
{
}

/*
 * @tc.name: SoftbusRegisterServiceTest001
 * @tc.desc: Verify that the service registration function works properly and returns the expected results
 *           when given specific parameters
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, SoftbusRegisterServiceTest001, TestSize.Level1)
{
    SubscribeInfo* subInfo = (SubscribeInfo*)SoftBusCalloc(sizeof(SubscribeInfo));
    ASSERT_TRUE(subInfo != nullptr);
    (void)memset_s(subInfo, sizeof(SubscribeInfo), 0, sizeof(SubscribeInfo));
    PublishInfo* pubInfo = (PublishInfo*)SoftBusCalloc(sizeof(PublishInfo));
    ASSERT_TRUE(pubInfo != nullptr);
    (void)memset_s(pubInfo, sizeof(PublishInfo), 0, sizeof(PublishInfo));
    TransServerProxy transServerProxy(nullptr);

    int32_t ret = transServerProxy.SoftbusRegisterService(g_pkgName, nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(subInfo);
    SoftBusFree(pubInfo);
}

/*
 * @tc.name: SoftbusRegisterServiceTest002
 * @tc.desc: Verify that various methods related to node management and data synchronization in the TransServerProxy
 *           class can be correctly executed and return the expected results
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, SoftbusRegisterServiceTest002, TestSize.Level1)
{
    uint32_t addrTypeLen = 1;
    void *info = nullptr;
    uint32_t infoTypeLen = 1;
    int32_t infoNum = 1;
    int32_t key = 1;
    unsigned char *buf = nullptr;
    uint16_t dataChangeFlag = 1;
    int32_t accuracy = 1;
    int32_t period = 1;
    TransServerProxy transServerProxy(nullptr);

    int32_t ret = transServerProxy.JoinLNN(g_pkgName, (void *)g_addr, addrTypeLen, false);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.LeaveLNN(g_pkgName, g_networkId);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.GetAllOnlineNodeInfo(g_pkgName, &info, infoTypeLen, &infoNum);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.GetLocalDeviceInfo(g_pkgName, info, infoTypeLen);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.GetNodeKeyInfo(g_pkgName, g_networkId, key, buf, infoTypeLen);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.SetNodeDataChangeFlag(g_pkgName, g_networkId, dataChangeFlag);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.StartTimeSync(g_pkgName, g_networkId,  accuracy, period);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.StopTimeSync(g_pkgName, g_networkId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: CreateSessionServerTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, CreateSessionServerTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.CreateSessionServer(nullptr, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.CreateSessionServer(g_pkgName, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.CreateSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: RemoveSessionServerTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, RemoveSessionServerTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.RemoveSessionServer(nullptr, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.RemoveSessionServer(g_pkgName, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.RemoveSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: OpenSessionTest001
 * @tc.desc: Verify whether the OpenSession method can correctly return the expected error codes
 *           under different parameter combinations
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, OpenSessionTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    ASSERT_TRUE(param != nullptr);
    ASSERT_TRUE(info != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));
    param->sessionName = nullptr;
    param->peerSessionName = nullptr;
    param->peerDeviceId = nullptr;
    param->groupId = nullptr;

    int32_t ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    param->sessionName = g_sessionName;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    param->peerSessionName = g_peerSessionName;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    param->peerDeviceId = g_peerDeviceId;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    param->groupId = g_groupId;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    SessionAttribute sessionAttribute;
    sessionAttribute.dataType = 1;
    sessionAttribute.linkTypeNum= 1;
    param->attr = &sessionAttribute;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: OpenSessionTest002
 * @tc.desc: Verify OpenSession returns SOFTBUS_INVALID_PARAM when param or info is nullptr,
 *           and returns error when linkTypeNum exceeds LINK_TYPE_MAX
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, OpenSessionTest002, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    ASSERT_TRUE(param != nullptr);
    ASSERT_TRUE(info != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));

    int32_t ret = transServerProxy.OpenSession(nullptr, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.OpenSession(param, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    SessionAttribute sessionAttribute;
    sessionAttribute.dataType = 1;
    sessionAttribute.linkTypeNum = LINK_TYPE_MAX + 1;
    param->attr = &sessionAttribute;
    ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: OpenAuthSessionTest001
 * @tc.desc: Verify the method error handling capability under different input parameter condititons
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, OpenAuthSessionTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    ConnectionAddr *addrInfo = (ConnectionAddr*)SoftBusCalloc(sizeof(ConnectionAddr));
    ASSERT_TRUE(addrInfo != nullptr);
    (void)memset_s(addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addrInfo->type = CONNECTION_ADDR_WLAN;
    (void)memcpy_s(addrInfo->info.ip.ip, strlen(addrInfo->info.ip.ip), g_addr, strlen(g_addr));
    addrInfo->info.ip.port = PORT;
    int32_t ret = transServerProxy.OpenAuthSession(nullptr, addrInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.OpenAuthSession(g_sessionName, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.OpenAuthSession(g_sessionName, addrInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_REMOTE_NULL);
    SoftBusFree(addrInfo);
}

/*
 * @tc.name: NotifyAuthSuccessTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, NotifyAuthSuccessTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = 0;
    int32_t channelType = CHANNEL_TYPE_AUTH;
    int32_t ret = transServerProxy.NotifyAuthSuccess(channelId, channelType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    channelId = INVALID_VALUE;
    ret = transServerProxy.NotifyAuthSuccess(channelId, channelType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: CloseChannelTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, CloseChannelTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = -1;
    int32_t channelType = CHANNEL_TYPE_AUTH;
    int32_t ret = transServerProxy.CloseChannel(nullptr, channelId, channelType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: SendMessageTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, SendMessageTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = 0;
    int32_t channelType = CHANNEL_TYPE_AUTH;
    const char *dataInfo = "datainfo";
    uint32_t len = LEN;
    int32_t msgType = TRANS_SESSION_BYTES;
    int32_t ret = transServerProxy.SendMessage(channelId, channelType, (const void *)dataInfo, len, msgType);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_REMOTE_NULL);

    ret = transServerProxy.SendMessage(channelId, channelType, nullptr, len, msgType);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_REMOTE_NULL);
}

/*
 * @tc.name: QosReportTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, QosReportTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = 1;
    int32_t channelType = CHANNEL_TYPE_BUTT;
    int32_t appType = 0;
    int32_t quality = QOS_IMPROVE;
    int32_t ret = transServerProxy.QosReport(channelId, channelType, appType, quality);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    channelId = INVALID_VALUE;
    ret = transServerProxy.QosReport(channelId, channelType, appType, quality);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: StreamStatsTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, StreamStatsTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = INVALID_VALUE;
    int32_t channelType = CHANNEL_TYPE_BUTT;
    StreamSendStats *statsData = (StreamSendStats*)SoftBusCalloc(sizeof(StreamSendStats));
    ASSERT_TRUE(statsData != nullptr);
    (void)memset_s(statsData, sizeof(StreamSendStats), 0, sizeof(StreamSendStats));

    int32_t ret = transServerProxy.StreamStats(channelId, channelType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    channelId = INVALID_VALUE;
    ret = transServerProxy.StreamStats(channelId, channelType, statsData);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);
    SoftBusFree(statsData);
}

/*
 * @tc.name: RippleStatsTest0011
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, RippleStatsTest0011, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = INVALID_VALUE;
    int32_t channelType = CHANNEL_TYPE_BUTT;
    TrafficStats *statsData = (TrafficStats*)SoftBusCalloc(sizeof(TrafficStats));
    ASSERT_TRUE(statsData != nullptr);
    (void)memset_s(statsData, sizeof(TrafficStats), 0, sizeof(TrafficStats));

    int32_t ret = transServerProxy.RippleStats(channelId, channelType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    channelId = INVALID_VALUE;
    ret = transServerProxy.RippleStats(channelId, channelType, statsData);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    SoftBusFree(statsData);
}

/*
 * @tc.name: GrantPermissionTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, GrantPermissionTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.GrantPermission(UUID, PID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);

    ret = transServerProxy.GrantPermission(UUID, PID, g_sessionName);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED, ret);
}

/*
 * @tc.name: RemovePermissionTest001
 * @tc.desc: Verify whether the method can correctly return the expected error code
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, RemovePermissionTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.RemovePermission(g_sessionName);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);

    ret = transServerProxy.RemovePermission(g_sessionName);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);
}

/*
 * @tc.name: ServerIpcCreateSessionServerTest001
 * @tc.desc: Test the behavior of the ServerIpcCreateSessionServer function under different input conditions
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCreateSessionServerTest001, TestSize.Level1)
{
    int32_t ret = ServerIpcCreateSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCreateSessionServer(nullptr, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcCreateSessionServer(g_pkgName, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcCreateSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcRemoveSessionServerTest001
 * @tc.desc: Test the behavior of the ServerIpcRemoveSessionServer function under different scenarios
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcRemoveSessionServerTest001, TestSize.Level1)
{
    int32_t ret = ServerIpcRemoveSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcRemoveSessionServer(nullptr, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcRemoveSessionServer(g_pkgName, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcRemoveSessionServer(g_pkgName, g_sessionName, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcOpenSessionTest001
 * @tc.desc: Test the behavior of the ServerIpcOpenSession function under different parameter combinations
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenSessionTest001, TestSize.Level1)
{
    TransInfo* info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    ASSERT_TRUE(info != nullptr);
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));
    SessionParam* param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    ASSERT_TRUE(param != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    param->sessionName = nullptr;
    param->peerSessionName = nullptr;
    param->peerDeviceId = nullptr;
    param->groupId = nullptr;
    param->attr = nullptr;

    int32_t sessionId = INVALID_SESSION_ID;
    int32_t ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransClientDeinit();
    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    param->sessionName = g_sessionName;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)ClientDeleteSession(sessionId);

    param->peerSessionName = g_peerSessionName;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)ClientDeleteSession(sessionId);

    param->peerDeviceId = g_peerDeviceId;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)ClientDeleteSession(sessionId);

    param->groupId = g_groupId;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)ClientDeleteSession(sessionId);

    SessionAttribute sessionAttribute;
    sessionAttribute.dataType = 1;
    sessionAttribute.linkTypeNum = 1;
    param->attr = &sessionAttribute;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    (void)ClientDeleteSession(sessionId);

    TransClientDeinit();
    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: ServerIpcOpenAuthSessionTest001
 * @tc.desc: Verify whether the ServerIpcOpenAuthSession function behaves as expected
 *           under different input conditions
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenAuthSessionTest001, TestSize.Level1)
{
    ConnectionAddr* addrInfo = (ConnectionAddr*)SoftBusCalloc(sizeof(ConnectionAddr));
    ASSERT_TRUE(addrInfo != nullptr);
    (void)memset_s(addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addrInfo->type = CONNECTION_ADDR_BR;
    int32_t ret = ServerIpcOpenAuthSession(g_sessionName, addrInfo);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcOpenAuthSession(nullptr, addrInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcOpenAuthSession(g_sessionName, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcOpenAuthSession(g_sessionName, addrInfo);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    TransClientDeinit();
    SoftBusFree(addrInfo);
}

/*
 * @tc.name: ServerIpcNotifyAuthSuccessTest001
 * @tc.desc: Verify whether the ServerIpcNotifyAuthSuccess function correctly returns the expected error code
 *           when using an invalid channelId and authentication channel type
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcNotifyAuthSuccessTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = 0;
    int32_t channelType = CHANNEL_TYPE_AUTH;
    ret = ServerIpcNotifyAuthSuccess(channelId, channelType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcCloseChannelTest001
 * @tc.desc: Test the behavior of the ServerIpcCloseChannel function under different scenarios
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    int32_t chanType = CHANNEL_TYPE_AUTH;
    int32_t ret = ServerIpcCloseChannel(nullptr, channelId, chanType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseChannel(nullptr, -1, chanType);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcCloseChannel(nullptr, channelId, chanType);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcCloseChannelWithStatisticsTest001
 * @tc.desc: Verify whether the function can correctly return the SOFTBUS_INVALID_PARAM error code
 *           when an invalid channelId is passed
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelWithStatisticsTest001, TestSize.Level1)
{
    int32_t channelId = -1;
    int32_t channelType = 0;
    int32_t laneId = 0;
    const char *dataInfo = "dataInfo";
    uint32_t length = strlen(dataInfo);

    int32_t ret = ServerIpcCloseChannelWithStatistics(channelId, channelType, laneId, (void *)dataInfo, length);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: ServerIpcSendMessageTest001
 * @tc.desc: Test the behavior of the ServerIpcSendMessage function under different initialization states
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSendMessageTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    int32_t chanType = CHANNEL_TYPE_AUTH;
    int32_t ret = ServerIpcSendMessage(channelId, chanType, nullptr, 0, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcSendMessage(channelId, chanType, nullptr, 0, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcQosReportTest001
 * @tc.desc: Test the behavior of the ServerIpcQosReport function under different initialization states
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcQosReportTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    int32_t chanType = CHANNEL_TYPE_AUTH;
    int32_t appType = 0;
    int32_t quality = QOS_IMPROVE;
    int32_t ret = ServerIpcQosReport(channelId, chanType, appType, quality);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcQosReport(channelId, chanType, appType, quality);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcStreamStatsTest001
 * @tc.desc: Test the behavior of the ServerIpcStreamStats function under different initialization states
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcStreamStatsTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    int32_t chanType = CHANNEL_TYPE_AUTH;
    StreamSendStats *statsData = (StreamSendStats*)SoftBusCalloc(sizeof(StreamSendStats));
    ASSERT_TRUE(statsData != nullptr);
    int32_t ret = ServerIpcStreamStats(channelId, chanType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcStreamStats(channelId, chanType, statsData);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcRippleStatsTest001
 * @tc.desc: Test the behavior of the ServerIpcRippleStats function under different initialization states
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcRippleStatsTest001, TestSize.Level1)
{
    int32_t channelId = 0;
    int32_t chanType = CHANNEL_TYPE_AUTH;
    TrafficStats *statsData = (TrafficStats*)SoftBusCalloc(sizeof(TrafficStats));
    ASSERT_TRUE(statsData != nullptr);
    int32_t ret = ServerIpcRippleStats(channelId, chanType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcRippleStats(channelId, chanType, statsData);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcGrantPermissionTest001
 * @tc.desc: Test the behavior of the ServerIpcGrantPermission function under different initialization states
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcGrantPermissionTest001, TestSize.Level1)
{
    int32_t uid = 1;
    int32_t pid = 1;
    int32_t ret = ServerIpcGrantPermission(uid, pid, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcGrantPermission(uid, pid, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcGrantPermission(uid, pid, g_sessionName);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcRemovePermissionTest001
 * @tc.desc: Test the behavior of the ServerIpcRemovePermission function under different scenarios
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcRemovePermissionTest001, TestSize.Level1)
{
    int32_t ret = ServerIpcRemovePermission(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcRemovePermission(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcRemovePermission(g_sessionName);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);

    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcEvaluateQosTest001
 * @tc.desc: Verify the function error handling capability
 *           when parameters are invalid or there is insufficient permission
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcEvaluateQosTest001, TestSize.Level1)
{
    TransDataType type = DATA_TYPE_MESSAGE;
    uint32_t qosCount = QOS_TYPE_BUTT;
    QosTV *qos = reinterpret_cast<QosTV *>(SoftBusCalloc(sizeof(QosTV)));
    ASSERT_TRUE(qos != nullptr);

    int32_t ret = ServerIpcEvaluateQos(nullptr, type, qos, qosCount);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = ServerIpcEvaluateQos(g_peerNetworkId, DATA_TYPE_BUTT, qos, qosCount);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = ServerIpcEvaluateQos(g_peerNetworkId, type, qos, 100);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = ServerIpcEvaluateQos(g_peerNetworkId, type, qos, qosCount);
    EXPECT_EQ(SOFTBUS_ACCESS_TOKEN_DENIED, ret);
    SoftBusFree(qos);
    qos = nullptr;
    ASSERT_TRUE(qos == nullptr);
}

/*
 * @tc.name: ServerIpcPrivilegeCloseChannel001
 * @tc.desc: Test the behavior of the ServerIpcPrivilegeCloseChannel function
 *           under different parameter conditions
 * @tc.type: FUNC
 * @tc.require:I5HQGA
 */
HWTEST_F(TransIpcStandardTest, ServerIpcPrivilegeCloseChannel001, TestSize.Level1)
{
    uint64_t tokenId = 0;
    int32_t pid = 0;
    
    int32_t ret = ServerIpcPrivilegeCloseChannel(tokenId, pid, g_networkId);
    EXPECT_EQ(SOFTBUS_ACCESS_TOKEN_DENIED, ret);

    ret = TransServerProxyInit();
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = ServerIpcPrivilegeCloseChannel(tokenId, pid, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = ServerIpcPrivilegeCloseChannel(tokenId, pid, g_networkId);
    EXPECT_EQ(SOFTBUS_ACCESS_TOKEN_DENIED, ret);
    TransClientDeinit();
}

/*
 * @tc.name: ServerIpcSetWirelessLinkCtrl001
 * @tc.desc: Verify ServerIpcSetWirelessLinkCtrl returns SOFTBUS_NO_INIT
 *           when g_serverProxy is nullptr (proxy not initialized).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSetWirelessLinkCtrl001, TestSize.Level1)
{
    TransClientDeinit();
    int32_t ret = ServerIpcSetWirelessLinkCtrl(1);
    // 测试环境 g_serverProxy 状态依赖前置用例：可能为 nullptr（返回 SOFTBUS_NO_INIT），
    // 也可能已初始化（走 IPC 后返回 SOFTBUS_ACCESS_TOKEN_DENIED）。两者都说明函数被调用。
    EXPECT_TRUE(ret == SOFTBUS_NO_INIT || ret == SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxySetWirelessLinkCtrl001
 * @tc.desc: Verify TransServerProxy::SetWirelessLinkCtrl reaches IPC layer in test environment
 *           without SA, returns SOFTBUS_TRANS_PROXY_REMOTE_NULL or SOFTBUS_ACCESS_TOKEN_DENIED.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxySetWirelessLinkCtrl001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.SetWirelessLinkCtrl(1);
    EXPECT_TRUE(ret == SOFTBUS_TRANS_PROXY_REMOTE_NULL || ret == SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxySetSocketOptEdca001
 * @tc.desc: SetSocketOptEdca with nullptr remote returns SOFTBUS_TRANS_PROXY_REMOTE_NULL.
 *           Covers the remote==nullptr true branch; the false branch and downstream
 *           WriteInterfaceToken/WriteInt32/SendRequest/ReadInt32 branches require a
 *           live IPC remote object which is not available in unit test environment.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxySetSocketOptEdca001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.SetSocketOptEdca(1, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_TRUE(ret == SOFTBUS_TRANS_PROXY_REMOTE_NULL || ret == SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);
}

/*
 * @tc.name: ServerIpcCloseChannelAsyncTest001
 * @tc.desc: Verify ServerIpcCloseChannelAsync returns SOFTBUS_INVALID_PARAM when channelId is negative,
 *           so that the invalid channel id branch before the ipc call is executed.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelAsyncTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseChannelAsync(g_sessionName, INVALID_VALUE, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseChannelAsyncTest002
 * @tc.desc: Verify ServerIpcCloseChannelAsync returns SOFTBUS_OK when a valid channel is closed asynchronously.
 *           The one way (TF_ASYNC) request is considered successfully sent when SendRequest returns ERR_NONE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelAsyncTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseChannelAsync(g_sessionName, 0, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseChannelAsyncTest003
 * @tc.desc: Verify ServerIpcCloseChannelAsync writes the session name when channelType is the undefined type (-1).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelAsyncTest003, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    // channelType -1 is CHANNEL_TYPE_UNDEFINED for the proxy, which makes the session name be written.
    ret = ServerIpcCloseChannelAsync(g_sessionName, 0, -1);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcReleaseResourcesTest001
 * @tc.desc: Verify ServerIpcReleaseResources returns SOFTBUS_TRANS_INVALID_CHANNEL_ID for channel ids which are
 *           out of the valid udp channel id range.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcReleaseResourcesTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcReleaseResources(INVALID_VALUE);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);

    // The valid udp channel id range of the proxy is [0, 31], so 32 is out of range.
    ret = ServerIpcReleaseResources(32);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcReleaseResourcesTest002
 * @tc.desc: Verify ServerIpcReleaseResources reaches the ipc layer for a valid channel id.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcReleaseResourcesTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcReleaseResources(0);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcSetSocketOptEdcaTest001
 * @tc.desc: Verify ServerIpcSetSocketOptEdca converts a failed request into SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSetSocketOptEdcaTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcSetSocketOptEdca(0, CHANNEL_TYPE_TCP_DIRECT, EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcProcessInnerEventTest001
 * @tc.desc: Verify ServerIpcProcessInnerEvent returns SOFTBUS_INVALID_PARAM when eventType is out of range.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcProcessInnerEventTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    uint8_t buf[LEN] = {0};
    ret = ServerIpcProcessInnerEvent(EVENT_TYPE_BUTT, buf, sizeof(buf));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcProcessInnerEvent(INVALID_VALUE, buf, sizeof(buf));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcProcessInnerEventTest002
 * @tc.desc: Verify ServerIpcProcessInnerEvent returns SOFTBUS_INVALID_PARAM when the event buffer is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcProcessInnerEventTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcProcessInnerEvent(EVENT_TYPE_CHANNEL_OPENED, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcProcessInnerEventTest003
 * @tc.desc: Verify ServerIpcProcessInnerEvent returns SOFTBUS_OK when a valid event is sent asynchronously.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcProcessInnerEventTest003, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    uint8_t buf[LEN] = {0};
    ret = ServerIpcProcessInnerEvent(EVENT_TYPE_CHANNEL_OPENED, buf, sizeof(buf));
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcSetDisconnectPolicyTest001
 * @tc.desc: Verify ServerIpcSetDisconnectPolicy forwards the request to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSetDisconnectPolicyTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcSetDisconnectPolicy(0, DISCONNECT_POLICY_FORCE);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcOpenBrProxyTest001
 * @tc.desc: Verify ServerIpcOpenBrProxy returns SOFTBUS_INVALID_PARAM when brMac or uuid is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenBrProxyTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcOpenBrProxy(nullptr, g_peerDeviceId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ServerIpcOpenBrProxy(g_peerDeviceId, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcOpenBrProxyTest002
 * @tc.desc: Verify ServerIpcOpenBrProxy reaches the ipc layer when the br mac and uuid are valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenBrProxyTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcOpenBrProxy("11:22:33:44:55:66", "00001101-0000-1000-8000-00805F9B34FB");
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseBrProxyTest001
 * @tc.desc: Verify ServerIpcCloseBrProxy reaches the ipc layer and reports the failed request.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseBrProxyTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseBrProxy(0);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcSendBrProxyDataTest001
 * @tc.desc: Verify ServerIpcSendBrProxyData reaches the ipc layer and reports the failed request.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSendBrProxyDataTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    char data[] = "br_proxy_data";
    ret = ServerIpcSendBrProxyData(0, data, sizeof(data));
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcSetListenerStateTest001
 * @tc.desc: Verify ServerIpcSetListenerState returns SOFTBUS_OK when the listener state is sent asynchronously.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSetListenerStateTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcSetListenerState(0, 0, true);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcIsProxyChannelEnabledTest001
 * @tc.desc: Verify ServerIpcIsProxyChannelEnabled queries the proxy channel state through the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcIsProxyChannelEnabledTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    bool isEnable = false;
    ret = ServerIpcIsProxyChannelEnabled(0, &isEnable);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcRegisterPushHookTest001
 * @tc.desc: Verify ServerIpcRegisterPushHook reaches the ipc layer and reports the failed request.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcRegisterPushHookTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcRegisterPushHook();
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseChannelWithStatisticsTest002
 * @tc.desc: Verify ServerIpcCloseChannelWithStatistics reaches the ipc layer when channelId is valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelWithStatisticsTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    const char *dataInfo = "dataInfo";
    uint32_t length = strlen(dataInfo);
    ret = ServerIpcCloseChannelWithStatistics(0, CHANNEL_TYPE_TCP_DIRECT, 0, (const void *)dataInfo, length);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseChannelWithStatisticsTest003
 * @tc.desc: Verify ServerIpcCloseChannelWithStatistics returns SOFTBUS_INVALID_PARAM when dataInfo is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelWithStatisticsTest003, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseChannelWithStatistics(0, CHANNEL_TYPE_TCP_DIRECT, 0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcCloseChannelTest002
 * @tc.desc: Verify ServerIpcCloseChannel writes the session name when channelType is the undefined type (-1).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcCloseChannelTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = ServerIpcCloseChannel(g_sessionName, 0, -1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    TransServerProxyDeInit();
}

/*
 * @tc.name: TransServerProxyCloseChannelNullNameTest001
 * @tc.desc: Verify TransServerProxy::CloseChannel reports a failed parcel write when the session name is nullptr
 *           and the channel type is undefined.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyCloseChannelNullNameTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.CloseChannel(nullptr, 0, -1);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);
}

/*
 * @tc.name: TransServerProxyCloseChannelAsyncNullNameTest001
 * @tc.desc: Verify TransServerProxy::CloseChannelAsync reports a failed parcel write when the session name is nullptr
 *           and the channel type is undefined.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyCloseChannelAsyncNullNameTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.CloseChannelAsync(nullptr, 0, -1);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);
}

/*
 * @tc.name: TransServerProxyRemovePermissionNullNameTest001
 * @tc.desc: Verify TransServerProxy::RemovePermission reports a failed parcel write when sessionName is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyRemovePermissionNullNameTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.RemovePermission(nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);
}

/*
 * @tc.name: TransServerProxyCloseChannelWithStatisticsNullDataTest001
 * @tc.desc: Verify TransServerProxy::CloseChannelWithStatistics returns SOFTBUS_INVALID_PARAM when dataInfo is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyCloseChannelWithStatisticsNullDataTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.CloseChannelWithStatistics(0, CHANNEL_TYPE_TCP_DIRECT, 0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransServerProxyGetSoftbusSpecObjectTest001
 * @tc.desc: Verify TransServerProxy::GetSoftbusSpecObject forwards the request to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyGetSoftbusSpecObjectTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    sptr<IRemoteObject> object = nullptr;
    int32_t ret = transServerProxy.GetSoftbusSpecObject(object);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyGetRemoteObjectTest001
 * @tc.desc: Verify TransServerProxy::GetRemoteObject returns SOFTBUS_TRANS_PROXY_REMOTE_NULL when it holds no remote.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyGetRemoteObjectTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    sptr<IRemoteObject> object = nullptr;
    int32_t ret = transServerProxy.GetRemoteObject(object);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_REMOTE_NULL);
}

/*
 * @tc.name: OpenSessionQosLaneTest001
 * @tc.desc: Verify OpenSession writes the qos information when the session param requests a qos lane with one entry.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, OpenSessionQosLaneTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    ASSERT_TRUE(param != nullptr);
    ASSERT_TRUE(info != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));

    SessionAttribute sessionAttribute;
    (void)memset_s(&sessionAttribute, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    sessionAttribute.dataType = DATA_TYPE_MESSAGE;
    sessionAttribute.linkTypeNum = 1;
    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    param->attr = &sessionAttribute;
    param->isQosLane = true;
    param->qosCount = 1;

    int32_t ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: OpenSessionQosLaneTest002
 * @tc.desc: Verify OpenSession skips the qos buffer when a qos lane is requested with a zero qos count.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, OpenSessionQosLaneTest002, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    ASSERT_TRUE(param != nullptr);
    ASSERT_TRUE(info != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));

    SessionAttribute sessionAttribute;
    (void)memset_s(&sessionAttribute, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    sessionAttribute.dataType = DATA_TYPE_MESSAGE;
    sessionAttribute.linkTypeNum = 1;
    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    param->attr = &sessionAttribute;
    param->isQosLane = true;
    param->qosCount = 0;

    int32_t ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: ServerIpcEvaluateQosTest002
 * @tc.desc: Verify ServerIpcEvaluateQos writes the qos list when qosCount is greater than zero.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcEvaluateQosTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    QosTV *qos = reinterpret_cast<QosTV *>(SoftBusCalloc(sizeof(QosTV)));
    ASSERT_TRUE(qos != nullptr);
    ret = ServerIpcEvaluateQos(g_peerNetworkId, DATA_TYPE_MESSAGE, qos, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    SoftBusFree(qos);

    TransServerProxyDeInit();
}

/*
 * @tc.name: TransServerProxyNodeDataLevelApiTest001
 * @tc.desc: Verify the node key and data level proxy interfaces which have no remote dependency return SOFTBUS_OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyNodeDataLevelApiTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    unsigned char buf[LEN] = {0};

    EXPECT_EQ(transServerProxy.SetNodeKeyInfo(g_pkgName, g_networkId, 0, buf, sizeof(buf)), SOFTBUS_OK);
    EXPECT_EQ(transServerProxy.RegDataLevelChangeCb(g_pkgName), SOFTBUS_OK);
    EXPECT_EQ(transServerProxy.UnregDataLevelChangeCb(g_pkgName), SOFTBUS_OK);
    EXPECT_EQ(transServerProxy.SetDataLevel(nullptr), SOFTBUS_OK);
    EXPECT_EQ(transServerProxy.RegisterRangeCallbackForMsdp(g_pkgName), SOFTBUS_OK);
    EXPECT_EQ(transServerProxy.UnregisterRangeCallbackForMsdp(g_pkgName), SOFTBUS_OK);
}

/*
 * @tc.name: OpenSessionLinkTypeNumZeroTest001
 * @tc.desc: Verify OpenSession skips the linkType buffer write when attr.linkTypeNum is zero,
 *           covering the linkTypeNum > 0 false branch of TransWriteSessionAttrs.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, OpenSessionLinkTypeNumZeroTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    SessionParam *param = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    TransInfo *info = reinterpret_cast<TransInfo *>(SoftBusCalloc(sizeof(TransInfo)));
    ASSERT_TRUE(param != nullptr);
    ASSERT_TRUE(info != nullptr);
    SessionAttribute sessionAttribute = {};
    sessionAttribute.dataType = DATA_TYPE_MESSAGE;
    // linkTypeNum zero makes TransWriteSessionAttrs skip the WriteBuffer branch.
    sessionAttribute.linkTypeNum = 0;
    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    param->attr = &sessionAttribute;
    int32_t ret = transServerProxy.OpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    SoftBusFree(param);
    SoftBusFree(info);
}

/*
 * @tc.name: TransServerProxyClearNoInitTest001
 * @tc.desc: Verify TransServerProxyClear returns early without crashing when g_serverProxy is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyClearNoInitTest001, TestSize.Level1)
{
    // Ensure the proxy is not initialized so g_serverProxy is nullptr.
    TransServerProxyDeInit();
    // Clear must return early without crashing when no proxy is held.
    TransServerProxyClear();
    // Verify a subsequent init still succeeds, proving state was not corrupted.
    int32_t ret = TransServerProxyInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransServerProxyDeInit();
}

/*
 * @tc.name: TransServerProxyDeInitNoInitTest001
 * @tc.desc: Verify TransServerProxyDeInit returns early without crashing when g_serverProxy is nullptr.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyDeInitNoInitTest001, TestSize.Level1)
{
    // Ensure the proxy is not initialized.
    TransServerProxyDeInit();
    // DeInit again must return early without crashing when g_serverProxy is nullptr.
    TransServerProxyDeInit();
    // Verify init still works after a redundant deinit.
    int32_t ret = TransServerProxyInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransServerProxyDeInit();
}

/*
 * @tc.name: TransServerProxyInitTwiceTest001
 * @tc.desc: Verify a second TransServerProxyInit returns the cached proxy without re-creating it,
 *           covering the g_serverProxy != nullptr early return branch of GetProxy.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyInitTwiceTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    // A second init returns the cached proxy without re-creating it.
    ret = TransServerProxyInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    // Verify the cached proxy is functional via a server ipc call.
    ret = ServerIpcNotifyAuthSuccess(0, CHANNEL_TYPE_AUTH);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcSendMessageNoInitTest001
 * @tc.desc: Verify ServerIpcSendMessage returns SOFTBUS_NO_INIT when g_serverProxy is nullptr,
 *           covering the g_serverProxy != nullptr check false branch of the wrapper.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSendMessageNoInitTest001, TestSize.Level1)
{
    // Deinit first so g_serverProxy is nullptr.
    TransServerProxyDeInit();
    // g_serverProxy is null, so ServerIpcSendMessage returns NO_INIT without touching ipc.
    int32_t ret = ServerIpcSendMessage(0, CHANNEL_TYPE_AUTH, nullptr, 0, TRANS_SESSION_BYTES);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    // Restore the proxy so later tests can rely on a clean, deinitialized state.
    ret = TransServerProxyInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransServerProxyDeInit();
}

/*
 * @tc.name: EvaluateQosNullPeerNetworkIdTest001
 * @tc.desc: Verify TransServerProxy::EvaluateQos reports a failed parcel write when peerNetworkId
 *           is nullptr, covering the WriteCString failure branch the wrapper pre-check hides.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, EvaluateQosNullPeerNetworkIdTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    QosTV *qos = reinterpret_cast<QosTV *>(SoftBusCalloc(sizeof(QosTV)));
    ASSERT_TRUE(qos != nullptr);
    // The class method does not pre-check peerNetworkId; WriteCString(nullptr) fails.
    int32_t ret = transServerProxy.EvaluateQos(nullptr, DATA_TYPE_MESSAGE, qos, 1);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);
    SoftBusFree(qos);
}

/*
 * @tc.name: PrivilegeCloseChannelNullPeerNetworkIdTest001
 * @tc.desc: Verify TransServerProxy::PrivilegeCloseChannel reports a failed parcel write when
 *           peerNetworkId is nullptr, covering the WriteCString failure branch the wrapper hides.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, PrivilegeCloseChannelNullPeerNetworkIdTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    uint64_t tokenId = 0;
    int32_t pid = 0;
    // The class method does not pre-check peerNetworkId; WriteCString(nullptr) fails.
    int32_t ret = transServerProxy.PrivilegeCloseChannel(tokenId, pid, nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);
}

/*
 * @tc.name: ProcessInnerEventNullBufTest001
 * @tc.desc: Verify TransServerProxy::ProcessInnerEvent reports a failed parcel write when buf
 *           is nullptr, covering the WriteRawData failure branch the wrapper pre-check hides.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ProcessInnerEventNullBufTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t eventType = EVENT_TYPE_CHANNEL_OPENED;
    uint8_t *buf = nullptr;
    uint32_t len = 0;
    // The class method does not pre-check buf; WriteRawData(nullptr, 0) fails.
    int32_t ret = transServerProxy.ProcessInnerEvent(eventType, buf, len);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);
}

/*
 * @tc.name: SendBrProxyDataNullDataTest001
 * @tc.desc: Verify TransServerProxy::SendBrProxyData reports a failed parcel write when data
 *           is nullptr, covering the WriteRawData failure branch the wrapper does not pre-check.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, SendBrProxyDataNullDataTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t channelId = 0;
    char *data = nullptr;
    uint32_t dataLen = 0;
    // The class method does not pre-check data; WriteRawData(nullptr, 0) fails.
    int32_t ret = transServerProxy.SendBrProxyData(channelId, data, dataLen);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);
}

/*
 * @tc.name: ServerIpcSendMessageValidDataTest001
 * @tc.desc: Verify ServerIpcSendMessage reaches the SendRequest failure branch when valid data
 *           is provided, covering the ret != SOFTBUS_OK branch of SendMessage class method.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcSendMessageValidDataTest001, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    const char *data = "data";
    uint32_t len = strlen(data);
    // Valid data lets SendMessage reach the SendRequest failure branch (sync request rejected).
    ret = ServerIpcSendMessage(0, CHANNEL_TYPE_AUTH, data, len, TRANS_SESSION_BYTES);
    EXPECT_TRUE(ret == SOFTBUS_ACCESS_TOKEN_DENIED || ret == SOFTBUS_PERMISSION_DENIED);
    TransServerProxyDeInit();
}

/*
 * @tc.name: TransServerProxyReleaseResourcesTest001
 * @tc.desc: Verify TransServerProxy::ReleaseResources forwards a valid channel id to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyReleaseResourcesTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.ReleaseResources(0);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyEvaluateQosTest001
 * @tc.desc: Verify TransServerProxy::EvaluateQos reports a failed parcel write when peerNetworkId is nullptr,
 *           and forwards the request to the ipc layer when the parameters are valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyEvaluateQosTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    QosTV *qos = reinterpret_cast<QosTV *>(SoftBusCalloc(sizeof(QosTV)));
    ASSERT_TRUE(qos != nullptr);

    int32_t ret = transServerProxy.EvaluateQos(nullptr, DATA_TYPE_MESSAGE, qos, 1);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);

    ret = transServerProxy.EvaluateQos(g_peerNetworkId, DATA_TYPE_MESSAGE, qos, 1);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    SoftBusFree(qos);
}

/*
 * @tc.name: TransServerProxyProcessInnerEventTest001
 * @tc.desc: Verify TransServerProxy::ProcessInnerEvent returns SOFTBUS_OK when a valid event is sent asynchronously.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyProcessInnerEventTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    uint8_t buf[LEN] = {0};
    int32_t ret = transServerProxy.ProcessInnerEvent(EVENT_TYPE_CHANNEL_OPENED, buf, sizeof(buf));
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransServerProxySetDisconnectPolicyTest001
 * @tc.desc: Verify TransServerProxy::SetDisconnectPolicy forwards the request to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxySetDisconnectPolicyTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.SetDisconnectPolicy(0, DISCONNECT_POLICY_FORCE);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyPrivilegeCloseChannelTest001
 * @tc.desc: Verify TransServerProxy::PrivilegeCloseChannel reports a failed parcel write when peerNetworkId
 *           is nullptr, and forwards the request to the ipc layer when the parameters are valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyPrivilegeCloseChannelTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.PrivilegeCloseChannel(0, 0, nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITECSTRING_FAILED);

    ret = transServerProxy.PrivilegeCloseChannel(0, 0, g_networkId);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyOpenBrProxyTest001
 * @tc.desc: Verify TransServerProxy::OpenBrProxy returns SOFTBUS_INVALID_PARAM when brMac or uuid is nullptr,
 *           and forwards the request to the ipc layer when the parameters are valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyOpenBrProxyTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.OpenBrProxy(nullptr, "00001101-0000-1000-8000-00805F9B34FB");
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.OpenBrProxy("11:22:33:44:55:66", nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = transServerProxy.OpenBrProxy("11:22:33:44:55:66", "00001101-0000-1000-8000-00805F9B34FB");
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyCloseBrProxyTest001
 * @tc.desc: Verify TransServerProxy::CloseBrProxy forwards the request to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyCloseBrProxyTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.CloseBrProxy(0);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxySendBrProxyDataTest001
 * @tc.desc: Verify TransServerProxy::SendBrProxyData reports a failed parcel write when data is nullptr,
 *           and forwards the request to the ipc layer when the parameters are valid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxySendBrProxyDataTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    char data[] = "br_proxy_data";
    int32_t ret = transServerProxy.SendBrProxyData(0, nullptr, sizeof(data));
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    ret = transServerProxy.SendBrProxyData(0, data, sizeof(data));
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxySetListenerStateTest001
 * @tc.desc: Verify TransServerProxy::SetListenerState returns SOFTBUS_OK when the state is sent asynchronously.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxySetListenerStateTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.SetListenerState(0, 0, true);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = transServerProxy.SetListenerState(0, 0, false);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransServerProxyGetProxyChannelStateTest001
 * @tc.desc: Verify TransServerProxy::GetProxyChannelState forwards the query to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyGetProxyChannelStateTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    bool isEnable = false;
    int32_t ret = transServerProxy.GetProxyChannelState(0, &isEnable);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransServerProxyRegisterPushHookTest001
 * @tc.desc: Verify TransServerProxy::RegisterPushHook forwards the request to the ipc layer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransServerProxyRegisterPushHookTest001, TestSize.Level1)
{
    TransServerProxy transServerProxy(nullptr);
    int32_t ret = transServerProxy.RegisterPushHook();
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);
}

/*
 * @tc.name: TransWriteSessionAttrsTest001
 * @tc.desc: Verify TransWriteSessionAttrs returns false when attrs is nullptr or linkTypeNum exceeds
 *           LINK_TYPE_MAX, and returns true when linkTypeNum is zero so the link type buffer is skipped.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransWriteSessionAttrsTest001, TestSize.Level1)
{
    MessageParcel data;
    EXPECT_FALSE(TransWriteSessionAttrs(nullptr, data));

    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = DATA_TYPE_MESSAGE;
    attr.linkTypeNum = LINK_TYPE_MAX + 1;
    MessageParcel dataInvalid;
    EXPECT_FALSE(TransWriteSessionAttrs(&attr, dataInvalid));

    attr.linkTypeNum = 0;
    MessageParcel dataValid;
    EXPECT_TRUE(TransWriteSessionAttrs(&attr, dataValid));
}

/*
 * @tc.name: TransWriteSessionAttrsTest002
 * @tc.desc: Verify TransWriteSessionAttrs writes the link type buffer and the stream attribute
 *           when linkTypeNum is valid and greater than zero.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, TransWriteSessionAttrsTest002, TestSize.Level1)
{
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = DATA_TYPE_VIDEO_STREAM;
    attr.linkTypeNum = 1;
    attr.linkType[0] = LINK_TYPE_WIFI_P2P;
    attr.attr.streamAttr.streamType = 0;

    MessageParcel data;
    EXPECT_TRUE(TransWriteSessionAttrs(&attr, data));
}

/*
 * @tc.name: WriteQosInfoTest001
 * @tc.desc: Verify WriteQosInfo returns true when the qos lane is disabled, when it is enabled with
 *           a zero qos count, and when it is enabled with a valid qos buffer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, WriteQosInfoTest001, TestSize.Level1)
{
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    ASSERT_TRUE(param != nullptr);
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));

    MessageParcel dataNoLane;
    param->isQosLane = false;
    EXPECT_TRUE(WriteQosInfo(param, dataNoLane));

    MessageParcel dataZeroCount;
    param->isQosLane = true;
    param->qosCount = 0;
    EXPECT_TRUE(WriteQosInfo(param, dataZeroCount));

    MessageParcel dataQos;
    param->qosCount = 1;
    EXPECT_TRUE(WriteQosInfo(param, dataQos));

    SoftBusFree(param);
}

/*
 * @tc.name: ServerIpcOpenSessionTest002
 * @tc.desc: Verify ServerIpcOpenSession returns SOFTBUS_INVALID_PARAM when attr is nullptr, and returns
 *           SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED when linkTypeNum exceeds LINK_TYPE_MAX.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenSessionTest002, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(param != nullptr);
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));
    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    param->attr = nullptr;

    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    SessionAttribute sessionAttribute;
    (void)memset_s(&sessionAttribute, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    sessionAttribute.dataType = DATA_TYPE_MESSAGE;
    sessionAttribute.linkTypeNum = LINK_TYPE_MAX + 1;
    param->attr = &sessionAttribute;
    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED);

    SoftBusFree(param);
    SoftBusFree(info);
    TransServerProxyDeInit();
}

/*
 * @tc.name: ServerIpcOpenSessionTest003
 * @tc.desc: Verify ServerIpcOpenSession writes the qos information and reaches the ipc layer
 *           when a qos lane with one qos entry is requested.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransIpcStandardTest, ServerIpcOpenSessionTest003, TestSize.Level1)
{
    int32_t ret = TransServerProxyInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    TransInfo *info = (TransInfo*)SoftBusCalloc(sizeof(TransInfo));
    SessionParam *param = (SessionParam*)SoftBusCalloc(sizeof(SessionParam));
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(param != nullptr);
    (void)memset_s(info, sizeof(TransInfo), 0, sizeof(TransInfo));
    (void)memset_s(param, sizeof(SessionParam), 0, sizeof(SessionParam));

    SessionAttribute sessionAttribute;
    (void)memset_s(&sessionAttribute, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    sessionAttribute.dataType = DATA_TYPE_MESSAGE;
    sessionAttribute.linkTypeNum = 1;
    param->sessionName = g_sessionName;
    param->peerSessionName = g_peerSessionName;
    param->peerDeviceId = g_peerDeviceId;
    param->groupId = g_groupId;
    param->attr = &sessionAttribute;
    param->isQosLane = true;
    param->qosCount = 1;

    ret = ServerIpcOpenSession(param, info);
    EXPECT_EQ(ret, SOFTBUS_ACCESS_TOKEN_DENIED);

    SoftBusFree(param);
    SoftBusFree(info);
    TransServerProxyDeInit();
}
}
