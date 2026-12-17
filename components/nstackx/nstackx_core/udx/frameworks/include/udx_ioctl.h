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
#ifndef UDX_IOCTL_H
#define UDX_IOCTL_H

struct udx_ioctl_base {
    unsigned int type;
    unsigned int size;
};

struct udx_dev_ioctl_add_service {
    struct udx_ioctl_base base;
    char name[32];
};

struct udx_dev_ioctl_add_param {
    struct udx_ioctl_base base;
    char service_name[32];
    char param_name[32];
    unsigned long long value;
};

struct udx_service_ioctl_arg {
    struct udx_ioctl_base base;
    char name[32];
};

struct udx_service_alloc_channel {
    struct udx_ioctl_base base;
    char name[32];
};

enum udx_ioctl_type {
    UDX_DEV_IOCTL = 1,
    UDX_SERVICE_IOCTL,
};

#define UDX_CHANNEL_ALLOC 1
#define UDX_IOCTL_ADD_SERVICE 2
#define UDX_IOCTL_ADD_PARAMS 3

#endif