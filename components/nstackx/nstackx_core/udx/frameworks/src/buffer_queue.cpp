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
#include "filter_base.h"
#include <cstring>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <thread>
#include <fstream>
#include <securec.h>
#include "udx_log.h"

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

#define DATA_BUFFER_OFFSET 2048
constexpr uint32_t NOTIFY_FIFO_INDEX = 2;
constexpr uint32_t NOTIFY_FIFO_TYPE = 2;
constexpr uint32_t MIN_DMA_BUFFER_SIZE = 4096;
constexpr uint32_t RETRY_INTERVAL_MS = 10;
UdxBufferQueue::UdxBufferQueue(std::unique_ptr<UdxBuffer> &&dmaBuffer, size_t bufferCount)
    : dataQueue(nullptr), emptyQueue(nullptr), notifyInfo(nullptr), bufferCount(bufferCount)
{
    this->dmaBuffer = std::move(dmaBuffer);

    uint32_t fd = static_cast<uint32_t>(this->dmaBuffer->GetBufferFd());
    fifoInfo[0].fd = fd;
    fifoInfo[0].offset = sizeof(UdxBufferQueueNotifyInfo);
    fifoInfo[0].len = sizeof(udx_queue_info) + sizeof(udx_buffer_queue_item) * bufferCount;
    fifoInfo[0].type = 0;
    fifoInfo[0].idx = 0;

    fifoInfo[1].fd = fd;
    fifoInfo[1].len = fifoInfo[0].len;
    fifoInfo[1].type = 1;
    fifoInfo[1].idx = 0;
    fifoInfo[1].offset = (this->dmaBuffer->GetBufferSize() <= MIN_DMA_BUFFER_SIZE) ?
        fifoInfo[0].offset + DATA_BUFFER_OFFSET : fifoInfo[0].offset + fifoInfo[0].len;

    fifoInfo[NOTIFY_FIFO_INDEX].fd = fd;
    fifoInfo[NOTIFY_FIFO_INDEX].len = sizeof(UdxBufferQueueNotifyInfo);
    fifoInfo[NOTIFY_FIFO_INDEX].type = NOTIFY_FIFO_TYPE;
    fifoInfo[NOTIFY_FIFO_INDEX].offset = 0;
    fifoInfo[NOTIFY_FIFO_INDEX].idx = 0;
    UDX_INFO("[fifo info] notify offset:%u, empty offset:%u, data offset:%u\n",
        fifoInfo[NOTIFY_FIFO_INDEX].offset,
        fifoInfo[0].offset,
        fifoInfo[1].offset);
}

bool UdxBufferQueue::AddBuffer(std::unique_ptr<UdxBuffer> &&buffer)
{
    if (buffer == nullptr || bufferVec.size() > (bufferCount - 1)) {
        return false;
    }
    buffersFd.push_back(buffer->GetBufferFd());
    bufferVec.emplace_back(std::move(buffer));
    return true;
}

bool UdxBufferQueue::MapBufferQueue()
{
    if (dmaBuffer == nullptr) {
        UDX_ERR("dmaBuffer is pointed to nullptr\n");
        return false;
    }
    void *addr = dmaBuffer->Map();
    if (addr == nullptr || addr == reinterpret_cast<void *>(-1)) {
        UDX_ERR("Map bufferqueue memory failed, fd:%d, errno:%s\n", dmaBuffer->GetBufferFd(), strerror(errno));
        return false;
    }
    notifyInfo = (UdxBufferQueueNotifyInfo *)addr;

    if (consumerNotify) {
        if (memcpy_s(
            &notifyInfo->consumer, sizeof(notify_info_t), consumerNotify->GetNotifyInfo(), sizeof(notify_info_t))) {
            return false;
        }
    }

    if (producerNotify) {
        if (memcpy_s(
            &notifyInfo->producer, sizeof(notify_info_t), producerNotify->GetNotifyInfo(), sizeof(notify_info_t))) {
            return false;
        }
    }

    emptyQueue = (udx_queue_info *)(reinterpret_cast<uintptr_t>(addr) + fifoInfo[0].offset);
    emptyQueue->head = 0;
    emptyQueue->tail = 0;
    emptyQueue->capacity = bufferCount;
    dataQueue = (udx_queue_info *)(reinterpret_cast<uintptr_t>(addr) + fifoInfo[1].offset);
    dataQueue->head = 0;
    dataQueue->tail = 0;
    dataQueue->capacity = bufferCount;

    for (size_t i = 0; i < bufferVec.size(); i++) {
        if (!ReturnBufferToBufferPool(UdxBufferRef(*bufferVec[i], i, false))) {
            return false;
        }
    }
    UDX_INFO("[emptyQueue] head:%u, tail:%u, capacity:%u\n", emptyQueue->head, emptyQueue->tail, emptyQueue->capacity);
    UDX_INFO("[dataQueue] head:%u, tail:%u, capacity:%u\n", dataQueue->head, dataQueue->tail, dataQueue->capacity);
    return true;
}

