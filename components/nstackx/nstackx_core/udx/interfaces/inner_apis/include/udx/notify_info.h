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
#ifndef _NOTIFY_INFO_H_
#define _NOTIFY_INFO_H_
#include "notify_path.h"

typedef enum {
    INVALID_CORE = 0,
    APP_CORE,
    DPA,
    TSP,
    V_CODEC,
    MAX_CORE_TYPE
} core_t;

#pragma pack(1)
typedef struct {
    int32_t pid;
    uint32_t core_id : 8;
    uint32_t instance_id : 24;
} notify_id_t;
#pragma pack()

typedef struct {
    notify_id_t id;
    uint64_t path_cnt;
    notify_path_t path[MAX_PATH_TYPE];
} notify_info_t;

#endif