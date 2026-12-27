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

#ifdef DFILE_ADAPT_MTP
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <sys/eventfd.h>
#include <fcntl.h>
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "nstackx_dfile_mtp_dpa.h"
#include "securec.h"

#define TAG "nStackXDFileMTP"
#define DFILE_MTP_SOCKET_MSG_SIZE 8000
#define DFILE_MTP_SEND_THREAD0_NAME "dfile_mtp_send0"
#define DFILE_MTP_SEND_THREAD1_NAME "dfile_mtp_send1"
#define MTP_MP_DATA_PIPE_SIZE (1024 * 1024)

static void GetMtpSocketBufSize(SocketDesc fd)
{
    int32_t ret;
    int32_t bufSize;
    socklen_t optLen = sizeof(bufSize);

    ret = getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &bufSize, &optLen);
    if (ret < 0) {
        DFILE_LOGE(TAG, "getsockopt SO_SNDBUF fail");
        return;
    }
    DFILE_LOGD(TAG, "SO_SNDBUF = %d", bufSize);

    ret = getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &bufSize, &optLen);
    if (ret < 0) {
        DFILE_LOGE(TAG, "getsockopt SO_RCVBUF fail");
        return;
    }
    DFILE_LOGD(TAG, "SO_RCVBUF = %d", bufSize);
}

void CloseMtpSocket(MtpSocket *mtpSocket)
{
    if (mtpSocket == NULL) {
        return;
    }
    if (mtpSocket->sockTask != NULL) {
        MtpDelTaskFromList(mtpSocket->sockTask);
        free(mtpSocket->sockTask);
        mtpSocket->sockTask = NULL;
    }
    CloseSocketInner(mtpSocket->sockfd);
    mtpSocket->sockfd = INVALID_SOCKET;
    free(mtpSocket);
}

#if !defined(NSTACKX_WITH_LITEOS) && !defined(WIN32)
static void MtpUsr2SigHandle(int sig, siginfo_t *si, void *ctx)
{
    (void)sig;
    (void)si;
    (void)ctx;
}
#endif

void MtpThreadSetSigusr2(void)
{
#if !defined(NSTACKX_WITH_LITEOS) && !defined(BUILD_FOR_WINDOWS)
    sigset_t signalSet;
    sigemptyset(&signalSet);
    sigaddset(&signalSet, SIGUSR2);
    (void)pthread_sigmask(SIG_UNBLOCK, &signalSet, NULL);
    struct sigaction sa;
    (void)memset_s(&sa, sizeof(sa), 0, sizeof(sa));
    sa.sa_sigaction = MtpUsr2SigHandle;
    (void)sigaction(SIGUSR2, &sa, NULL);
    (void)signal(SIGPIPE, SIG_IGN);
#endif
}

#define MTP_CHECK_MAX_CORE 7
#define MTP_SKIP_IDLE 3
#define CPU_STAT_MAX_SIZE 256
uint64_t GetCpuCount(void)
{
    int fd = open("/proc/stat", O_RDONLY, 0);
    if (fd < 0) {
        DFILE_LOGE(TAG, "open failed");
        return 0;
    }

    uint32_t stats[MTP_CHECK_MAX_CORE];
    char statsStr[CPU_STAT_MAX_SIZE];
    ssize_t len = read(fd, statsStr, sizeof(statsStr));
    close(fd);
    if (len <= 0) {
        DFILE_LOGE(TAG, "read failed");
        return 0;
    }
    statsStr[CPU_STAT_MAX_SIZE - 1] = '\0';
    int cnt = sscanf_s(statsStr, "cpu %u %u %u %u %u %u %u", &stats[0], &stats[1], &stats[2], &stats[3],
        &stats[4], &stats[5], &stats[6]);
    if (cnt < MTP_CHECK_MAX_CORE) {
        DFILE_LOGE(TAG, "sscanf failed");
        return 0;
    }

    uint64_t sum = 0;
    for (int i = 0; i < MTP_CHECK_MAX_CORE; i++) {
        /* skip idle */
        if (i == MTP_SKIP_IDLE) {
            continue;
        }
        sum += stats[i];
    }
    return sum;
}

