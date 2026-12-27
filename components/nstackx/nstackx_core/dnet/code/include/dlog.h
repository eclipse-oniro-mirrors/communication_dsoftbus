/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef DNET_LOG_H
#define DNET_LOG_H

#include <stdarg.h>

typedef enum {
    DLOG_OFF     = 0,
    DLOG_FATAL   = 1,
    DLOG_ERROR   = 2,
    DLOG_WARNING = 3,
    DLOG_INFO    = 4,
    DLOG_DEBUG   = 5
} DLogLevel;

typedef int (*DLogPrint)(int prio, const char *tag, const char *fmt, va_list ap);

void DnetSetLogLevel(DLogLevel level);
DLogLevel DnetGetLogLevel(void);
void Log(DLogLevel level, const char *tag, const char *fmt, ...);
void LogReset(void);
int DLogInit(const DLogPrint handler);

#define DNET_LOG(level, fmt, ...) \
do { \
    if (level <= DnetGetLogLevel()) { \
        Log(level, "nStackXDNet", "%s:[%d] :" fmt "\n", __FUNCTION__, __LINE__, ##__VA_ARGS__); \
    } \
} while (0)

#define DNET_LOGF(fmt, ...) DNET_LOG(DLOG_FATAL, fmt, ##__VA_ARGS__)
#define DNET_LOGE(fmt, ...) DNET_LOG(DLOG_ERROR, fmt, ##__VA_ARGS__)
#define DNET_LOGW(fmt, ...) DNET_LOG(DLOG_WARNING, fmt, ##__VA_ARGS__)
#define DNET_LOGI(fmt, ...) DNET_LOG(DLOG_INFO, fmt, ##__VA_ARGS__)
#define DNET_LOGD(fmt, ...) DNET_LOG(DLOG_DEBUG, fmt, ##__VA_ARGS__)

#endif
