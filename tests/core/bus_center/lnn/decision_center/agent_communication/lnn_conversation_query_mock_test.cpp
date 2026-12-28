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

#include <cstring>
#include <gtest/gtest.h>
#include <securec.h>
#include <string>

#include "lnn_conversation_query.cpp"
#include "lnn_conversation_query_mock.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;

static constexpr int64_t TEST_ACCOUNT_ID = 100;
static constexpr int64_t TEST_DIFFERENT_ACCOUNT_ID = 999;
static constexpr int32_t TEST_NON_PRIMARY_USER_ID = 1;
static constexpr int32_t TEST_AUTH_ID = 100;
static constexpr int32_t TEST_INVALID_AUTH_ID = -1;
static constexpr uint32_t TEST_MSG_ID = 500;
static constexpr uint32_t TEST_MSG_ID_ALT = 501;
static constexpr uint32_t TEST_MSG_ID_DUP = 900;
static constexpr uint32_t TEST_MSG_ID_DUP2 = 901;
static constexpr uint32_t TEST_LANE_HANDLE = 55555;
static constexpr uint32_t TEST_LANE_HANDLE_ALT = 55556;
static constexpr uint32_t TEST_DEVICE_TYPE_ID = 1;
static constexpr uint32_t TEST_UDID_COUNT = 1;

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

void LnnConversationQueryMockTest::TearDownTestCase() { }

void LnnConversationQueryMockTest::SetUp()
{
    ResetConversationQueryMockFlags();
    SetMockAuthManager(nullptr);
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.clear();
    }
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
    info.feature = (1ULL << BIT_SUPPORT_AGENT_COMMUNICATION) | (1ULL << BIT_DEVICE_CLOUD_CONVERGENCE_CAPABILITY);
    return info;
}

static ConversationBusiness MakeBusiness()
{
    ConversationBusiness info = { };
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    return info;
}

static bool IsRunningProcessStub(const char *bundleName, int32_t userId)
{
    (void)bundleName;
    (void)userId;
    return true;
}

static bool IsExtensionAbilityStub(const char *bundleName, const char *abilityName, int32_t upperLimit)
{
    (void)bundleName;
    (void)abilityName;
    (void)upperLimit;
    return true;
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_001
 * @tc.desc: IsSupportNearField returns true (online + same account + acl + feature)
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
 * @tc.desc: IsSupportNearField returns false (device not online)
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_002, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    EXPECT_FALSE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_003
 * @tc.desc: IsSupportNearField returns false (not same account)
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_SUPPORT_NEAR_FIELD_TEST_003, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = true;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_DIFFERENT_ACCOUNT_ID;
    SetConversationQueryMockFlags(&flags);
    EXPECT_FALSE(IsSupportNearField(&nodeInfo));
}

