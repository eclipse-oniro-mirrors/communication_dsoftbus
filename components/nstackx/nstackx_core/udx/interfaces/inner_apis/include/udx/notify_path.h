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
#ifndef _NOTIFY_PATH_H_
#define _NOTIFY_PATH_H_

#include "notify_types.h"

typedef enum {
    INVALID_PATH = 0,
    FUNCTION_CALL = 1,
    BINDER = 2,
    SOCKET = 3,
    DMI = 4,
    IPC = 5,
    IPC_MSG = 6,
    HTS = 7,
    MAX_PATH_TYPE,
} path_type;

#pragma pack(push, 1)
#define MAX_EXTENSION_SIZE (23) // 32 - 4 - 4  -1
typedef struct {
    uint32_t info_size;
    uint32_t channel_id;
    path_type type;
    uint8_t extension[MAX_EXTENSION_SIZE];
} notify_path_t;
#pragma pack(pop)

#endif