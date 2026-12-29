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
#include <securec.h>
#include <cstring>

#include "lnn_conversation_query.h"
#include "softbus_agent_communication.h"
#include "softbus_error_code.h"
 
namespace OHOS {
using namespace testing;
using namespace testing::ext;
 
class LnnConversationQueryTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};
 
void LnnConversationQueryTest::SetUpTestCase() { }
 
void LnnConversationQueryTest::TearDownTestCase() { }
 
void LnnConversationQueryTest::SetUp() { }
 
void LnnConversationQueryTest::TearDown() { }
 
/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_001
 * @tc.desc: test OnRecvCloudQueryInfo with null parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(nullptr, nullptr, 0));
}
 
/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_002
 * @tc.desc: test OnRecvCloudQueryInfo with valid udid but null data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_TEST_002, TestSize.Level1)
{
    const char *udid = "test_udid";
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(udid, nullptr, 0));
}
 
/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_003
 * @tc.desc: test OnRecvCloudQueryInfo with valid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_TEST_003, TestSize.Level1)
{
    const char *udid = "test_udid";
    const char *data = "test_data";
    uint32_t length = strlen(data);
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(udid, data, length));
}
 
/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_TEST_001
 * @tc.desc: test LnnGetTrustedDevices with null parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_TEST_001, TestSize.Level1)
{
    int32_t nums = 0;
    int32_t ret = LnnGetTrustedDevices(nullptr, &nums);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_TEST_002
 * @tc.desc: test LnnGetTrustedDevices with null nums.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_TEST_002, TestSize.Level1)
{
    DeviceNodeInfo *info = nullptr;
    int32_t ret = LnnGetTrustedDevices(&info, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_TEST_003
 * @tc.desc: test LnnGetTrustedDevices when no remote devices available
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_TEST_003, TestSize.Level1)
{
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_TEST_004
 * @tc.desc: test LnnGetTrustedDevices multipe calls should not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_TEST_004, TestSize.Level1)
{
    for (int32_t i = 0; i < 3; ++i) {
        DeviceNodeInfo *info = nullptr;
        int32_t nums = 0;
        EXPECT_NO_FATAL_FAILURE(LnnGetTrustedDevices(&info, &nums));
    }
}

/*
 * @tc.name: LNN_CONVERSATION_REGISTER_LISTENER_TEST_001
 * @tc.desc: test LnnRegisterConversationListener with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_CONVERSATION_REGISTER_LISTENER_TEST_001, TestSize.Level1)
{
    int32_t ret = LnnRegisterConversationListener(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: LNN_CONVERSATION_REMOVE_LISTENER_TEST_001
 * @tc.desc: test LnnUnregisterConversationListener with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_CONVERSATION_REMOVE_LISTENER_TEST_001, TestSize.Level1)
{
    int32_t ret = LnnUnregisterConversationListener(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: LNN_CONVERSATION_POST_TEST_001
 * @tc.desc: test LnnPostConversationData with null networkId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_CONVERSATION_POST_TEST_001, TestSize.Level1)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData(nullptr, &info, data, strlen(data));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: LNN_CONVERSATION_POST_TEST_002
 * @tc.desc: test LnnPostConversationData with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_CONVERSATION_POST_TEST_002, TestSize.Level1)
{
    const char *networkId = "test_network_id";
    const char *data = "test_data";
    int32_t ret = LnnPostConversationData(networkId, nullptr, data, strlen(data));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: LNN_CONVERSATION_POST_TEST_003
 * @tc.desc: test LnnPostConversationData with null data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_CONVERSATION_POST_TEST_003, TestSize.Level1)
{
    const char *networkId = "test_network_id";
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    int32_t ret = LnnPostConversationData(networkId, &info, nullptr, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}
 
/*
 * @tc.name: DESTORY_NEAR_FIELD_CHANNEL_TEST_001
 * @tc.desc: test DestroyNearFieldChannel with null udid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, DESTORY_NEAR_FIELD_CHANNEL_TEST_001, TestSize.Level1)
{
    int32_t ret = DestroyNearFieldChannel(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_004
 * @tc.desc: test OnRecvCloudQueryInfo with null udid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_NULL_UDID_TEST, TestSize.Level1)
{
    const char *data = "test_data";
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(nullptr, data, strlen(data)));
}

/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_005
 * @tc.desc: test OnRecvCloudQueryInfo with null data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_NULL_DATA_TEST, TestSize.Level1)
{
    const char *udid = "test_udid";
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(udid, nullptr, 10));
}

/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_006
 * @tc.desc: test OnRecvCloudQueryInfo with zero length.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_ZERO_LENGTH_TEST, TestSize.Level1)
{
    const char *udid = "test_udid";
    const char *data = "test_data";
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(udid, data, 0));
}

/*
 * @tc.name: ON_RECV_CLOUD_QUERY_INFO_TEST_007
 * @tc.desc: test OnRecvCloudQueryInfo with all null params.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, ON_RECV_CLOUD_QUERY_INFO_ALL_NULL_TEST, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnRecvCloudQueryInfo(nullptr, nullptr, 0));
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_AFTER_INIT_TEST_001
 * @tc.desc: test LnnGetTrustedDevices filter path with cache fallback.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_AFTER_INIT_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    EXPECT_NE(SOFTBUS_OK, ret);
    EXPECT_EQ(info, nullptr);
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_AFTER_INIT_TEST_002
 * @tc.desc: test LnnGetTrustedDevices called multiple time.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_AFTER_INIT_TEST_002, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    for (int32_t i = 0; i < 5; ++i) {
        DeviceNodeInfo *info = nullptr;
        int32_t nums = 0;
        EXPECT_NO_FATAL_FAILURE(LnnGetTrustedDevices(&info, &nums));
    }
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_NULL_PARAM_TEST_001
 * @tc.desc: test LnnGetTrustedDevices with null info pointer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_NULL_PARAM_TEST_001, TestSize.Level1)
{
    int32_t nums = 0;
    EXPECT_EQ(LnnGetTrustedDevices(nullptr, &nums), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_NULL_PARAM_TEST_002
 * @tc.desc: test LnnGetTrustedDevices with null nums pointer.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_NULL_PARAM_TEST_002, TestSize.Level1)
{
    DeviceNodeInfo *info = nullptr;
    EXPECT_EQ(LnnGetTrustedDevices(&info, nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_WITHOUT_INIT_TEST_001
 * @tc.desc: test LnnGetTrustedDevices without init, should fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_WITHOUT_INIT_TEST_001, TestSize.Level1)
{
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    EXPECT_NE(LnnGetTrustedDevices(&info, &nums), SOFTBUS_OK);
}

/*
 * @tc.name: LNN_GET_TRUSTED_DEVICES_WITH_INIT_TEST_001
 * @tc.desc: test LnnGetTrustedDevices after init, verify udid field behavior.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_GET_TRUSTED_DEVICES_WITH_INIT_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    if (ret == SOFTBUS_OK && info != nullptr && nums > 0) {
        for (int32_t i = 0; i < nums; i++) {
            EXPECT_STRNE(info[i].networkId, "");
        }
    }
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_001
 * @tc.desc: test LnnPostConversationData with null deviceId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_001, TestSize.Level1)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    const char *data = "test";
    EXPECT_EQ(LnnPostConversationData(nullptr, &info, data, strlen(data)), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_002
 * @tc.desc: test LnnPostConversationData with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_002, TestSize.Level1)
{
    const char *deviceId = "test_device_id";
    const char *data = "test";
    EXPECT_EQ(LnnPostConversationData(deviceId, nullptr, data, strlen(data)), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_003
 * @tc.desc: test LnnPostConversationData with null data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_POST_CONVERSATION_DATA_NULL_PARAM_TEST_003, TestSize.Level1)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    EXPECT_EQ(LnnPostConversationData("test_device", &info, nullptr, 10), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_POST_CONVERSATION_DATA_ZERO_LEN_TEST_001
 * @tc.desc: test LnnPostConversationData with zero length data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_POST_CONVERSATION_DATA_ZERO_LEN_TEST_001, TestSize.Level1)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    const char *data = "test";
    EXPECT_EQ(LnnPostConversationData("test_device", &info, data, 0), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_POST_CONVERSATION_DATA_OVER_LEN_TEST_001
 * @tc.desc: test LnnPostConversationData with data length exceeding max.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_POST_CONVERSATION_DATA_OVER_LEN_TEST_001, TestSize.Level1)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    const char *data = "test";
    EXPECT_EQ(LnnPostConversationData("test_device", &info, data, COMMUNICATION_DATA_MAX_LEN + 1),
        SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_REGISTER_CONVERSATION_LISTENER_NULL_PARAM_TEST_001
 * @tc.desc: test LnnRegisterConversationListener with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_REGISTER_CONVERSATION_LISTENER_NULL_PARAM_TEST_001, TestSize.Level1)
{
    EXPECT_EQ(LnnRegisterConversationListener(nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_REGISTER_CONVERSATION_LISTENER_TEST_001
 * @tc.desc: test LnnRegisterConversationListener with valid info after init.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_REGISTER_CONVERSATION_LISTENER_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.bundle");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "TestAbility");
    EXPECT_NO_FATAL_FAILURE(LnnRegisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_REGISTER_CONVERSATION_LISTENER_DUPLICATE_TEST_001
 * @tc.desc: test LnnRegisterConversationListener with duplicate registration.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_REGISTER_CONVERSATION_LISTENER_DUPLICATE_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.dup");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "DupAbility");
    EXPECT_NO_FATAL_FAILURE(LnnRegisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(LnnRegisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_UNREGISTER_CONVERSATION_LISTENER_NULL_PARAM_TEST_001
 * @tc.desc: test LnnUnregisterConversationListener with null info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_UNREGISTER_CONVERSATION_LISTENER_NULL_PARAM_TEST_001, TestSize.Level1)
{
    EXPECT_EQ(LnnUnregisterConversationListener(nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: LNN_UNREGISTER_CONVERSATION_LISTENER_TEST_001
 * @tc.desc: test LnnUnregisterConversationListener after register.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_UNREGISTER_CONVERSATION_LISTENER_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.unreg");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "UnregAbility");
    EXPECT_NO_FATAL_FAILURE(LnnRegisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(LnnUnregisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}

/*
 * @tc.name: LNN_UNREGISTER_CONVERSATION_LISTENER_NOT_REGISTERED_TEST_001
 * @tc.desc: test LnnUnregisterConversationListener without prior registration.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LnnConversationQueryTest, LNN_UNREGISTER_CONVERSATION_LISTENER_NOT_REGISTERED_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(InitConversationQuery());
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "com.test.notreg");
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, "NotregAbility");
    EXPECT_NO_FATAL_FAILURE(LnnUnregisterConversationListener(&info));
    EXPECT_NO_FATAL_FAILURE(DeinitConversationQuery());
}
} // namespace OHOS