/*
 * @tc.name: MOCK_IS_SUPPORT_NEAR_FIELD_TEST_004
 * @tc.desc: IsSupportNearField returns false (aclState not ready)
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
 * @tc.desc: SendToDeviceFound: near field supported + onlyNearField=true -> near field attempted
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
    SendParam param = { "mock_nid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_002
 * @tc.desc: SendToDeviceFound: near field supported + onlyNearField=false + far field supported -> far field attempted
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
    flags.dataSliceRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_udid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_003
 * @tc.desc: SendToDeviceFound: near field not supported + onlyNearField + far field supported -> far field blocked
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_003, TestSize.Level1)
{
    NodeInfo nodeInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&nodeInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.onlineState = false;
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_nid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_001
 * @tc.desc: LnnPostConversationData: IsLocalDeviceId true -> SOFTBUS_INVALID_PARAM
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
 * @tc.desc: SendToDeviceFound: near+far not supported + deviceId=udid -> NETWORK_NOT_SUPPORT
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
    SendParam param = { "mock_udid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_007
 * @tc.desc: LnnPostConversationData: device found + AddAckWaitItem fails (duplicate) -> AGENT_BUSY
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
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID_DUP, "dup_udid", &info), SOFTBUS_OK);
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("mock_nid", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_AGENT_BUSY);
    RemoveAckWaitItem(TEST_MSG_ID_DUP, true);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_008
 * @tc.desc: LnnPostConversationData: device not found + AddAckWaitItem fails (duplicate) -> AGENT_BUSY
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_POST_CONVERSATION_DATA_TEST_008, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID_DUP2, "dup_dev", &info), SOFTBUS_OK);
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData("dup_dev", &info, data, strlen(data));
    EXPECT_EQ(ret, SOFTBUS_AGENT_BUSY);
    RemoveAckWaitItem(TEST_MSG_ID_DUP2, true);
}

/*
 * @tc.name: MOCK_LNN_POST_CONVERSATION_DATA_TEST_002
 * @tc.desc: LnnPostConversationData: GenerateMsgId returns 0 -> SOFTBUS_INVALID_PARAM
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
 * @tc.desc: LnnPostConversationData: device found + send succeeds -> WaitForAck path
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
 * @tc.desc: LnnPostConversationData: device not found + far field attempted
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
 * @tc.desc: LnnPostConversationData: device found + onlyNearField=true (networkId as deviceId)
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
 * @tc.desc: LnnPostConversationData: null param -> SOFTBUS_INVALID_PARAM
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
 * @tc.desc: LnnGetTrustedDevices: with mock devices + udidAuthorized=true
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_GET_TRUSTED_DEVICES_TEST_001, TestSize.Level1)
{
    NodeInfo devList[2];
    devList[0] = MakeOnlineNodeInfo("nid_001", "udid_001");
    devList[0].deviceInfo.deviceTypeId = TEST_DEVICE_TYPE_ID;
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
 * @tc.desc: LnnGetTrustedDevices: with mock devices + udidAuthorized=false -> udid cleared
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_GET_TRUSTED_DEVICES_TEST_002, TestSize.Level1)
{
    NodeInfo devList[1];
    devList[0] = MakeOnlineNodeInfo("nid_010", "udid_010");
    devList[0].deviceInfo.deviceTypeId = TEST_DEVICE_TYPE_ID;
    (void)strcpy_s(devList[0].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "DeviceX");

    SetMockRemoteDevInfo(devList, 1);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.isDefaultAccount = false;
    flags.localNum64Ret = SOFTBUS_OK;
    flags.localAccountId = TEST_ACCOUNT_ID;
    flags.udidAuthorized = false;
    flags.getAllDevicesUdidRet = SOFTBUS_OK;
    flags.udidCount = TEST_UDID_COUNT;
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
 * @tc.desc: LnnGetTrustedDevices: null param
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
 * @tc.desc: LnnSendCtrlMsgByNearField: invalid param
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam nullParam = { nullptr, &info, data, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullParam, "nid"), SOFTBUS_INVALID_PARAM);
    SendParam nullNetworkId = { "dev", &info, data, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullNetworkId, nullptr), SOFTBUS_INVALID_PARAM);
    SendParam nullInfo = { "dev", nullptr, data, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullInfo, "nid"), SOFTBUS_INVALID_PARAM);
    SendParam nullDevice = { nullptr, &info, data, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByNearField(nullDevice, "nid"), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_002
 * @tc.desc: LnnSendCtrlMsgByNearField: normal path -> AddSendMsgCache + CreateNearFieldChannel
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.laneManagerNull = true;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_dev", &info, data, strlen(data), 0 };
    int32_t ret = LnnSendCtrlMsgByNearField(param, "mock_nid");
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_001
 * @tc.desc: LnnSendCtrlMsgByFarField: null param
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendParam nullUdid = { "dev", &info, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(nullUdid, nullptr), SOFTBUS_INVALID_PARAM);
    SendParam nullInfo = { "dev", nullptr, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(nullInfo, "udid"), SOFTBUS_INVALID_PARAM);
    SendParam nullData = { "dev", &info, nullptr, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(nullData, "udid"), SOFTBUS_INVALID_PARAM);
    SendParam zeroLen = { "dev", &info, "data", 0, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(zeroLen, "udid"), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_002
 * @tc.desc: LnnSendCtrlMsgByFarField: not primary user -> SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = TEST_NON_PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendParam param = { "dev", &info, "data", 4, 0 };
    int32_t ret = LnnSendCtrlMsgByFarField(param, "mock_udid");
    EXPECT_EQ(ret, SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_003
 * @tc.desc: LnnSendCtrlMsgByFarField: primary user + big msg + DataCompress fails
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_003, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    std::string bigData(MAX_SLICE_LEN + 1, 'a');
    SendParam param = { "dev", &info, bigData.c_str(), static_cast<uint32_t>(bigData.size()), 0 };
    int32_t ret = LnnSendCtrlMsgByFarField(param, "mock_udid");
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_004
 * @tc.desc: LnnSendCtrlMsgByFarField: primary user + small msg (no compress) -> send done
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_TEST_004, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendParam param = { "dev", &info, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(param, "mock_udid"), SOFTBUS_OK);
}

/*
 * @tc.name: MOCK_IS_LOCAL_DEVICE_ID_TEST_001
 * @tc.desc: IsLocalDeviceId: matches local udid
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
 * @tc.desc: IsLocalDeviceId: LnnGetLocalNodeInfoSafe fails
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
 * @tc.desc: OnLaneAllocFail: channel found + cached msg onlyNearField=true -> skip far field
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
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
    SendParam cacheParam = { "alloc_fail_nid", &info, data, strlen(data), 0 };
    EXPECT_EQ(AddSendMsgCache(cacheParam, "alloc_fail_nid"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_002
 * @tc.desc: OnLaneAllocFail: channel found + cached msg onlyNearField=false + far field
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_002, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE_ALT;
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
    SendParam cacheParam2 = { "alloc_fail_udid", &info, data, strlen(data), 0 };
    EXPECT_EQ(AddSendMsgCache(cacheParam2, "alloc_fail_nid2"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE_ALT, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_003
 * @tc.desc: OnLaneAllocFail: deviceId=udid + IsNetworkId=false -> far field via stored deviceId
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_003, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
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
    SendParam cacheParam3 = { "alloc_fail_udid3", &info, data, strlen(data), 0 };
    EXPECT_EQ(AddSendMsgCache(cacheParam3, "alloc_fail_nid3"), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE, -1));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_TEST_004
 * @tc.desc: OnLaneAllocFail: channel not found -> no crash
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_TEST_004, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE, -1));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_001
 * @tc.desc: IsNetworkId: null -> false
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_001, TestSize.Level1)
{
    EXPECT_FALSE(IsNetworkId(nullptr));
}

/*
 * @tc.name: MOCK_IS_NETWORK_ID_TEST_002
 * @tc.desc: IsNetworkId: matches networkId -> true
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
 * @tc.desc: IsNetworkId: udid does not match networkId -> false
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
 * @tc.desc: IsNetworkId: lookup fails -> false
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_NETWORK_ID_TEST_004, TestSize.Level1)
{
    EXPECT_FALSE(IsNetworkId("unknown_device"));
}

/*
 * @tc.name: MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_001
 * @tc.desc: ReallocateDeviceInfoArray: actualCount=0 -> nullptr
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_001, TestSize.Level1)
{
    DeviceNodeInfo input[1] = { };
    DeviceNodeInfo *output = nullptr;
    EXPECT_EQ(ReallocateDeviceInfoArray(input, &output, 0), SOFTBUS_OK);
    EXPECT_EQ(output, nullptr);
}

/*
 * @tc.name: MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_002
 * @tc.desc: ReallocateDeviceInfoArray: udidAuthorized=true -> udid preserved
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_002, TestSize.Level1)
{
    DeviceNodeInfo input[1] = { };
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
 * @tc.desc: ReallocateDeviceInfoArray: udidAuthorized=false -> udid cleared
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_REALLOCATE_DEVICE_INFO_ARRAY_TEST_003, TestSize.Level1)
{
    DeviceNodeInfo input[1] = { };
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
 * @tc.desc: SendToDeviceNotFound: far field attempted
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
    SendParam param = { "unknown_udid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    EXPECT_NO_FATAL_FAILURE(SendToDeviceNotFound(param, extra));
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_002
 * @tc.desc: SendToDeviceNotFound: not primary user
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_NOT_FOUND_TEST_002, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = TEST_NON_PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "unknown_udid", &info, data, strlen(data), 0 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceNotFound(param, extra);
    EXPECT_EQ(ret, SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER);
}

/*
 * @tc.name: MOCK_SEND_TO_DEVICE_FOUND_TEST_004
 * @tc.desc: SendToDeviceFound: near field succeeds (ret==OK) -> far field condition short-circuit
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_SEND_TO_DEVICE_FOUND_TEST_004, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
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
    flags.authId = TEST_AUTH_ID;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID, "mock_udid", &info), SOFTBUS_OK);
    NodeInfo nodeInfo = MakeOnlineNodeInfo("near_ok_nid", "near_ok_udid");
    SetMockRemoteNodeInfo(&nodeInfo);
    const char *data = "test_data";
    SendParam param = { "near_ok_udid", &info, data, strlen(data), 500 };
    LnnEventExtra extra = { 0 };
    int32_t ret = SendToDeviceFound(param, nodeInfo, extra);
    EXPECT_EQ(ret, SOFTBUS_OK);
    RemoveAckWaitItem(TEST_MSG_ID, true);
}


static uint8_t *BuildSyncInfoPayload(const ConversationBusiness *info, const char *data, uint32_t len,
    AckMsgInfo *ackInfo, uint32_t *payloadLen)
{
    CloudMsgOutput output = {nullptr, 0};
    if (PackAndCompressCloudMsg(data, len, info, &output, ackInfo) != SOFTBUS_OK) {
        return nullptr;
    }
    uint32_t total = FRAGMENT_HEADER_LEN + output.packLen;
    uint8_t *payload = static_cast<uint8_t *>(SoftBusCalloc(total));
    uint32_t msgId = (ackInfo != nullptr) ? ackInfo->ackMsgId : 0;
    DataFragmentInfo header = {msgId, output.packLen, 0, output.packLen};
    if (payload != nullptr && WriteFragmentHeader(payload, total, &header) == SOFTBUS_OK &&
        memcpy_s(payload + FRAGMENT_HEADER_LEN, output.packLen, output.packData, output.packLen) == EOK) {
        *payloadLen = total;
    } else {
        SoftBusFree(payload);
        payload = nullptr;
    }
    SoftBusFree(output.packData);
    return payload;
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_HML_NO_CAP_TEST_001
 * @tc.desc: LnnSendCtrlMsgByNearField: HML no capability + networkId input -> sync info channel
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_HML_NO_CAP_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.laneManagerNull = true;
    flags.laneCheckLinkValidRet = SOFTBUS_ERR;
    flags.syncInfoSendRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_nid", &info, data, strlen(data), 0 };
    int32_t ret = LnnSendCtrlMsgByNearField(param, "mock_nid");
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_GT(GetSyncInfoMsgCallCount(), static_cast<uint32_t>(0));
    EXPECT_EQ(GetLastSyncInfoMsgType(), LNN_INFO_TYPE_CONVERSATION);
    EXPECT_STREQ(GetLastSyncInfoMsgNetworkId(), "mock_nid");
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_HML_NO_CAP_TEST_002
 * @tc.desc: LnnSendCtrlMsgByNearField: HML no capability + udid input -> error, leave to far field
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_NEAR_FIELD_HML_NO_CAP_TEST_002, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.laneManagerNull = true;
    flags.laneCheckLinkValidRet = SOFTBUS_ERR;
    flags.syncInfoSendRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_udid", &info, data, strlen(data), 0 };
    uint32_t syncInfoCountBefore = GetSyncInfoMsgCallCount();
    int32_t ret = LnnSendCtrlMsgByNearField(param, "mock_nid");
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
    EXPECT_EQ(GetSyncInfoMsgCallCount(), syncInfoCountBefore);
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_WAKE_NETWORK_ID_TEST_001
 * @tc.desc: OnLaneAllocFail: deviceId=networkId + sync info fail -> wake with sendRet (not 20s timeout)
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_WAKE_NETWORK_ID_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "wake_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    NodeInfo remoteInfo = MakeOnlineNodeInfo("wake_nid", "wake_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.syncInfoSendRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID, "wake_udid", &info), SOFTBUS_OK);
    SendParam cacheParam = { "wake_nid", &info, data, strlen(data), TEST_MSG_ID };
    EXPECT_EQ(AddSendMsgCache(cacheParam, "wake_nid"), SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE, -1));
    EXPECT_EQ(WaitForAck(TEST_MSG_ID), SOFTBUS_ERR);
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_FAIL_WAKE_FAR_FIELD_FAIL_TEST_001
 * @tc.desc: OnLaneAllocFail: sync info and far field both fail -> wake with far field error (not 20s timeout)
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_FAIL_WAKE_FAR_FIELD_FAIL_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE_ALT;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "wake_nid2");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    NodeInfo remoteInfo = MakeOnlineNodeInfo("wake_nid2", "wake_udid2");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.syncInfoSendRet = SOFTBUS_ERR;
    flags.judgeUserRet = TEST_NON_PRIMARY_USER_ID; 
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID_ALT, "wake_udid2", &info), SOFTBUS_OK);
    SendParam cacheParam = { "wake_udid2", &info, data, strlen(data), TEST_MSG_ID_ALT };
    EXPECT_EQ(AddSendMsgCache(cacheParam, "wake_nid2"), SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(OnLaneAllocFail(TEST_LANE_HANDLE_ALT, -1));
    EXPECT_EQ(WaitForAck(TEST_MSG_ID_ALT), SOFTBUS_SOURCE_IS_NOT_PRIMARY_USER);
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_ACK_WAKE_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: received ACK -> wake waiter with peer errCode
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_ACK_WAKE_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    AckMsgInfo ackInfo = {true, TEST_MSG_ID, 12345};
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "", 0, &ackInfo, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID, "mock_udid", &info), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, "mock_nid", payload, payloadLen));
    EXPECT_EQ(WaitForAck(TEST_MSG_ID), 12345);
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_DATA_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: received data -> cache msg + ACK back via sync info
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_DATA_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("mock_nid", "mock_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);

    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, data, strlen(data), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    uint32_t callCountBefore = GetSyncInfoMsgCallCount();
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, "mock_nid", payload, payloadLen));

    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));

    EXPECT_GT(GetSyncInfoMsgCallCount(), callCountBefore);
    EXPECT_EQ(GetLastSyncInfoMsgType(), LNN_INFO_TYPE_CONVERSATION);
    EXPECT_STREQ(GetLastSyncInfoMsgNetworkId(), "mock_nid");

    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_001
 * @tc.desc: OnNearFieldDisconnected: ENHANCED_P2P disconnect -> remove channel node + HML timeout task
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "mock_disconnect_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }

    AuthManager mockAuth;
    (void)memset_s(&mockAuth, sizeof(AuthManager), 0, sizeof(AuthManager));
    (void)strcpy_s(mockAuth.udid, UDID_BUF_LEN, "mock_disconnect_udid");
    SetMockAuthManager(&mockAuth);

    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDisconnected(authHandle));


    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        EXPECT_EQ(g_nearFieldChannelVec.size(), static_cast<size_t>(0));
    }
    SetMockAuthManager(nullptr);
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_002
 * @tc.desc: OnNearFieldDisconnected: non ENHANCED_P2P type -> do nothing
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_002, TestSize.Level1)
{
    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_BLE;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDisconnected(authHandle));
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_003
 * @tc.desc: OnNearFieldDisconnected: auth manager is null -> do nothing
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DISCONNECTED_TEST_003, TestSize.Level1)
{
    SetMockAuthManager(nullptr);
    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDisconnected(authHandle));
}

/*
 * @tc.name: MOCK_CREATE_NEAR_FIELD_CHANNEL_REMOVE_TIMEOUT_TEST_001
 * @tc.desc: CreateNearFieldChannel: lane manager available -> execute RemoveLnnCloudEventPacked for stale timeout
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_CREATE_NEAR_FIELD_CHANNEL_REMOVE_TIMEOUT_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.laneManagerNull = false; 
    flags.laneCheckLinkValidRet = SOFTBUS_ERR; 
    SetConversationQueryMockFlags(&flags);

    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "mock_udid", &info, data, strlen(data), 0 };

    int32_t ret = LnnSendCtrlMsgByNearField(param, "remove_timeout_nid");
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_SUPPORT);
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_SUCCESS_TEST_001
 * @tc.desc: OnLaneAllocSuccess: channel node not found -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_SUCCESS_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnLaneAllocSuccess(TEST_LANE_HANDLE, nullptr));
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_SUCCESS_TEST_002
 * @tc.desc: OnLaneAllocSuccess: channel node exists + send fails -> wake waiter
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_SUCCESS_TEST_002, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE_ALT;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "alloc_success_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }

    NodeInfo remoteInfo = MakeOnlineNodeInfo("alloc_success_nid", "alloc_success_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.authId = TEST_INVALID_AUTH_ID; 
    SetConversationQueryMockFlags(&flags);

    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID_ALT, "alloc_success_udid", &info), SOFTBUS_OK);
    SendParam cacheParam = { "alloc_success_udid", &info, data, strlen(data), TEST_MSG_ID_ALT };
    EXPECT_EQ(AddSendMsgCache(cacheParam, "alloc_success_nid"), SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(OnLaneAllocSuccess(TEST_LANE_HANDLE_ALT, nullptr));
    EXPECT_EQ(WaitForAck(TEST_MSG_ID_ALT), SOFTBUS_INVALID_PARAM); 
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_001
 * @tc.desc: OnRecvCloudQueryInfo: invalid param -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(nullptr, nullptr, 0));
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("udid", nullptr, 10));
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("udid", "data", 0));
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_002
 * @tc.desc: OnRecvCloudQueryInfo: aggregate fail -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_002, TestSize.Level1)
{

    const char *data = "fragment_header_placeholder_data";
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", data, strlen(data)));
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_003
 * @tc.desc: OnRecvCloudQueryInfo: aggregate OK but unpack fail -> free assembled buffer, safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_003, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    SetConversationQueryMockFlags(&flags);

    uint8_t badData[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {801, 8, 0, 8};
    WriteFragmentHeader(badData, sizeof(badData), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", reinterpret_cast<const char *>(badData),
        sizeof(badData)));
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_004
 * @tc.desc: OnRecvCloudQueryInfo: far field data message full chain -> replay + primary user + deliver + ACK
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_004, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("ff_nid", "ff_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    flags.judgeUserRet = PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);

    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "ff_test_data", strlen("ff_test_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", reinterpret_cast<const char *>(payload), payloadLen));

    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));
    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_005
 * @tc.desc: OnRecvCloudQueryInfo: far field data message replay -> drop without delivery
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_005, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("ff_nid", "ff_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID_ALT;
    flags.judgeUserRet = PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "ff_replay_data", strlen("ff_replay_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);


    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", reinterpret_cast<const char *>(payload), payloadLen));
    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));
    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();


    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", reinterpret_cast<const char *>(payload), payloadLen));
    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(0));
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_006
 * @tc.desc: OnRecvCloudQueryInfo: non-primary user -> far field error ACK, no delivery
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_FAR_FIELD_TEST_006, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("ff_nid", "ff_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    flags.judgeUserRet = TEST_NON_PRIMARY_USER_ID; 
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "ff_primary_user_data",
        strlen("ff_primary_user_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_udid", reinterpret_cast<const char *>(payload), payloadLen));

    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(0));
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_NODE_LOOKUP_FAIL_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: node lookup fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_NODE_LOOKUP_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    uint8_t data[FRAGMENT_HEADER_LEN] = {0};
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "lookup_fail_nid", data, FRAGMENT_HEADER_LEN));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_ACL_FAIL_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: ACL not writable -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_ACL_FAIL_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("acl_fail_nid", "acl_fail_udid");
    remoteInfo.aclState = ACL_WRITE_DEFAULT;
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    uint8_t data[FRAGMENT_HEADER_LEN] = {0};
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "acl_fail_nid", data, FRAGMENT_HEADER_LEN));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_INVALID_FRAGMENT_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: fragment header validation fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_INVALID_FRAGMENT_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("frag_fail_nid", "frag_fail_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);

    uint8_t data[FRAGMENT_HEADER_LEN] = {0};
    DataFragmentInfo header = {901, 100, 0, 100};
    WriteFragmentHeader(data, sizeof(data), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "frag_fail_nid", data, sizeof(data)));
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DISCONNECTED_LOOKUP_FAIL_TEST_001
 * @tc.desc: OnNearFieldDisconnected: networkId lookup fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DISCONNECTED_LOOKUP_FAIL_TEST_001, TestSize.Level1)
{

    SetMockAuthManager(nullptr);
    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDisconnected(authHandle));
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DISCONNECTED_NO_CHANNEL_TEST_001
 * @tc.desc: OnNearFieldDisconnected: channel not found -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DISCONNECTED_NO_CHANNEL_TEST_001, TestSize.Level1)
{
    AuthManager mockAuth;
    (void)memset_s(&mockAuth, sizeof(AuthManager), 0, sizeof(AuthManager));
    (void)strcpy_s(mockAuth.udid, UDID_BUF_LEN, "no_channel_udid");
    SetMockAuthManager(&mockAuth);

    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDisconnected(authHandle));
    SetMockAuthManager(nullptr);
}

/*
 * @tc.name: MOCK_DELIVER_MSG_TO_BUSINESS_LISTENER_PATH_TEST_001
 * @tc.desc: DeliverMsgToBusiness: process exists but no listener registered -> cache msg
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_DELIVER_MSG_TO_BUSINESS_LISTENER_PATH_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("deliver_nid", "deliver_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    SetConversationQueryMockFlags(&flags);

    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.isRunningProcess = IsRunningProcessStub;
    g_adapterLoader.isExtensionAbility = IsExtensionAbilityStub;


    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "deliver_test_data",
        strlen("deliver_test_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "deliver_nid", payload, payloadLen));

    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));
    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_DELIVER_MSG_TO_BUSINESS_NOTIFY_PATH_TEST_001
 * @tc.desc: DeliverMsgToBusiness: process exists + listener registered -> direct notify
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_DELIVER_MSG_TO_BUSINESS_NOTIFY_PATH_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("notify_nid", "notify_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID_ALT;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.isRunningProcess = IsRunningProcessStub;
    g_adapterLoader.isExtensionAbility = IsExtensionAbilityStub;

    ConversationBusiness info = MakeBusiness();

    EXPECT_EQ(LnnRegisterConversationListener(&info), SOFTBUS_OK);
    uint32_t recvCountBefore = GetOnRecvMsgCallCount();

    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "notify_test_data",
        strlen("notify_test_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "notify_nid", payload, payloadLen));

    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(0));
    EXPECT_GT(GetOnRecvMsgCallCount(), recvCountBefore);

    LnnUnregisterConversationListener(&info);
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_IS_REPLAY_MSG_LOOKUP_FAIL_TEST_001
 * @tc.desc: IsReplayMsg: node lookup fails -> fail-open return non-replay
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_IS_REPLAY_MSG_LOOKUP_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);

    EXPECT_FALSE(IsReplayMsg("replay_fail_nid", TEST_MSG_ID));
}

/*
 * @tc.name: MOCK_PROCESS_NEAR_FIELD_EMPTY_MSG_TEST_001
 * @tc.desc: ProcessNearFieldUnpackedMsg: empty message -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_NEAR_FIELD_EMPTY_MSG_TEST_001, TestSize.Level1)
{
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));

    result.isAckMsg = false;
    result.msg = nullptr;
    result.msgLen = 0;
    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldUnpackedMsg("empty_msg_nid",
        CONVERSATION_NEAR_FIELD_SYNC_INFO, 999, &result));
    FreeUnpackedMsg(&result);
}

/*
 * @tc.name: MOCK_ON_NEAR_FIELD_DATA_RECV_NULL_AUTH_TEST_001
 * @tc.desc: OnNearFieldDataRecv: auth manager is null -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_NEAR_FIELD_DATA_RECV_NULL_AUTH_TEST_001, TestSize.Level1)
{
    SetMockAuthManager(nullptr);
    AuthTransData data = { 0 };
    data.module = MODULE_AGENT_COMMUNICATION;
    data.len = FRAGMENT_HEADER_LEN + 8;
    uint8_t buf[FRAGMENT_HEADER_LEN + 8] = {0};
    data.data = buf;
    AuthHandle authHandle = { 0 };
    authHandle.authId = TEST_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(OnNearFieldDataRecv(authHandle, &data));
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_LEN_EXCEED_TEST_001
 * @tc.desc: LnnSendCtrlMsgByFarField: len exceeds COMMUNICATION_DATA_MAX_LEN -> invalid param
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_FAR_FIELD_LEN_EXCEED_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.judgeUserRet = PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendParam param = { "dev", &info, "data", COMMUNICATION_DATA_MAX_LEN + 1, 0 };
    EXPECT_EQ(LnnSendCtrlMsgByFarField(param, "mock_udid"), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_INVALID_PARAM_TEST_001
 * @tc.desc: LnnSendCtrlMsgBySyncInfo: null networkId / null info / null data / zero len / oversize len
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_INVALID_PARAM_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    SendParam validParam = { "dev", &info, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(validParam, nullptr), SOFTBUS_INVALID_PARAM);
    SendParam nullInfo = { "dev", nullptr, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(nullInfo, "mock_nid"), SOFTBUS_INVALID_PARAM);
    SendParam nullData = { "dev", &info, nullptr, 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(nullData, "mock_nid"), SOFTBUS_INVALID_PARAM);
    SendParam zeroLen = { "dev", &info, "data", 0, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(zeroLen, "mock_nid"), SOFTBUS_INVALID_PARAM);
    SendParam bigLen = { "dev", &info, "data", COMMUNICATION_DATA_MAX_LEN + 1, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(bigLen, "mock_nid"), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_COMPRESS_FAIL_TEST_001
 * @tc.desc: LnnSendCtrlMsgBySyncInfo: big msg + compress fails -> return compress error
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_COMPRESS_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.dataCompressRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    std::string bigData(MAX_SLICE_LEN + 1, 'a');
    SendParam param = { "dev", &info, bigData.c_str(), static_cast<uint32_t>(bigData.size()), 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(param, "mock_nid"), SOFTBUS_ERR);
}

/*
 * @tc.name: MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_FRAGMENT_FAIL_TEST_001
 * @tc.desc: LnnSendCtrlMsgBySyncInfo: fragment header write fails -> return mem error
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_LNN_SEND_CTRL_MSG_BY_SYNC_INFO_FRAGMENT_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.fragmentWriteRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    ConversationBusiness info = MakeBusiness();
    SendParam param = { "dev", &info, "data", 4, 0 };
    EXPECT_EQ(LnnSendCtrlMsgBySyncInfo(param, "mock_nid"), SOFTBUS_MEM_ERR);
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_NON_PRIMARY_FRESH_TEST_001
 * @tc.desc: OnRecvCloudQueryInfo: non-primary user (fresh device) -> primary user ack sent, no delivery
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_NON_PRIMARY_FRESH_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("ff2_nid", "ff2_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID_DUP;
    flags.judgeUserRet = TEST_NON_PRIMARY_USER_ID;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "ff2_data", strlen("ff2_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff2_udid", reinterpret_cast<const char *>(payload), payloadLen));
    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(0));
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_PROCESS_EMPTY_MSG_SECOND_COND_TEST_001
 * @tc.desc: ProcessNearFieldUnpackedMsg/ProcessFarFieldReceivedMsg: non-null msg with zero len -> empty message
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_EMPTY_MSG_SECOND_COND_TEST_001, TestSize.Level1)
{
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    result.isAckMsg = false;
    result.msg = "x";
    result.msgLen = 0;
    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldUnpackedMsg("empty2_nid",
        CONVERSATION_NEAR_FIELD_SYNC_INFO, 998, &result));
    EXPECT_NO_FATAL_FAILURE(ProcessFarFieldReceivedMsg("empty2_udid", 999, &result));
}

/*
 * @tc.name: MOCK_PROCESS_NEAR_FIELD_REPLAY_TEST_001
 * @tc.desc: ProcessNearFieldUnpackedMsg: same networkId + msgId twice -> replay drop on second receive
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_NEAR_FIELD_REPLAY_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("replay_nf_nid", "replay_nf_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    result.isAckMsg = false;
    result.msg = "replay_data";
    result.msgLen = strlen("replay_data");

    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldUnpackedMsg("replay_nf_nid",
        CONVERSATION_NEAR_FIELD_SYNC_INFO, TEST_MSG_ID_DUP2, &result));
    size_t cacheSize = g_recvMsgCacheVec.size();
    EXPECT_GT(cacheSize, static_cast<size_t>(0));

    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldUnpackedMsg("replay_nf_nid",
        CONVERSATION_NEAR_FIELD_SYNC_INFO, TEST_MSG_ID_DUP2, &result));
    EXPECT_EQ(g_recvMsgCacheVec.size(), cacheSize);

    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
}

/*
 * @tc.name: MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_WIFI_DIRECT_TEST_001
 * @tc.desc: ProcessNearFieldReceivedData: full chain + WIFI_DIRECT channel -> ack back by SendNearFieldMsg
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_WIFI_DIRECT_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("nf_recv_nid", "nf_recv_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.remoteStrRet = SOFTBUS_OK;
    flags.authId = TEST_AUTH_ID;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, "nf_data", strlen("nf_data"), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    AuthTransData data = { 0 };
    data.module = MODULE_AGENT_COMMUNICATION;
    data.len = payloadLen;
    data.data = payload;
    DataFragmentInfo header = { 0 };
    ASSERT_EQ(ParseFragmentHeader(payload, payloadLen, &header), SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldReceivedData("nf_recv_nid", &data, &header));
    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));

    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_UNPACK_FAIL_TEST_001
 * @tc.desc: ProcessNearFieldReceivedData: payload unpack fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_UNPACK_FAIL_TEST_001, TestSize.Level1)
{
    uint8_t badData[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {702, 8, 0, 8};
    WriteFragmentHeader(badData, sizeof(badData), &header);

    AuthTransData data = { 0 };
    data.module = MODULE_AGENT_COMMUNICATION;
    data.len = sizeof(badData);
    data.data = badData;
    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldReceivedData("nf_unpack_fail_nid", &data, &header));
}

/*
 * @tc.name: MOCK_PROCESS_FAR_FIELD_ACK_MSG_TEST_001
 * @tc.desc: ProcessFarFieldReceivedMsg: received far field ACK -> wake waiter with peer errCode
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_FAR_FIELD_ACK_MSG_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    result.isAckMsg = true;
    result.errCode = 4321;

    EXPECT_EQ(AddAckWaitItem(TEST_MSG_ID_DUP, "ff_ack_udid", &info), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(ProcessFarFieldReceivedMsg("ff_ack_udid", TEST_MSG_ID_DUP, &result));
    EXPECT_EQ(WaitForAck(TEST_MSG_ID_DUP), 4321);
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_UNPACK_FAIL_TEST_001
 * @tc.desc: OnRecvCloudQueryInfo: aggregate complete but payload unpack fails -> free assembled buffer
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_UNPACK_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    SetConversationQueryMockFlags(&flags);

    uint8_t badData[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {701, 8, 0, 8};
    WriteFragmentHeader(badData, sizeof(badData), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ff_unpack_udid", reinterpret_cast<const char *>(badData),
        sizeof(badData)));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_COMPRESSED_MSG_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: compressed payload -> decompress buffer ownership released
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_COMPRESSED_MSG_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("comp_nid", "comp_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.dataCompressRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    g_adapterLoader.handle = reinterpret_cast<void *>(1);
    g_adapterLoader.startAbility = nullptr;
    g_adapterLoader.isRunningProcess = nullptr;
    g_adapterLoader.isExtensionAbility = nullptr;

    ConversationBusiness info = MakeBusiness();
    std::string bigData(MAX_SLICE_LEN + 1, 'b');
    uint32_t payloadLen = 0;
    uint8_t *payload = BuildSyncInfoPayload(&info, bigData.c_str(),
        static_cast<uint32_t>(bigData.size()), nullptr, &payloadLen);
    ASSERT_NE(payload, nullptr);

    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, "comp_nid", payload, payloadLen));
    EXPECT_EQ(g_recvMsgCacheVec.size(), static_cast<size_t>(1));

    for (auto &item : g_recvMsgCacheVec) {
        SoftBusFree(item.data);
    }
    g_recvMsgCacheVec.clear();
    g_adapterLoader.handle = nullptr;
    SoftBusFree(payload);
}

/*
 * @tc.name: MOCK_ON_LANE_ALLOC_SUCCESS_SEND_OK_TEST_001
 * @tc.desc: OnLaneAllocSuccess: mixed cache entries -> matched one sent OK, mismatched one kept
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_LANE_ALLOC_SUCCESS_SEND_OK_TEST_001, TestSize.Level1)
{
    NearFieldChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(channelInfo), 0, sizeof(channelInfo));
    channelInfo.laneHandle = TEST_LANE_HANDLE;
    (void)strcpy_s(channelInfo.networkId, NETWORK_ID_BUF_LEN, "alloc_ok_nid");
    {
        std::unique_lock<std::mutex> lock(g_nearFieldChannelLock);
        g_nearFieldChannelVec.push_back(channelInfo);
    }
    NodeInfo remoteInfo = MakeOnlineNodeInfo("alloc_ok_nid", "alloc_ok_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.remoteStrRet = SOFTBUS_OK;
    flags.authId = TEST_AUTH_ID;
    SetConversationQueryMockFlags(&flags);

    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam matchParam = { "alloc_ok_udid", &info, data, strlen(data), 601 };
    EXPECT_EQ(AddSendMsgCache(matchParam, "alloc_ok_nid"), SOFTBUS_OK);
    SendParam mismatchParam = { "other_udid", &info, data, strlen(data), 602 };
    EXPECT_EQ(AddSendMsgCache(mismatchParam, "other_nid"), SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(OnLaneAllocSuccess(TEST_LANE_HANDLE, nullptr));

    {
        std::unique_lock<std::mutex> lock(g_sendMsgCacheLock);
        EXPECT_EQ(g_sendMsgCacheVec.size(), static_cast<size_t>(1));
        for (auto &item : g_sendMsgCacheVec) {
            SoftBusFree(item.data);
        }
        g_sendMsgCacheVec.clear();
    }
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_PARAM_INVALID_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: null networkId / null msg / short len -> invalid param return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_PARAM_INVALID_TEST_001, TestSize.Level1)
{
    uint8_t data[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {401, 8, 0, 8};
    WriteFragmentHeader(data, sizeof(data), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, nullptr, data, sizeof(data)));
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, "param_nid", nullptr,
        sizeof(data)));
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, "param_nid", data,
        FRAGMENT_HEADER_LEN - 1));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_UNPACK_FAIL_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: valid fragment header but payload unpack fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_UNPACK_FAIL_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("sync_unpack_nid", "sync_unpack_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);

    uint8_t data[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {601, 8, 0, 8};
    WriteFragmentHeader(data, sizeof(data), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "sync_unpack_nid", data, sizeof(data)));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_PARSE_HEADER_FAIL_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: fragment header parse fails -> safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_PARSE_HEADER_FAIL_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("parse_fail_nid", "parse_fail_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    flags.fragmentParseRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);

    uint8_t data[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {501, 8, 0, 8};
    WriteFragmentHeader(data, sizeof(data), &header);
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "parse_fail_nid", data, sizeof(data)));
}

/*
 * @tc.name: MOCK_INIT_CONVERSATION_QUERY_TEST_001
 * @tc.desc: InitConversationQuery: reg auth trans listener fail -> early return; all OK -> success
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_INIT_CONVERSATION_QUERY_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.regAuthTransRet = SOFTBUS_ERR;
    SetConversationQueryMockFlags(&flags);
    EXPECT_EQ(InitConversationQuery(), SOFTBUS_ERR);

    flags.regAuthTransRet = SOFTBUS_OK;
    flags.regSyncInfoHandlerRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);
    EXPECT_EQ(InitConversationQuery(), SOFTBUS_OK);
    DeinitConversationQuery();
}

/*
 * @tc.name: MOCK_PROCESS_FAR_FIELD_NULL_MSG_TEST_001
 * @tc.desc: ProcessFarFieldReceivedMsg: null msg -> empty message return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_FAR_FIELD_NULL_MSG_TEST_001, TestSize.Level1)
{
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    result.isAckMsg = false;
    result.msg = nullptr;
    result.msgLen = 0;
    EXPECT_NO_FATAL_FAILURE(ProcessFarFieldReceivedMsg("null_msg_udid", 702, &result));
}

/*
 * @tc.name: MOCK_EXTRACT_SEND_MSG_CACHE_CHANNEL_MISMATCH_TEST_001
 * @tc.desc: ExtractSendMsgCache: channel mismatch -> skip cached entry
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_EXTRACT_SEND_MSG_CACHE_CHANNEL_MISMATCH_TEST_001, TestSize.Level1)
{
    ConversationBusiness info = MakeBusiness();
    const char *data = "test_data";
    SendParam param = { "chan_udid", &info, data, strlen(data), 701 };
    EXPECT_EQ(AddSendMsgCache(param, "chan_nid"), SOFTBUS_OK);

    std::vector<CloudQueryMsgCache> msgsToSend =
        ExtractSendMsgCache("chan_nid", CONVERSATION_NEAR_FIELD_SYNC_INFO);
    EXPECT_EQ(msgsToSend.size(), static_cast<size_t>(0));

    {
        std::unique_lock<std::mutex> lock(g_sendMsgCacheLock);
        EXPECT_EQ(g_sendMsgCacheVec.size(), static_cast<size_t>(1));
        for (auto &item : g_sendMsgCacheVec) {
            SoftBusFree(item.data);
        }
        g_sendMsgCacheVec.clear();
    }
}

/*
 * @tc.name: MOCK_ON_RECV_CLOUD_QUERY_INFO_UNPACK_VERSION_FAIL_TEST_001
 * @tc.desc: OnRecvCloudQueryInfo: unsupported version byte -> unpack fail, free assembled buffer
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_CLOUD_QUERY_INFO_UNPACK_VERSION_FAIL_TEST_001, TestSize.Level1)
{
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.aggregateComplete = true;
    flags.aggregateMsgId = TEST_MSG_ID;
    SetConversationQueryMockFlags(&flags);

    uint8_t badData[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {801, 8, 0, 8};
    WriteFragmentHeader(badData, sizeof(badData), &header);
    badData[FRAGMENT_HEADER_LEN] = 0x01;
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo("ver_udid", reinterpret_cast<const char *>(badData),
        sizeof(badData)));
}

/*
 * @tc.name: MOCK_ON_RECV_SYNC_INFO_UNPACK_VERSION_FAIL_TEST_001
 * @tc.desc: OnRecvConversationSyncInfo: unsupported version byte -> unpack fail, safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_ON_RECV_SYNC_INFO_UNPACK_VERSION_FAIL_TEST_001, TestSize.Level1)
{
    NodeInfo remoteInfo = MakeOnlineNodeInfo("ver_sync_nid", "ver_sync_udid");
    SetMockRemoteNodeInfo(&remoteInfo);
    ConversationQueryMockFlags flags = GetConversationQueryMockFlags();
    flags.remoteNodeInfoRet = SOFTBUS_OK;
    SetConversationQueryMockFlags(&flags);

    uint8_t data[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {802, 8, 0, 8};
    WriteFragmentHeader(data, sizeof(data), &header);
    data[FRAGMENT_HEADER_LEN] = 0x01;
    EXPECT_NO_FATAL_FAILURE(OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION,
        "ver_sync_nid", data, sizeof(data)));
}

/*
 * @tc.name: MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_UNPACK_VERSION_FAIL_TEST_001
 * @tc.desc: ProcessNearFieldReceivedData: unsupported version byte -> unpack fail, safe return
 * @tc.type: FUNC
 */
HWTEST_F(LnnConversationQueryMockTest, MOCK_PROCESS_NEAR_FIELD_RECEIVED_DATA_UNPACK_VERSION_FAIL_TEST_001,
    TestSize.Level1)
{
    uint8_t badData[FRAGMENT_HEADER_LEN + 8] = {0};
    DataFragmentInfo header = {803, 8, 0, 8};
    WriteFragmentHeader(badData, sizeof(badData), &header);
    badData[FRAGMENT_HEADER_LEN] = 0x01;

    AuthTransData data = { 0 };
    data.module = MODULE_AGENT_COMMUNICATION;
    data.len = sizeof(badData);
    data.data = badData;
    EXPECT_NO_FATAL_FAILURE(ProcessNearFieldReceivedData("ver_nf_nid", &data, &header));
}

} // namespace OHOS
