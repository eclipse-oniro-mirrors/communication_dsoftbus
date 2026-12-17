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
#include "filter_base.h"
#include "syscall_if.h"
#include <linux/dma-heap.h>

using ::testing::_;
using ::testing::Return;
using ::testing::StrEq;
#define UDX_SERVICE_PATH "/dev/udx_service"

class MockSyscall : public SystemCallInterface {
public:
    MOCK_METHOD(int, Open, (const char *pathname, int flags, mode_t mode), (override));
    MOCK_METHOD(int, Close, (int fd), (override));
    MOCK_METHOD(void *, Mmap, (void *addr, size_t length, int prot, int flags, int fd, off_t offset), (override));
    MOCK_METHOD(int, Munmap, (void *addr, size_t length), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd), (override));
    MOCK_METHOD(int, Ioctl, (int fd, int cmd, void *arg), (override));
};

class MockUdxFilter : public UdxFilterBase {
public:
    MockUdxFilter(int32_t channelFd, const std::string &filterName, int32_t padNum = 1)
        : UdxFilterBase(channelFd, filterName, padNum)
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

#define FILTER_NAME "UdxUrlDownloader"
constexpr int SET_QUEUE_IOCTL_TIMES = 2;
constexpr int ATTACH_BUFFER_IOCTL_TIMES = 3;
constexpr int SHARED_INPUT_ATTACH_IOCTL_TIMES = 6;

class MockUdxFilterFactory : public UdxFilterFactory {
public:
    MockUdxFilterFactory() : padNum(1)
    {}
    const std::string GetSupportFilterType() override
    {
        return FILTER_NAME;
    }
    const std::string GetServiceName() override
    {
        return FILTER_NAME;
    }
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp, const std::string &filterName) override
    {
        return std::make_shared<MockUdxFilter>(GetChannelFd(), filterName, padNum);
    }
    int32_t padNum;
};

#define STUB_SERVICE_FD 5
#define STUB_CHANNEL_FD 6
TEST(UdxPipeFilterCreatorTest, CreateUdxFilter)
{
    MockSyscall mockSyscall;
    SetSyscall(mockSyscall);

    ::testing::Sequence seq;
    MockUdxFilterFactory mockFactory;

    UdxPipeFilterCreator::RegistFilterFactory(&mockFactory);
    EXPECT_CALL(mockSyscall, Open(StrEq(UDX_SERVICE_PATH), O_RDWR, _))
        .InSequence(seq)
        .WillOnce(testing::Return(STUB_SERVICE_FD));
    EXPECT_CALL(mockSyscall, Close(STUB_SERVICE_FD)).Times(1).WillRepeatedly(Return(0));
    struct udx_service_alloc_channel cmd;
    if (memcpy_s(cmd.name, sizeof(cmd.name), FILTER_NAME, strlen(FILTER_NAME)) != EOK) {
        return;
    }
    ASSERT_EQ(memset_s(cmd.name, sizeof(cmd.name), 0, sizeof(cmd.name) - 1), EOK);
    ASSERT_EQ(strncpy_s(cmd.name, sizeof(cmd.name), FILTER_NAME, sizeof(cmd.name) - 1), EOK);

    EXPECT_CALL(mockSyscall, Ioctl(STUB_SERVICE_FD, UDX_CHANNEL_ALLOC, _))
        .Times(1)
        .InSequence(seq)
        .WillRepeatedly(testing::DoAll(testing::Invoke([](int fd, int cmd, void *arg) {
            struct udx_service_alloc_channel *channelCmd = static_cast<struct udx_service_alloc_channel *>(arg);
            EXPECT_STREQ(channelCmd->name, FILTER_NAME);
        }),
            Return(STUB_CHANNEL_FD)));

    std::shared_ptr<UdxFilterBase> filter1 =
        UdxPipeFilterCreator::CreateUdxFilter("UdxUrlDownloader", "UdxUrlDownloader");
    EXPECT_CALL(mockSyscall, Close(STUB_CHANNEL_FD)).Times(1).InSequence(seq).WillRepeatedly(Return(0));
    EXPECT_NE(filter1, nullptr);
}

