/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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
#include <gmock/gmock.h>
#include <linux/dma-heap.h>
#include "syscall_if.h"
#include "buffer.h"
#include "buffer_queue.h"
#include "filter_base.h"
using ::testing::_;
using ::testing::Return;
using ::testing::StrEq;

class MockSyscall : public SystemCallInterface {
public:
    MOCK_METHOD(int, Open, (const char *pathname, int flags, mode_t mode), (override));
    MOCK_METHOD(int, Close, (int fd), (override));
    MOCK_METHOD(void *, Mmap, (void *addr, size_t length, int prot, int flags, int fd, off_t offset), (override));
    MOCK_METHOD(int, Munmap, (void *addr, size_t length), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd, void *arg), (override));
};

#define DEV_FD 10
#define BUFFER_FD 11
#define TEST_BUFFER_SIZE 1024
#define MAP_ADDRESS 0x12345678
TEST(TestBuffer, TestBufferOperations)
{
    MockSyscall mockSyscall;
    SetSyscall(mockSyscall);

    EXPECT_CALL(mockSyscall, Open(StrEq("/dev/dma_heap/udx_heap"), _, _)).WillOnce(Return(DEV_FD));
    struct dma_heap_allocation_data expected_data;
    expected_data.len = TEST_BUFFER_SIZE;
    // 检查ioctl的第三个参数是否指向一个包含正确len的结构体
    EXPECT_CALL(mockSyscall, Ioctl(DEV_FD, DMA_HEAP_IOCTL_ALLOC, _)).WillOnce([&expected_data](int, int, void *arg) {
        struct dma_heap_allocation_data *actual_data = static_cast<dma_heap_allocation_data *>(arg);
        EXPECT_EQ(actual_data->len, expected_data.len);
        actual_data->fd = BUFFER_FD;
        return 0;
    });
    std::unique_ptr<UdxBuffer> buffer = UdxBufferAllocator::Alloc(TEST_BUFFER_SIZE, 0);
    ASSERT_EQ(buffer->GetBufferFd(), BUFFER_FD);
    ASSERT_EQ(buffer->GetBufferSize(), expected_data.len);
    // Expectations for Mmap
    EXPECT_CALL(mockSyscall, Mmap(0, TEST_BUFFER_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, BUFFER_FD, 0))
        .WillOnce(Return(reinterpret_cast<void *>(MAP_ADDRESS)));  // Arbitrary address

    // Expectations for Unmap
    EXPECT_CALL(mockSyscall, Munmap(reinterpret_cast<void *>(MAP_ADDRESS), TEST_BUFFER_SIZE)).WillOnce(Return(0));

    // Expectation for Close
    EXPECT_CALL(mockSyscall, Close(BUFFER_FD)).WillOnce(Return(0));
    ASSERT_EQ(buffer->Map(), reinterpret_cast<void *>(MAP_ADDRESS));

    buffer.reset(nullptr);
}

