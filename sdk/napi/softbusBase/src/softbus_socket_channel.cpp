/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "softbus_socket_channel.h"

#include <new>

#include "securec.h"

namespace OHOS {
namespace Softbus {

BytesDataBuffer::BytesDataBuffer(uint32_t capacity)
{
    if (capacity != 0 && capacity < maxBufferSize) {
        uint8_t *buffer = new (std::nothrow) uint8_t[capacity]{0};
        if (buffer == nullptr) {
            return;
        }
        data_ = buffer;
        capacity_ = capacity;
    }
}

BytesDataBuffer::BytesDataBuffer(const void *data, uint32_t dataLen)
{
    if (data == nullptr || dataLen == 0 || dataLen >= maxBufferSize) {
        return;
    }
    /* No value-initialisation: memcpy_s below overwrites the whole buffer anyway. */
    uint8_t *buffer = new (std::nothrow) uint8_t[dataLen];
    if (buffer == nullptr) {
        return;
    }
    if (memcpy_s(buffer, dataLen, data, dataLen) != EOK) {
        delete[] buffer;
        return;
    }
    data_ = buffer;
    capacity_ = dataLen;
}

BytesDataBuffer::~BytesDataBuffer()
{
    if (data_ != nullptr) {
        delete[] data_;
        data_ = nullptr;
    }
}

uint32_t BytesDataBuffer::Size()
{
    return capacity_;
}

uint8_t *BytesDataBuffer::Data()
{
    return data_;
}

} // namespace Softbus
} // namespace OHOS
