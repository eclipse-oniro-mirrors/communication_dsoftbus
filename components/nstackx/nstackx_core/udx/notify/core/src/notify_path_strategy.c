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
#include "../inc/notify_proxy_impl.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

path_type cross_core_path_sel(const notify_info_t *this_info, const notify_info_t *other_info)
{
    path_type path_map[MAX_CORE_TYPE + 1][MAX_CORE_TYPE + 1] = {
        //  none,           app,            dpa,            tsp,            vcodec,         max
        {INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH},  // INVALID_PATH
        {INVALID_PATH, INVALID_PATH, DMI, INVALID_PATH, INVALID_PATH, INVALID_PATH},           // APP_CORE
        {INVALID_PATH, DMI, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH},           // DPA
        {INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH},  // TSP
        {INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH},  // V_CODEC
        {INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH, INVALID_PATH},  // MAX_CORE_TYPE
    };
    const notify_id_t *self_id = &this_info->id;
    const notify_id_t *peer_id = &other_info->id;
    if (self_id->core_id >= MAX_CORE_TYPE || peer_id->core_id >= MAX_CORE_TYPE) {
        UDX_ERR("this_info id or other_info core_id is invalid!");
        return INVALID_PATH;
    }
    return path_map[self_id->core_id][peer_id->core_id];
}

path_type cross_proc_path_sel(const notify_info_t *this_info, const notify_info_t *other_info)
{
    UDX_INFO("cross_proc_path_sel not implemented!");
    return INVALID_PATH;
}

path_type notify_path_select(const notify_info_t *this_info, const notify_info_t *other_info)
{
    if (this_info == NULL || other_info == NULL) {
        UDX_ERR("this_info or other_info is NULL!");
        return INVALID_PATH;
    }
    const notify_id_t *peer_id = &other_info->id;
    if (peer_id->core_id != CORE_ID) {
        return cross_core_path_sel(this_info, other_info);
    }

    if (peer_id->pid != proxy_pid) {
        return cross_proc_path_sel(this_info, other_info);
    }

    return FUNCTION_CALL;
}
