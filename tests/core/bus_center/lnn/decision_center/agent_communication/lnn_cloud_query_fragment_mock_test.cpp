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
#include <arpa/inet.h>
#include <cstdint>
#include <cstdlib>

#include "lnn_cloud_query_fragment_mock.h"
#include "lnn_cloud_query_fragment.h"
#include "lnn_device_cloud_convergence_struct.h"
#include "softbus_error_code.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;

static void ResetFragmentState();
static void InitFragment();

class LnnCloudQueryFragmentMockTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
    std::shared_ptr<NiceMock<LnnCloudQueryFragmentMock>> mock_;
};

void LnnCloudQueryFragmentMockTest::SetUpTestCase() {}
void LnnCloudQueryFragmentMockTest::TearDownTestCase() {}

void LnnCloudQueryFragmentMockTest::SetUp()
{
    mock_ = std::make_shared<NiceMock<LnnCloudQueryFragmentMock>>();
    g_cloudQueryFragmentMock = mock_.get();
    ON_CALL(*mock_, SoftBusMutexInit(_, _)).WillByDefault(Invoke([](SoftBusMutex *m, SoftBusMutexAttr *a) {
        (void)a;
        if (m != nullptr) {
            m->mutex = 1;
            m->holder = 0;
        }
        return SOFTBUS_OK;
    }));
    ON_CALL(*mock_, SoftBusMutexDestroy(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusMutexLockInner(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusMutexUnlockInner(_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    ON_CALL(*mock_, SoftBusFree(_)).WillByDefault(Invoke([](void *p) { free(p); }));
    ON_CALL(*mock_, SoftBusGetSysTimeMs()).WillByDefault(Return(0ULL));
    ON_CALL(*mock_, SoftBusCryptoRand()).WillByDefault(Return(0U));
    ON_CALL(*mock_, LnnSendAgentDataPacked(_, _, _, _, _)).WillByDefault(Return(SOFTBUS_OK));
    ResetFragmentState();
}

void LnnCloudQueryFragmentMockTest::TearDown()
{
    ResetFragmentState();
    g_cloudQueryFragmentMock = nullptr;
    mock_.reset();
}

} // namespace OHOS

#include "lnn_cloud_query_fragment.c"

namespace OHOS {

static void ResetFragmentState()
{
    if (g_isInit) {
        FragmentContext *item = nullptr;
        FragmentContext *next = nullptr;
        LIST_FOR_EACH_ENTRY_SAFE(item, next, &g_fragmentList, FragmentContext, node) {
            ClearFragmentContext(item);
        }
    }
    ListInit(&g_fragmentList);
    g_isInit = false;
    g_currentMsgId = 1;
}

static void InitFragment()
{
    ResetFragmentState();
    DataFragmentInit();
}

/* ==================== DataFragmentInit ==================== */

/*
 * @tc.name: DataFragmentInit_MsgIdMutexInitFail
 * @tc.desc: Cover lines 78-81: SoftBusMutexInit(&g_msgIdMutex) failure path.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataFragmentInit_MsgIdMutexInitFail, TestSize.Level1)
{
    EXPECT_CALL(*mock_, SoftBusMutexInit(_, _)).WillOnce(Return(SOFTBUS_ERR)).WillRepeatedly(Return(SOFTBUS_OK));
    DataFragmentInit();
    EXPECT_FALSE(g_isInit);
}

/*
 * @tc.name: DataFragmentInit_MsgIdMutexLockFail
 * @tc.desc: Cover lines 83-87: SoftBusMutexLock(&g_msgIdMutex) failure path.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataFragmentInit_MsgIdMutexLockFail, TestSize.Level1)
{
    EXPECT_CALL(*mock_, SoftBusMutexLockInner(_)).WillOnce(Return(SOFTBUS_LOCK_ERR));
    DataFragmentInit();
    EXPECT_FALSE(g_isInit);
}

/*
 * @tc.name: DataFragmentInit_FragmentMutexInitFail
 * @tc.desc: Cover lines 96-100: SoftBusMutexInit(&g_fragmentMutex) failure path.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataFragmentInit_FragmentMutexInitFail, TestSize.Level1)
{
    EXPECT_CALL(*mock_, SoftBusMutexInit(_, _))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_ERR));
    DataFragmentInit();
    EXPECT_FALSE(g_isInit);
}

/*
 * @tc.name: DataFragmentInit_FragmentMutexLockFail
 * @tc.desc: Cover lines 102-107: SoftBusMutexLock(&g_fragmentMutex) failure path.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataFragmentInit_FragmentMutexLockFail, TestSize.Level1)
{
    EXPECT_CALL(*mock_, SoftBusMutexLockInner(_))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_LOCK_ERR));
    DataFragmentInit();
    EXPECT_FALSE(g_isInit);
}

/* ==================== WriteFragmentHeader ==================== */

/*
 * @tc.name: WriteFragmentHeader_NullParam
 * @tc.desc: Cover lines 116-119: NULL buffer or header returns SOFTBUS_INVALID_PARAM.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, WriteFragmentHeader_NullParam, TestSize.Level1)
{
    uint8_t buffer[FRAGMENT_HEADER_LEN] = {0};
    DataFragmentInfo header = {1, 10, 0, 100};
    EXPECT_EQ(WriteFragmentHeader(nullptr, sizeof(buffer), &header), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(WriteFragmentHeader(buffer, sizeof(buffer), nullptr), SOFTBUS_INVALID_PARAM);
}

/* ==================== CreateFragmentBuffer ==================== */

/*
 * @tc.name: CreateFragmentBuffer_AllocFail
 * @tc.desc: Cover lines 141-144: SoftBusCalloc failure in CreateFragmentBuffer through DataSlice.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentBuffer_AllocFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[] = "hello";
    DataFragmentMsgInfo info = {data, sizeof(data), MAX_SLICE_LEN, 1};
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size > FRAGMENT_HEADER_LEN) {
            return static_cast<void *>(nullptr);
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    EXPECT_EQ(DataSlice("udid", &info, nullptr, true), SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: CreateFragmentBuffer_WriteHeaderFail
 * @tc.desc: Cover lines 147-151: WriteFragmentHeader returns error inside CreateFragmentBuffer.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentBuffer_WriteHeaderFail, TestSize.Level1)
{
    DataFragmentInfo header = {1, 0xFFFFFFF0U, 0, 100};
    uint8_t *buffer = nullptr;
    uint32_t bufferLen = 0;
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size == 0) {
            void *ptr = malloc(1);
            EXPECT_NE(ptr, nullptr);
            return ptr;
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    EXPECT_NE(CreateFragmentBuffer(&header, nullptr, &buffer, &bufferLen), SOFTBUS_OK);
}

/*
 * @tc.name: CreateFragmentBuffer_ZeroSizeNoData
 * @tc.desc: Cover lines 153-161 (skip copy) and 163-168 (success output).
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentBuffer_ZeroSizeNoData, TestSize.Level1)
{
    DataFragmentInfo header = {1, 0, 0, 100};
    uint8_t *buffer = nullptr;
    uint32_t bufferLen = 0;
    EXPECT_EQ(CreateFragmentBuffer(&header, nullptr, &buffer, &bufferLen), SOFTBUS_OK);
    EXPECT_NE(buffer, nullptr);
    EXPECT_EQ(bufferLen, FRAGMENT_HEADER_LEN);
    SoftBusFree(buffer);
}

/* ==================== GenerateMsgId ==================== */

/*
 * @tc.name: GenerateMsgId_LockFail
 * @tc.desc: Cover lines 174-177: SoftBusMutexLock failure in GenerateMsgId.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, GenerateMsgId_LockFail, TestSize.Level1)
{
    InitFragment();
    EXPECT_CALL(*mock_, SoftBusMutexLockInner(_)).WillOnce(Return(SOFTBUS_LOCK_ERR));
    EXPECT_EQ(GenerateMsgId(), 0U);
}

/*
 * @tc.name: GenerateMsgId_ZeroMsgId
 * @tc.desc: Cover lines 180-182: msgId wrap-around from zero.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, GenerateMsgId_ZeroMsgId, TestSize.Level1)
{
    InitFragment();
    g_currentMsgId = 0;
    uint32_t msgId = GenerateMsgId();
    EXPECT_NE(msgId, 0U);
    EXPECT_EQ(g_currentMsgId, msgId + 1);
}

/* ==================== DataSlice ==================== */

/*
 * @tc.name: DataSlice_SendFail
 * @tc.desc: Cover lines 194-198, 201-206, 233-246, 243-245: send failure in loop.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataSlice_SendFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[] = "hello";
    DataFragmentMsgInfo info = {data, sizeof(data), MAX_SLICE_LEN, 1};
    EXPECT_CALL(*mock_, LnnSendAgentDataPacked(_, _, _, _, _)).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_EQ(DataSlice("udid", &info, nullptr, true), SOFTBUS_ERR);
}

/*
 * @tc.name: DataSlice_Success
 * @tc.desc: Cover lines 208-209 and 233-248: successful slicing.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataSlice_Success, TestSize.Level1)
{
    InitFragment();
    uint8_t data[] = "hello";
    DataFragmentMsgInfo info = {data, sizeof(data), MAX_SLICE_LEN, 1};
    EXPECT_EQ(DataSlice("udid", &info, nullptr, true), SOFTBUS_OK);
}

/* ==================== FragmentContext ==================== */

/*
 * @tc.name: CreateFragmentContext_AllocFail
 * @tc.desc: Cover lines 266-269: FragmentContext allocation failure.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentContext_AllocFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 10] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(1);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(10);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(100);
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size == sizeof(FragmentContext)) {
            return static_cast<void *>(nullptr);
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: CreateFragmentContext_BufferAllocFail
 * @tc.desc: Cover lines 277-281: ctx->buffer allocation failure.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentContext_BufferAllocFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 1] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(2);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(1);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(123);
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size == 123) {
            return static_cast<void *>(nullptr);
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: CreateFragmentContext_BitmapAllocFail
 * @tc.desc: Cover lines 283-288: ctx->sliceBitmap allocation failure.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentContext_BitmapAllocFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 1] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(3);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(1);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(2000);
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size == 1) {
            return static_cast<void *>(nullptr);
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_MALLOC_ERR);
}

/*
 * @tc.name: ClearFragmentContext_Null
 * @tc.desc: Cover lines 298-300: ClearFragmentContext with NULL.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, ClearFragmentContext_Null, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(ClearFragmentContext(nullptr));
}

/*
 * @tc.name: ClearFragmentContext_WithBuffer
 * @tc.desc: Cover lines 302-305: ClearFragmentContext with non-NULL buffer.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, ClearFragmentContext_WithBuffer, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 10] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(10);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(10);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(2000);
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_OK);
    FragmentContext *ctx = nullptr;
    EXPECT_EQ(FindFragmentContext(10, &ctx), SOFTBUS_OK);
    ASSERT_NE(ctx, nullptr);
    EXPECT_NO_FATAL_FAILURE(ClearFragmentContext(ctx));
}

/* ==================== CreateFragmentDataCopy ==================== */

/*
 * @tc.name: CreateFragmentDataCopy_AllocFail
 * @tc.desc: Cover lines 391-394 and 543-545: fragment data allocation failure.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CreateFragmentDataCopy_AllocFail, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 5] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(20);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(5);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(100);
    ON_CALL(*mock_, SoftBusCalloc(_)).WillByDefault(Invoke([](unsigned int size) {
        if (size == 5) {
            return static_cast<void *>(nullptr);
        }
        void *ptr = calloc(1u, size);
        EXPECT_NE(ptr, nullptr);
        return ptr;
    }));
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_MALLOC_ERR);
}

/* ==================== FindOrCreateFragmentContext ==================== */

/*
 * @tc.name: FindOrCreateFragmentContext_SliceTotalInvalid
 * @tc.desc: Cover lines 439-442: sliceTotal out of range.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, FindOrCreateFragmentContext_SliceTotalInvalid, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 1] = {0};
    uint32_t total = static_cast<uint32_t>(MAX_FRAGMENT_NUM + 1) * MAX_SLICE_LEN;
    *reinterpret_cast<uint32_t *>(data) = htonl(30);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(1);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(total);
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_INVALID_PARAM);
}

/* ==================== CleanupTimeoutFragmentContexts ==================== */

/*
 * @tc.name: CleanupTimeoutFragmentContexts_Test
 * @tc.desc: Cover lines 458-461: timeout cleanup of fragment contexts.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, CleanupTimeoutFragmentContexts_Test, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 10] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(40);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(10);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(2000);
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_OK);

    EXPECT_CALL(*mock_, SoftBusGetSysTimeMs()).WillRepeatedly(Return(FRAGMENT_CONTEXT_TIMEOUT_MS + 1));
    uint8_t data2[FRAGMENT_HEADER_LEN + 10] = {0};
    *reinterpret_cast<uint32_t *>(data2) = htonl(41);
    *reinterpret_cast<uint32_t *>(data2 + 4) = htonl(10);
    *reinterpret_cast<uint32_t *>(data2 + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data2 + 12) = htonl(2000);
    EXPECT_EQ(DataAggregate(data2, sizeof(data2), &assembled, &len, &msgId), SOFTBUS_OK);
}

/* ==================== WriteFragmentToContext ==================== */

/*
 * @tc.name: WriteFragmentToContext_CopyFail
 * @tc.desc: Cover lines 469-474: memcpy_s failure in WriteFragmentToContext.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, WriteFragmentToContext_CopyFail, TestSize.Level1)
{
    InitFragment();
    FragmentContext *ctx = CreateFragmentContext(50, 10, 2);
    ASSERT_NE(ctx, nullptr);
    DataFragmentInfo header = {50, 20, 0, 10};
    uint8_t fragData[20] = {0};
    uint8_t *assembled = nullptr;
    uint32_t assembledLen = 0;
    ProcessFragmentInput input = {&header, fragData, &assembled, &assembledLen};
    EXPECT_EQ(WriteFragmentToContext(ctx, &input), SOFTBUS_MEM_ERR);
}

/* ==================== ProcessFragmentWithLock ==================== */

/*
 * @tc.name: ProcessFragmentWithLock_LockFail
 * @tc.desc: Cover lines 489-492: SoftBusMutexLock(&g_fragmentMutex) failure.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, ProcessFragmentWithLock_LockFail, TestSize.Level1)
{
    InitFragment();
    EXPECT_CALL(*mock_, SoftBusMutexLockInner(_)).WillOnce(Return(SOFTBUS_LOCK_ERR));
    uint8_t data[FRAGMENT_HEADER_LEN + 1] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(60);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(1);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(100);
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_LOCK_ERR);
}

/*
 * @tc.name: ProcessFragmentWithLock_MaxContextCount
 * @tc.desc: Cover lines 495-499: too many fragment contexts.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, ProcessFragmentWithLock_MaxContextCount, TestSize.Level1)
{
    InitFragment();
    uint32_t totalSize = MAX_SLICE_LEN * 2;
    uint32_t fragSize = MAX_SLICE_LEN;
    for (uint32_t i = 0; i < MAX_FRAGMENT_CONTEXT_NUM + 2; ++i) {
        uint8_t data[FRAGMENT_HEADER_LEN + MAX_SLICE_LEN];
        (void)memset_s(data, sizeof(data), 0, sizeof(data));
        *reinterpret_cast<uint32_t *>(data) = htonl(1000 + i);
        *reinterpret_cast<uint32_t *>(data + 4) = htonl(fragSize);
        *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
        *reinterpret_cast<uint32_t *>(data + 12) = htonl(totalSize);
        uint8_t *assembled = nullptr;
        uint32_t len = 0;
        uint32_t msgId = 0;
        int32_t ret = DataAggregate(data, sizeof(data), &assembled, &len, &msgId);
        if (i < MAX_FRAGMENT_CONTEXT_NUM + 1) {
            EXPECT_EQ(ret, SOFTBUS_OK);
        } else {
            EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
        }
    }
}

/* ==================== DataAggregate success path ==================== */

/*
 * @tc.name: DataAggregate_Success
 * @tc.desc: Verify normal DataAggregate success path.
 */
HWTEST_F(LnnCloudQueryFragmentMockTest, DataAggregate_Success, TestSize.Level1)
{
    InitFragment();
    uint8_t data[FRAGMENT_HEADER_LEN + 10] = {0};
    *reinterpret_cast<uint32_t *>(data) = htonl(70);
    *reinterpret_cast<uint32_t *>(data + 4) = htonl(10);
    *reinterpret_cast<uint32_t *>(data + 8) = htonl(0);
    *reinterpret_cast<uint32_t *>(data + 12) = htonl(10);
    for (uint32_t i = 0; i < 10; ++i) {
        data[FRAGMENT_HEADER_LEN + i] = static_cast<uint8_t>('a' + i);
    }
    uint8_t *assembled = nullptr;
    uint32_t len = 0;
    uint32_t msgId = 0;
    EXPECT_EQ(DataAggregate(data, sizeof(data), &assembled, &len, &msgId), SOFTBUS_OK);
    EXPECT_EQ(msgId, 70U);
    EXPECT_EQ(len, 10U);
    if (assembled != nullptr) {
        SoftBusFree(assembled);
    }
}

} // namespace OHOS
