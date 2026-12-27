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

#include "dlog.h"
#include <stdio.h>



static DLogLevel g_logLevel = DLOG_INFO;

void DnetSetLogLevel(DLogLevel level)
{
    g_logLevel = level;
}

DLogLevel DnetGetLogLevel(void)
{
    return g_logLevel;
}

static DLogPrint g_dnetLogPrint = NULL;

int DLogInit(const DLogPrint handler)
{
    g_dnetLogPrint = handler;
    return 0;
}

void Log(DLogLevel level, const char *tag, const char *fmt, ...)
{
    if (g_dnetLogPrint == NULL) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    (void)(*g_dnetLogPrint)((int)level, tag, fmt, args);
    va_end(args);
}

void LogReset(void)
{
    g_logLevel = DLOG_WARNING;
}
