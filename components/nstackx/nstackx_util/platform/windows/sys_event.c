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
#include "nstackx_event.h"
#include "nstackx_log.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXEvent"

typedef struct {
    EventHandle handle;
    void *arg;
} EventInfo;

EventNode *SearchEventNode(const List *eventNodeChain, EpollDesc epollfd);

void CloseNodePipe(const EventNode *node)
{
    DisconnectNamedPipe(node->pipeFd[PIPE_IN]);
    CloseDesc(node->pipeFd[PIPE_OUT]);
    CloseDesc(node->pipeFd[PIPE_IN]);
}

static void EventProcessHandle(void *arg)
{
    int32_t ret;
    EventInfo event = {0};
    EpollTask *task = arg;
    EventNode *node = container_of(task, EventNode, task);
    IoContext *context = task->ptr;

    context->type = NSTACKX_PIPE_RECV;
    (void)memset_s(&context->overlap, sizeof(OVERLAPPED), 0, sizeof(OVERLAPPED));
    ret = ReadFile(node->pipeFd[PIPE_OUT], context->private, sizeof(EventInfo), NULL, &context->overlap);
    if (ret == 0 && GetLastError() != ERROR_IO_PENDING) {
        LOGE(TAG, "ReadFile failed %d", GetLastError());
    }
}


