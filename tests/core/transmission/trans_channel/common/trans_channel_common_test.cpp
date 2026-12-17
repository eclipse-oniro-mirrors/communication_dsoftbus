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
#include <functional>
#include <gtest/gtest.h>

#include "lnn_lane_interface_struct.h"
#include "softbus_error_code.h"
#include "trans_channel_common.h"
#include "trans_channel_common_mock.h"
#include "wifi_direct_manager.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
namespace {
std::function<int32_t(int, int)> g_setEdcaParamHook;
std::function<struct WifiDirectManager *()> g_getMgrHook;

int32_t MockSetEdcaParam(int scene, int level)
{
    if (g_setEdcaParamHook) {
        return g_setEdcaParamHook(scene, level);
    }
    return SOFTBUS_OK;
}

struct WifiDirectManager g_wifiDirectManager = {
    .setEdcaParam = MockSetEdcaParam,
};

struct WifiDirectManager g_nullEdcaMgr = {};
} // namespace

extern "C" struct WifiDirectManager *GetWifiDirectManager(void)
{
    if (g_getMgrHook) {
        return g_getMgrHook();
    }
    return &g_wifiDirectManager;
}

namespace {
constexpr int32_t TEST_WIFI_STATE_DEACTIVATING = 3;
constexpr int32_t TEST_WIFI_STATE_SEMIACTIVATING = 4;
constexpr int32_t TEST_WIFI_STATE_SEMIACTIVE = 5;
constexpr uint32_t TEST_CAP_BIT_BLE = (1U << 0);
constexpr uint32_t TEST_CAP_BIT_WIFI = (1U << 2);
constexpr uint32_t TEST_CAP_BIT_WIFI_P2P = (1U << 3);
constexpr uint32_t TEST_CAP_BIT_WIFI_24G = (1U << 4);
constexpr uint32_t TEST_CAP_BIT_WIFI_5G = (1U << 5);

std::function<int32_t(void)> g_wifiStateHook;
std::function<int32_t(uint32_t *)> g_localNumInfoHook;
std::function<int32_t(const char *, uint32_t *)> g_remoteNumInfoHook;
std::function<int32_t(char *, uint32_t)> g_localStrInfoHook;
std::function<bool(int32_t)> g_checkHtpPermissionHook;
std::function<int32_t(const char *, uint64_t *)> g_getTokenIdHook;
std::function<int32_t(const char *, char *, int32_t)> g_getLocalIpHook;
std::function<int32_t(const char *, char *, size_t, char *, size_t)> g_getMacHook;

int32_t MockGetLocalIpByRemoteIp(const char *remoteIp, char *localIp, int32_t localIpSize)
{
    if (g_getLocalIpHook) {
        return g_getLocalIpHook(remoteIp, localIp, localIpSize);
    }
    return SOFTBUS_NOT_FIND;
}

int32_t MockGetLocalAndRemoteMacByRemoteIp(
    const char *remoteIp, char *localMac, size_t localMacSize, char *remoteMac, size_t remoteMacSize)
{
    if (g_getMacHook) {
        return g_getMacHook(remoteIp, localMac, localMacSize, remoteMac, remoteMacSize);
    }
    return SOFTBUS_NOT_FIND;
}

struct WifiDirectManager g_ipMgr = {
    .getLocalIpByRemoteIp = MockGetLocalIpByRemoteIp,
};

struct WifiDirectManager g_macMgr = {
    .getLocalAndRemoteMacByRemoteIp = MockGetLocalAndRemoteMacByRemoteIp,
};
} // namespace

extern "C" int32_t SoftBusGetWifiState(void)
{
    if (g_wifiStateHook) {
        return g_wifiStateHook();
    }
    return TEST_WIFI_STATE_DEACTIVATING;
}

extern "C" int32_t LnnGetLocalNumU32Info(InfoKey, uint32_t *info)
{
    if (g_localNumInfoHook) {
        return g_localNumInfoHook(info);
    }
    return SOFTBUS_NO_INIT;
}

extern "C" int32_t LnnGetRemoteNumU32Info(const char *networkId, InfoKey, uint32_t *info)
{
    if (g_remoteNumInfoHook) {
        return g_remoteNumInfoHook(networkId, info);
    }
    return SOFTBUS_NO_INIT;
}

extern "C" int32_t LnnGetLocalStrInfo(InfoKey, char *info, uint32_t len)
{
    if (g_localStrInfoHook) {
        return g_localStrInfoHook(info, len);
    }
    return SOFTBUS_NO_INIT;
}

