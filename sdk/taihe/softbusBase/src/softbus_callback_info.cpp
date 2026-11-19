/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2026. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "softbus_callback_info.h"

#include "securec.h"

namespace OHOS {
namespace DistributedSchedule {
BytesDataBuffer::BytesDataBuffer(uint32_t capacity)
{
    if (capacity != 0 && capacity < MAX_BUFFER_SIZE) {
        data_ = new uint8_t[capacity] { 0 };
        capacity_ = capacity;
    }
}

BytesDataBuffer::BytesDataBuffer(const void* data, uint32_t dataLen)
{
    if (data == nullptr || dataLen == 0 || dataLen >= MAX_BUFFER_SIZE) {
        data_ = nullptr;
        capacity_ = 0;
        return;
    }
    data_ = new uint8_t[dataLen] { 0 };
    if (data_ != nullptr) {
        if (memcpy_s(data_, dataLen, data, dataLen) != EOK) {
            delete[] data_;
            data_ = nullptr;
            capacity_ = 0;
            return;
        }
        capacity_ = dataLen;
    }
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

uint8_t* BytesDataBuffer::Data()
{
    return data_;
}
} // namespace DistributedSchedule
} // namespace OHOS