/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include <cstdlib>
#include <securec.h>

#include "bus_center_info_key_struct.h"
#include "lnn_feature_capability_struct.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_thread.h"
#include "softbus_error_code.h"

namespace {
// Control flags for the adapter-level mocks.
bool g_mallocFail = false;
bool g_callocFail = false;
bool g_mutexInitFail = false;
bool g_mutexLockFail = false;
bool g_mutexUnlockFail = false;
int32_t g_lnnGetRemoteStrInfoReturn = SOFTBUS_OK;
int32_t g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
uint64_t g_remoteFeature = 0;
int32_t g_lnnTimeChangeNotifyReturn = SOFTBUS_OK;

constexpr char TEST_PKG_NAME[] = "com.softbus.test";
constexpr char TEST_OTHER_PKG_NAME[] = "com.softbus.other";
constexpr char TEST_NODE1_NETWORK_ID[] = "235689BNHFCA";
constexpr char TEST_NODE2_NETWORK_ID[] = "235689BNHFCB";
constexpr int32_t TEST_PID = 1;
constexpr int32_t TEST_OTHER_PID = 2;
constexpr uint64_t HIGH_ACCURACY_SYNC_TIME_BIT = (1ULL << 19); // BIT_HIGH_ACCURACY_SYNC_TIME_CAPABILITY
constexpr uint32_t CHAR_CYCLE = 26;

static void ResetMockFlags(void)
{
    g_mallocFail = false;
    g_callocFail = false;
    g_mutexInitFail = false;
    g_mutexLockFail = false;
    g_mutexUnlockFail = false;
    g_lnnGetRemoteStrInfoReturn = SOFTBUS_OK;
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = HIGH_ACCURACY_SYNC_TIME_BIT;
    g_lnnTimeChangeNotifyReturn = SOFTBUS_OK;
}

static void BuildLongString(char *buf, uint32_t len)
{
    for (uint32_t i = 0; i < len; ++i) {
        buf[i] = 'A' + (i % CHAR_CYCLE);
    }
    buf[len - 1] = '\0';
}
} // namespace

// Adapter-level mock implementations. These are bound to the source under test
// via the macro renaming just before #include "lnn_time_sync_manager.c".
extern "C" {
void *TimeSyncTestMalloc(unsigned int size)
{
    if (size == 0 || size > MAX_MALLOC_SIZE) {
        return nullptr;
    }
    if (g_mallocFail) {
        return nullptr;
    }
    return malloc(size);
}

void *TimeSyncTestCalloc(unsigned int size)
{
    if (size == 0 || size > MAX_MALLOC_SIZE) {
        return nullptr;
    }
    if (g_callocFail) {
        return nullptr;
    }
    return calloc(1, size);
}

void TimeSyncTestFree(void *pt)
{
    free(pt);
}

int32_t TimeSyncTestMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr)
{
    (void)mutexAttr;
    if (g_mutexInitFail) {
        return SOFTBUS_LOCK_ERR;
    }
    if (mutex != nullptr) {
        mutex->mutex = 1;
    }
    return SOFTBUS_OK;
}

int32_t TimeSyncTestMutexLockInner(SoftBusMutex *mutex)
{
    (void)mutex;
    if (g_mutexLockFail) {
        return SOFTBUS_LOCK_ERR;
    }
    return SOFTBUS_OK;
}

int32_t TimeSyncTestMutexUnlockInner(SoftBusMutex *mutex)
{
    (void)mutex;
    if (g_mutexUnlockFail) {
        return SOFTBUS_LOCK_ERR;
    }
    return SOFTBUS_OK;
}

int32_t TimeSyncTestMutexDestroy(SoftBusMutex *mutex)
{
    (void)mutex;
    return SOFTBUS_OK;
}

int32_t TimeSyncTestLnnGetRemoteStrInfo(const char *netWorkId, InfoKey key, char *info, uint32_t len)
{
    (void)netWorkId;
    if (g_lnnGetRemoteStrInfoReturn != SOFTBUS_OK) {
        return g_lnnGetRemoteStrInfoReturn;
    }
    if (key == STRING_KEY_UUID && info != nullptr && len > 0) {
        (void)strcpy_s(info, len, "testuuid");
    }
    return SOFTBUS_OK;
}

