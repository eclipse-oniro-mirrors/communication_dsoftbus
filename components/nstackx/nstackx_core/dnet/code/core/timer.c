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

#include "timer.h"
#include <errno.h>
#include <sys/timerfd.h>
#include "dlog.h"

void DnetTimerDelete(Timer *timer)
{
    DnetDeregisterEpollTask(&timer->task);
    (void)close(timer->task.taskFD);
    free(timer);
}

static void TimerReadHandle(void *arg)
{
    EpollTask *task = arg;
    Timer *timer = task->ptr;
    uint64_t exp;
    if (read(task->taskFD, &exp, sizeof(exp)) != (ssize_t)(sizeof(uint64_t))) {
        DNET_LOGE("read failed");
        return;
    }

    timer->timeoutHandle(timer->data);
}

bool DnetTimerSetTimeout(Timer *timer, uint32_t timeoutMs)
{
    struct itimerspec ts;
    ts.it_value.tv_sec = timeoutMs / S_TO_MS;
    ts.it_value.tv_nsec = (timeoutMs % S_TO_MS) * MS_TO_NS;
    ts.it_interval.tv_sec = 0;
    ts.it_interval.tv_nsec = 0;
    if (timerfd_settime(timer->task.taskFD, 0, &ts, NULL) < 0) {
        DNET_LOGE("timerfd_settime failed: %d", errno);
        return false;
    }

    timer->enable = (timeoutMs > 0);
    return true;
}

Timer *DnetTimerStart(int32_t epollFD, uint32_t ms, TimeoutHandle handle, void *data)
{
    Timer *timer = calloc(1, sizeof(Timer));
    if (timer == NULL) {
        DNET_LOGE("calloc failed");
        return NULL;
    }

    timer->timeoutHandle = handle;
    timer->data = data;
    DnetInitEpollTask(&timer->task);
    timer->task.taskFD = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
    if (timer->task.taskFD == INVALID_TASK_FD) {
        DNET_LOGE("timerfd_create failed: errno %d", errno);
        goto BAD_TIMER_FD;
    }

    if (!DnetTimerSetTimeout(timer, ms)) {
        goto SET_TIMEOUT_FAILED;
    }

    timer->task.epollFD = epollFD;
    timer->task.readHandle = TimerReadHandle;
    timer->task.ptr = timer;
    if (!DnetRegisterEpollTask(&timer->task, EPOLLIN)) {
        goto SET_TIMEOUT_FAILED;
    }

    return timer;

SET_TIMEOUT_FAILED:
    (void)close(timer->task.taskFD);
BAD_TIMER_FD:
    free(timer);
    return NULL;
}