bool UdxBufferQueue::MapAllBuffers()
{
    if (!MapBufferQueue()) {
        return false;
    }

    for (size_t i = 0; i < bufferVec.size(); i++) {
        void *addr = bufferVec[i]->Map();
        if (addr == nullptr || addr == reinterpret_cast<void *>(-1)) {
            UDX_ERR("Map buffer memory failed, fd:%d, errno:%s\n", dmaBuffer->GetBufferFd(), strerror(errno));
            return false;
        }
    }
    return true;
}

bool UdxBufferQueue::MoveAllBuffersToEmptyQueue()
{
    UDX_INFO("Move all buffers to empty queue\n");
    if (dataQueue == nullptr || emptyQueue == nullptr) {
        UDX_INFO("buffer queue is not mapped!\n");
        return true;
    }
    UDX_INFO("dataQueue head:%u, tail:%u, capacity:%u\n", dataQueue->head, dataQueue->tail, dataQueue->capacity);
    UDX_INFO("emptyQueue head:%u, tail:%u, capacity:%u\n", emptyQueue->head, emptyQueue->tail, emptyQueue->capacity);
    while (dataQueue->head != dataQueue->tail) {
        memcpy_s(&emptyQueue->item[emptyQueue->tail],
            sizeof(udx_buffer_queue_item),
            &dataQueue->item[dataQueue->head],
            sizeof(udx_buffer_queue_item));
        UDX_INFO("move buffer to empty queue, bufferId:%d\n", dataQueue->item[dataQueue->head].bufferId);
        dataQueue->head = (dataQueue->head + 1) % dataQueue->capacity;
        emptyQueue->tail = (emptyQueue->tail + 1) % emptyQueue->capacity;
    }
    return true;
}

void UdxBufferQueue::DumpBufferQueue(const std::string &fileName)
{
    std::ofstream file(fileName, std::ios::binary | std::ios::trunc);
    if (file.is_open()) {
        file.write((char *)dmaBuffer->Map(), dmaBuffer->GetBufferSize());
        file.close();
        UDX_INFO("BufferQueue Mem dump to %s\n", fileName.c_str());
    } else {
        UDX_ERR("Open file %s error\n", fileName.c_str());
    }
}

std::pair<int32_t, size_t> UdxBufferQueue::GetQueueBufferInfo()
{
    return std::make_pair(dmaBuffer->GetBufferFd(), dmaBuffer->GetBufferSize());
}

std::vector<int32_t> UdxBufferQueue::GetBuffersFd()
{
    return buffersFd;
}

std::vector<std::pair<int32_t, size_t>> UdxBufferQueue::GetBuffersInfo()
{
    std::vector<std::pair<int32_t, size_t>> res;
    for (const auto &buffer : bufferVec) {
        res.emplace_back(buffer->GetBufferFd(), buffer->GetBufferSize());
    }
    return res;
}

bool UdxBufferQueue::AttachFilterToBuffers(UdxFilterBase *filter)
{
    if (filter == nullptr) {
        UDX_ERR("Attach filter failed, input filter is nullptr\n");
        return false;
    }
    for (const auto &buffer : bufferVec) {
        int32_t fd = buffer->GetBufferFd();
        filter->SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(fd));
    }
    return true;
}

bool UdxBufferQueue::SetProducerInfo(std::shared_ptr<NotifyInstance> notifier)
{
    producerNotify = notifier;
    return true;
}

notify_info_t *UdxBufferQueue::GetProducerInfo()
{
    if (!notifyInfo) {
        UDX_ERR("[%s] BufferQueue buffer is not mapped\n", __FUNCTION__);
        return nullptr;
    }
    return &notifyInfo->producer;
}

bool UdxBufferQueue::SetConsumerInfo(std::shared_ptr<NotifyInstance> notifier)
{
    consumerNotify = notifier;
    return true;
}

notify_info_t *UdxBufferQueue::GetConsumerInfo()
{
    if (!notifyInfo) {
        UDX_ERR("[%s] BufferQueue buffer is not mapped\n", __FUNCTION__);
        return nullptr;
    }
    return &notifyInfo->consumer;
}

