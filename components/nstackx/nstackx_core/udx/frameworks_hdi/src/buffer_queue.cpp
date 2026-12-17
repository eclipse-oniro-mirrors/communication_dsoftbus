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
#include "udx_manager.h"
#include "udx_log.h"
#include <securec.h>

namespace Udx {

constexpr uint32_t BUFFER_STATUS_ERROR_SHIFT = 2;

UdxBufferRef::UdxBufferRef(UdxBuffer &buffer, int32_t bufferId, bool copyAddr)
{
    errno_t ret = memset_s(&bufferInfo, sizeof(bufferInfo), 0, sizeof(bufferInfo));
    if (ret != EOK) {
        UDX_ERR("memset_s failed, ret:%d\n", ret);
    }
    bufferInfo.bufferId = bufferId;
    bufferInfo.bufferLen = buffer.GetBufferSize();
    bufferInfo.dataLen = 0;
    bufferInfo.first = 0;
    bufferInfo.last = 0;
    bufferInfo.error = 0;
    bufferAddr = copyAddr ? buffer.Map() : nullptr;
}
UdxBufferRef::UdxBufferRef(void *ptr)
{
    bufferAddr = ptr;
    errno_t ret = memset_s(&bufferInfo, sizeof(bufferInfo), 0, sizeof(bufferInfo));
    if (ret != EOK) {
        UDX_ERR("memset_s failed, ret:%d\n", ret);
    }
}
UdxBufferRef::UdxBufferRef(const udx_buffer_queue_item &item, void *addr)
{
    bufferAddr = addr;
    if (item.dataLen > item.bufferLen) {
        UDX_ERR("[Buffer]dataLen > bufferLen, dataLen:%u, bufferLen:%u\n", item.dataLen, item.bufferLen);
    }
    errno_t ret = memcpy_s(&bufferInfo, sizeof(bufferInfo), &item, sizeof(udx_buffer_queue_item));
    if (ret != EOK) {
        UDX_ERR("memcpy_s failed, ret:%d\n", ret);
    }
}

UdxBufferRef::~UdxBufferRef()
{}
size_t UdxBufferRef::GetSize() const
{
    return bufferInfo.dataLen;
}
bool UdxBufferRef::SetSize(size_t size)
{
    if (size > bufferInfo.bufferLen) {
        UDX_ERR("size if over capacity\n");
        return false;
    }
    bufferInfo.dataLen = size;
    return true;
}
size_t UdxBufferRef::GetCapacity() const
{
    return bufferInfo.bufferLen;
}
void *UdxBufferRef::Map() const
{
    return bufferAddr;
}
bool UdxBufferRef::IsFirstPackage()
{
    return bufferInfo.first == 1;
}
bool UdxBufferRef::IsLastPackage()
{
    return bufferInfo.last == 1;
}
bool UdxBufferRef::IsErrorPackage()
{
    return bufferInfo.error == 1;
}
void UdxBufferRef::SetFirstPackage(bool flag)
{
    bufferInfo.first = flag ? 1 : 0;
}
void UdxBufferRef::SetLastPackage(bool flag)
{
    bufferInfo.last = flag ? 1 : 0;
}
void UdxBufferRef::SetErrorPackage(bool flag)
{
    bufferInfo.error = flag ? 1 : 0;
}
bool UdxBufferRef::SetCustData(uint8_t *data, size_t len)
{
    if (data == nullptr) {
        UDX_ERR("data is nullptr\n");
        return false;
    }
    if (len > sizeof(bufferInfo.custData) || len == 0) {
        UDX_ERR("data len is illegal, %zu\n", len);
        return false;
    }
    return memcpy_s(bufferInfo.custData, sizeof(bufferInfo.custData), data, len) == EOK;
}

uint64_t UdxBufferRef::GetCustData() const
{
    return *(uint64_t *)bufferInfo.custData;
}

bool UdxBufferRef::operator==(const void *ptr) const
{
    return bufferAddr == ptr;
}

const udx_buffer_queue_item &UdxBufferRef::GetItemMem() const
{
    return bufferInfo;
}

UdxBufferQueue::UdxBufferQueue(OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBufferQueue>& obj,
                               OHOS::HDI::Udx::V1_0::UdxBufferQueue& handle)
    : queueObj(obj), queueHandle(handle)
{
    manager = GetManager();
}

UdxBufferQueue::~UdxBufferQueue()
{
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return;
    }
    int ret = manager->FreeUdxBufferQueue(queueHandle);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("Alloc udx bufferqueue failed, ret:%d\n", ret);
    }

    queueObj = nullptr;
    queueHandle.queueSize = 0;
    std::lock_guard<std::mutex> lock(queueMutex);
    id2Buffer.clear();
}

