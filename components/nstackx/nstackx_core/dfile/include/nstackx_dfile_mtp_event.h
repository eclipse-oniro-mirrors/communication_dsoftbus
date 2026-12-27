/*
 * Copyright (c) 2023~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_MTP_EVENT_H
#define NSTACKX_DFILE_MTP_EVENT_H

#ifdef DFILE_ADAPT_MTP
#include "nstackx_epoll.h"

typedef int32_t PipeDesc;
typedef void (*EventHandle)(void *arg);
typedef struct {
    EventHandle handle;
    void *arg;
} EventInfo;

typedef enum {
    TASK_TYPE_EVENT,
    TASK_TYPE_SOCKET,
    TASK_TYPE_DATA_PIPE,
    TASK_TYPE_DPA_CTRL_LISTEN_SOCKET,
    TASK_TYPE_DPA_CTRL_SOCKET,
    TASK_TYPE_DPA_DATA_LISTEN_SOCKET,
    TASK_TYPE_DPA_DATA_SOCKET, // tcp
    TASK_TYPE_URING,
} mtpEpollTaskType;

typedef struct {
    mtpEpollTaskType type;
    union {
        EpollTask task;
        uint32_t sockId;
    };
} mtpEpollTask;

typedef struct mtpEventNode {
    PipeDesc pipeFd[PIPE_FD_NUM];
    mtpEpollTask mtpTask;
} mtpEventNode;

typedef struct {
    List list;
    mtpEpollTask *task;
} mtpTaskList;

void HandleMtpEvent(struct epoll_event event, mtpEpollTask *task);
void DestroyMtpEventNode(mtpEventNode *node);
int32_t MtpPostEvent(mtpEventNode *node, EventHandle handle, void *arg);
mtpEventNode *CreateMtpEventNode(EpollDesc epollFd);
int32_t MtpAddALLTaskToList(struct epoll_event *events, int32_t nfds);
void MtpCleanTaskList(void);
List *MtpGetEpollTaskList(void);
void MtpDelTaskFromList(mtpEpollTask *task);
void MtpDeRegisterEpollTask(int32_t delFd, EpollDesc epollFd);

#endif
#endif