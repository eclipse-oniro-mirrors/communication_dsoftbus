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
#ifndef _NOTIFY_PROXY_IF_H_
#define _NOTIFY_PROXY_IF_H_

#include "notify_info.h"
#include "notify_event.h"
#include "notify_relay.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*on_notify_callback)(notify_event_t *event, void *user_data);
notify_info_t* register_instance(on_notify_callback callback, void *user_data);
void unregister_instance(notify_info_t* instance);

int32_t link_instance(const notify_info_t* this_info, const notify_info_t* other_info);
void unlink_instance(const notify_info_t* this_info, const notify_info_t* other_info);

int32_t notify(const notify_id_t *id, notify_event_t *event);

#ifdef __cplusplus
}
#endif

#endif