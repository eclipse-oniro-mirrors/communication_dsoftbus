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

#include "pipeline.h"
#include <cstdio>
#include <linux/dma-heap.h>

class TestFilter : public UdxFilterBase {
public:
    TestFilter(int32_t channelFd, const std::string &filterName, size_t padNum)
        : UdxFilterBase(channelFd, filterName, padNum)
    {}
    void OnEvent(int eventType, void *data, size_t dataLen)
    {}
};

class TestFilterFactory : public UdxFilterFactory {
public:
    TestFilterFactory()
    {}
    std::shared_ptr<UdxFilterBase> CreateFilter(const std::string &filterTyp, const std::string &filterName)
    {
        return std::make_shared<TestFilter>(GetChannelFd(), filterName, 0);
    }
    const std::string GetSupportFilterType()
    {
        return "TestFilter";
    }
    const std::string GetServiceName()
    {
        return "http";
    }
};
ADD_FILTER_FACTORY(TestFilterFactory)

size_t g_bufferQueueCap = 5;
#define TEST_BUFFER_CAP 1024
#define TEST_BUFFER_SIZE (TEST_BUFFER_CAP / 2)
constexpr size_t BUFFER_QUEUE_CAPACITY = 10;
int main()
{
    UdxPipeline pipeline;
    std::unique_ptr<UdxBufferQueue> bq = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFER_QUEUE_CAPACITY);
    if (bq == nullptr) {
        printf("alloc buffer queue error!\n");
        return -1;
    }
    printf("Alloc bufferqueue success, fd:%d\n", bq->GetQueueBufferInfo().first);
    for (size_t i = 0; i < g_bufferQueueCap; ++i) {
        bq->AddBuffer(UdxBufferAllocator::Alloc(TEST_BUFFER_CAP, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    std::shared_ptr<UdxFilterBase> filter = pipeline.CreateUdxFilter("TestFilter", "TestFilter");
    if (filter == nullptr) {
        printf("create TestFilter failed\n");
        return -1;
    }
    pipeline.SetHeadFilter(filter);
    printf("Create filter success, fd:%d\n", filter->GetChannelFd());
    int32_t res = filter->SetInputBufferQueue(std::move(bq));
    if (res == -1) {
        printf("SetInputBuffer queue error, %d\n", res);
    }
    printf("SetInputBuffer queue success\n");
    res = pipeline.Prepare();
    if (res == -1) {
        printf("Prepare error, %d\n", res);
    }
    res = pipeline.Start();
    if (res == -1) {
        printf("Start error, %d\n", res);
    }
    res = pipeline.Pause();
    if (res == -1) {
        printf("Pause error, %d\n", res);
    }
    res = pipeline.Resume();
    if (res == -1) {
        printf("Resume error, %d\n", res);
    }
    res = pipeline.Stop();
    if (!res) {
        printf("Stop error, %d\n", res);
    }
}