/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include <stdio.h>
#include <time.h>

#include "nstackx_log.h"
#include "securec.h"
#define TIME_NANO_TO_MS(nano) ((nano) / 1000000)
#define TIME_LEN 19
static void LogTime(char *szTime, uint32_t len)
{
    int ret;
    struct timespec stTime;
    ret = clock_gettime(CLOCK_REALTIME, &stTime);
    if (ret != 0) {
        printf("clock_gettime failed\n");
        (void)memset_s(szTime, len, 0, len);
        return;
    }

    struct tm *ptm = localtime(&stTime.tv_sec);
    if (ptm == NULL) {
        printf("get local time failed\n");
        (void)memset_s(szTime, len, 0, len);
        return;
    }
    if (sprintf_s(szTime, len, "%02d-%02d %02d:%02d:%02d.%03d",
        ptm->tm_mon + 1, ptm->tm_mday, ptm->tm_hour, ptm->tm_min, ptm->tm_sec, TIME_NANO_TO_MS(stTime.tv_nsec)) < 0) {
        printf("sprintf failed\n");
        (void)memset_s(szTime, len, 0, len);
    }
    return;
}

__attribute__((format(printf, 3, 4)))
void PrintfImpl(const char *moduleName, uint32_t logLevel, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    char szTime[TIME_LEN];
    LogTime(szTime, TIME_LEN);
    printf("%s %u %s: ", szTime, logLevel, moduleName);
    vprintf(format, args);
    va_end(args);

    va_start(args, format);
    if (GetMemLogEnable()) {
        char buf[LOG_BUF_LEN] = { 0 };
        if (vsprintf_s(buf, LOG_BUF_LEN, format, args) < 0) {
            va_end(args);
            return;
        }
        AppendLog(buf, LOG_BUF_LEN);
    }
    va_end(args);
}
