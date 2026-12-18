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

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_timer.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXUtil"

static const UINT MS_IN_SECONDS = 1000;
static const UINT US_IN_MS = 1000;
static const UINT NS_IN_MS = 1000000;

static const char *g_illegalPathString[] = {
    "\\..\\",
    "/../",
};

static const char *g_illegalPathHeadString[] = {
    "..\\",
    "../",
};

uint8_t IsFileNameLegal(const char *fileName)
{
    if (fileName == NULL || strlen(fileName) == 0) {
        return NSTACKX_FALSE;
    }

    for (uint32_t idx = 0; idx < sizeof(g_illegalPathHeadString) / sizeof(g_illegalPathHeadString[0]); idx++) {
        if (g_illegalPathHeadString[idx] == NULL || strlen(fileName) < strlen(g_illegalPathHeadString[idx])) {
            continue;
        }
        if (memcmp(fileName, g_illegalPathHeadString[idx], strlen(g_illegalPathHeadString[idx])) == 0) {
            LOGE(TAG, "illegal filename");
            return NSTACKX_FALSE;
        }
    }

    for (uint32_t idx = 0; idx < sizeof(g_illegalPathString) / sizeof(g_illegalPathString[0]); idx++) {
        if (g_illegalPathString[idx] == NULL || strlen(fileName) < strlen(g_illegalPathString[idx])) {
            continue;
        }
        if (strstr(fileName, g_illegalPathString[idx]) != NULL) {
            LOGE(TAG, "illegal filename");
            return NSTACKX_FALSE;
        }
    }
    return NSTACKX_TRUE;
}

int32_t GetCpuNum(void)
{
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);
    return sysInfo.dwNumberOfProcessors;
}

void StartThreadBindCore(int32_t cpu)
{
}

void SetMaximumPriorityForThread(void)
{
}

void SetThreadName(const char *name)
{
}

void BindThreadToTargetMask(pid_t tid, uint32_t cpuMask)
{
}

void ClockGetTime(clockid_t id, struct timespec *tp)
{
    DWORD time = timeGetTime();
    tp->tv_sec = time / MS_IN_SECONDS;
    tp->tv_nsec = (time % MS_IN_SECONDS) * NS_IN_MS;
}

