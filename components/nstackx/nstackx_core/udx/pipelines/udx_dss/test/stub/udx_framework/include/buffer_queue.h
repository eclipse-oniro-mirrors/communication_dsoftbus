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

#ifndef UDX_BUFFER_QUEUE_H
#define UDX_BUFFER_QUEUE_H
#include <vector>
#include <queue>
#include "buffer.h"
#include <memory>
#include "ffrt_dynamic_graph.h"

class UdxFilterBase;

#define BQ_STRING_MAX_LEN 32
#define BQ_INVALID_HTS_ID -1
#define BQ_INVALID_SERVICE_PID -1
#define BQ_INVALID_NOTIFY_CB nullptr
struct BufferQueueNoifyCbInfo {
    char serviceName[BQ_STRING_MAX_LEN];
    char serviceDevName[BQ_STRING_MAX_LEN];
    int servicePID;
    int HTSDevId;
    int HTSMsgId;
    void (*notifyCb)();
};

typedef struct {
    unsigned int head;
    unsigned int tail;
    unsigned int capacity;
    unsigned int magic;
    udx_buffer_queue_item item[0];
} udx_queue_info;

typedef struct {
    BufferQueueNoifyCbInfo producerInfo;
    BufferQueueNoifyCbInfo consumerInfo;
} udx_buffer_queue_notify_info;

struct Fifo {
    unsigned int fd;      // fd 转翻译 phy
    unsigned int offset;  // fd转换为phy地址+offset使用
    unsigned int len;     // 包括数据头的长度4 word 的总buffer 大小，字节数。
    unsigned int type;    // 0:放空buffer； 1：放数据buffer
};

// 需要线程安全
class UdxBufferQueue {
public:
    UdxBufferQueue(std::unique_ptr<UdxBuffer> &&dmaBuffer, size_t maxBufferCount);

    bool AddBuffer(std::unique_ptr<UdxBuffer> &&buffer);
    bool MapBufferQueue();

    bool MapAllBuffers();
    int GetBQFd();

    Fifo *GetFifoInfo()
    {
        return fifoInfo;
    }

    bool AttachFilterToBuffers(UdxFilterBase *filter);
    bool SetProducerNotifyCb(const BufferQueueNoifyCbInfo &producerInfo);
    bool SetConsumerNotifyCb(const BufferQueueNoifyCbInfo &consumerInfo);

    bool SetInputHtsTask(std::shared_ptr<hcs_task> &task);
    bool SetOutputHtsTask(std::shared_ptr<hcs_task> &task);

    UdxBufferRef GetBufferFromWorkQueue();
    bool ReturnBufferToBufferPool(const UdxBufferRef &buffer);

    UdxBufferRef GetBufferFromBufferPool();
    bool ReturnBufferToWorkQueue(const UdxBufferRef &buffer);

    size_t GetPoolBuffersCount();
    size_t GetWorkBuffersCount();

private:
    std::unique_ptr<UdxBuffer> dmaBuffer;
    udx_queue_info *dataQueue;
    udx_queue_info *emptyQueue;
    udx_buffer_queue_notify_info *notifyInfo;
    Fifo fifoInfo[2];
    std::vector<std::unique_ptr<UdxBuffer>> bufferVec;
    size_t bufferCount;
    BufferQueueNoifyCbInfo producerInfo;
    BufferQueueNoifyCbInfo consumerInfo;
    std::shared_ptr<hcs_task> inputTask;
    std::shared_ptr<hcs_task> outputTask;
    std::queue<UdxBufferRef> workQueue;
    std::queue<UdxBufferRef> bufferPool;
};

typedef std::unique_ptr<UdxBufferQueue> (*QueueAllocFunc)(size_t bufferCount);
class UdxBufferQueueManager {
public:
    static bool SetUdxBufferQueueAllocator(QueueAllocFunc allocFunc);
    static std::unique_ptr<UdxBufferQueue> AllocUdxBufferQueue(size_t bufferCount);

private:
    static QueueAllocFunc allocFunc;
};

#endif