void SetMtpKeepAlive(SocketDesc fd)
{
    int32_t optval = KEEP_ALIVE_IDLE;
    if (setsockopt(fd, SOL_MTP, MTP_KEEPIDLE, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set MTP_KEEPIDLE failed");
    } else {
        DFILE_LOGI(TAG, "set MTP_KEEPIDLE = %d success", optval);
    }
}

int32_t SetMtpSocketMsgSize(SocketDesc fd)
{
    int msgSize = DFILE_MTP_SOCKET_MSG_SIZE;
    int ret = setsockopt(fd, SOL_MTP, MTP_MAX_MSG_SIZE, &msgSize, sizeof(msgSize));
    if (ret < 0) {
        DFILE_LOGE(TAG, "setsockopt MTP_MAX_MSG_SIZE failed ,ret:%d, errno:%d", ret, errno);
        return NSTACKX_EFAILED;
    }
    GetMtpSocketBufSize(fd);
    return NSTACKX_EOK;
}


int32_t AddSocketToSendThread(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession == NULL || sockId >= NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGE(TAG, "sockId: %u", sockId);
        return NSTACKX_EINVAL;
    }
    MtpSocket *socket = mtpSession->mtpSocket[sockId];
    struct epoll_event ev;
    ev.data.ptr = (void *)socket->sockTask;
    ev.events = 0;
    DFILE_LOGI(TAG, "epollfd: %d, sockfd: %d", mtpSession->onlySendInfo[sockId].epollFd, socket->sockfd);

    if (epoll_ctl(mtpSession->onlySendInfo[sockId].epollFd, EPOLL_CTL_ADD, socket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId, socket->sockfd, errno);
        return NSTACKX_EFAILED;
    }
    if (mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRELESS && mtpSession->dpaCtx != NULL &&
        mtpSession->dpaCtx->isNeedAddToEpoll) {
        if (AddDpaSocketToEpoll(mtpSession->onlySendInfo[sockId].epollFd,
            &mtpSession->dpaCtx->dpaSock, TASK_TYPE_DPA_DATA_SOCKET, 0) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "dpa socket add to epoll failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

void PostWakeUpTransferThead(void *arg)
{
    MtpOnlySendThreadCtx *mtpOnlySendThreadCtx = (MtpOnlySendThreadCtx *)arg;
    MtpSession *mtpSession = mtpOnlySendThreadCtx->mtpSession;
    uint8_t sockId = mtpOnlySendThreadCtx->sockId;
    mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_TRUE;
    mtpSession->epollTimeOut = 0;
#ifdef ENABLE_IOURING
    if (mtpSession->mtpTransferTask != NULL && mtpSession->dFileSession->isMultiPathMtpV2) {
        MtpTransferTask *mtpTransferTask = mtpSession->mtpTransferTask;
        if (mtpTransferTask->isTransferDone && !mtpTransferTask->mtpSession->isDpaEnable &&
            mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp &&
            CheckTwoLinkWork(mtpTransferTask) && !mtpTransferTask->hasPostTailBlockEvent) {
            int32_t bufferCnt0 = LfQueueGetCnt(&mtpSession->freeQueueBuffers[0]);
            int32_t bufferCnt1 = LfQueueGetCnt(&mtpSession->freeQueueBuffers[1]);
            if (mtpSession->usbType == DFILE_USB3) {
                DFILE_LOGI(TAG, "use usb3 to fastretry send");
                uint8_t wireLessId = (mtpSession->USBSockId + 1) % NSTACKX_MULTI_PATH_NUM;
                mtpTransferTask->mtpSession->needToSwapList[wireLessId] = NSTACKX_TRUE;
                PostToClearSendInfoByTailBlock(mtpTransferTask, wireLessId);
            } else {
                if (bufferCnt0 != 0 && bufferCnt1 == 0) {
                    DFILE_LOGI(TAG, "needToSwapList bufferCnt0: %d, bufferCnt1: %d", bufferCnt0, bufferCnt1);
                    mtpTransferTask->mtpSession->needToSwapList[0] = NSTACKX_TRUE;
                    PostToClearSendInfoByTailBlock(mtpTransferTask, 0);
                } else if (bufferCnt0 == 0 && bufferCnt1 != 0) {
                    DFILE_LOGI(TAG, "needToSwapList bufferCnt0: %d, bufferCnt1: %d", bufferCnt0, bufferCnt1);
                    mtpTransferTask->mtpSession->needToSwapList[1] = NSTACKX_TRUE;
                    PostToClearSendInfoByTailBlock(mtpTransferTask, 1);
                }
            }
        }
    }
#endif
    NSTACKX_ATOM_FETCH_DEC(&mtpSession->posingWakeUpTransfer);
}

static void ModMtpDpaTcpSocketEpollEvents(MtpSession *mtpSession, EpollDesc epollFd, __poll_t events)
{
    struct epoll_event ev;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        ev.events = events;
        ev.data.ptr = (void *)mtpSession->dpaCtx->dpaSock.sockTask;
        if (epoll_ctl(epollFd, EPOLL_CTL_MOD, mtpSession->dpaCtx->dpaSock.socket->sockfd, &ev) != 0) {
            DFILE_LOGE(TAG, "epoll_ctl failed: fd %d, errno %d", mtpSession->dpaCtx->dpaSock.socket->sockfd, errno);
        }
    }
}

int32_t CheckSocketEventError(uint32_t eventFlags, uint8_t sockId)
{
    if (eventFlags & (EPOLLHUP | EPOLLERR)) {
        DFILE_LOGE(TAG, "Socket error detected on path %d, eventFlags: %u, error: %d", sockId, eventFlags, errno);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpDpaTcpSocketSend(MtpSession *mtpSession, Buffer *buff, uint8_t sockId)
{
    uint8_t *buffer = buff->data;
    size_t length = (size_t)buff->size;
    int32_t sendLen = (int32_t)mtpSession->onlySendInfo[sockId].hasSent;
    int32_t ret = NSTACKX_EAGAIN;
    while (sendLen < (int32_t)length) {
        ret = (int32_t)send(mtpSession->dpaCtx->dpaSock.socket->sockfd, buffer + sendLen, length - (size_t)sendLen, 0);
        if (ret == 0) {
            ret = NSTACKX_PEER_CLOSE;
            break;
        }
        if (ret < 0) {
            ret = CheckSocketError();
            break;
        }
        sendLen += ret;
    }
    if (sendLen == buff->size) {
        mtpSession->onlySendInfo[sockId].hasSent = 0;
        ret = NSTACKX_EOK;
    } else {
        mtpSession->onlySendInfo[sockId].hasSent = (uint32_t)sendLen;
    }
    return ret;
}

static int32_t SocketSendData(MtpSession *mtpSession, uint8_t sockId, Buffer *buffer)
{
    if (buffer->isDpaSocketData) {
        int32_t ret = MtpDpaTcpSocketSend(mtpSession, buffer, sockId);
        return ret;
    } else {
        return MtpSocketSend(mtpSession, mtpSession->mtpSocket[sockId]->sockfd, buffer->data,
                            buffer->size, mtpSession->msgSize);
    }
}

int32_t RecordSendInfo(MtpSession *mtpSession,
    uint16_t sockId, uint16_t fileId, uint32_t seq, int dataLen, uint16_t transId)
{
    FileDataPacket *packet = (FileDataPacket *)malloc(sizeof(FileDataPacket));
    if (packet == NULL) {
        DFILE_LOGE(TAG, "malloc packet failed");
        return NSTACKX_ENOMEM;
    }
    packet->fileId = fileId;
    packet->blockSequence = seq;
    packet->dataLen = (uint32_t)dataLen;
    packet->transId = transId;
    ListInsertTail(&mtpSession->mtpSendInfoList[sockId], &packet->list);
    mtpSession->SendInfoLastPacket[sockId].fileId = fileId;
    mtpSession->SendInfoLastPacket[sockId].blockSequence = seq;
    mtpSession->SendInfoLastPacket[sockId].dataLen = (uint32_t)dataLen;
    mtpSession->SendInfoLastPacket[sockId].transId = transId;
    return NSTACKX_EOK;
}

void SendPostErrorToTransferThead(void *arg)
{
    MtpOnlySendThreadCtx *mtpOnlySendThreadCtx = (MtpOnlySendThreadCtx *)arg;
    MtpSession *mtpSession = mtpOnlySendThreadCtx->mtpSession;
    uint8_t sockId = mtpOnlySendThreadCtx->sockId;
    mtpSession->handleSockFailFlags |= (1u << sockId);
    DFILE_LOGI(TAG, "sockId: %u, flags: %u", sockId, mtpSession->handleSockFailFlags);
}

void PostErrorToSendThead(void *arg)
{
    (void)arg;
}

static void SendThreadBindCore(const MtpSession *mtpSession, uint8_t sockId)
{
    DFILE_LOGI(TAG, "sockId=%d start", sockId);
    if (mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRED) {
        SetThreadName(DFILE_MTP_SEND_THREAD0_NAME);
        if (mtpSession->cpuStartIdx != -1) {
            int32_t cpuArray[] = {mtpSession->cpuStartIdx + 2};
            size_t len = sizeof(cpuArray) / sizeof(cpuArray[0]);
            BindMtpTransferThreadToTargetCpu(cpuArray, len);
        }
    } else {
        SetThreadName(DFILE_MTP_SEND_THREAD1_NAME);
        if (mtpSession->cpuStartIdx != -1) {
            int32_t cpuArray[] = {mtpSession->cpuStartIdx + 3};
            size_t len = sizeof(cpuArray) / sizeof(cpuArray[0]);
            BindMtpTransferThreadToTargetCpu(cpuArray, len);
        }
    }
}

static bool CheckAckExist(MtpSession *mtpSession, int sockId, uint16_t maxFileId,
    uint32_t maxBlockSequence)
{
    List *pos = NULL;
    List *tmp = NULL;
    FileDataPacket *packet = NULL;
    List *mtpPacketList = &mtpSession->mtpSendInfoList[sockId];
    if (mtpSession->dFileSession->isMultiPathMtpV2) {
        LIST_FOR_EACH_SAFE(pos, tmp, mtpPacketList)
        {
            packet = (FileDataPacket *)pos;
            if (packet->fileId == maxFileId && packet->blockSequence == maxBlockSequence) {
                return true;
            }
        }
    }
    return false;
}

void ClearMtpMpAckList(MtpSession *mtpSession, int sockId, uint16_t maxFileId,
    uint32_t maxBlockSequence, uint8_t isError, uint16_t transId)
{
    List *pos = NULL;
    List *tmp = NULL;
    FileDataPacket *packet = NULL;
    List *mtpPacketList = &mtpSession->mtpSendInfoList[sockId];
    // can't known normal or error case in the ack, retry first file first seq again is ok
    if (maxFileId == 1 && maxBlockSequence == 0 && isError) {
        return;
    }
    if (mtpSession->dFileSession->isMultiPathMtpV2) {
        if (CheckAckExist(mtpSession, sockId, maxFileId, maxBlockSequence)) {
            LIST_FOR_EACH_SAFE(pos, tmp, mtpPacketList)
            {
                packet = (FileDataPacket *)pos;
                ListRemoveNode(pos);
                if (packet->transId < transId) {
                    free(pos);
                    continue;
                }
                if (packet->transId == transId && packet->fileId == maxFileId &&
                    packet->blockSequence == maxBlockSequence) {
                    free(pos);
                    break;
                }
                free(pos);
            }
        }
    } else {
        LIST_FOR_EACH_SAFE(pos, tmp, mtpPacketList)
        {
            packet = (FileDataPacket *)pos;
            if (packet->fileId < maxFileId || packet->transId < transId ||
                (packet->fileId == maxFileId && packet->blockSequence <= maxBlockSequence)) {
                ListRemoveNode(pos);
                free(pos);
            } else {
                break;
            }
        }
    }
}

static int32_t ProcessMtpSendThreadEvents(MtpSession *mtpSession, uint8_t sockId, struct epoll_event *events)
{
    int32_t ret = NSTACKX_EAGAIN;
    int32_t i = 0;
    List *pos = NULL;
    mtpTaskList *node = NULL;
    mtpEpollTask *task = NULL;
    List *taskList = MtpGetEpollTaskList();
    bool hasPrint = NSTACKX_FALSE;
    LIST_FOR_EACH(pos, taskList) {
        if (!mtpSession->onlySendInfo[sockId].isValid) {
            DFILE_LOGE(TAG, "sockid: %u: isvalid: %d", sockId, mtpSession->onlySendInfo[sockId].isValid);
            ret = NSTACKX_EOK;
            break;
        }
        node = (mtpTaskList *)pos;
        if (node->task == NULL) {
            LOGI(TAG, "node->task is NULL");
            i++;
            continue;
        }
        task = node->task;
        if (mtpSession->canPrintLog[sockId]) {
            LOGI(TAG, "task->type: %d, outevent: %d", task->type, mtpSession->onlySendInfo[sockId].epollOutType);
            hasPrint = NSTACKX_TRUE;
        }
        if (task->type == TASK_TYPE_EVENT) {
            HandleMtpEvent(events[i], task);
        }
#ifdef ENABLE_IOURING
        if (task->type == TASK_TYPE_SOCKET || task->type == TASK_TYPE_DPA_DATA_SOCKET
            || task->type == TASK_TYPE_URING) {
            ret = ProcessPacketListByUring(mtpSession, sockId, events[i].events, task->type);
            if (ret != NSTACKX_EAGAIN) {
                break;
            }
        }
#endif
        if (task->type == TASK_TYPE_DATA_PIPE ||
            task->type == TASK_TYPE_SOCKET || task->type == TASK_TYPE_DPA_DATA_SOCKET) {
            ret = ProcessPacketList(mtpSession, sockId, events[i].events);
            if (ret != NSTACKX_EAGAIN) {
                break;
            }
        }
    }
    if (hasPrint) {
        mtpSession->canPrintLog[sockId] = NSTACKX_FALSE;
    }
    return ret;
}

static void PostErrorToTransfer(MtpSession *mtpSession, uint8_t sockId, int32_t ret)
{
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    DFILE_LOGI(TAG, "ret: %d, isTransferThreadWorking: %d, mtpMpPathStatus: %d",
        ret, mtpSession->isTransferThreadWorking,
        NSTACKX_ATOM_FETCH(&mtpSession->dFileSession->mtpMpPathStatus[sockId]));
    if (ret != NSTACKX_EOK && mtpSession->isTransferThreadWorking &&
        NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
            &expectVal, MTP_MP_PATH_DELETING)) {
        if (MtpPostEvent(mtpSession->node, SendPostErrorToTransferThead,
            &mtpSession->onlySendThreadCtx[sockId]) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "PostErrorToTransfer fail");
            expectVal = MTP_MP_PATH_DELETING;
            NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
                &expectVal, MTP_MP_PATH_WORKING);
        }
    }
    if (sockId == 0 && ret < 0 && ret != NSTACKX_EAGAIN) {
        PostFatalEvent(mtpSession->dFileSession, ret);
    }
}

void *DFileMtpOnlySenderHandle(void *arg)
{
    MtpOnlySendThreadCtx *mtpOnlySendThreadCtx = (MtpOnlySendThreadCtx *)arg;
    MtpSession *mtpSession = mtpOnlySendThreadCtx->mtpSession;
    uint8_t sockId = mtpOnlySendThreadCtx->sockId;
    SendThreadBindCore(mtpSession, sockId);
    struct epoll_event events[MAX_EPOLL_SIZE];
    int ret = NSTACKX_EOK;
    int exit = NSTACKX_FALSE;
    while (!MtpSessionCheckCloseFlag(mtpSession) && mtpSession->onlySendInfo[sockId].isValid && !exit) {
        int nfds = epoll_wait(mtpSession->onlySendInfo[sockId].epollFd, events, MAX_EPOLL_SIZE,
            mtpSession->onlySendInfo[sockId].epollTimeOut);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            ret = NSTACKX_EFAILED;
            break;
        }
        ret = MtpAddALLTaskToList(events, nfds);
        if (ret != NSTACKX_EOK) {
            break;
        }
        ret = ProcessMtpSendThreadEvents(mtpSession, sockId, events);
        MtpCleanTaskList();
        if (ret != NSTACKX_EAGAIN) {
            exit = NSTACKX_TRUE;
        }
    }
#ifdef ENABLE_IOURING
    if (mtpSession->onlySendInfo[sockId].isBufferRetry) {
        Buffer *buffer = mtpSession->onlySendInfo[sockId].buffer;
        FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
        if (!buffer->isDpaSocketData && RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
            ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
            ntohs(fileLargeDataFrame->header.transId)) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "RecordSendInfo failed errno: %d", errno);
        }
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
        mtpSession->onlySendInfo[sockId].isBufferRetry = NSTACKX_FALSE;
    }
