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

#include "disc_server_mock.h"
#include "softbus_disc_init.h"
#include "softbus_disc_server.h"
#include "softbus_error_code.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
class DiscServerMockTest : public testing::Test {
public:
    DiscServerMockTest() {}
    ~DiscServerMockTest() {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override {}
    void TearDown() override {}
};

void DiscServerMockTest::SetUpTestCase(void)
{}

void DiscServerMockTest::TearDownTestCase(void)
{}

static int32_t DiscRegisterOpenfuncFail(void)
{
    return SOFTBUS_NETWORK_DISC_OPEN_FUNC_INIT_FAILED;
}

static int32_t DiscRegisterOpenfuncSucc(void)
{
    return SOFTBUS_OK;
}

/*
 * @tc.name: DiscOpenFuncInitTest001
 * @tc.desc: test DiscOpenFuncInit with null soHandle, expect SOFTBUS_NETWORK_DLOPEN_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscOpenFuncInitTest001, TestSize.Level1)
{
    int32_t ret = DiscOpenFuncInit(nullptr);
    EXPECT_EQ(SOFTBUS_NETWORK_DLOPEN_FAILED, ret);
}

/*
 * @tc.name: DiscOpenFuncInitTest002
 * @tc.desc: test DiscOpenFuncInit with SoftBusDlsym fail, expect SOFTBUS_NETWORK_DLSYM_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscOpenFuncInitTest002, TestSize.Level1)
{
    char dummySoHandle = 0;
    NiceMock<DiscServerInterfaceMock> mock;
    EXPECT_CALL(mock, SoftBusDlsym).WillOnce(Return(SOFTBUS_NETWORK_DLSYM_FAILED));
    int32_t ret = DiscOpenFuncInit(&dummySoHandle);
    EXPECT_EQ(SOFTBUS_NETWORK_DLSYM_FAILED, ret);
}

/*
 * @tc.name: DiscOpenFuncInitTest003
 * @tc.desc: test DiscOpenFuncInit with register open func fail,
 *           expect SOFTBUS_NETWORK_DISC_OPEN_FUNC_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscOpenFuncInitTest003, TestSize.Level1)
{
    char dummySoHandle = 0;
    NiceMock<DiscServerInterfaceMock> mock;
    void *funcHandle = reinterpret_cast<void *>(&DiscRegisterOpenfuncFail);
    EXPECT_CALL(mock, SoftBusDlsym).WillOnce(DoAll(SetArgPointee<2>(funcHandle), Return(SOFTBUS_OK)));
    int32_t ret = DiscOpenFuncInit(&dummySoHandle);
    EXPECT_EQ(SOFTBUS_NETWORK_DISC_OPEN_FUNC_INIT_FAILED, ret);
}

/*
 * @tc.name: DiscOpenFuncInitTest004
 * @tc.desc: test DiscOpenFuncInit success path, expect SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscOpenFuncInitTest004, TestSize.Level1)
{
    char dummySoHandle = 0;
    NiceMock<DiscServerInterfaceMock> mock;
    void *funcHandle = reinterpret_cast<void *>(&DiscRegisterOpenfuncSucc);
    EXPECT_CALL(mock, SoftBusDlsym).WillOnce(DoAll(SetArgPointee<2>(funcHandle), Return(SOFTBUS_OK)));
    int32_t ret = DiscOpenFuncInit(&dummySoHandle);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: DiscServerInitTest001
 * @tc.desc: test DiscServerInit with DiscMgrInit fail, expect the fail ret
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscServerInitTest001, TestSize.Level1)
{
    NiceMock<DiscServerInterfaceMock> mock;
    EXPECT_CALL(mock, DiscMgrInit).WillOnce(Return(SOFTBUS_DISCOVER_MANAGER_INIT_FAIL));
    int32_t ret = DiscServerInit();
    EXPECT_EQ(SOFTBUS_DISCOVER_MANAGER_INIT_FAIL, ret);
}

/*
 * @tc.name: DiscServerInitTest002
 * @tc.desc: test DiscServerInit success path, and DiscServerDeinit/DiscServerDeathCallback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscServerMockTest, DiscServerInitTest002, TestSize.Level1)
{
    NiceMock<DiscServerInterfaceMock> mock;
    EXPECT_CALL(mock, DiscMgrInit).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, DiscMgrDeinit).Times(1);
    EXPECT_CALL(mock, DiscMgrDeathCallback).Times(1);
    int32_t ret = DiscServerInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    DiscServerDeathCallback("pkgName", 0);
    DiscServerDeinit();
}
} // namespace OHOS
