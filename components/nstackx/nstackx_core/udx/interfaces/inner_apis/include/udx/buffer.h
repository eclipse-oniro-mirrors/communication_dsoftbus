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
#ifndef __BUFFER_H__
#define __BUFFER_H__

#include <memory>
#include <cstdint>

class UdxBuffer {
public:
    UdxBuffer(int32_t fd, size_t size);
    virtual ~UdxBuffer();
    size_t GetBufferSize();
    int32_t GetBufferFd();
    virtual void *Map();
    virtual void Unmap();

private:
    int32_t bufferFd;
    size_t bufferSize;
    void *bufferAddr;
};

typedef std::unique_ptr<UdxBuffer> (*AllocFunc)(size_t size, uint32_t flags);
class UdxBufferAllocator {
public:
    static bool SetUdxBufferAllocator(AllocFunc allocFunc);
    static std::unique_ptr<UdxBuffer> Alloc(size_t size, uint32_t flags);

private:
    static AllocFunc allocFunc;
};

#endif