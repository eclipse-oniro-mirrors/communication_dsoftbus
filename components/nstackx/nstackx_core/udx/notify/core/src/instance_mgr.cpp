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
#include <cstdint>
#include <map>
#include <memory>
#include "instance_mgr.h"
#include "plat/os_layer.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

typedef struct {
    int32_t nxtInstanceId;
    std::map<uint64_t, std::unique_ptr<instance_info>> instances;
    udx_notify_rwlock_t rwlock;
} FilterInstanceMgrT;

typedef union {
    notify_id_t id;
    uint64_t u64Id;
} NotifyIdUnion;

FilterInstanceMgrT g_instanceMgr;

int alloc_instance_id()
{
    // todo:重复id利用的问题
    udx_notify_wrlock(&g_instanceMgr.rwlock);
    int ret = g_instanceMgr.nxtInstanceId;
    if (g_instanceMgr.nxtInstanceId >= INT32_MAX) {
        g_instanceMgr.nxtInstanceId = 0;
    } else {
        ++g_instanceMgr.nxtInstanceId;
    }
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return ret;
}

int free_instance_id(int instanceId)
{
    return 0;
}

int init_instance_mgr()
{
    udx_notify_rwlock_init(&g_instanceMgr.rwlock);
    g_instanceMgr.nxtInstanceId = 0;
    return 0;
}

int deinit_instance_mgr()
{
    udx_notify_wrlock(&g_instanceMgr.rwlock);
    g_instanceMgr.instances.clear();
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return 0;
}

int add_instance(const notify_id_t *id, on_notify_callback callback, void *userData)
{
    std::unique_ptr<instance_info> instance = NULL;
    int ret = 0;

    udx_notify_wrlock(&g_instanceMgr.rwlock);

    NotifyIdUnion uNotify;
    uNotify.id = *id;
    if (g_instanceMgr.instances.find(uNotify.u64Id) != g_instanceMgr.instances.end()) {
        ret = -1;
        UDX_ERR("[%s] instance is already registered", __FUNCTION__);
        goto unlock_and_exit;
    }
    instance = std::make_unique<instance_info>();

    instance->recv_cb = callback;
    instance->user_data = userData;
    instance->id = *id;
    instance->recv_cnt = 0;
    instance->send_cnt = 0;

    g_instanceMgr.instances[uNotify.u64Id] = std::move(instance);

unlock_and_exit:
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return ret;
}

int del_instance(const notify_id_t *id)
{
    int ret = 0;

    NotifyIdUnion uNotify;
    uNotify.id = *id;

    udx_notify_wrlock(&g_instanceMgr.rwlock);
    if (g_instanceMgr.instances.find(uNotify.u64Id) == g_instanceMgr.instances.end()) {
        ret = -1;
        UDX_ERR("[%s] instance is not registered", __FUNCTION__);
        goto unlock_and_exit;
    }
    g_instanceMgr.instances.erase(g_instanceMgr.instances.find(uNotify.u64Id));

unlock_and_exit:
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return ret;
}

instance_info *get_instance(const notify_id_t *id)
{
    instance_info *instance = NULL;
    udx_notify_rdlock(&g_instanceMgr.rwlock);

    NotifyIdUnion uNotify;
    uNotify.id = *id;

    if (g_instanceMgr.instances.find(uNotify.u64Id) == g_instanceMgr.instances.end()) {
        UDX_ERR("[%s] instance is not registered", __FUNCTION__);
        goto unlock_and_exit;
    }

    instance = g_instanceMgr.instances[uNotify.u64Id].get();
unlock_and_exit:
    udx_notify_rdunlock(&g_instanceMgr.rwlock);
    return instance;
}

int get_instance_cnt()
{
    int ret = 0;
    udx_notify_rdlock(&g_instanceMgr.rwlock);
    ret = static_cast<int>(g_instanceMgr.instances.size());
    udx_notify_rdunlock(&g_instanceMgr.rwlock);
    return ret;
}

int clear_udx_notify_stat_info(void)
{
    UDX_INFO("clear udx notify stat info");
    udx_notify_wrlock(&g_instanceMgr.rwlock);
    for (auto &instance : g_instanceMgr.instances) {
        instance.second->send_cnt = 0;
        instance.second->recv_cnt = 0;
    }
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return 0;
}

int show_udx_notify_stat_info(void)
{
    UDX_INFO("show udx notify stat info");
    udx_notify_wrlock(&g_instanceMgr.rwlock);
    NotifyIdUnion uNotify;
    for (auto &instance : g_instanceMgr.instances) {
        uNotify.u64Id = instance.first;
        UDX_INFO("id:(%u, %d, %u), send:%u, recv:%u",
            uNotify.id.core_id,
            uNotify.id.pid,
            uNotify.id.instance_id,
            instance.second->send_cnt,
            instance.second->recv_cnt);
    }
    udx_notify_wrunlock(&g_instanceMgr.rwlock);
    return 0;
}