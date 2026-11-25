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

#ifndef SOFTBUS_BASE_CALLBACK_INFO_H
#define SOFTBUS_BASE_CALLBACK_INFO_H

#include <cstdint>
#include <string>
#include <memory>
#include <utility>

namespace OHOS {
namespace DistributedSchedule {

enum class CallbackEventType : int32_t { ON_BIND = 0, ON_BYTES = 1, ON_CLOSE = 2, DEFAULT = 3 };

class BytesDataBuffer {
public:
    explicit BytesDataBuffer(uint32_t capacity);
    BytesDataBuffer(const void *data, uint32_t dataLen);
    ~BytesDataBuffer();

    BytesDataBuffer(const BytesDataBuffer &) = delete;
    BytesDataBuffer &operator=(const BytesDataBuffer &) = delete;
    BytesDataBuffer(BytesDataBuffer &&) = delete;
    BytesDataBuffer &operator=(BytesDataBuffer &&) = delete;

    uint32_t Size();
    uint8_t *Data();

private:
    uint8_t *data_ = nullptr;
    uint32_t capacity_ = 0;
    static const uint32_t MAX_BUFFER_SIZE = 80 * 1024 * 1024;
};

struct SoftBusSocketInfo {
    std::string name;
    std::string networkId;
    std::string packageName;
    int32_t dataType;
};

struct SoftBusCallbackInfo {
    int32_t sessionId = -1;
    CallbackEventType eventType;
    SoftBusSocketInfo socketInfo;
    std::shared_ptr<BytesDataBuffer> data = nullptr;

    explicit SoftBusCallbackInfo(int32_t sid, CallbackEventType evt) : sessionId(sid), eventType(std::move(evt))
    {}

    SoftBusCallbackInfo(int32_t sid, CallbackEventType evt, std::shared_ptr<BytesDataBuffer> d)
        : sessionId(sid), eventType(std::move(evt)), data(std::move(d))
    {}

    SoftBusCallbackInfo(int32_t sid, CallbackEventType evt, SoftBusSocketInfo info)
        : sessionId(sid), eventType(std::move(evt)), socketInfo(std::move(info))
    {}
};

}  // namespace DistributedSchedule
}  // namespace OHOS

#endif  // SOFTBUS_BASE_CALLBACK_INFO_H