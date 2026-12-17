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

#include "nstackx_epoll.h"
#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_list.h"

#define TAG "nStackXEpoll"
#define MAX_EPOLL_SIZE 128
#define PRINT_RIGHT_MOVE 48

static __thread List g_epollTaskList;
static __thread bool g_isInitTaskList = false;

static void PrintTaskInfo(EpollTask *task)
{
    uint64_t taskAddress = (uint64_t)task;
    uint64_t readHandleAddress = (uint64_t)&task->readHandle;
    LOGI(TAG, "task: %02x******%06x, task->epollfd: %d, task->taskfd: %d, task->readHandle: %02x******%06x",
        (taskAddress >> PRINT_RIGHT_MOVE) & 0xff, taskAddress & 0xffffff, task->epollfd, task->taskfd,
        (readHandleAddress >> PRINT_RIGHT_MOVE) & 0xff, readHandleAddress & 0xffffff);
}

static TaskList *GetTaskFromList(EpollTask *task)
{
    if (ListIsEmpty(&g_epollTaskList)) {
        return NULL;
    }
    List *pos = NULL;
    TaskList *node = NULL;
    LIST_FOR_EACH(pos, &g_epollTaskList) {
        node = (TaskList *)pos;
        if (task == node->task) {
            break;
        }
    }
    return node;
}

static int32_t AddTaskToList(EpollTask *task)
{
    TaskList *taskList = calloc(1, sizeof(TaskList));
    if (taskList == NULL) {
        LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }
    taskList->task = task;
    ListInsertTail(&g_epollTaskList, &taskList->list);

    return NSTACKX_EOK;
}

static int32_t DelTaskFromList(EpollTask *task)
{
    TaskList *taskListCheck = GetTaskFromList(task);
    if (taskListCheck == NULL) {
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "task is exist in TaskList");
    taskListCheck->task = NULL;
    return NSTACKX_EOK;
}

static void CleanTaskList(void)
{
    while (!ListIsEmpty(&g_epollTaskList)) {
        List *pos = ListPopFront(&g_epollTaskList);
        free(pos);
    }
}

int32_t RefreshEpollTask(EpollTask *task, uint32_t events)
{
    struct epoll_event event;
    if (task == NULL) {
        return NSTACKX_EINVAL;
    }
    event.data.ptr = task;
    event.events = events;

    if (epoll_ctl(task->epollfd, EPOLL_CTL_MOD, task->taskfd, &event) < 0) {
        LOGE(TAG, "Refresh task failed: %d", errno);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t RegisterEpollTask(EpollTask *task, uint32_t events)
{
    struct epoll_event event;
    if (task == NULL) {
        return NSTACKX_EINVAL;
    }
    event.data.ptr = task;
    event.events = events;
    if (epoll_ctl(task->epollfd, EPOLL_CTL_ADD, task->taskfd, &event) < 0) {
        LOGE(TAG, "Register task failed: %d", errno);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t DeRegisterEpollTask(EpollTask *task)
{
    if (task == NULL) {
        return NSTACKX_EINVAL;
    }
    if (g_isInitTaskList == true && DelTaskFromList(task) == NSTACKX_EOK) {
        PrintTaskInfo(task);
    }
    if (epoll_ctl(task->epollfd, EPOLL_CTL_DEL, task->taskfd, NULL) < 0) {
        LOGE(TAG, "De-register task failed: %d", errno);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

EpollDesc CreateEpollDesc(void)
{
    return epoll_create(1);
}

static int32_t AddALLTaskToList(struct epoll_event *events, int32_t nfds)
{
    EpollTask *task = NULL;
    if (g_isInitTaskList == false) {
        ListInitHead(&g_epollTaskList);
        g_isInitTaskList = true;
    }
    for (int32_t i = 0; i < nfds; i++) {
        task = events[i].data.ptr;
        if (AddTaskToList(task) != NSTACKX_EOK) {
            CleanTaskList();
            LOGE(TAG, "AddTaskToList failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

int32_t EpollLoop(EpollDesc epollfd, int32_t timeout)
{
    int32_t i, nfds;
    EpollTask *task = NULL;
    struct epoll_event events[MAX_EPOLL_SIZE];

    nfds = epoll_wait(epollfd, events, MAX_EPOLL_SIZE, timeout);
    if (nfds < 0) {
        if (errno == EINTR) {
            LOGD(TAG, "epoll_wait EINTR");
            return NSTACKX_EINTR;
        }
        LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
        return NSTACKX_EFAILED;
    }
    if (AddALLTaskToList(events, nfds) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    i = 0;
    List *pos = NULL;
    TaskList *node = NULL;
    LIST_FOR_EACH(pos, &g_epollTaskList) {
        node = (TaskList *)pos;
        if (node->task == NULL) {
            LOGI(TAG, "node->task is NULL");
            i++;
            continue;
        }
        task = node->task;
        if (events[i].events & EPOLLIN) {
            if (task->readHandle != NULL) {
                task->readHandle(task);
            }
        }
        if (events[i].events & EPOLLOUT) {
            if (task->writeHandle != NULL) {
                task->writeHandle(task);
            }
        }
        i++;
    }
    CleanTaskList();
    return ((nfds > 0) ? nfds : NSTACKX_ETIMEOUT);
}
