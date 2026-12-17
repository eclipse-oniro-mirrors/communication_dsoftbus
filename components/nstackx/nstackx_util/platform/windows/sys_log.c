/*
 * Copyright (c) 2019~2026 Huawei Device Co., Ltd.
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

#include "nstackx_log.h"

static void DefaultLogImpl(const char *tag, uint32_t level, const char *format, va_list args)
{
    SYSTEMTIME st = { 0 };

    GetLocalTime(&st);
    printf("%02d-%02d %02d:%02d:%02d.%03d %d %d %d %s: ", st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
           st.wMilliseconds, GetCurrentProcessId(), GetCurrentThreadId(), level, tag);
    vprintf(format, args);
}

static LogImplInternal g_logImpl = DefaultLogImpl;

void SetLogImpl(LogImplInternal fn)
{
    if (fn == NULL) {
        return;
    }

    g_logImpl = fn;
}

void PrintfImpl(const char *moduleName, uint32_t logLevel, const char *format, ...)
{
    va_list args;
    const char *tag = moduleName;
    if (tag == NULL || strlen(tag) == 0) {
        tag = NSTACKX_DEFAULT_TAG;
    }

    va_start(args, format);
    g_logImpl(tag, logLevel, format, args);
    va_end(args);
}
