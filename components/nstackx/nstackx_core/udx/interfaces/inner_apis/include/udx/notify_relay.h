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
#ifndef _NOTIFY_RELAY_H_
#define _NOTIFY_RELAY_H_

#include "notify_info.h"
#include "notify_event.h"
#include "notify_path.h"

#ifdef __cplusplus
extern "C" {
#endif

// 与proxy的接口
#pragma pack(1)
typedef struct {
    int idx;
    notify_path_t path;
} notify_path_req;
#pragma pack()

#pragma pack(1)
typedef struct {
    notify_id_t id1;
    notify_id_t id2;
    path_type type;
} link_req_t;
#pragma pack()

#pragma pack(1)
typedef struct {
    notify_id_t id1;
    notify_id_t id2;
} unlink_req_t;
#pragma pack()

typedef struct {
    int32_t (*get_path_arr)(notify_path_req *req);
    int32_t (*register_instance)(notify_id_t *instance_id);
    int32_t (*unregister_instance)(notify_id_t *instance_id);

    int32_t (*link_instance)(link_req_t *link_req);
    int32_t (*unlink_instance)(unlink_req_t *unlink_req);

    int32_t (*notify)(notify_event_t *event);
} notify_relay;

// 与relay之间的接口
enum relay_cmd {
    INVALID_CMD = 0,
    GET_PATH_ARR,
    REGISTER_INSTANCE,
    UNREGISTER_INSTANCE,
    LINK_INSTANCE,
    UNLINK_INSTANCE,
    NOTIFY_EVENT,
    MAX_RELAY_CMD,
};

#pragma pack(1)
typedef struct {
    int32_t return_code;
    unsigned int buf_len;
    unsigned int data_len;
    char data_buf[0];
} relay_resp_msg;
#pragma pack()

#define RELAY_MSG_RESP 0
#define RELAY_MSG_REQ 1

#pragma pack(1)
#define MAX_REQ_MSG_BUF_LEN 32
typedef struct {
    int cmd;
    unsigned int data_len;
    char data_buf[MAX_REQ_MSG_BUF_LEN];
} relay_req_msg;
#pragma pack()

#pragma pack(1)
typedef struct {
    relay_req_msg req;
    relay_resp_msg resp;
} relay_trans;
#pragma pack()

#ifdef __cplusplus
}
#endif

#endif