#endif
    DFILE_LOGI(TAG, "send epoll out: %d", sockId);
    PostErrorToTransfer(mtpSession, sockId, ret);
    DFILE_LOGI(TAG, "DFileMtpOnlySenderHandle id: %d exit, ret: %d", sockId, ret);
    return NULL;
}

static int32_t AddDataPipeToSendEpoll(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->dataPipe[sockId].task;
    ev.events = EPOLLIN;
    if (epoll_ctl(info->epollFd, EPOLL_CTL_ADD, mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], errno);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "AddDataPipeToSendEpoll id: %d", sockId);
    return NSTACKX_EOK;
}

int32_t CreateMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    info->epollFd = CreateEpollDesc();

    if (!IsEpollDescValid(info->epollFd)) {
        DFILE_LOGE(TAG, "dfile mtp sender[%d] epoll create failed", sockId);
            return NSTACKX_EFAILED;
    }

    mtpEventNode *node = CreateMtpEventNode(info->epollFd);
    DFILE_LOGI(TAG, "CreateMtpEventNode info.epollFd [%d]", info->epollFd);

    if (node == NULL) {
        DFILE_LOGE(TAG, "mtp create mtp sender[%d] event node failed", sockId);
        goto FREE_EPOLL;
    }
    info->node = node;
    if (AddSocketToSendThread(mtpSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddSocketToSendThread failed");
        goto FREE_EPOLL_NODE;
    }
    if (AddDataPipeToSendEpoll(mtpSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddDataPipeToSendEpoll failed");
        goto FREE_EPOLL_NODE;
    }
#ifdef ENABLE_IOURING
    if (AddUringToSendEpoll(mtpSession, sockId, info->epollFd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddDataPipeToSendEpoll failed");
        goto FREE_EPOLL_NODE;
    }
#endif
    info->epollTimeOut = -1;
    info->canPostData = NSTACKX_TRUE;
    info->isValid = NSTACKX_TRUE;
    info->isResourceVaild = NSTACKX_TRUE;
    info->isBufferRetry = NSTACKX_FALSE;
    info->epollOutType = EPOLL_OUT_NONE_SOCKET;
    info->sendDoneBufferId = 0;
    MtpOnlySendThreadCtx *mtpOnlySendThreadCtx = &mtpSession->onlySendThreadCtx[sockId];
    mtpOnlySendThreadCtx->mtpSession = mtpSession;
    mtpOnlySendThreadCtx->sockId = sockId;
    int ret = PthreadCreate(&(info->tid), NULL, DFileMtpOnlySenderHandle, mtpOnlySendThreadCtx);
    if (ret != 0) {
        info->isValid = NSTACKX_FALSE;
        DFILE_LOGE(TAG, "Create mtp only sender[%d] thread failed, ret %d", sockId, ret);
        goto FREE_EPOLL_NODE;
    }
    return NSTACKX_EOK;
// epoll will del in close socket fd
FREE_EPOLL_NODE:
    DestroyMtpEventNode(info->node);
    info->node = NULL;
FREE_EPOLL:
    CloseEpollDesc(info->epollFd);
    info->epollFd = INVALID_EPOLL_DESC;
    info->canPostData = NSTACKX_FALSE;
    info->isValid = NSTACKX_FALSE;
    info->isResourceVaild = NSTACKX_FALSE;
    return NSTACKX_EFAILED;
}

void StopMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    if (!(mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT && mtpSession->dFileSession->isMultiPathMtp &&
        info->isValid && info->tid != INVALID_TID)) {
        return;
    }
    DFILE_LOGI(TAG, "DestroyMtpOnlySendThread IN");
    info->isValid = NSTACKX_FALSE;
    (void)MtpPostEvent(mtpSession->onlySendInfo[sockId].node,
        PostErrorToSendThead, &mtpSession->onlySendThreadCtx[sockId]);
    PthreadJoin(info->tid, NULL);
    info->tid = INVALID_TID;
    DFILE_LOGI(TAG, "DestroyMtpOnlySendThread OUT");
}

void ClearMtpOnlySendThreadResource(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    if (!(mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT && mtpSession->dFileSession->isMultiPathMtp &&
        info->isResourceVaild)) {
        return;
    }
    DestroyMtpEventNode(info->node);
    info->node = NULL;
    DFILE_LOGI(TAG, "info->epollFd:%d, sockid:%u", info->epollFd, sockId);

    CloseEpollDesc(info->epollFd);
    info->epollFd = INVALID_EPOLL_DESC;
#ifndef ENABLE_IOURING
    ClearMtpDataPipe(mtpSession, sockId);
    LfQueueReset(&mtpSession->freeQueueBuffers[sockId]);
#endif
    info->isResourceVaild = NSTACKX_FALSE;
}

void DestroyMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId)
{
    StopMtpOnlySendThread(mtpSession, sockId);
    ClearMtpOnlySendThreadResource(mtpSession, sockId);
}
/* ==================== Buffer Pool ==================== */
int32_t BufferInit(Buffer *buf, int bufferSize, int32_t id)
{
    buf->data = malloc(bufferSize);
    if (!buf->data) {
        return NSTACKX_ENOMEM;
    }
    buf->size = 0;
    buf->bufferId = id;
    return NSTACKX_EOK;
}

void BufferDestroy(Buffer *buf)
{
    if (buf->data) {
        free(buf->data);
        buf->data = NULL;
    }
}

/* ==================== LockFree Queue ==================== */
int32_t LfQueueInit(LockFreeQueue *queue, int32_t capacity, int32_t bufferSize)
{
    NSTACKX_ATOM_SET(&queue->front, 0);
    NSTACKX_ATOM_SET(&queue->rear, 0);
    NSTACKX_ATOM_SET(&queue->cnt, 0);
    queue->readyIndex = -1;
    for (int i = 0; i < capacity; i++) {
        if (BufferInit(&queue->queue[i], bufferSize, i) < 0) {
            for (int j = 0; j < i; j++) {
                BufferDestroy(&queue->queue[j]);
            }
            return NSTACKX_EFAILED;
        }
        queue->workQueue[i] = (uint8_t)i;
    }
    queue->capacity = capacity;
    return NSTACKX_EOK;
}

void LfQueueDestroy(LockFreeQueue *queue)
{
    if (!queue || queue->capacity == 0) {
        return;
    }
    for (int j = 0; j < queue->capacity; j++) {
        BufferDestroy(&queue->queue[j]);
    }
    queue->capacity = 0;
}

void LfQueueGetRear(LockFreeQueue *queue, Buffer **buf)
{
    int current_rear = NSTACKX_ATOM_FETCH(&queue->rear);
    int current_front = NSTACKX_ATOM_FETCH(&queue->front);
    // 检查是否满
    if (((current_rear + 1) & QUEUE_MAX_MASK) == current_front) {
        return;
    }
    *buf = &queue->queue[queue->workQueue[current_rear]];
}

void LfQueueUpdateRear(LockFreeQueue *queue)
{
    int current_rear = NSTACKX_ATOM_FETCH(&queue->rear);
    // 更新 rear (默认 seq_cst，保证数据先写入，指针后更新)
    (void)NSTACKX_ATOM_FETCH_INC(&queue->cnt);
    NSTACKX_ATOM_SET(&queue->rear, (current_rear + 1) & QUEUE_MAX_MASK);
}

void LfQueueReset(LockFreeQueue *queue)
{
    NSTACKX_ATOM_SET(&queue->front, 0);
    NSTACKX_ATOM_SET(&queue->rear, 0);
    NSTACKX_ATOM_SET(&queue->cnt, 0);
    queue->readyIndex = -1;
    for (int i = 0; i < queue->capacity; i++) {
        queue->queue[i].size = 0;
        queue->queue[i].isDpaSocketData = NSTACKX_FALSE;
        queue->workQueue[i] = (uint8_t)i;
    }
}

void LfQueueGetFront(LockFreeQueue *queue, Buffer **buf)
{
    int current_front = NSTACKX_ATOM_FETCH(&queue->front);
    int current_rear = NSTACKX_ATOM_FETCH(&queue->rear);
    if (current_front == current_rear) {
        return;
    }
    *buf = &(queue->queue[queue->workQueue[current_front]]);
}

