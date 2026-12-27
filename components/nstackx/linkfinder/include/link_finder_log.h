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

#ifndef LINK_FINDER_LOG_H
#define LINK_FINDER_LOG_H

#include "nstackx_log.h"
#ifdef __cplusplus
extern "C" {
#endif

#define LFINDER_LOG_TAG "LFINDER"

// linkfinder log print macro
#define LFINNDER_LOGE(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_ERROR, LFinderGetLogLevel(), format, ##__VA_ARGS__)
#define LFINNDER_LOGW(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_WARNING, LFinderGetLogLevel(), format, ##__VA_ARGS__)
#define LFINNDER_LOGI(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_INFO, LFinderGetLogLevel(), format, ##__VA_ARGS__)
#define LFINNDER_LOGD(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_DEBUG, LFinderGetLogLevel(), format, ##__VA_ARGS__)
#define LFINNDER_LOGF(moduleName, format, ...) \
    NSTACKX_LOG_COMMON(moduleName, NSTACKX_LOG_LEVEL_FATAL, LFinderGetLogLevel(), format, ##__VA_ARGS__)

#define LFLOGD(fmt, ...) LFINNDER_LOGD(LFINDER_LOG_TAG, fmt, ##__VA_ARGS__)
#define LFLOGI(fmt, ...) LFINNDER_LOGI(LFINDER_LOG_TAG, fmt, ##__VA_ARGS__)
#define LFLOGW(fmt, ...) LFINNDER_LOGW(LFINDER_LOG_TAG, fmt, ##__VA_ARGS__)
#define LFLOGE(fmt, ...) LFINNDER_LOGE(LFINDER_LOG_TAG, fmt, ##__VA_ARGS__)
#define LFLOGF(fmt, ...) LFINNDER_LOGF(LFINDER_LOG_TAG, fmt, ##__VA_ARGS__)

uint32_t LFinderGetLogLevel(void);
void LFinderInnerSetLogLevel(uint32_t logLevel);

#ifdef __cplusplus
}
#endif
#endif /* #ifndef LINK_FINDER_LOG_H */
