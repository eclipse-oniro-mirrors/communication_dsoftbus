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
#include <vector>
#include "buffer.h"
#include <memory>
#include "notify_proxy_cpp.h"

class UdxFilterBase;

#define BQ_STRING_MAX_LEN (32)
#define BQ_INVALID_HTS_ID (-1)
#define BQ_INVALID_SERVICE_PID (-1)
#define BQ_INVALID_NOTIFY_CB nullptr

#define INPUT_Q_PREFIX 0x00000000
#define OUTPUT_Q_PREFIX 0x80000000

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

typedef struct {
    uint32_t head;
    uint32_t tail;
    uint32_t capacity;
    uint32_t bufferQueueId;
    udx_buffer_queue_item item[0];
} udx_queue_info;

typedef struct {
    uint32_t readOfst;
    uint32_t writeOfst;
    uint32_t capacity;
    uint32_t reserved;
} MsgQueue;

// 8字节对齐
struct MsgHeader {
    unsigned int type;
    unsigned int len; /* len为数据长度，对于字符串包括\0 */
    char data[0];
};

typedef struct {
    notify_info_t producer;
    notify_info_t consumer;
} UdxBufferQueueNotifyInfo;

#pragma pack(push, 1)
struct Fifo {
    unsigned int fd;      // fd 转翻译 phy
    unsigned int offset;  // fd转换为phy地址+offset使用
    unsigned int len;     // 包括数据头的长度4 word 的总buffer 大小，字节数。
    unsigned int type;    // 0:放空buffer; 1:放数据buffer; 2:放notify信息
    unsigned int idx;     // 第几个输出bufferqueue
};
#pragma pack(pop)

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

// 需要线程安全
class UdxBufferQueue {
public:
    UdxBufferQueue(std::unique_ptr<UdxBuffer> &&dmaBuffer, size_t maxBufferCount);
    // pipeline buffer
    /**
     * @brief Add buffer to buffer pool, used by pipeline constructor
     *
     * @param buffer the buffer will be moved to buffer pool
     * @return true success
     * @return false failed
     */
    bool AddBuffer(std::unique_ptr<UdxBuffer> &&buffer);

    bool MapBufferQueue();
    /**
     * @brief Map all buffers in buffer pool, should be called after filter attached
     *
     * @return true success
     * @return false failed
     */
    bool MapAllBuffers();

    bool MoveAllBuffersToEmptyQueue();
    
    std::pair<int32_t, size_t> GetQueueBufferInfo();

    std::vector<int32_t> GetBuffersFd();

    std::vector<std::pair<int32_t, size_t>> GetBuffersInfo();

    Fifo *GetFifoInfo()
    {
        return fifoInfo;
    }

    // to filter
    /**
     * @brief Attach filter to all buffers in buffer pool, should be called by filterbase
     *
     * @param filter
     * @return true success
     * @return false failed
     */
    bool AttachFilterToBuffers(UdxFilterBase *filter);
    bool SetProducerInfo(std::shared_ptr<NotifyInstance> notifier);
    notify_info_t *GetProducerInfo();

    bool SetConsumerInfo(std::shared_ptr<NotifyInstance>notifier);
    notify_info_t *GetConsumerInfo();

    // call after MapBufferQueue
    bool SetQueueId(uint32_t id, bool input);
    uint32_t GetQueueId(bool input) const;

    // consumer
    UdxBufferRef GetBufferFromWorkQueue(bool print = false);
    bool ReturnBufferToBufferPool(const UdxBufferRef &buffer, bool print = false);
    // producer
    UdxBufferRef GetBufferFromBufferPool(bool print = false);
    bool ReturnBufferToWorkQueue(const UdxBufferRef &buffer, bool print = false);
    // size
    size_t GetPoolBuffersCount();
    size_t GetWorkBuffersCount();

private:
    void DumpBufferQueue(const std::string &fileName);

private:
    std::unique_ptr<UdxBuffer> dmaBuffer;
    udx_queue_info *dataQueue;
    udx_queue_info *emptyQueue;
    UdxBufferQueueNotifyInfo *notifyInfo;
    Fifo fifoInfo[3];
    std::vector<std::unique_ptr<UdxBuffer>> bufferVec;
    std::vector<int32_t> buffersFd;
    size_t bufferCount;
    std::shared_ptr<NotifyInstance> consumerNotify;
    std::shared_ptr<NotifyInstance> producerNotify;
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