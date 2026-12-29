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

#ifndef DNET_TIMER_H
#define DNET_TIMER_H

#include "epoll_task.h"

#define S_TO_MS 1000
#define MS_TO_NS 1000000
#define MS_TO_US 1000
#define S_TO_US 1000000
#define US_TO_NS 1000
#define S_TO_NS 1000000000

typedef void (*TimeoutHandle)(void *data);

typedef struct  {
    EpollTask task;
    TimeoutHandle timeoutHandle;
    void *data;
    bool enable;
} Timer;

Timer *DnetTimerStart(int32_t epollFD, uint32_t ms, TimeoutHandle handle, void *data);
bool DnetTimerSetTimeout(Timer *timer, uint32_t timeoutMs);
void DnetTimerDelete(Timer *timer);

static inline bool IsTimerEnable(const Timer *timer)
{
    return timer->enable;
}

#endif