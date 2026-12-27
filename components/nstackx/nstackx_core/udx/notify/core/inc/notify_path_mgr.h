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
#ifndef _NOTIFY_PATH_MGR_
#define _NOTIFY_PATH_MGR_

#include "notify_path.h"
#include "notify_relay.h"
#include "plat/os_layer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*path_callback_func)(char *msg, uint32_t len, void *user_data);
typedef struct {
    notify_path_t *(*init)(path_callback_func cb, void *user_data);
    void (*deinit)(notify_path_t *path);
    void (*send_msg)(char *msg, uint32_t len);
    path_type (*get_path_type)();
} notify_path_if;

typedef struct {
    uint32_t path_cnt;
    notify_path_t *path;
} notify_path_info_t;

int32_t init_notify_path_mgr();
int32_t deinit_notify_path_mgr();

int32_t register_notify_path(notify_path_if *npi);
int32_t unregister_notify_path(path_type type);

int32_t register_notify_relay(notify_relay *relay);
notify_relay* get_notify_relay();

notify_path_if* get_notify_path(path_type type);
notify_path_info_t get_notify_path_info(path_type pt);

#define ADD_NOTIFY_PATH(notify_path)                           \
    __attribute__((constructor)) void Add##notify_path##Path() \
    {                                                          \
        register_notify_path(&(notify_path));                   \
    }

#ifdef __cplusplus
}
#endif


#endif