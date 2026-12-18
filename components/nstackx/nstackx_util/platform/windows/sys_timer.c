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
#include "securec.h"

#define TAG "nStackXTimer"
#define WIN_FILE_TIME_PER_US 10 // The unit of filetime is 100ns

void TimerDelete(Timer *timer)
{
    if (timer == NULL) {
        return;
    }
    if (timer->task.taskfd != NULL) {
        CloseThreadpoolTimer((PTP_TIMER)timer->task.taskfd);
        timer->task.taskfd = NULL;
    }
    free(timer);
}

void CALLBACK TimerCallback(PTP_CALLBACK_INSTANCE Instance, PVOID Parameter, PTP_TIMER pTimer)
{
    (void)Instance;
    (void)pTimer;
    Timer *timer = Parameter;
    if (timer == NULL || timer->disabled || timer->timeoutHandle == NULL) {
        return;
    }
    timer->timeoutHandle(timer->data);
}

int32_t TimerSetTimeout(Timer *timer, uint32_t timeoutMs, uint8_t repeated)
{
    if (timer == NULL) {
        return NSTACKX_EFAILED;
    }
    FILETIME fileDueTime;
    ULARGE_INTEGER dueTime;
    int32_t repeatedTimes = repeated ? timeoutMs : 0;
    if (timeoutMs) {
        dueTime.QuadPart = (ULONGLONG)-((int32_t)timeoutMs * WIN_FILE_TIME_PER_US * NSTACKX_MICRO_SEC_PER_MILLI_SEC);
        fileDueTime.dwHighDateTime = dueTime.HighPart;
        fileDueTime.dwLowDateTime  = dueTime.LowPart;
        timer->disabled = NSTACKX_FALSE;
    } else {
        timer->disabled = NSTACKX_TRUE;
    }
    SetThreadpoolTimer((PTP_TIMER)timer->task.taskfd, &fileDueTime, repeatedTimes, 0);
    return NSTACKX_EOK;
}

int32_t TimerGetRemainTime(const Timer *timer, uint32_t *remainTimeMsPtr)
{
    if (timer == NULL || remainTimeMsPtr == NULL) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

Timer *TimerStart(EpollDesc epollfd, uint32_t ms, uint8_t repeated, TimeoutHandle handle, void *data)
{
    FILETIME fileDueTime;
    ULARGE_INTEGER dueTime;
    Timer *timer = calloc(1, sizeof(Timer));
    if (timer == NULL) {
        LOGE(TAG, "timer malloc failed");
        return NULL;
    }

    timer->timeoutHandle = handle;
    timer->data = data;
    timer->disabled = NSTACKX_FALSE;

    int32_t repeatedTimes = repeated ? ms : 0;
    timer->task.taskfd = CreateThreadpoolTimer(TimerCallback, timer, NULL);
    if (timer->task.taskfd == NULL) {
        free(timer);
        LOGE(TAG, "CreateThreadpoolTimer failed %d", GetErrno());
        return NULL;
    }
    TimerSetTimeout(timer, ms, repeated);
    return timer;
}