bool UdxBufferQueue::AttachUdxBuffer(std::shared_ptr<UdxBuffer> &buffer)
{
    if (buffer == nullptr) {
        return false;
    }
    int ret = queueObj->AttachUdxBuffer(buffer->GetBufferHandle());
    if (ret != HDF_SUCCESS) {
        UDX_ERR("Attach buffer failed\n");
        return false;
    }
    uint32_t id = buffer->GetBufferHandle().bufferId;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        id2Buffer[id] = buffer;
    }
    return true;
}

bool UdxBufferQueue::SetProducerNotifyCb(const UdxEventCb &cb)
{
    producer = OHOS::sptr<UdxEventCbImpl>::MakeSptr(cb);
    if (!producer) {
        UDX_ERR("producer callback make failed\n");
        return false;
    }
    int ret = queueObj->SetProducerCallback(producer);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("set producer callback failed, ret=%d\n", ret);
        return false;
    }
    return true;
}

bool UdxBufferQueue::SetConsumerNotifyCb(const UdxEventCb &cb)
{
    consumer = OHOS::sptr<UdxEventCbImpl>::MakeSptr(cb);
    if (!consumer) {
        UDX_ERR("consumer callback make failed\n");
        return false;
    }
    int ret = queueObj->SetConsumerCallback(consumer);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("set consumer callback failed, ret=%d\n", ret);
        return false;
    }
    return true;
}

bool UdxBufferQueue::SendEventToProducer(uint32_t eventType, uint64_t eventData)
{
    OHOS::HDI::Udx::V1_0::UdxEvent event = {static_cast<OHOS::HDI::Udx::V1_0::UdxEventType>(eventType), eventData};
    int ret = queueObj->SendEventToProducer(event);
    return ret == HDF_SUCCESS ? true : false;
}

bool UdxBufferQueue::SendEventToConsumer(uint32_t eventType, uint64_t eventData)
{
    OHOS::HDI::Udx::V1_0::UdxEvent event = {static_cast<OHOS::HDI::Udx::V1_0::UdxEventType>(eventType), eventData};
    int ret = queueObj->SendEventToConsumer(event);
    return ret == HDF_SUCCESS ? true : false;
}

#define GET_BIT(val, i) (((val) >> (i)) & 0x01)
UdxBufferRef UdxBufferQueue::GetBufferFromWorkQueue(bool print)
{
    OHOS::HDI::Udx::V1_0::UdxBufferFrame frame;
    int ret = queueObj->AcquireUdxBuffer(frame);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("consumer acquire buffer failed\n");
        return nullptr;
    }
    udx_buffer_queue_item item = {
        .bufferId = frame.bufferId,
        .bufferLen = frame.bufferLen,
        .first = GET_BIT(frame.status, 0),
        .last = GET_BIT(frame.status, 1),
        .error = GET_BIT(frame.status, 2)
    };
    memcpy_s(&item.custData, sizeof(item.custData), &frame.dataExt, sizeof(frame.dataExt));
    
    std::shared_ptr<UdxBuffer> buf;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        auto it = id2Buffer.find(frame.bufferId);
        if (it == id2Buffer.end()) {
            UDX_ERR("buffer %d is not attach to this bufferqueue\n", frame.bufferId);
            return nullptr;
        }
        buf = it->second;
    }
    UdxBufferRef ref(item, buf->Map());
    if (print) {
        UDX_INFO("[dataQueue get] bufferId:%d\n", item.bufferId);
    }
    return ref;
}

