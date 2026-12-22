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
#include "../inc/notify_proxy_impl.h"
#include "instance_mgr.h"
#include "notify_path_mgr.h"
#include <securec.h>
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

int proxy_pid = 0;

int init_proxy()
{
    init_notify_path_mgr();
    init_instance_mgr();
    return 0;
}

int deinit_proxy()
{
    deinit_instance_mgr();
    deinit_notify_path_mgr();
    return 0;
}

void proxy_path_callback_func(char *msg, uint32_t len, void *user_data);

int is_notify_id_eq(const notify_id_t *id1, const notify_id_t *id2)
{
    if (!id1 || !id2) {
        return 0;
    }
    return id1->instance_id == id2->instance_id && id1->pid == id2->pid && id1->core_id == id2->core_id;
}

notify_info_t *register_instance(on_notify_callback callback, void *user_data)
{
    if (callback == NULL) {
        UDX_ERR("create_instance failed: invalid callback");
        return NULL;
    }

    notify_info_t *result = (notify_info_t *)malloc(sizeof(notify_info_t));
    if (result == NULL) {
        UDX_ERR("create_instance failed: failed to allocate memory");
        return NULL;
    }

    // alloc instance id
    proxy_pid = getpid();

    result->id = (notify_id_t){proxy_pid, CORE_ID, alloc_instance_id()};

    notify_path_info_t path_info = get_notify_path_info(MAX_PATH_TYPE);
    if (path_info.path == NULL) {
        UDX_ERR("create_instance failed: failed to get notify path");
        goto err;
    }

    result->path_cnt = path_info.path_cnt;
    if (memcpy_s(result->path,
            sizeof(notify_path_t) * MAX_PATH_TYPE,
            path_info.path,
            sizeof(notify_path_t) * path_info.path_cnt)) {
        goto err;
    }

    // register instance to instance manager
    int ret = add_instance(&result->id, callback, user_data);

    if (ret != 0) {
        UDX_ERR("create_instance failed: failed to add instance to instance manager, ret=%d", ret);
        goto err;
    }

    // register relay
    const notify_relay *relay = get_notify_relay();
    if (relay) {
        ret = relay->register_instance(&result->id);
        UDX_INFO("register_instance relay result->id:(%u, %d, %u)",
            result->id.core_id,
            result->id.pid,
            result->id.instance_id);
    }

    UDX_INFO(
        "register_instance success: id (%u, %d, %u)", result->id.core_id, result->id.pid, result->id.instance_id);
    return result;
err:
    free(result);
    return NULL;
}

void unregister_instance(notify_info_t *instance)
{
    if (instance == NULL) {
        UDX_ERR("unregister_instance failed: invalid instance");
        return;
    }

    uint32_t instance_id = instance->id.instance_id;
    if (instance_id >= MAX_INSTANCE_NUM) {
        UDX_ERR("unregister_instance failed: invalid instance id %u", instance_id);
        return;
    }

    int ret = del_instance(&instance->id);
    if (ret != 0) {
        UDX_ERR("unregister_instance failed: failed to remove instance from instance manager, ret=%d", ret);
        return;
    }

    // register relay
    notify_relay *relay = get_notify_relay();
    if (relay) {
        relay->unregister_instance(&instance->id);
    }

    UDX_INFO("unregister_instance success: id (%u, %d, %u)",
        instance->id.core_id,
        instance->id.pid,
        instance->id.instance_id);
    free(instance);
    instance = NULL;
    return;
}

void proxy_path_callback_func(char *msg, uint32_t len, void *user_data)
{
    if (msg == NULL || user_data == NULL) {
        UDX_ERR("[%s] failed: invalid parameter", __FUNCTION__);
        return;
    }

    if (len < sizeof(notify_event_t)) {
        UDX_ERR("[%s] failed: message length %u is less than notify_event_t size", __FUNCTION__, len);
        return;
    }

    notify_event_t *event = (notify_event_t *)msg;

    notify(&event->sender_id, event);
}

void on_notify_to_path_if(notify_event_t *event, void *user_data)
{
    notify_path_if *np = (notify_path_if *)user_data;
    np->send_msg((char *)event, sizeof(*event));
}

void on_notify_to_relay_if(notify_event_t *event, void *user_data)
{
    if (!user_data) {
        UDX_ERR("[%s] on_notify_to_relay_if user_data is null", __FUNCTION__);
        return;
    }
    notify_relay *relay = (notify_relay *)user_data;
    relay->notify(event);
}

