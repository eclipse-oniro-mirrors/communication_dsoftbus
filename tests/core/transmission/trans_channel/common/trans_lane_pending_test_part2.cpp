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
static const char *TEST_NETWORK_ID = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00";
static const char *TEST_P2P_IP = "192.168.1.111";
static const int32_t TEST_PORT = 6000;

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

static LaneAllocListener g_capturedAllocListener;
static LaneAllocInfo g_capturedAllocInfo;
static bool g_isAllocListenerCaptured = false;

static int32_t TestLnnAllocLaneCaptureListener(uint32_t laneHandle, const LaneAllocInfo *allocInfo,
    const LaneAllocListener *listener)
{
    (void)laneHandle;
    if (listener != nullptr) {
        (void)memcpy_s(&g_capturedAllocListener, sizeof(LaneAllocListener), listener, sizeof(LaneAllocListener));
        g_isAllocListenerCaptured = true;
    }
    if (allocInfo != nullptr) {
        (void)memcpy_s(&g_capturedAllocInfo, sizeof(LaneAllocInfo), allocInfo, sizeof(LaneAllocInfo));
    }
    return SOFTBUS_OK;
}

static int32_t TestLnnFreeLaneNotifyFail(uint32_t laneHandle)
{
    if (g_isAllocListenerCaptured && g_capturedAllocListener.onLaneFreeFail != nullptr) {
        g_capturedAllocListener.onLaneFreeFail(laneHandle, SOFTBUS_TRANS_NODE_NOT_FOUND);
    }
    return SOFTBUS_OK;
}

static LnnLaneManager g_laneManagerCapture = {
    .lnnGetLaneHandle = TestApplyLaneReqId,
    .lnnAllocLane = TestLnnAllocLaneCaptureListener,
    .lnnFreeLane = TestLnnFreeLane,
    .lnnCancelLane = TestLnnCancelLane,
};

static LnnLaneManager g_laneManagerFreeFail = {
    .lnnGetLaneHandle = TestApplyLaneReqId,
    .lnnAllocLane = TestLnnAllocLaneCaptureListener,
    .lnnFreeLane = TestLnnFreeLaneNotifyFail,
    .lnnCancelLane = TestLnnCancelLane,
};

