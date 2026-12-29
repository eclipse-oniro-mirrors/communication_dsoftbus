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

#ifndef DNT_EPOLL_TASK_H
#define DNT_EPOLL_TASK_H
#include <sys/epoll.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdlib.h>

#define INVALID_EPOLL_FD (-1)
#define INVALID_TASK_FD (-1)

typedef void (*EventHandle)(void *arg);

typedef struct {
    int32_t epollFD;
    int32_t taskFD;
    EventHandle readHandle;
    EventHandle writeHandle;
    EventHandle errorHandle;
    EventHandle closeHandle;
    void *ptr;
    volatile bool *skip;
} EpollTask;

void DnetInitEpollTask(EpollTask *task);
void DnetSkipEpollTask(const EpollTask *task);
bool DnetRegisterEpollTask(EpollTask *task, uint32_t events);
void DnetDeregisterEpollTask(const EpollTask *task);
int32_t DnetCreateEpollFD(void);
void DnetWaitAndHandleEvent(int32_t epollFD, int32_t timeout);

#endif