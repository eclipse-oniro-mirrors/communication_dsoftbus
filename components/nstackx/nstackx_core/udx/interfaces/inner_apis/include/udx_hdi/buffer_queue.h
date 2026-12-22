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
#ifndef __BUFFER_QUEUE_H__
#define __BUFFER_QUEUE_H__
#include "buffer.h"
#include "udx_manager.h"
#include "udx/v1_0/iudx_buffer_queue.h"

#include <vector>
#include <map>
#include <mutex>
#include <memory>

namespace Udx {

typedef struct {
    int32_t bufferId;
    uint32_t bufferLen;
    uint32_t dataLen;
    uint32_t first : 1;
    uint32_t last : 1;
    uint32_t error : 1;
    uint32_t reserved : 29;
    uint8_t custData[8];
} udx_buffer_queue_item;

class UdxBufferRef {
public:
    UdxBufferRef(void *ptr);
    UdxBufferRef(UdxBuffer &buffer, int32_t bufferId, bool copyAddr = true);
    UdxBufferRef(const udx_buffer_queue_item &item, void *addr);
    virtual ~UdxBufferRef();
    size_t GetSize() const;
    bool SetSize(size_t size);
    size_t GetCapacity() const;
    void *Map() const;
    bool IsFirstPackage();
    bool IsLastPackage();
    bool IsErrorPackage();
    void SetFirstPackage(bool flag);
    void SetLastPackage(bool flag);
    void SetErrorPackage(bool flag);
    bool SetCustData(uint8_t *data, size_t len);
    uint64_t GetCustData() const;
    bool operator==(const void *ptr) const;
    const udx_buffer_queue_item &GetItemMem() const;

private:
    udx_buffer_queue_item bufferInfo;
    void *bufferAddr;
};

typedef std::function<void(int32_t eventType, int64_t eventData)> UdxEventCb;

class UdxEventCbImpl : public OHOS::HDI::Udx::V1_0::IUdxEventCallback {
public:
    UdxEventCbImpl(UdxEventCb cb) : callback(cb) {}
    int32_t OnUdxEvent(const OHOS::HDI::Udx::V1_0::UdxEvent& evt) override
    {
        callback(static_cast<uint32_t>(evt.eventType), evt.eventData);
        return HDF_SUCCESS;
    }
private:
    UdxEventCb callback;
};

// 需要线程安全
class UdxBufferQueue {
public:
    UdxBufferQueue(OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBufferQueue>& obj,
         OHOS::HDI::Udx::V1_0::UdxBufferQueue& handle);
    ~UdxBufferQueue();
    /**
     * @brief Add buffer to buffer pool, used by pipeline constructor
     *
     * @param buffer the buffer will be moved to buffer pool
     * @return true success
     * @return false failed
     */
    bool AttachUdxBuffer(std::shared_ptr<UdxBuffer> &buffer);

    bool SetProducerNotifyCb(const UdxEventCb &cb);
    bool SetConsumerNotifyCb(const UdxEventCb &cb);

    bool SendEventToProducer(uint32_t eventType, uint64_t eventData);
    bool SendEventToConsumer(uint32_t eventType, uint64_t eventData);

//     // consumer
    UdxBufferRef GetBufferFromWorkQueue(bool print = false);
    bool ReturnBufferToBufferPool(const UdxBufferRef &buffer, bool print = false);
//     // producer
    UdxBufferRef GetBufferFromBufferPool(bool print = false);
    bool ReturnBufferToWorkQueue(const UdxBufferRef &buffer, bool print = false);

    const OHOS::HDI::Udx::V1_0::UdxBufferQueue& GetQueueHandle();

private:
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBufferQueue> queueObj;
    std::mutex queueMutex;
    std::map<uint32_t, std::shared_ptr<UdxBuffer>> id2Buffer;
    OHOS::HDI::Udx::V1_0::UdxBufferQueue queueHandle;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxEventCallback> producer;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxEventCallback> consumer;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxManager> manager;
};

typedef std::shared_ptr<UdxBufferQueue> (*QueueAllocFunc)(size_t bufferCount);
class UdxBufferQueueManager {
public:
    static bool SetUdxBufferQueueAllocator(QueueAllocFunc allocFunc);
    static std::shared_ptr<UdxBufferQueue> AllocUdxBufferQueue(size_t bufferCount);

private:
    static QueueAllocFunc allocFunc;
};

}
#endif