void LfQueueUpdateFront(LockFreeQueue *queue, uint8_t id)
{
    int current_front = NSTACKX_ATOM_FETCH(&queue->front);
    // 更新 rear (默认 seq_cst，保证数据先写入，指针后更新)
    queue->workQueue[current_front] = id;
    (void)NSTACKX_ATOM_FETCH_DEC(&queue->cnt);
    NSTACKX_ATOM_SET(&queue->front, (current_front + 1) & QUEUE_MAX_MASK);
}

int32_t LfQueueGetCnt(LockFreeQueue *queue)
{
    return NSTACKX_ATOM_FETCH(&queue->cnt);
}

void MtpMpCloseDataPipe(MtpSession *mtpSession, uint8_t sockId)
{
    // 目前只放内存池，内存池有单独的销毁流程，无需清理管道残留内容
    if (mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT] != INVALID_PIPE_DESC) {
        LOGE(TAG, "PIPE_OUT fd %d sockId: %d", mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], sockId);
        close(mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT]);
        mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT] = INVALID_PIPE_DESC;
    }
    if (mtpSession->dataPipe[sockId].pipeFd[PIPE_IN] != INVALID_PIPE_DESC) {
        LOGE(TAG, "PIPE_IN fd %d sockId: %d", mtpSession->dataPipe[sockId].pipeFd[PIPE_IN], sockId);
        close(mtpSession->dataPipe[sockId].pipeFd[PIPE_IN]);
        mtpSession->dataPipe[sockId].pipeFd[PIPE_IN] = INVALID_PIPE_DESC;
    }
}

void MtpMpDestroyDataPipe(MtpSession *mtpSession, uint8_t sockId)
{
    MtpMpCloseDataPipe(mtpSession, sockId);
    if (mtpSession->dataPipe[sockId].task != NULL) {
        free(mtpSession->dataPipe[sockId].task);
        mtpSession->dataPipe[sockId].task = NULL;
    }
}

int32_t MtpMpWriteDataPipe(MtpSession *mtpSession, uint8_t sockId, uint8_t idx)
{
    int32_t ret = (int32_t)write(mtpSession->dataPipe[sockId].pipeFd[PIPE_IN], &idx, 1);
    if (ret != 1) {
        LOGE(TAG, "failed to write to pipe fd %d errno: %d", mtpSession->dataPipe[sockId].pipeFd[PIPE_IN], errno);
        return NSTACKX_EFAILED;
    }
    NSTACKX_ATOM_FETCH_INC(&mtpSession->dataPipe[sockId].inPipeCnt);
    return NSTACKX_EOK;
}

int32_t MtpMpReadDataPipe(MtpSession *mtpSession, uint8_t sockId, Buffer **buffer)
{
    uint8_t idx;
    int32_t ret = NSTACKX_EOK;
    do {
        ret = read(mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], &idx, 1);
    } while (ret < 0 && errno == EINTR && !MtpSessionCheckCloseFlag(mtpSession));

    if (ret != 1 || idx >= mtpSession->freeQueueBuffers[sockId].capacity) {
        if (errno != EAGAIN) {
            LOGE(TAG, "failed to read from pipe fd %d errno: %d", mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], errno);
        }
        return NSTACKX_EFAILED;
    }
    *buffer = &mtpSession->freeQueueBuffers[sockId].queue[idx];
    NSTACKX_ATOM_FETCH_DEC(&mtpSession->dataPipe[sockId].inPipeCnt);
    return NSTACKX_EOK;
}

void ClearMtpDataPipe(MtpSession *mtpSession, uint8_t sockId)
{
    Buffer buffer = {0};
    Buffer *bufferPtr = &buffer;

    int32_t ret = NSTACKX_EOK;
    while (ret == NSTACKX_EOK) {
        ret = MtpMpReadDataPipe(mtpSession, sockId, &bufferPtr);
    }
}

static int32_t MtpMpInitDataPipeInner(MtpSession *mtpSession, uint8_t sockId)
{
    int32_t i = 0;
    int32_t flags = 0;
    if (pipe(mtpSession->dataPipe[sockId].pipeFd) < 0) {
        DFILE_LOGE(TAG, "create data pipe failed, errno: %d", errno);
        return NSTACKX_EFAILED;
    }

    int32_t ret = fcntl(mtpSession->dataPipe[sockId].pipeFd[PIPE_IN], F_SETPIPE_SZ, MTP_MAX_PIPE_SIZE);
    if (ret < 0) {
        DFILE_LOGE(TAG, "fcntl set pipe size failed: %d", errno);
        MtpMpCloseDataPipe(mtpSession, sockId);
        return NSTACKX_EFAILED;
    }

    for (i = 0; i < PIPE_FD_NUM; i++) {
        ret = fcntl(mtpSession->dataPipe[sockId].pipeFd[i], F_GETFL, 0);
        if (ret < 0) {
            DFILE_LOGE(TAG, "fcntl get flags failed: %d", errno);
            MtpMpCloseDataPipe(mtpSession, sockId);
            return NSTACKX_EFAILED;
        }

        flags = (int32_t)((uint32_t)flags | O_NONBLOCK);
        ret = fcntl(mtpSession->dataPipe[sockId].pipeFd[i], F_SETFL, flags);
        if (ret < 0) {
            DFILE_LOGE(TAG, "fcntl set flags to non-blocking failed: %d", errno);
            MtpMpCloseDataPipe(mtpSession, sockId);
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "mtp data pipe %d create succ", mtpSession->dataPipe[sockId].pipeFd[i]);
    }
    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed errno %d", errno);
        MtpMpCloseDataPipe(mtpSession, sockId);
        return NSTACKX_EFAILED;
    }
    mtpSession->dataPipe[sockId].task = mtpSockTask;
    mtpSockTask->type = TASK_TYPE_DATA_PIPE;
    mtpSockTask->sockId = sockId;
    DFILE_LOGI(TAG, "mtp create sockid %d data pipe succ", sockId);
    return NSTACKX_EOK;
}

int32_t MtpMpInitDataPipe(MtpSession *mtpSession)
{
    if (MtpMpInitDataPipeInner(mtpSession, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create data pipe 0 failed");
        return NSTACKX_EFAILED;
    }

    if (MtpMpInitDataPipeInner(mtpSession, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create data pipe 1 failed");
        MtpMpDestroyDataPipe(mtpSession, 0);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

bool IsMultipathRunning(const MtpSession *mtpSession)
{
    return (mtpSession->activePathFlags & (1u << 0)) && (mtpSession->activePathFlags & (1u << 1));
}

static void ModDataPipeEvt(MtpSession *mtpSession, uint8_t sockId, __poll_t events)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->dataPipe[sockId].task;
    ev.events = events;
    if (epoll_ctl(info->epollFd, EPOLL_CTL_MOD, mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], &ev) != 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], errno);
    }
}

void RmOutEvtAndAddDataEvt(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DPA_SOCKET) {
        ModMtpDpaTcpSocketEpollEvents(mtpSession, mtpSession->onlySendInfo[sockId].epollFd, 0);
    } else if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DFILE_SOCKET) {
        ModEpollEvents(mtpSession->onlySendInfo[sockId].epollFd, mtpSession, 0, sockId);
    }
    mtpSession->onlySendInfo[sockId].epollOutType = EPOLL_OUT_NONE_SOCKET;
    ModDataPipeEvt(mtpSession, sockId, EPOLLIN);
#ifdef ENABLE_IOURING
    ModIoUringEvt(mtpSession, sockId, EPOLLIN);
#endif
}

int32_t ProcessPacketList(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags)
{
    int32_t sendRet = 0;
    if (CheckSocketEventError(eventFlags, sockId) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    do {
        if (!mtpSession->onlySendInfo[sockId].isValid) {
            return NSTACKX_EOK;
        }
        if (mtpSession->needToSwapList[sockId]) {
            DFILE_LOGI(TAG, "needToSwapList sockid: %d", sockId);
            RmOutEvtAndDataEvt(mtpSession, sockId);
            return NSTACKX_EAGAIN;
        }
        int32_t ret;
        if (mtpSession->onlySendInfo[sockId].isBufferRetry) {
            ret = NSTACKX_EOK;
            mtpSession->onlySendInfo[sockId].isBufferRetry = NSTACKX_FALSE;
        } else {
            ret = MtpMpReadDataPipe(mtpSession, sockId, &mtpSession->onlySendInfo[sockId].buffer);
        }
        if (ret != NSTACKX_EOK) {
            if (mtpSession->freeQueueBuffers[sockId].readyIndex < 0) {
                DFILE_LOGD(TAG, "DataPipe is null socketid: %u", sockId);
                RmOutEvtAndAddDataEvt(mtpSession, sockId);
                if (NSTACKX_ATOM_FETCH(&mtpSession->posingWakeUpTransfer) == 0) {
                    NSTACKX_ATOM_FETCH_INC(&mtpSession->posingWakeUpTransfer);
                    if (MtpPostEvent(mtpSession->node, PostWakeUpTransferThead,
                        &mtpSession->onlySendThreadCtx[sockId]) != NSTACKX_EOK) {
                        NSTACKX_ATOM_FETCH_DEC(&mtpSession->posingWakeUpTransfer);
                        DFILE_LOGE(TAG, "PostEvent to mtptransfer failed socketid: %u", sockId);
                    }
                }
            }
            return NSTACKX_EAGAIN;
        }
        Buffer *buffer = mtpSession->onlySendInfo[sockId].buffer;
        FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
        if (ntohs(fileLargeDataFrame->header.transId) == mtpSession->transIdSendDone) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
            mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_TRUE;
            continue;
        }
        sendRet = SocketSendData(mtpSession, sockId, buffer);
        if (sendRet != NSTACKX_EOK) {
            if (sendRet == NSTACKX_EAGAIN) {
                EpollOutType type = buffer->isDpaSocketData ? EPOLL_OUT_DPA_SOCKET : EPOLL_OUT_DFILE_SOCKET;
                if (mtpSession->onlySendInfo[sockId].epollOutType != type) {
                    AddOutEvtAndRmDataEvt(mtpSession, sockId, type);
                }
            }
            mtpSession->onlySendInfo[sockId].isBufferRetry = NSTACKX_TRUE;
            DFILE_LOGD(TAG, "sendRet: %d, sockId: %u", sendRet, sockId);
            if (mtpSession->canPrintLog[sockId]) {
                DFILE_LOGI(TAG, "sendRet: %d, cnt: %d, sockid: %u, fileid %d, blockIndex:%u, transid: %d",
                    sendRet, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), sockId,
                    ntohs(fileLargeDataFrame->fileId), ntohl(fileLargeDataFrame->blockSequence),
                    ntohs(fileLargeDataFrame->header.transId));
            }
            return sendRet;
        }
        DFILE_LOGD(TAG, "cnt: %d, sockid: %u, fileid %d, blockIndex:%u, inPipeCnt:%d",
            LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), sockId,
            ntohs(fileLargeDataFrame->fileId), ntohl(fileLargeDataFrame->blockSequence),
            NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[sockId].inPipeCnt));
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
        mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_TRUE;
        if (HasEnoughBufferToRecv(mtpSession, sockId) && NSTACKX_ATOM_FETCH(&mtpSession->posingWakeUpTransfer) == 0) {
            NSTACKX_ATOM_FETCH_INC(&mtpSession->posingWakeUpTransfer);
            if (MtpPostEvent(mtpSession->node, PostWakeUpTransferThead,
                &mtpSession->onlySendThreadCtx[sockId]) != NSTACKX_EOK) {
                NSTACKX_ATOM_FETCH_DEC(&mtpSession->posingWakeUpTransfer);
                DFILE_LOGE(TAG, "PostEvent to mtptransfer failed socketid: %u", sockId);
            }
        }
