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

#ifndef UDX_BUFFER_H
#define UDX_BUFFER_H

#include <memory>
#include <cstdint>
#include "udx_ioctl.h"

typedef struct {
    int bufferFd;
    unsigned int bufferLen;
    unsigned int dataLen;
    unsigned int first : 1;
    unsigned int last : 1;
    unsigned int error : 1;
    unsigned int reserved : 29;
} udx_buffer_queue_item;

class UdxBufferRef {
public:
    UdxBufferRef(void *ptr);
    UdxBufferRef(int fd, size_t size);
    UdxBufferRef(int fd, size_t size, void *addr);
    UdxBufferRef(const udx_buffer_queue_item &item);
    virtual ~UdxBufferRef();
    size_t GetSize() const;
    bool SetSize(size_t size);
    size_t GetCapacity() const;
    int GetBufferFd() const;
    virtual void *Map();
    bool IsFirstPackage();
    bool IsLastPackage();
    bool IsErrorPackage();
    void SetFirstPackage(bool flag);
    void SetLastPackage(bool flag);
    void SetErrorPackage(bool flag);
    bool operator==(const void *ptr) const;
    const udx_buffer_queue_item &GetQueueItem() const;

protected:
    virtual void Unmap();

private:
    udx_buffer_queue_item bufferInfo;
    void *bufferAddr;
    bool needUnmap;
};

class UdxBuffer {
public:
    UdxBuffer(int fd, size_t size);
    virtual ~UdxBuffer();
    size_t GetBufferSize();
    int GetBufferFd();
    virtual void *Map();
    virtual UdxBufferRef GetBufferRef();
    virtual void Unmap();

private:
    int bufferFd;
    size_t bufferSize;
    void *bufferAddr;
};

typedef std::unique_ptr<UdxBuffer> (*AllocFunc)(size_t size, unsigned int flags);
class UdxBufferAllocator {
public:
    static bool SetUdxBufferAllocator(AllocFunc allocFunc);
    static std::unique_ptr<UdxBuffer> Alloc(size_t size, unsigned int flags);

private:
    static AllocFunc allocFunc;
};

#endif