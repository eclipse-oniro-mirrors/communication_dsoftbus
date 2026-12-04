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

#include "lnn_netlink_monitor_mock.h"
#include "softbus_error_code.h"

#include "lnn_netlink_monitor.c"

using namespace testing;
using namespace testing::ext;

namespace {
constexpr int32_t TEST_NETLINK_FD = 10;
constexpr int32_t ADD_TRIGGER_ERR = -1;
} // namespace

namespace OHOS {
class LnnNetlinkMonitorTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void LnnNetlinkMonitorTest::SetUpTestCase(void) { }

void LnnNetlinkMonitorTest::TearDownTestCase(void) { }

void LnnNetlinkMonitorTest::SetUp(void)
{
    g_netlinkFd = -1;
}

void LnnNetlinkMonitorTest::TearDown(void) { }

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_001
 * @tc.desc: init netlink monitor success, g_netlinkFd keeps the created socket fd
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_001, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketCreate(_, _, _, _))
        .WillOnce(DoAll(SetArgPointee<3>(TEST_NETLINK_FD), Return(SOFTBUS_ADAPTER_OK)));
    EXPECT_CALL(mock, SoftBusSocketSetOpt(_, _, _, _, _)).WillRepeatedly(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, SoftBusSocketBind(_, _, _)).WillOnce(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, AddTrigger(NETLINK, TEST_NETLINK_FD, READ_TRIGGER)).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketClose).Times(0);

    int32_t ret = LnnInitNetlinkMonitorImpl();
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_netlinkFd, TEST_NETLINK_FD);
}

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_002
 * @tc.desc: AddTrigger fails, socket is closed once and g_netlinkFd is reset to -1,
 *           deinit does not close the stale fd again
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_002, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketCreate(_, _, _, _))
        .WillOnce(DoAll(SetArgPointee<3>(TEST_NETLINK_FD), Return(SOFTBUS_ADAPTER_OK)));
    EXPECT_CALL(mock, SoftBusSocketSetOpt(_, _, _, _, _)).WillRepeatedly(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, SoftBusSocketBind(_, _, _)).WillOnce(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, AddTrigger(NETLINK, TEST_NETLINK_FD, READ_TRIGGER)).WillOnce(Return(ADD_TRIGGER_ERR));
    EXPECT_CALL(mock, SoftBusSocketClose(TEST_NETLINK_FD)).WillOnce(Return(SOFTBUS_ADAPTER_OK));

    int32_t ret = LnnInitNetlinkMonitorImpl();
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(g_netlinkFd, -1);

    LnnDeInitNetlinkMonitorImpl();
}

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_003
 * @tc.desc: deinit after successful init closes g_netlinkFd once
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_003, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketCreate(_, _, _, _))
        .WillOnce(DoAll(SetArgPointee<3>(TEST_NETLINK_FD), Return(SOFTBUS_ADAPTER_OK)));
    EXPECT_CALL(mock, SoftBusSocketSetOpt(_, _, _, _, _)).WillRepeatedly(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, SoftBusSocketBind(_, _, _)).WillOnce(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, AddTrigger(NETLINK, TEST_NETLINK_FD, READ_TRIGGER)).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketClose(TEST_NETLINK_FD)).WillOnce(Return(SOFTBUS_ADAPTER_OK));

    int32_t ret = LnnInitNetlinkMonitorImpl();
    EXPECT_EQ(ret, SOFTBUS_OK);
    LnnDeInitNetlinkMonitorImpl();
    EXPECT_EQ(g_netlinkFd, TEST_NETLINK_FD);
}

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_004
 * @tc.desc: StartBaseClient fails, no netlink socket is created and g_netlinkFd keeps -1
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_004, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(mock, SoftBusSocketCreate).Times(0);
    EXPECT_CALL(mock, SoftBusSocketClose).Times(0);

    int32_t ret = LnnInitNetlinkMonitorImpl();
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(g_netlinkFd, -1);
}

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_005
 * @tc.desc: netlink socket creation fails, init returns error and no trigger is added
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_005, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketCreate(_, _, _, _))
        .WillOnce(DoAll(SetArgPointee<3>(TEST_NETLINK_FD), Return(SOFTBUS_ADAPTER_ERR)));
    EXPECT_CALL(mock, AddTrigger).Times(0);
    EXPECT_CALL(mock, SoftBusSocketClose).Times(0);

    int32_t ret = LnnInitNetlinkMonitorImpl();
    EXPECT_EQ(ret, SOFTBUS_NETWORK_CREATE_SOCKET_FAILED);
    EXPECT_EQ(g_netlinkFd, -1);
}

/*
 * @tc.name: LNN_INIT_NETLINK_MONITOR_TEST_006
 * @tc.desc: init failure notifies init monitor with INIT_DEPS_NETLINK failed status
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnNetlinkMonitorTest, LNN_INIT_NETLINK_MONITOR_TEST_006, TestSize.Level1)
{
    NiceMock<LnnNetlinkMonitorInterfaceMock> mock;
    EXPECT_CALL(mock, StartBaseClient).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, SoftBusSocketCreate(_, _, _, _))
        .WillOnce(DoAll(SetArgPointee<3>(TEST_NETLINK_FD), Return(SOFTBUS_ADAPTER_OK)));
    EXPECT_CALL(mock, SoftBusSocketSetOpt(_, _, _, _, _)).WillRepeatedly(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, SoftBusSocketBind(_, _, _)).WillOnce(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, AddTrigger(NETLINK, TEST_NETLINK_FD, READ_TRIGGER)).WillOnce(Return(ADD_TRIGGER_ERR));
    EXPECT_CALL(mock, SoftBusSocketClose(TEST_NETLINK_FD)).WillOnce(Return(SOFTBUS_ADAPTER_OK));
    EXPECT_CALL(mock, LnnInitModuleStatusSet(INIT_DEPS_NETLINK, DEPS_STATUS_FAILED)).WillOnce(Return());
    EXPECT_CALL(mock, LnnInitModuleReturnSet(INIT_DEPS_NETLINK, ADD_TRIGGER_ERR)).WillOnce(Return());

    int32_t ret = LnnInitNetlinkMonitorImplNotify();
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(g_netlinkFd, -1);
}
} // namespace OHOS