#ifdef ENABLE_IOURING
        mtpSession->mtpMpBytesTransferred[sockId] += be64toh(fileLargeDataFrame->payloadLen);
        if (!buffer->isDpaSocketData && RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
            ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
            ntohs(fileLargeDataFrame->header.transId)) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
#endif
    } while (!MtpSessionCheckCloseFlag(mtpSession) && mtpSession->onlySendInfo[sockId].isValid);
    return NSTACKX_EAGAIN;
}

void RmOutEvtAndDataEvt(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DPA_SOCKET) {
        ModMtpDpaTcpSocketEpollEvents(mtpSession, mtpSession->onlySendInfo[sockId].epollFd, 0);
    } else if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DFILE_SOCKET) {
        ModEpollEvents(mtpSession->onlySendInfo[sockId].epollFd, mtpSession, 0, sockId);
    }
    mtpSession->onlySendInfo[sockId].epollOutType = EPOLL_OUT_NONE_SOCKET;
    ModDataPipeEvt(mtpSession, sockId, 0);
#ifdef ENABLE_IOURING
    ModIoUringEvt(mtpSession, sockId, 0);
#endif
}

void AddOutEvtAndRmDataEvt(MtpSession *mtpSession, uint8_t sockId, EpollOutType type)
{
    if (type == EPOLL_OUT_DPA_SOCKET) {
        ModMtpDpaTcpSocketEpollEvents(mtpSession, mtpSession->onlySendInfo[sockId].epollFd, EPOLLOUT);
        if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DFILE_SOCKET) {
            ModEpollEvents(mtpSession->onlySendInfo[sockId].epollFd, mtpSession, 0, sockId);
        }
    } else {
        if (mtpSession->onlySendInfo[sockId].epollOutType == EPOLL_OUT_DPA_SOCKET) {
            ModMtpDpaTcpSocketEpollEvents(mtpSession, mtpSession->onlySendInfo[sockId].epollFd, 0);
        }
        ModEpollEvents(mtpSession->onlySendInfo[sockId].epollFd, mtpSession, EPOLLOUT, sockId);
    }
    mtpSession->onlySendInfo[sockId].epollOutType = type;
    ModDataPipeEvt(mtpSession, sockId, 0);
#ifdef ENABLE_IOURING
    ModIoUringEvt(mtpSession, sockId, 0);
#endif
}

#ifndef ENABLE_IOURING

void SetStatusByAckFrame(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe)
{
    uint16_t ackNumber = hostackframe->ackNumber;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    bool isError = NSTACKX_FALSE;
    for (uint16_t i = 0; i < ackNumber; i++) {
        AckAndSockerr *ack = &hostackframe->ackAndSockerr[i];
        if (ack->isError) {
            mtpTransferTask->sendStatus = MTP_EVENT_RETRANSMIT_FILE;
            mtpTransferTask->errSockId = (int16_t)ack->sockId;
            mtpTransferTask->mtpSession->socketCanSendData[i] = NSTACKX_FALSE;
            isError = NSTACKX_TRUE;
            if (mtpTransferTask->isTransferDone) {
                mtpTransferTask->mtpSession->onlySendInfo[0].canPostData = NSTACKX_TRUE;
            }
            mtpTransferTask->mtpSession->epollTimeOut = 0;
            break;
        }
    }
    bool isListClear =
        ListIsEmpty(&mtpSession->mtpSendInfoList[0]) && ListIsEmpty(&mtpSession->mtpSendInfoList[1]);
    if (!isError && isListClear && JudgeTransferHasDone(mtpTransferTask)) {
        if (mtpTransferTask->mtpSession->isDpaEnable) {
            if (mtpTransferTask->sendStatus == MTP_EVENT_RETRANSMIT_DPA_ERR_FILE_FINISH) {
                DFILE_LOGI(TAG, "transfer set done");
                mtpTransferTask->sendStatus = MTP_EVENT_SET_DONE;
            } else {
                DFILE_LOGI(TAG, "set dfile send done");
                mtpTransferTask->sendStatus = MTP_EVENT_DFILE_SEND_DONE;
            }
        } else {
            mtpTransferTask->sendStatus = MTP_EVENT_SET_DONE;
        }
    }
}
#else
int32_t ClearQueueByClose(MtpSession *mtpSession, uint8_t sockId)
{
    struct io_uring *ring = &mtpSession->libUring[sockId].ring;
    int32_t cqeCnt = (*ring->cq.ktail - *ring->cq.khead);
    int32_t sqeCnt = (*ring->sq.ktail - *ring->sq.khead);
    uint8_t clearCnt = NSTACKX_ATOM_FETCH(&mtpSession->libUring[sockId].noConsumeEntries);
    if (clearCnt == 0) {
        return NSTACKX_EOK;
    }
    DFILE_LOGI(TAG, "sockid %d clearCnt:%d, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d",
        sockId, clearCnt, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), cqeCnt, sqeCnt,
        mtpSession->freeQueueBuffers[sockId].readyIndex);
    while (clearCnt > 0) {
        struct io_uring_cqe *cqe;
        io_uring_wait_cqe(&mtpSession->libUring[sockId].ring, &cqe);
        NSTACKX_ATOM_FETCH_DEC(&mtpSession->libUring[sockId].noConsumeEntries);
        clearCnt--;
        /* 处理 cqe */
        if (cqe->res < 0) {
            DFILE_LOGE(TAG, "wait cqe fail sockId:%d, res: %d, errno: %d", sockId, cqe->res, errno);
            io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
            return NSTACKX_EFAILED;
        }
        int idx = (int)(long)io_uring_cqe_get_data(cqe);
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], idx);
        io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
    }
    uint64_t u;
    // 当前已经断链，发送线程停止，可以将计数全部清空
    (void)read(mtpSession->libUring[sockId].eventfd, &u, sizeof(u)); // 消耗计数， 再消耗cqe，避免遗漏，不用管返回值
    DFILE_LOGI(TAG, "sockid %d clearCnt:%d end", sockId, clearCnt);
    return NSTACKX_EOK;
}

int32_t ClearQueueByRecvDone(MtpSession *mtpSession, uint8_t sockId)
{
    struct io_uring *ring = &mtpSession->libUring[sockId].ring;
    int32_t cqeCnt = (*ring->cq.ktail - *ring->cq.khead);
    int32_t sqeCnt = (*ring->sq.ktail - *ring->sq.khead);
    uint8_t clearCnt = NSTACKX_ATOM_FETCH(&mtpSession->libUring[sockId].noConsumeEntries);
    if (clearCnt == 0) {
        return NSTACKX_EOK;
    }
    DFILE_LOGI(TAG, "sockid %d clearCnt:%d, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d",
        sockId, clearCnt, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), cqeCnt, sqeCnt,
        mtpSession->freeQueueBuffers[sockId].readyIndex);
    uint64_t u;
    // 当前已经断链，发送线程停止，可以将计数全部清空
    (void)read(mtpSession->libUring[sockId].eventfd, &u, sizeof(u)); // 消耗计数， 再消耗cqe，避免遗漏，不用管返回值
    while (clearCnt > 0) {
        struct io_uring_cqe *cqe;
        io_uring_wait_cqe(&mtpSession->libUring[sockId].ring, &cqe);
        NSTACKX_ATOM_FETCH_DEC(&mtpSession->libUring[sockId].noConsumeEntries);
        clearCnt--;
        /* 处理 cqe */
        if (cqe->res < 0) {
            DFILE_LOGE(TAG, "wait cqe fail sockId:%d, res: %d, errno: %d", sockId, cqe->res, errno);
            io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
            return NSTACKX_EFAILED;
        }
        int idx = (int)(long)io_uring_cqe_get_data(cqe);
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], idx);
        io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
    }
    if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].canRecvData) &&
        HasEnoughBufferToRecv(mtpSession, sockId)) {
        NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 1);
        ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, EPOLLIN, sockId);
        DFILE_LOGD(TAG, "set EPOLLIN");
    }
    DFILE_LOGI(TAG, "sockid %d clearCnt:%d end", sockId, clearCnt);
    return NSTACKX_EOK;
}

