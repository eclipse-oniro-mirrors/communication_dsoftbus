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
#include "notify_proxy_cpp.h"
#include "../inc/plat/os_layer.h"
#include <securec.h>
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

int show_udx_notify_stat_info(void);

extern "C" void notify_cpp_callback_wrapper(notify_event_t *event, void *userData)
{
    // Cast user_data to NotifyInstance pointer and invoke callback
    NotifyInstance *instance = static_cast<NotifyInstance *>(userData);
    if (instance == nullptr) {
        UDX_ERR("Invalid user_data pointer.");
        return;
    }
    instance->InvokeCallback(event);
}

std::unique_ptr<NotifyInstance> NotifyInstance::CreateInstance(CallbackType cb)
{
    return std::make_unique<NotifyInstance>(cb);
}

NotifyInstance::NotifyInstance(CallbackType cb) : peerInfo(nullptr), callback(cb)
{
    info = std::shared_ptr<notify_info_t>(
        register_instance(notify_cpp_callback_wrapper, this), [](notify_info_t *p) { unregister_instance(p); });
}

NotifyInstance::~NotifyInstance()
{
    if (info != nullptr) {
        unregister_instance(info.get());
        info = nullptr;
    }
}

bool NotifyInstance::LinkTo(const NotifyInstance &other)
{
    if (this->info == nullptr || other.GetNotifyInfo() == nullptr) {
        UDX_ERR("One of the instances is not registered.");
        return false;
    }
    peerInfo = other.GetNotifyInfo();
    return link_instance(info.get(), peerInfo) == 0;
}

bool NotifyInstance::LinkInfoTo(const notify_info_t *other)
{
    if (!other) {
        UDX_ERR("LinkInfoTo input is null.");
        return false;
    }
    peerInfo = other;
    return link_instance(info.get(), peerInfo) == 0;
}

void NotifyInstance::UnlinkPeer()
{
    if (peerInfo == nullptr) {
        UDX_ERR("No linked peer found.");
        return;
    }
    unlink_instance(info.get(), peerInfo);
    peerInfo = nullptr;
}

bool NotifyInstance::Notify(notify_event_t *event)
{
    if (info == nullptr) {
        UDX_ERR("No linked peer found.");
        return false;
    }
    return notify(&info->id, event) == 0;
}

bool NotifyInstance::Notify(uint32_t type, uint8_t *eventData, uint8_t dataSize)
{
    if (!info || !peerInfo) {
        return false;
    }
    if (dataSize > MAX_EVENT_DATA_SIZE) {
        return false;
    }
    notify_event_t event = {info->id, peerInfo->id, type, {0}};
    if (eventData && memcpy_s(&event.event_data, MAX_EVENT_DATA_SIZE, eventData, dataSize)) {
        return false;
    }
    return notify(&info->id, &event) == 0;
}

const notify_info_t *NotifyInstance::GetNotifyInfo() const
{
    return info.get();
}

void NotifyInstance::InvokeCallback(notify_event_t *event)
{
    callback(event);
}

void NotifyInstance::PrintOmInfo()
{
    show_udx_notify_stat_info();
}