extern "C" bool CheckHtpPermissionPacked(int32_t uid)
{
    if (g_checkHtpPermissionHook) {
        return g_checkHtpPermissionHook(uid);
    }
    return false;
}

extern "C" int32_t TransGetTokenIdBySessionName(const char *sessionName, uint64_t *tokenId)
{
    if (g_getTokenIdHook) {
        return g_getTokenIdHook(sessionName, tokenId);
    }
    return SOFTBUS_NO_INIT;
}

class TransChannelCommonTest : public testing::Test {
public:
    TransChannelCommonTest()
    {
    }
    ~TransChannelCommonTest()
    {
    }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {
        g_setEdcaParamHook = nullptr;
        g_getMgrHook = nullptr;
        g_wifiStateHook = nullptr;
        g_localNumInfoHook = nullptr;
        g_remoteNumInfoHook = nullptr;
        g_localStrInfoHook = nullptr;
        g_checkHtpPermissionHook = nullptr;
        g_getTokenIdHook = nullptr;
        g_getLocalIpHook = nullptr;
        g_getMacHook = nullptr;
    }
    void TearDown() override
    {
        g_setEdcaParamHook = nullptr;
        g_getMgrHook = nullptr;
        g_wifiStateHook = nullptr;
        g_localNumInfoHook = nullptr;
        g_remoteNumInfoHook = nullptr;
        g_localStrInfoHook = nullptr;
        g_checkHtpPermissionHook = nullptr;
        g_getTokenIdHook = nullptr;
        g_getLocalIpHook = nullptr;
        g_getMacHook = nullptr;
    }
};

void TransChannelCommonTest::SetUpTestCase(void)
{
}

void TransChannelCommonTest::TearDownTestCase(void)
{
}

