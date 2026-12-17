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

#ifndef SYS_EPOLL_H
#define SYS_EPOLL_H

#include "nstackx_common_header.h"
#include "sys_util.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef HANDLE EpollDesc;
typedef HANDLE TaskDesc;

#define INVALID_EPOLL_DESC (NULL)
#define INVALID_TASK_DESC INVALID_HANDLE_VALUE

#define REPRESENT_EPOLL_DESC(epollfd) (epollfd)

typedef enum {
    NSTACKX_SOCK_SEND = 0,
    NSTACKX_SOCK_CONNECT,
    NSTACKX_SOCK_RECV,
    NSTACKX_SOCK_ACCEPT,
    NSTACKX_PIPE_SEND,
    NSTACKX_PIPE_RECV,
} IoType;

typedef struct {
    OVERLAPPED overlap;
    IoType type;
    void *private;
} IoContext;

static inline bool IsEpollDescValid(EpollDesc epollfd)
{
    return (epollfd != NULL);
}

static inline bool IsEpollDescEqual(EpollDesc epollfd1, EpollDesc epollfd2)
{
    return (epollfd1 == epollfd2);
}

static inline void CloseEpollDesc(EpollDesc epollfd)
{
    CloseDesc(epollfd);
}

#ifdef __cplusplus
}
#endif

#endif // SYS_EPOLL_H