int32_t TimeSyncTestLnnGetRemoteNumU64Info(const char *networkId, InfoKey key, uint64_t *info)
{
    (void)networkId;
    (void)key;
    if (g_lnnGetRemoteNumU64InfoReturn != SOFTBUS_OK) {
        return g_lnnGetRemoteNumU64InfoReturn;
    }
    if (info != nullptr) {
        *info = g_remoteFeature;
    }
    return SOFTBUS_OK;
}

int32_t TimeSyncTestLnnTimeChangeNotifyPacked(void)
{
    return g_lnnTimeChangeNotifyReturn;
}
} // extern "C"

#define SoftBusMalloc             TimeSyncTestMalloc                    // NOLINT
#define SoftBusCalloc             TimeSyncTestCalloc                    // NOLINT
#define SoftBusFree               TimeSyncTestFree                      // NOLINT
#define SoftBusMutexInit          TimeSyncTestMutexInit                 // NOLINT
#define SoftBusMutexLockInner     TimeSyncTestMutexLockInner            // NOLINT
#define SoftBusMutexUnlockInner   TimeSyncTestMutexUnlockInner          // NOLINT
#define SoftBusMutexDestroy       TimeSyncTestMutexDestroy              // NOLINT
#define LnnGetRemoteStrInfo       TimeSyncTestLnnGetRemoteStrInfo       // NOLINT
#define LnnGetRemoteNumU64Info    TimeSyncTestLnnGetRemoteNumU64Info    // NOLINT
#define LnnTimeChangeNotifyPacked TimeSyncTestLnnTimeChangeNotifyPacked // NOLINT

#include <cstring>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "time_sync_other_mock.h"

#include "lnn_time_sync_manager.c"

using namespace testing::ext;
using namespace testing;

