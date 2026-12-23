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

size_t g_bufferQueueCap = 5;
#define TEST_BUFFER_CAP 1024
#define TEST_BUFFER_SIZE (TEST_BUFFER_CAP / 2)
constexpr size_t BUFFER_QUEUE_CAPACITY = 10;
int main()
{
    std::unique_ptr<UdxBufferQueue> bq = UdxBufferQueueManager::AllocUdxBufferQueue(BUFFER_QUEUE_CAPACITY);
    if (bq->GetPoolBuffersCount() != 0) {
        printf("BufferPool Cnt Assert Failed! should be 0\n");
        return -1;
    }
    if (bq->GetWorkBuffersCount() != 0) {
        printf("WorkQueue Cnt Assert Failed! should be 0\n");
        return -1;
    }
    for (size_t i = 0; i < g_bufferQueueCap; ++i) {
        bq->AddBuffer(UdxBufferAllocator::Alloc(TEST_BUFFER_CAP, DMA_HEAP_VALID_HEAP_FLAGS));
    }
    if (!bq->MapAllBuffers()) {
        printf("Map All Buffers Failed!\n");
        return -1;
    }
    if (bq->GetPoolBuffersCount() != g_bufferQueueCap) {
        printf("BufferPool Cnt Assert Failed! should be 5, %zu\n", bq->GetPoolBuffersCount());
        return -1;
    }
    if (bq->GetWorkBuffersCount() != 0) {
        printf("WorkQueue Cnt Assert Failed! should be 0, %zu\n", bq->GetWorkBuffersCount());
        return -1;
    }
    for (size_t i = 0; i < g_bufferQueueCap; ++i) {
        if (bq->GetPoolBuffersCount() != g_bufferQueueCap - i) {
            printf(
                "BufferPool Cnt Assert Failed! should be %zu, %zu\n", g_bufferQueueCap - i, bq->GetPoolBuffersCount());
        }
        if (bq->GetWorkBuffersCount() != i) {
            printf("WorkPool Cnt Assert Failed! should be %zu, %zu\n", i, bq->GetWorkBuffersCount());
        }
        UdxBufferRef buffer = bq->GetBufferFromBufferPool();
        if (buffer.GetCapacity() != TEST_BUFFER_CAP) {
            printf("Assert buffer cap filed, %zu\n", buffer.GetCapacity());
        }
        if (buffer.GetSize() != 0) {
            printf("Assert buffer cap filed, %zu\n", buffer.GetSize());
        }
        buffer.SetFirstPackage(true);
        buffer.SetLastPackage(true);
        buffer.SetErrorPackage(true);
        buffer.SetSize(TEST_BUFFER_SIZE);
        bq->ReturnBufferToWorkQueue(buffer);
    }

    for (size_t i = 0; i < g_bufferQueueCap; ++i) {
        if (bq->GetWorkBuffersCount() != g_bufferQueueCap - i) {
            printf("WorkPool Cnt Assert Failed! should be %zu, %zu\n", g_bufferQueueCap - i, bq->GetPoolBuffersCount());
        }
        if (bq->GetPoolBuffersCount() != i) {
            printf("BufferPool Cnt Assert Failed! should be %zu, %zu\n", i, bq->GetWorkBuffersCount());
        }
        UdxBufferRef buffer = bq->GetBufferFromWorkQueue();
        if (buffer.GetSize() != TEST_BUFFER_SIZE) {
            printf("Assert buffer size filed, %zu\n", buffer.GetSize());
        }
        if (!buffer.IsErrorPackage() || !buffer.IsFirstPackage() || !buffer.IsLastPackage()) {
            printf("Assert queue item attr error\n");
        }
        bq->ReturnBufferToBufferPool(buffer);
    }
}