static void TestDoAsyncGetLaneInfo(SessionParam *param, uint32_t *laneHandle)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t channelType = CHANNEL_TYPE_TCP_DIRECT;
    CoreSessionState state = CORE_SESSION_STATE_INIT;
    int32_t ret = TransAddSocketChannelInfo(TEST_SESSION_NAME, TEST_SESSION_ID,
        TEST_CHANNEL_ID, channelType, state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAsyncGetLaneInfo(param, laneHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

static void TestCleanSocketChannelInfo(void)
{
    int32_t ret = TransDeleteSocketChannelInfoBySession(TEST_SESSION_NAME, TEST_SESSION_ID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

static void TestFreeSessionParam(SessionParam *param)
{
    if (param == nullptr) {
        return;
    }
    SoftBusFree(const_cast<SessionAttribute *>(param->attr));
    param->attr = nullptr;
    SoftBusFree(param);
}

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

/*
 * @tc.name: TransFreeLanePendingDeinitTest001
 * @tc.desc: trans free lane pending deinit returns directly when pending list is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransFreeLanePendingDeinitTest001, TestSize.Level1)
{
    TransFreeLanePendingDeinit();
    EXPECT_NO_FATAL_FAILURE(TransFreeLanePendingDeinit());
}

/*
 * @tc.name: TransFreeLanePendingDeinitTest002
 * @tc.desc: trans free lane pending deinit releases pending list after init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransFreeLanePendingDeinitTest002, TestSize.Level1)
{
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, CreateSoftBusList).WillRepeatedly(Invoke(TestCreateSessionList));
    int32_t ret = TransFreeLanePendingInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_NO_FATAL_FAILURE(TransFreeLanePendingDeinit());
    ret = TransFreeLanePendingInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_NO_FATAL_FAILURE(TransFreeLanePendingDeinit());
}

/*
 * @tc.name: TransDeleteLaneReqItemByLaneHandleTest001
 * @tc.desc: trans delete lane req item by lane handle returns malloc err when sync list no init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransDeleteLaneReqItemByLaneHandleTest001, TestSize.Level1)
{
    int32_t ret = TransDeleteLaneReqItemByLaneHandle(TEST_LANE_ID, false);
    EXPECT_EQ(SOFTBUS_MALLOC_ERR, ret);
}

/*
 * @tc.name: TransDeleteLaneReqItemByLaneHandleTest002
 * @tc.desc: trans delete lane req item by lane handle returns node not found when handle not in list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransDeleteLaneReqItemByLaneHandleTest002, TestSize.Level1)
{
    int32_t ret = TransDeleteLaneReqItemByLaneHandle(TEST_LANE_ID + 1, true);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransDeleteLaneReqItemByLaneHandleTest003
 * @tc.desc: trans delete lane req item by lane handle returns ok and removes async req item
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransDeleteLaneReqItemByLaneHandleTest003, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManager));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    while (TransDeleteLaneReqItemByLaneHandle(TEST_LANE_ID, true) == SOFTBUS_OK) {
    }
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    EXPECT_EQ(TEST_LANE_ID, laneHandle);
    int32_t ret = TransDeleteLaneReqItemByLaneHandle(laneHandle, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransDeleteLaneReqItemByLaneHandle(laneHandle, true);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransOnLaneFreeFailTest001
 * @tc.desc: trans on lane free fail logs err when free lane pending list no init, static callback is
 *           triggered indirectly by the alloc listener captured from TransAsyncGetLaneInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransOnLaneFreeFailTest001, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManagerCapture));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    ASSERT_TRUE(g_isAllocListenerCaptured);
    ASSERT_TRUE(g_capturedAllocListener.onLaneFreeFail != nullptr);
    TransFreeLanePendingDeinit();
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneFreeFail(laneHandle, SOFTBUS_INVALID_PARAM));
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransOnLaneFreeFailTest002
 * @tc.desc: trans on lane free fail updates free lane status when free lane request is pending,
 *           static callback is triggered indirectly by the alloc listener captured from TransAsyncGetLaneInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransOnLaneFreeFailTest002, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManagerFreeFail));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, CreateSoftBusList).WillRepeatedly(Invoke(TestCreateSessionList));
    EXPECT_CALL(mock, TransSoftBusCondWait).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransFreeLanePendingInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    ASSERT_TRUE(g_isAllocListenerCaptured);
    ret = TransFreeLaneByLaneHandle(laneHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_NO_FATAL_FAILURE(TransFreeLanePendingDeinit());
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransOnLaneQosEventTest001
 * @tc.desc: trans on lane qos event ignores invalid param and non-notify event, static callback is
 *           triggered indirectly by the alloc listener captured from TransAsyncGetLaneInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransOnLaneQosEventTest001, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManagerCapture));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    ASSERT_TRUE(g_isAllocListenerCaptured);
    ASSERT_TRUE(g_capturedAllocListener.onLaneQosEvent != nullptr);
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneQosEvent(laneHandle,
        static_cast<LaneOwner>(LANE_OWNER_BUTT + 1), LANE_QOS_BW_HIGH));
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneQosEvent(laneHandle,
        LANE_OWNER_OTHER, static_cast<LaneQosEvent>(LANE_QOS_BW_BUTT + 1)));
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneQosEvent(laneHandle, LANE_OWNER_SELF, LANE_QOS_BW_HIGH));
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneQosEvent(laneHandle, LANE_OWNER_OTHER, LANE_QOS_BW_MID));
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransOnLaneQosEventTest002
 * @tc.desc: trans on lane qos event logs err when trans lane info not found for notify event,
 *           static callback is triggered indirectly by the alloc listener captured from TransAsyncGetLaneInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransOnLaneQosEventTest002, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManagerCapture));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    ASSERT_TRUE(g_isAllocListenerCaptured);
    ASSERT_TRUE(g_capturedAllocListener.onLaneQosEvent != nullptr);
    EXPECT_NO_FATAL_FAILURE(g_capturedAllocListener.onLaneQosEvent(laneHandle, LANE_OWNER_OTHER, LANE_QOS_BW_HIGH));
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransGetConnectOptByConnInfoTest008
 * @tc.desc: trans get connect opt by conn info returns ok and fills socket option when type is p2p
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransGetConnectOptByConnInfoTest008, TestSize.Level1)
{
    LaneConnInfo info;
    ConnectOption connOpt;
    (void)memset_s(&info, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    info.type = LANE_P2P;
    int32_t ret = strcpy_s(info.connInfo.p2p.peerIp, IP_LEN, TEST_P2P_IP);
    ASSERT_EQ(EOK, ret);
    ret = TransGetConnectOptByConnInfo(&info, &connOpt);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(CONNECT_P2P, connOpt.type);
    EXPECT_STREQ(TEST_P2P_IP, connOpt.socketOption.addr);
    EXPECT_EQ(LNN_PROTOCOL_IP, connOpt.socketOption.protocol);
    EXPECT_EQ(-1, connOpt.socketOption.port);
}

/*
 * @tc.name: TransGetConnectOptByConnInfoTest009
 * @tc.desc: trans get connect opt by conn info returns ok and fills sle direct option when type is sle direct
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransGetConnectOptByConnInfoTest009, TestSize.Level1)
{
    LaneConnInfo info;
    ConnectOption connOpt;
    (void)memset_s(&info, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    info.type = LANE_SLE_DIRECT;
    int32_t ret = strcpy_s(info.connInfo.sleDirect.networkId, NETWORK_ID_BUF_LEN, TEST_NETWORK_ID);
    ASSERT_EQ(EOK, ret);
    info.connInfo.sleDirect.protoType = SLE_PORT;
    ret = TransGetConnectOptByConnInfo(&info, &connOpt);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(CONNECT_SLE_DIRECT, connOpt.type);
    EXPECT_STREQ(TEST_NETWORK_ID, connOpt.sleDirectOption.networkId);
    EXPECT_EQ(SLE_PORT, connOpt.sleDirectOption.protoType);
}

/*
 * @tc.name: TransGetConnectOptByConnInfoTest010
 * @tc.desc: trans get connect opt by conn info returns ok and fills ble direct option when type is ble direct
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransGetConnectOptByConnInfoTest010, TestSize.Level1)
{
    LaneConnInfo info;
    ConnectOption connOpt;
    (void)memset_s(&info, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    info.type = LANE_BLE_DIRECT;
    int32_t ret = strcpy_s(info.connInfo.bleDirect.networkId, NETWORK_ID_BUF_LEN, TEST_NETWORK_ID);
    ASSERT_EQ(EOK, ret);
    info.connInfo.bleDirect.protoType = BLE_GATT;
    ret = TransGetConnectOptByConnInfo(&info, &connOpt);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(CONNECT_BLE_DIRECT, connOpt.type);
    EXPECT_STREQ(TEST_NETWORK_ID, connOpt.bleDirectOption.networkId);
    EXPECT_EQ(BLE_GATT, connOpt.bleDirectOption.protoType);
}

/*
 * @tc.name: TransGetConnectOptByConnInfoTest011
 * @tc.desc: trans get connect opt by conn info returns ok and fills socket option when type is usb
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransGetConnectOptByConnInfoTest011, TestSize.Level1)
{
    LaneConnInfo info;
    ConnectOption connOpt;
    (void)memset_s(&info, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    info.type = LANE_USB;
    info.connInfo.usb.port = TEST_PORT;
    info.connInfo.usb.protocol = LNN_PROTOCOL_IP;
    int32_t ret = strcpy_s(info.connInfo.usb.addr, MAX_SOCKET_ADDR_LEN, TEST_P2P_IP);
    ASSERT_EQ(EOK, ret);
    ret = TransGetConnectOptByConnInfo(&info, &connOpt);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(CONNECT_TCP, connOpt.type);
    EXPECT_EQ(TEST_PORT, connOpt.socketOption.port);
    EXPECT_EQ(LNN_PROTOCOL_IP, connOpt.socketOption.protocol);
    EXPECT_STREQ(TEST_P2P_IP, connOpt.socketOption.addr);
    EXPECT_EQ(DIRECT_CHANNEL_SERVER_USB, connOpt.socketOption.moduleId);
}

/*
 * @tc.name: TransGetQosInfoTest001
 * @tc.desc: trans get qos info fills each qos require field when session param is qos lane,
 *           static function is checked indirectly by the alloc info captured from TransAsyncGetLaneInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransGetQosInfoTest001, TestSize.Level1)
{
    uint32_t laneHandle;
    SessionParam *param = TestCreateSessionParamWithPara(TEST_SESSION_NAME);
    ASSERT_TRUE(param != nullptr);
    param->isQosLane = true;
    param->qosCount = 7;
    param->qos[QOS_TYPE_MIN_BW].qos = QOS_TYPE_MIN_BW;
    param->qos[QOS_TYPE_MIN_BW].value = 100;
    param->qos[QOS_TYPE_MAX_LATENCY].qos = QOS_TYPE_MAX_LATENCY;
    param->qos[QOS_TYPE_MAX_LATENCY].value = 50;
    param->qos[QOS_TYPE_MIN_LATENCY].qos = QOS_TYPE_MIN_LATENCY;
    param->qos[QOS_TYPE_MIN_LATENCY].value = 20;
    param->qos[QOS_TYPE_RTT_LEVEL].qos = QOS_TYPE_RTT_LEVEL;
    param->qos[QOS_TYPE_RTT_LEVEL].value = 1;
    param->qos[4].qos = QOS_TYPE_TRANS_CONTINUOUS;
    param->qos[4].value = 1;
    param->qos[5].qos = QOS_TYPE_REUSE_BE;
    param->qos[5].value = 1;
    param->qos[6].qos = QOS_TYPE_TRANS_RATE_PREFERENCE;
    param->qos[6].value = 1;
    NiceMock<TransLanePendingTestInterfaceMock> mock;
    EXPECT_CALL(mock, GetLaneManager).WillRepeatedly(Return(&g_laneManagerCapture));
    EXPECT_CALL(mock, TransGetUidAndPid).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetDLAuthCapacity).WillRepeatedly(Return(SOFTBUS_TRANS_NODE_NOT_FOUND));
    TestDoAsyncGetLaneInfo(param, &laneHandle);
    ASSERT_TRUE(g_isAllocListenerCaptured);
    EXPECT_EQ(100, g_capturedAllocInfo.qosRequire.minBW);
    EXPECT_EQ(50, g_capturedAllocInfo.qosRequire.maxLaneLatency);
    EXPECT_EQ(20, g_capturedAllocInfo.qosRequire.minLaneLatency);
    EXPECT_EQ(1, static_cast<int32_t>(g_capturedAllocInfo.qosRequire.rttLevel));
    EXPECT_TRUE(g_capturedAllocInfo.qosRequire.continuousTask);
    EXPECT_TRUE(g_capturedAllocInfo.qosRequire.reuseBestEffort);
    EXPECT_TRUE(g_capturedAllocInfo.qosRequire.ratePreference);
    TestCleanSocketChannelInfo();
    TestFreeSessionParam(param);
}

/*
 * @tc.name: TransFillAppInfoByConnOptTest001
 * @tc.desc: trans fill app info by conn opt returns directly and keeps fields unchanged when any param is null,
 *           static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransFillAppInfoByConnOptTest001, TestSize.Level1)
{
    SessionParam param;
    AppInfo appInfo;
    LaneConnInfo connInnerInfo;
    ConnectOption connOpt;
    TransEventExtra extra;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&connInnerInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    TransFillAppInfoByConnOpt(nullptr, &appInfo, &connInnerInfo, &connOpt, &extra);
    TransFillAppInfoByConnOpt(&param, nullptr, &connInnerInfo, &connOpt, &extra);
    TransFillAppInfoByConnOpt(&param, &appInfo, nullptr, &connOpt, &extra);
    TransFillAppInfoByConnOpt(&param, &appInfo, &connInnerInfo, nullptr, &extra);
    TransFillAppInfoByConnOpt(&param, &appInfo, &connInnerInfo, &connOpt, nullptr);
    EXPECT_EQ(0, appInfo.connectType);
    EXPECT_EQ(0, appInfo.myData.sessionId);
    EXPECT_EQ(0, extra.linkType);
    EXPECT_TRUE(extra.peerUdid == nullptr);
}

/*
 * @tc.name: TransFillAppInfoByConnOptTest002
 * @tc.desc: trans fill app info by conn opt fills app info and extra from conn opt, copies p2p localIp when
 *           osType is OTHER_OS_TYPE and reports unknow osType when osType is negative,
 *           static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransFillAppInfoByConnOptTest002, TestSize.Level1)
{
    SessionParam param;
    AppInfo appInfo;
    LaneConnInfo connInnerInfo;
    ConnectOption connOpt;
    TransEventExtra extra;
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&connInnerInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    param.sessionId = TEST_SESSION_ID;
    appInfo.osType = OTHER_OS_TYPE;
    connInnerInfo.type = LANE_P2P;
    int32_t ret = strcpy_s(connInnerInfo.connInfo.p2p.localIp, IP_LEN, TEST_P2P_IP);
    ASSERT_EQ(EOK, ret);
    connOpt.type = CONNECT_P2P;
    TransFillAppInfoByConnOpt(&param, &appInfo, &connInnerInfo, &connOpt, &extra);
    EXPECT_EQ(extra.peerUdid, appInfo.peerUdid);
    EXPECT_EQ(OTHER_OS_TYPE, extra.osType);
    EXPECT_EQ(CONNECT_P2P, extra.linkType);
    EXPECT_EQ(CONNECT_P2P, appInfo.connectType);
    EXPECT_EQ(TEST_SESSION_ID, appInfo.myData.sessionId);
    EXPECT_STREQ(TEST_P2P_IP, appInfo.myData.addr);
    appInfo.osType = -1;
    TransFillAppInfoByConnOpt(&param, &appInfo, &connInnerInfo, &connOpt, &extra);
    EXPECT_EQ(UNKNOW_OS_TYPE, extra.osType);
}

/*
 * @tc.name: TransBuildLaneAllocFailEventTest001
 * @tc.desc: trans build lane alloc fail event fills extra from app info and sets failed result when reason
 *           is error, static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransBuildLaneAllocFailEventTest001, TestSize.Level1)
{
    AppInfo appInfo;
    SessionParam param;
    TransEventExtra extra;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    int32_t ret = strcpy_s(appInfo.peerUdid, DEVICE_ID_SIZE_MAX, TEST_NETWORK_ID);
    ASSERT_EQ(EOK, ret);
    ret = strcpy_s(appInfo.peerVersion, DEVICE_VERSION_SIZE_MAX, TEST_P2P_IP);
    ASSERT_EQ(EOK, ret);
    appInfo.osType = OTHER_OS_TYPE;
    param.peerDeviceId = TEST_DEVICE_ID;
    TransInfo transInfo = { .channelId = TEST_CHANNEL_ID, .channelType = CHANNEL_TYPE_TCP_DIRECT };
    TransBuildLaneAllocFailEvent(&extra, &transInfo, &appInfo, &param, SOFTBUS_TRANS_GET_LANE_INFO_ERR);
    EXPECT_STREQ(TEST_NETWORK_ID, extra.peerUdid);
    EXPECT_STREQ(TEST_P2P_IP, extra.peerDevVer);
    EXPECT_EQ(OTHER_OS_TYPE, extra.osType);
    EXPECT_EQ(TEST_CHANNEL_ID, extra.channelId);
    EXPECT_EQ(SOFTBUS_TRANS_GET_LANE_INFO_ERR, extra.errcode);
    EXPECT_EQ(EVENT_STAGE_RESULT_FAILED, extra.result);
}

/*
 * @tc.name: TransBuildLaneAllocFailEventTest002
 * @tc.desc: trans build lane alloc fail event with zero-initialized app info sets ok result and invalid
 *           channel id when reason is SOFTBUS_OK,
 *           static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, TransBuildLaneAllocFailEventTest002, TestSize.Level1)
{
    AppInfo appInfo;
    SessionParam param;
    TransEventExtra extra;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&param, sizeof(SessionParam), 0, sizeof(SessionParam));
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    param.peerDeviceId = TEST_DEVICE_ID;
    TransInfo transInfo = { .channelId = INVALID_CHANNEL_ID, .channelType = CHANNEL_TYPE_BUTT };
    TransBuildLaneAllocFailEvent(&extra, &transInfo, &appInfo, &param, SOFTBUS_OK);
    EXPECT_EQ(SOFTBUS_OK, extra.errcode);
    EXPECT_EQ(EVENT_STAGE_RESULT_OK, extra.result);
    EXPECT_EQ(INVALID_CHANNEL_ID, extra.channelId);
}

/*
 * @tc.name: RecordFailOpenSessionKpiTest001
 * @tc.desc: record fail open session kpi records fail kpi with valid app info and conn info,
 *           static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, RecordFailOpenSessionKpiTest001, TestSize.Level1)
{
    AppInfo appInfo;
    LaneConnInfo connInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    int32_t ret = strcpy_s(appInfo.myData.pkgName, PKG_NAME_SIZE_MAX, "ohos.test.pkg");
    ASSERT_EQ(EOK, ret);
    appInfo.timeStart = 0;
    connInfo.type = LANE_P2P;
    EXPECT_NO_FATAL_FAILURE(RecordFailOpenSessionKpi(&appInfo, &connInfo, appInfo.timeStart));
}

/*
 * @tc.name: RecordFailOpenSessionKpiTest002
 * @tc.desc: record fail open session kpi records fail kpi with butt link type, empty pkg name and negative
 *           time start, static function is called directly since the product source file is included
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLanePendingPart2Test, RecordFailOpenSessionKpiTest002, TestSize.Level1)
{
    AppInfo appInfo;
    LaneConnInfo connInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memset_s(&connInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    connInfo.type = LANE_LINK_TYPE_BUTT;
    EXPECT_NO_FATAL_FAILURE(RecordFailOpenSessionKpi(&appInfo, &connInfo, -1));
}

} // namespace OHOS