int32_t PostEvent(const List *eventNodeChain, EpollDesc epollfd, EventHandle handle, void *arg)
{
    int32_t ret;
    EventNode *node = NULL;
    EventInfo event = {
        .handle = handle,
        .arg = arg,
    };

    if (eventNodeChain == NULL || handle == NULL) {
        return NSTACKX_EINVAL;
    }

    node = SearchEventNode(eventNodeChain, epollfd);
    if (node == NULL) {
        LOGE(TAG, "Cannot find event node for %d", epollfd);
        return NSTACKX_EFAILED;
    }

    int num = 0;
    ret = WriteFile(node->pipeFd[PIPE_IN], &event, sizeof(event), &num, NULL);
    if (ret == 0 || num != sizeof(event)) {
        LOGE(TAG, "WriteFile failed fd %d, errno %d", node->pipeFd[PIPE_IN], GetLastError());
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}


void ClearEvent(const List *eventNodeChain, EpollDesc epollfd)
{
    EventNode *node = NULL;
    EventInfo event = {0};
    int32_t eventLen = (int32_t)sizeof(event);
    if (eventNodeChain == NULL) {
        LOGE(TAG, "eventNodeChain is null");
        return;
    }

    node = SearchEventNode(eventNodeChain, epollfd);
    if (node == NULL) {
        return;
    }

    int32_t ret = eventLen;
    while (ret == eventLen) {
        ret = -1;
        if (ret != eventLen) {
            break;
        }
        if (event.handle != NULL) {
            event.handle(event.arg);
        }
    }
}

#define PIPE_NAME_LEN 256
#define PIPE_BUFFER_SIZE 65536

static int32_t UniquePipeName(char *name, size_t size)
{
    if (snprintf_s(name, size, size - 1, "\\\\.\\pipe\\nstackx\\%lu", GetCurrentProcessId()) < 0) {
        LOGE(TAG, "snprintf_s error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CreateServerPipe(const char *name, EventNode *node)
{
    DWORD server_access = PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE | WRITE_DAC;
    node->pipeFd[PIPE_IN] = CreateNamedPipeA(name, server_access, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1,
        PIPE_BUFFER_SIZE, PIPE_BUFFER_SIZE, 0, NULL);
    if (node->pipeFd[PIPE_IN] == INVALID_HANDLE_VALUE) {
        LOGE(TAG, "CreateNamedPipeA failed %d", GetLastError());
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t CreateClientPipe(const char *name, EventNode *node)
{
    DWORD client_access = 0;
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;
    client_access |= GENERIC_READ | GENERIC_WRITE | FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES;
    node->pipeFd[PIPE_OUT] = CreateFileA(name, client_access, 0, &sa, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
    if (node->pipeFd[PIPE_OUT] == INVALID_HANDLE_VALUE) {
        LOGE(TAG, "CreateFileA failed %d", GetLastError());
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t CreateNonBlockPipe(EventNode *node)
{
    char name[PIPE_NAME_LEN] = {0};
    if (UniquePipeName(name, sizeof(name)) == NSTACKX_EFAILED) {
        LOGE(TAG, "UniquePipeName failed");
        return NSTACKX_EFAILED;
    }
    if (CreateServerPipe(name, node) == NSTACKX_EFAILED || CreateClientPipe(name, node) == NSTACKX_EFAILED) {
        goto L_ERR_FAILED;
    }

    if (!ConnectNamedPipe(node->pipeFd[PIPE_IN], NULL)) {
        if (GetLastError() != ERROR_PIPE_CONNECTED) {
            LOGE(TAG, "ConnectNamedPipe failed %d", GetLastError());
            goto L_ERR_CLOSED;
        }
    }
    return NSTACKX_EOK;
L_ERR_CLOSED:
    DisconnectNamedPipe(node->pipeFd[PIPE_IN]);
L_ERR_FAILED:
    if (node->pipeFd[PIPE_IN] != INVALID_PIPE_DESC) {
        CloseDesc(node->pipeFd[PIPE_IN]);
    }
    if (node->pipeFd[PIPE_OUT] != INVALID_PIPE_DESC) {
        CloseDesc(node->pipeFd[PIPE_OUT]);
    }
    return NSTACKX_EFAILED;
}

int32_t EventModuleInit(List *eventNodeChain, EpollDesc epollfd)
{
    List *pos = NULL;
    EventNode *node = NULL;
    if (eventNodeChain == NULL) {
        LOGE(TAG, "eventNodeChain is null");
        return NSTACKX_EINVAL;
    }
    LIST_FOR_EACH(pos, eventNodeChain) {
        node = (EventNode *)pos;
        if (node->epollfd == epollfd) {
            return NSTACKX_EOK;
        }
    }

    node = calloc(1, sizeof(EventNode));
    if (node == NULL) {
        return NSTACKX_ENOMEM;
    }

    if (CreateNonBlockPipe(node) != NSTACKX_EOK) {
        goto L_ERR_FAILED;
    }

    node->task.taskfd = node->pipeFd[PIPE_OUT];
    node->task.epollfd = epollfd;
    node->task.readHandle = EventProcessHandle;

    IoContext *ctx = malloc(sizeof(IoContext));
    if (ctx == NULL) {
        LOGE(TAG, "malloc failed");
        CloseNodePipe(node);
        goto L_ERR_FAILED;
    }
    ctx->private = malloc(sizeof(EventInfo));
    if (!ctx->private) {
        LOGE(TAG, "malloc failed");
        free(ctx);
        CloseNodePipe(node);
        goto L_ERR_FAILED;
    }
    node->task.ptr = ctx;
    node->epollfd = epollfd;
    if (RegisterEpollTask(&node->task, EPOLLIN) != NSTACKX_EOK) {
        LOGE(TAG, "RegisterEpollTask failed");
        free(ctx->private);
        free(ctx);
        CloseNodePipe(node);
        goto L_ERR_FAILED;
    }

    ListInsertTail(eventNodeChain, &(node->list));
    return NSTACKX_EOK;
L_ERR_FAILED:
    free(node);
    return NSTACKX_EFAILED;
}

void DeleteEventNode(EventNode *node)
{
    ListRemoveNode(&node->list);
    if (DeRegisterEpollTask(&node->task) != NSTACKX_EOK) {
        LOGE(TAG, "DeRegisterEpollTask failed");
    }
    CloseNodePipe(node);
    IoContext *ctx = node->task.ptr;
    free(ctx->private);
    free(ctx);
    free(node);
}
