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
#include <string>

#include "auth_hichain_sa_monitor_mock.h"
#include "softbus_error_code.h"

#define private   public // NOLINT
#define protected public // NOLINT
#include "auth_hichain_system_ability_monitor.cpp"
#undef protected
#undef private

using namespace testing;
using namespace testing::ext;
using ::testing::Return;

namespace OHOS {
static const int32_t TEST_UNKNOWN_SA_ID = 99999;

class AuthHichainSaMonitorTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void AuthHichainSaMonitorTest::SetUpTestCase() { }

void AuthHichainSaMonitorTest::TearDownTestCase() { }

void AuthHichainSaMonitorTest::SetUp() { }

void AuthHichainSaMonitorTest::TearDown() { }

/*
 * @tc.name: RETRY_REG_TRUST_LISTENER_TEST_001
 * @tc.desc: Verify RetryRegTrustListener completes without fatal error when
 *           RegTrustListenerOnHichainSaStart returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, RETRY_REG_TRUST_LISTENER_TEST_001, TestSize.Level1)
{
    AuthHichainSaMonitorInterfaceMock mocker;
    EXPECT_CALL(mocker, RegTrustListenerOnHichainSaStart).WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(SaEventFwk::RetryRegTrustListener(nullptr));
}

/*
 * @tc.name: RETRY_REG_TRUST_LISTENER_TEST_002
 * @tc.desc: Verify RetryRegTrustListener completes without fatal error when
 *           RegTrustListenerOnHichainSaStart returns an error code
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, RETRY_REG_TRUST_LISTENER_TEST_002, TestSize.Level1)
{
    AuthHichainSaMonitorInterfaceMock mocker;
    EXPECT_CALL(mocker, RegTrustListenerOnHichainSaStart).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_NO_FATAL_FAILURE(SaEventFwk::RetryRegTrustListener(nullptr));
}

/*
 * @tc.name: RETRY_REG_CRED_MGR_TEST_001
 * @tc.desc: Verify RetryRegCredMgr completes without fatal error when
 *           IdServiceRegCredMgr returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, RETRY_REG_CRED_MGR_TEST_001, TestSize.Level1)
{
    AuthHichainSaMonitorInterfaceMock mocker;
    EXPECT_CALL(mocker, IdServiceRegCredMgr).WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(SaEventFwk::RetryRegCredMgr(nullptr));
}

/*
 * @tc.name: RETRY_REG_CRED_MGR_TEST_002
 * @tc.desc: Verify RetryRegCredMgr completes without fatal error when
 *           IdServiceRegCredMgr returns an error code
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, RETRY_REG_CRED_MGR_TEST_002, TestSize.Level1)
{
    AuthHichainSaMonitorInterfaceMock mocker;
    EXPECT_CALL(mocker, IdServiceRegCredMgr).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_NO_FATAL_FAILURE(SaEventFwk::RetryRegCredMgr(nullptr));
}

/*
 * @tc.name: ON_REMOVE_SYSTEM_ABILITY_TEST_001
 * @tc.desc: Verify OnRemoveSystemAbility handles DEVICE_AUTH_SERVICE_ID without crash
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, ON_REMOVE_SYSTEM_ABILITY_TEST_001, TestSize.Level1)
{
    sptr<SaEventFwk::SystemAbilityListener> listener = SaEventFwk::SystemAbilityListener::GetInstance();
    ASSERT_NE(listener, nullptr);
    EXPECT_NO_FATAL_FAILURE(listener->OnRemoveSystemAbility(DEVICE_AUTH_SERVICE_ID, ""));
}

/*
 * @tc.name: ON_REMOVE_SYSTEM_ABILITY_TEST_002
 * @tc.desc: Verify OnRemoveSystemAbility handles unknown saId without crash
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthHichainSaMonitorTest, ON_REMOVE_SYSTEM_ABILITY_TEST_002, TestSize.Level1)
{
    sptr<SaEventFwk::SystemAbilityListener> listener = SaEventFwk::SystemAbilityListener::GetInstance();
    ASSERT_NE(listener, nullptr);
    EXPECT_NO_FATAL_FAILURE(listener->OnRemoveSystemAbility(TEST_UNKNOWN_SA_ID, ""));
    EXPECT_NO_FATAL_FAILURE(listener->OnRemoveSystemAbility(0, ""));
}
} // namespace OHOS
