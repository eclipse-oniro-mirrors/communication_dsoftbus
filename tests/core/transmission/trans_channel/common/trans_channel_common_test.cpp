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
#include <gtest/gtest.h>

#include "g_enhance_trans_func.h"
#include "lnn_lane_interface_struct.h"
#include "lnn_local_net_ledger.h"
#include "softbus_error_code.h"
#include "trans_channel_common.h"
#include "trans_channel_common_mock.h"
#include "trans_session_manager.h"
#include "trans_session_service.h"
#include "wifi_direct_manager.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
namespace {
// EDCA 注入状态：g_edcaRet 控制返回值；g_expectLevel 非负时校验 level；
// g_edcaDisableCalled 记录是否收到 DISABLE 级取消；g_edcaSelfNull 在调用后清空 manager 字段
int32_t g_edcaRet = SOFTBUS_OK;
int32_t g_expectLevel = -1;
bool g_edcaDisableCalled = false;
bool g_edcaSelfNull = false;

// 无捕获静态注入函数，直接挂到真实 GetWifiDirectManager() 返回对象的 setEdcaParam 字段上
int32_t TestSetEdcaParam(int scene, int level)
{
    (void)scene;
    if (g_expectLevel >= 0) {
        EXPECT_EQ(g_expectLevel, level);
    }
    if (level == EDCA_LEVEL_DISABLE) {
        g_edcaDisableCalled = true;
    }
    if (g_edcaSelfNull) {
        GetWifiDirectManager()->setEdcaParam = nullptr;
    }
    return g_edcaRet;
}

// LANE_P2P_REUSE 场景获取本端 IP 的失败/成功注入
int32_t TestGetLocalIpFail(const char *remoteIp, char *localIp, int32_t localIpSize)
{
    (void)remoteIp;
    (void)localIp;
    (void)localIpSize;
    return SOFTBUS_NOT_FIND;
}

int32_t TestGetLocalIpOk(const char *remoteIp, char *localIp, int32_t localIpSize)
{
    EXPECT_STREQ("172.16.0.9", remoteIp);
    return (strcpy_s(localIp, localIpSize, "192.168.3.4") == EOK) ? SOFTBUS_OK : SOFTBUS_ERR;
}

// 低时延场景获取本端/对端 MAC 的失败/成功注入
int32_t TestGetMacFail(const char *remoteIp, char *localMac, size_t localMacSize,
    char *remoteMac, size_t remoteMacSize)
{
    (void)remoteIp;
    (void)localMac;
    (void)localMacSize;
    (void)remoteMac;
    (void)remoteMacSize;
    return SOFTBUS_NOT_FIND;
}

int32_t TestGetMacOk(const char *remoteIp, char *localMac, size_t localMacSize,
    char *remoteMac, size_t remoteMacSize)
{
    EXPECT_STREQ("10.0.0.2", remoteIp);
    (void)strcpy_s(localMac, localMacSize, "aa:bb:cc:dd:ee:ff");
    (void)strcpy_s(remoteMac, remoteMacSize, "11:22:33:44:55:66");
    return SOFTBUS_OK;
}
} // namespace

namespace {
constexpr uint32_t TEST_CAP_BIT_WIFI = (1U << 2);

// 每用例前后复位全部注入点：enhance 成员置空、账本字段复原、manager 函数字段置 NULL
void ResetInjectPoints(void)
{
    g_edcaRet = SOFTBUS_OK;
    g_expectLevel = -1;
    g_edcaDisableCalled = false;
    g_edcaSelfNull = false;
    struct WifiDirectManager *mgr = GetWifiDirectManager();
    mgr->setEdcaParam = nullptr;
    mgr->getLocalIpByRemoteIp = nullptr;
    mgr->getLocalAndRemoteMacByRemoteIp = nullptr;
    TransEnhanceFuncListGet()->checkHtpPermission = nullptr;
    NodeInfo *info = const_cast<NodeInfo *>(LnnGetLocalNodeInfo());
    info->netCapacity = 0;
}
} // namespace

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
        ResetInjectPoints();
    }
    void TearDown() override
    {
        ResetInjectPoints();
    }
};

void TransChannelCommonTest::SetUpTestCase(void)
{
    // 初始化真实本地账本，保证 LnnGetLocalNumU32Info 内部锁可用；失败亦不影响失败路径断言
    (void)LnnInitLocalLedger();
}

