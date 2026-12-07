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

#include "ability_adapter.cpp"

using namespace testing::ext;

static constexpr int32_t MAIN_DISPLAY_ID = 0;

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

static AbilityDisplayOption BuildDisplayOption(bool isSpecified, int32_t displayId)
{
    AbilityDisplayOption opt;
    opt.isSpecifiedScreen = isSpecified;
    opt.displayId = displayId;
    return opt;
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
    AbilityDisplayOption unspecified = BuildDisplayOption(false, -1);
    AbilityDisplayOption mainDisplay = BuildDisplayOption(true, MAIN_DISPLAY_ID);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, "MainAbility", 100, unspecified));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility("com.test.bundle", nullptr, 100, unspecified));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility("com.test.bundle", "MainAbility", -1, unspecified));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, StartAbility(nullptr, nullptr, -1, unspecified));
    EXPECT_EQ(SOFTBUS_PERMISSION_DENIED, StartAbility("com.test.bundle", "MainAbility", 100, unspecified));
    EXPECT_EQ(SOFTBUS_PERMISSION_DENIED, StartAbility("com.test.bundle", "MainAbility", 100, mainDisplay));
}

/*
 * @tc.name: StartAbilityWithOptions001
 * @tc.desc: isSpecifiedScreen=true branch: calls client->StartUIAbilityWithDisplayIdPassthrough;
 *           isSpecifiedScreen=false branch: calls client->StartAbility.
 *           Bypasses IsSystemApp by calling the extracted helper directly.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(AbilityAdapterTest, StartAbilityWithOptions001, TestSize.Level1)
{
    auto client = OHOS::AAFwk::AbilityManagerClient::GetInstance();
    ASSERT_NE(nullptr, client);
    OHOS::AAFwk::Want want;
    want.SetElementName("com.test.bundle", "MainAbility");
    AbilityDisplayOption specified = BuildDisplayOption(true, MAIN_DISPLAY_ID);
    AbilityDisplayOption unspecified = BuildDisplayOption(false, -1);
    EXPECT_NO_FATAL_FAILURE(StartAbilityWithOptions(client.get(), want, specified));
    EXPECT_NO_FATAL_FAILURE(StartAbilityWithOptions(client.get(), want, unspecified));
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