void LibUringDestroy(MtpSession *mtpSession, uint8_t sockId)
{
    ClearQueueByClose(mtpSession, sockId);
    free(mtpSession->libUring[sockId].task);
    close(mtpSession->libUring[sockId].eventfd);
    io_uring_queue_exit(&mtpSession->libUring[sockId].ring);
}

int32_t LibUringInit(MtpSession *mtpSession, int32_t capacity, uint8_t sockId)
{
    struct io_uring_params p;
	memset_s(&p, sizeof(p), 0, sizeof(p));
    p.flags = 0;
    p.resv[0] = IO_URING_THREAD_NUM;
    int32_t ret = io_uring_queue_init_params(capacity, &mtpSession->libUring[sockId].ring, &p);
    if (ret < 0) {
        DFILE_LOGE(TAG, "io_uring_queue_init_params failed, errno: %d", errno);
        ret = io_uring_queue_init(capacity, &mtpSession->libUring[sockId].ring, 0);
        if (ret < 0) {
            DFILE_LOGE(TAG, "io_uring_queue_init failed, errno: %d", errno);
            return NSTACKX_EFAILED;
        }
    }
    mtpSession->libUring[sockId].maxEntries = capacity;
    mtpSession->libUring[sockId].eventfd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (mtpSession->libUring[sockId].eventfd < 0) {
        DFILE_LOGE(TAG, "eventfd failed, errno: %d", errno);
        io_uring_queue_exit(&mtpSession->libUring[sockId].ring);
        return NSTACKX_EFAILED;
    }
    if (io_uring_register_eventfd(&mtpSession->libUring[sockId].ring, mtpSession->libUring[sockId].eventfd) < 0) {
        DFILE_LOGE(TAG, "register_eventfd failed, errno: %d", errno);
        close(mtpSession->libUring[sockId].eventfd);
        io_uring_queue_exit(&mtpSession->libUring[sockId].ring);
        return NSTACKX_EFAILED;
    }
    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed errno %d", errno);
        close(mtpSession->libUring[sockId].eventfd);
        io_uring_queue_exit(&mtpSession->libUring[sockId].ring);
        return NSTACKX_EFAILED;
    }
    mtpSession->libUring[sockId].task = mtpSockTask;
    mtpSockTask->type = TASK_TYPE_URING;
    mtpSockTask->sockId = sockId;
    return NSTACKX_EOK;
}
 
int32_t MtpMpWriteSQE(MtpSession *mtpSession, int32_t fileFd, uint64_t offset,
    uint64_t writeLen, uint8_t sockId, Buffer *buffer)
{
    struct io_uring_sqe *sqe = io_uring_get_sqe(&mtpSession->libUring[sockId].ring);
    if (!sqe) {
        DFILE_LOGE(TAG, "io_uring_get_sqe faile errno: %d", errno);
        return NSTACKX_EAGAIN;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    io_uring_prep_write(sqe, fileFd, fileLargeDataFrame->blockPayload, writeLen, offset);
     // 设置用户数据，方便后续识别是哪个请求完成
    sqe->flags |= IOSQE_ASYNC;
    io_uring_sqe_set_data(sqe, (void *)(long)(buffer->bufferId));
    NSTACKX_ATOM_FETCH_INC(&mtpSession->libUring[sockId].noConsumeEntries);
    io_uring_submit(&mtpSession->libUring[sockId].ring);
    return NSTACKX_EOK;
}
 
int32_t MtpMpReadSQE(MtpSession *mtpSession, int32_t fileFd, uint64_t offset,
    uint8_t sockId, uint64_t readLen, Buffer *buffer)
{
    struct io_uring_sqe *sqe = io_uring_get_sqe(&mtpSession->libUring[sockId].ring);
    if (!sqe) {
        DFILE_LOGE(TAG, "io_uring_get_sqe faile errno: %d", errno);
        return NSTACKX_EAGAIN;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    // 设置异步读取任务：读取文件的不同偏移位置（此处仅为演示，均读 0 位置开始）
    io_uring_prep_read(sqe, fileFd, fileLargeDataFrame->blockPayload, readLen, offset);

    // 设置用户数据，方便后续识别是哪个请求完成
    sqe->flags |= IOSQE_ASYNC;
    io_uring_sqe_set_data(sqe, (void *)(long)(buffer->bufferId));
    NSTACKX_ATOM_FETCH_INC(&mtpSession->libUring[sockId].noConsumeEntries);
    io_uring_submit(&mtpSession->libUring[sockId].ring);
    return NSTACKX_EOK;
}

int32_t MtpMpConsumeAllCQE(MtpSession *mtpSession, uint8_t sockId)
{
    struct io_uring *ring = &mtpSession->libUring[sockId].ring;
    int32_t cqeCnt = (*ring->cq.ktail - *ring->cq.khead);
    if (!CheckIfMtpSocketValid(mtpSession, sockId) || cqeCnt == 0) {
        return NSTACKX_EOK;
    }
    uint64_t u;
    (void)read(mtpSession->libUring[sockId].eventfd, &u, sizeof(u)); // 消耗计数， 再消耗cqe，避免遗漏，不用管返回值
    struct io_uring_cqe *cqe;
    unsigned head;
    int count = 0;
    io_uring_for_each_cqe(&mtpSession->libUring[sockId].ring, head, cqe) {
        /* 处理 cqe */
        if (cqe->res < 0) {
            DFILE_LOGE(TAG, "wait cqe fail sockId:%d, res: %d, errno: %d", sockId, cqe->res, errno);
            return NSTACKX_EFAILED;
        }
        count++;
        int idx = (int)(long)io_uring_cqe_get_data(cqe);
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], idx);
        NSTACKX_ATOM_FETCH_DEC(&mtpSession->libUring[sockId].noConsumeEntries);
        if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].canRecvData) &&
            HasEnoughBufferToRecv(mtpSession, sockId)) {
            NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 1);
            ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, EPOLLIN, sockId);
            DFILE_LOGD(TAG, "set EPOLLIN");
        }
    }
    if (count)
        io_uring_cq_advance(&mtpSession->libUring[sockId].ring, count);
    return NSTACKX_EOK;
}

int32_t MtpMpFillReadyQueueByCQE(MtpSession *mtpSession, uint8_t sockId)
{
    if (!CheckIfMtpSocketValid(mtpSession, sockId)) {
        return NSTACKX_EOK;
    }
    uint64_t u;
    (void)read(mtpSession->libUring[sockId].eventfd, &u, sizeof(u)); // 消耗计数， 再消耗cqe，避免遗漏，不用管返回值
    struct io_uring_cqe *cqe;
    unsigned head;
    int count = 0;
    io_uring_for_each_cqe(&mtpSession->libUring[sockId].ring, head, cqe) {
        /* 处理 cqe */
        int idx = (int)(long)io_uring_cqe_get_data(cqe);
        NSTACKX_ATOM_FETCH_DEC(&mtpSession->libUring[sockId].noConsumeEntries);
        count++;
        if (cqe->res < 0) {
            LockFreeQueue *queue = &mtpSession->freeQueueBuffers[sockId];
            Buffer *buf = &(queue->queue[idx]);
            DFileFrameHeader *header = (DFileFrameHeader *)buf->data;
            uint16_t bufferTransId = ntohs(header->transId);
            DFILE_LOGE(TAG, "wait cqe fail sockId:%d, bufferTransId: %u, transIdSendDone: %d, res: %d, errno: %d",
                sockId, bufferTransId, mtpSession->transIdSendDone, cqe->res, errno);
            if (bufferTransId <= mtpSession->transIdSendDone) {
                LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], idx);
                continue;
            } else {
                LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], idx);
                return NSTACKX_EFAILED;
            }
        }
        mtpSession->freeQueueBuffers[sockId].readyQueue[++mtpSession->freeQueueBuffers[sockId].readyIndex] = idx;
    }
    if (count)
        io_uring_cq_advance(&mtpSession->libUring[sockId].ring, count);
    return NSTACKX_EOK;
}

int32_t MtpMpGetCQE(MtpSession *mtpSession, uint8_t sockId, Buffer **buffer)
{
    int ret = NSTACKX_EOK;
    if (mtpSession->freeQueueBuffers[sockId].readyIndex < 0) {
        ret = MtpMpFillReadyQueueByCQE(mtpSession, sockId);
    }
    if (ret < 0) {
        return ret;
    }
    if (mtpSession->freeQueueBuffers[sockId].readyIndex < 0) {
        return NSTACKX_EAGAIN;
    }
    uint8_t idx = mtpSession->freeQueueBuffers[sockId].readyQueue[mtpSession->freeQueueBuffers[sockId].readyIndex--];
    *buffer = &mtpSession->freeQueueBuffers[sockId].queue[idx];
    return NSTACKX_EOK;
}

int32_t AddUringToEpoll(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession->libUring[sockId].isAddedInEpoll) {
        return NSTACKX_EOK;
    }
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->libUring[sockId].task;
    ev.events = EPOLLIN;
    if (epoll_ctl(mtpSession->epollFd, EPOLL_CTL_ADD, mtpSession->libUring[sockId].eventfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->libUring[sockId].eventfd, errno);
        return NSTACKX_EFAILED;
    }
    mtpSession->libUring[sockId].isAddedInEpoll = NSTACKX_TRUE;
    return NSTACKX_EOK;
}