bool UdxBufferQueue::SetQueueId(uint32_t id, bool input)
{
    if (dataQueue == nullptr || emptyQueue == nullptr) {
        UDX_ERR("SetQueueId failed, queue is not mapped\n");
        return false;
    }
    if (input) {
        dataQueue->bufferQueueId = id | INPUT_Q_PREFIX;
        fifoInfo[0].idx = id;
        fifoInfo[1].idx = id;
        fifoInfo[NOTIFY_FIFO_INDEX].idx = id;
    } else {
        emptyQueue->bufferQueueId = id | OUTPUT_Q_PREFIX;
        fifoInfo[0].idx = id;
        fifoInfo[1].idx = id;
        fifoInfo[NOTIFY_FIFO_INDEX].idx = id;
    }
    return true;
}

uint32_t UdxBufferQueue::GetQueueId(bool input) const
{
    if (dataQueue == nullptr || emptyQueue == nullptr) {
        UDX_ERR("GetQueueId failed, queue is not mapped\n");
        return false;
    }
    return input ? dataQueue->bufferQueueId : emptyQueue->bufferQueueId;
}

UdxBufferRef UdxBufferQueue::GetBufferFromWorkQueue(bool print)
{
    // operat input hts task
    if (dataQueue == nullptr) {
        UDX_ERR("cannot acquire buffer from work queue, bufferqueue is not mapped\n");
        return nullptr;
    }
    if (GetWorkBuffersCount() == 0) {
        return nullptr;
    }
    if (dataQueue->head >= bufferCount) {
        UDX_ERR("dataQueue head is over capacity, %u\n", dataQueue->head);
        return nullptr;
    }
    udx_buffer_queue_item &item = (dataQueue->item)[dataQueue->head];
    if (item.bufferId < 0 || item.bufferId >= (int32_t)(bufferVec.size())) {
        UDX_ERR("buffer id is invalid, %d\n", item.bufferId);
        return nullptr;
    }
    UdxBufferRef ref(item, bufferVec[item.bufferId]->Map());
    dataQueue->head = (dataQueue->head + 1) % bufferCount;
    if (print) {
        UDX_INFO("[dataQueue get] bufferId:%d, head:%u, tail:%u, capacity:%u\n",
            item.bufferId,
            dataQueue->head,
            dataQueue->tail,
            dataQueue->capacity);
    }
    return ref;
}

bool UdxBufferQueue::ReturnBufferToWorkQueue(const UdxBufferRef &buffer, bool print)
{
    // operat output hts task
    if (dataQueue == nullptr) {
        UDX_ERR("cannot add buffer to work pool, bufferqueue is not mapped\n");
        return false;
    }
    while (GetWorkBuffersCount() == bufferCount - 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_INTERVAL_MS));
    }
    if (dataQueue->tail >= bufferCount) {
        UDX_ERR("dataQueue tail is over capacity, %u\n", dataQueue->tail);
        return false;
    }
    udx_buffer_queue_item *item_addr = &(dataQueue->item)[dataQueue->tail];
    const udx_buffer_queue_item &item = buffer.GetItemMem();
    errno_t ret = memcpy_s(item_addr, sizeof(udx_buffer_queue_item), &item, sizeof(udx_buffer_queue_item));
    if (ret != EOK) {
        UDX_ERR("memcpy_s failed, ret:%d\n", ret);
        return false;
    }
    dataQueue->tail = (dataQueue->tail + 1) % bufferCount;
    if (producerNotify) {
        notify_event_t event = {notifyInfo->producer.id, notifyInfo->consumer.id, BUFFER_UPDATE, {0}};
        producerNotify->Notify(&event);
        if (item.last) {
            producerNotify->PrintOmInfo();
        }
    }
    if (print) {
        UDX_INFO("[dataQueue return] bufferId:%d, head:%u, tail:%u, capacity:%u, dataLen:%zu, cust: %lx\n",
            item.bufferId,
            dataQueue->head,
            dataQueue->tail,
            dataQueue->capacity,
            buffer.GetSize(),
            *(uint64_t *)(item.custData));
    }
    return true;
}

