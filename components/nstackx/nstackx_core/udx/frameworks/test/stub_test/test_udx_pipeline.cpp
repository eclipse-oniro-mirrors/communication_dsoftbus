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
#include "pipeline.h"
#include "syscall_if.h"

using ::testing::_;
using ::testing::Return;
using ::testing::StrEq;

uint32_t STUB_SRC_FD = 2;
uint32_t STUB_SINK_FD = 3;
class MockUdxFilter : public UdxFilterBase {
public:
    MockUdxFilter(int32_t channelFd, const std::string &filterName, int32_t padNum = 1)
        : UdxFilterBase(channelFd, filterName, padNum)
    {}
    ~MockUdxFilter()
    {}
    MOCK_METHOD(int, Prepare_, (), (override));
    MOCK_METHOD(int, Start_, (), (override));
    MOCK_METHOD(int, Stop_, (), (override));
    MOCK_METHOD(int, Reset_, (), (override));
    MOCK_METHOD(int, Pause_, (), (override));
    MOCK_METHOD(int, Resume_, (), (override));

    MOCK_METHOD(bool, UseInputBufferForOutput, (int idx), (override));
    MOCK_METHOD(void, OnEvent, (int eventType, void *data, size_t dataLen), (override));
    MOCK_METHOD(void, OnMessage, (int msgType, void *data, size_t dataLen), (override));
};

class SrcFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "SrcFilter";
    }
    const std::string GetServiceName()
    {
        return "SrcFilter";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp, const std::string &filterName)
    {
        return std::make_shared<MockUdxFilter>(STUB_SRC_FD, filterName);
    }
};
ADD_FILTER_FACTORY(SrcFilterFactory)

class SinkFilterFactory : public UdxFilterFactory {
public:
    const std::string GetSupportFilterType()
    {
        return "SinkFilter";
    }
    const std::string GetServiceName()
    {
        return "SinkFilter";
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp, const std::string &filterName)
    {
        return std::make_shared<MockUdxFilter>(STUB_SINK_FD, filterName, 0);
    }
};
ADD_FILTER_FACTORY(SinkFilterFactory)

class MockSyscall : public SystemCallInterface {
public:
    MOCK_METHOD(int, Open, (const char *pathname, int flags, mode_t mode), (override));
    MOCK_METHOD(int, Close, (int fd), (override));
    MOCK_METHOD(void *, Mmap, (void *addr, size_t length, int prot, int flags, int fd, off_t offset), (override));
    MOCK_METHOD(int, Munmap, (void *addr, size_t length), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd, void *arg), (override));
};

#define BUFFER_FD 11
#define TEST_BUFFER_SIZE 1024
#define BUFFER_COUNT 3
constexpr int SET_QUEUE_IOCTL_TIMES = 2;
constexpr int FIRST_BUFFER_FD = BUFFER_FD + 1;
constexpr int SECOND_BUFFER_FD = BUFFER_FD + 2;
constexpr int THIRD_BUFFER_FD = BUFFER_FD + 3;
class UdxPipelineTest : public ::testing::Test {
public:
    UdxPipelineTest()
    {
        SetSyscall(mockSyscall);
        srcFilter = std::static_cast<MockUdxFilter>(pipeline.CreateUdxFilter("SrcFilter", "SrcFilter"));
        sinkFilter = std::static_cast<MockUdxFilter>(pipeline.CreateUdxFilter("SinkFilter", "SinkFilter"));
        size_t bufferQueueSize = sizeof(udx_buffer_queue_notify_info) + sizeof(udx_queue_info) * 2 +
                                 sizeof(udx_buffer_queue_item) * BUFFER_COUNT * 2;
        bufferQueue =
            std::make_unique<UdxBufferQueue>(std::make_unique<UdxBuffer>(BUFFER_FD, bufferQueueSize), BUFFER_COUNT);
        buffer.resize(bufferQueueSize);
        for (int i = 0; i < BUFFER_COUNT; ++i) {
            bufferQueue->AddBuffer(std::make_unique<UdxBuffer>(BUFFER_FD + 1 + i, TEST_BUFFER_SIZE));
        }
        EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _, _)).Times(SET_QUEUE_IOCTL_TIMES).WillRepeatedly(Return(0));
        EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _, _)).Times(SET_QUEUE_IOCTL_TIMES).WillRepeatedly(Return(0));
        sinkFilter->SetInputBufferQueue(std::move(bufferQueue));
        srcFilter->Link(sinkFilter, 0);
        pipeline.SetHeadFilter(srcFilter);
    }

    ~UdxPipelineTest()
    {}

    void SetUp() override
    {
        // Setup code here if needed
        SetSyscall(mockSyscall);
    }
    void TearDown() override
    {
        EXPECT_CALL(mockSyscall, Close(_)).WillRepeatedly(Return(0));
    }
    MockSyscall mockSyscall;
    std::shared_ptr<MockUdxFilter> srcFilter;
    std::shared_ptr<MockUdxFilter> sinkFilter;

    UdxPipeline pipeline;
    ::testing::Sequence seq;
    std::vector<uint8_t> buffer;
    std::unique_ptr<UdxBufferQueue> bufferQueue;
};

