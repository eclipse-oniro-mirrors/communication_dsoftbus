/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef LINKLESS_MSG_LOG_H
#define LINKLESS_MSG_LOG_H

#include "nstackx_log.h"

namespace TongTu {
namespace LinklessMsg {

#define LINKLESS_MSG_LOG_TAG "LINKLESSMSG"

int32_t LinklessSetLogLevel(uint32_t logLevel);
uint32_t LinklessGetLogLevel(void);

#define LINKLESS_MSG_LOGD(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_DEBUG, LinklessGetLogLevel(), format, ##__VA_ARGS__)
#define LINKLESS_MSG_LOGI(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_INFO, LinklessGetLogLevel(), format, ##__VA_ARGS__)
#define LINKLESS_MSG_LOGW(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_WARNING, LinklessGetLogLevel(), format, ##__VA_ARGS__)
#define LINKLESS_MSG_LOGE(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_ERROR, LinklessGetLogLevel(), format, ##__VA_ARGS__)
#define LINKLESS_MSG_LOGF(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_FATAL, LinklessGetLogLevel(), format, ##__VA_ARGS__)

#define LMLOGD(fmt, ...) LINKLESS_MSG_LOGD(LINKLESS_MSG_LOG_TAG, fmt, ##__VA_ARGS__)
#define LMLOGI(fmt, ...) LINKLESS_MSG_LOGI(LINKLESS_MSG_LOG_TAG, fmt, ##__VA_ARGS__)
#define LMLOGW(fmt, ...) LINKLESS_MSG_LOGW(LINKLESS_MSG_LOG_TAG, fmt, ##__VA_ARGS__)
#define LMLOGE(fmt, ...) LINKLESS_MSG_LOGE(LINKLESS_MSG_LOG_TAG, fmt, ##__VA_ARGS__)
#define LMLOGF(fmt, ...) LINKLESS_MSG_LOGF(LINKLESS_MSG_LOG_TAG, fmt, ##__VA_ARGS__)

} // end namespace LinklessMsg
} // end namespace TongTu

#endif