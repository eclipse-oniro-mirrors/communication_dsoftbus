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

#include "nstackx_log.h"

#include <errno.h>
#include <time.h>
#include <math.h>

#include "securec.h"
#include "nstackx_util.h"
#include "nstackx_error.h"

#ifdef __linux__
#include <sys/time.h>
#endif

#define TAG "nStackXLog"



static uint32_t g_logLevel = NSTACKX_LOG_LEVEL_INFO;

#ifndef BUILD_FOR_WINDOWS

#define LOG_MAX_LEN (8 * 1024 * 1024)
#define TIME_LEN 26

static pthread_spinlock_t *g_memLogSpin = NULL;
static bool g_memLogEnable;
static uint32_t g_memLogUsed;
static char *g_memLogBuffer = NULL;
static int32_t g_ringFlag;
#define LOG_DIR "nstackx-%d-%s.log"


#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS_M)
int32_t GetLogFileName(char *buf, uint32_t length)
{
    char timeBuffer[TIME_LEN];
    struct tm *tmInfo = NULL;
    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) {
        return -1;
    }
    tmInfo = localtime(&tv.tv_sec);
    if (tmInfo == NULL) {
        return -1;
    }
    if (strftime(timeBuffer, TIME_LEN, "%Y-%m-%d-%H-%M-%S", tmInfo) == 0) {
        return -1;
    }
    if (sprintf_s(buf, length, LOG_DIR, getpid(), timeBuffer) < 0) {
        return -1;
    }
    return 0;
}
#endif

static void WriteToFile(FILE *fp)
{
    if (fp == NULL) {
        return;
    }
    if (g_ringFlag == 1) {
        uint32_t length = LOG_MAX_LEN - g_memLogUsed;
        if (fwrite(g_memLogBuffer + g_memLogUsed, 1, length, fp) != length) {
            return;
        }
    }
    if (fwrite(g_memLogBuffer, 1, g_memLogUsed, fp) != g_memLogUsed) {
        return;
    }
}
#endif

void FlushMemLog(void)
{
#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS_M)
    char buf[LOG_BUF_LEN];

    if (pthread_spin_lock(g_memLogSpin) != 0) {
        return;
    }

    if (g_memLogEnable == false || (g_memLogUsed == 0 && g_ringFlag == 0)) {
        goto L_END;
    }

    if (GetLogFileName(buf, LOG_BUF_LEN) < 0) {
        goto L_END;
    }

    FILE *memLogFp = fopen(buf, "wb");
    if (memLogFp == NULL) {
        goto L_END;
    }
    WriteToFile(memLogFp);
    g_memLogUsed = 0;
    g_ringFlag = 0;
    if (fflush(memLogFp) != 0) {
        LOGE(TAG, "fflush failed");
    }

    if (fclose(memLogFp) != 0) {
        LOGE(TAG, "fclose failed");
    }
L_END:
    if (pthread_spin_unlock(g_memLogSpin) != 0) {
        return;
    }
#else
    LOGE(TAG, "not support flush log");
    return;
#endif
}

#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS_M)
void AppendLog(const char *buf, uint32_t length)
{
    (void)length;
    if (pthread_spin_lock(g_memLogSpin) != 0) {
        return;
    }

    if (g_memLogBuffer == NULL) {
        goto L_END;
    }

    uint32_t len = (uint32_t)strlen(buf);
    if (g_memLogUsed + len > LOG_MAX_LEN) {
        g_memLogUsed = 0;
        g_ringFlag = 1;
    }

    if (memcpy_s(&g_memLogBuffer[g_memLogUsed], LOG_MAX_LEN - g_memLogUsed, buf, len) != 0) {
        goto L_END;
    }
    g_memLogUsed += len;
L_END:
    if (pthread_spin_unlock(g_memLogSpin) != 0) {
        return;
    }
}
#endif

uint32_t GetLogLevel(void)
{
    return g_logLevel;
}

void SetLogLevel(uint32_t logLevel)
{
    if (logLevel >= NSTACKX_LOG_LEVEL_END) {
        LOGE(TAG, "invalid loglevel:%u", logLevel);
        return;
    }
    g_logLevel = logLevel;
}