/*
 * @tc.name: TransSetWakeUpInfoTest001
 * @tc.desc: TransSetWakeUpInfo with TCP_DIRECT channel passes through TransTdcSetWakeUpInfo return value.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetWakeUpInfoTest001, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 0;
    bool needFastWakeUp = true;
    EXPECT_CALL(mock, TransTdcSetWakeUpInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransSetWakeUpInfo(CHANNEL_TYPE_TCP_DIRECT, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(mock, TransTdcSetWakeUpInfo).WillOnce(Return(SOFTBUS_ERR));
    ret = TransSetWakeUpInfo(CHANNEL_TYPE_TCP_DIRECT, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransSetWakeUpInfoTest002
 * @tc.desc: TransSetWakeUpInfo with UDP channel passes through TransUdpSetWakeUpInfo return value.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetWakeUpInfoTest002, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 0;
    bool needFastWakeUp = true;
    EXPECT_CALL(mock, TransUdpSetWakeUpInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransSetWakeUpInfo(CHANNEL_TYPE_UDP, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(mock, TransUdpSetWakeUpInfo).WillOnce(Return(SOFTBUS_ERR));
    ret = TransSetWakeUpInfo(CHANNEL_TYPE_UDP, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransSetWakeUpInfoTest003
 * @tc.desc: TransSetWakeUpInfo with unsupported channel type returns SOFTBUS_TRANS_FUNC_NOT_SUPPORT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetWakeUpInfoTest003, TestSize.Level1)
{
    int32_t channelId = 0;
    bool needFastWakeUp = true;
    int32_t ret = TransSetWakeUpInfo(CHANNEL_TYPE_UNDEFINED, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_TRANS_FUNC_NOT_SUPPORT, ret);
    ret = TransSetWakeUpInfo(CHANNEL_TYPE_PROXY, channelId, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_TRANS_FUNC_NOT_SUPPORT, ret);
}

/*
 * @tc.name: TransGetWakeUpInfoTest001
 * @tc.desc: TransGetWakeUpInfo with TCP_DIRECT channel passes through TransTdcGetWakeUpInfo return value.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetWakeUpInfoTest001, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 0;
    char *uuid = nullptr;
    int32_t uuidLen = 0;
    bool *needFastWakeUp = nullptr;
    EXPECT_CALL(mock, TransTdcGetWakeUpInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransGetWakeUpInfo(CHANNEL_TYPE_TCP_DIRECT, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(mock, TransTdcGetWakeUpInfo).WillOnce(Return(SOFTBUS_ERR));
    ret = TransGetWakeUpInfo(CHANNEL_TYPE_TCP_DIRECT, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransGetWakeUpInfoTest002
 * @tc.desc: TransGetWakeUpInfo with UDP channel passes through TransUdpGetWakeUpInfo return value.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetWakeUpInfoTest002, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 0;
    char *uuid = nullptr;
    int32_t uuidLen = 0;
    bool *needFastWakeUp = nullptr;
    EXPECT_CALL(mock, TransUdpGetWakeUpInfo).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransGetWakeUpInfo(CHANNEL_TYPE_UDP, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(mock, TransUdpGetWakeUpInfo).WillOnce(Return(SOFTBUS_ERR));
    ret = TransGetWakeUpInfo(CHANNEL_TYPE_UDP, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransGetWakeUpInfoTest003
 * @tc.desc: TransGetWakeUpInfo with unsupported channel type returns SOFTBUS_TRANS_FUNC_NOT_SUPPORT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetWakeUpInfoTest003, TestSize.Level1)
{
    int32_t channelId = 0;
    char *uuid = nullptr;
    int32_t uuidLen = 0;
    bool *needFastWakeUp = nullptr;
    int32_t ret = TransGetWakeUpInfo(CHANNEL_TYPE_UNDEFINED, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_TRANS_FUNC_NOT_SUPPORT, ret);
    ret = TransGetWakeUpInfo(CHANNEL_TYPE_PROXY, channelId, uuid, uuidLen, needFastWakeUp);
    EXPECT_EQ(SOFTBUS_TRANS_FUNC_NOT_SUPPORT, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest001
 * @tc.desc: invalid scene/level or unsupported channelType returns SOFTBUS_INVALID_PARAM /
 *           SOFTBUS_TRANS_INVALID_CHANNEL_TYPE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT, -1, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT, EDCA_SCENE_BUTT, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT, EDCA_SCENE_DATA_CLONE, -1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT, EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_BUTT);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_PROXY, EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest002
 * @tc.desc: TCP_DIRECT channel not found returns SOFTBUS_NOT_FIND.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest002, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 100;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_HML;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_ERR)));
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest003
 * @tc.desc: UDP channel not found returns SOFTBUS_NOT_FIND.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest003, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 100;
    EXPECT_CALL(mock, TransGetUdpChannelById(_, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_UDP,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest004
 * @tc.desc: TCP_DIRECT non-HML linkType returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest004, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 1;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_WLAN_5G;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_OK)));
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest005
 * @tc.desc: TCP_DIRECT already DISABLE and level=DISABLE returns SOFTBUS_OK (idempotent), no update/driver calls.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest005, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 1;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_HML;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransTdcUpdateEdcaParam(_, _)).Times(0);
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_DISABLE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest006
 * @tc.desc: TCP_DIRECT HML link, enable EDCA succeeds; TransUdpUpdateEdcaParam not called.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest006, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 1;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_HML;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransTdcUpdateEdcaParam(_, _)).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, TransUdpUpdateEdcaParam(_, _)).Times(0);
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_OK; };
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest007
 * @tc.desc: UDP HML link, enable EDCA succeeds; TransTdcUpdateEdcaParam not called.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest007, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 2;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(channel), 0, sizeof(channel));
    channel.info.linkType = LANE_HML;
    channel.info.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    channel.info.edcaParam.level = EDCA_LEVEL_DISABLE;
    EXPECT_CALL(mock, TransGetUdpChannelById(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransUdpUpdateEdcaParam(_, _)).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, TransTdcUpdateEdcaParam(_, _)).Times(0);
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_OK; };
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_UDP,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_FULL);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest008
 * @tc.desc: TCP_DIRECT HML link, TransTdcUpdateEdcaParam fails; returns the error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest008, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 1;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_HML;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransTdcUpdateEdcaParam(_, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest009
 * @tc.desc: TCP_DIRECT HML link, driver setEdcaParam fails; returns the error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest009, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 1;
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    int32_t linkType = LANE_HML;
    EXPECT_CALL(mock, TransTdcGetChannelEdcaInfo(_, _, _))
        .WillOnce(DoAll(SetArgPointee<1>(edca), SetArgPointee<2>(linkType), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransTdcUpdateEdcaParam(_, _))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_OK));
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_ERR; };
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_TCP_DIRECT,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest010
 * @tc.desc: UDP HML link, current level non-DISABLE, disable EDCA succeeds.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest010, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 3;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(channel), 0, sizeof(channel));
    channel.info.linkType = LANE_HML;
    channel.info.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    channel.info.edcaParam.level = EDCA_LEVEL_FULL;
    EXPECT_CALL(mock, TransGetUdpChannelById(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, TransUdpUpdateEdcaParam(_, _)).WillOnce(Return(SOFTBUS_OK));
    g_setEdcaParamHook = [](int scene, int level) {
        EXPECT_EQ(EDCA_LEVEL_DISABLE, level);
        return SOFTBUS_OK;
    };
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_UDP,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_DISABLE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransSetEdcaParamForChannelTest011
 * @tc.desc: UDP non-HML link returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransSetEdcaParamForChannelTest011, TestSize.Level1)
{
    TransChannelCommonMock mock;
    int32_t channelId = 4;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(channel), 0, sizeof(channel));
    channel.info.linkType = LANE_P2P;
    channel.info.edcaParam.level = EDCA_LEVEL_DISABLE;
    EXPECT_CALL(mock, TransGetUdpChannelById(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    int32_t ret = TransSetEdcaParamForChannel(channelId, CHANNEL_TYPE_UDP,
        EDCA_SCENE_DATA_CLONE, EDCA_LEVEL_SEMI);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransCancelEdcaParamTest002
 * @tc.desc: level == EDCA_LEVEL_DISABLE returns immediately.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransCancelEdcaParamTest002, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_DISABLE };
    TransCancelEdcaParam(&edca, LANE_HML);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, edca.level);
}

/*
 * @tc.name: TransCancelEdcaParamTest003
 * @tc.desc: linkType != LANE_HML returns immediately.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransCancelEdcaParamTest003, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_FULL };
    TransCancelEdcaParam(&edca, LANE_WLAN_5G);
    EXPECT_EQ(EDCA_LEVEL_FULL, edca.level);
}

/*
 * @tc.name: TransCancelEdcaParamTest004
 * @tc.desc: valid params with available manager calls setEdcaParam(DISABLE) and resets level.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransCancelEdcaParamTest004, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_FULL };
    g_setEdcaParamHook = [](int scene, int level) {
        EXPECT_EQ(EDCA_LEVEL_DISABLE, level);
        return SOFTBUS_OK;
    };
    TransCancelEdcaParam(&edca, LANE_HML);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, edca.level);
}

/*
 * @tc.name: TransCancelEdcaParamTest005
 * @tc.desc: valid params with mgr == NULL skips setEdcaParam, still resets level.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransCancelEdcaParamTest005, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    g_getMgrHook = []() -> struct WifiDirectManager * { return nullptr; };
    TransCancelEdcaParam(&edca, LANE_HML);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, edca.level);
}

/*
 * @tc.name: TransCancelEdcaParamTest006
 * @tc.desc: valid params with mgr->setEdcaParam == NULL skips driver call, still resets level.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransCancelEdcaParamTest006, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_FULL };
    g_getMgrHook = []() -> struct WifiDirectManager * { return &g_nullEdcaMgr; };
    TransCancelEdcaParam(&edca, LANE_HML);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, edca.level);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest001
 * @tc.desc: UDP channel, linkType != HML skips EDCA, UDP opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest001, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_WLAN_5G;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest002
 * @tc.desc: UDP channel, HML link with level==DISABLE skips EDCA, UDP opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest002, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.level = EDCA_LEVEL_DISABLE;
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest003
 * @tc.desc: UDP HML link, driver OK, edcaSet=true, UDP opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest003, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_OK; };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest004
 * @tc.desc: UDP HML link, driver OK, edcaSet=true, UDP opens fails, cancel EDCA.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest004, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    bool cancelCalled = false;
    g_setEdcaParamHook = [&cancelCalled](int scene, int level) {
        if (level == EDCA_LEVEL_DISABLE) {
            cancelCalled = true;
        }
        return SOFTBUS_OK;
    };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_TRUE(cancelCalled);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest005
 * @tc.desc: UDP HML link, driver fails (mgr==NULL), edcaSet=false, UDP fails, skip cancel.
 *           Also covers TransApplyEdcaToDriver mgr==NULL branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest005, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    g_getMgrHook = []() -> struct WifiDirectManager * { return nullptr; };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, appInfo.edcaParam.level);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest006
 * @tc.desc: UDP HML link, driver fails (setEdcaParam==NULL), edcaSet=false, UDP fails, skip cancel.
 *           Also covers TransApplyEdcaToDriver setEdcaParam==NULL branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest006, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_FULL;
    g_getMgrHook = []() -> struct WifiDirectManager * { return &g_nullEdcaMgr; };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, appInfo.edcaParam.level);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest007
 * @tc.desc: TCP_DIRECT HML link, driver OK, edcaSet=true, TCP fails, cancel EDCA.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest007, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    bool cancelCalled = false;
    g_setEdcaParamHook = [&cancelCalled](int scene, int level) {
        if (level == EDCA_LEVEL_DISABLE) {
            cancelCalled = true;
        }
        return SOFTBUS_OK;
    };
    EXPECT_CALL(mock, TransOpenDirectChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_TCP_DIRECT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_TRUE(cancelCalled);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest008
 * @tc.desc: TCP_DIRECT HML link, driver fails, edcaSet=false, TCP fails, skip cancel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest008, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_FULL;
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_ERR; };
    EXPECT_CALL(mock, TransOpenDirectChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_TCP_DIRECT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(EDCA_LEVEL_DISABLE, appInfo.edcaParam.level);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest009
 * @tc.desc: PROXY HML link, driver OK, edcaSet=true, Proxy fails, returns directly (no EDCA cancel).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest009, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    bool cancelCalled = false;
    g_setEdcaParamHook = [&cancelCalled](int scene, int level) {
        if (level == EDCA_LEVEL_DISABLE) {
            cancelCalled = true;
        }
        return SOFTBUS_OK;
    };
    EXPECT_CALL(mock, TransProxyOpenProxyChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_PROXY, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_FALSE(cancelCalled);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest010
 * @tc.desc: PROXY HML link, driver OK, edcaSet=true, Proxy opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest010, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    g_setEdcaParamHook = [](int scene, int level) { return SOFTBUS_OK; };
    EXPECT_CALL(mock, TransProxyOpenProxyChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_PROXY, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest011
 * @tc.desc: UDP non-HML link, edcaSet=false, UDP fails, goto EXIT, skip cancel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest011, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_P2P;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest012
 * @tc.desc: TCP_DIRECT non-HML link, edcaSet=false, TCP fails, goto EXIT, skip cancel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest012, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_WLAN_2P4G;
    appInfo.edcaParam.level = EDCA_LEVEL_FULL;
    EXPECT_CALL(mock, TransOpenDirectChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_TCP_DIRECT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest013
 * @tc.desc: UDP HML link, driver OK on first call, mgr==NULL on EXIT cancel call.
 *           Covers EXIT_EDCA_CANCEL mgr==NULL branch with edcaSet=true.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest013, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    int mgrCallCount = 0;
    g_getMgrHook = [&]() -> struct WifiDirectManager * {
        mgrCallCount++;
        if (mgrCallCount == 1) {
            return &g_wifiDirectManager;
        }
        return nullptr;
    };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest014
 * @tc.desc: UDP HML link, driver OK on first call, setEdcaParam==NULL on EXIT cancel call.
 *           Covers EXIT_EDCA_CANCEL setEdcaParam==NULL branch with edcaSet=true.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest014, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_HML;
    appInfo.edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    appInfo.edcaParam.level = EDCA_LEVEL_SEMI;
    int mgrCallCount = 0;
    g_getMgrHook = [&]() -> struct WifiDirectManager * {
        mgrCallCount++;
        if (mgrCallCount == 1) {
            return &g_wifiDirectManager;
        }
        return &g_nullEdcaMgr;
    };
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest015
 * @tc.desc: NULL appInfo returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest015, TestSize.Level1)
{
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, NULL, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest016
 * @tc.desc: NULL connOpt returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest016, TestSize.Level1)
{
    AppInfo appInfo;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, NULL, &channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest017
 * @tc.desc: type==CHANNEL_TYPE_BUTT returns SOFTBUS_TRANS_INVALID_CHANNEL_TYPE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest017, TestSize.Level1)
{
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_BUTT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest018
 * @tc.desc: TCP_DIRECT non-HML link, TCP opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest018, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_WLAN_5G;
    appInfo.edcaParam.level = EDCA_LEVEL_DISABLE;
    EXPECT_CALL(mock, TransOpenDirectChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_TCP_DIRECT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransOpenChannelProcEdcaTest019
 * @tc.desc: UDP non-HML link, UDP opens OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransOpenChannelProcEdcaTest019, TestSize.Level1)
{
    TransChannelCommonMock mock;
    AppInfo appInfo;
    ConnectOption connOpt;
    int32_t channelId = 0;
    (void)memset_s(&appInfo, sizeof(appInfo), 0, sizeof(appInfo));
    (void)memset_s(&connOpt, sizeof(connOpt), 0, sizeof(connOpt));
    appInfo.linkType = LANE_WLAN_5G;
    appInfo.edcaParam.level = EDCA_LEVEL_DISABLE;
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: FillAppInfoTest001
 * @tc.desc: FillAppInfo returns directly when any parameter is NULL.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest001, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));

    FillAppInfo(nullptr, &param, &transInfo, &connInfo);
    FillAppInfo(&appInfo, nullptr, &transInfo, &connInfo);
    FillAppInfo(&appInfo, &param, nullptr, &connInfo);
    FillAppInfo(&appInfo, &param, &transInfo, nullptr);
    EXPECT_EQ(0, transInfo.channelType);
    EXPECT_EQ(0, appInfo.channelType);
}

/*
 * @tc.name: FillAppInfoTest002
 * @tc.desc: FillAppInfo fills CHANNEL_TYPE_BUTT without attr and CHANNEL_TYPE_PROXY for proxy link types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest002, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));

    connInfo.type = LANE_HML;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_BUTT, transInfo.channelType);
    EXPECT_EQ(CHANNEL_TYPE_BUTT, appInfo.channelType);

    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = TYPE_BYTES;
    param.attr = &attr;
    LaneLinkType proxyLinkTypes[] = {
        LANE_BR, LANE_BLE, LANE_BLE_DIRECT, LANE_COC, LANE_COC_DIRECT, LANE_SLE, LANE_SLE_DIRECT,
    };
    for (uint32_t i = 0; i < sizeof(proxyLinkTypes) / sizeof(proxyLinkTypes[0]); i++) {
        connInfo.type = proxyLinkTypes[i];
        transInfo.channelType = -1;
        appInfo.channelType = -1;
        FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
        EXPECT_EQ(CHANNEL_TYPE_PROXY, transInfo.channelType);
        EXPECT_EQ(CHANNEL_TYPE_PROXY, appInfo.channelType);
    }

    connInfo.type = LANE_HML;
    transInfo.channelType = -1;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_TCP_DIRECT, transInfo.channelType);
}

/*
 * @tc.name: FillAppInfoTest003
 * @tc.desc: FillAppInfo fills CHANNEL_TYPE_UDP for file and stream data types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest003, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    param.attr = &attr;
    connInfo.type = LANE_P2P;

    attr.dataType = TYPE_FILE;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_UDP, transInfo.channelType);

    attr.dataType = TYPE_STREAM;
    attr.attr.streamAttr.streamType = RAW_STREAM;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_UDP, transInfo.channelType);

    attr.attr.streamAttr.streamType = COMMON_VIDEO_STREAM;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_UDP, transInfo.channelType);

    attr.attr.streamAttr.streamType = COMMON_AUDIO_STREAM;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_UDP, transInfo.channelType);
}

/*
 * @tc.name: FillAppInfoTest004
 * @tc.desc: FillAppInfo fills TCP_DIRECT/BUTT channel type and copies flow info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest004, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    param.attr = &attr;
    connInfo.type = LANE_P2P;

    attr.dataType = TYPE_MESSAGE;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_TCP_DIRECT, transInfo.channelType);

    attr.dataType = TYPE_STREAM;
    attr.attr.streamAttr.streamType = -1;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_BUTT, transInfo.channelType);

    attr.dataType = -1;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(CHANNEL_TYPE_BUTT, transInfo.channelType);

    attr.dataType = TYPE_MESSAGE;
    param.flowInfo.flowSize = 12345;
    param.flowInfo.sessionType = (FlowSessionType)1;
    param.flowInfo.flowQosType = (FlowQosType)2;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_EQ(12345, appInfo.flowInfo.flowSize);
    EXPECT_EQ((FlowSessionType)1, appInfo.flowInfo.sessionType);
    EXPECT_EQ((FlowQosType)2, appInfo.flowInfo.flowQosType);
    EXPECT_EQ(LANE_P2P, appInfo.linkType);
}

/*
 * @tc.name: FillAppInfoTest005
 * @tc.desc: FillAppInfo copies local ip for LANE_P2P and LANE_HML link types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest005, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = TYPE_MESSAGE;
    param.attr = &attr;
    (void)strcpy_s(connInfo.connInfo.p2p.localIp, IP_LEN, "10.1.1.1");

    connInfo.type = LANE_P2P;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("10.1.1.1", appInfo.myData.addr);

    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    connInfo.type = LANE_HML;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("10.1.1.1", appInfo.myData.addr);
}

/*
 * @tc.name: FillAppInfoTest006
 * @tc.desc: FillAppInfo gets local ip by remote ip for LANE_P2P_REUSE link type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest006, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = TYPE_MESSAGE;
    param.attr = &attr;
    connInfo.type = LANE_P2P_REUSE;
    (void)strcpy_s(connInfo.connInfo.wlan.addr, MAX_SOCKET_ADDR_LEN, "172.16.0.9");

    g_getMgrHook = []() -> struct WifiDirectManager * {
        return nullptr;
    };
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("", appInfo.myData.addr);

    g_getMgrHook = []() -> struct WifiDirectManager * {
        return &g_nullEdcaMgr;
    };
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("", appInfo.myData.addr);

    g_getMgrHook = []() -> struct WifiDirectManager * {
        return &g_ipMgr;
    };
    g_getLocalIpHook = [](const char *, char *, int32_t) {
        return SOFTBUS_NOT_FIND;
    };
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("", appInfo.myData.addr);

    g_getLocalIpHook = [](const char *remoteIp, char *localIp, int32_t localIpSize) {
        EXPECT_STREQ("172.16.0.9", remoteIp);
        return (strcpy_s(localIp, localIpSize, "192.168.3.4") == EOK) ? SOFTBUS_OK : SOFTBUS_ERR;
    };
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("192.168.3.4", appInfo.myData.addr);
}

/*
 * @tc.name: FillAppInfoTest007
 * @tc.desc: FillAppInfo fills flash light info when low latency and htp permission granted.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest007, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = TYPE_MESSAGE;
    param.attr = &attr;
    connInfo.type = LANE_HML;
    connInfo.isLowLatency = true;
    (void)strcpy_s(connInfo.connInfo.p2p.localIp, IP_LEN, "10.0.0.1");
    (void)strcpy_s(connInfo.connInfo.p2p.peerIp, IP_LEN, "10.0.0.2");

    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_FALSE(appInfo.isFlashLight);

    g_checkHtpPermissionHook = [](int32_t) {
        return true;
    };
    g_getMgrHook = []() -> struct WifiDirectManager * {
        return nullptr;
    };
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_TRUE(appInfo.isFlashLight);

    g_getMgrHook = []() -> struct WifiDirectManager * {
        return &g_nullEdcaMgr;
    };
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_TRUE(appInfo.isFlashLight);
}

/*
 * @tc.name: FillAppInfoTest008
 * @tc.desc: FillAppInfo fills mac addr info when low latency and htp permission granted.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, FillAppInfoTest008, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    SessionParam param;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    TransInfo transInfo;
    (void)memset_s(&transInfo, sizeof(TransInfo), 0, sizeof(TransInfo));
    LaneConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    SessionAttribute attr;
    (void)memset_s(&attr, sizeof(SessionAttribute), 0, sizeof(SessionAttribute));
    attr.dataType = TYPE_MESSAGE;
    param.attr = &attr;
    connInfo.type = LANE_HML;
    connInfo.isLowLatency = true;
    (void)strcpy_s(connInfo.connInfo.p2p.localIp, IP_LEN, "10.0.0.1");
    (void)strcpy_s(connInfo.connInfo.p2p.peerIp, IP_LEN, "10.0.0.2");

    g_checkHtpPermissionHook = [](int32_t) {
        return true;
    };
    g_getMgrHook = []() -> struct WifiDirectManager * {
        return &g_macMgr;
    };
    g_getMacHook = [](const char *, char *, size_t, char *, size_t) {
        return SOFTBUS_NOT_FIND;
    };
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_TRUE(appInfo.isFlashLight);
    EXPECT_STREQ("", appInfo.myData.addr);

    g_getMacHook = [](const char *remoteIp, char *localMac, size_t localMacSize,
        char *remoteMac, size_t remoteMacSize) {
        EXPECT_STREQ("10.0.0.2", remoteIp);
        (void)strcpy_s(localMac, localMacSize, "aa:bb:cc:dd:ee:ff");
        (void)strcpy_s(remoteMac, remoteMacSize, "11:22:33:44:55:66");
        return SOFTBUS_OK;
    };
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_TRUE(appInfo.isFlashLight);
    EXPECT_STREQ("aa:bb:cc:dd:ee:ff", appInfo.myData.mac);
    EXPECT_STREQ("11:22:33:44:55:66", appInfo.peerData.mac);
    EXPECT_STREQ("10.0.0.1", appInfo.myData.addr);
}

/*
 * @tc.name: TransGetDeviceStateTest101
 * @tc.desc: TransGetDeviceState returns DEVICE_STATE_INVALID when networkId is NULL.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest101, TestSize.Level1)
{
    EXPECT_EQ(DEVICE_STATE_INVALID, TransGetDeviceState(nullptr));
}

/*
 * @tc.name: TransGetDeviceStateTest102
 * @tc.desc: TransGetDeviceState returns LOCAL_WIFI_HALF_OFF when wifi is semi activating or semi active.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest102, TestSize.Level1)
{
    g_wifiStateHook = []() {
        return TEST_WIFI_STATE_SEMIACTIVATING;
    };
    EXPECT_EQ(DEVICE_STATE_LOCAL_WIFI_HALF_OFF, TransGetDeviceState("testNetId"));

    g_wifiStateHook = []() {
        return TEST_WIFI_STATE_SEMIACTIVE;
    };
    EXPECT_EQ(DEVICE_STATE_LOCAL_WIFI_HALF_OFF, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest103
 * @tc.desc: TransGetDeviceState returns INVALID when getting local net capability fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest103, TestSize.Level1)
{
    EXPECT_EQ(DEVICE_STATE_INVALID, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest104
 * @tc.desc: TransGetDeviceState returns INVALID when getting remote net capability fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest104, TestSize.Level1)
{
    g_localNumInfoHook = [](uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_INVALID, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest105
 * @tc.desc: TransGetDeviceState returns LOCAL_BT_HALF_OFF when local only has BLE capability.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest105, TestSize.Level1)
{
    g_localNumInfoHook = [](uint32_t *cap) {
        *cap = TEST_CAP_BIT_BLE;
        return SOFTBUS_OK;
    };
    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_LOCAL_BT_HALF_OFF, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest106
 * @tc.desc: TransGetDeviceState returns REMOTE_BT_HALF_OFF when remote only has BLE capability.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest106, TestSize.Level1)
{
    g_localNumInfoHook = [](uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_BLE;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_REMOTE_BT_HALF_OFF, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest107
 * @tc.desc: TransGetDeviceState returns REMOTE_WIFI_HALF_OFF when remote only has WIFI_P2P capability.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest107, TestSize.Level1)
{
    g_localNumInfoHook = [](uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI_P2P;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_REMOTE_WIFI_HALF_OFF, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: TransGetDeviceStateTest108
 * @tc.desc: TransGetDeviceState returns NOT_CARE when remote has WIFI_P2P with other wifi capability.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest108, TestSize.Level1)
{
    g_localNumInfoHook = [](uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI_P2P | TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_NOT_CARE, TransGetDeviceState("testNetId"));

    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI_P2P | TEST_CAP_BIT_WIFI_24G;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_NOT_CARE, TransGetDeviceState("testNetId"));

    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI_P2P | TEST_CAP_BIT_WIFI_5G;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_NOT_CARE, TransGetDeviceState("testNetId"));

    g_remoteNumInfoHook = [](const char *, uint32_t *cap) {
        *cap = TEST_CAP_BIT_WIFI;
        return SOFTBUS_OK;
    };
    EXPECT_EQ(DEVICE_STATE_NOT_CARE, TransGetDeviceState("testNetId"));
}

/*
 * @tc.name: CheckCollabRelationTest001
 * @tc.desc: CheckCollabRelation returns SOFTBUS_INVALID_PARAM when appInfo is NULL.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest001, TestSize.Level1)
{
    int32_t ret = CheckCollabRelation(nullptr, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: CheckCollabRelationTest002
 * @tc.desc: CheckCollabRelation returns NOT_NEED_CHECK_RELATION when peer userId is invalid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest002, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = -1;
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_TRANS_NOT_NEED_CHECK_RELATION, ret);
}

/*
 * @tc.name: CheckCollabRelationTest003
 * @tc.desc: CheckCollabRelation returns error when TransGetTokenIdBySessionName fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest003, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = 100;
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: CheckCollabRelationTest004
 * @tc.desc: CheckCollabRelation returns error when LnnGetLocalStrInfo fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest004, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = 100;
    g_getTokenIdHook = [](const char *, uint64_t *tokenId) {
        *tokenId = 123;
        return SOFTBUS_OK;
    };
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: CheckCollabRelationTest005
 * @tc.desc: CheckCollabRelation returns GET_LOCAL_UID_FAIL when sink userId is invalid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest005, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = 100;
    g_getTokenIdHook = [](const char *, uint64_t *tokenId) {
        *tokenId = 123;
        return SOFTBUS_OK;
    };
    g_localStrInfoHook = [](char *info, uint32_t len) {
        return (strcpy_s(info, len, "testUdid") == EOK) ? SOFTBUS_OK : SOFTBUS_ERR;
    };
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LOCAL_UID_FAIL, ret);
}
} // namespace OHOS
