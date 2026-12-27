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
#ifndef _NOTIFY_EVENT_H_
#define _NOTIFY_EVENT_H_

#include "notify_types.h"
#include "notify_info.h"

#define MAX_EVENT_DATA_SIZE 12

enum udx_event_type {
    BUFFER_UPDATE,
};

#pragma pack(push, 1)
typedef struct {
    notify_id_t sender_id;
    notify_id_t receiver_id;
    uint32_t event_type;
    uint8_t event_data[MAX_EVENT_DATA_SIZE];
} notify_event_t;
#pragma pack(pop)

void print_notify_event(const char* desp, notify_event_t *data);

#endif