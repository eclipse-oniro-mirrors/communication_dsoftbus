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

#include "parameter_mock.h"
#include "ability_adapter.cpp"

using namespace testing::ext;
using testing::_;
using testing::NiceMock;
using testing::Return;

namespace OHOS {
class AbilityAdapterTest : public testing::Test {
public:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }

    void SetUp() override { }

    void TearDown() override { }
};

/*
 * @tc.name: IsMultiScreenDevice001
 * @tc.desc: model is "SPN-w29", prefix matches SPN, expect true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice001, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelSPN);
    EXPECT_EQ(true, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice002
 * @tc.desc: model is "SZY-100", prefix matches SZY, expect true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice002, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelSZY);
    EXPECT_EQ(true, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice003
 * @tc.desc: model is "ABC123", no prefix match, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice003, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelOther);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice004
 * @tc.desc: model is empty string, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice004, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelFail);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice005
 * @tc.desc: GetProductModel returns nullptr, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice005, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelNull);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: StartAbility001
 * @tc.desc: invalid params return SOFTBUS_INVALID_PARAM,
 *           valid params return SOFTBUS_PERMISSION_DENIED (no system services in test env)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbility001, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, "MainAbility", 100));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility("com.test.bundle", nullptr, 100));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility("com.test.bundle", "MainAbility", -1));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, nullptr, -1));
    EXPECT_EQ(SOFTBUS_PERMISSION_DENIED, StartAbility("com.test.bundle", "MainAbility", 100));
}

/*
 * @tc.name: IsMultiScreenDevice006
 * @tc.desc: model is "SPN", exact 3-char prefix match, expect true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice006, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelSPNExact);
    EXPECT_EQ(true, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice007
 * @tc.desc: model is "SZY", exact 3-char prefix match, expect true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice007, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelSZYExact);
    EXPECT_EQ(true, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice008
 * @tc.desc: model is "SP", shorter than prefix length, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice008, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelShort);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice009
 * @tc.desc: model is "spn-w29" in lower case, prefix match is case sensitive, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice009, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelLowercase);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: IsMultiScreenDevice010
 * @tc.desc: model is "SPX-999", third char differs from both known prefixes, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsMultiScreenDevice010, TestSize.Level1)
{
    ParameterMock parameterMock;

    EXPECT_CALL(parameterMock, GetProductModel).WillOnce(ParameterMock::ActionOfGetProductModelPrefixMismatch);
    EXPECT_EQ(false, IsMultiScreenDevice());
}

/*
 * @tc.name: IsSystemApp001
 * @tc.desc: bundleName is nullptr, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsSystemApp001, TestSize.Level1)
{
    EXPECT_EQ(false, IsSystemApp(nullptr, 100));
}

/*
 * @tc.name: IsSystemApp002
 * @tc.desc: bundleName is empty string, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsSystemApp002, TestSize.Level1)
{
    EXPECT_EQ(false, IsSystemApp("", 100));
}

/*
 * @tc.name: IsSystemApp003
 * @tc.desc: bundle does not exist, GetApplicationInfoV9 fails (no system services in test env), expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsSystemApp003, TestSize.Level1)
{
    EXPECT_EQ(false, IsSystemApp("com.test.bundle.nonexistent", 100));
}

/*
 * @tc.name: StartAbility002
 * @tc.desc: userId is 0 (valid boundary), non-system app can not start ability,
 *           expect SOFTBUS_PERMISSION_DENIED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbility002, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_PERMISSION_DENIED, StartAbility("com.test.bundle", "MainAbility", 0));
}

/*
 * @tc.name: StartAbility003
 * @tc.desc: bundleName is nullptr with valid userId, expect SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbility003, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, "MainAbility", 0));
}

/*
 * @tc.name: StartAbility004
 * @tc.desc: abilityName is nullptr with valid userId, expect SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbility004, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility("com.test.bundle", nullptr, 0));
}

/*
 * @tc.name: StartAbility005
 * @tc.desc: bundleName and abilityName are nullptr with valid userId, expect SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbility005, TestSize.Level1)
{
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, nullptr, 0));
}

/*
 * @tc.name: IsRunningProcess001
 * @tc.desc: bundleName is nullptr, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess001, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess(nullptr, 100));
}

/*
 * @tc.name: IsRunningProcess002
 * @tc.desc: userId is negative, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess002, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess("com.test.bundle", -1));
}

/*
 * @tc.name: IsRunningProcess003
 * @tc.desc: bundle does not exist, no running process found (no system services in test env), expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess003, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess("com.test.bundle.nonexistent", 100));
}

/*
 * @tc.name: IsRunningProcess004
 * @tc.desc: bundleName is empty string, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess004, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess("", 100));
}

/*
 * @tc.name: IsRunningProcess005
 * @tc.desc: bundleName is nullptr and userId is negative, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess005, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess(nullptr, -1));
}

/*
 * @tc.name: IsRunningProcess006
 * @tc.desc: userId is 0 (valid boundary), bundle does not exist, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsRunningProcess006, TestSize.Level1)
{
    EXPECT_EQ(false, IsRunningProcess("com.test.bundle.nonexistent", 0));
}

/*
 * @tc.name: IsExtensionAbility001
 * @tc.desc: bundleName is nullptr, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility001, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility(nullptr, "ExtensionAbility", 100));
}

/*
 * @tc.name: IsExtensionAbility002
 * @tc.desc: abilityName is nullptr, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility002, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", nullptr, 100));
}

/*
 * @tc.name: IsExtensionAbility003
 * @tc.desc: upperLimit is 0, invalid param, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility003, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "ExtensionAbility", 0));
}

/*
 * @tc.name: IsExtensionAbility004
 * @tc.desc: upperLimit is negative, invalid param, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility004, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "ExtensionAbility", -1));
}

/*
 * @tc.name: IsExtensionAbility005
 * @tc.desc: upperLimit exceeds GET_EXTENSION_UPPER_LIMIT, invalid param, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility005, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "ExtensionAbility", GET_EXTENSION_UPPER_LIMIT + 1));
}

/*
 * @tc.name: IsExtensionAbility006
 * @tc.desc: upperLimit equals GET_EXTENSION_UPPER_LIMIT (valid boundary), bundle does not exist,
 *           no matching extension (no system services in test env), expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility006, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "ExtensionAbility", GET_EXTENSION_UPPER_LIMIT));
}

/*
 * @tc.name: IsExtensionAbility007
 * @tc.desc: upperLimit is 1 (valid minimum), bundle does not exist, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility007, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "ExtensionAbility", 1));
}

/*
 * @tc.name: IsExtensionAbility008
 * @tc.desc: bundleName and abilityName are nullptr, upperLimit is invalid, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility008, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility(nullptr, nullptr, 0));
}

/*
 * @tc.name: IsExtensionAbility009
 * @tc.desc: abilityName is empty string, no matching extension, expect false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, IsExtensionAbility009, TestSize.Level1)
{
    EXPECT_EQ(false, IsExtensionAbility("com.test.bundle", "", 50));
}
} // namespace OHOS
