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
#ifndef _NOTIFY_PROXY_CPP_H_
#define _NOTIFY_PROXY_CPP_H_

#include "notify_proxy_if.h"
#include <functional>
#include <memory>

#ifdef __cplusplus
extern "C" {
#endif

// Forward declaration of C callback wrapper
void notify_cpp_callback_wrapper(notify_event_t *event, void *user_data);

#ifdef __cplusplus
}
#endif

// Forward declaration of NotifyInstance class
using CallbackType = std::function<void(notify_event_t*)>;
class NotifyInstance {
public:
    NotifyInstance(CallbackType cb);
    ~NotifyInstance();
    static std::unique_ptr<NotifyInstance> CreateInstance(CallbackType cb);
    bool LinkTo(const NotifyInstance& other);
    bool LinkInfoTo(const notify_info_t* other);
    void UnlinkPeer();
    bool Notify(notify_event_t* event);
    bool Notify(uint32_t type, uint8_t *eventData = nullptr, uint8_t dataSize = 0);
    const notify_info_t* GetNotifyInfo() const;
    void InvokeCallback(notify_event_t* event);
    void PrintOmInfo();
private:
    // 删除拷贝构造函数和赋值运算符
    NotifyInstance(const NotifyInstance&) = delete;
    NotifyInstance& operator=(const NotifyInstance&) = delete;

    NotifyInstance(NotifyInstance&&) = default;
    NotifyInstance& operator=(NotifyInstance&&) = default;

    std::shared_ptr<notify_info_t> info;
    const notify_info_t *peerInfo;
    CallbackType callback;
};

#endif // _NOTIFY_PROXY_CPP_H_