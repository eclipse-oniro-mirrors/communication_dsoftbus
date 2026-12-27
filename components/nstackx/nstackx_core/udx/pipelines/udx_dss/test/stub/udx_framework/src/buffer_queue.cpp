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

#include "buffer_queue.h"
#include <linux/dma-heap.h>
#include <cstdio>
#include "filter_base.h"
#include <cstring>
#include <unistd.h>
#include <cerrno>
#include <thread>
constexpr int RETRY_INTERVAL_MS = 10;
constexpr size_t QUEUE_COUNT = 2;

UdxBufferQueue::UdxBufferQueue(std::unique_ptr<UdxBuffer> &&dmaBuffer, size_t bufferCount)
    : dataQueue(nullptr), emptyQueue(nullptr), notifyInfo(nullptr), bufferCount(bufferCount), inputTask(nullptr),
      outputTask(nullptr)
{
    this->dmaBuffer = std::move(dmaBuffer);
    fifoInfo[0].fd = this->dmaBuffer->GetBufferFd();
    fifoInfo[0].offset = sizeof(udx_buffer_queue_notify_info);
    fifoInfo[0].len = sizeof(udx_queue_info) + sizeof(udx_buffer_queue_item) * (bufferCount + 1);
    fifoInfo[0].type = 0;

    fifoInfo[1].fd = this->dmaBuffer->GetBufferFd();
    fifoInfo[1].offset = fifoInfo[0].offset + fifoInfo[0].len;
    fifoInfo[1].len = fifoInfo[0].len;
    fifoInfo[1].type = 1;
}

bool UdxBufferQueue::AddBuffer(std::unique_ptr<UdxBuffer> &&buffer)
{
    if (buffer == nullptr) {
        return false;
    }
    bufferVec.emplace_back(std::move(buffer));
    return true;
}

bool UdxBufferQueue::MapBufferQueue()
{
    if (dmaBuffer == nullptr) {
        printf("dmaBuffer is pointed to nullptr");
        return false;
    }
    void *addr = dmaBuffer->Map();
    if (addr == nullptr || addr == reinterpret_cast<void *>(-1)) {
        printf("Map bufferqueue memory failed, fd:%d, errno:%s\n", dmaBuffer->GetBufferFd(), strerror(errno));
        return false;
    }
    notifyInfo = (udx_buffer_queue_notify_info *)addr;

    uintptr_t queueStartAddr = (uintptr_t)&notifyInfo[1];
    emptyQueue = (udx_queue_info *)queueStartAddr;
    emptyQueue->head = 0;
    emptyQueue->tail = 0;
    emptyQueue->capacity = bufferCount;
    dataQueue = (udx_queue_info *)(queueStartAddr + fifoInfo[0].len);
    dataQueue->head = 0;
    dataQueue->tail = 0;
    dataQueue->capacity = bufferCount;
    return true;
}

bool UdxBufferQueue::MapAllBuffers()
{
    if (notifyInfo == nullptr) {
        if (!MapBufferQueue()) {
            return false;
        }
    }
    producerInfo.HTSMsgId = inputTask->get_wait_event();
    consumerInfo.HTSMsgId = outputTask->get_wait_event();

    notifyInfo->producerInfo = producerInfo;
    notifyInfo->consumerInfo = consumerInfo;

    for (const auto &buffer : bufferVec) {
        if (buffer->Map() == nullptr) {
            printf("Map buffer memory failed, fd:%d\n", buffer->GetBufferFd());
            return false;
        }
        if (!ReturnBufferToBufferPool(buffer->GetBufferRef())) {
            return false;
        }
    }
    return true;
}

int UdxBufferQueue::GetBQFd()
{
    return dmaBuffer->GetBufferFd();
}

bool UdxBufferQueue::AttachFilterToBuffers(UdxFilterBase *filter)
{
    if (filter == nullptr) {
        printf("Attach filter failed, input filter is nullptr\n");
        return false;
    }
    return true;
}

bool UdxBufferQueue::SetInputHtsTask(std::shared_ptr<hcs_task> &task)
{
    inputTask = task;
    return true;
}
bool UdxBufferQueue::SetOutputHtsTask(std::shared_ptr<hcs_task> &task)
{
    outputTask = task;
    return true;
}

UdxBufferRef UdxBufferQueue::GetBufferFromWorkQueue()
{
    while (workQueue.empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_INTERVAL_MS));
    }
    UdxBufferRef ref = workQueue.front();
    workQueue.pop();
    return ref;
}

bool UdxBufferQueue::ReturnBufferToWorkQueue(const UdxBufferRef &buffer)
{
    workQueue.push(buffer);
    return true;
}

UdxBufferRef UdxBufferQueue::GetBufferFromBufferPool()
{
    while (bufferPool.empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_INTERVAL_MS));
    }
    UdxBufferRef ref = bufferPool.front();
    bufferPool.pop();
    return ref;
}

bool UdxBufferQueue::ReturnBufferToBufferPool(const UdxBufferRef &buffer)
{
    bufferPool.push(buffer);
    return true;
}

size_t UdxBufferQueue::GetPoolBuffersCount()
{
    return bufferPool.size();
}

size_t UdxBufferQueue::GetWorkBuffersCount()
{
    return workQueue.size();
}

std::unique_ptr<UdxBufferQueue> DftUdxBufferQueueAllocFunc(size_t bufferCount)
{
    std::unique_ptr<UdxBuffer> dmaBuffer =
        UdxBufferAllocator::Alloc(sizeof(udx_buffer_queue_notify_info) + sizeof(udx_queue_info) * QUEUE_COUNT +
                                      sizeof(udx_buffer_queue_item) * (bufferCount + 1) * QUEUE_COUNT,
            DMA_HEAP_VALID_HEAP_FLAGS);
    if (dmaBuffer == nullptr) {
        printf("Alloc buffer failed\n");
        return nullptr;
    }
    return std::make_unique<UdxBufferQueue>(std::move(dmaBuffer), bufferCount);
}

QueueAllocFunc UdxBufferQueueManager::allocFunc = DftUdxBufferQueueAllocFunc;
bool UdxBufferQueueManager::SetUdxBufferQueueAllocator(QueueAllocFunc allocFunc)
{
    if (allocFunc == nullptr) {
        return false;
    }
    UdxBufferQueueManager::allocFunc = allocFunc;
    return true;
}

std::unique_ptr<UdxBufferQueue> UdxBufferQueueManager::AllocUdxBufferQueue(size_t bufferCount)
{
    return allocFunc(bufferCount);
}