#ifndef BUILD_FOR_WINDOWS
void SetLogImpl(LogImplInternal fn)
{
    (void)fn;
    return;
}
#endif

int32_t EnableMemLog(void)
{
#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS_M)
    if (g_memLogEnable == true) {
        return 1;
    }
    if (g_memLogBuffer == NULL) {
        g_memLogBuffer = (char *)calloc(1, LOG_MAX_LEN);
        if (g_memLogBuffer == NULL) {
            return 0;
        }
    }
    if (g_memLogSpin == NULL) {
        g_memLogSpin = (pthread_spinlock_t *)calloc(1, sizeof(pthread_spinlock_t));
        if (g_memLogSpin == NULL || pthread_spin_init(g_memLogSpin, PTHREAD_PROCESS_PRIVATE) != 0) {
            free(g_memLogBuffer);
            g_memLogBuffer = NULL;
            return 0;
        }
    }
    g_memLogEnable = true;
    return 1;
#else
    return 0;
#endif
}

#ifndef BUILD_FOR_WINDOWS
bool GetMemLogEnable(void)
{
    return g_memLogEnable;
}
#endif

void CloseMemLog(void)
{
#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS_M)
    if (g_memLogBuffer == NULL) {
        return;
    }
    if (pthread_spin_lock(g_memLogSpin) != 0) {
        return;
    }
    g_memLogEnable = false;

    if (pthread_spin_unlock(g_memLogSpin) != 0) {
        return;
    }
#endif
}

#ifndef BUILD_FOR_WINDOWS
void PrintMemLog(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    if (g_memLogEnable) {
        char buf[LOG_BUF_LEN] = { 0 };
        if (vsprintf_s(buf, LOG_BUF_LEN, format, args) < 0) {
            va_end(args);
            return;
        }
        AppendLog(buf, LOG_BUF_LEN);
    }
    va_end(args);
}
#endif

#ifdef ENABLE_HILOG
#ifndef HILOG_LEVEL_MAX
#define HILOG_LEVEL_MAX LOG_LEVEL_MAX
#endif
uint32_t CheckLogLevel(LogLevel level)
{
    uint32_t nsLevel = HILOG_LEVEL_MAX - level;
    if (nsLevel <= g_logLevel) {
        return NSTACKX_TRUE;
    } else {
        return NSTACKX_FALSE;
    }
}
#endif

#ifdef ENABLE_USER_LOG
#ifdef BUILD_FOR_WINDOWS
#ifndef NEED_EXPORT_VARIABLE
#define NEED_EXPORT_VARIABLE
#endif
#endif

NstakcxLogCallback g_nstackxLogCallBack = PrintfImpl;

int32_t SetLogCallback(NstakcxLogCallback logCb)
{
    if (logCb == NULL) {
        LOGE(TAG, "log callback is null");
        return NSTACKX_EINVAL;
    }
    if (logCb == g_nstackxLogCallBack) {
        LOGW(TAG, "log callback is the same");
        return NSTACKX_EOK;
    }
    LOGI(TAG, "log callback changed");
    g_nstackxLogCallBack = logCb;
    return NSTACKX_EOK;
}

void SetDefaultLogCallback(void)
{
    g_nstackxLogCallBack = PrintfImpl;
    return;
}

int32_t ErrnoToNstackxErrorCode(int32_t error)
{
    if (error == EAGAIN || error == EINTR) {
        return NSTACKX_EAGAIN;
    } else if (error == ENOMEM) {
        return NSTACKX_ENOMEM;
    } else if (error == EPERM || error == EACCES) {
        return NSTACKX_EPERM;
    } else if (error == ENOSPC || error == EDQUOT) {
        return NSTACKX_EDQUOT;
    } else if (error == EBADMSG || error == EPIPE || error == ENETDOWN || error == ENETUNREACH || error == ENETRESET ||
        error == ECONNABORTED || error == ECONNRESET || error == ETIMEDOUT || error == ECONNREFUSED) {
        return NSTACKX_ENETDOWN;
    } else if (error == EEXIST) {
        return NSTACKX_EEXIST;
    }

    return NSTACKX_EFAILED;
}
#endif