void TransChannelCommonTest::TearDownTestCase(void)
{
    LnnDeinitLocalLedger();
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    g_edcaRet = SOFTBUS_ERR;
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    g_expectLevel = EDCA_LEVEL_DISABLE;
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    g_expectLevel = EDCA_LEVEL_DISABLE;
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    // fixture 默认已把 setEdcaParam 置 NULL，直接覆盖 mgr->setEdcaParam == NULL 分支
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_FULL };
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
    EXPECT_CALL(mock, TransOpenUdpChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_UDP, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_TRUE(g_edcaDisableCalled);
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
    // fixture 默认已把 setEdcaParam 置 NULL，直接覆盖 setEdcaParam==NULL 分支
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
    EXPECT_CALL(mock, TransOpenDirectChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_TCP_DIRECT, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_TRUE(g_edcaDisableCalled);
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
    g_edcaRet = SOFTBUS_ERR;
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
    EXPECT_CALL(mock, TransProxyOpenProxyChannel(_, _, _)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransOpenChannelProc(CHANNEL_TYPE_PROXY, &appInfo, &connOpt, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_FALSE(g_edcaDisableCalled);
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
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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
    // 首次 driver 调用成功后自清空字段，使 EXIT cancel 时走 setEdcaParam==NULL 分支
    g_edcaSelfNull = true;
    GetWifiDirectManager()->setEdcaParam = TestSetEdcaParam;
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

    // fixture 默认已把 getLocalIpByRemoteIp 置 NULL，先覆盖字段为空分支
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("", appInfo.myData.addr);

    GetWifiDirectManager()->getLocalIpByRemoteIp = TestGetLocalIpFail;
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_STREQ("", appInfo.myData.addr);

    GetWifiDirectManager()->getLocalIpByRemoteIp = TestGetLocalIpOk;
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

    // 通过 enhance 注册口注入权限为 true；mac 字段默认 NULL，isFlashLight 仍应置真
    TransEnhanceFuncListGet()->checkHtpPermission = [](int32_t) -> bool { return true; };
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

    TransEnhanceFuncListGet()->checkHtpPermission = [](int32_t) -> bool { return true; };
    GetWifiDirectManager()->getLocalAndRemoteMacByRemoteIp = TestGetMacFail;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    FillAppInfo(&appInfo, &param, &transInfo, &connInfo);
    EXPECT_TRUE(appInfo.isFlashLight);
    EXPECT_STREQ("", appInfo.myData.addr);

    GetWifiDirectManager()->getLocalAndRemoteMacByRemoteIp = TestGetMacOk;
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
 * @tc.name: TransGetDeviceStateTest103
 * @tc.desc: TransGetDeviceState returns INVALID when net capability query fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, TransGetDeviceStateTest103, TestSize.Level1)
{
    // 不存在的 networkId，本端/对端能力获取失败，返回 INVALID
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
    // 本端能力植入 WIFI 位，对端 networkId 不存在导致远端能力获取失败，仍返回 INVALID
    NodeInfo *info = const_cast<NodeInfo *>(LnnGetLocalNodeInfo());
    info->netCapacity = TEST_CAP_BIT_WIFI;
    EXPECT_EQ(DEVICE_STATE_INVALID, TransGetDeviceState("testNetId"));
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
 * @tc.desc: CheckCollabRelation returns error when TransGetTokenIdBySessionName fails with session
 *           manager uninitialized.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest004, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = 100;
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: CheckCollabRelationTest005
 * @tc.desc: CheckCollabRelation returns error when session name has no userId suffix,
 *           GetSinkRelation TransGetUserIdFromSessionName failed branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransChannelCommonTest, CheckCollabRelationTest005, TestSize.Level1)
{
    const char *pkgName = "ohos.trans.test";
    const char *sessionName = "ohos.trans.test.collab.session";
    ASSERT_EQ(SOFTBUS_OK, TransSessionMgrInit());
    ASSERT_EQ(SOFTBUS_OK, TransCreateSessionServer(pkgName, sessionName, -1, -1));
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.peerData.userId = 100;
    ASSERT_EQ(EOK, strcpy_s(appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, sessionName));
    int32_t ret = CheckCollabRelation(&appInfo, 1, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LOCAL_UID_FAIL, ret);
    TransSessionMgrDeinit();
}

} // namespace OHOS
