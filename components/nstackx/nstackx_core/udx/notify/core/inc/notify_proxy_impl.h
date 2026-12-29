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
#ifndef _NOTIFY_PROXY_H_
#define _NOTIFY_PROXY_H_

#include "plat/os_layer.h"
#include "notify_proxy_if.h"
#include "notify_path_mgr.h"
#include "notify_relay.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DPA_COMPILE
#define CORE_ID 1
#else
#define CORE_ID 2
#endif

#define MAX_INSTANCE_NUM 256
#define MAX_PATH_NUM MAX_PATH_TYPE

notify_info_t *register_instance(on_notify_callback callback, void *user_data);
void unregister_instance(notify_info_t *instance);
int32_t register_notify_path(notify_path_if *npi);
void proxy_path_callback_func(char *msg, uint32_t len, void *user_data);
int32_t link_instance(const notify_info_t *this_info, const notify_info_t *other_info);
void unlink_instance(const notify_info_t *this_info, const notify_info_t *other_info);
int32_t notify(const notify_id_t *id, notify_event_t *event);

extern int proxy_pid;
path_type notify_path_select(const notify_info_t *this_info, const notify_info_t *other_info);

int32_t link_by_id(const notify_id_t *id1, const notify_id_t *id2, path_type type);
int32_t unlink_by_id(const notify_id_t *instance1, const notify_id_t *instance2);

int init_proxy();
int deinit_proxy();

#ifdef __cplusplus
}
#endif

#endif