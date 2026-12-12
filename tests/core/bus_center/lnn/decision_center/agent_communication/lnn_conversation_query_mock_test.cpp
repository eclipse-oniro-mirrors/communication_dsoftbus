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

#define private public
#include <gtest/gtest.h>
#include <securec.h>
#include <cstring>

#include "lnn_conversation_query_mock.h"
#include "lnn_conversation_query.cpp"

namespace OHOS {
using namespace testing;
using namespace testing::ext;

static constexpr int64_t TEST_ACCOUNT_ID = 100;

class LnnConversationQueryMockTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void LnnConversationQueryMockTest::SetUpTestCase()
{
    ResetConversationQueryMockFlags();
}

void LnnConversationQueryMockTest::TearDownTestCase()
{
}

void LnnConversationQueryMockTest::SetUp()
{
    ResetConversationQueryMockFlags();
}

void LnnConversationQueryMockTest::TearDown()
{
    ResetConversationQueryMockFlags();
}

static NodeInfo MakeOnlineNodeInfo(const char *networkId, const char *udid)
{
    NodeInfo info;
    (void)memset_s(&info, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    (void)strcpy_s(info.networkId, NETWORK_ID_BUF_LEN, networkId);
    (void)strcpy_s(info.deviceInfo.deviceUdid, UDID_BUF_LEN, udid);
    info.accountId = TEST_ACCOUNT_ID;
    info.aclState = ACL_CAN_WRITE;
    info.feature = (1ULL << BIT_SUPPORT_AGENT_COMMUNICATION) |
                   (1ULL << BIT_DEVICE_CLOUD_CONVERGENCE_CAPABILITY);
    return info;
}

static ConversationBusiness MakeBusiness()
{
    ConversationBusiness info = {};
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    return info;
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_001
 * @tc.desc: IsSupportNearField returns true (online + same account + acl + feature).
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_001, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    SetConversationQueryMockFlags(&flags);
    EXPECT_TRUE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_002
 * @tc.desc: IsSupportNearField returns false (device not online).
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_002, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    EXPECT_FALSE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_003
 * @tc.desc: IsSupportNearField returns false (not same account).
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_003, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = 999;
    SetConversationQueryMockFlags(&flags);
    EXPECT_FALSE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_004
 * @tc.desc: IsSupportNearField returns false (aclState not ready).
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_004, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    nodeInfo.aclState = ACL_WRITE_DEFAULT;
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    SetConversationQueryMockFlags(&flags);
    EXPECT_FALSE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_001
 * @tc.desc: SendToDeviceFound: near field supported + onlyNearField=true → near field attempted.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_001, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.laneManagerNull = true;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_nid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_002
 * @tc.desc: SendToDeviceFound: near field supported + onlyNearField=false + far field supported → far field attempted.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_002, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_udid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_003
 * @tc.desc: SendToDeviceFound: near field supported + onlyNearField=true + far field supported → far field blocked.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_003, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_nid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_001
 * @tc.desc: LnnPostConversationData: IsLocalDeviceId true → SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_001, TestSize.Level1)
{
    NodeInfo localInfo = MakeOnlineNodeInfo("local_nid", "local_udid");
    SetMockLocalNodeInfo(&localInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.localNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("local_udid", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_005
 * @tc.desc: SendToDeviceFound: near field not supported + far field not supported + deviceId=udid → return NETWORK_NOT_SUPPORT.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_005, TestSize.Level1)
{
    NodeInfo nodeInfo;
    (void)memset_s(&nodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    (void)strcpy_s(nodeInfo.networkId, NETWORK_ID_BUF_LEN, "mock_nid");
    (void)strcpy_s(nodeInfo.deviceInfo.deviceUdid, UDID_BUF_LEN, "mock_udid");
    nodeInfo.feature = 0;
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_udid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_007
 * @tc.desc: LnnPostConversationData: device found + AddAckWaitItem fails (duplicate) → B21.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_007, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "dup_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    EXPECT_EQ(AddAckWaitItem(900, "dup_udid", &info), SOFTBUS_OK);
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("mock_nid", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_AGENT_BUSY);
    RemoveAckWaitItem(900, true);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_008
 * @tc.desc: LnnPostConversationData: device not found + AddAckWaitItem fails (duplicate) → B23.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_008, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    EXPECT_EQ(AddAckWaitItem(901, "dup_dev", &info), SOFTBUS_OK);
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("dup_dev", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_AGENT_BUSY);
    RemoveAckWaitItem(901, true);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_002
 * @tc.desc: LnnPostConversationData: GenerateMsgId returns 0 → SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.msgId = 0;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("any_device", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_003
 * @tc.desc: LnnPostConversationData: device found + send succeeds → WaitForAck path.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_003, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    EXPECT_NO_FATAL_FAILURE(LnnPostConversationData("mock_udid", &info, data, strlen(data)));
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_004
 * @tc.desc: LnnPostConversationData: device not found + far field attempted.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_004, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    EXPECT_NO_FATAL_FAILURE(LnnPostConversationData("unknown_device", &info, data, strlen(data)));
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_005
 * @tc.desc: LnnPostConversationData: device found + onlyNearField=true (networkId as deviceId).
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_005, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("mock_nid", &info, data, strlen(data));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_006
 * @tc.desc: LnnPostConversationData: null param → SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_006, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    EXPECT_EQ(LnnPostConversationData(nullptr, &info, "data", 4), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnPostConversationData("dev", nullptr, "data", 4), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnPostConversationData("dev", &info, nullptr, 4), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnPostConversationData("dev", &info, "data", 0), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_GET_TRUSTED_DEVICES_TEST_001
 * @tc.desc: LnnGetTrustedDevices: with mock devices + udidAuthorized=true.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_GET_TRUSTED_DEVICES_TEST_001, TestSize.Level1)
{
    NodeInfo devList[2];
    devList[0] = MakeOnlineNodeInfo("nid_001", "udid_001");
    devList[0].deviceInfo.deviceTypeId = 1;
    (void)strcpy_s(devList[0].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "DeviceA");
    devList[1] = MakeOnlineNodeInfo("nid_002", "udid_002");
    devList[1].deviceInfo.deviceTypeId = 2;
    (void)strcpy_s(devList[1].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "DeviceB");

    SetMockRemoteDevInfo(devList, 2);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.udidAuthorized = true;
    flags.getAllDevicesUdidRet = SOFTBUS_OK;
    flags.udidCount = 2;
    SetConversationQueryMockFlags(&flags);

    DeviceNodeInfo *info = nullptr;
    int32_t nums = -1;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ASSERT_TRUE(info != nullptr);
    EXPECT_EQ(nums, 2);
    EXPECT_STRNE(info[0].udid, "");
    SoftBusFree(info);
}

/*
 * @tc.name: MOCK_LNN_GET_TRUSTED_DEVICES_TEST_002
 * @tc.desc: LnnGetTrustedDevices: with mock devices + udidAuthorized=false → udid cleared.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_GET_TRUSTED_DEVICES_TEST_002, TestSize.Level1)
{
    NodeInfo devList[1];
    devList[0] = MakeOnlineNodeInfo("nid_010", "udid_010");
    devList[0].deviceInfo.deviceTypeId = 1;
    (void)strcpy_s(devList[0].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "DeviceX");

    SetMockRemoteDevInfo(devList, 1);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.udidAuthorized = false;
    flags.getAllDevicesUdidRet = SOFTBUS_OK;
    flags.udidCount = 1;
    SetConversationQueryMockFlags(&flags);

    DeviceNodeInfo *info = nullptr;
    int32_t nums = -1;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ASSERT_TRUE(info != nullptr);
    EXPECT_EQ(nums, 1);
    EXPECT_STREQ(info[0].udid, "");
    SoftBusFree(info);
}

/*
 * @tc.name: MOCK_LNN_GET_TRUSTED_DEVICES_TEST_003
 * @tc.desc: LnnGetTrustedDevices: null param.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_GET_TRUSTED_DEVICES_TEST_003, TestSize.Level1)
{
    int32_t nums = 0;
    EXPECT_EQ(LnnGetTrustedDevices(nullptr, &nums), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnGetTrustedDevices(nullptr, nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_001
 * @tc.desc: LnnSendCtrlMsgByNearField: invalid param.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam nullParam = { nullptr, &info, data, 4 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullParam, "nid"), SOFTBUS_INVALID_PARAM);
    SendParam nullNetworkId = { "dev", &info, data, 4 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullNetworkId, nullptr), SOFTBUS_INVALID_PARAM);
    SendParam nullInfo = { "dev", nullptr, data, 4 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullInfo, "nid"), SOFTBUS_INVALID_PARAM);
    SendParam nullDevice = { nullptr, &info, data, 4 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullDevice, "nid"), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_002
 * @tc.desc: LnnSendCtrlMsgByNearField: normal path → AddSendMsgCache + CreateNearFieldChannel.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.laneManagerNull = true;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_dev", &info, data, strlen(data) };
    int32_t ret = LnnSendCtrlMsgByNearField(param, "mock_nid");
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_001
 * @tc.desc: LnnSendCtrlMsgByFarField: null param.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    SendMsgData msgData = { "data", 4 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(nullptr, "udid", &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnSendCtrlMsgByFarField(&msgData, nullptr, &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnSendCtrlMsgByFarField(&msgData, "udid", nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_002
 * @tc.desc: LnnSendCtrlMsgByFarField: not primary user → SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = 1;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendMsgData msgData = { "data", 4 };
    int32_t ret = LnnSendCtrlMsgByFarField(&msgData, "mock_udid", &info);
    EXPECT_EQ(ret, SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_003
 * @tc.desc: LnnSendCtrlMsgByFarField: primary user + DataCompress fails.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_003, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendMsgData msgData = { "data", 4 };
    int32_t ret = LnnSendCtrlMsgByFarField(&msgData, "mock_udid", &info);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_004
 * @tc.desc: LnnSendCtrlMsgByFarField: primary user + DataCompress succeeds → continues to send.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_004, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendMsgData msgData = { "data", 4 };
    EXPECT_NO_FATAL_FAILURE(LnnSendCtrlMsgByFarField(&msgData, "mock_udid", &info));
}

/*
 * @tc.name: MOCK_IS_LOCAL_DEVICE_ID_TEST_001
 * @tc.desc: IsLocalDeviceId: matches local udid.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_LOCAL_DEVICE_ID_TEST_001, TestSize.Level1)
{
    NodeInfo localInfo = MakeOnlineNodeInfo("local_nid", "local_udid");
    SetMockLocalNodeInfo(&localInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.localNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    EXPECT_TRUE(IsLocalDeviceId("local_udid"));
    EXPECT_TRUE(IsLocalDeviceId("local_nid"));
    EXPECT_FALSE(IsLocalDeviceId("other_device"));
}

/*
 * @tc.name: MOCK_IS_LOCAL_DEVICE_ID_TEST_002
 * @tc.desc: IsLocalDeviceId: LnnGetLocalNodeInfoSafe fails.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_LOCAL_DEVICE_ID_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.localNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    EXPECT_FALSE(IsLocalDeviceId("any_device"));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_001
 * @tc.desc: OnLaneAllocFail: channel found + cached msg onlyNearField=true → skip far field.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = 77777;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "alloc_fail_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    NodeInfo remoteInfo = MakeOnlineNodeInfo("alloc_fail_nid", "alloc_fail_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam cacheParam = { "alloc_fail_nid", &info, data, strlen(data) };
    EXPECT_EQ(AddSendMsgCache(cacheParam, "alloc_fail_nid"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(77777, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_002
 * @tc.desc: OnLaneAllocFail: channel found + cached msg onlyNearField=false + GetDeviceNodeInfo succeeds → far field.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_002, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = 77778;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "alloc_fail_nid2");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    NodeInfo remoteInfo = MakeOnlineNodeInfo("alloc_fail_nid2", "alloc_fail_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam cacheParam2 = { "alloc_fail_udid", &info, data, strlen(data) };
    EXPECT_EQ(AddSendMsgCache(cacheParam2, "alloc_fail_nid2"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(77778, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_003
 * @tc.desc: OnLaneAllocFail: channel found + cached msg deviceId=udid + IsNetworkId=false → far field via stored deviceId.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_003, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = 77779;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "alloc_fail_nid3");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam cacheParam3 = { "alloc_fail_udid3", &info, data, strlen(data) };
    EXPECT_EQ(AddSendMsgCache(cacheParam3, "alloc_fail_nid3"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(77779, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_004
 * @tc.desc: OnLaneAllocFail: channel not found → no crash.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_004, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(66666, -1));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_001
 * @tc.desc: IsNetworkId: null → false.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_001, TestSize.Level1)
{
    EXPECT_FALSE(IsNetworkId(nullptr));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_002
 * @tc.desc: IsNetworkId: matches networkId → true.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_002, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    EXPECT_TRUE(IsNetworkId("mock_nid"));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_003
 * @tc.desc: IsNetworkId: udid does not match networkId → false.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_003, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    EXPECT_FALSE(IsNetworkId("mock_udid"));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_004
 * @tc.desc: IsNetworkId: lookup fails → false.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_004, TestSize.Level1)
{
    EXPECT_FALSE(IsNetworkId("unknown_device"));
}

/*
 * @tc.name: MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_001
 * @tc.desc: ReallocateDeviceInfoArray: actualCount=0 → nullptr.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_001, TestSize.Level1)
{
    DeviceNodeInfo input[1] = {};
    DeviceNodeInfo *output = nullptr;
    EXPECT_EQ(ReallocateDeviceInfoArray(input, &output, 0), SOFTBUS_OK);
    EXPECT_EQ(output, nullptr);
}

/*
 * @tc.name: MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_002
 * @tc.desc: ReallocateDeviceInfoArray: udidAuthorized=true → udid preserved.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_002, TestSize.Level1)
{
    DeviceNodeInfo input[1] = {};
    if (strcpy_s(input[0].udid, UDID_BUF_LEN, "secret_udid") != EOK ||
        strcpy_s(input[0].networkId, NETWORK_ID_BUF_LEN, "nid") != EOK) {
        return;
    }
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.udidAuthorized = true;
    SetConversationQueryMockFlags(&flags);
    DeviceNodeInfo *output = nullptr;
    EXPECT_EQ(ReallocateDeviceInfoArray(input, &output, 1), SOFTBUS_OK);
    ASSERT_TRUE(output != nullptr);
    EXPECT_STREQ(output[0].udid, "secret_udid");
    SoftBusFree(output);
}

/*
 * @tc.name: MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_003
 * @tc.desc: ReallocateDeviceInfoArray: udidAuthorized=false → udid cleared.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_003, TestSize.Level1)
{
    DeviceNodeInfo input[1] = {};
    if (strcpy_s(input[0].udid, UDID_BUF_LEN, "secret_udid") != EOK ||
        strcpy_s(input[0].networkId, NETWORK_ID_BUF_LEN, "nid") != EOK) {
        return;
    }
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.udidAuthorized = false;
    SetConversationQueryMockFlags(&flags);
    DeviceNodeInfo *output = nullptr;
    EXPECT_EQ(ReallocateDeviceInfoArray(input, &output, 1), SOFTBUS_OK);
    ASSERT_TRUE(output != nullptr);
    EXPECT_STREQ(output[0].udid, "");
    SoftBusFree(output);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_001
 * @tc.desc: SendToDeviceNotFound: far field attempted.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "unknown_udid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    EXPECT_NO_FATAL_FAILURE(SendToDeviceNotFound(param, extra));
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_002
 * @tc.desc: SendToDeviceNotFound: not primary user.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = 1;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "unknown_udid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceNotFound(param, extra);
    EXPECT_EQ(ret, SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_004
 * @tc.desc: SendToDeviceFound: near field succeeds (ret==OK) → far field condition short-circuit E2.
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_004, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = 55555;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "near_ok_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.remoteStrRet = SOFTBUS_OK;
    flags.authId = 100;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    EXPECT_EQ(AddAckWaitItem(500, "near_ok_udid", &info), SOFTBUS_OK);
    NodeInfo nodeInfo = MakeOnlineNodeInfo("near_ok_nid", "near_ok_udid");
    SetMockRemoteNodeInfo(&nodeInfo);
    const char *data = "test_data";
    SendParam param = { "near_ok_udid", &info, data, strlen(data) };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_OK);
    RemoveAckWaitItem(500, true);
}

} // namespace OHOS
