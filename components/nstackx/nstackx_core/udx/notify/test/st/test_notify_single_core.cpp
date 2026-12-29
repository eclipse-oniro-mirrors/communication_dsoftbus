/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

#include <cstring>
#include <securec.h>
#include "notify_proxy_cpp.h"
#include "notify_proxy_impl.h"


constexpr int MOCK_CHANNEL_ID = 1234;

static notify_path_t *MockInit(path_callback_func callback, void *user_data)
{
    int extSize = 2;
    notify_path_t* path = (notify_path_t*)malloc(sizeof(notify_path_t) + sizeof(uint8_t) * extSize);
    if (path == NULL) {
        udx_notify_print("dmi path malloc failed\n");
        return nullptr;
    }
    
    path->info_size = sizeof(notify_path_t) + sizeof(uint8_t) * extSize;
    path->type = FUNCTION_CALL;
    path->channel_id = MOCK_CHANNEL_ID;

    uint8_t extension[2] = {0};
    if (memcpy_s(path->extension, sizeof(uint8_t) * extSize, extension, sizeof(extension)) != EOK) {
        free(path);
        return nullptr;
    }
    return path;
}

static void MockDeinit(notify_path_t* path)
{
    free(path);
}

static void MockSendMessage(char *msg, uint32_t len)
{
    udx_notify_print("mock_send_msg called\n");
    udx_notify_print("msg: %s\n", msg);
    udx_notify_print("len: %d\n", len);
    udx_notify_print("mock_send_msg end\n");
}

static path_type MockGetPathType()
{
    return FUNCTION_CALL;
}

int main(int argc, char *argv[])
{
    notify_path_if mock_npi = {
        .init = MockInit,
        .deinit = MockDeinit,
        .send_msg = MockSendMessage,
        .get_path_type = MockGetPathType,
    };

    int32_t ret = register_notify_path(&mock_npi);
    if (ret != 0) {
        udx_notify_print("register_notify_path failed\n");
        return -1;
    }

    std::unique_ptr<NotifyInstance> instance1;
    std::unique_ptr<NotifyInstance> instance2;
    instance1 = NotifyInstance::CreateInstance([](notify_event_t* event) {
        udx_notify_print("event_data is: %s\n", event->event_data);
    });

    instance2 = NotifyInstance::CreateInstance([](notify_event_t* event) {
        udx_notify_print("event_data is: %s\n", event->event_data);
    });

    udx_notify_print("pid: %d, core_id: %d, instance_id: %d\n",
        instance1->GetNotifyInfo()->id.pid,
        instance1->GetNotifyInfo()->id.core_id,
        instance1->GetNotifyInfo()->id.instance_id);
    
    udx_notify_print("pid: %d, core_id: %d, instance_id: %d\n",
        instance2->GetNotifyInfo()->id.pid,
        instance2->GetNotifyInfo()->id.core_id,
        instance2->GetNotifyInfo()->id.instance_id);

    if (!instance1->LinkInfoTo(instance2->GetNotifyInfo())) {
        udx_notify_print("Fail instance1 Link instance2!\n");
        return -1;
    }
    udx_notify_print("Succ instance1 Link instance2!\n");

    if (!instance2->LinkInfoTo(instance1->GetNotifyInfo())) {
        udx_notify_print("Fail instance2 Link instance1!\n");
        return -1;
    }
    udx_notify_print("Succ instance2 Link instance1!\n");

    notify_event_t m_event = {
        .sender_id = instance1->GetNotifyInfo()->id,
        .receiver_id = instance2->GetNotifyInfo()->id,
        .event_type = 100,
        .event_data = "hello ins2",
    };
    if (!instance1->Notify(&m_event)) {
        udx_notify_print("Fail to Notify!\n");
        return -1;
    }
    udx_notify_print("Succ to Notify!\n");
}