int32_t SemInit(sem_t *sem, int pshared, unsigned int value)
{
    *sem = CreateSemaphore(NULL, value, INT_MAX, NULL);
    if (*sem == NULL) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

void SemPost(sem_t *sem)
{
    if (!ReleaseSemaphore(*sem, 1, NULL)) {
        LOGE(TAG, "SemPost failed");
    }
}

void SemWait(sem_t *sem)
{
    if (WaitForSingleObject(*sem, INFINITE) != WAIT_OBJECT_0) {
        LOGE(TAG, "SemWait failed");
    }
}

int SemTimedWait(sem_t *sem, struct timespec expire)
{
    DWORD msTimeout = expire.tv_sec * MS_IN_SECONDS + expire.tv_nsec / NS_IN_MS;
    int ret = WaitForSingleObject(*sem, msTimeout);
    if (ret != WAIT_OBJECT_0) {
        if (ret == WAIT_TIMEOUT) {
            return NSTACKX_ETIMEOUT;
        }
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

void SemDestroy(sem_t *sem)
{
    if (!CloseHandle(*sem)) {
        LOGE(TAG, "SemDestroy failed");
    }
}

void SemGetValue(sem_t *sem, int *value)
{
    int32_t previous;

    switch (WaitForSingleObjectEx(*sem, 0, FALSE)) {
        case WAIT_OBJECT_0:
            if (!ReleaseSemaphore(*sem, 1, &previous)) {
                return;
            }
            *value = previous + 1;
            break;
        case WAIT_TIMEOUT:
            *value = 0;
            break;
        default:
            break;
    }
}

static BOOL CALLBACK MutexInitInner(INIT_ONCE *once, void *param, void **ctx)
{
    pthread_mutex_t *mutex = (pthread_mutex_t *)param;
    InitializeCriticalSection(&mutex->cs);
    return TRUE;
}

int32_t PthreadMutexInit(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
    if (mutex->inited == false) {
        InitOnceExecuteOnce(&mutex->initOnce, MutexInitInner, mutex, NULL);
        mutex->inited = true;
    }
    return NSTACKX_EOK;
}

void PthreadMutexDestroy(pthread_mutex_t *mutex)
{
    if (mutex->inited == true) {
        DeleteCriticalSection(&mutex->cs);
    }
}

int32_t PthreadMutexLock(pthread_mutex_t *mutex)
{
    if (mutex->inited == false) {
        InitOnceExecuteOnce(&mutex->initOnce, MutexInitInner, mutex, NULL);
        mutex->inited = true;
    }
    EnterCriticalSection(&mutex->cs);
    return NSTACKX_EOK;
}

int32_t PthreadMutexUnlock(pthread_mutex_t *mutex)
{
    if (mutex->inited == false) {
        InitOnceExecuteOnce(&mutex->initOnce, MutexInitInner, mutex, NULL);
        mutex->inited = true;
    }
    LeaveCriticalSection(&mutex->cs);
    return NSTACKX_EOK;
}

static UINT __stdcall threadStart(void *arg)
{
    struct thread_ctx *ctx_p;
    struct thread_ctx ctx;

    ctx_p = arg;
    ctx = *ctx_p;
    free(ctx_p);

    (void)ctx.entry(ctx.arg);

    return 0;
}

int32_t PthreadCreate(pthread_t *tid, const pthread_attr_t *attr, void *(*entry)(void *), void *arg)
{
    struct thread_ctx *ctx = NULL;
    int err;
    HANDLE thread;
    const size_t stack_size = 0;

    ctx = malloc(sizeof(*ctx));
    if (ctx == NULL) {
        return EAGAIN;
    }

    ctx->entry = entry;
    ctx->arg = arg;

    /* Create the thread in suspended state so we have a chance to pass
   * its own creation handle to it */
    thread = (HANDLE)_beginthreadex(NULL,
        (unsigned)stack_size,
        threadStart,
        ctx,
        CREATE_SUSPENDED,
        NULL);
    if (thread == NULL) {
        err = NSTACKX_EFAILED;
        free(ctx);
    } else {
        err = NSTACKX_EOK;
        *tid = thread;
        ctx->self = thread;
        ResumeThread(thread);
    }

    return err;
}

void PthreadJoin(pthread_t tid, void **retval)
{
    if (WaitForSingleObject(tid, INFINITE)) {
        LOGE(TAG, "pthread join failed error: %d", GetErrno());
    } else {
        CloseHandle(tid);
        tid = 0;
        MemoryBarrier(); /* For feature parity with pthread_join(). */
    }
}

char *realpath(const char *path, char *resolvedPath)
{
    char *buf = resolvedPath;

    if (buf == NULL) {
        buf = malloc(sizeof(char) * PATH_MAX);
        if (buf == NULL) {
            return NULL;
        }
    }

    return _fullpath(buf, path, PATH_MAX);
}

void CALLBACK OneShotTimer(UINT wTimerID, UINT msg, DWORD_PTR dwUser, DWORD_PTR dw1, DWORD_PTR dw2)
{
    HANDLE done = (HANDLE)dwUser;
    SetEvent(done);
}

int32_t usleep(unsigned int usec)
{
    if (usec < NSTACKX_MICRO_SEC_PER_MILLI_SEC) {
        return NSTACKX_EOK;
    }
    HANDLE done = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (done == NULL) {
        return NSTACKX_EFAILED;
    }

    MMRESULT id = timeSetEvent(usec / NSTACKX_MICRO_SEC_PER_MILLI_SEC, 0, OneShotTimer, (DWORD_PTR)done, TIME_ONESHOT);
    if (id == NULL) {
        return NSTACKX_EFAILED;
    }

    if (WaitForSingleObject(done, INFINITE) != WAIT_OBJECT_0) {
        return NSTACKX_EFAILED;
    }
    CloseHandle(done);
    timeKillEvent(id);
    return NSTACKX_EOK;
}

void CloseDesc(HANDLE desc)
{
    if (CloseHandle(desc) == 0) {
        LOGE(TAG, "close desc failed error: %d", GetErrno());
    }
}

void CloseSocketInner(SocketDesc s)
{
    if (closesocket(s) != 0) {
        LOGE(TAG, "close socket failed error: %d", GetErrno());
    }
}

ssize_t preadv(HANDLE fd, struct iovec *iov, int count, ULONG64 offset)
{
    LARGE_INTEGER li = {
        .QuadPart = offset,
    };
    BOOL err;
    DWORD bytes;
    ssize_t ret = 0;

    err = SetFilePointerEx(fd, li, NULL, FILE_BEGIN);
    if (err == FALSE) {
        return -GetLastError();
    }

    for (int i = 0; i < count; i++) {
        err = ReadFile(fd, iov[i].iov_base, iov[i].iov_len, &bytes, NULL);
        if (err == FALSE) {
            return -GetLastError();
        }
        ret += bytes;
    }

    return ret;
}