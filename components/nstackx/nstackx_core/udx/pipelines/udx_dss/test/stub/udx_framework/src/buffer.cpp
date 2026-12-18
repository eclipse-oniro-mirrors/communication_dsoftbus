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

#include "buffer.h"
#include <cstdio>
#include <cstdlib>
#include <linux/dma-heap.h>
#include <securec.h>
#include "syscall_if.h"
#include <cstring>

#define DMA_BUF_DEV "/dev/dma_heap/udx_heap"

static int g_stubDefaultBufferFd = 100;
std::unique_ptr<UdxBuffer> DftAllocFunc(size_t size, unsigned int flags)
{
    return std::make_unique<UdxBuffer>(g_stubDefaultBufferFd++, size);
}

AllocFunc UdxBufferAllocator::allocFunc = DftAllocFunc;
bool UdxBufferAllocator::SetUdxBufferAllocator(AllocFunc allocFunc)
{
    if (allocFunc == nullptr) {
        return false;
    }
    UdxBufferAllocator::allocFunc = allocFunc;
    return false;
}
std::unique_ptr<UdxBuffer> UdxBufferAllocator::Alloc(size_t size, unsigned int flags)
{
    return allocFunc(size, flags);
}

UdxBufferRef::UdxBufferRef(int fd, size_t size, void *addr) : bufferAddr(addr), needUnmap(false)
{
    if (memset_s(&bufferInfo, sizeof(bufferInfo), 0, sizeof(bufferInfo)) != EOK) {
        printf("memset_s failed\n");
    }
    bufferInfo.bufferFd = fd;
    bufferInfo.bufferLen = size;
}
UdxBufferRef::UdxBufferRef(int fd, size_t size) : bufferAddr(nullptr), needUnmap(true)
{
    if (memset_s(&bufferInfo, sizeof(bufferInfo), 0, sizeof(bufferInfo)) != EOK) {
        printf("memset_s failed\n");
    }
    bufferInfo.bufferFd = fd;
    bufferInfo.bufferLen = size;
}
UdxBufferRef::UdxBufferRef(void *ptr)
{
    bufferAddr = nullptr;
    needUnmap = false;
}
UdxBufferRef::UdxBufferRef(const udx_buffer_queue_item &item)
{
    bufferAddr = nullptr;
    needUnmap = false;
    if (memcpy_s(&bufferInfo, sizeof(bufferInfo), &item, sizeof(bufferInfo)) != EOK) {
        printf("memcpy_s failed\n");
    }
}

UdxBufferRef::~UdxBufferRef()
{
    Unmap();
}
size_t UdxBufferRef::GetSize() const
{
    return bufferInfo.dataLen;
}
bool UdxBufferRef::SetSize(size_t size)
{
    if (size > bufferInfo.bufferLen) {
        printf("size if over capacity\n");
        return false;
    }
    bufferInfo.dataLen = size;
    return true;
}
size_t UdxBufferRef::GetCapacity() const
{
    return bufferInfo.bufferLen;
}
int UdxBufferRef::GetBufferFd() const
{
    return bufferInfo.bufferFd;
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
void *UdxBufferRef::Map()
{
    if (bufferAddr == nullptr) {
        bufferAddr = malloc(bufferInfo.bufferLen);
    }
    return bufferAddr;
}
void UdxBufferRef::Unmap()
{
    if (needUnmap && bufferAddr) {
        free(bufferAddr);
        bufferAddr = nullptr;
    }
}
bool UdxBufferRef::operator==(const void *ptr) const
{
    if (ptr == nullptr) {
        return bufferInfo.bufferFd == 0;
    }
    return false;
}

const udx_buffer_queue_item &UdxBufferRef::GetQueueItem() const
{
    return bufferInfo;
}

UdxBuffer::UdxBuffer(int fd, size_t size) : bufferFd(fd), bufferSize(size), bufferAddr(nullptr)
{}

UdxBuffer::~UdxBuffer()
{
    if (bufferFd > 0) {
        bufferFd = -1;
        Unmap();
        bufferSize = 0;
    }
}
size_t UdxBuffer::GetBufferSize()
{
    return bufferSize;
}
int UdxBuffer::GetBufferFd()
{
    return bufferFd;
}
void *UdxBuffer::Map()
{
    if (bufferAddr == nullptr) {
        bufferAddr = malloc(bufferSize);
    }
    return bufferAddr;
}
void UdxBuffer::Unmap()
{
    if (bufferAddr) {
        free(bufferAddr);
        bufferAddr = nullptr;
    }
}
UdxBufferRef UdxBuffer::GetBufferRef()
{
    return UdxBufferRef(bufferFd, bufferSize, bufferAddr);
}
