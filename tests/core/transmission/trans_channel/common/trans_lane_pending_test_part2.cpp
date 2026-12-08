/*
 * Copyright (c) 2024-2026 Huawei Device Co., Ltd.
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

#include "gtest/gtest.h"
#include <securec.h>

#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"
#include "trans_lane_manager.h"
#include "trans_lane_pending_ctl.h"
#include "trans_lane_pending_test_mock.h"

using namespace testing;
using namespace testing::ext;

#define TEST_CHANNEL_ID 2048
#define TEST_SESSION_ID 8
#define TEST_LEN 128
#define TEST_LANE_ID 268438006

namespace OHOS {

static const char *TEST_SESSION_NAME = "ohos.distributedschedule.dms.test";
static const char *TEST_FAST_TRANS_DATA = "testFastTransData";
static const char *TEST_DEVICE_ID = "ABCDEF00ABCDEF00ABCDEF00";

class TransLanePendingPart2Test : public testing::Test {
public:
    TransLanePendingPart2Test(void)
    {}
    ~TransLanePendingPart2Test(void)
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

static SoftBusList *TestCreateSessionList(void)
{
    SoftBusList *list = reinterpret_cast<SoftBusList *>(SoftBusCalloc(sizeof(SoftBusList)));
    if (list == nullptr) {
        return nullptr;
    }
    SoftBusMutexAttr mutexAttr;
    mutexAttr.type = SOFTBUS_MUTEX_RECURSIVE;
    int32_t ret = SoftBusMutexInit(&list->lock, &mutexAttr);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ListInit(&list->list);
    return list;
}

void TransLanePendingPart2Test::SetUpTestCase(void)
{
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, CreateSoftBusList).WillRepeatedly(Invoke(TestCreateSessionList));
    EXPECT_EQ(SOFTBUS_OK, TransAsyncReqLanePendingInit());
    EXPECT_EQ(SOFTBUS_OK, TransSocketLaneMgrInit());
}

void TransLanePendingPart2Test::TearDownTestCase(void)
{
    TransReqLanePendingDeinit();
    TransAsyncReqLanePendingDeinit();
    TransSocketLaneMgrDeinit();
    TransFreeLanePendingDeinit();
}

static SessionParam *TestCreateSessionParamWithPara(const char *sessionName)
{
    SessionAttribute *attr = reinterpret_cast<SessionAttribute *>(SoftBusCalloc(sizeof(SessionAttribute)));
    if (attr == nullptr) {
        return nullptr;
    }
    attr->fastTransData = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_FAST_TRANS_DATA));
    attr->fastTransDataSize = TEST_LEN;
    attr->dataType = TYPE_BUTT;
    SessionParam *param = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    if (param == nullptr) {
        SoftBusFree(attr);
        return nullptr;
    }
    param->attr = attr;
    param->sessionName = sessionName;
    param->sessionId = TEST_SESSION_ID;
    param->isQosLane = false;
    param->isAsync = false;
    param->peerDeviceId = TEST_DEVICE_ID;
    return param;
}

static uint32_t TestApplyLaneReqId(LaneType type)
{
    (void)type;
    return TEST_LANE_ID;
}

static int32_t TestLnnAllocLane(uint32_t laneHandle, const LaneAllocInfo *allocInfo, const LaneAllocListener *listener)
{
    (void)laneHandle;
    (void)allocInfo;
    (void)listener;
    return SOFTBUS_OK;
}

static int32_t TestLnnFreeLane(uint32_t laneHandle)
{
    (void)laneHandle;
    return SOFTBUS_OK;
}

static int32_t TestLnnCancelLane(uint32_t laneHandle)
{
    (void)laneHandle;
    return SOFTBUS_OK;
}

static LnnLaneManager g_laneManager = {
    .lnnGetLaneHandle = TestApplyLaneReqId,
    .lnnAllocLane = TestLnnAllocLane,
    .lnnFreeLane = TestLnnFreeLane,
    .lnnCancelLane = TestLnnCancelLane,
};

/*
 * @tc.name: TransAsyncGetLaneInfoTest001
 * @tc.desc: trans async get lane info returns invalid param when any required param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneInfoTest001, TestSize.Level1)
{
    SessionParam param;
    uint32_t laneHandle;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t ret = TransAsyncGetLaneInfo(nullptr, nullptr, &appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransAsyncGetLaneInfo(&param, nullptr, &appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransAsyncGetLaneInfo(nullptr, &laneHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransAsyncGetLaneInfoTest002
 * @tc.desc: trans async get lane info returns invalid session type when trans type is butt
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneInfoTest002, TestSize.Level1)
{
    uint32_t laneHandle;
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, TransGetLaneTransTypeBySession).WillOnce(Return(LANE_T_BUTT));
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t ret = TransAsyncGetLaneInfo(param, &laneHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_TYPE, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

/*
 * @tc.name: TransAsyncGetLaneInfoTest003
 * @tc.desc: trans async get lane info returns get lane info err when lane request fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneInfoTest003, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, TransGetLaneTransTypeBySession).WillRepeatedly(Return(LANE_T_MSG));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransAsyncGetLaneInfo(param, &laneHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LANE_INFO_ERR, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

/*
 * @tc.name: TransAsyncGetLaneInfoTest004
 * @tc.desc: trans async get lane info returns ok when all steps succeed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneInfoTest004, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t channelType = CHANNEL_TYPE_TCP_DIRECT;
    CoreSessionState state = CORE_SESSION_STATE_INIT;
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManager));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransAddSocketChannelInfo(TEST_SESSION_NAME, TEST_SESSION_ID,
        TEST_CHANNEL_ID, channelType, state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAsyncGetLaneInfo(param, &laneHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransDeleteSocketChannelInfoBySession(TEST_SESSION_NAME, TEST_SESSION_ID);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

/*
 * @tc.name: TransAsyncGetLaneReserveInfoTest001
 * @tc.desc: trans async get lane reserve info returns invalid param when required param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneReserveInfoTest001, TestSize.Level1)
{
    SessionParam param;
    uint32_t laneHandle;
    uint64_t laneId = 1;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t ret = TransAsyncGetLaneReserveInfo(nullptr, nullptr, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransAsyncGetLaneReserveInfo(&param, nullptr, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransAsyncGetLaneReserveInfo(nullptr, &laneHandle, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransAsyncGetLaneReserveInfoTest002
 * @tc.desc: trans async get lane reserve info returns invalid session type when trans type is butt
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneReserveInfoTest002, TestSize.Level1)
{
    uint32_t laneHandle;
    uint64_t laneId = 1;
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, TransGetLaneTransTypeBySession).WillOnce(Return(LANE_T_BUTT));
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t ret = TransAsyncGetLaneReserveInfo(param, &laneHandle, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_TYPE, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

/*
 * @tc.name: TransAsyncGetLaneReserveInfoTest003
 * @tc.desc: trans async get lane reserve info returns get lane info err when lane request fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneReserveInfoTest003, TestSize.Level1)
{
    uint32_t laneHandle;
    uint64_t laneId = 1;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, TransGetLaneTransTypeBySession).WillRepeatedly(Return(LANE_T_MSG));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, LnnGetRemoteStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransAsyncGetLaneReserveInfo(param, &laneHandle, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LANE_INFO_ERR, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

/*
 * @tc.name: TransAsyncGetLaneReserveInfoTest004
 * @tc.desc: trans async get lane reserve info returns err when lane handle not found in list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransAsyncGetLaneReserveInfoTest004, TestSize.Level1)
{
    uint32_t laneHandle;
    uint64_t laneId = 1;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t channelType = CHANNEL_TYPE_TCP_DIRECT;
    CoreSessionState state = CORE_SESSION_STATE_INIT;
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManager));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransAddSocketChannelInfo(TEST_SESSION_NAME, TEST_SESSION_ID,
        TEST_CHANNEL_ID, channelType, state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAsyncGetLaneReserveInfo(param, &laneHandle, laneId, &appInfo, false);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LANE_INFO_ERR, ret);
    ret = TransDeleteSocketChannelInfoBySession(TEST_SESSION_NAME, TEST_SESSION_ID);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
    param = nullptr;
}

} // namespace OHOS