TEST_F(UdxPipelineTest, Prepare)
{
    // attach buffer
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _, _)).Times(BUFFER_COUNT).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _, _)).Times(BUFFER_COUNT).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, UseInputBufferForOutput(_)).WillOnce(Return(false));
    EXPECT_CALL(mockSyscall, Mmap(_, buffer.size(), _, _, BUFFER_FD, _)).WillOnce(Return(buffer.data()));
    EXPECT_CALL(mockSyscall, Mmap(_, TEST_BUFFER_SIZE, _, _, FIRST_BUFFER_FD, _))
        .WillOnce(Return(reinterpret_cast<void *>(FIRST_BUFFER_FD)));
    EXPECT_CALL(mockSyscall, Mmap(_, TEST_BUFFER_SIZE, _, _, SECOND_BUFFER_FD, _))
        .WillOnce(Return(reinterpret_cast<void *>(SECOND_BUFFER_FD)));
    EXPECT_CALL(mockSyscall, Mmap(_, TEST_BUFFER_SIZE, _, _, THIRD_BUFFER_FD, _))
        .WillOnce(Return(reinterpret_cast<void *>(THIRD_BUFFER_FD)));
    EXPECT_CALL(*srcFilter, Prepare_()).WillOnce(Return(0));
    // prepare
    EXPECT_CALL(*sinkFilter, Prepare_()).WillOnce(Return(0));
    pipeline.Prepare();
    EXPECT_CALL(mockSyscall, Munmap(_, _)).Times(1 + BUFFER_COUNT);
}
TEST_F(UdxPipelineTest, Start)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, Start_()).WillOnce(Return(0));
    EXPECT_CALL(*sinkFilter, Start_()).WillOnce(Return(0));
    pipeline.Start();
}
TEST_F(UdxPipelineTest, Stop)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, Stop_()).WillOnce(Return(0));
    EXPECT_CALL(*sinkFilter, Stop_()).WillOnce(Return(0));
    pipeline.Stop();
}
TEST_F(UdxPipelineTest, Reset)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, Reset_()).WillOnce(Return(0));
    EXPECT_CALL(*sinkFilter, Reset_()).WillOnce(Return(0));
    pipeline.Reset();
}
TEST_F(UdxPipelineTest, Pause)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, Pause_()).WillOnce(Return(0));
    EXPECT_CALL(*sinkFilter, Pause_()).WillOnce(Return(0));
    pipeline.Pause();
}
TEST_F(UdxPipelineTest, Resume)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SRC_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(STUB_SINK_FD, _)).Times(1).WillRepeatedly(Return(0));
    EXPECT_CALL(*srcFilter, Resume_()).WillOnce(Return(0));
    EXPECT_CALL(*sinkFilter, Resume_()).WillOnce(Return(0));
    pipeline.Resume();
}