namespace OHOS {

static void MyPostMessageFunc(const SoftBusLooper *looper, SoftBusMessage *msg)
{
    (void)looper;
    (void)msg;
}

static SoftBusLooper g_Looper = {
    .PostMessage = MyPostMessageFunc,
};

class LNNTimeSyncBranchTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void LNNTimeSyncBranchTest::SetUpTestCase()
{
    int32_t ret = LooperInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

void LNNTimeSyncBranchTest::TearDownTestCase()
{
    LooperDeinit();
}

void LNNTimeSyncBranchTest::SetUp()
{
    ResetMockFlags();
    ListInit(&g_timeSyncCtrl.reqList);
    (void)memset_s(&g_startReqListLock, sizeof(g_startReqListLock), 0, sizeof(g_startReqListLock));
    g_startReqListLock.mutex = 1;
}

void LNNTimeSyncBranchTest::TearDown()
{
    ProcessRemoveAll();
    ResetMockFlags();
}

/*
 * @tc.name: CreateStartTimeSyncReq_MallocFail
 * @tc.desc: CreateStartTimeSyncReq returns NULL when SoftBusMalloc fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CreateStartTimeSyncReq_MallocFail, TestSize.Level1)
{
    g_mallocFail = true;
    StartTimeSyncReq *req = CreateStartTimeSyncReq(TEST_PKG_NAME, LOW_ACCURACY, SHORT_PERIOD, TEST_PID);
    EXPECT_EQ(req, nullptr);
}

/*
 * @tc.name: CreateStartTimeSyncReq_CopyPkgNameFail
 * @tc.desc: CreateStartTimeSyncReq returns NULL when strncpy_s of pkgName fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CreateStartTimeSyncReq_CopyPkgNameFail, TestSize.Level1)
{
    char longPkgName[PKG_NAME_SIZE_MAX + 2];
    BuildLongString(longPkgName, sizeof(longPkgName));
    StartTimeSyncReq *req = CreateStartTimeSyncReq(longPkgName, LOW_ACCURACY, SHORT_PERIOD, TEST_PID);
    EXPECT_EQ(req, nullptr);
}

/*
 * @tc.name: CreateTimeSyncReqInfo_MallocFail
 * @tc.desc: CreateTimeSyncReqInfo returns NULL when SoftBusMalloc fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CreateTimeSyncReqInfo_MallocFail, TestSize.Level1)
{
    StartTimeSyncReqMsgPara para;
    para.accuracy = LOW_ACCURACY;
    para.period = SHORT_PERIOD;
    para.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_mallocFail = true;
    TimeSyncReqInfo *info = CreateTimeSyncReqInfo(&para);
    EXPECT_EQ(info, nullptr);
}

/*
 * @tc.name: TryUpdateStartTimeSyncReq_LockFail
 * @tc.desc: TryUpdateStartTimeSyncReq returns SOFTBUS_LOCK_ERR when mutex lock fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateStartTimeSyncReq_LockFail, TestSize.Level1)
{
    StartTimeSyncReqMsgPara para;
    para.accuracy = LOW_ACCURACY;
    para.period = SHORT_PERIOD;
    para.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para.pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    g_mutexLockFail = true;
    int32_t ret = TryUpdateStartTimeSyncReq(&info, &para);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
}

/*
 * @tc.name: TryUpdateStartTimeSyncReq_MismatchThenCreateFail
 * @tc.desc: Existing request pkgName/pid mismatch and creating a new request fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateStartTimeSyncReq_MismatchThenCreateFail, TestSize.Level1)
{
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_OTHER_PKG_NAME, LOW_ACCURACY, SHORT_PERIOD, TEST_OTHER_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    StartTimeSyncReqMsgPara startReq;
    startReq.accuracy = HIGH_ACCURACY;
    startReq.period = LONG_PERIOD;
    startReq.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(startReq.pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    g_mallocFail = true;
    int32_t ret = TryUpdateStartTimeSyncReq(&info, &startReq);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: TryUpdateStartTimeSyncReq_MismatchThenCreateOk
 * @tc.desc: Existing request pkgName/pid mismatch and a new request is created successfully
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateStartTimeSyncReq_MismatchThenCreateOk, TestSize.Level1)
{
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_OTHER_PKG_NAME, LOW_ACCURACY, SHORT_PERIOD, TEST_OTHER_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    StartTimeSyncReqMsgPara startReq;
    startReq.accuracy = HIGH_ACCURACY;
    startReq.period = LONG_PERIOD;
    startReq.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(startReq.pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    int32_t ret = TryUpdateStartTimeSyncReq(&info, &startReq);
    EXPECT_EQ(ret, SOFTBUS_OK);

    StartTimeSyncReq *req = nullptr;
    int32_t count = 0;
    LIST_FOR_EACH_ENTRY(req, &info.startReqList, StartTimeSyncReq, node) {
        ++count;
    }
    EXPECT_EQ(count, 2);
    RemoveStartTimeSyncReq(&info, TEST_PKG_NAME, TEST_PID);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: RemoveStartTimeSyncReq_LockFail
 * @tc.desc: RemoveStartTimeSyncReq returns early when mutex lock fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, RemoveStartTimeSyncReq_LockFail, TestSize.Level1)
{
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, LOW_ACCURACY, SHORT_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    g_mutexLockFail = true;
    RemoveStartTimeSyncReq(&info, TEST_PKG_NAME, TEST_PID);

    StartTimeSyncReq *req = nullptr;
    int32_t count = 0;
    LIST_FOR_EACH_ENTRY(req, &info.startReqList, StartTimeSyncReq, node) {
        ++count;
    }
    EXPECT_EQ(count, 1);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: RemoveStartTimeSyncReq_Mismatch
 * @tc.desc: RemoveStartTimeSyncReq does not remove item when pkgName or pid mismatch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, RemoveStartTimeSyncReq_Mismatch, TestSize.Level1)
{
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, LOW_ACCURACY, SHORT_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    RemoveStartTimeSyncReq(&info, TEST_OTHER_PKG_NAME, TEST_OTHER_PID);

    StartTimeSyncReq *req = nullptr;
    int32_t count = 0;
    LIST_FOR_EACH_ENTRY(req, &info.startReqList, StartTimeSyncReq, node) {
        ++count;
    }
    EXPECT_EQ(count, 1);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: ProcessStartTimeSyncRequest_CreateInfoFail
 * @tc.desc: ProcessStartTimeSyncRequest fails when CreateTimeSyncReqInfo returns NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, ProcessStartTimeSyncRequest_CreateInfoFail, TestSize.Level1)
{
    StartTimeSyncReqMsgPara *para = (StartTimeSyncReqMsgPara *)SoftBusMalloc(sizeof(StartTimeSyncReqMsgPara));
    ASSERT_NE(para, nullptr);
    para->accuracy = LOW_ACCURACY;
    para->period = SHORT_PERIOD;
    para->pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para->pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    EXPECT_EQ(strcpy_s(para->targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_mallocFail = true;
    int32_t ret = ProcessStartTimeSyncRequest(para);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: ProcessStartTimeSyncRequest_TryUpdateFail
 * @tc.desc: ProcessStartTimeSyncRequest fails when TryUpdateStartTimeSyncReq fails for existing info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, ProcessStartTimeSyncRequest_TryUpdateFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnStopTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    StartTimeSyncReqMsgPara startPara;
    startPara.accuracy = LOW_ACCURACY;
    startPara.period = SHORT_PERIOD;
    startPara.pid = TEST_PID;
    ASSERT_EQ(strcpy_s(startPara.pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    ASSERT_EQ(strcpy_s(startPara.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    TimeSyncReqInfo *info = CreateTimeSyncReqInfo(&startPara);
    ASSERT_NE(info, nullptr);
    ListAdd(&g_timeSyncCtrl.reqList, &info->node);

    StartTimeSyncReqMsgPara *para = (StartTimeSyncReqMsgPara *)SoftBusMalloc(sizeof(StartTimeSyncReqMsgPara));
    ASSERT_NE(para, nullptr);
    para->accuracy = LOW_ACCURACY;
    para->period = SHORT_PERIOD;
    para->pid = TEST_PID;
    ASSERT_EQ(strcpy_s(para->pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    ASSERT_EQ(strcpy_s(para->targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_mallocFail = true;
    int32_t ret = ProcessStartTimeSyncRequest(para);
    EXPECT_NE(ret, SOFTBUS_OK);
    RemoveAllStartTimeSyncReq(info);
}

/*
 * @tc.name: ProcessStartTimeSyncRequest_StartImplFail
 * @tc.desc: New request creation succeeds but LnnStartTimeSyncImplPacked fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, ProcessStartTimeSyncRequest_StartImplFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnStartTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(timeSyncOtherMock, LnnStopTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    StartTimeSyncReqMsgPara *para = (StartTimeSyncReqMsgPara *)SoftBusMalloc(sizeof(StartTimeSyncReqMsgPara));
    ASSERT_NE(para, nullptr);
    para->accuracy = LOW_ACCURACY;
    para->period = SHORT_PERIOD;
    para->pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para->pkgName, PKG_NAME_SIZE_MAX, TEST_PKG_NAME), EOK);
    EXPECT_EQ(strcpy_s(para->targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE2_NETWORK_ID), EOK);
    int32_t ret = ProcessStartTimeSyncRequest(para);
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_TRUE(IsListEmpty(&g_timeSyncCtrl.reqList));
}

/*
 * @tc.name: TryUpdateTimeSyncReq_LockFail
 * @tc.desc: TryUpdateTimeSyncReq returns early when mutex lock fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateTimeSyncReq_LockFail, TestSize.Level1)
{
    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    info.curAccuracy = LOW_ACCURACY;
    info.curPeriod = LONG_PERIOD;
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, HIGH_ACCURACY, SHORT_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    g_mutexLockFail = true;
    TryUpdateTimeSyncReq(&info);
    EXPECT_EQ(info.curAccuracy, LOW_ACCURACY);
    EXPECT_EQ(info.curPeriod, LONG_PERIOD);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: TryUpdateTimeSyncReq_AccuracyPeriodUpdate
 * @tc.desc: TryUpdateTimeSyncReq updates accuracy and period based on highest/lowest request
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateTimeSyncReq_AccuracyPeriodUpdate, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnStartTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    TimeSyncReqInfo info;
    ListInit(&info.node);
    ListInit(&info.startReqList);
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    info.curAccuracy = LOW_ACCURACY;
    info.curPeriod = LONG_PERIOD;
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, HIGH_ACCURACY, SHORT_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info.startReqList, &item->node);

    TryUpdateTimeSyncReq(&info);
    EXPECT_EQ(info.curAccuracy, HIGH_ACCURACY);
    EXPECT_EQ(info.curPeriod, SHORT_PERIOD);
    ListDelete(&item->node);
    SoftBusFree(item);
}

/*
 * @tc.name: TryUpdateTimeSyncReq_StopWhenEmpty
 * @tc.desc: TryUpdateTimeSyncReq stops time sync and frees info when request list becomes empty
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TryUpdateTimeSyncReq_StopWhenEmpty, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnStopTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    StartTimeSyncReqMsgPara para;
    para.accuracy = LOW_ACCURACY;
    para.period = LONG_PERIOD;
    para.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    TimeSyncReqInfo *info = CreateTimeSyncReqInfo(&para);
    ASSERT_NE(info, nullptr);
    ListAdd(&g_timeSyncCtrl.reqList, &info->node);

    TryUpdateTimeSyncReq(info);
    EXPECT_TRUE(IsListEmpty(&g_timeSyncCtrl.reqList));
}

/*
 * @tc.name: ProcessRemoveAll_IterateAndRemove
 * @tc.desc: ProcessRemoveAll iterates over g_timeSyncCtrl.reqList and removes all items
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, ProcessRemoveAll_IterateAndRemove, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnStopTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    StartTimeSyncReqMsgPara para;
    para.accuracy = LOW_ACCURACY;
    para.period = LONG_PERIOD;
    para.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(para.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    TimeSyncReqInfo *info = CreateTimeSyncReqInfo(&para);
    ASSERT_NE(info, nullptr);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, LOW_ACCURACY, LONG_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info->startReqList, &item->node);
    ListAdd(&g_timeSyncCtrl.reqList, &info->node);

    ProcessRemoveAll();
    EXPECT_TRUE(IsListEmpty(&g_timeSyncCtrl.reqList));
}

/*
 * @tc.name: TimeSyncMessageHandler_Complete
 * @tc.desc: TimeSyncMessageHandler handles MSG_TYPE_TIME_SYNC_COMPLETE message
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, TimeSyncMessageHandler_Complete, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, LnnNotifyTimeSyncResult).WillRepeatedly(Return());
    EXPECT_CALL(timeSyncOtherMock, LnnStopTimeSyncImplPacked).WillRepeatedly(Return(SOFTBUS_OK));

    StartTimeSyncReqMsgPara startPara;
    startPara.accuracy = LOW_ACCURACY;
    startPara.period = LONG_PERIOD;
    startPara.pid = TEST_PID;
    EXPECT_EQ(strcpy_s(startPara.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    TimeSyncReqInfo *info = CreateTimeSyncReqInfo(&startPara);
    ASSERT_NE(info, nullptr);
    StartTimeSyncReq *item = CreateStartTimeSyncReq(TEST_PKG_NAME, LOW_ACCURACY, LONG_PERIOD, TEST_PID);
    ASSERT_NE(item, nullptr);
    ListAdd(&info->startReqList, &item->node);
    ListAdd(&g_timeSyncCtrl.reqList, &info->node);

    TimeSyncCompleteMsgPara *para = (TimeSyncCompleteMsgPara *)SoftBusMalloc(sizeof(TimeSyncCompleteMsgPara));
    ASSERT_NE(para, nullptr);
    para->offset = 0;
    para->retCode = SOFTBUS_OK;
    EXPECT_EQ(strcpy_s(para->networkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);

    SoftBusMessage msg;
    msg.what = MSG_TYPE_TIME_SYNC_COMPLETE;
    msg.obj = para;
    TimeSyncMessageHandler(&msg);

    RemoveAllStartTimeSyncReq(info);
}

/*
 * @tc.name: CreateTimeSyncMessage_MallocFail
 * @tc.desc: CreateTimeSyncMessage returns NULL when SoftBusCalloc fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CreateTimeSyncMessage_MallocFail, TestSize.Level1)
{
    g_callocFail = true;
    SoftBusMessage *msg = CreateTimeSyncMessage(MSG_TYPE_START_TIME_SYNC, nullptr);
    EXPECT_EQ(msg, nullptr);
}

/*
 * @tc.name: PostMessageToHandler_MsgNull
 * @tc.desc: PostMessageToHandler returns SOFTBUS_MALLOC_ERR when CreateTimeSyncMessage fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, PostMessageToHandler_MsgNull, TestSize.Level1)
{
    g_callocFail = true;
    int32_t ret = PostMessageToHandler(MSG_TYPE_START_TIME_SYNC, nullptr);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: IsSupportHighAccuracy_GetRemoteFail
 * @tc.desc: IsSupportHighAccuracy returns false when LnnGetRemoteNumU64Info fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, IsSupportHighAccuracy_GetRemoteFail, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_ERR;
    bool ret = IsSupportHighAccuracy(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: IsSupportHighAccuracy_RemoteZero
 * @tc.desc: IsSupportHighAccuracy returns false when remote capability is zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, IsSupportHighAccuracy_RemoteZero, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = 0;
    bool ret = IsSupportHighAccuracy(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: IsSupportHighAccuracy_FeatureNotSupport
 * @tc.desc: IsSupportHighAccuracy returns false when high accuracy bit is not set
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, IsSupportHighAccuracy_FeatureNotSupport, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = 0x1;
    bool ret = IsSupportHighAccuracy(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: IsSupportHighAccuracy_Support
 * @tc.desc: IsSupportHighAccuracy returns true when high accuracy bit is set
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, IsSupportHighAccuracy_Support, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = HIGH_ACCURACY_SYNC_TIME_BIT;
    bool ret = IsSupportHighAccuracy(&info);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: CheckTimeSyncReqInfo_UuidFail
 * @tc.desc: CheckTimeSyncReqInfo returns false when LnnGetRemoteStrInfo fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CheckTimeSyncReqInfo_UuidFail, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    g_lnnGetRemoteStrInfoReturn = SOFTBUS_INVALID_PARAM;
    bool ret = CheckTimeSyncReqInfo(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: CheckTimeSyncReqInfo_HighAccuracyNotSupport
 * @tc.desc: CheckTimeSyncReqInfo returns false for HIGH_ACCURACY when remote not support
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CheckTimeSyncReqInfo_HighAccuracyNotSupport, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    info.accuracy = HIGH_ACCURACY;
    g_lnnGetRemoteStrInfoReturn = SOFTBUS_OK;
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = 0;
    bool ret = CheckTimeSyncReqInfo(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: CheckTimeSyncReqInfo_HighAccuracySupport
 * @tc.desc: CheckTimeSyncReqInfo returns true for HIGH_ACCURACY when remote supports
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, CheckTimeSyncReqInfo_HighAccuracySupport, TestSize.Level1)
{
    StartTimeSyncReqMsgPara info;
    EXPECT_EQ(strcpy_s(info.targetNetworkId, NETWORK_ID_BUF_LEN, TEST_NODE1_NETWORK_ID), EOK);
    info.accuracy = HIGH_ACCURACY;
    g_lnnGetRemoteStrInfoReturn = SOFTBUS_OK;
    g_lnnGetRemoteNumU64InfoReturn = SOFTBUS_OK;
    g_remoteFeature = HIGH_ACCURACY_SYNC_TIME_BIT;
    bool ret = CheckTimeSyncReqInfo(&info);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: LnnInitTimeSync_MutexInitFail
 * @tc.desc: LnnInitTimeSync returns SOFTBUS_NO_INIT when SoftBusMutexInit fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnInitTimeSync_MutexInitFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    g_mutexInitFail = true;
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
}

/*
 * @tc.name: LnnDeinitTimeSync_PostFail
 * @tc.desc: LnnDeinitTimeSync handles PostMessageToHandler failure
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnDeinitTimeSync_PostFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplDeinitPacked).WillRepeatedly(Return());
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_callocFail = true;
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStartTimeSync_MallocFail
 * @tc.desc: LnnStartTimeSync returns SOFTBUS_MALLOC_ERR when SoftBusMalloc fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStartTimeSync_MallocFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_mallocFail = true;
    ret = LnnStartTimeSync(TEST_PKG_NAME, TEST_PID, TEST_NODE1_NETWORK_ID, LOW_ACCURACY, SHORT_PERIOD);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStartTimeSync_CopyPkgNameFail
 * @tc.desc: LnnStartTimeSync returns SOFTBUS_STRCPY_ERR when pkgName is too long
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStartTimeSync_CopyPkgNameFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    char longPkgName[PKG_NAME_SIZE_MAX + 2];
    BuildLongString(longPkgName, sizeof(longPkgName));
    ret = LnnStartTimeSync(longPkgName, TEST_PID, TEST_NODE1_NETWORK_ID, LOW_ACCURACY, SHORT_PERIOD);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStartTimeSync_PostFail
 * @tc.desc: LnnStartTimeSync returns SOFTBUS_NETWORK_LOOPER_ERR when PostMessageToHandler fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStartTimeSync_PostFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_callocFail = true;
    ret = LnnStartTimeSync(TEST_PKG_NAME, TEST_PID, TEST_NODE1_NETWORK_ID, LOW_ACCURACY, SHORT_PERIOD);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_LOOPER_ERR);
    EXPECT_TRUE(IsListEmpty(&g_timeSyncCtrl.reqList));
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStopTimeSync_MallocFail
 * @tc.desc: LnnStopTimeSync returns SOFTBUS_MALLOC_ERR when SoftBusMalloc fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStopTimeSync_MallocFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_mallocFail = true;
    ret = LnnStopTimeSync(TEST_PKG_NAME, TEST_NODE1_NETWORK_ID, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_MALLOC_ERR);
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStopTimeSync_CopyPkgNameFail
 * @tc.desc: LnnStopTimeSync returns SOFTBUS_STRCPY_ERR when pkgName is too long
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStopTimeSync_CopyPkgNameFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    char longPkgName[PKG_NAME_SIZE_MAX + 2];
    BuildLongString(longPkgName, sizeof(longPkgName));
    ret = LnnStopTimeSync(longPkgName, TEST_NODE1_NETWORK_ID, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
    LnnDeinitTimeSync();
}

/*
 * @tc.name: LnnStopTimeSync_PostFail
 * @tc.desc: LnnStopTimeSync returns SOFTBUS_NETWORK_LOOPER_ERR when PostMessageToHandler fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(LNNTimeSyncBranchTest, LnnStopTimeSync_PostFail, TestSize.Level1)
{
    NiceMock<TimeSyncOtherDepsInterfaceMock> timeSyncOtherMock;
    EXPECT_CALL(timeSyncOtherMock, GetLooper).WillRepeatedly(Return(&g_Looper));
    EXPECT_CALL(timeSyncOtherMock, LnnTimeSyncImplInitPacked).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitTimeSync();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_callocFail = true;
    ret = LnnStopTimeSync(TEST_PKG_NAME, TEST_NODE1_NETWORK_ID, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_LOOPER_ERR);
    EXPECT_TRUE(IsListEmpty(&g_timeSyncCtrl.reqList));
    LnnDeinitTimeSync();
}
} // namespace OHOS
