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

#include <cstdint>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <securec.h>

#include "lnn_feature_capability.h"
#include "lnn_lane_link.h"
#include "lnn_select_rule.h"
#include "lnn_select_rule_mock.h"
#include "softbus_adapter_mem.h"

namespace OHOS {
using namespace testing::ext;
using namespace testing;

constexpr char NODE_NETWORK_ID[] = "networkId";
constexpr char NODE_PEER_UDID[] = "udid";
constexpr char PEER_UDID[] = "111122223333abcdef";
constexpr char LONG_UDID[] = "12345678901234567890123456789012345678901234567890"
                             "1234567890123456789012345678901234567890";
constexpr uint32_t DEFAULT_QOSINFO_MIN_BW = 10;
constexpr uint32_t DEFAULT_QOSINFO_MAX_LATENCY = 10000;
constexpr uint32_t DEFAULT_QOSINFO_MIN_LATENCY = 2500;
constexpr uint32_t HIGH_BW = 160 * 1024 * 1024;
constexpr uint32_t LOW_BW = 384 * 1024;
constexpr uint32_t LOCAL_NUM = 8192;
constexpr uint32_t ROM_NUM = 8;
constexpr uint32_t ROM_NUM2 = 2;
constexpr uint32_t LOW_BW_LINKTYPE_NUM = 7;
constexpr uint32_t LANE_T_RAW_STREAM_TEST_HML_NUM = 2;

class LNNSelectRuleTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void LNNSelectRuleTest::SetUpTestCase()
{
    int32_t ret = InitLaneSelectRule();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

void LNNSelectRuleTest::TearDownTestCase()
{
    EXPECT_NO_FATAL_FAILURE(DeinitLaneSelectRule());
}

void LNNSelectRuleTest::SetUp()
{
}

void LNNSelectRuleTest::TearDown()
{
}

static int32_t ActionOfLnnGetRemoteStrInfo(const char *netWorkId, InfoKey key, char *info, uint32_t len)
{
    (void)netWorkId;
    (void)key;
    if (info == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (strcpy_s(info, len, NODE_PEER_UDID) != EOK) {
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

/*
 * @tc.name: GET_SUPPORT_BAND_WIDTH_TEST_001
 * @tc.desc: Test the functionality and boundary condition handling of the GetSupportBandWidth function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_SUPPORT_BAND_WIDTH_TEST_001, TestSize.Level1)
{
    LaneTransType transType = LANE_T_MSG;
    uint32_t supportBw = BW_TYPE_BUTT;

    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<2>(0), Return(SOFTBUS_OK)));

    int32_t ret = GetSupportBandWidth(nullptr, transType, &supportBw);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetSupportBandWidth(NODE_NETWORK_ID, transType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetSupportBandWidth(NODE_NETWORK_ID, transType, &supportBw);
    EXPECT_EQ(ret, SOFTBUS_LANE_NO_AVAILABLE_LINK);
    EXPECT_EQ(supportBw, BW_TYPE_BUTT);
}

/*
 * @tc.name: GET_SUPPORT_BAND_WIDTH_TEST_002
 * @tc.desc: Test whether the function correctly returns the supported bandwidth types
 *           when both local and remote devices support WIFI P2P connections
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_SUPPORT_BAND_WIDTH_TEST_002, TestSize.Level1)
{
    LaneTransType transType = LANE_T_MSG;
    uint32_t supportBw = BW_TYPE_BUTT;

    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t cap = 1 << BIT_WIFI_P2P;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<1>(cap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<2>(cap), Return(SOFTBUS_OK)));

    int32_t ret = GetSupportBandWidth(NODE_NETWORK_ID, transType, &supportBw);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(supportBw, LOW_BAND_WIDTH);
}

/*
 * @tc.name: GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_001
 * @tc.desc: Verify whether the function correctly returns an error code
 *           when the parameters are invalid, and check the function behavior under specific conditions
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_001, TestSize.Level1)
{
    LaneTransType transType = LANE_T_MSG;
    uint32_t *supportBw = nullptr;
    uint8_t bwCnt = 0;

    int32_t ret = GetAllSupportReuseBandWidth(nullptr, transType, &supportBw, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, transType, nullptr, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, transType, &supportBw, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, transType, &supportBw, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);
    EXPECT_EQ(supportBw, nullptr);
}

/*
 * @tc.name: GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_002
 * @tc.desc: Test whether the GetAllSupportReuseBandWidth function can correctly handle and return the expected result
 *           when GetAllLinkWithDevId returns SOFTBUS_LANE_RESOURCE_NOT_FOUND
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_002, TestSize.Level1)
{
    LaneTransType transType = LANE_T_MSG;
    uint32_t *supportBw = nullptr;
    uint8_t bwCnt = 0;

    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ruleMock, GetAllLinkWithDevId).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    int32_t ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, transType, &supportBw, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_LANE_RESOURCE_NOT_FOUND);
    EXPECT_EQ(supportBw, nullptr);
}

/*
 * @tc.name: GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_003
 * @tc.desc: Test retrieve all reconfigurable bandwidth information supported by the specified device
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_ALL_SUPPORT_REUSE_BAND_WIDTH_TEST_003, TestSize.Level1)
{
    LaneTransType transType = LANE_T_MSG;
    uint32_t *supportBw = nullptr;
    uint8_t bwCnt = 0;

    LaneLinkType *tmpLinkList = (LaneLinkType *)SoftBusCalloc(1 * sizeof(LaneLinkType));
    ASSERT_NE(tmpLinkList, nullptr);
    tmpLinkList[0] = LANE_HML;
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, GetAllLinkWithDevId).WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(tmpLinkList),
        SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    int32_t ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, transType, &supportBw, &bwCnt);
    ASSERT_NE(supportBw, nullptr);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(supportBw[0], HIGH_BAND_WIDTH);
    SoftBusFree(supportBw);
}

/*
 * @tc.name: LNN_LANE_DECIDE_01
 * @tc.desc: Verify the behavior of the DecideAvailableLane function when the input parameters are invalid
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_01, TestSize.Level1)
{
    LaneSelectParam request;
    LanePreferredLinkList recommendList;

    int32_t ret = DecideAvailableLane("test", nullptr, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DecideAvailableLane("test", &request, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_LANE_DECIDE_02
 * @tc.desc: Test whether the function can correctly return the error code SOFTBUS_LANE_WIFI_OFF
 *           when the WIFI status is inactive
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_02, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList;
    selectParam.transType = LANE_T_FILE;
    selectParam.qosRequire.minBW = DEFAULT_QOSINFO_MIN_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    EXPECT_CALL(laneLinkMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_INACTIVE));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));

    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);
}

/*
 * @tc.name: LNN_LANE_DECIDE_03
 * @tc.desc: Verify whether the function return values meet expectations under different input conditions
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_03, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam request;
    LanePreferredLinkList recommendList;

    request.qosRequire.minLaneLatency = 0;
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU32Info).WillRepeatedly(Return(SOFTBUS_NETWORK_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_INACTIVE));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    int32_t ret = DecideAvailableLane("test", &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);

    request.transType = LANE_T_FILE;
    request.qosRequire.minBW = DEFAULT_QOSINFO_MIN_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    EXPECT_CALL(laneLinkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);

    EXPECT_CALL(laneLinkMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);

    int32_t osType = OH_OS_TYPE;
    EXPECT_CALL(laneLinkMock, LnnGetOsTypeByNetworkId)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(osType), Return(SOFTBUS_OK)));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);

    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU64Info).WillRepeatedly(Return(SOFTBUS_NETWORK_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, LnnGetOsTypeByNetworkId)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(osType), Return(SOFTBUS_OK)));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_LANE_WIFI_OFF);
}

/*
 * @tc.name: LNN_LANE_DECIDE_04
 * @tc.desc: Test whether the function correctly returns the expected error code
 *           when wifi is in a semi-active state and no available lane resources are found
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_04, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList = {};
    selectParam.transType = LANE_T_RAW_STREAM;
    selectParam.qosRequire.minBW = DEFAULT_QOSINFO_MIN_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_SEMIACTIVATING));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));

    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_WIFI_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_DECIDE_05
 * @tc.desc: Verify whether the function can correctly return the expected error code
 *           when certaion conditions are not met
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_05, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList = {};
    selectParam.transType = LANE_T_RAW_STREAM;
    selectParam.qosRequire.minBW = DEFAULT_QOSINFO_MIN_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_SEMIACTIVATING));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU32Info).WillRepeatedly(Return(SOFTBUS_NETWORK_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_FOUND);
}

/*
 * @tc.name: LNN_LANE_DECIDE_06
 * @tc.desc: Verify whether the function can correctly return the expected error code
 *           when certaion conditions are not met
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDE_06, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList = {};
    selectParam.transType = LANE_T_RAW_STREAM;
    selectParam.qosRequire.minBW = HIGH_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_SEMIACTIVATING));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU32Info).WillRepeatedly(Return(SOFTBUS_NETWORK_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_FOUND);
}

/*
 * @tc.name: LNN_SELECT_NO_CAP_LINK_001
 * @tc.desc: Test whether the link selection function can correctly return the expected error code
 *           when the local device does not have USB static capability
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_SELECT_NO_CAP_LINK_001, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList = {};
    selectParam.transType = LANE_T_RAW_STREAM;
    selectParam.qosRequire.minBW = HIGH_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    uint32_t hmlStaticCap = 1 << STATIC_CAP_BIT_ENHANCED_P2P;
    uint64_t hmlFeatureCap = 1 << BIT_WIFI_DIRECT_ENHANCE_CAPABILITY;
    uint32_t hmlDynamicCap = 1 << BIT_WIFI_P2P;
    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(hmlStaticCap | hmlDynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(hmlStaticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(hmlFeatureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(hmlFeatureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_USB_STATIC_CAP);
}

/*
 * @tc.name: LNN_SELECT_NO_CAP_LINK_002
 * @tc.desc: Verify whether the function return values meet expectations under different scenarios
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_SELECT_NO_CAP_LINK_002, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> laneLinkMock;
    LaneSelectParam selectParam = {};
    LanePreferredLinkList linkList = {};
    LinkLedgerInfo info = {};
    selectParam.transType = LANE_T_RAW_STREAM;
    selectParam.qosRequire.minBW = HIGH_BW;
    selectParam.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    selectParam.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;

    uint32_t hmlStaticCap = 1 << STATIC_CAP_BIT_ENHANCED_P2P;
    uint64_t hmlFeatureCap = 1 << BIT_WIFI_DIRECT_ENHANCE_CAPABILITY;
    uint32_t hmlDynamicCap = 1 << BIT_WIFI_P2P;
    EXPECT_CALL(laneLinkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(laneLinkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(hmlStaticCap | hmlDynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(hmlStaticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(hmlFeatureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(hmlFeatureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(laneLinkMock, LnnGetRemoteStrInfo).WillRepeatedly(
        DoAll(SetArrayArgument<LANE_MOCK_PARAM3>(PEER_UDID, PEER_UDID + UDID_BUF_LEN), Return(SOFTBUS_OK)));

    EXPECT_CALL(laneLinkMock, LnnGetLinkLedgerInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_USB_STATIC_CAP);

    info.lastTryBuildTime = 1;
    EXPECT_CALL(laneLinkMock, LnnGetLinkLedgerInfo).WillRepeatedly(DoAll(SetArgPointee<1>(info), Return(SOFTBUS_OK)));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_OK);

    info.lastTryBuildTime = SoftBusGetSysTimeMs();
    EXPECT_CALL(laneLinkMock, LnnGetLinkLedgerInfo).WillRepeatedly(DoAll(SetArgPointee<1>(info), Return(SOFTBUS_OK)));
    ret = DecideAvailableLane(NODE_NETWORK_ID, &selectParam, &linkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_USB_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_SELECT_RULE_01
 * @tc.desc: Test the behavior of the FinalDecideLinkType function under various invalid parameter conditons
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_SELECT_RULE_01, TestSize.Level1)
{
    LaneLinkType linkList;
    uint32_t listNum = 0;
    LanePreferredLinkList recommendList;
    int32_t ret = FinalDecideLinkType(nullptr, &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = FinalDecideLinkType(nullptr, nullptr, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = FinalDecideLinkType(nullptr, nullptr, listNum, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    listNum = LANE_LINK_TYPE_BUTT;
    ret = FinalDecideLinkType("test", &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_LANE_SELECT_RULE_02
 * @tc.desc: Verify whether the function can correctly select a link type
 *           when both local and remote nodes support that link type
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_SELECT_RULE_02, TestSize.Level1)
{
    LaneLinkType linkList[LANE_LINK_TYPE_BUTT];
    uint32_t listNum = 1;
    LanePreferredLinkList recommendList;

    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));

    linkList[0] = LANE_P2P;
    int32_t ret = FinalDecideLinkType("test", linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_LANE_SELECT_RULE_03
 * @tc.desc: Verify whether the function can correctly process and return the expected results
 *           under different network information retrieval outcomes
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_SELECT_RULE_03, TestSize.Level1)
{
    LaneLinkType linkList;
    uint32_t listNum = 1;
    LanePreferredLinkList recommendList;

    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_NETWORK_NOT_FOUND)));

    int32_t ret = FinalDecideLinkType("test", &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);

    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(-1), Return(SOFTBUS_OK)));
    ret = FinalDecideLinkType("test", &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);

    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_INVALID_PARAM)));
    ret = FinalDecideLinkType("test", &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);

    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(-1), Return(SOFTBUS_OK)));
    ret = FinalDecideLinkType("test", &linkList, listNum, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: GET_WLAN_LINKED_FREQUENCY_TEST_001
 * @tc.desc: Verify whether the function return values meet expectations
 *           under different WLAN connection statuses
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_WLAN_LINKED_FREQUENCY_TEST_001, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetWlanLinkedInfoPacked).WillRepeatedly(Return(SOFTBUS_LANE_SELECT_FAIL));
    int32_t ret = GetWlanLinkedFrequency();
    EXPECT_EQ(ret, SOFTBUS_LANE_SELECT_FAIL);
    EXPECT_CALL(linkMock, LnnGetWlanLinkedInfoPacked).WillRepeatedly(Return(SOFTBUS_OK));
    ret = GetWlanLinkedFrequency();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_LANE_UPDATE_P2P_AVAILABILITY_001
 * @tc.desc: Verify whether the UpdateP2pAvailability function behaves as expected
 *           under different input parameters
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_UPDATE_P2P_AVAILABILITY_001, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, UpdateP2pAvailability(nullptr, false));
    EXPECT_EQ(SOFTBUS_OK, UpdateP2pAvailability(PEER_UDID, false));
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_01
 * @tc.desc: Test the behavior of the LaneCheckLinkValid function under different input parameters
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_01, TestSize.Level1)
{
    const char *networkId = "test";
    int32_t ret = LaneCheckLinkValid(nullptr, LANE_BR, LANE_T_MSG);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = LaneCheckLinkValid(networkId, LANE_LINK_TYPE_BUTT, LANE_T_MSG);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info).WillRepeatedly(Return(SOFTBUS_LANE_LOCAL_NO_BR_STATIC_CAP));
    ret = LaneCheckLinkValid(networkId, LANE_BR, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_BR_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_02
 * @tc.desc: Test whether the function correctly returns the error code "No static ETH capability on the local node"
 *           when the EHT capabilities of the local and remote nodes are the same
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_02, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(11), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(11), Return(SOFTBUS_OK)));
    LaneLinkType linkType = LANE_ETH;
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_ETH_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_03
 * @tc.desc: Test whether the function can correctly return the expected error code SOFTBUS_LANE_LOCAL_NO_COC_FEATURE
 *           when certain numerical information on the local and remote nodes meets specific conditions
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_03, TestSize.Level1)
{
    LaneLinkType linkType = LANE_COC_DIRECT;
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(ROM_NUM), Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(LOCAL_NUM), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(ROM_NUM), Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(LOCAL_NUM), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_COC_FEATURE);
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_04
 * @tc.desc: Verify whether the behavior of the LaneCheckLinkValid function is correct
 *           under specific conditions
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_04, TestSize.Level1)
{
    LaneLinkType linkType = LANE_P2P_REUSE;
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_DEACTIVATING));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_P2P_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_05
 * @tc.desc: Verify whether the behavior of the LaneCheckLinkValid function meets expectations
 *           under specific conditions
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_05, TestSize.Level1)
{
    LaneLinkType linkType = LANE_P2P_REUSE;
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_SEMIACTIVATING));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_P2P_STATIC_CAP);
}

/*
 * @tc.name: LNN_LANE_CHECK_VALID_LANE_06
 * @tc.desc: Verify how the function determines whether a link is valid based on the characteristics of local
 *           and remote nodes when the link type is LANE_P2P_REUSE
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_CHECK_VALID_LANE_06, TestSize.Level1)
{
    LaneLinkType linkType = LANE_P2P_REUSE;
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(ROM_NUM), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(ROM_NUM), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_P2P_REUSE_FEATURE);
    EXPECT_CALL(linkMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_INACTIVE));
    EXPECT_CALL(linkMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(ROM_NUM2), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(ROM_NUM2), Return(SOFTBUS_OK)));
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, linkType, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_LANE_DECIDEREUSELANE_01
 * @tc.desc: Verified whether the function can correctly return the error code SOFTBUS_INVALID_PARAM
 *           when an empty pointer or invalid parameter is passed
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_01, TestSize.Level1)
{
    LaneSelectParam request = {};
    LanePreferredLinkList laneLinkList = {
        .linkType[0] = LANE_BR,
        .linkTypeNum = 1,
    };
    int32_t ret = DecideReuseLane(nullptr, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DecideReuseLane(NODE_NETWORK_ID, nullptr, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_02
* @tc.desc: Verified whether the function can correctly return the error code SOFTBUS_INVALID_PARAM
*           when an empty pointer or invalid parameter is passed
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_02, TestSize.Level1)
{
    LaneSelectParam request = {
        .transType = LANE_T_RAW_STREAM,
    };
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
 
    EXPECT_CALL(linkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_OK));
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
 
    uint32_t brCap = (1 << STATIC_CAP_BIT_BR) | (1 << BIT_BR);
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(brCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(brCap), Return(SOFTBUS_OK)));
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
 
    request.transType = LANE_T_MSG;
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}
 
/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_03
* @tc.desc: check LnnGetRemoteStrInfo success and error
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_03, TestSize.Level1)
{
    LaneSelectParam request = {};
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetRemoteStrInfo)
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
 
/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_04
* @tc.desc: LANE_T_RAW_STREAM without BR
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_04, TestSize.Level1)
{
    LaneSelectParam request = {
        .transType = LANE_T_RAW_STREAM,
    };
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, FindLaneResourceByLinkType)
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(linkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, 1);
    EXPECT_EQ(laneLinkList.linkType[0], LANE_P2P);
    laneLinkList = {};
    ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, LANE_T_RAW_STREAM_TEST_HML_NUM);
    EXPECT_EQ(laneLinkList.linkType[0], LANE_HML);
}
 
/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_05
* @tc.desc: LOW_BW not support wifi
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_05, TestSize.Level1)
{
    LaneSelectParam request = {
        .qosRequire.minBW = LOW_BW,
    };
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(linkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, LOW_BW_LINKTYPE_NUM);
    EXPECT_EQ(laneLinkList.linkType[0], LANE_HML);
}
 
/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_06
* @tc.desc: LOW_BW only support WLAN_5G
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_06, TestSize.Level1)
{
    LaneSelectParam request = {
        .qosRequire.minBW = LOW_BW,
    };
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(linkMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    uint32_t wifiCap = (1 << BIT_WIFI_5G) | (1 << STATIC_CAP_BIT_WIFI);
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<1>(wifiCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<2>(wifiCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(linkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, 1);
    EXPECT_EQ(laneLinkList.linkType[0], LANE_WLAN_5G);
}

/*
* @tc.name: LNN_LANE_DECIDEREUSELANE_07
* @tc.desc: LOW_BW only support WLAN_2P4G
* @tc.type: FUNC
* @tc.require:
*/
HWTEST_F(LNNSelectRuleTest, LNN_LANE_DECIDEREUSELANE_07, TestSize.Level1)
{
    LaneSelectParam request = {
        .qosRequire.minBW = LOW_BW,
    };
    LanePreferredLinkList laneLinkList = {};
    NiceMock<LnnSelectRuleInterfaceMock> linkMock;
    EXPECT_CALL(linkMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(linkMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    uint32_t wifiCap = (1 << BIT_WIFI_24G) | (1 << STATIC_CAP_BIT_WIFI);
    EXPECT_CALL(linkMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<1>(wifiCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<2>(wifiCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(linkMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(linkMock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, 1);
    EXPECT_EQ(laneLinkList.linkType[0], LANE_WLAN_2P4G);
}

/*
 * @tc.name: UPDATE_P2P_AVAILABILITY_EXISTING_TEST
 * @tc.desc: cover GetValidWifiDirectExtCap item found branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, UPDATE_P2P_AVAILABILITY_EXISTING_TEST, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_OK, UpdateP2pAvailability(PEER_UDID, true));
    EXPECT_EQ(SOFTBUS_OK, UpdateP2pAvailability(PEER_UDID, false));
}
/*
 * @tc.name: UPDATE_P2P_AVAILABILITY_CALLOC_FAIL_TEST
 * @tc.desc: cover CreateNewWifiDirectExtCapInfo calloc fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, UPDATE_P2P_AVAILABILITY_CALLOC_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, SoftBusCalloc(_)).WillOnce(Return(nullptr));
    int32_t ret = UpdateP2pAvailability("callocFailUdid", true);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
}
/*
 * @tc.name: UPDATE_P2P_AVAILABILITY_STRCPY_FAIL_TEST
 * @tc.desc: cover CreateNewWifiDirectExtCapInfo strcpy_s fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, UPDATE_P2P_AVAILABILITY_STRCPY_FAIL_TEST, TestSize.Level1)
{
    int32_t ret = UpdateP2pAvailability(LONG_UDID, true);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
}
/*
 * @tc.name: UPDATE_P2P_AVAILABILITY_LOCK_FAIL_TEST
 * @tc.desc: cover CreateNewWifiDirectExtCapInfo lock fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, UPDATE_P2P_AVAILABILITY_LOCK_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, SoftBusMutexLockInner(_))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_LOCK_ERR));
    EXPECT_CALL(ruleMock, SoftBusMutexUnlockInner(_)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = UpdateP2pAvailability("lockFailUdid", true);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
}
/*
 * @tc.name: HML_FEATURE_CHECK_REMOTE_NO_SUPPORT_TEST
 * @tc.desc: cover HmlFeatureCheck remote not support branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, HML_FEATURE_CHECK_REMOTE_NO_SUPPORT_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = 1 << STATIC_CAP_BIT_ENHANCED_P2P;
    uint32_t dynamicCap = 1 << BIT_WIFI_P2P;
    uint64_t localFeature = 1 << BIT_WIFI_DIRECT_ENHANCE_CAPABILITY;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap | dynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap | dynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(localFeature), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_HML, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_REMOTE_NO_WIFI_DIRECT_ENHANCE_FEATURE);
}
/*
 * @tc.name: P2P_REUSE_FEATURE_CHECK_FAIL_TEST
 * @tc.desc: cover P2pReuseFeatureCheck GetFeatureCap fail and remote not support branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, P2P_REUSE_FEATURE_CHECK_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = 1 << BIT_WIFI_P2P;
    uint32_t dynamicCap = 1 << BIT_WIFI_P2P;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap | dynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap | dynamicCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillOnce(Return(SOFTBUS_NETWORK_NOT_FOUND))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_P2P_REUSE, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_P2P_REUSE, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_P2P_REUSE_FEATURE);
}
/*
 * @tc.name: BLE_DIRECT_FEATURE_CHECK_FAIL_TEST
 * @tc.desc: cover BleDirectFeatureCheck GetFeatureCap fail, local and remote not support branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, BLE_DIRECT_FEATURE_CHECK_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_BLE) | (1 << BIT_BLE);
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillOnce(Return(SOFTBUS_NETWORK_NOT_FOUND))
        .WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1 << BIT_BLE_DIRECT_CONNECT_CAPABILITY),
            Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0),
        Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_BLE_DIRECT, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_BLE_DIRECT, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_BLE_DIRECT_FEATURE);
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_BLE_DIRECT, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_REMOTE_NO_BLE_DIRECT_FEATURE);
}
/*
 * @tc.name: COC_FEATURE_CHECK_REMOTE_NO_SUPPORT_TEST
 * @tc.desc: cover CocFeatureCheck remote not support branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, COC_FEATURE_CHECK_REMOTE_NO_SUPPORT_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_BLE) | (1 << BIT_BLE);
    uint64_t localFeature = 1 << BIT_COC_CONNECT_CAPABILITY;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(localFeature), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_COC, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_REMOTE_NO_COC_FEATURE);
}
/*
 * @tc.name: COC_DIRECT_FEATURE_CHECK_BLE_FAIL_TEST
 * @tc.desc: cover CocDirectFeatureCheck ble direct check fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, COC_DIRECT_FEATURE_CHECK_BLE_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_BLE) | (1 << BIT_BLE);
    uint64_t localFeature = (1 << BIT_COC_CONNECT_CAPABILITY) | (1 << BIT_BLE_DIRECT_CONNECT_CAPABILITY);
    uint64_t remoteFeature = 1 << BIT_COC_CONNECT_CAPABILITY;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(localFeature), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(remoteFeature), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_COC_DIRECT, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_REMOTE_NO_BLE_DIRECT_FEATURE);
}
/*
 * @tc.name: SLE_FEATURE_CHECK_FAIL_TEST
 * @tc.desc: cover SleFeatureCheck GetFeatureCap fail, local and remote not support branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, SLE_FEATURE_CHECK_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_SLE) | (1 << BIT_SLE);
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillOnce(Return(SOFTBUS_NETWORK_NOT_FOUND))
        .WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(1 << BIT_SUPPORT_SLE_CAPABILITY),
            Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillOnce(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0),
        Return(SOFTBUS_OK)))
        .WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_SLE, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_SLE, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_LOCAL_NO_SLE_FEATURE);
    ret = LaneCheckLinkValid(NODE_NETWORK_ID, LANE_SLE, LANE_T_BUTT);
    EXPECT_EQ(ret, SOFTBUS_LANE_REMOTE_NO_SLE_FEATURE);
}
/*
 * @tc.name: GET_LINKED_CHANNEL_SCORE_NON_POSITIVE_TEST
 * @tc.desc: cover GetLinkedChannelScore score <= 0 branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_LINKED_CHANNEL_SCORE_NON_POSITIVE_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList recommendList = {};
    request.transType = LANE_T_MSG;
    request.qosRequire.minBW = LOW_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_WIFI) | (1 << BIT_WIFI_24G) | (1 << BIT_WIFI_5G);
    EXPECT_CALL(ruleMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(ruleMock, LnnGetOsTypeByNetworkId).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(OH_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ruleMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    EXPECT_CALL(ruleMock, LnnGetCurrChannelScorePacked).WillRepeatedly(Return(0));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
/*
 * @tc.name: FILTER_LINKS_WITH_CONTINUOUS_TEST
 * @tc.desc: cover FilterLinksWithContinuous p2p/hml filter branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, FILTER_LINKS_WITH_CONTINUOUS_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList recommendList = {};
    request.transType = LANE_T_MSG;
    request.qosRequire.minBW = LOW_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;
    request.qosRequire.continuousTask = true;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_WIFI) | (1 << STATIC_CAP_BIT_ENHANCED_P2P) |
        (1 << BIT_WIFI_24G) | (1 << BIT_WIFI_5G) | (1 << BIT_WIFI_P2P);
    uint64_t featureCap = 1 << BIT_WIFI_DIRECT_ENHANCE_CAPABILITY;
    EXPECT_CALL(ruleMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(ruleMock, LnnGetOsTypeByNetworkId).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(OH_OS_TYPE + 1), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(featureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(featureCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ruleMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    bool foundP2pOrHml = false;
    for (uint32_t i = 0; i < recommendList.linkTypeNum; i++) {
        if (recommendList.linkType[i] == LANE_P2P || recommendList.linkType[i] == LANE_HML) {
            foundP2pOrHml = true;
            break;
        }
    }
    EXPECT_FALSE(foundP2pOrHml);
}
/*
 * @tc.name: DECIDE_LINKS_WITH_LEGACY_VALID_OS_TEST
 * @tc.desc: cover DecideLinksWithLegacy valid os no need filter branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_LINKS_WITH_LEGACY_VALID_OS_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList recommendList = {};
    request.transType = LANE_T_MSG;
    request.qosRequire.minBW = LOW_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;
    request.qosRequire.continuousTask = true;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_WIFI) | (1 << BIT_WIFI_24G) | (1 << BIT_WIFI_5G);
    EXPECT_CALL(ruleMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(ruleMock, LnnGetOsTypeByNetworkId).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(OH_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ruleMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
/*
 * @tc.name: DEL_HAS_ALLOCED_LINK_INVALID_LANE_ID_TEST
 * @tc.desc: cover DelHasAllocedLink invalid allocedLaneId branch through DecideAvailableLane
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DEL_HAS_ALLOCED_LINK_INVALID_LANE_ID_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList recommendList = {};
    request.transType = LANE_T_MSG;
    request.qosRequire.minBW = LOW_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;
    request.allocedLaneId = 1;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_BR) | (1 << BIT_BR);
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, FindLaneResourceByLaneId).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
/*
 * @tc.name: DECIDE_LINKS_WITH_DEVICE_NO_FILTER_TEST
 * @tc.desc: cover DecideLinksWithDevice no need filter branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_LINKS_WITH_DEVICE_NO_FILTER_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList recommendList = {};
    request.transType = LANE_T_MSG;
    request.qosRequire.minBW = LOW_BW;
    request.qosRequire.maxLaneLatency = DEFAULT_QOSINFO_MAX_LATENCY;
    request.qosRequire.minLaneLatency = DEFAULT_QOSINFO_MIN_LATENCY;
    request.qosRequire.continuousTask = true;
    uint32_t staticCap = (1 << STATIC_CAP_BIT_BR) | (1 << BIT_BR);
    EXPECT_CALL(ruleMock, SoftBusGetWifiState).WillRepeatedly(Return(SOFTBUS_WIFI_STATE_ACTIVED));
    EXPECT_CALL(ruleMock, LnnGetOsTypeByNetworkId).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(OH_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(staticCap), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumInfo).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(TYPE_UNKNOW_ID), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumInfo).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(TYPE_UNKNOW_ID), Return(SOFTBUS_OK)));
    int32_t ret = DecideAvailableLane(NODE_NETWORK_ID, &request, &recommendList);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
/*
 * @tc.name: DECIDE_DEFAULT_LINK_INVALID_PARAM_TEST
 * @tc.desc: cover DecideDefaultLink invalid param branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_DEFAULT_LINK_INVALID_PARAM_TEST, TestSize.Level1)
{
    LaneLinkType resList[LANE_LINK_TYPE_BUTT] = {LANE_BR};
    uint32_t resNum = 0;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideDefaultLink(nullptr, LANE_T_MSG, resList, &resNum));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideDefaultLink(NODE_NETWORK_ID, LANE_T_BUTT, resList, &resNum));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideDefaultLink(NODE_NETWORK_ID, LANE_T_MSG, nullptr, &resNum));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideDefaultLink(NODE_NETWORK_ID, LANE_T_MSG, resList, nullptr));
}
/*
 * @tc.name: DECIDE_CUSTOM_LINK_INVALID_PARAM_TEST
 * @tc.desc: cover DecideCustomLink invalid param and unsupported customQos branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_CUSTOM_LINK_INVALID_PARAM_TEST, TestSize.Level1)
{
    LaneLinkType resList[LANE_LINK_TYPE_BUTT] = {LANE_BR};
    uint32_t resNum = 0;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideCustomLink(nullptr, CUSTOM_QOS_MESH, resList, &resNum));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideCustomLink(NODE_NETWORK_ID, CUSTOM_QOS_MESH, nullptr, &resNum));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideCustomLink(NODE_NETWORK_ID, CUSTOM_QOS_MESH, resList, nullptr));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, DecideCustomLink(NODE_NETWORK_ID, CUSTOM_QOS_BUTT, resList, &resNum));
}
/*
 * @tc.name: DECIDE_CUSTOM_LINK_NO_AVAILABLE_LINK_TEST
 * @tc.desc: cover DecideCustomLink no available link branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_CUSTOM_LINK_NO_AVAILABLE_LINK_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneLinkType resList[LANE_LINK_TYPE_BUTT] = {LANE_BR};
    uint32_t resNum = 0;
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0),
        Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0),
        Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, GetErrCodeOfLink).WillRepeatedly(Return(SOFTBUS_LANE_WIFI_OFF));
    EXPECT_EQ(SOFTBUS_LANE_WIFI_OFF, DecideCustomLink(NODE_NETWORK_ID, CUSTOM_QOS_MESH, resList, &resNum));
}
/*
 * @tc.name: DECIDE_REUSE_LANE_NO_VALID_LINK_TEST
 * @tc.desc: cover FilterWithReuse no valid reuse link branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, DECIDE_REUSE_LANE_NO_VALID_LINK_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    LaneSelectParam request = {};
    LanePreferredLinkList laneLinkList = {};
    EXPECT_CALL(ruleMock, FindLaneResourceByLinkType).WillRepeatedly(Return(SOFTBUS_LANE_RESOURCE_NOT_FOUND));
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ruleMock, LnnHasDiscoveryType).WillRepeatedly(Return(false));
    EXPECT_CALL(ruleMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    uint32_t wifiCap = (1 << BIT_WIFI_5G) | (1 << STATIC_CAP_BIT_WIFI);
    EXPECT_CALL(ruleMock, LnnGetLocalNumU32Info).WillRepeatedly(DoAll(SetArgPointee<1>(wifiCap),
        Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU32Info).WillRepeatedly(DoAll(SetArgPointee<2>(wifiCap),
        Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetLocalNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, LnnGetRemoteNumU64Info).WillRepeatedly(
        DoAll(SetArgPointee<LANE_MOCK_PARAM3>(0), Return(SOFTBUS_OK)));
    int32_t ret = DecideReuseLane(NODE_NETWORK_ID, &request, &laneLinkList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(laneLinkList.linkTypeNum, 0);
}
/*
 * @tc.name: INIT_LANE_SELECT_RULE_MUTEX_INIT_FAIL_TEST
 * @tc.desc: cover InitLaneSelectRule mutex init fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, INIT_LANE_SELECT_RULE_MUTEX_INIT_FAIL_TEST, TestSize.Level1)
{
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, SoftBusMutexInit(_, _)).WillOnce(Return(SOFTBUS_LOCK_ERR));
    EXPECT_EQ(SOFTBUS_NO_INIT, InitLaneSelectRule());
}
/*
 * @tc.name: GET_ALL_SUPPORT_REUSE_BAND_WIDTH_NO_QOS_TEST
 * @tc.desc: cover BuildSupportReuseQosList no support reuse qos branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_ALL_SUPPORT_REUSE_BAND_WIDTH_NO_QOS_TEST, TestSize.Level1)
{
    LaneLinkType *linkList = (LaneLinkType *)SoftBusCalloc(1 * sizeof(LaneLinkType));
    ASSERT_NE(linkList, nullptr);
    linkList[0] = LANE_BR;
    uint32_t *supportBw = nullptr;
    uint8_t bwCnt = 0;
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, GetAllLinkWithDevId).WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(linkList),
        SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    int32_t ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, LANE_T_RAW_STREAM, &supportBw, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_LANE_NO_AVAILABLE_LINK);
    EXPECT_EQ(supportBw, nullptr);
}
/*
 * @tc.name: GET_ALL_SUPPORT_REUSE_BAND_WIDTH_CALLOC_FAIL_TEST
 * @tc.desc: cover BuildSupportReuseQosList calloc fail branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(LNNSelectRuleTest, GET_ALL_SUPPORT_REUSE_BAND_WIDTH_CALLOC_FAIL_TEST, TestSize.Level1)
{
    LaneLinkType *linkList = (LaneLinkType *)SoftBusCalloc(1 * sizeof(LaneLinkType));
    ASSERT_NE(linkList, nullptr);
    linkList[0] = LANE_HML;
    uint32_t *supportBw = nullptr;
    uint8_t bwCnt = 0;
    NiceMock<LnnSelectRuleInterfaceMock> ruleMock;
    EXPECT_CALL(ruleMock, LnnGetRemoteStrInfo).WillRepeatedly(Invoke(ActionOfLnnGetRemoteStrInfo));
    EXPECT_CALL(ruleMock, GetAllLinkWithDevId).WillRepeatedly(DoAll(SetArgPointee<LANE_MOCK_PARAM2>(linkList),
        SetArgPointee<LANE_MOCK_PARAM3>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(ruleMock, SoftBusCalloc(_)).WillOnce(Return(nullptr));
    int32_t ret = GetAllSupportReuseBandWidth(NODE_NETWORK_ID, LANE_T_MSG, &supportBw, &bwCnt);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
    EXPECT_EQ(supportBw, nullptr);
}

} // namespace OHOS
