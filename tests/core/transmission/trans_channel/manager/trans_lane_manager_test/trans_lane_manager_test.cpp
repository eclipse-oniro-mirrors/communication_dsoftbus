/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "g_enhance_lnn_func.h"
#include "softbus_adapter_mem.h"
#include "trans_channel_common.c"
#include "trans_lane_manager.c"
#include "trans_manager_mock.h"

using namespace testing;
using namespace testing::ext;

namespace {
int32_t g_cancelWifiDirectRet = SOFTBUS_OK;
char g_cancelWifiDirectSessionName[SESSION_NAME_SIZE_MAX] = {0}; // NOLINT

int32_t DcWifiDirectExclusiveCancelBySessionNameStub(const char *sessionName)
{
    if (sessionName != nullptr) {
        (void)strcpy_s(g_cancelWifiDirectSessionName, SESSION_NAME_SIZE_MAX, sessionName);
    } else {
        g_cancelWifiDirectSessionName[0] = '\0';
    }
    return g_cancelWifiDirectRet;
}
}

namespace OHOS {
#define TEST_SESSION_NAME "com.softbus.transmission.test"
#define TEST_CONN_IP "192.168.8.1"
#define TEST_AUTH_PORT 6000
#define TEST_AUTH_DATA "test auth message data"
#define TEST_PKG_NAME "com.test.trans.demo.pkgname"

static SessionAttribute g_sessionAttr[] = {
    {.dataType = TYPE_MESSAGE},
    {.dataType = TYPE_BYTES},
    {.dataType = TYPE_FILE},
    {.dataType = TYPE_STREAM},
    {.dataType = LANE_T_BUTT},
};

class TransLaneManagerTest : public testing::Test {
public:
    TransLaneManagerTest(void)
    {}
    ~TransLaneManagerTest(void)
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp(void) override
    {}
    void TearDown(void) override
    {}
};

static DcWifiDirectExclusiveCancelBySessionNameFunc g_oldCancelBySessionNameFunc = nullptr;

void TransLaneManagerTest::SetUpTestCase(void)
{
    LnnEnhanceFuncList *funcList = LnnEnhanceFuncListGet();
    if (funcList != nullptr) {
        g_oldCancelBySessionNameFunc = funcList->dcWifiDirectExclusiveCancelBySessionName;
        funcList->dcWifiDirectExclusiveCancelBySessionName = DcWifiDirectExclusiveCancelBySessionNameStub;
    }
}

void TransLaneManagerTest::TearDownTestCase(void)
{
    LnnEnhanceFuncList *funcList = LnnEnhanceFuncListGet();
    if (funcList != nullptr) {
        funcList->dcWifiDirectExclusiveCancelBySessionName = g_oldCancelBySessionNameFunc;
    }
}

/*
 * @tc.name: GetTransSessionInfoByLane001
 * @tc.desc: GetTransSessionInfoByLane with valid params does not crash.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, GetTransSessionInfoByLane001, TestSize.Level1)
{
    TransLaneInfo *laneItem = reinterpret_cast<TransLaneInfo *>(SoftBusCalloc(sizeof(TransLaneInfo)));
    ASSERT_TRUE(laneItem != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    GetTransSessionInfoByLane(laneItem, appInfo);

    SoftBusFree(laneItem);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: ConvertLaneLinkTypeToDumper001
 * @tc.desc: ConvertLaneLinkTypeToDumper maps all lane link types to correct dumper types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, ConvertLaneLinkTypeToDumper001, TestSize.Level1)
{
    EXPECT_EQ(DUMPER_LANE_BR, ConvertLaneLinkTypeToDumper(LANE_BR));
    EXPECT_EQ(DUMPER_LANE_BLE, ConvertLaneLinkTypeToDumper(LANE_BLE));
    EXPECT_EQ(DUMPER_LANE_SLE, ConvertLaneLinkTypeToDumper(LANE_SLE));
    EXPECT_EQ(DUMPER_LANE_P2P, ConvertLaneLinkTypeToDumper(LANE_P2P));
    EXPECT_EQ(DUMPER_LANE_WLAN, ConvertLaneLinkTypeToDumper(LANE_WLAN_2P4G));
    EXPECT_EQ(DUMPER_LANE_WLAN, ConvertLaneLinkTypeToDumper(LANE_WLAN_5G));
    EXPECT_EQ(DUMPER_LANE_ETH, ConvertLaneLinkTypeToDumper(LANE_ETH));
    EXPECT_EQ(DUMPER_LANE_LINK_TYPE_BUTT, ConvertLaneLinkTypeToDumper(LANE_LINK_TYPE_BUTT));
}

/*
 * @tc.name: TransChannelInit001
 * @tc.desc: TransLaneMgrInit and TransLaneMgrDeinit lifecycle.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransChannelInit001, TestSize.Level1)
{
    int32_t ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransLaneMgrDeinit();
}

/*
 * @tc.name: TransLaneChannelForEachShowInfo001
 * @tc.desc: TransLaneChannelForEachShowInfo before and after init.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransLaneChannelForEachShowInfo001, TestSize.Level1)
{
    int32_t fd = 1;
    TransLaneMgrDeinit();
    TransLaneChannelForEachShowInfo(fd);

    int32_t ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransLaneChannelForEachShowInfo(fd);
}

/*
 * @tc.name: TransLaneMgrAddLane001
 * @tc.desc: TransLaneMgrAddLane with invalid params, valid params, duplicate, and null connInfo.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransLaneMgrAddLane001, TestSize.Level1)
{
    uint32_t laneHandle = 1;
    bool isQosLane = false;
    TransInfo transInfo = {
        .channelId = 2112,
        .channelType = 2112
    };
    AppInfoData *myData = reinterpret_cast<AppInfoData *>(SoftBusCalloc(sizeof(AppInfoData)));
    ASSERT_TRUE(myData != nullptr);
    LaneConnInfo *connInfo = reinterpret_cast<LaneConnInfo *>(SoftBusCalloc(sizeof(LaneConnInfo)));
    ASSERT_TRUE(connInfo != nullptr);

    TransLaneMgrDeinit();
    int32_t ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransLaneMgrDeinit();

    ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransLaneMgrAddLane(&transInfo, nullptr, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    transInfo.channelId = 1;
    transInfo.channelType = 2;
    isQosLane = true;
    ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_ALREADY_EXISTED, ret);
    ret = TransGetChannelInfoByLaneHandle(laneHandle, &transInfo.channelId, &transInfo.channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(myData);
    SoftBusFree(connInfo);
}

/*
 * @tc.name: TransLaneMgrDelLane001
 * @tc.desc: TransLaneMgrDelLane before init, after add, and after deinit.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransLaneMgrDelLane001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t channelType = 1;
    TransInfo transInfo = { .channelId = channelId, .channelType = channelType };
    AppInfoData *myData = reinterpret_cast<AppInfoData *>(SoftBusCalloc(sizeof(AppInfoData)));
    ASSERT_TRUE(myData != nullptr);
    int32_t pid = 1;
    int32_t ret = strcpy_s(myData->pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME);
    EXPECT_EQ(SOFTBUS_OK, ret);
    myData->pid = pid;
    LaneConnInfo *connInfo = reinterpret_cast<LaneConnInfo *>(SoftBusCalloc(sizeof(LaneConnInfo)));
    ASSERT_TRUE(connInfo != nullptr);
    TransLaneMgrDeinit();
    ret = TransLaneMgrDelLane(channelId, channelType, true);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    uint32_t laneHandle = 1;
    int32_t isQosLane = false;
    ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetLaneHandleByChannelId(channelId, &laneHandle);
    EXPECT_EQ(SOFTBUS_OK, ret);
    uint64_t laneId = 1;
    ret = TransGetLaneIdByChannelId(channelId, &laneId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ConnectType connectType;
    ret = TransGetConnectTypeByChannelId(channelId, &connectType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransLaneMgrDelLane(channelId, channelType, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransLaneMgrAddLane(&transInfo, connInfo, laneHandle, isQosLane, myData);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransLaneMgrDeathCallback(TEST_PKG_NAME, pid);
    TransLaneMgrDeinit();
    ret = TransLaneMgrDelLane(channelId, channelType, true);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    SoftBusFree(myData);
    SoftBusFree(connInfo);
}

/*
 * @tc.name: TransLaneMgrDeathCallback001
 * @tc.desc: TransLaneMgrDeathCallback before init and with invalid pid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransLaneMgrDeathCallback001, TestSize.Level1)
{
    int32_t pid = 2112;
    const char *pkgName = TEST_PKG_NAME;

    TransLaneMgrDeinit();
    TransLaneMgrDeathCallback(pkgName, pid);

    int32_t ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    pid = -1;
    TransLaneMgrDeathCallback(pkgName, pid);
    TransLaneMgrDeinit();
}

/*
 * @tc.name: TransGetLaneReqIdByChannelId001
 * @tc.desc: TransGetLaneHandleByChannelId with null output and not found channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetLaneReqIdByChannelId001, TestSize.Level1)
{
    int32_t channelId = 2112;

    int32_t ret = TransGetLaneHandleByChannelId(channelId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    channelId = -1;
    uint32_t laneHandle = 22;
    ret = TransGetLaneHandleByChannelId(channelId, &laneHandle);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransGetChannelInfoByLaneReqId001
 * @tc.desc: TransGetChannelInfoByLaneHandle with null params and not found lane.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetChannelInfoByLaneReqId001, TestSize.Level1)
{
    uint32_t laneHandle = 0;

    int32_t ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransLaneMgrDeinit();

    int32_t channelType = 2112;
    ret = TransGetChannelInfoByLaneHandle(laneHandle, nullptr, &channelType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    int32_t channelId = 2112;
    ret = TransGetChannelInfoByLaneHandle(laneHandle, &channelId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetChannelInfoByLaneHandle(laneHandle, &channelId, &channelType);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransSocketChannelInfoTest001
 * @tc.desc: Socket channel info lifecycle: add, query, update, delete.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransSocketChannelInfoTest001, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    CoreSessionState state;
    ret = TransGetSocketChannelStateBySession(sessionName, sessionId, &state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(state, CORE_SESSION_STATE_INIT);
    int32_t channelId = 1;
    int32_t channelType = CHANNEL_TYPE_TCP_DIRECT;
    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    uint32_t lanHandele = 1;
    ret = TransMultipathUpdateLane(sessionName, sessionId, lanHandele, false, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    lanHandele = INVALID_CHANNEL_ID;
    ret = TransGetSocketChannelLaneInfoBySession(sessionName, sessionId, &lanHandele, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(lanHandele, 1);
    ret = TransGetSocketChannelStateByChannel(channelId, channelType, &state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(state, CORE_SESSION_STATE_INIT);
    ret = TransSetSocketChannelStateByChannel(channelId, channelType, CORE_SESSION_STATE_CHANNEL_OPENED);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetSocketChannelStateBySession(sessionName, sessionId, &state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(state, CORE_SESSION_STATE_CHANNEL_OPENED);
    ret = TransSetSocketChannelStateBySession(sessionName, sessionId, CORE_SESSION_STATE_CANCELLING);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetSocketChannelStateByChannel(channelId, channelType, &state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(state, CORE_SESSION_STATE_CANCELLING);
    int32_t pid = -1;
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId, &pid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(pid, 0);
    ret = TransDeleteSocketChannelInfoByChannel(channelId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransDeleteSocketChannelInfoBySession(sessionName, sessionId);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    ret = TransDeleteSocketChannelInfoByPid(pid);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    TransSocketLaneMgrDeinit();
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: TransAddSocketChannelInfoMultipathTest001
 * @tc.desc: TransAddSocketChannelInfoMultipathTest001.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransAddSocketChannelInfoMultipathTest001, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t ret = TransAddSocketChannelInfoMultipath(
        nullptr, 0, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransAddSocketChannelInfoMultipath(
        sessionName, 0, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: TransUpdateSocketChannelInfoTest001
 * @tc.desc: TransUpdateSocketChannelInfoTest001.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransUpdateSocketChannelInfoTest001, TestSize.Level1)
{
    int32_t sessionId = 1;
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t ret = TransUpdateSocketChannelInfo(nullptr, 0);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_NAME, ret);

    ret = TransUpdateSocketChannelInfo(sessionName, 0);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_ID, ret);

    ret = TransUpdateSocketChannelInfo(sessionName, sessionId);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransUpdateSocketChannelInfo(sessionName, sessionId);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_ID, ret);

    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransUpdateSocketChannelInfo(sessionName, sessionId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransGetSocketChannelStateBySession001
 * @tc.desc: TransGetSocketChannelStateBySession001.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSocketChannelStateBySession001, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    CoreSessionState state;
    int32_t ret = TransGetSocketChannelStateBySession(sessionName, sessionId, &state);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    uint32_t laneHandle = 1;
    ret = TransGetSocketChannelLaneInfoBySession(sessionName, sessionId, &laneHandle, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    int32_t pid = 1;
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId, &pid);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    ret = TransSocketLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetSocketChannelStateBySession(sessionName, sessionId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGetSocketChannelStateBySession(sessionName, sessionId + 1, &state);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId + 1, &pid);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    ret = TransGetSocketChannelLaneInfoBySession(sessionName, sessionId + 1, &laneHandle, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    uint64_t laneId = 1;
    ret = TransGetLaneIdByChannelId(0, &laneId);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransGetSocketChannelStateReserveBySession001
 * @tc.desc: TransGetSocketChannelStateReserveBySession001.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSocketChannelStateReserveBySession001, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    CoreSessionState state;
    int32_t ret = TransGetSocketChannelStateReserveBySession(nullptr, sessionId, &state);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_NAME, ret);

    ret = TransGetSocketChannelStateReserveBySession(sessionName, INVALID_SESSION_ID, &state);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_ID, ret);
}

/*
 * @tc.name: TransGetSocketChannelStateReserveBySession002
 * @tc.desc: TransGetSocketChannelStateReserveBySession002.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSocketChannelStateReserveBySession002, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    CoreSessionState state;
    int32_t ret = TransGetSocketChannelStateReserveBySession(sessionName, sessionId, &state);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    uint32_t laneHandle = 1;
    ret = TransGetSocketChannelLaneInfoBySession(sessionName, sessionId, &laneHandle, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    int32_t pid = 1;
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId, &pid);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    ret = TransSocketLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransGetSocketChannelStateBySession(sessionName, sessionId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGetSocketChannelStateReserveBySession(sessionName, sessionId + 1, &state);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    ret = TransGetPidFromSocketChannelInfoBySession(sessionName, sessionId + 1, &pid);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    ret = TransGetSocketChannelLaneInfoBySession(sessionName, sessionId + 1, &laneHandle, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    uint64_t laneId = 1;
    ret = TransGetLaneIdByChannelId(0, &laneId);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: IsSingleValidLaneHandleTest
 * @tc.desc: IsSingleValidLaneHandleTest.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, IsSingleValidLaneHandleTest, TestSize.Level1)
{
    int32_t laneHandle = INVALID_LANE_REQ_ID;
    int32_t laneHandleReserve = INVALID_LANE_REQ_ID;
    bool ret = IsSingleValidLaneHandle(1, laneHandleReserve);
    EXPECT_TRUE(ret);

    ret = IsSingleValidLaneHandle(1, 1);
    EXPECT_FALSE(ret);

    ret = IsSingleValidLaneHandle(laneHandle, 1);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: CopySessionParamExtensionTest
 * @tc.desc: CopySessionParamExtensionTest.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CopySessionParamExtensionTest, TestSize.Level1)
{
    SessionParam *sourceParam = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    SessionParam *targetParam = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    int32_t ret = CopySessionParamExtension(nullptr, targetParam);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = CopySessionParamExtension(sourceParam, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(sourceParam);
    SoftBusFree(targetParam);
}

/*
 * @tc.name: TransGetSessionParamByChannelIdTest
 * @tc.desc: TransGetSessionParamByChannelIdTest.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSessionParamByChannelIdTest, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t channelId = 1;
    SessionParam *param = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    int32_t ret = TransGetSessionParamByChannelId(INVALID_CHANNEL_ID, param);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransGetSessionParamByChannelId(channelId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransGetSessionParamByChannelId(channelId, param);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransGetSessionParamByChannelId(channelId, param);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, channelId, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ret = TransGetSessionParamByChannelId(channelId, param);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);

    SessionAttribute attr;
    attr.dataType = TYPE_FILE;
    SessionParam addParam = {
        .sessionName = "testSessionName",
        .peerSessionName = "testPeerSessionName",
        .peerDeviceId = "testPeerDeviceId",
        .groupId = "testGroupId",
        .attr = &attr,
    };
    ret = TransAddSessionParamBySessionId(sessionName, sessionId, &addParam);
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = TransGetSessionParamByChannelId(channelId, param);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(param);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransGetSessionParamByChannelIdNonMultipath001
 * @tc.desc: TransGetSessionParamByChannelId finds a non-multipath socket through
 *           the fallback lookup by channelId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSessionParamByChannelIdNonMultipath001, TestSize.Level1)
{
    TransSocketLaneMgrDeinit();
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t channelId = 1;
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, channelId, CHANNEL_TYPE_TCP_DIRECT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    SessionAttribute attr;
    attr.dataType = TYPE_FILE;
    SessionParam addParam = {
        .sessionName = "testSessionName",
        .peerSessionName = "testPeerSessionName",
        .peerDeviceId = "testPeerDeviceId",
        .groupId = "testGroupId",
        .attr = &attr,
    };
    ret = TransAddSessionParamBySessionId(sessionName, sessionId, &addParam);
    ASSERT_EQ(SOFTBUS_OK, ret);

    SessionParam *param = static_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    ASSERT_TRUE(param != nullptr);
    ret = TransGetSessionParamByChannelId(channelId, param);
    ASSERT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(0, strcmp(param->sessionName, sessionName));

    ClearSessionParamMemory(param);
    SoftBusFree(param);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransGetSessionParamByChannelIdFallbackMiss001
 * @tc.desc: TransGetSessionParamByChannelId returns SOFTBUS_NOT_FIND when the
 *           fallback lookup iterates all sockets without a channelId match.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetSessionParamByChannelIdFallbackMiss001, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t storedChannelId = 1;
    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, storedChannelId, CHANNEL_TYPE_TCP_DIRECT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);

    SessionParam *param = static_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    ASSERT_TRUE(param != nullptr);
    ret = TransGetSessionParamByChannelId(storedChannelId + 1, param);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    SoftBusFree(param);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: CopyAppInfoFromSessionParam001
 * @tc.desc: CopyAppInfoFromSessionParam with uninitialized sessionParam returns invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CopyAppInfoFromSessionParam001, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    SessionParam *sessionParam = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    EXPECT_TRUE(sessionParam != nullptr);
    (void)memcpy_s(appInfo->peerData.deviceId, DEVICE_ID_SIZE_MAX, "test", DEVICE_ID_SIZE_MAX);

    int32_t ret = CopyAppInfoFromSessionParam(appInfo, sessionParam);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    SoftBusFree(appInfo);
    SoftBusFree(sessionParam);
}

/*
 * @tc.name: TransGetChannelType001
 * @tc.desc: TransGetChannelType for various lane types and session data types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetChannelType001, TestSize.Level1)
{
    SessionParam *param = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    ASSERT_TRUE(param != nullptr);

    int32_t tmp = 0;
    param->attr = &g_sessionAttr[tmp];

    LaneConnInfo *connInfo = reinterpret_cast<LaneConnInfo *>(SoftBusCalloc(sizeof(LaneConnInfo)));
    ASSERT_TRUE(connInfo != nullptr);

    TransInfo *transInfo = reinterpret_cast<TransInfo *>(SoftBusCalloc(sizeof(TransInfo)));
    ASSERT_TRUE(transInfo != nullptr);

    transInfo->channelType = TransGetChannelType(nullptr, connInfo->type);
    EXPECT_EQ(CHANNEL_TYPE_BUTT, transInfo->channelType);

    connInfo->type = LANE_BR;
    transInfo->channelType = TransGetChannelType(param, connInfo->type);
    EXPECT_EQ(CHANNEL_TYPE_PROXY, transInfo->channelType);

    connInfo->type = LANE_P2P;
    tmp = 2;
    param->attr = &g_sessionAttr[tmp];
    transInfo->channelType = TransGetChannelType(param, connInfo->type);
    EXPECT_EQ(CHANNEL_TYPE_UDP, transInfo->channelType);

    tmp = 0;
    param->attr = &g_sessionAttr[tmp];
    connInfo->type = LANE_BR;
    transInfo->channelType = TransGetChannelType(param, connInfo->type);
    EXPECT_EQ(CHANNEL_TYPE_PROXY, transInfo->channelType);
    connInfo->type = LANE_P2P;

    tmp = 1;
    param->attr = &g_sessionAttr[tmp];
    transInfo->channelType = TransGetChannelType(param, connInfo->type);
    EXPECT_EQ(CHANNEL_TYPE_TCP_DIRECT, transInfo->channelType);

    SoftBusFree(param);
    SoftBusFree(connInfo);
    SoftBusFree(transInfo);
}

/*
 * @tc.name: FindConfigType001
 * @tc.desc: FindConfigType for default and auth byte business types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, FindConfigType001, TestSize.Level1)
{
    int32_t channelType = 0;
    int32_t businessType = 0;

    int32_t ret = FindConfigType(channelType, businessType);
    EXPECT_EQ(SOFTBUS_CONFIG_TYPE_MAX, ret);

    channelType = CHANNEL_TYPE_AUTH;
    businessType = BUSINESS_TYPE_BYTE;
    ret = FindConfigType(channelType, businessType);
    EXPECT_EQ(SOFTBUS_INT_AUTH_MAX_BYTES_LENGTH, ret);
}

/*
 * @tc.name: ConvertLaneLinkTypeToConnectType001
 * @tc.desc: ConvertLaneLinkTypeToConnectType for all lane link types.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, ConvertLaneLinkTypeToConnectType001, TestSize.Level1)
{
    ConnectType ret = ConvertLaneLinkTypeToConnectType(LANE_BR);
    EXPECT_EQ(CONNECT_BR, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_BLE);
    EXPECT_EQ(CONNECT_BLE, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_P2P);
    EXPECT_EQ(CONNECT_P2P, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_WLAN_5G);
    EXPECT_EQ(CONNECT_TCP, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_P2P_REUSE);
    EXPECT_EQ(CONNECT_P2P_REUSE, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_COC_DIRECT);
    EXPECT_EQ(CONNECT_BLE_DIRECT, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_HML);
    EXPECT_EQ(CONNECT_HML, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_BLE_REUSE);
    EXPECT_EQ(CONNECT_BLE, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_SLE);
    EXPECT_EQ(CONNECT_SLE, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_SLE_DIRECT);
    EXPECT_EQ(CONNECT_SLE_DIRECT, ret);
    ret = ConvertLaneLinkTypeToConnectType(LANE_LINK_TYPE_BUTT);
    EXPECT_EQ(CONNECT_TYPE_MAX, ret);
}

/*
 * @tc.name: TransGetConnectTypeByChannelId001
 * @tc.desc: TransGetConnectTypeByChannelId with null output and invalid channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetConnectTypeByChannelId001, TestSize.Level1)
{
    int32_t ret = TransGetConnectTypeByChannelId(1, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ConnectType type = CONNECT_TCP;
    ret = TransGetConnectTypeByChannelId(1, &type);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_ID, ret);
}

/*
 * @tc.name: TransGetTransLaneInfoByLaneHandle001
 * @tc.desc: TransGetTransLaneInfoByLaneHandle with null param, before init, and not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetTransLaneInfoByLaneHandle001, TestSize.Level1)
{
    TransLaneMgrDeinit();
    int32_t ret = TransGetTransLaneInfoByLaneHandle(1, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    TransLaneInfo info;
    ret = TransGetTransLaneInfoByLaneHandle(1, &info);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    TransLaneMgrInit();
    ret = TransGetTransLaneInfoByLaneHandle(1, &info);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
    TransLaneMgrDeinit();
}

/*
 * @tc.name: TransDeleteSocketChannelInfoReserveBySessionTest001
 * @tc.desc: TransDeleteSocketChannelInfoReserveBySession test
 *           use the wrong param expected return failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransDeleteSocketChannelInfoReserveBySessionTest001, TestSize.Level1)
{
    int32_t sessionId = 10;
    int32_t ret = TransClearSocketChannelInfoReserveBySession(nullptr, sessionId);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_NAME, ret);

    ret = TransClearSocketChannelInfoReserveBySession("testsessionname", INVALID_SESSION_ID);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_ID, ret);

    ret = TransClearSocketChannelInfoReserveBySession("testsessionname", sessionId);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransClearSocketChannelInfoReserveBySession("testsessionname", sessionId);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    ret = TransAddSocketChannelInfo(
        "testsessionname", sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransClearSocketChannelInfoReserveBySession("testsessionname", sessionId);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransGetMultipathReallocList001
 * @tc.desc: TransMultipathGetReallocList with null, empty list, and after adding realloc channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransGetMultipathReallocList001, TestSize.Level1)
{
    ListNode multipathReallocList;
    ListInit(&multipathReallocList);
    TransMultipathGetReallocList(nullptr);

    TransMultipathGetReallocList(&multipathReallocList);
    EXPECT_TRUE(IsListEmpty(&multipathReallocList));

    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    TransMultipathGetReallocList(&multipathReallocList);
    EXPECT_TRUE(IsListEmpty(&multipathReallocList));

    ret = TransAddSocketChannelInfoMultipath(
        "testSessionName", 1, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateLane("testSessionName", 1, 123456789, true, true);
    ASSERT_EQ(SOFTBUS_OK, ret);
    TransMultipathGetReallocList(&multipathReallocList);
    EXPECT_FALSE(IsListEmpty(&multipathReallocList));

    ReallocInfo *reallocNode = nullptr;
    ReallocInfo *reallocNodeNext = nullptr;
    LIST_FOR_EACH_ENTRY_SAFE(reallocNode, reallocNodeNext, (ListNode *)(&multipathReallocList), ReallocInfo, node) {
        ListDelete(&(reallocNode->node));
        SoftBusFree(reallocNode);
    }

    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: CheckNeedReallocSecondLane001
 * @tc.desc: TransMultipathNeedReallocSecondLane before init, after init, and after adding channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CheckNeedReallocSecondLane001, TestSize.Level1)
{
    int32_t channelId = 1024;
    bool needRealloc = TransMultipathNeedReallocSecondLane(channelId);
    EXPECT_FALSE(needRealloc);

    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    needRealloc = TransMultipathNeedReallocSecondLane(channelId);
    EXPECT_FALSE(needRealloc);

    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t channelType = CHANNEL_TYPE_UDP;
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId, channelType);
    ASSERT_EQ(SOFTBUS_OK, ret);
    needRealloc = TransMultipathNeedReallocSecondLane(channelId);
    EXPECT_TRUE(needRealloc);

    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransAddSessionParamBySessionId001
 * @tc.desc: TransAddSessionParamBySessionId with invalid params, before init, and not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransAddSessionParamBySessionId001, TestSize.Level1)
{
    SessionParam *param = reinterpret_cast<SessionParam *>(SoftBusCalloc(sizeof(SessionParam)));
    EXPECT_TRUE(param != nullptr);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t ret = TransAddSessionParamBySessionId(sessionName, INVALID_SESSION_ID, param);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransAddSessionParamBySessionId(nullptr, sessionId, param);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransAddSessionParamBySessionId(sessionName, sessionId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransAddSessionParamBySessionId(sessionName, sessionId, param);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransSocketLaneMgrInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransAddSessionParamBySessionId(sessionName, sessionId, param);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    ret = TransAddSocketChannelInfo(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransAddSessionParamBySessionId(sessionName, sessionId, param);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);

    ClearSessionParamMemory(param);
    SoftBusFree(param);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: CreateReallocNode001
 * @tc.desc: CreateReallocNode with null input and valid input.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CreateReallocNode001, TestSize.Level1)
{
    ReallocInfo *reallocNode = CreateReallocNode(nullptr);
    EXPECT_EQ(nullptr, reallocNode);

    SocketWithChannelInfo *socketChannelInfo =
        reinterpret_cast<SocketWithChannelInfo *>(SoftBusCalloc(sizeof(SocketWithChannelInfo)));
    reallocNode = CreateReallocNode(socketChannelInfo);
    EXPECT_NE(nullptr, reallocNode);

    SoftBusFree(reallocNode);
    SoftBusFree(socketChannelInfo);
}

/*
 * @tc.name: TransUpdateSocketChannelInfoBySession001
 * @tc.desc: test TransUpdateSocketChannelInfoBySession for multi path.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransUpdateSocketChannelInfoBySession001, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t channelId = 1;
    int32_t channelType = CHANNEL_TYPE_UDP;
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId + 1, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransSetSocketChannelStateByChannel(channelId + 1, channelType, CORE_SESSION_STATE_CHANNEL_OPENED);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransUpdateSocketChannelLaneInfoBySession001
 * @tc.desc: test TransUpdateSocketChannelLaneInfoBySession for multi path.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransUpdateSocketChannelLaneInfoBySession001, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    uint32_t laneHandle = 123456789;
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = TransMultipathUpdateLane(sessionName, sessionId, laneHandle, true, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateLane(sessionName, sessionId, laneHandle + 1, true, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransDeleteSocketChannelInfoByChannel001
 * @tc.desc: test TransDeleteSocketChannelInfoByChannel for multi path.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransDeleteSocketChannelInfoByChannel001, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t channelId = 1;
    int32_t channelType = CHANNEL_TYPE_UDP;
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateChannel(sessionName, sessionId, channelId + 1, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransDeleteSocketChannelInfoByChannel(channelId + 1, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransDeleteSocketChannelInfoByChannel002
 * @tc.desc: test TransDeleteSocketChannelInfoByChannel promotes reserve to primary when primary deleted
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransDeleteSocketChannelInfoByChannel002, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t primaryId = 1;
    int32_t reserveId = 2;
    int32_t channelType = CHANNEL_TYPE_UDP;
    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);

    ret = TransMultipathUpdateChannel(sessionName, sessionId, primaryId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransMultipathUpdateChannel(sessionName, sessionId, reserveId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransSetSocketChannelStateByChannel(primaryId, channelType, CORE_SESSION_STATE_CHANNEL_OPENED);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransSetSocketChannelStateByChannel(reserveId, channelType, CORE_SESSION_STATE_LAN_COMPLETE);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransDeleteSocketChannelInfoByChannel(primaryId, channelType);
    EXPECT_EQ(SOFTBUS_OK, ret);

    CoreSessionState state = CORE_SESSION_STATE_INIT;
    ret = TransGetSocketChannelStateByChannel(reserveId, channelType, &state);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(state, CORE_SESSION_STATE_LAN_COMPLETE);

    ret = TransGetSocketChannelStateByChannel(primaryId, channelType, &state);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    ret = TransDeleteSocketChannelInfoBySession(sessionName, sessionId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: TransSetSocketChannelStateReserveBySession001
 * @tc.desc: test TransSetSocketChannelStateReserveBySession.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransSetSocketChannelStateReserveBySession001, TestSize.Level1)
{
    char sessionName[SESSION_NAME_SIZE_MAX] = "testSessionName";
    int32_t sessionId = 1;
    int32_t ret = TransSetSocketChannelStateReserveBySession(nullptr, sessionId, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_NAME, ret);

    ret = TransSetSocketChannelStateReserveBySession(sessionName, INVALID_SESSION_ID, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_SESSION_ID, ret);

    ret = TransSetSocketChannelStateReserveBySession(sessionName, sessionId, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSetSocketChannelStateReserveBySession(sessionName, sessionId, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    ret = TransAddSocketChannelInfoMultipath(
        sessionName, sessionId, INVALID_CHANNEL_ID, CHANNEL_TYPE_BUTT, CORE_SESSION_STATE_INIT);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = TransSetSocketChannelStateReserveBySession(sessionName, sessionId, CORE_SESSION_STATE_INIT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransSocketLaneMgrDeinit();
}

/*
 * @tc.name: CancelWifiDirectExclusiveTest002
 * @tc.desc: test CancelWifiDirectExclusive aborts when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CancelWifiDirectExclusiveTest002, TestSize.Level1)
{
    g_cancelWifiDirectSessionName[0] = '\0';

    EXPECT_NO_FATAL_FAILURE(CancelWifiDirectExclusive(1));
    EXPECT_EQ('\0', g_cancelWifiDirectSessionName[0]);
}

/*
 * @tc.name: CancelWifiDirectExclusiveTest004
 * @tc.desc: test CancelWifiDirectExclusive with different packed result.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CancelWifiDirectExclusiveTest004, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    ASSERT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 1;
    TcpChannelInfo *channelInfo = reinterpret_cast<TcpChannelInfo *>(SoftBusCalloc(sizeof(TcpChannelInfo)));
    ASSERT_NE(nullptr, channelInfo);
    channelInfo->channelId = channelId;
    channelInfo->isServer = true;
    ASSERT_EQ(EOK, strcpy_s(channelInfo->mySessionName, sizeof(channelInfo->mySessionName), TEST_SESSION_NAME));
    ret = TransAddTcpChannelInfo(channelInfo);
    ASSERT_EQ(SOFTBUS_OK, ret);

    g_cancelWifiDirectRet = SOFTBUS_ERR;
    g_cancelWifiDirectSessionName[0] = '\0';
    EXPECT_NO_FATAL_FAILURE(CancelWifiDirectExclusive(channelId));
    EXPECT_NE('\0', g_cancelWifiDirectSessionName[0]);
    EXPECT_EQ(0, strcmp(g_cancelWifiDirectSessionName, TEST_SESSION_NAME));

    g_cancelWifiDirectRet = SOFTBUS_OK;
    (void)TransDelTcpChannelInfoByChannelId(channelId);
}

/*
 * @tc.name: CancelWifiDirectExclusiveTest005
 * @tc.desc: test CancelWifiDirectExclusive with tcp channel info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CancelWifiDirectExclusiveTest005, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    ASSERT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 2;
    TcpChannelInfo *channelInfo = reinterpret_cast<TcpChannelInfo *>(SoftBusCalloc(sizeof(TcpChannelInfo)));
    ASSERT_NE(nullptr, channelInfo);
    channelInfo->channelId = channelId;
    channelInfo->isServer = true;
    ASSERT_EQ(EOK, strcpy_s(channelInfo->mySessionName, sizeof(channelInfo->mySessionName), TEST_SESSION_NAME));
    ret = TransAddTcpChannelInfo(channelInfo);
    ASSERT_EQ(SOFTBUS_OK, ret);
    g_cancelWifiDirectSessionName[0] = '\0';

    EXPECT_NO_FATAL_FAILURE(CancelWifiDirectExclusive(channelId));
    EXPECT_NE('\0', g_cancelWifiDirectSessionName[0]);
    EXPECT_EQ(0, strcmp(g_cancelWifiDirectSessionName, TEST_SESSION_NAME));

    (void)TransDelTcpChannelInfoByChannelId(channelId);
}

/*
 * @tc.name: CancelWifiDirectExclusiveTest007
 * @tc.desc: test CancelWifiDirectExclusive skips when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, CancelWifiDirectExclusiveTest007, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    ASSERT_EQ(SOFTBUS_OK, ret);
    g_cancelWifiDirectSessionName[0] = '\0';

    EXPECT_NO_FATAL_FAILURE(CancelWifiDirectExclusive(1));
    EXPECT_EQ('\0', g_cancelWifiDirectSessionName[0]);
}

/*
 * @tc.name: TransCommonCloseChannel002
 * @tc.desc: test CancelWifiDirectExclusive is not invoked in proxy and auth close branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransCommonCloseChannel002, TestSize.Level1)
{
    int32_t ret = TransSocketLaneMgrInit();
    ASSERT_EQ(SOFTBUS_OK, ret);

    g_cancelWifiDirectSessionName[0] = '\0';
    EXPECT_NO_FATAL_FAILURE(TransCommonCloseChannel(TEST_SESSION_NAME, 1, CHANNEL_TYPE_PROXY));
    EXPECT_EQ('\0', g_cancelWifiDirectSessionName[0]);

    g_cancelWifiDirectSessionName[0] = '\0';
    EXPECT_NO_FATAL_FAILURE(TransCommonCloseChannel(TEST_SESSION_NAME, 1, CHANNEL_TYPE_AUTH));
    EXPECT_EQ('\0', g_cancelWifiDirectSessionName[0]);

    EXPECT_NO_FATAL_FAILURE(TransSocketLaneMgrDeinit());
}

/*
 * @tc.name: TransCommonCloseChannel003
 * @tc.desc: test CancelWifiDirectExclusive is invoked in passive tcp-direct close branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLaneManagerTest, TransCommonCloseChannel003, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    ASSERT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 5;
    TcpChannelInfo *channelInfo = reinterpret_cast<TcpChannelInfo *>(SoftBusCalloc(sizeof(TcpChannelInfo)));
    ASSERT_NE(nullptr, channelInfo);
    channelInfo->channelId = channelId;
    channelInfo->isServer = true;
    ASSERT_EQ(EOK, strcpy_s(channelInfo->mySessionName, sizeof(channelInfo->mySessionName), TEST_SESSION_NAME));
    ret = TransAddTcpChannelInfo(channelInfo);
    ASSERT_EQ(SOFTBUS_OK, ret);
    g_cancelWifiDirectSessionName[0] = '\0';

    EXPECT_NO_FATAL_FAILURE(TransCommonCloseChannel(TEST_SESSION_NAME, channelId, CHANNEL_TYPE_TCP_DIRECT));
    EXPECT_NE('\0', g_cancelWifiDirectSessionName[0]);
    EXPECT_EQ(0, strcmp(g_cancelWifiDirectSessionName, TEST_SESSION_NAME));

    TcpChannelInfo result;
    (void)memset_s(&result, sizeof(result), 0, sizeof(result));
    EXPECT_NE(SOFTBUS_OK, TransGetTdcChannelById(channelId, &result));
}
} // OHOS
