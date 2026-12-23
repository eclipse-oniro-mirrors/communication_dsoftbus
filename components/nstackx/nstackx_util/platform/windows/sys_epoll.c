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

#include "nstackx_epoll.h"
#include "nstackx_error.h"
#include "nstackx_log.h"

#define TAG "nStackXEpoll"

typedef struct {
    void (*handle)(void *arg);
    void *arg;
} EventInfo;

int32_t RefreshEpollTask(EpollTask *task, uint32_t events)
{
    if ((events & EPOLLIN) && task->readHandle) {
        task->readHandle(task);
    }

    if ((events & EPOLLOUT) && task->writeHandle) {
        task->writeHandle(task);
    }

    return NSTACKX_EOK;
}

int32_t RegisterEpollTask(EpollTask *task, uint32_t events)
{
    ULONG_PTR taskptr = (ULONG_PTR)(uintptr_t)task;
    if (!CreateIoCompletionPort(task->taskfd, task->epollfd, taskptr, 0)) {
        LOGE(TAG, "CreateIoCompletionPort failed %d", GetLastError());
        return NSTACKX_EFAILED;
    }
    return RefreshEpollTask(task, events);
}

int32_t RegisterIocpTask(EpollTask *task, uint32_t events)
{
    ULONG_PTR taskptr = (ULONG_PTR)(uintptr_t)task;
    if (!CreateIoCompletionPort(task->taskfd, task->epollfd, taskptr, 0)) {
        int ret = GetLastError();
        if (ret == ERROR_INVALID_PARAMETER) {
            return NSTACKX_EAGAIN;
        }
        LOGE(TAG, "CreateIoCompletionPort failed %d", ret);
        return NSTACKX_EFAILED;
    }
    return RefreshEpollTask(task, events);
}

int32_t DeRegisterEpollTask(EpollTask *task)
{
    (void) task;
    return NSTACKX_EOK;
}

EpollDesc CreateEpollDesc(void)
{
    return CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
}

int32_t EpollLoop(EpollDesc epollfd, int32_t timeout)
{
    DWORD bytes = 0;
    EpollTask *task = NULL;
    IoContext *context = NULL;
    OVERLAPPED *ov = NULL;
    EventInfo *info = NULL;

    BOOL ret = GetQueuedCompletionStatus(epollfd, &bytes, (PULONG_PTR)&task, &ov, timeout);
    if (!ret || task == NULL || ov == NULL) {
        DWORD lastError = GetLastError();
        if (lastError == WAIT_TIMEOUT) {
            return NSTACKX_ETIMEOUT;
        } else {
            LOGE(TAG, "GetQueuedCompletionStatus failed %d", GetLastError());
            return NSTACKX_EFAILED;
        }
    }
    context = container_of(ov, IoContext, overlap);
    if (context->type == NSTACKX_PIPE_RECV) {
        EventInfo *info = context->private;
        if (info == NULL || info->handle == NULL) {
            LOGE(TAG, "NSTACKX_PIPE_RECV failed NULL pointer");
            return NSTACKX_EFAILED;
        }
        info->handle(info->arg);
        if (task->readHandle) {
            task->readHandle(task);
        }
    }
    /* return a positive value for success */
    return 1;
}