UdxBufferRef UdxBufferQueue::GetBufferFromBufferPool(bool print)
{
    // operate output hts task
    if (emptyQueue == nullptr) {
        UDX_ERR("cannot acquire buffer from buffer pool, bufferqueue is not mapped\n");
        return nullptr;
    }
    if (GetPoolBuffersCount() == 0) {
        return nullptr;
    }
    if (emptyQueue->head >= bufferCount) {
        UDX_ERR("emptyQueue head is over capacity, %u\n", emptyQueue->head);
        DumpBufferQueue("/data/BufferQueue.bin");
        return nullptr;
    }
    udx_buffer_queue_item &item = (emptyQueue->item)[emptyQueue->head];
    if (item.bufferId < 0 || item.bufferId >= (int32_t)(bufferVec.size())) {
        UDX_ERR("buffer id is invalid, %d\n", item.bufferId);
        return nullptr;
    }
    item.bufferLen = bufferVec[item.bufferId]->GetBufferSize();
    UdxBufferRef ref(item, bufferVec[item.bufferId]->Map());
    emptyQueue->head = (emptyQueue->head + 1) % bufferCount;
    if (print) {
        UDX_INFO("[emptyQueue get] bufferId:%d, head:%u, tail:%u, capacity:%u\n",
            item.bufferId,
            emptyQueue->head,
            emptyQueue->tail,
            emptyQueue->capacity);
    }
    return ref;
}

bool UdxBufferQueue::ReturnBufferToBufferPool(const UdxBufferRef &buffer, bool print)
{
    // operate input hts task
    if (emptyQueue == nullptr) {
        UDX_ERR("cannot add buffer to buffer pool, bufferqueue is not mapped\n");
        return false;
    }
    while (GetPoolBuffersCount() == bufferCount - 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_INTERVAL_MS));
    }
    if (emptyQueue->tail >= bufferCount) {
        UDX_ERR("emptyQueue tail is over capacity, %u\n", emptyQueue->tail);
        DumpBufferQueue("/data/BufferQueue.bin");
        return false;
    }

    udx_buffer_queue_item *item_addr = &(emptyQueue->item)[emptyQueue->tail];
    udx_buffer_queue_item &item = const_cast<udx_buffer_queue_item &>(buffer.GetItemMem());
    item.first = 0;
    item.last = 0;
    item.error = 0;
    errno_t ret = memcpy_s(item_addr, sizeof(udx_buffer_queue_item), &item, sizeof(udx_buffer_queue_item));
    if (ret != EOK) {
        UDX_ERR("memcpy_s failed, ret:%d\n", ret);
        return false;
    }
    emptyQueue->tail = (emptyQueue->tail + 1) % bufferCount;

    if (consumerNotify) {
        notify_event_t event = {notifyInfo->consumer.id, notifyInfo->producer.id, BUFFER_UPDATE, {0}};
        consumerNotify->Notify(&event);
    }

    if (print) {
        UDX_INFO("[emptyQueue return] bufferId:%d, head:%u, tail:%u, capacity:%u, dataLen:%zu\n",
            item.bufferId,
            emptyQueue->head,
            emptyQueue->tail,
            emptyQueue->capacity,
            buffer.GetSize());
    }
    return true;
}

size_t UdxBufferQueue::GetPoolBuffersCount()
{
    if (emptyQueue == nullptr) {
        return 0;
    }
    if (emptyQueue->tail >= emptyQueue->head) {
        return emptyQueue->tail - emptyQueue->head;
    } else {
        return emptyQueue->capacity - emptyQueue->head + emptyQueue->tail;
    }
}

size_t UdxBufferQueue::GetWorkBuffersCount()
{
    if (dataQueue == nullptr) {
        return 0;
    }
    if (dataQueue->tail >= dataQueue->head) {
        return dataQueue->tail - dataQueue->head;
    } else {
        return dataQueue->capacity - dataQueue->head + dataQueue->tail;
    }
}

std::unique_ptr<UdxBufferQueue> DftUdxBufferQueueAllocFunc(size_t bufferCount)
{
    size_t bufferSize = sizeof(UdxBufferQueueNotifyInfo) + sizeof(udx_queue_info) * 2 +
                        sizeof(udx_buffer_queue_item) * (bufferCount + 1) * 2;
    bufferSize = bufferSize > MIN_DMA_BUFFER_SIZE ? bufferSize : MIN_DMA_BUFFER_SIZE;
    std::unique_ptr<UdxBuffer> dmaBuffer = UdxBufferAllocator::Alloc(bufferSize, DMA_HEAP_VALID_HEAP_FLAGS);
    if (dmaBuffer == nullptr) {
        UDX_ERR("Alloc buffer failed, size:%zu, errno:%s\n", bufferSize, strerror(errno));
        return nullptr;
    }
    return std::make_unique<UdxBufferQueue>(std::move(dmaBuffer), bufferCount + 1);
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

std::unique_ptr<UdxBufferQueue> UdxBufferQueueManager::AllocUdxBufferQueue(size_t bufferCount)
{
    return allocFunc(bufferCount);
}