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
#ifndef __INSTANCE_MGR_H__
#define __INSTANCE_MGR_H__

#include "notify_proxy_if.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    on_notify_callback recv_cb;  // 如果为空，说明当前实例未注册，取消注册时需要清除
    void *user_data;
    notify_id_t id;      // 如果为空，说明当前实例没有做link
    uint32_t recv_cnt;
    uint32_t send_cnt;
} instance_info;

int init_instance_mgr();
int deinit_instance_mgr();
int add_instance(const notify_id_t *id, on_notify_callback callback, void *user_data);
int del_instance(const notify_id_t *id);
instance_info* get_instance(const notify_id_t *id);
int get_instance_cnt();

// 只有本进程注册的实例需要分配
#define INVALID_INSTANCE_ID (-1)
int alloc_instance_id();
int free_instance_id(int instance_id);

#ifdef __cplusplus
}
#endif

#endif