#define STB_CHANNEL_FD 9
#define TEST_FILTER_NAME "Test_filter"
TEST(TestBufferQueue, TestAllocateAndRelease)
{
    std::vector<uint8_t> bqBuffer;
    MockSyscall mockSyscall;
    SetSyscall(mockSyscall);

    size_t bufferCount = 3;
    size_t bufferSize = TEST_BUFFER_SIZE;

    // Create a sequence to enforce ordering of calls
    ::testing::Sequence seq;

    // Prepare data for ioctl to allocate dma buffer
    struct dma_heap_allocation_data expected_data;
    expected_data.len = sizeof(udx_buffer_queue_notify_info) + sizeof(udx_queue_info) * 2 +
                        sizeof(udx_buffer_queue_item) * (bufferCount + 1) * 2;

    // Expectations for allocating dma buffer
    EXPECT_CALL(mockSyscall, Ioctl(DEV_FD, DMA_HEAP_IOCTL_ALLOC, _))
        .InSequence(seq)
        .WillOnce([&expected_data, &bqBuffer](int, int, void *arg) {
            struct dma_heap_allocation_data *actual_data = static_cast<dma_heap_allocation_data *>(arg);
            EXPECT_EQ(actual_data->len, expected_data.len);
            actual_data->fd = BUFFER_FD;
            bqBuffer.resize(actual_data->len);
            return 0;
        });

    // Allocate buffer queue
    std::unique_ptr<UdxBufferQueue> bufferQueue = UdxBufferQueueManager::AllocUdxBufferQueue(bufferCount);

    ASSERT_NE(bufferQueue.get(), nullptr);
    EXPECT_EQ(bufferQueue->GetQueueBufferInfo().first, BUFFER_FD);

    // Add buffers
    for (size_t i = 0; i < bufferCount; ++i) {
        struct dma_heap_allocation_data bufData;
        bufData.len = bufferSize;

        EXPECT_CALL(mockSyscall, Ioctl(DEV_FD, DMA_HEAP_IOCTL_ALLOC, _))
            .InSequence(seq)
            .WillOnce([&bufData, i](int, int, void *arg) {
                struct dma_heap_allocation_data *actual_data = static_cast<dma_heap_allocation_data *>(arg);
                EXPECT_EQ(actual_data->len, bufData.len);
                actual_data->fd = BUFFER_FD + i + 1;
                return 0;
            });

        std::unique_ptr<UdxBuffer> buffer = UdxBufferAllocator::Alloc(bufferSize, 0);
        ASSERT_NE(buffer.get(), nullptr);

        bool addResult = bufferQueue->AddBuffer(std::move(buffer));
        ASSERT_TRUE(addResult);
    }

    // Attach filter (mock filter)
    class MockFilter : public UdxFilterBase {
    public:
        MockFilter() : UdxFilterBase(STB_CHANNEL_FD, TEST_FILTER_NAME, 1)
        {}
        MOCK_METHOD(void, OnEvent, (int eventType, void *data, size_t dataLen), (override));
        MOCK_METHOD(void, OnMessage, (int msgType, void *data, size_t dataLen), (override));
    };

    std::unique_ptr<MockFilter> mockFilter = std::make_unique<MockFilter>();

    for (size_t i = 0; i < bufferCount; ++i) {
        int expectedFd = BUFFER_FD + i + 1;
        EXPECT_CALL(mockSyscall,
            Ioctl(
                STB_CHANNEL_FD, static_cast<int>(MessageType::AttachBufferIdReq), reinterpret_cast<void *>(expectedFd)))
            .Times(1)
            .InSequence(seq);
    }

    bool attachResult = bufferQueue->AttachFilterToBuffers(mockFilter.get());
    ASSERT_TRUE(attachResult);

    // Expectations for mapping dma buffer
    EXPECT_CALL(mockSyscall, Mmap(0, expected_data.len, PROT_READ | PROT_WRITE, MAP_SHARED, BUFFER_FD, 0))
        .InSequence(seq)
        .WillOnce(Return(reinterpret_cast<void *>(bqBuffer.data())));

    for (size_t i = 0; i < bufferCount; ++i) {
        EXPECT_CALL(mockSyscall, Mmap(0, TEST_BUFFER_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, BUFFER_FD + i + 1, 0))
            .Times(1)
            .InSequence(seq)
            .WillOnce(Return(reinterpret_cast<void *>(TEST_BUFFER_SIZE)));
    }

    BufferQueueNoifyCbInfo producerInfo;
    BufferQueueNoifyCbInfo consumerInfo;

    EXPECT_TRUE(bufferQueue->SetProducerNotifyCb(producerInfo));
    EXPECT_TRUE(bufferQueue->SetConsumerNotifyCb(consumerInfo));

    bool mapResult = bufferQueue->MapBufferQueue();
    ASSERT_TRUE(mapResult);
    mapResult = bufferQueue->MapAllBuffers();
    ASSERT_TRUE(mapResult);

    // Get buffers from buffer pool and return them to work queue
    for (size_t i = 0; i < bufferCount; ++i) {
        ASSERT_EQ(bufferQueue->GetWorkBuffersCount(), i);
        ASSERT_EQ(bufferQueue->GetPoolBuffersCount(), bufferCount - i);
        UdxBufferRef ref = bufferQueue->GetBufferFromBufferPool();
        ASSERT_EQ(ref.GetBufferFd(), BUFFER_FD + i + 1);

        bool retResult = bufferQueue->ReturnBufferToWorkQueue(ref);
        ASSERT_TRUE(retResult);
    }

    // Get buffers from work queue and return them to buffer pool
    for (size_t i = 0; i < bufferCount; ++i) {
        ASSERT_EQ(bufferQueue->GetWorkBuffersCount(), bufferCount - i);
        ASSERT_EQ(bufferQueue->GetPoolBuffersCount(), i);
        UdxBufferRef ref = bufferQueue->GetBufferFromWorkQueue();
        ASSERT_EQ(ref.GetBufferFd(), BUFFER_FD + i + 1);

        bool retResult = bufferQueue->ReturnBufferToBufferPool(ref);
        ASSERT_TRUE(retResult);
    }

    // Unmap and close all buffers
    EXPECT_CALL(mockSyscall, Close(_)).Times(bufferCount + 1 + 1).WillRepeatedly(Return(0));

    EXPECT_CALL(mockSyscall, Munmap(_, _)).Times(bufferCount + 1).WillRepeatedly(Return(0));
    // Unmap dma buffer
    bufferQueue.reset(nullptr);
}