#define DEV_FD 10
#define BUFFER_FD 11
#define TEST_BUFFER_SIZE 1024
#define BUFFER_COUNT 3
class UdxFilterBaseTest : public ::testing::Test {
public:
    UdxFilterBaseTest()
    {
        mockFilter = std::make_shared<MockUdxFilter>(STUB_CHANNEL_FD, "TestFilter", 0);
        SetSyscall(mockSyscall);
        size_t bufferQueueSize = sizeof(udx_buffer_queue_notify_info) + sizeof(udx_queue_info) * 2 +
                                 sizeof(udx_buffer_queue_item) * BUFFER_COUNT * 2;
        bufferQueue =
            std::make_unique<UdxBufferQueue>(std::make_unique<UdxBuffer>(BUFFER_FD, bufferQueueSize), BUFFER_COUNT);
        buffer.resize(bufferQueueSize);
        for (int i = 0; i < BUFFER_COUNT; ++i) {
            bufferQueue->AddBuffer(std::make_unique<UdxBuffer>(BUFFER_FD + 1 + i, TEST_BUFFER_SIZE));
        }
        EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, _, _)).Times(SET_QUEUE_IOCTL_TIMES).WillRepeatedly(Return(0));
        mockFilter->SetInputBufferQueue(std::move(bufferQueue));
    }

    ~UdxFilterBaseTest()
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
    std::shared_ptr<MockUdxFilter> mockFilter;
    std::vector<uint8_t> buffer;
    std::unique_ptr<UdxBufferQueue> bufferQueue;
    ::testing::Sequence seq;
};

TEST_F(UdxFilterBaseTest, Prepare)
{
    // Expectations for mapping dma buffer
    EXPECT_CALL(mockSyscall, Mmap(0, buffer.size(), PROT_READ | PROT_WRITE, MAP_SHARED, BUFFER_FD, 0))
        .WillOnce(Return(reinterpret_cast<void *>(buffer.data())));

    for (size_t i = 0; i < BUFFER_COUNT; ++i) {
        EXPECT_CALL(mockSyscall, Mmap(0, TEST_BUFFER_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, BUFFER_FD + i + 1, 0))
            .Times(1)
            .WillOnce(Return(reinterpret_cast<void *>(1 + i)));
    }

    // call sendMsg
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_PREPARE_REQ)).Times(1).WillOnce(Return(0));

    // call prepare
    EXPECT_CALL(*mockFilter, Prepare_()).Times(1).WillOnce(Return(0));
    int result = mockFilter->Prepare();
    EXPECT_EQ(result, 0);

    EXPECT_CALL(mockSyscall, Munmap(_, _)).Times(1 + BUFFER_COUNT);
}

TEST_F(UdxFilterBaseTest, Start)
{
    mockFilter->SetCurStatus(UdxStatus::Prepared);
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_START_REQ))
        .Times(1)
        .InSequence(seq)
        .WillOnce(Return(0));

    EXPECT_CALL(*mockFilter, Start_()).Times(1).InSequence(seq).WillOnce(Return(0));

    int result = mockFilter->Start();
    EXPECT_EQ(result, 0);
}

TEST_F(UdxFilterBaseTest, Stop)
{
    mockFilter->SetCurStatus(UdxStatus::Running);
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_STOP_REQ))
        .Times(1)
        .InSequence(seq)
        .WillOnce(Return(0));

    EXPECT_CALL(*mockFilter, Stop_()).Times(1).InSequence(seq).WillOnce(Return(0));

    int result = mockFilter->Stop();
    EXPECT_EQ(result, 0);
}

TEST_F(UdxFilterBaseTest, Pause)
{
    mockFilter->SetCurStatus(UdxStatus::Running);
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_PAUSE_REQ))
        .Times(1)
        .InSequence(seq)
        .WillOnce(Return(0));

    EXPECT_CALL(*mockFilter, Pause_()).Times(1).InSequence(seq).WillOnce(Return(0));

    int result = mockFilter->Pause();
    EXPECT_EQ(result, 0);
}

TEST_F(UdxFilterBaseTest, Reset)
{
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_RESET_REQ))
        .Times(1)
        .InSequence(seq)
        .WillOnce(Return(0));

    EXPECT_CALL(*mockFilter, Reset_()).Times(1).InSequence(seq).WillOnce(Return(0));

    int result = mockFilter->Reset();
    EXPECT_EQ(result, 0);
}

