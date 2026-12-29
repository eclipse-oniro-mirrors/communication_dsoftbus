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

#include "epoll_task.h"
#include <errno.h>
#include "dlog.h"
#include "securec.h"

#define MAX_EPOLL_SIZE 128

void DnetInitEpollTask(EpollTask *task)
{
    task->epollFD = INVALID_EPOLL_FD;
    task->taskFD = INVALID_TASK_FD;
    task->readHandle = NULL;
    task->writeHandle = NULL;
    task->errorHandle = NULL;
    task->closeHandle = NULL;
    task->ptr = NULL;
    task->skip = NULL;
}

void DnetSkipEpollTask(const EpollTask *task)
{
    if (task->skip) {
        *task->skip = true;
    }
}

bool DnetRegisterEpollTask(EpollTask *task, uint32_t events)
{
    struct epoll_event event;
    event.data.ptr = task;
    event.events = events;
    if (epoll_ctl(task->epollFD, EPOLL_CTL_ADD, task->taskFD, &event) < 0) {
        DNET_LOGE("Failed: %d", errno);
        return false;
    }
    return true;
}

void DnetDeregisterEpollTask(const EpollTask *task)
{
    if (epoll_ctl(task->epollFD, EPOLL_CTL_DEL, task->taskFD, NULL) < 0) {
        DNET_LOGE("Failed: %d", errno);
    }
}

int32_t DnetCreateEpollFD(void)
{
    int32_t epollFD = epoll_create(1);
    if (epollFD == INVALID_EPOLL_FD) {
        DNET_LOGE("epoll_create failed");
    }

    return epollFD;
}

void DnetWaitAndHandleEvent(int32_t epollFD, int32_t timeout)
{
    struct epoll_event events[MAX_EPOLL_SIZE];
    if (memset_s(events, sizeof(events), 0, MAX_EPOLL_SIZE * sizeof(struct epoll_event)) != EOK) {
        return;
    }
    int32_t ret = epoll_wait(epollFD, events, MAX_EPOLL_SIZE, timeout);
    if (ret < 0) {
        if (errno != EINTR) {
            DNET_LOGF("epoll_wait failed: %d", errno);
        }
        return;
    }

    volatile bool skip = false;
    EpollTask *task = NULL;
    for (int32_t i = 0; i < ret; i++) {
        task = events[i].data.ptr;
        if (task == NULL) {
            continue;
        }

        skip = false;
        task->skip = &skip;
        if ((events[i].events & EPOLLHUP) != 0 && (events[i].events & EPOLLIN) == 0) {
            if (task->closeHandle) {
                task->closeHandle(task);
            }
        }
        if (!skip && (events[i].events & EPOLLERR)) {
            if (task->errorHandle) {
                task->errorHandle(task);
            }
        }
        if (!skip && (events[i].events & (EPOLLIN | EPOLLPRI | EPOLLRDHUP))) {
            if (task->readHandle) {
                task->readHandle(task);
            }
        }
        if (!skip && (events[i].events & EPOLLOUT)) {
            if (task->writeHandle) {
                task->writeHandle(task);
            }
        }
        if (!skip) {
            task->skip = NULL;
        }
    }
}