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
#include "notify_path_mgr.h"
#include "plat/os_layer.h"
#include <securec.h>
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

typedef struct {
    notify_path_if *notify_pathes[MAX_PATH_TYPE];  // 所有注册到proxy的物理适配器实例
    notify_path_t path_infos[MAX_PATH_TYPE];      // 当前所有可用的物理通路信息
    uint32_t valid_path_num;
    notify_relay *relay;
    udx_notify_rwlock_t lock;
} notify_path_mgr_t;
static notify_path_mgr_t g_notify_path_mgr;
void proxy_path_callback_func(char *msg, uint32_t len, void *user_data);

int32_t init_notify_path_mgr()
{
    udx_notify_rwlock_init(&g_notify_path_mgr.lock);
    return 0;
}

int32_t deinit_notify_path_mgr()
{
    udx_notify_rwlock_deinit(&g_notify_path_mgr.lock);
    return 0;
}

int32_t register_notify_relay(notify_relay *relay)
{
    if (relay == NULL) {
        UDX_ERR("[%s] relay is NULL", __FUNCTION__);
        return -1;
    }
    udx_notify_wrlock(&g_notify_path_mgr.lock);
    g_notify_path_mgr.relay = relay;
    udx_notify_wrunlock(&g_notify_path_mgr.lock);
    return 0;
}
notify_relay* get_notify_relay()
{
    udx_notify_rdlock(&g_notify_path_mgr.lock);
    notify_relay *relay = g_notify_path_mgr.relay;
    udx_notify_rdunlock(&g_notify_path_mgr.lock);
    return relay;
}

notify_path_if* get_notify_path(path_type type)
{
    if (type >= MAX_PATH_TYPE) {
        UDX_ERR("notify path is invalid:%d", (int)type);
        return NULL;
    }
    udx_notify_rdlock(&g_notify_path_mgr.lock);
    notify_path_if *path = g_notify_path_mgr.notify_pathes[type];
    udx_notify_rdunlock(&g_notify_path_mgr.lock);
    return path;
}

int32_t register_notify_path(notify_path_if *npi)
{
    if (npi == NULL) {
        return -1;
    }
    UDX_INFO("[register_notify_path] notify_path_if exist");
    path_type pt = npi->get_path_type();
    if (pt >= MAX_PATH_TYPE) {
        return -1;
    }
    UDX_INFO("[register_notify_path] path_type = %u", pt);

    udx_notify_wrlock(&g_notify_path_mgr.lock);
    if (g_notify_path_mgr.notify_pathes[pt] != NULL) {
        udx_notify_wrunlock(&g_notify_path_mgr.lock);
        UDX_INFO("[register_notify_path] g_notify_path_mgr.notify_pathes[pt] != NULL");
        return -1;
    }
    g_notify_path_mgr.notify_pathes[pt] = npi;

    notify_path_t *np = NULL;
    np = npi->init(proxy_path_callback_func, (void *)&g_notify_path_mgr);
    if (np == NULL) {
        UDX_ERR("Failed to initialize notify path");
        g_notify_path_mgr.notify_pathes[pt] = NULL;
        udx_notify_wrunlock(&g_notify_path_mgr.lock);
        return -1;
    }
    UDX_INFO("[register_notify_path] init succ");
    if (memcpy_s(&g_notify_path_mgr.path_infos[pt], sizeof(notify_path_t), np, sizeof(notify_path_t))) {
        UDX_ERR("[%s] copy path info failed", __FUNCTION__);
        return -1;
    }
    if (g_notify_path_mgr.valid_path_num >= MAX_PATH_TYPE) {
        UDX_ERR("[%s] path num is greater than MAX_PATH_TYPE", __FUNCTION__);
        return -1;
    }
    g_notify_path_mgr.valid_path_num++;
    
    udx_notify_wrunlock(&g_notify_path_mgr.lock);
    return 0;
}

notify_path_info_t get_notify_path_info(path_type pt)
{
    if (pt > MAX_PATH_TYPE) {
        UDX_ERR("[%s] failed: invalid path type %u", __FUNCTION__, pt);
        return (notify_path_info_t){0, NULL};
    }
    udx_notify_rdlock(&g_notify_path_mgr.lock);
    notify_path_info_t info;
    if (pt == MAX_PATH_TYPE) {
        info.path_cnt = MAX_PATH_TYPE;
        info.path = &g_notify_path_mgr.path_infos[0];
    } else {
        info.path = &g_notify_path_mgr.path_infos[pt];
        info.path_cnt = 1;
    }
    udx_notify_rdunlock(&g_notify_path_mgr.lock);
    return info;
}