TEST_F(UdxFilterBaseTest, Resume)
{
    mockFilter->SetCurStatus(UdxStatus::Paused);
    EXPECT_CALL(mockSyscall, Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_RESUME_REQ))
        .Times(1)
        .InSequence(seq)
        .WillOnce(Return(0));

    EXPECT_CALL(*mockFilter, Resume_()).Times(1).InSequence(seq).WillOnce(Return(0));

    int result = mockFilter->Resume();
    EXPECT_EQ(result, 0);
}

#define SRC_CHANNEL 7
TEST_F(UdxFilterBaseTest, SendCtrlEvent)
{
    MockUdxFilter srcFilter(SRC_CHANNEL, "TestFilter");
    EXPECT_CALL(mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(BUFFER_FD)))
        .Times(1)
        .WillOnce(Return(0));
    EXPECT_CALL(
        mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, reinterpret_cast<void *>(BUFFER_FD)))
        .Times(1)
        .WillOnce(Return(0));
    srcFilter.Link(mockFilter, 0);
    const int32_t event = 0xff;
    EXPECT_CALL(*mockFilter, OnEvent(event, nullptr, _)).Times(1);
    srcFilter.SendCtrlEvent(event, nullptr, 0);
    EXPECT_CALL(mockSyscall, Close(SRC_CHANNEL)).WillOnce(Return(0));
}

TEST_F(UdxFilterBaseTest, AttachBufferQueueBuffers)
{
    MockUdxFilter srcFilter(SRC_CHANNEL, "TestFilter");
    EXPECT_CALL(mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(BUFFER_FD)))
        .Times(1)
        .WillOnce(Return(0));
    EXPECT_CALL(
        mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, reinterpret_cast<void *>(BUFFER_FD)))
        .Times(1)
        .WillOnce(Return(0));
    srcFilter.Link(mockFilter, 0);

    EXPECT_CALL(srcFilter, UseInputBufferForOutput(_)).WillOnce(Return(false));
    std::vector<std::shared_ptr<UdxBufferQueue>> queues;
    for (int i = 0; i < BUFFER_COUNT; ++i) {
        EXPECT_CALL(mockSyscall,
            Ioctl(STUB_CHANNEL_FD, UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(BUFFER_FD + 1 + i)))
            .WillOnce(Return(false));
    }
    for (int i = 0; i < BUFFER_COUNT; ++i) {
        EXPECT_CALL(
            mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(BUFFER_FD + 1 + i)))
            .WillOnce(Return(false));
    }
    srcFilter.AttachBufferQueueBuffers(queues);

    EXPECT_CALL(mockSyscall, Close(SRC_CHANNEL)).WillOnce(Return(0));
}

class MockFunction {
public:
    MOCK_METHOD(void, Call, (int, void *), ());
};

#define NO_USE_PRE_INPUT_1 2
#define NO_USE_PRE_INPUT_2 3
#define USE_PRE_INPUT_1 4
#define USE_PRE_INPUT_2 5
#define END_CHANNEL 6

