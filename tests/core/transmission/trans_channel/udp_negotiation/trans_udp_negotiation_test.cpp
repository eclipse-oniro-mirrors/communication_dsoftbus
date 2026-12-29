/*
 * Copyright (c) 2022-2025 Huawei Device Co., Ltd.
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
#include <securec.h>

#include "auth_interface.h"
#include "bus_center_manager.h"
#include "disc_event_manager.h"
#include "lnn_lane_interface.h"
#include "message_handler.h"
#include "softbus_access_token_test.h"
#include "softbus_adapter_mem.h"
#include "softbus_feature_config.h"
#include "trans_session_service.h"
#include "trans_udp_channel_manager.h"
#include "trans_udp_negotiation.h"

/* 设备系统库 libsoftbus_adapter.z.so 为旧版本，未导出上游新符号
 * SoftBusUnRegisterPermissionScope（frame 层 SoftbusRemoveService 路径引用），
 * 这里定义同名空实现，使符号在二进制内部解析，避免真机动态重定位失败 */
extern "C" void SoftBusUnRegisterPermissionScope(int32_t pid, const char *pkgName, const char *permissionName)
{
    (void)pid;
    (void)pkgName;
    (void)permissionName;
}

using namespace testing::ext;

namespace OHOS {

#define TEST_CALLING_PID 3588
#define TEST_SOCKET_PORT 60000
#define TEST_CHANNEL_ID  12345

#define INVALID_EVENT_ID (-1)
#define INVALID_PID (-1)

const char *g_pkgName = "dms";
const char *g_sessionName = "ohos.distributedschedule.dms.test";

class TransUdpNegotiationTest : public testing::Test {
public:
    TransUdpNegotiationTest()
    {}
    ~TransUdpNegotiationTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransUdpNegotiationTest::SetUpTestCase(void)
{
    SoftbusConfigInit();
    LooperInit();
    ConnServerInit();
    AuthInit();
    BusCenterServerInit();
    TransServerInit();
    DiscEventManagerInit();
    SetAccessTokenPermission("dsoftbusTransTest");
}

void TransUdpNegotiationTest::TearDownTestCase(void)
{
    LooperDeinit();
    ConnServerDeinit();
    /* AuthDeinit 会经 UnregTrustDataChangeListener 进入 deviceauth SDK 的 IPC 注销流程，
     * UT 环境无 deviceauth 服务，SDK 内部空指针调用崩溃；进程随即退出，无需清理 */
    TransServerDeinit();
    DiscEventManagerDeinit();
}

/*
 * @tc.name: TransUdpNegotiationTest01
 * @tc.desc: test TransUdpNegotiation
 *           Transmission open channel with invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest01, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    int32_t channelId = 0;
    int32_t ret = TransOpenUdpChannel(nullptr, connOpt, &channelId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransOpenUdpChannel(appInfo, nullptr, &channelId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransOpenUdpChannel(appInfo, connOpt, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}
/*
 * @tc.name: TransUdpNegotiationTest02
 * @tc.desc: test TransUdpNegotiation
 *           Transmission open channel with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest02, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    connOpt->type = CONNECT_TYPE_MAX;
    int32_t channelId = 0;
    int32_t ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest03
 * @tc.desc: test TransUdpNegotiation
 *           Transmission open channel with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest03, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    appInfo->myData.channelId = TEST_CHANNEL_ID;
    appInfo->linkType = LANE_BLE;
    strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), g_sessionName);
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    connOpt->type = CONNECT_TYPE_MAX;
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    int32_t channelId = 0;
    ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest04
 * @tc.desc: test TransUdpNegotiation
 *           Transmission open channel with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest04, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    appInfo->myData.channelId = TEST_CHANNEL_ID;
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    connOpt->type = CONNECT_TCP;
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    int32_t channelId = 0;
    int32_t ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest05
 * @tc.desc: test TransUdpNegotiation
 *           Transmission close channel with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest05, TestSize.Level1)
{
    int32_t ret = TransCloseUdpChannel(TEST_CHANNEL_ID);
    EXPECT_NE(ret, SOFTBUS_OK);
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransCloseUdpChannel(TEST_CHANNEL_ID);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_UDP_CHANNEL_NOT_FOUND);
}

/*
 * @tc.name: TransUdpNegotiationTest06
 * @tc.desc: test TransUdpNegotiation
 *           Transmission notify udp channel closed with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest06, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.pkgName, sizeof(appInfo->myData.pkgName), g_pkgName);
    EXPECT_EQ(res, EOK);
    appInfo->myData.pid = INVALID_PID;
    appInfo->myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = NotifyUdpChannelClosed(appInfo, MESSAGE_TYPE_NOMAL);
    EXPECT_EQ(ret, SOFTBUS_IPC_ERR);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest07
 * @tc.desc: test TransUdpNegotiation
 *           Transmission notify udp channel open failed with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest07, TestSize.Level1)
{
    AppInfo* appInfo = nullptr;
    int32_t ret = NotifyUdpChannelOpenFailed(appInfo, SOFTBUS_TRANS_INVALID_SESSION_NAME);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                       g_sessionName);
    EXPECT_EQ(res, EOK);
    ret = NotifyUdpChannelOpenFailed(appInfo, SOFTBUS_TRANS_INVALID_SESSION_NAME);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest08
 * @tc.desc: test TransUdpNegotiation
 *           Transmission notify udp channel open failed with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest08, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                   g_sessionName);
    EXPECT_EQ(res, EOK);
    appInfo->myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = NotifyUdpChannelOpenFailed(appInfo, SOFTBUS_MEM_ERR);
    EXPECT_EQ(ret, SOFTBUS_OK);
    RemoveSessionServer(g_pkgName, g_sessionName);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest09
 * @tc.desc: test TransUdpNegotiation
 *           Transmission notify udp qos event with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest09, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                       g_sessionName);
    EXPECT_EQ(res, EOK);
    int32_t ret = NotifyUdpQosEvent(appInfo, INVALID_EVENT_ID, 0, nullptr);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest10
 * @tc.desc: test TransUdpNegotiation
 *           Transmission notify udp qos event with wrong parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest10, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                   g_sessionName);
    EXPECT_EQ(res, EOK);
    int32_t ret = NotifyUdpQosEvent(appInfo, INVALID_EVENT_ID, 0, nullptr);
    EXPECT_NE(ret, SOFTBUS_OK);
    RemoveSessionServer(g_pkgName, g_sessionName);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest11
 * @tc.desc: test TransUdpNegotiation
 *           Transmission release udp channel id
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest11, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest12
 * @tc.desc: test TransUdpNegotiation
 *           Transmission udp death callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest12, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t res = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName),
                       g_pkgName);
    newChannel->info.myData.pid = INVALID_PID;
    EXPECT_EQ(res, EOK);
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransUdpDeathCallback(g_pkgName, INVALID_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransUdpChannelMgrInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult001
 * @tc.desc: test TransDealUdpCheckCollabResult
 *           Check collab result, invalid channelId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult001, TestSize.Level1)
{
    int32_t checkResult = SOFTBUS_OK;
    int32_t ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, checkResult, TEST_CALLING_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHECK_PID_ERROR);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult002
 * @tc.desc: test TransDealUdpCheckCollabResult
 *           Check collab result, check result is ok
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult002, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t res = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName),
                       g_pkgName);
    newChannel->info.myData.pid = INVALID_PID;
    EXPECT_EQ(res, EOK);
    int32_t checkResult = SOFTBUS_OK;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, checkResult, TEST_CALLING_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHECK_PID_ERROR);

    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult003
 * @tc.desc: test TransDealUdpCheckCollabResult
 *           Check collab result, check result is err
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult003, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName), g_pkgName);
    newChannel->info.myData.pid = INVALID_PID;
    EXPECT_EQ(ret, EOK);
    int32_t checkResult = SOFTBUS_COND_INIT_FAILED;
    ret = TransAddUdpChannel(newChannel);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, checkResult, TEST_CALLING_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHECK_PID_ERROR);

    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest13
 * @tc.desc: test TransUdpNegotiation
 *           Transmission open channel with usb.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest13, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->myData.channelId = TEST_CHANNEL_ID;
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    if (connOpt == nullptr) {
        SoftBusFree(appInfo);
        ASSERT_TRUE(connOpt != nullptr);
    }
    connOpt->type = CONNECT_TCP;
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    connOpt->socketOption.moduleId = DIRECT_CHANNEL_SERVER_USB;
    connOpt->socketOption.protocol = LNN_PROTOCOL_USB;
    int32_t channelId = 0;
    int32_t ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest14
 * @tc.desc: test TransOpenUdpChannel with CONNECT_P2P type
 *           covers CONNECT_P2P branch of PrepareAppInfoForUdpOpen and open auth conn fail path
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest14, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    connOpt->type = CONNECT_P2P;
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    int32_t channelId = 0;
    int32_t ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest15
 * @tc.desc: test TransOpenUdpChannel with CONNECT_P2P_REUSE and CONNECT_HML type
 *           covers CONNECT_P2P_REUSE/CONNECT_HML branches of PrepareAppInfoForUdpOpen
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest15, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    ConnectOption *connOpt = (ConnectOption *)SoftBusCalloc(sizeof(ConnectOption));
    EXPECT_TRUE(connOpt != nullptr);
    connOpt->socketOption.port = TEST_SOCKET_PORT;
    int32_t channelId = 0;
    connOpt->type = CONNECT_P2P_REUSE;
    int32_t ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    connOpt->type = CONNECT_HML;
    ret = TransOpenUdpChannel(appInfo, connOpt, &channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransUdpNegotiationTest16
 * @tc.desc: test ReleaseUdpChannelId with invalid channel id
 *           covers id >= MAX_UDP_CHANNEL_ID_COUNT branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest16, TestSize.Level1)
{
    ReleaseUdpChannelId(INVALID_PID);
    ReleaseUdpChannelId(MAX_UDP_CHANNEL_ID_COUNT);
    ReleaseUdpChannelId(0);
    EXPECT_TRUE(true);
}

/*
 * @tc.name: TransUdpNegotiationTest17
 * @tc.desc: test NotifyUdpChannelClosed with null parameter
 *           covers info == NULL branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest17, TestSize.Level1)
{
    int32_t ret = NotifyUdpChannelClosed(nullptr, MESSAGE_TYPE_NOMAL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransUdpNegotiationTest18
 * @tc.desc: test NotifyUdpChannelOpenFailed as client with invalid osType
 *           covers isClient branch and osType < 0 branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest18, TestSize.Level1)
{
    AppInfo* appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(appInfo != nullptr);
    int32_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), g_sessionName);
    EXPECT_EQ(res, EOK);
    appInfo->isClient = true;
    appInfo->osType = INVALID_PID;
    int32_t ret = NotifyUdpChannelOpenFailed(appInfo, SOFTBUS_TRANS_INVALID_SESSION_NAME);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransUdpNegotiationTest19
 * @tc.desc: test NotifyWifiByAddScenario with different stream types
 *           covers streamType == COMMON_AUDIO_STREAM/COMMON_VIDEO_STREAM branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest19, TestSize.Level1)
{
    NotifyWifiByAddScenario(COMMON_AUDIO_STREAM, TEST_CALLING_PID);
    NotifyWifiByAddScenario(COMMON_VIDEO_STREAM, TEST_CALLING_PID);
    NotifyWifiByAddScenario(RAW_STREAM, TEST_CALLING_PID);
    EXPECT_TRUE(true);
}

/*
 * @tc.name: TransUdpNegotiationTest20
 * @tc.desc: test NotifyWifiByDelScenario with different stream types
 *           covers streamType == COMMON_AUDIO_STREAM/COMMON_VIDEO_STREAM branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest20, TestSize.Level1)
{
    NotifyWifiByDelScenario(COMMON_AUDIO_STREAM, TEST_CALLING_PID);
    NotifyWifiByDelScenario(COMMON_VIDEO_STREAM, TEST_CALLING_PID);
    NotifyWifiByDelScenario(RAW_STREAM, TEST_CALLING_PID);
    EXPECT_TRUE(true);
}

/*
 * @tc.name: TransUdpNegotiationTest21
 * @tc.desc: test TransUdpChannelInit with null callback
 *           covers callback == NULL branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest21, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransUdpNegotiationTest22
 * @tc.desc: test TransUdpDeathCallback with null pkgName and no matched channel
 *           covers pkgName == NULL branch and list traversal without match
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest22, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t res = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName), g_pkgName);
    EXPECT_EQ(res, EOK);
    newChannel->info.myData.pid = TEST_CALLING_PID;
    /* 清理前序用例可能残留的同 id 通道，避免 ADD 返回 ALREADY_EXIST */
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransUdpDeathCallback(nullptr, TEST_CALLING_PID);
    TransUdpDeathCallback("com.test.notexist", TEST_CALLING_PID);
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    ret = TransGetUdpChannelById(TEST_CHANNEL_ID, &channel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest23
 * @tc.desc: test TransDealUdpChannelOpenResult with channel not found
 *           covers TransGetUdpChannelById failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest23, TestSize.Level1)
{
    int32_t ret = TransDealUdpChannelOpenResult(TEST_CHANNEL_ID, SOFTBUS_OK, TEST_SOCKET_PORT, nullptr, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransUdpNegotiationTest24
 * @tc.desc: test TransDealUdpChannelOpenResult with mismatched calling pid
 *           covers callingPid != 0 && pid != callingPid branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest24, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID + 1;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpChannelOpenResult(TEST_CHANNEL_ID, SOFTBUS_OK, TEST_SOCKET_PORT, nullptr, TEST_CALLING_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHECK_PID_ERROR);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest25
 * @tc.desc: test TransDealUdpChannelOpenResult with open failed result
 *           covers openResult != SOFTBUS_OK branch and abnormal process with TYPE_UDP_CHANNEL_OPEN
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest25, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    newChannel->info.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpChannelOpenResult(TEST_CHANNEL_ID, SOFTBUS_ERR, TEST_SOCKET_PORT, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest26
 * @tc.desc: test TransDealUdpChannelOpenResult with open success result
 *           covers TransProcessAsyncOpenUdpChannelSuccess path, send reply failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest26, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    newChannel->info.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpChannelOpenResult(TEST_CHANNEL_ID, SOFTBUS_OK, TEST_SOCKET_PORT, nullptr, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest27
 * @tc.desc: test TransCloseUdpChannel with audio stream channel
 *           covers NotifyWifiByDelScenario and TYPE_UDP_CHANNEL_CLOSE abnormal process branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest27, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    newChannel->info.streamType = COMMON_AUDIO_STREAM;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransCloseUdpChannel(TEST_CHANNEL_ID);
    EXPECT_NE(ret, SOFTBUS_OK);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: SendReplyErrInfoTest001
 * @tc.desc: test SendReplyErrInfo with invalid auth handle
 *           covers pack reply err info and AuthPostTransData failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, SendReplyErrInfoTest001, TestSize.Level1)
{
    AuthHandle authHandle = { 0, 0 };
    char errDesc[] = "open udp channel failed";
    int32_t ret = SendReplyErrInfo(SOFTBUS_ERR, errDesc, authHandle, 1);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult004
 * @tc.desc: test TransDealUdpCheckCollabResult with zero calling pid and channel not found
 *           covers callingPid == 0 bypass and get channel failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult004, TestSize.Level1)
{
    int32_t ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, SOFTBUS_OK, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult005
 * @tc.desc: test TransDealUdpCheckCollabResult with check failed result
 *           covers checkResult != SOFTBUS_OK error exit branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult005, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, SOFTBUS_ERR, 0);
    EXPECT_EQ(ret, SOFTBUS_ERR);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult006
 * @tc.desc: test TransDealUdpCheckCollabResult with check success and notify opened failed
 *           covers NotifyUdpChannelOpened get network id by uuid failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult006, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, SOFTBUS_OK, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransDealUdpCheckCollabResult007
 * @tc.desc: test TransDealUdpCheckCollabResult with other os type channel
 *           covers NotifyUdpChannelOpened strcpy deviceId for networkId branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransDealUdpCheckCollabResult007, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    newChannel->info.myData.pid = TEST_CALLING_PID;
    newChannel->info.osType = OTHER_OS_TYPE;
    int32_t res = strcpy_s(newChannel->info.peerData.deviceId, sizeof(newChannel->info.peerData.deviceId),
        "testPeerDeviceId");
    EXPECT_EQ(res, EOK);
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDealUdpCheckCollabResult(TEST_CHANNEL_ID, SOFTBUS_OK, 0);
    EXPECT_NE(ret, SOFTBUS_OK);
    (void)TransDelUdpChannel(TEST_CHANNEL_ID);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest28
 * @tc.desc: test NotifyUdpChannelOpenFailed with server side info
 *           covers isClient == false server event branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest28, TestSize.Level1)
{
    AppInfo *info = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(info != nullptr);
    info->isClient = false;
    info->osType = 1;
    int32_t res = strcpy_s(info->myData.pkgName, sizeof(info->myData.pkgName), g_pkgName);
    EXPECT_EQ(res, EOK);
    info->myData.pid = TEST_CALLING_PID;
    int32_t ret = NotifyUdpChannelOpenFailed(info, SOFTBUS_ERR);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(info);
}

/*
 * @tc.name: TransUdpNegotiationTest29
 * @tc.desc: test NotifyUdpQosEvent with unknown session name
 *           covers GetPkgNameBySessionName failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest29, TestSize.Level1)
{
    AppInfo *info = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(info != nullptr);
    int32_t ret = NotifyUdpQosEvent(info, 0, 0, nullptr);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(info);
}

/*
 * @tc.name: TransUdpNegotiationTest30
 * @tc.desc: test TransUdpDeathCallback with matched pkgName and pid
 *           covers matched node close-opt-type and destroy list process branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest30, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t res = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName), g_pkgName);
    EXPECT_EQ(res, EOK);
    newChannel->info.myData.pid = TEST_CALLING_PID;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransUdpDeathCallback(g_pkgName, TEST_CALLING_PID);
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    ret = TransGetUdpChannelById(TEST_CHANNEL_ID, &channel);
    /* 设备上死亡回调会同步移除匹配通道，此时已查不到该通道 */
    EXPECT_EQ(ret, SOFTBUS_TRANS_UDP_CHANNEL_NOT_FOUND);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}

/*
 * @tc.name: TransUdpNegotiationTest31
 * @tc.desc: test TransCloseUdpChannel with channel not found
 *           covers TransSetUdpChannelOptType failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest31, TestSize.Level1)
{
    int32_t ret = TransCloseUdpChannel(TEST_CHANNEL_ID);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransUdpNegotiationTest32
 * @tc.desc: test NotifyUdpChannelClosed with valid info
 *           covers g_channelCb OnChannelClosed callback path
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest32, TestSize.Level1)
{
    AppInfo *info = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    EXPECT_TRUE(info != nullptr);
    int32_t res = strcpy_s(info->myData.pkgName, sizeof(info->myData.pkgName), "com.test.notexist");
    EXPECT_EQ(res, EOK);
    info->myData.pid = TEST_CALLING_PID;
    info->myData.channelId = TEST_CHANNEL_ID;
    int32_t ret = NotifyUdpChannelClosed(info, 0);
    EXPECT_NE(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(info);
}

/*
 * @tc.name: TransUdpNegotiationTest33
 * @tc.desc: test TransUdpDeathCallback with matched pkgName but unmatched pid
 *           covers pid mismatched skip branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpNegotiationTest, TransUdpNegotiationTest33, TestSize.Level1)
{
    UdpChannelInfo *newChannel = (UdpChannelInfo *)SoftBusCalloc(sizeof(UdpChannelInfo));
    EXPECT_TRUE(newChannel != nullptr);
    newChannel->seq = 1;
    newChannel->info.myData.channelId = TEST_CHANNEL_ID;
    int32_t res = strcpy_s(newChannel->info.myData.pkgName, sizeof(newChannel->info.myData.pkgName), g_pkgName);
    EXPECT_EQ(res, EOK);
    newChannel->info.myData.pid = TEST_CALLING_PID + 1;
    int32_t ret = TransAddUdpChannel(newChannel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransUdpDeathCallback(g_pkgName, TEST_CALLING_PID);
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    ret = TransGetUdpChannelById(TEST_CHANNEL_ID, &channel);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_NE(channel.info.udpChannelOptType, TYPE_UDP_CHANNEL_CLOSE);
    ret = TransDelUdpChannel(TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ReleaseUdpChannelId(TEST_CHANNEL_ID);
}
}
