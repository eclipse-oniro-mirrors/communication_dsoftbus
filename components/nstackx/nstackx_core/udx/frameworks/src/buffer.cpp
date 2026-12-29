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

/*
 */

#include "buffer.h"
#include "udx_log.h"
#include "udx_ioctl.h"

#ifndef LINUX_BUILD

#include <linux/dma-heap.h>
#include "syscall_if.h"
#include <cstring>
#define DMA_BUF_DEV "/dev/dma_heap/udx_heap"
std::unique_ptr<UdxBuffer> DftAllocFunc(size_t size, uint32_t flags)
{
    static int32_t devFd = -1;
    if (devFd == -1) {
        devFd = GetSyscall().Open(DMA_BUF_DEV, O_RDWR);
    }
    if (devFd < 0) {
        UDX_ERR("Open %s failed, errno:%s\n", DMA_BUF_DEV, strerror(errno));
        return nullptr;
    }
    struct dma_heap_allocation_data data = {
        .len = size,
        .fd = 0,
        .fd_flags = O_RDWR | O_CLOEXEC,
        .heap_flags = flags,
    };

    int32_t ret = GetSyscall().Ioctl(devFd, DMA_HEAP_IOCTL_ALLOC, &data);
    if (ret < 0) {
        UDX_ERR("Alloc buffer failed, size:%zu, errno:%s\n", size, strerror(errno));
        return nullptr;
    }
    UDX_ERR("UdxBuffer alloc fd: %d\n", data.fd);
    return std::make_unique<UdxBuffer>(data.fd, size);
}

AllocFunc UdxBufferAllocator::allocFunc = DftAllocFunc;
bool UdxBufferAllocator::SetUdxBufferAllocator(AllocFunc allocF)
{
    if (allocF == nullptr) {
        return false;
    }
    UdxBufferAllocator::allocFunc = allocF;
    return false;
}
std::unique_ptr<UdxBuffer> UdxBufferAllocator::Alloc(size_t size, uint32_t flags)
{
    return allocFunc(size, flags);
}

UdxBuffer::UdxBuffer(int32_t fd, size_t size) : bufferFd(fd), bufferSize(size), bufferAddr(nullptr)
{}

UdxBuffer::~UdxBuffer()
{
    if (bufferFd > 0) {
        Unmap();
        GetSyscall().Close(bufferFd);
        UDX_ERR("~UdxBuffer close fd: %d\n", bufferFd);
        bufferFd = -1;
        bufferSize = 0;
    }
}
size_t UdxBuffer::GetBufferSize()
{
    return bufferSize;
}
int32_t UdxBuffer::GetBufferFd()
{
    return bufferFd;
}
void *UdxBuffer::Map()
{
    if (bufferAddr == nullptr) {
        bufferAddr = GetSyscall().Mmap(bufferSize, PROT_READ | PROT_WRITE, MAP_SHARED, bufferFd, 0);
        if (!bufferAddr) {
            UDX_ERR("Map buffer failed, fd:%d, size:%zu, errno:%s\n", bufferFd, bufferSize, strerror(errno));
        }
    }
    return bufferAddr;
}
void UdxBuffer::Unmap()
{
    if (bufferAddr) {
        UDX_INFO("unmap %d\n", bufferFd);
        GetSyscall().Munmap(bufferAddr, bufferSize);
        bufferAddr = nullptr;
    }
}

#else
#include <stdio.h>
#include <stdlib.h>
static int stubDefaultBufferFD = 100;
std::unique_ptr<UdxBuffer> DftAllocFunc(size_t size, unsigned int flags)
{
    return std::make_unique<UdxBuffer>(stubDefaultBufferFD++, size);
}

AllocFunc UdxBufferAllocator::allocFunc = DftAllocFunc;
bool UdxBufferAllocator::SetUdxBufferAllocator(AllocFunc allocF)
{
    if (allocF == nullptr) {
        return false;
    }
    UdxBufferAllocator::allocFunc = allocF;
    return false;
}
std::unique_ptr<UdxBuffer> UdxBufferAllocator::Alloc(size_t size, uint32_t flags)
{
    return allocFunc(size, flags);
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
        bufferAddr = calloc(bufferSize, 1);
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

#endif