int32_t link_by_id(const notify_id_t *id1, const notify_id_t *id2, path_type type)
{
    int ret = 0;
    // 检查是否是同一实例（不能链接到自己）
    if (id1->instance_id == id2->instance_id && id1->core_id == id2->core_id && id1->pid == id2->pid) {
        UDX_ERR("link failed: cannot link to self");
        return -1;
    }

    instance_info *instance = get_instance(id1);
    instance_info *peer_ins = get_instance(id2);
    if (instance == NULL) {
        UDX_ERR("link failed: instance is not registered, core:%u, pid:%d, ins_id:%u",
            id1->core_id,
            id1->pid,
            id1->instance_id);
        return -1;
    }
    if (type == FUNCTION_CALL && (!peer_ins || !peer_ins->recv_cb)) {
        UDX_ERR("link failed: peer instance is not registered, core:%u, pid:%d, ins_id:%u",
            id2->core_id,
            id2->pid,
            id2->instance_id);
        return -1;
    }

    if (peer_ins && peer_ins->recv_cb) {
        goto bind_info;
    }

    const notify_path_if *path = get_notify_path(type);
    if (path) {
        ret = add_instance(id2, on_notify_to_path_if, (void *)path);
    } else {
        ret = add_instance(id2, on_notify_to_relay_if, get_notify_relay());
    }

bind_info:
    return ret;
}

int32_t link_instance(const notify_info_t *this_info, const notify_info_t *other_info)
{
    // 1. 检查this_info是否是当前核，不是则返回失败
    if (this_info == NULL || other_info == NULL) {
        UDX_ERR("link failed: invalid parameter");
        return -1;
    }

    // 2. 检查this_info中的实例是否注册
    const instance_info *instance = get_instance(&this_info->id);
    if (instance == NULL) {
        UDX_ERR("link failed: instance is not registered, core:%u, pid:%d, ins_id:%u",
            this_info->id.core_id,
            this_info->id.pid,
            this_info->id.instance_id);
        return -1;
    }

    // 跨核 or 跨进程
    path_type path = notify_path_select(this_info, other_info);

    notify_relay *relay = get_notify_relay();
    if (relay) {
        link_req_t req = {this_info->id, other_info->id, path};
        relay->link_instance(&req);
    }

    const notify_id_t *thisId = &this_info->id;
    const notify_id_t *otherId = &other_info->id;
    UDX_INFO("(%u, %d, %u) link (%u, %d, %u), path_type:%d",
        thisId->core_id,
        thisId->pid,
        thisId->instance_id,
        otherId->core_id,
        otherId->pid,
        otherId->instance_id,
        (int32_t)path);
    return link_by_id(&this_info->id, &other_info->id, path);
}

int32_t unlink_by_id(const notify_id_t *instance1, const notify_id_t *instance2)
{
    const instance_info *instance = get_instance(instance1);

    if (instance == NULL) {
        return -1;
    }
    return 0;
}

void unlink_instance(const notify_info_t *this_info, const notify_info_t *other_info)
{
    if (this_info == NULL || other_info == NULL) {
        UDX_ERR("link failed: invalid parameter");
        return;
    }

    const notify_id_t *thisId = &this_info->id;
    const notify_id_t *otherId = &other_info->id;
    UDX_INFO("(%u, %d, %u) unlink (%u, %d, %u)",
        thisId->core_id,
        thisId->pid,
        thisId->instance_id,
        otherId->core_id,
        otherId->pid,
        otherId->instance_id);

    unlink_by_id(&this_info->id, &other_info->id);

    notify_relay *relay = get_notify_relay();
    if (relay) {
        unlink_req_t req = {this_info->id, other_info->id};
        relay->unlink_instance(&req);
    }
}

int32_t notify(const notify_id_t *id, notify_event_t *event)
{
    if (event == NULL) {
        UDX_ERR("notify failed: invalid parameter");
        return -1;
    }

    instance_info *receiver = NULL;
    instance_info *sender = NULL;
    receiver = get_instance(&event->receiver_id);
    sender = get_instance(&event->sender_id);

    if (!sender || !receiver) {
        UDX_ERR("notify failed: sender or receiver not registered");
        return -1;
    }

    if (receiver->recv_cb == NULL) {
        UDX_ERR("receiver(%u, %d, %u) callback is not registered",
            receiver->id.core_id,
            receiver->id.pid,
            receiver->id.instance_id);
        return -1;
    }

    // UDX_INFO("[notify] send_msg: sender_id(%d, %d, %d), receiver_id(%d, %d, %d), event_data(%s),
    // event_size(%d)",
    //     sender->id.core_id, sender->id.pid, sender->id.instance_id,
    //     receiver->id.core_id, receiver->id.pid, receiver->id.instance_id,
    //     event->event_data, (int)(sizeof(*event)));

    sender->send_cnt++;
    receiver->recv_cnt++;
    receiver->recv_cb(event, receiver->user_data);
    return 0;
}

void print_notify_event(const char *desp, notify_event_t *data)
{
    UDX_INFO("[%s] Sender ID(%u, %d, %u)",
        __FUNCTION__,
        data->sender_id.core_id,
        data->sender_id.pid,
        data->sender_id.instance_id);
    UDX_INFO("[%s] Receiver ID(%u, %d, %u)",
        __FUNCTION__,
        data->receiver_id.core_id,
        data->receiver_id.pid,
        data->receiver_id.instance_id);
    UDX_INFO("[%s] Event Type: %u, Event Size: %d", __FUNCTION__, data->event_type, (int)(sizeof(*data)));
    UDX_INFO("Event Data: ");
    for (size_t i = 0; i < MAX_EVENT_DATA_SIZE; ++i) {
        UDX_INFO("%02X ", data->event_data[i]);
    }
    UDX_INFO("");
}
