/*
 * Copyright (c) 2025~2026 Huawei Device Co., Ltd.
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

#ifdef DFILE_ADAPT_MTP
#ifndef BUILD_FOR_WINDOWS

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_epoll.h"
#include "nstackx_dfile_mtp_event.h"

#define TAG "nStackXDFileMTPEvent"
static __thread List g_epollTaskList;
static __thread bool g_isInitTaskList = false;

void HandleMtpEvent(struct epoll_event event, mtpEpollTask *task)
{
    if (event.events & EPOLLIN) {
        if (task->task.readHandle != NULL) {
            task->task.readHandle(task);
        }
    }
    if (event.events & EPOLLOUT) {
        if (task->task.writeHandle != NULL) {
            task->task.writeHandle(task);
        }
    }
}

static void CloseNodePipe(mtpEventNode *node)
{
    CloseDesc(node->pipeFd[PIPE_OUT]);
    CloseDesc(node->pipeFd[PIPE_IN]);
}

static void ClearMtpEvent(mtpEventNode *node)
{
    EventInfo event = {0};
    int32_t eventLen = (int32_t)sizeof(event);

    int32_t ret = eventLen;
    while (ret == eventLen) {
        ret = (int32_t)read(node->pipeFd[PIPE_OUT], &event, sizeof(event));
        if (ret != eventLen) {
            break;
        }

        if (event.handle != NULL) {
            event.handle(event.arg);
        }
    }
}

void DestroyMtpEventNode(mtpEventNode *node)
{
    if (node == NULL) {
        return;
    }
    ClearMtpEvent(node);
    CloseNodePipe(node);
    free(node);
}

static int32_t MtpCreateNonBlockPipe(mtpEventNode *node)
{
    int32_t ret;
    int32_t i, flags;

    if (pipe(node->pipeFd) < 0) {
        LOGE(TAG, "create pipe error: %d", errno);
        return NSTACKX_EFAILED;
    }

    for (i = 0; i < PIPE_FD_NUM; i++) {
        flags = fcntl(node->pipeFd[i], F_GETFL, 0);
        if (flags < 0) {
            LOGE(TAG, "fcntl get flags failed: %d", errno);
            CloseNodePipe(node);
            return NSTACKX_EFAILED;
        }

        flags = (int32_t)((uint32_t)flags | O_NONBLOCK);
        ret = fcntl(node->pipeFd[i], F_SETFL, flags);
        if (ret < 0) {
            LOGE(TAG, "fcntl set flags to non-blocking failed: %d", errno);
            CloseNodePipe(node);
            return NSTACKX_EFAILED;
        }
    }
    LOGI(TAG, "MtpCreateNonBlockPipe success, outfd %d, infd %d", node->pipeFd[0], node->pipeFd[1]);
    return NSTACKX_EOK;
}

void MtpDeRegisterEpollTask(int32_t delFd, EpollDesc epollFd)
{
    if (epoll_ctl(epollFd, EPOLL_CTL_DEL, delFd, NULL) < 0) {
        LOGW(TAG, "De-register task fd: %d, failed: %d", delFd, errno);
    }
    LOGI(TAG, "De-register task fd: %d", delFd);
}

static int32_t MtpRegisterEpollTask(mtpEpollTask *mtpTtask, uint32_t events)
{
    struct epoll_event event;
    if (mtpTtask == NULL) {
        return NSTACKX_EINVAL;
    }
    event.data.ptr = mtpTtask;
    event.events = events;
    if (epoll_ctl(mtpTtask->task.epollfd, EPOLL_CTL_ADD, mtpTtask->task.taskfd, &event) < 0) {
        LOGE(TAG, "Register task failed: %d", errno);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static void MtpEventProcessHandle(void *arg)
{
    int32_t ret;
    EventInfo event = {0};
    mtpEpollTask *task = arg;
    mtpEventNode *node = container_of(task, mtpEventNode, mtpTask);

    ret = (int32_t)read(node->pipeFd[PIPE_OUT], &event, sizeof(event));
    if (ret != (int32_t)sizeof(event)) {
        LOGE(TAG, "failed to read from pipe: %d", GetErrno());
        return;
    }

    if (event.handle != NULL) {
        event.handle(event.arg);
    }
}

mtpEventNode *CreateMtpEventNode(EpollDesc epollFd)
{
    mtpEventNode *node = calloc(1, sizeof(mtpEventNode));
    if (node == NULL) {
        LOGE(TAG, "mtp calloc event node failed");
        return NULL;
    }

    if (MtpCreateNonBlockPipe(node) != NSTACKX_EOK) {
        goto L_ERR_FAILED;
    }

    node->mtpTask.task.taskfd = node->pipeFd[PIPE_OUT];
    node->mtpTask.task.epollfd = epollFd;
    node->mtpTask.task.readHandle = MtpEventProcessHandle;
    node->mtpTask.type = TASK_TYPE_EVENT;
    if (MtpRegisterEpollTask(&node->mtpTask, EPOLLIN) != NSTACKX_EOK) {
        LOGE(TAG, "RegisterEpollTask failed");
        CloseNodePipe(node);
        goto L_ERR_FAILED;
    }
    return node;
L_ERR_FAILED:
    free(node);
    return NULL;
}

int32_t MtpPostEvent(mtpEventNode *node, EventHandle handle, void *arg)
{
    EventInfo event = {
        .handle = handle,
        .arg = arg,
    };

    int32_t ret = (int32_t)write(node->pipeFd[PIPE_IN], &event, sizeof(event));
    if (ret != (int32_t)sizeof(event)) {
        LOGE(TAG, "failed to write to pipe fd %d errno: %d", node->pipeFd[PIPE_IN], errno);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

void MtpCleanTaskList(void)
{
    while (!ListIsEmpty(&g_epollTaskList)) {
        List *pos = ListPopFront(&g_epollTaskList);
        free(pos);
    }
}

static int32_t MtpAddTaskToList(mtpEpollTask *task)
{
    mtpTaskList *taskList = calloc(1, sizeof(mtpTaskList));
    if (taskList == NULL) {
        LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }
    taskList->task = task;
    ListInsertTail(&g_epollTaskList, &taskList->list);

    return NSTACKX_EOK;
}

int32_t MtpAddALLTaskToList(struct epoll_event *events, int32_t nfds)
{
    mtpEpollTask *task = NULL;
    if (g_isInitTaskList == false) {
        ListInitHead(&g_epollTaskList);
        g_isInitTaskList = true;
    }
    for (int32_t i = 0; i < nfds; i++) {
        task = events[i].data.ptr;
        if (MtpAddTaskToList(task) != NSTACKX_EOK) {
            MtpCleanTaskList();
            LOGE(TAG, "MtpAddTaskToList failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

void MtpDelTaskFromList(mtpEpollTask *task)
{
    if (task == NULL || g_isInitTaskList != true || ListIsEmpty(&g_epollTaskList)) {
        return;
    }
    List *pos = NULL;
    mtpTaskList *node = NULL;
    LIST_FOR_EACH(pos, &g_epollTaskList) {
        node = (mtpTaskList *)pos;
        if (task == node->task) {
            node->task = NULL;
        }
    }
}

List *MtpGetEpollTaskList(void)
{
    return &g_epollTaskList;
}
#endif
#endif