bool UdxBufferQueue::ReturnBufferToWorkQueue(const UdxBufferRef &buffer, bool print)
{
    OHOS::HDI::Udx::V1_0::UdxBufferFrame frame;
    const udx_buffer_queue_item &item = buffer.GetItemMem();
    frame.bufferId = item.bufferId;
    frame.bufferLen = item.bufferLen;
    memcpy_s(&frame.dataExt, sizeof(frame.dataExt), &item.custData, sizeof(item.custData));
    frame.status |= item.first << 0;
    frame.status |= item.last << 1;
    frame.status |= item.error << BUFFER_STATUS_ERROR_SHIFT;

    std::shared_ptr<UdxBuffer> buf;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        auto it = id2Buffer.find(frame.bufferId);
        if (it == id2Buffer.end()) {
            UDX_ERR("buffer %d is not attach to this bufferqueue\n", frame.bufferId);
            return false;
        }
        buf = it->second;
    }
    buf->UnMap();

    int ret = queueObj->QueueUdxBuffer(frame);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("producer queue buffer failed\n");
        return false;
    }
    if (print) {
        UDX_INFO("[dataQueue return] bufferId:%d\n", item.bufferId);
    }
    return true;
}

UdxBufferRef UdxBufferQueue::GetBufferFromBufferPool(bool print)
{
    OHOS::HDI::Udx::V1_0::UdxBufferFrame frame;
    int ret = queueObj->DequeueUdxBuffer(frame);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("producer dequeue buffer failed\n");
        return nullptr;
    }
    udx_buffer_queue_item item = {
        .bufferId = frame.bufferId
    };
    std::shared_ptr<UdxBuffer> buf;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        auto it = id2Buffer.find(frame.bufferId);
        if (it == id2Buffer.end()) {
            UDX_ERR("buffer %d is not attach to this bufferqueue\n", frame.bufferId);
            return nullptr;
        }
        buf = it->second;
    }
    UdxBufferRef ref(item, buf->Map());
    if (print) {
        UDX_INFO("[dataQueue get] bufferId:%d\n", item.bufferId);
    }
    return ref;
}

bool UdxBufferQueue::ReturnBufferToBufferPool(const UdxBufferRef &buffer, bool print)
{
    OHOS::HDI::Udx::V1_0::UdxBufferFrame frame;
    const udx_buffer_queue_item &item = buffer.GetItemMem();
    frame.bufferId = item.bufferId;

    std::shared_ptr<UdxBuffer> buf;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        auto it = id2Buffer.find(frame.bufferId);
        if (it == id2Buffer.end()) {
            UDX_ERR("buffer %d is not attach to this bufferqueue\n", frame.bufferId);
            return false;
        }
        buf = it->second;
    }
    buf->UnMap();

    int ret = queueObj->ReleaseUdxBuffer(frame);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("consumer release buffer failed\n");
        return false;
    }
    if (print) {
        UDX_INFO("[dataQueue return] bufferId:%d\n", item.bufferId);
    }
    return true;
}

const OHOS::HDI::Udx::V1_0::UdxBufferQueue& UdxBufferQueue::GetQueueHandle()
{
    return queueHandle;
}

std::shared_ptr<UdxBufferQueue> DftUdxBufferQueueAllocFunc(size_t bufferCount)
{
    auto manager = GetManager();
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return nullptr;
    }
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBufferQueue> bufferQueueObj;
    OHOS::HDI::Udx::V1_0::UdxBufferQueue bufferQueueHandle;
    int ret = manager->AllocUdxBufferQueue(bufferCount, bufferQueueObj, bufferQueueHandle);
    if (ret != HDF_SUCCESS || bufferQueueObj == nullptr) {
        UDX_ERR("Alloc udx bufferqueue failed, ret:%d\n", ret);
        return nullptr;
    }
    return std::make_shared<UdxBufferQueue>(bufferQueueObj, bufferQueueHandle);
}

QueueAllocFunc UdxBufferQueueManager::allocFunc = DftUdxBufferQueueAllocFunc;
bool UdxBufferQueueManager::SetUdxBufferQueueAllocator(QueueAllocFunc allocF)
{
    if (allocF == nullptr) {
        return false;
    }
    UdxBufferQueueManager::allocFunc = allocF;
    return true;
}

std::shared_ptr<UdxBufferQueue> UdxBufferQueueManager::AllocUdxBufferQueue(size_t bufferCount)
{
    return allocFunc(bufferCount);
}

}