#define BUFFER_QUEUE_FD_BASE 20
TEST_F(UdxFilterBaseTest, AttachBufferQueueBuffersWithPass)
{
    MockUdxFilter srcFilter(SRC_CHANNEL, "TestFilter");
    std::shared_ptr<MockUdxFilter> noUsePreInput1 =
        std::make_shared<MockUdxFilter>(NO_USE_PRE_INPUT_1, "NO_USE_PRE_INPUT_1");
    std::shared_ptr<MockUdxFilter> noUsePreInput2 =
        std::make_shared<MockUdxFilter>(NO_USE_PRE_INPUT_2, "NO_USE_PRE_INPUT_2");
    std::shared_ptr<MockUdxFilter> usePreInput1 = std::make_shared<MockUdxFilter>(USE_PRE_INPUT_1, "USE_PRE_INPUT_1");
    std::shared_ptr<MockUdxFilter> usePreInput2 = std::make_shared<MockUdxFilter>(USE_PRE_INPUT_2, "USE_PRE_INPUT_2");
    std::shared_ptr<MockUdxFilter> end = std::make_shared<MockUdxFilter>(END_CHANNEL, "END_CHANNEL", 0);

    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_1, UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    auto noUseInput1InputQ = std::make_unique<UdxBufferQueue>(
        std::make_unique<UdxBuffer>(BUFFER_QUEUE_FD_BASE + NO_USE_PRE_INPUT_1, TEST_BUFFER_SIZE), BUFFER_COUNT);
    for (int i = 0; i < BUFFER_COUNT; ++i) {
        noUseInput1InputQ->AddBuffer(
            std::make_unique<UdxBuffer>(NO_USE_PRE_INPUT_1 * BUFFER_COUNT + i, TEST_BUFFER_SIZE));
    }
    noUsePreInput1->SetInputBufferQueue(std::move(noUseInput1InputQ));

    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_2, UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    auto noUseInput2InputQ = std::make_unique<UdxBufferQueue>(
        std::make_unique<UdxBuffer>(BUFFER_QUEUE_FD_BASE + NO_USE_PRE_INPUT_2, TEST_BUFFER_SIZE), BUFFER_COUNT);
    for (int i = 0; i < BUFFER_COUNT; ++i) {
        noUseInput2InputQ->AddBuffer(
            std::make_unique<UdxBuffer>(NO_USE_PRE_INPUT_2 * BUFFER_COUNT + i, TEST_BUFFER_SIZE));
    }
    noUsePreInput2->SetInputBufferQueue(std::move(noUseInput2InputQ));

    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_1, UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    usePreInput1->SetInputBufferQueue(std::make_unique<UdxBufferQueue>(
        std::make_unique<UdxBuffer>(BUFFER_QUEUE_FD_BASE + USE_PRE_INPUT_1, TEST_BUFFER_SIZE), BUFFER_COUNT));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_2, UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    usePreInput2->SetInputBufferQueue(std::make_unique<UdxBufferQueue>(
        std::make_unique<UdxBuffer>(BUFFER_QUEUE_FD_BASE + USE_PRE_INPUT_2, TEST_BUFFER_SIZE), BUFFER_COUNT));

    EXPECT_CALL(mockSyscall, Ioctl(END_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(END_CHANNEL, UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    auto endInputQ = std::make_unique<UdxBufferQueue>(
        std::make_unique<UdxBuffer>(BUFFER_QUEUE_FD_BASE + END_CHANNEL, TEST_BUFFER_SIZE), BUFFER_COUNT);
    for (int i = 0; i < BUFFER_COUNT; ++i) {
        endInputQ->AddBuffer(std::make_unique<UdxBuffer>(END_CHANNEL * BUFFER_COUNT + i, TEST_BUFFER_SIZE));
    }
    end->SetInputBufferQueue(std::move(endInputQ));

    EXPECT_CALL(mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    srcFilter.Link(noUsePreInput1, 0);
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_1, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    noUsePreInput1->Link(noUsePreInput2, 0);
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_2, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    noUsePreInput2->Link(usePreInput1, 0);
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_1, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    usePreInput1->Link(usePreInput2, 0);
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _)).WillOnce(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_2, UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, _)).WillOnce(Return(0));
    usePreInput2->Link(end, 0);

    std::vector<std::shared_ptr<UdxBufferQueue>> queues;
    EXPECT_CALL(srcFilter, UseInputBufferForOutput(_)).WillOnce(Return(false));
    EXPECT_CALL(*noUsePreInput1, UseInputBufferForOutput(_)).WillOnce(Return(false));
    EXPECT_CALL(*noUsePreInput2, UseInputBufferForOutput(_)).WillOnce(Return(true));
    EXPECT_CALL(*usePreInput1, UseInputBufferForOutput(_)).WillOnce(Return(true));
    EXPECT_CALL(*usePreInput2, UseInputBufferForOutput(_)).WillOnce(Return(false));

    EXPECT_CALL(mockSyscall, Ioctl(SRC_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(ATTACH_BUFFER_IOCTL_TIMES)
        .WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(SHARED_INPUT_ATTACH_IOCTL_TIMES)
        .WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(NO_USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(ATTACH_BUFFER_IOCTL_TIMES)
        .WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_1, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(ATTACH_BUFFER_IOCTL_TIMES)
        .WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(USE_PRE_INPUT_2, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(SHARED_INPUT_ATTACH_IOCTL_TIMES)
        .WillRepeatedly(Return(0));
    EXPECT_CALL(mockSyscall, Ioctl(END_CHANNEL, UDX_IOCTL_CMD_ATTACH_BUFFER, _))
        .Times(ATTACH_BUFFER_IOCTL_TIMES)
        .WillRepeatedly(Return(0));

    srcFilter.AttachBufferQueueBuffers(queues);

    EXPECT_CALL(mockSyscall, Close(_)).WillRepeatedly(Return(0));
}