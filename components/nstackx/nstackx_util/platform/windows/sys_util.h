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

#ifndef SYS_UTIL_H
#define SYS_UTIL_H

#include "nstackx_common_header.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PATH_SEPARATOR '\\'
#define PATH_SEPARATOR_STR "\\"

#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

#define access _access
#define dup2 _dup2
#define execve _execve
#define ftruncate _chsize
#define unlink _unlink
#define fileno _fileno
#define getcwd _getcwd
#define chdir _chdir
#define isatty _isatty
#define lseek _lseek
#define stat _stat64
#define strdup _strdup
#define fseek _fseeki64
#define gettid GetCurrentThreadId

typedef DWORD pid_t;
typedef HANDLE sem_t;
typedef HANDLE pthread_t;
typedef void pthread_attr_t;
typedef void pthread_mutexattr_t;

#define INVALID_TID INVALID_HANDLE_VALUE

typedef struct {
    CRITICAL_SECTION cs;
    INIT_ONCE initOnce;
    bool inited;
} pthread_mutex_t;
typedef int clockid_t;

struct iovec {
    void *iov_base;
    unsigned long iov_len;
};

struct thread_ctx {
    void *(*entry)(void *);
    void *arg;
    pthread_t self;
};

typedef unsigned int useconds_t;

NSTACKX_EXPORT int32_t usleep(unsigned int usec);
NSTACKX_EXPORT char *realpath(const char *path, char *resolvedPath);
NSTACKX_EXPORT void CloseSocketInner(SOCKET s);
NSTACKX_EXPORT void CloseDesc(HANDLE desc);
NSTACKX_EXPORT ssize_t preadv(HANDLE fd, struct iovec *iov, int count, ULONG64 offset);
#define mkdir(p, m) _mkdir(p)

#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1

#define PTHREAD_MUTEX_INITIALIZER { .initOnce = INIT_ONCE_STATIC_INIT, .inited = false }

#define htobe64(x) _byteswap_uint64(x)
#define htole64(x) (x)
#define be64toh(x) _byteswap_uint64(x)
#define le64toh(x) (x)

typedef uint64_t atomic_t;

#define NSTACKX_ATOM_FETCH(ptr) (*(ptr))
#define NSTACKX_ATOM_SET(ptr, i) ((*(ptr)) = (i))
#define NSTACKX_ATOM_FETCH_INC(ptr) InterlockedExchangeAdd64((volatile LONG64 *)(ptr), 1)
#define NSTACKX_ATOM_FETCH_DEC(ptr) InterlockedExchangeAdd64((volatile LONG64 *)(ptr), -(1))
#define NSTACKX_ATOM_ADD_RETURN(ptr, i) InterlockedAdd64((volatile LONG64 *)(ptr), (i))
#define NSTACKX_ATOM_FETCH_ADD(ptr, val) InterlockedExchangeAdd64((volatile LONG64 *)(ptr), (val))
#define NSTACKX_ATOM_FETCH_SUB(ptr, val) InterlockedExchangeAdd64((volatile LONG64 *)(ptr), -((val)))

static inline int32_t GetErrno(void)
{
    return GetLastError();
}

static inline pthread_t PthreadSelf(void)
{
    return GetCurrentThread();
}

#ifdef __cplusplus
}
#endif

#endif // SYS_UTIL_H