void ModIoUringEvt(MtpSession *mtpSession, uint8_t sockId, __poll_t events)
{
    MtpOnlySendThreadInfo *info = &mtpSession->onlySendInfo[sockId];
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->libUring[sockId].task;
    ev.events = events;
    if (epoll_ctl(info->epollFd, EPOLL_CTL_MOD, mtpSession->libUring[sockId].eventfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, eventfd: %d, epollFd: %d, errno: %d", sockId,
            mtpSession->libUring[sockId].eventfd, info->epollFd, errno);
    }
}

void PostToClearSendInfoByTailBlock(MtpTransferTask *mtpTransferTask, uint8_t sockId)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (!CheckIfMtpSocketValid(mtpSession, sockId)) {
        mtpTransferTask->mtpSession->needToSwapList[sockId] = NSTACKX_FALSE;
        AddOutEvtAndRmDataEvt(mtpSession, sockId, EPOLL_OUT_DFILE_SOCKET);
        return;
    }
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)calloc(1, sizeof(ClearSendInfoListCtx));
    if (clearCtx == NULL) {
        DFILE_LOGE(TAG, "clearCtx calloc failed errno: %d", errno);
        mtpTransferTask->mtpSession->needToSwapList[sockId] = NSTACKX_FALSE;
        AddOutEvtAndRmDataEvt(mtpSession, sockId, EPOLL_OUT_DFILE_SOCKET);
        return;
    }
    clearCtx->mtpSession = mtpTransferTask->mtpSession;
    clearCtx->sockId = sockId;
    clearCtx->transId = mtpTransferTask->transId;
    if (MtpPostEvent(mtpTransferTask->mtpSession->onlySendInfo[sockId].node,
        ClearSendInfoByTailBlock, clearCtx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent to mtpsession failed");
        mtpTransferTask->mtpSession->needToSwapList[sockId] = NSTACKX_FALSE;
        AddOutEvtAndRmDataEvt(mtpSession, sockId, EPOLL_OUT_DFILE_SOCKET);
        free(clearCtx);
        return;
    }
    mtpTransferTask->hasPostTailBlockEvent = true;
}


int32_t ProcessPacketListByUring(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags, int32_t taskType)
{
    int32_t sendRet = 0;
    if (CheckSocketEventError(eventFlags, sockId) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    do {
        if (!mtpSession->onlySendInfo[sockId].isValid) {
            return NSTACKX_EOK;
        }
        if (mtpSession->needToSwapList[sockId]) {
            DFILE_LOGI(TAG, "needToSwapList sockid: %d", sockId);
            RmOutEvtAndDataEvt(mtpSession, sockId);
            return NSTACKX_EAGAIN;
        }
        int32_t ret;
        if (mtpSession->onlySendInfo[sockId].isBufferRetry) {
            ret = NSTACKX_EOK;
            mtpSession->onlySendInfo[sockId].isBufferRetry = NSTACKX_FALSE;
        } else {
            ret = MtpMpGetCQE(mtpSession, sockId, &mtpSession->onlySendInfo[sockId].buffer);
        }
        if (ret != NSTACKX_EOK) {
            if (NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[sockId].inPipeCnt) == 0) {
                RmOutEvtAndAddDataEvt(mtpSession, sockId);
                if (NSTACKX_ATOM_FETCH(&mtpSession->posingWakeUpTransfer) == 0) {
                    NSTACKX_ATOM_FETCH_INC(&mtpSession->posingWakeUpTransfer);
                    if (MtpPostEvent(mtpSession->node, PostWakeUpTransferThead,
                        &mtpSession->onlySendThreadCtx[sockId]) != NSTACKX_EOK) {
                        NSTACKX_ATOM_FETCH_DEC(&mtpSession->posingWakeUpTransfer);
                        DFILE_LOGE(TAG, "PostEvent to mtptransfer failed socketid: %u", sockId);
                    }
                }
            }
            return ret;
        }
        Buffer *buffer = mtpSession->onlySendInfo[sockId].buffer;
        FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
        if (ntohs(fileLargeDataFrame->header.transId) == mtpSession->transIdSendDone) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
            mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_TRUE;
            continue;
        }
        
        sendRet = SocketSendData(mtpSession, sockId, buffer);
        if (sendRet != NSTACKX_EOK) {
            if (sendRet == NSTACKX_EAGAIN) {
                EpollOutType type = buffer->isDpaSocketData ? EPOLL_OUT_DPA_SOCKET : EPOLL_OUT_DFILE_SOCKET;
                if (mtpSession->onlySendInfo[sockId].epollOutType != type) {
                    AddOutEvtAndRmDataEvt(mtpSession, sockId, type);
                }
            }
            if (mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRED &&
                mtpSession->usbType == DFILE_USB3) {
            }
            mtpSession->onlySendInfo[sockId].isBufferRetry = NSTACKX_TRUE;
            DFILE_LOGD(TAG, "sendRet: %d, sockId: %u", sendRet, sockId);
            if (mtpSession->canPrintLog[sockId]) {
                DFILE_LOGI(TAG, "sendRet: %d, cnt: %d, sockid: %u, fileid %d, blockIndex:%u, transid: %d",
                    sendRet, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), sockId,
                    ntohs(fileLargeDataFrame->fileId), ntohl(fileLargeDataFrame->blockSequence),
                    ntohs(fileLargeDataFrame->header.transId));
            }
            return sendRet;
        }
        mtpSession->mtpMpBytesTransferred[sockId] += be64toh(fileLargeDataFrame->payloadLen);
        DFILE_LOGD(TAG, "cnt: %d, sockid: %u, fileid %d, blockIndex:%u, transid: %d",
            LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), sockId,
            ntohs(fileLargeDataFrame->fileId), ntohl(fileLargeDataFrame->blockSequence),
            ntohs(fileLargeDataFrame->header.transId));
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
        mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_TRUE;
        if (HasEnoughBufferToRecv(mtpSession, sockId) && NSTACKX_ATOM_FETCH(&mtpSession->posingWakeUpTransfer) == 0) {
            NSTACKX_ATOM_FETCH_INC(&mtpSession->posingWakeUpTransfer);
            if (MtpPostEvent(mtpSession->node, PostWakeUpTransferThead,
                &mtpSession->onlySendThreadCtx[sockId]) != NSTACKX_EOK) {
                NSTACKX_ATOM_FETCH_DEC(&mtpSession->posingWakeUpTransfer);
                DFILE_LOGE(TAG, "PostEvent to mtptransfer failed socketid: %u", sockId);
            }
        }
        if (!buffer->isDpaSocketData && RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
            ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
            ntohs(fileLargeDataFrame->header.transId)) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    } while (!MtpSessionCheckCloseFlag(mtpSession) && mtpSession->onlySendInfo[sockId].isValid);
    return NSTACKX_EAGAIN;
}

// //正常清理
void ClearSendInfoByAckFrame(void *arg)
{
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)arg;
    DFILE_LOGI(TAG, "ClearSendInfoByAckFrame: %d", clearCtx->sockId);
    ClearMtpMpAckList(clearCtx->mtpSession, clearCtx->sockId,
        clearCtx->fileId, clearCtx->seq, clearCtx->isError, clearCtx->transId);
    free(clearCtx);
}

// front 到 rear是脏数据，可能用过了，也可能没用过。rear到front是干净数据，一定没用过，取反就能获取用过的位置
static void GetNotSendPacketBufferIndex(MtpSession *mtpSession, uint8_t sockId, uint8_t *idArray)
{
    LockFreeQueue *queue = &mtpSession->freeQueueBuffers[sockId];
    int current_front = NSTACKX_ATOM_FETCH(&queue->front);
    int current_rear = NSTACKX_ATOM_FETCH(&queue->rear);

    while (current_front != current_rear) {
        uint8_t idx = queue->workQueue[current_rear];
        idArray[idx] = NSTACKX_TRUE;
        current_rear = (current_rear + 1) & QUEUE_MAX_MASK;
        DFILE_LOGD(TAG, "sockid %d, idx:%d free",
            sockId, idx);
    }
}

int32_t MoveReadyQueueToSendInfoListByTailBlock(MtpSession *mtpSession, uint8_t sockId, uint16_t transId)
{
    LockFreeQueue *queue = &mtpSession->freeQueueBuffers[sockId];
    struct io_uring *ring0 = &mtpSession->libUring[sockId].ring;
    int32_t cqeCnt0 = (*ring0->cq.ktail - *ring0->cq.khead);
    int32_t sqeCnt0 = (*ring0->sq.ktail - *ring0->sq.khead);
    DFILE_LOGI(TAG, "sockid %d, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d",
        sockId, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]),
        cqeCnt0, sqeCnt0, mtpSession->freeQueueBuffers[sockId].readyIndex);
    uint8_t idArray[BUFFER_POOL_SIZE] = {0};
    GetNotSendPacketBufferIndex(mtpSession, sockId, idArray);
    for (int32_t i = 0; i < BUFFER_POOL_SIZE; i++) {
        if (idArray[i]) {
            continue;
        }
        Buffer *buf = &(queue->queue[i]);
        DFileFrameHeader *header = (DFileFrameHeader *)buf->data;
        uint16_t bufTransId = ntohs(header->transId);
        if (header->type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
            FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buf->data;
            DFILE_LOGD(TAG, "sockId: %d, fileId:%d, seq: %u, len:%llu, transid: %u, idx: %u",
                sockId, ntohs(fileLargeDataFrame->fileId),
                ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen), bufTransId, i);
            if (RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
                ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
                bufTransId) != NSTACKX_EOK) {
                return NSTACKX_EFAILED;
            }
        }
    }
    return NSTACKX_EOK;
}

void SwapSendInfoListToSwapInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId)
{
    DFILE_LOGI(TAG, "lock in");
    if (PthreadMutexLock(&mtpSession->swapMtpSendInfoListLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return;
    }
    ListAppendAll(&mtpSession->mtpSendInfoList[sockId], &mtpSession->swapMtpSendInfoList[0]);
    (void)PthreadMutexUnlock(&mtpSession->swapMtpSendInfoListLock);
    DFILE_LOGI(TAG, "lock out");
}

static void PostToSetSendStatusByTailBlock(MtpSession *mtpSession, uint8_t sockId, uint16_t transId)
{
    if (!CheckIfMtpSocketValid(mtpSession, sockId)) {
        return;
    }
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)calloc(1, sizeof(ClearSendInfoListCtx));
    if (clearCtx == NULL) {
        DFILE_LOGE(TAG, "clearCtx calloc failed errno: %d", errno);
        return;
    }
    clearCtx->mtpSession = mtpSession;
    clearCtx->sockId = (sockId + 1) % NSTACKX_MULTI_PATH_NUM;
    clearCtx->transId = transId;
    if (MtpPostEvent(mtpSession->node, SetSendStatusByTailBlock, clearCtx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent to mtpsession failed");
        free(clearCtx);
    }
}

// 队尾补包，清空uring插入sendinfolist，清理socketout事件，保留uringin事件
void ClearSendInfoByTailBlock(void *arg)
{
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)arg;
    MtpSession *mtpSession = clearCtx->mtpSession;
    if (mtpSession->needToSwapList[clearCtx->sockId]) {
        MoveReadyQueueToSendInfoListByTailBlock(mtpSession, clearCtx->sockId, clearCtx->transId);
        SwapSendInfoListToSwapInfoList(mtpSession, clearCtx->sockId, clearCtx->transId);
    }
    mtpSession->needToSwapList[clearCtx->sockId] = NSTACKX_FALSE;
    mtpSession->onlySendInfo[clearCtx->sockId].canPostData = NSTACKX_TRUE;

    AddOutEvtAndRmDataEvt(mtpSession, clearCtx->sockId, EPOLL_OUT_DFILE_SOCKET);
    PostToSetSendStatusByTailBlock(mtpSession, clearCtx->sockId, clearCtx->transId);
    DFILE_LOGI(TAG, "needToSwapList false SOCK: %d", clearCtx->sockId);

    free(clearCtx);
}

void SwapInfoListChange(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "lock in");
    if (PthreadMutexLock(&mtpSession->swapMtpSendInfoListLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return;
    }
    ListAppendAll(&mtpSession->swapMtpSendInfoList[0], &mtpSession->swapMtpSendInfoList[1]);
    (void)PthreadMutexUnlock(&mtpSession->swapMtpSendInfoListLock);
    DFILE_LOGI(TAG, "lock out");
}

void SetSendStatusByTailBlock(void *arg)
{
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)arg;
    DFILE_LOGI(TAG, "SetSendStatusByTailBlock IN SOCK: %d", clearCtx->sockId);
    SwapInfoListChange(clearCtx->mtpSession);
    MtpSession *mtpSession = clearCtx->mtpSession;
    MtpTransferTask *mtpTransferTask = clearCtx->mtpSession->mtpTransferTask;
    if (mtpTransferTask != NULL && mtpTransferTask->isTransferDone &&
        !ListIsEmpty(&mtpSession->swapMtpSendInfoList[1]) &&
        mtpTransferTask->sendStatus != MTP_EVENT_SET_DONE &&
        mtpTransferTask->sendStatus != MTP_EVENT_RETRANSMIT_FILE && mtpTransferTask->transId == clearCtx->transId) {
        mtpTransferTask->fastRetrySockId = clearCtx->sockId;
        DFILE_LOGI(TAG, "MTP_EVENT_FAST_RETRY_FILE, fastRetrySockId %d", mtpTransferTask->fastRetrySockId);
        mtpTransferTask->sendStatus = MTP_EVENT_FAST_RETRY_FILE;
        if (mtpTransferTask->fastRetrySockId == 1 && !CheckIfMtpSocketValid(mtpSession, 1)) {
            // 先posttailblock后，断链，post回transfer设置fastRetrySockId，需要将sock设回0补包
            mtpTransferTask->fastRetrySockId = 0;
        }
    }
    free(clearCtx);
}
int32_t AddUringToSendEpoll(MtpSession *mtpSession, uint8_t sockId, EpollDesc epollFd)
{
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->libUring[sockId].task;
    ev.events = EPOLLIN;
    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, mtpSession->libUring[sockId].eventfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, eventfd: %d, epollFd: %d, errno: %d", sockId,
            mtpSession->libUring[sockId].eventfd, epollFd, errno);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "AddDataPipeToSendEpoll id: %d", sockId);
    return NSTACKX_EOK;
}

int32_t FillReadyQueueByError(MtpSession *mtpSession, uint8_t sockId)
{
    struct io_uring *ring = &mtpSession->libUring[sockId].ring;
    int32_t cqeCnt = (*ring->cq.ktail - *ring->cq.khead);
    int32_t sqeCnt = (*ring->sq.ktail - *ring->sq.khead);
    uint32_t clearCnt = NSTACKX_ATOM_FETCH(&mtpSession->libUring[sockId].noConsumeEntries);
    DFILE_LOGI(TAG, "sockid %d clearCnt:%d, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d, inPipeCnt: %u",
        sockId, clearCnt, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]), cqeCnt, sqeCnt,
        mtpSession->freeQueueBuffers[sockId].readyIndex, NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[sockId].inPipeCnt));
    while (clearCnt > 0) {
        struct io_uring_cqe *cqe;
        io_uring_wait_cqe(&mtpSession->libUring[sockId].ring, &cqe);
        clearCnt--;
        NSTACKX_ATOM_FETCH_DEC(&mtpSession->libUring[sockId].noConsumeEntries);
        /* 处理 cqe */
        if (cqe->res < 0) {
            DFILE_LOGE(TAG, "wait cqe fail sockId:%d, res: %d, errno: %d", sockId, cqe->res, errno);
            io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
            return NSTACKX_EFAILED;
        }
        int idx = (int)(long)io_uring_cqe_get_data(cqe);
        mtpSession->freeQueueBuffers[sockId].readyQueue[++mtpSession->freeQueueBuffers[sockId].readyIndex] = idx;
        io_uring_cqe_seen(&mtpSession->libUring[sockId].ring, cqe);
    }
    uint64_t u;
    // 当前已经断链，发送线程停止，可以将计数全部清空
    (void)read(mtpSession->libUring[sockId].eventfd, &u, sizeof(u)); // 消耗计数， 再消耗cqe，避免遗漏，不用管返回值
    return NSTACKX_EOK;
}

int32_t MoveReadyQueueToSendInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId)
{
    int32_t ret = FillReadyQueueByError(mtpSession, sockId);
    if (ret != NSTACKX_EOK)
        return ret;

    LockFreeQueue *queue = &mtpSession->freeQueueBuffers[sockId];
    while (queue->readyIndex >= 0) {
        uint8_t idx = queue->readyQueue[queue->readyIndex--];
        Buffer *buf = &(queue->queue[idx]);

        DFileFrameHeader *header = (DFileFrameHeader *)buf->data;
        if (header == NULL) {
            DFILE_LOGI(TAG, "header == NULL");
            return NSTACKX_EFAILED;
        }
        uint16_t bufTransId = ntohs(header->transId);
        if (bufTransId != transId) {
            LfQueueUpdateFront(queue, idx);
            continue;
        }
        if (header->type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
            FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buf->data;
            DFILE_LOGE(TAG, "sockId: %d, fileId:%d, seq: %u, len:%llu, transid: %u",
            sockId, ntohs(fileLargeDataFrame->fileId),
            ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen), bufTransId);
            if (RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
                ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
                bufTransId) != NSTACKX_EOK) {
                LfQueueUpdateFront(queue, idx);
                return NSTACKX_EFAILED;
            }
        }
        LfQueueUpdateFront(queue, idx);
    }
    return NSTACKX_EOK;
}

int32_t MoveDataPipeToSendInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId)
{
    uint32_t clearCnt = NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[sockId].inPipeCnt);
    LockFreeQueue *queue = &mtpSession->freeQueueBuffers[sockId];
    DFILE_LOGI(TAG, "sockId %u clearCnt %d", sockId, clearCnt);
    while (clearCnt > 0) {
        int32_t ret = MtpMpReadDataPipe(mtpSession, sockId, &mtpSession->onlySendInfo[sockId].buffer);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGI(TAG, "DataPipe clear done", sockId);
            return NSTACKX_EFAILED;
        }
        clearCnt--;
        Buffer *buf = mtpSession->onlySendInfo[sockId].buffer;
        uint8_t idx = buf->bufferId;
        DFileFrameHeader *header = (DFileFrameHeader *)buf->data;
        if (header == NULL) {
            DFILE_LOGI(TAG, "header == NULL");
            return NSTACKX_EFAILED;
        }
        uint16_t bufTransId = ntohs(header->transId);
        if (bufTransId != transId) {
            LfQueueUpdateFront(queue, idx);
            continue;
        }
        if (header->type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
            FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buf->data;
            DFILE_LOGD(TAG, "sockId: %d, fileId:%d, seq: %u, len:%llu, transid: %u",
            sockId, ntohs(fileLargeDataFrame->fileId),
            ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen), bufTransId);
            if (RecordSendInfo(mtpSession, sockId, ntohs(fileLargeDataFrame->fileId),
                ntohl(fileLargeDataFrame->blockSequence), be64toh(fileLargeDataFrame->payloadLen),
                bufTransId) != NSTACKX_EOK) {
                LfQueueUpdateFront(queue, idx);
                return NSTACKX_EFAILED;
            }
        }
        LfQueueUpdateFront(queue, idx);
    }
    return NSTACKX_EOK;
}
#endif
#endif  /* DFILE_ADAPT_MTP */
