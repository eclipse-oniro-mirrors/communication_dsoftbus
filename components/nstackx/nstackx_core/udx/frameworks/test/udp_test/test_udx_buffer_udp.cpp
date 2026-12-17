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
#include <cstring>
#include <cerrno>
#include <linux/dma-heap.h>

#define TEST_BUFFER_SIZE 1024
char g_testStr[] = "Hello world!";
int main()
{
    std::unique_ptr<UdxBuffer> buffer = UdxBufferAllocator::Alloc(TEST_BUFFER_SIZE, DMA_HEAP_VALID_HEAP_FLAGS);
    if (buffer == nullptr) {
        printf("Buffer alloc failed!\n");
        return -1;
    }
    printf("buffer fd:%d\n", buffer->GetBufferFd());
    size_t bufferSize = buffer->GetBufferSize();
    if (bufferSize != TEST_BUFFER_SIZE) {
        printf("Assert buffer failed, bufferSize:%zu\n", bufferSize);
        return -1;
    }
    void *addr = buffer->Map();
    if (addr == nullptr) {
        printf("map error, errno:%d\n", errno);
    }
    if (memcpy_s(addr, TEST_BUFFER_SIZE, g_testStr, sizeof(g_testStr)) != EOK) {
        printf("memcpy_s failed\n");
    }
    buffer->Unmap();
    void *addr1 = buffer->Map();
    if (addr1 == nullptr) {
        printf("map error, errno:%d\n", errno);
    }
    if (std::memcmp(addr1, g_testStr, sizeof(g_testStr)) != 0) {
        printf("Assert Map&Unmap failed, buffer:%s\n", reinterpret_cast<char *>(addr1));
        return -1;
    }
    printf("test success!\n");
    return 0;
}