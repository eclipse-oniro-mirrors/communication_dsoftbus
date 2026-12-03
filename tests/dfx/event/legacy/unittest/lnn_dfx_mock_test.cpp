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

#include "lnn_dfx_test_mock.h"
#include "legacy/softbus_hisysevt_bus_center.h"
#include "securec.h"
#include "softbus_error_code.h"

using namespace testing;
using namespace testing::ext;

namespace {
const char *g_mockUdid = "12345678";
constexpr int32_t MOCK_EVT_PARAM_NUM = 16;

static SoftBusEvtReportMsg g_mockEvtMsg;
static SoftBusEvtParam g_mockEvtParams[MOCK_EVT_PARAM_NUM];

static SoftBusEvtReportMsg *CreateMockEvtMsg(int32_t paramNum)
{
    (void)memset_s(&g_mockEvtMsg, sizeof(g_mockEvtMsg), 0, sizeof(g_mockEvtMsg));
    (void)memset_s(g_mockEvtParams, sizeof(g_mockEvtParams), 0, sizeof(g_mockEvtParams));
    g_mockEvtMsg.paramNum = paramNum;
    g_mockEvtMsg.paramArray = g_mockEvtParams;
    return &g_mockEvtMsg;
}

static void FillOnlineDeviceInfo(OnlineDeviceInfo *info, int32_t baseNum)
{
    (void)memset_s(info, sizeof(OnlineDeviceInfo), 0, sizeof(OnlineDeviceInfo));
    info->onlineDevNum = baseNum;
    info->btOnlineDevNum = baseNum;
    info->wifiOnlineDevNum = baseNum;
}
} // namespace

namespace OHOS {
class LnnDfxMockTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();

    std::shared_ptr<LnnDfxInterfaceMock> mock_;
};

void LnnDfxMockTest::SetUpTestCase(void) { }

void LnnDfxMockTest::TearDownTestCase(void) { }

void LnnDfxMockTest::SetUp(void)
{
    mock_ = std::make_shared<LnnDfxInterfaceMock>();
    ON_CALL(*mock_, SoftBusMutexInit(_, _)).WillByDefault(Invoke([](SoftBusMutex *mutex, SoftBusMutexAttr *attr) {
        (void)attr;
        mutex->mutex = 1;
        mutex->holder = 0;
        return SOFTBUS_OK;
    }));
    ON_CALL(*mock_, SoftBusMutexDestroy(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusMutexLockInner(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusMutexUnlockInner(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        return static_cast<void *>(calloc(1u, size));
    }));
    ON_CALL(*mock_, SoftBusFree(_)).WillByDefault(Invoke([](void *pt) { free(pt); }));
    ON_CALL(*mock_, SoftBusGetTime(_)).WillByDefault(Invoke([](SoftBusSysTime *sysTime) {
        sysTime->sec = 1;
        sysTime->usec = 0;
        return SOFTBUS_OK;
    }));
    ON_CALL(*mock_, SetStatisticEvtReportFunc(_, _)).WillByDefault(Return(SOFTBUS_OK));
    ASSERT_EQ(InitBusCenterDfx(), SOFTBUS_OK);
}

void LnnDfxMockTest::TearDown(void)
{
    DeinitBusCenterDfx();
    mock_.reset();
}

/*
 * @tc.name: LNN_DFX_MOCK_TEST_001
 * @tc.desc: report msg alloc fail leaves no stale dedup node, retry reports the event again
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnDfxMockTest, LNN_DFX_MOCK_TEST_001, TestSize.Level1)
{
    OnlineDeviceInfo info;
    FillOnlineDeviceInfo(&info, 10);

    ON_CALL(*mock_, SoftbusCreateEvtReportMsg(_)).WillByDefault(Return(nullptr));
    EXPECT_CALL(*mock_, SoftbusWriteHisEvt(_)).Times(0);
    int32_t ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);

    ON_CALL(*mock_, SoftbusCreateEvtReportMsg(_))
        .WillByDefault(Invoke([](int32_t paramNum) { return CreateMockEvtMsg(paramNum); }));
    EXPECT_CALL(*mock_, SoftbusCreateEvtReportMsg(_)).WillOnce(Invoke([](int32_t paramNum) {
        return CreateMockEvtMsg(paramNum);
    }));
    EXPECT_CALL(*mock_, SoftbusWriteHisEvt(_)).WillOnce(Return(SOFTBUS_OK));
    ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_DFX_MOCK_TEST_002
 * @tc.desc: report success registers dedup, duplicate report is skipped
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnDfxMockTest, LNN_DFX_MOCK_TEST_002, TestSize.Level1)
{
    OnlineDeviceInfo info;
    FillOnlineDeviceInfo(&info, 20);

    EXPECT_CALL(*mock_, SoftbusCreateEvtReportMsg(_)).WillOnce(Invoke([](int32_t paramNum) {
        return CreateMockEvtMsg(paramNum);
    }));
    EXPECT_CALL(*mock_, SoftbusWriteHisEvt(_)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_DFX_MOCK_TEST_003
 * @tc.desc: dedup node alloc fail releases the created report msg
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnDfxMockTest, LNN_DFX_MOCK_TEST_003, TestSize.Level1)
{
    OnlineDeviceInfo info;
    FillOnlineDeviceInfo(&info, 30);

    EXPECT_CALL(*mock_, SoftbusCreateEvtReportMsg(_)).WillOnce(Invoke([](int32_t paramNum) {
        return CreateMockEvtMsg(paramNum);
    }));
    EXPECT_CALL(*mock_, SoftbusFreeEvtReportMsg(_)).WillOnce(Return());
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Return(nullptr));
    int32_t ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: LNN_DFX_MOCK_TEST_004
 * @tc.desc: evt write fail keeps the dedup node, duplicate report is still skipped
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LnnDfxMockTest, LNN_DFX_MOCK_TEST_004, TestSize.Level1)
{
    OnlineDeviceInfo info;
    FillOnlineDeviceInfo(&info, 40);

    EXPECT_CALL(*mock_, SoftbusCreateEvtReportMsg(_)).WillOnce(Invoke([](int32_t paramNum) {
        return CreateMockEvtMsg(paramNum);
    }));
    EXPECT_CALL(*mock_, SoftbusWriteHisEvt(_)).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_NE(ret, SOFTBUS_OK);

    ret = SoftBusReportDevOnlineEvt(&info, g_mockUdid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}
} // namespace OHOS
