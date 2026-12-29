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
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "securec.h"
#include "nstackx_dfile_mtp_dpa.h"
#include "nstackx_dfile_mtp_recv.h"

#define TAG "nStackXDFileMTPRecv"
#define DFILE_MTP_RECV_THREAD0_NAME "dfile_mtp_recv0"
#define DFILE_MTP_RECV_THREAD1_NAME "dfile_mtp_recv1"

static int32_t DpaTcpSocketRecv(MtpSession *mtpSession, uint8_t sockId, uint8_t *buffer, size_t length)
{
    Socket *socket = mtpSession->dpaCtx->dpaAcceptSock.socket;
    int32_t recvLen = 0;
    while (recvLen < (int32_t)length) {
        int32_t ret = (int32_t)recv(socket->sockfd,
            buffer + mtpSession->onlyRecvInfo[sockId].hasRecv, length - (size_t)recvLen, 0);
        if (ret == 0) {
            return NSTACKX_PEER_CLOSE;
        }
        if (ret < 0) {
            return CheckSocketError();
        }
        recvLen += ret;
        mtpSession->onlyRecvInfo[sockId].hasRecv += (uint32_t)ret;
    }
    return recvLen;
}

static int32_t MtpDpaTcpSocketRecv(MtpSession *mtpSession, uint8_t sockId, FileLargeDataFrame *frame)
{
    // only recv FileLargeDataFrame by this socket, no need recv DFileFrameHeader
    size_t length = sizeof(FileLargeDataFrame);
    int32_t ret;
    if (mtpSession->onlyRecvInfo[sockId].hasRecv < length) {
        ret = (int32_t)DpaTcpSocketRecv(mtpSession, sockId, (uint8_t *)frame,
            length - mtpSession->onlyRecvInfo[sockId].hasRecv);
        if (ret <= 0) {
            return ret;
        }
    }
    uint64_t payloadLen = be64toh(frame->payloadLen);
    if (payloadLen > mtpSession->maxFrameSize - length) {
        DFILE_LOGW(TAG, "invalid payloadlen %llu", payloadLen);
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->onlyRecvInfo[sockId].hasRecv - length < payloadLen) {
        ret = (int32_t)DpaTcpSocketRecv(mtpSession, sockId, (uint8_t *)frame,
            payloadLen - (mtpSession->onlyRecvInfo[sockId].hasRecv - length));
        if (ret <= 0) {
            return ret;
        }
    }

    return (int32_t)mtpSession->onlyRecvInfo[sockId].hasRecv;
}

static int32_t MtpProcessOnlyRecvInner(MtpSession *mtpSession,
    FileLargeDataFrame *frame, uint8_t sockId)
{
    int32_t ret = (int32_t)recv(mtpSession->mtpAcceptSocket[sockId]->sockfd, frame, BUFFER_SIZE, 0);
    if (ret < 0) {
        if (errno == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "mtp recv frame failed ret:%d, fd:%d, errno:%d", ret,
            mtpSession->mtpAcceptSocket[sockId]->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    } else if (ret == 0) {
        DFILE_LOGI(TAG, "mtp recv frame ret = 0, errno:%d, eagain", errno);
        return NSTACKX_EAGAIN;
    }
    return ret;
}

static int32_t MtpProcessOnlyRecvWithDpaSock(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags)
{
    int32_t ret = 0;
    do {
        if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid)) {
            break;
        }
        Buffer *buffer = NULL;
        if (mtpSession->onlyRecvInfo[sockId].retryRecv) {
            buffer = mtpSession->onlyRecvInfo[sockId].recvBuf;
        } else {
            LfQueueGetRear(&mtpSession->freeQueueBuffers[sockId], &buffer);
            if (buffer == NULL) { // recv queue is full, wait for transfer consume
                DFILE_LOGD(TAG, "no buffer recv");
                ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, 0, sockId);
                NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 0);
                break;
            }
            // 双径时还需要其他buffer接收mtp的包，dpa的包有可能eagain返回，在这里入队，buffer持有到接收完入pipe，pipe另外一端拿到的就是完成的buffer
            LfQueueUpdateRear(&mtpSession->freeQueueBuffers[sockId]);
        }
        
        FileLargeDataFrame *frame = (FileLargeDataFrame *)buffer->data;
        ret = MtpDpaTcpSocketRecv(mtpSession, sockId, frame);
        if (ret < 0) {
            if (ret == NSTACKX_EAGAIN) {
                mtpSession->onlyRecvInfo[sockId].recvBuf = buffer;
                mtpSession->onlyRecvInfo[sockId].retryRecv = true;
            }
            return ret;
        }
        buffer->size = ret;
        mtpSession->onlyRecvInfo[sockId].retryRecv = false;
        mtpSession->onlyRecvInfo[sockId].hasRecv = 0;
        buffer->isDpaSocketData = true;
        ret = MtpMpWriteDataPipe(mtpSession, sockId, (uint8_t)buffer->bufferId);
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        DFILE_LOGD(TAG, "recv sockid: %u, cnt: %d, fileid %d, blockIndex:%u, ret: %d, headerlen:%d",
            sockId, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]),  ntohs(frame->fileId),
            ntohl(frame->blockSequence), ret, ntohs(frame->header.length));
    } while (!MtpSessionCheckCloseFlag(mtpSession) && NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid));
    return NSTACKX_EOK;
}

static int32_t MtpProcessOnlyRecvWithDFileSock(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags)
{
    int32_t ret = 0;
    do {
        if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid)) {
            break;
        }
        Buffer *buffer = NULL;
        LfQueueGetRear(&mtpSession->freeQueueBuffers[sockId], &buffer);
        if (buffer == NULL) { // recv queue is full, wait for transfer consume
            mtpSession->writeLimit[sockId]++;
            mtpSession->writeLimitBlock[sockId] = NSTACKX_TRUE;
            ClockGetTime(CLOCK_MONOTONIC, &mtpSession->lastWriteLimitTime[sockId]);
            ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, 0, sockId);
            NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 0);
            break;
        }
        if (mtpSession->writeLimitBlock[sockId]) {
            mtpSession->writeLimitBlock[sockId] = NSTACKX_FALSE;
            struct timespec endTs;
            ClockGetTime(CLOCK_MONOTONIC, &endTs);
            uint32_t spendTime = GetTimeDiffMs(&endTs, &mtpSession->lastWriteLimitTime[sockId]);
            mtpSession->writeLimitBlockTime[sockId] += spendTime;
        }
        FileLargeDataFrame *frame = (FileLargeDataFrame *)buffer->data;
        ret = MtpProcessOnlyRecvInner(mtpSession, frame, sockId);
        if (ret < 0) {
            return ret;
        }
        buffer->size = ret;
        buffer->isDpaSocketData = false;
        LfQueueUpdateRear(&mtpSession->freeQueueBuffers[sockId]);
        ret = MtpMpWriteDataPipe(mtpSession, sockId, (uint8_t)buffer->bufferId);
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        DFILE_LOGD(TAG, "recv sockid: %u, cnt: %d, fileid %d, blockIndex:%u, ret: %d,"
            "headerlen:%d, transid: %d, recvlen:%d",
            sockId, LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]),  ntohs(frame->fileId),
            ntohl(frame->blockSequence), ret, ntohs(frame->header.length), ntohs(frame->header.transId), buffer->size);
    } while (!MtpSessionCheckCloseFlag(mtpSession) && NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid));
    return NSTACKX_EOK;
}

static int32_t MtpProcessOnlyRecv(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags, bool isDpaSocket)
{
    if (CheckSocketEventError(eventFlags, sockId) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (isDpaSocket) {
        return MtpProcessOnlyRecvWithDpaSock(mtpSession, sockId, eventFlags);
    } else {
        return MtpProcessOnlyRecvWithDFileSock(mtpSession, sockId, eventFlags);
    }
}

static void RecvPostErrorToTransferThead(void *arg)
{
    MtpOnlyRecvThreadCtx *ctx = (MtpOnlyRecvThreadCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    uint8_t sockId = ctx->sockId;
    mtpSession->handleSockFailFlags |= (1u << sockId);
    DFILE_LOGI(TAG, "sockId: %u, flags: %u", sockId, mtpSession->handleSockFailFlags);
}

static void MtpRecvPostError(MtpSession *mtpSession, uint8_t sockId, int ret)
{
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (ret != NSTACKX_EOK &&
        NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
            &expectVal, MTP_MP_PATH_DELETING)) {
        if (MtpPostEvent(mtpSession->node, RecvPostErrorToTransferThead,
            &mtpSession->onlyRecvThreadCtx[sockId]) != NSTACKX_EOK) {
            expectVal = MTP_MP_PATH_DELETING;
            NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
                &expectVal, MTP_MP_PATH_WORKING);
        }
    }
}

static void SendRecvThreadBindCore(const MtpSession *mtpSession, uint8_t sockId)
{
    DFILE_LOGI(TAG, "sockId=%d start", sockId);
    if (mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRED) {
        SetThreadName(DFILE_MTP_RECV_THREAD0_NAME);
        if (mtpSession->cpuStartIdx != -1) {
            int32_t cpuArray[] = {mtpSession->cpuStartIdx + 2};
            size_t len = sizeof(cpuArray) / sizeof(cpuArray[0]);
            BindMtpTransferThreadToTargetCpu(cpuArray, len);
        }
    } else {
        SetThreadName(DFILE_MTP_RECV_THREAD1_NAME);
        if (mtpSession->cpuStartIdx != -1) {
            int32_t cpuArray[] = {mtpSession->cpuStartIdx + 3};
            size_t len = sizeof(cpuArray) / sizeof(cpuArray[0]);
            BindMtpTransferThreadToTargetCpu(cpuArray, len);
        }
    }
}

static void *DFileMtpOnlyRecverHandle(void *arg)
{
    MtpOnlyRecvThreadCtx *ctx = (MtpOnlyRecvThreadCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    uint8_t sockId = ctx->sockId;
    SendRecvThreadBindCore(mtpSession, sockId);
    DFILE_LOGI(TAG, "sockId=%d start mtp recv thread", sockId);

    struct epoll_event events[MAX_EPOLL_SIZE];
    int ret = NSTACKX_EOK;
    int exit = NSTACKX_FALSE;
    while (!MtpSessionCheckCloseFlag(mtpSession) &&
        NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid) && !exit) {
        int nfds = epoll_wait(mtpSession->onlyRecvInfo[sockId].epollFd, events, MAX_EPOLL_SIZE, DEFAULT_WAIT_TIME_MS);
        if (nfds == 0) {
            if (HasEnoughBufferToRecv(mtpSession, sockId)) {
                NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 1);
                ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, EPOLLIN, sockId);
                DFILE_LOGD(TAG, "set EPOLLIN");
            }
        }
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            ret = NSTACKX_EFAILED;
            break;
        }
        for (int i = 0; i < nfds; i++) {
            if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].isValid)) {
                ret = NSTACKX_EOK;
                break;
            }
            mtpEpollTask *task = (mtpEpollTask *)events[i].data.ptr;

            if (task->type == TASK_TYPE_EVENT) {
                HandleMtpEvent(events[i], task);
                continue;
            }
            bool isDpaSocket = false;
            if (task->type == TASK_TYPE_DPA_DATA_SOCKET) {
                isDpaSocket = true;
            }
            ret = MtpProcessOnlyRecv(mtpSession, sockId, events[i].events, isDpaSocket);
            if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
                exit = NSTACKX_TRUE;
            }
            break;
        }
    }
    MtpRecvPostError(mtpSession, sockId, ret);
    DFILE_LOGI(TAG, "DFileMtpOnlyRecvHandle id: %d exit", sockId);
    return NULL;
}

static int32_t AddAcceptSocketToRecvThread(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession == NULL || sockId >= NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGE(TAG, "sockId: %u", sockId);
        return NSTACKX_EINVAL;
    }
    MtpSocket *socket = mtpSession->mtpAcceptSocket[sockId];
    struct epoll_event ev;
    ev.data.ptr = (void *)socket->sockTask;
    ev.events = EPOLLIN;
    DFILE_LOGI(TAG, "epollfd: %d, sockfd: %d", mtpSession->onlyRecvInfo[sockId].epollFd, socket->sockfd);

    if (epoll_ctl(mtpSession->onlyRecvInfo[sockId].epollFd, EPOLL_CTL_ADD, socket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId, socket->sockfd, errno);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t AddDataPipeToEpoll(MtpSession *mtpSession, uint8_t sockId)
{
    if (mtpSession->dataPipe[sockId].isAddedInEpoll) {
        return NSTACKX_EOK;
    }
    struct epoll_event ev;
    ev.data.ptr = (void *)mtpSession->dataPipe[sockId].task;
    ev.events = EPOLLIN;
    if (epoll_ctl(mtpSession->epollFd, EPOLL_CTL_ADD, mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->dataPipe[sockId].pipeFd[PIPE_OUT], errno);
        return NSTACKX_EFAILED;
    }
    mtpSession->dataPipe[sockId].isAddedInEpoll = NSTACKX_TRUE;
    return NSTACKX_EOK;
}

int32_t CreateMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlyRecvThreadInfo *info = &mtpSession->onlyRecvInfo[sockId];
    info->epollFd = CreateEpollDesc();

    if (!IsEpollDescValid(info->epollFd)) {
        DFILE_LOGE(TAG, "dfile mtp recver[%d] epoll create failed", sockId);
            return NSTACKX_EFAILED;
    }

    mtpEventNode *node = CreateMtpEventNode(info->epollFd);
    DFILE_LOGI(TAG, "CreateMtpEventNode info.epollFd [%d]", info->epollFd);
    if (node == NULL) {
        DFILE_LOGE(TAG, "mtp create mtp recver[%d] event node failed", sockId);
        goto FREE_EPOLL;
    }
    info->node = node;
    if (AddAcceptSocketToRecvThread(mtpSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddAcceptSocketToRecvThread failed");
        goto FREE_EPOLL_NODE;
    }
    if (AddDataPipeToEpoll(mtpSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddDataPipeToEpoll failed");
        goto FREE_EPOLL_NODE;
    }
#ifdef ENABLE_IOURING
    if (AddUringToEpoll(mtpSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddUringToEpoll failed");
        goto FREE_EPOLL_NODE;
    }
#endif
    NSTACKX_ATOM_SET(&info->canRecvData, 1);
    NSTACKX_ATOM_SET(&info->isValid, 1);
    NSTACKX_ATOM_SET(&info->isResourceVaild, 1);
    MtpOnlyRecvThreadCtx *ctx = &mtpSession->onlyRecvThreadCtx[sockId];
    ctx->mtpSession = mtpSession;
    ctx->sockId = sockId;
    int ret = PthreadCreate(&(info->tid), NULL, DFileMtpOnlyRecverHandle, ctx);
    if (ret != 0) {
        NSTACKX_ATOM_SET(&info->isValid, 0);
        DFILE_LOGE(TAG, "Create mtp only recver[%d] thread failed, ret %d", sockId, ret);
        goto FREE_EPOLL_NODE;
    }
    return NSTACKX_EOK;
FREE_EPOLL_NODE:
    DestroyMtpEventNode(info->node);
    info->node = NULL;
FREE_EPOLL:
    CloseEpollDesc(info->epollFd);
    info->epollFd = INVALID_EPOLL_DESC;
    NSTACKX_ATOM_SET(&info->isResourceVaild, 0);
    NSTACKX_ATOM_SET(&info->canRecvData, 0);
    NSTACKX_ATOM_SET(&info->isValid, 0);
    return NSTACKX_EFAILED;
}

static void RecvPostErrorToRecvThead(void *arg)
{
    DFILE_LOGD(TAG, "only wake up recv thread, do nothing");
    (void)arg;
}

void ClearMtpOnlyRecvThreadResource(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlyRecvThreadInfo *info = &mtpSession->onlyRecvInfo[sockId];
    if (!(mtpSession->sessionType == MTP_SESSION_TYPE_SERVER && mtpSession->dFileSession->isMultiPathMtp &&
        NSTACKX_ATOM_FETCH(&info->isResourceVaild))) {
        return;
    }
    ClearMtpDataPipe(mtpSession, sockId);
    DestroyMtpEventNode(info->node);
    info->node = NULL;
    DFILE_LOGI(TAG, "info->epollFd:%d, sockid:%u", info->epollFd, sockId);
    CloseEpollDesc(info->epollFd);
    info->epollFd = INVALID_EPOLL_DESC;
#ifndef ENABLE_IOURING
    LfQueueReset(&mtpSession->freeQueueBuffers[sockId]);
#endif
    NSTACKX_ATOM_SET(&info->isResourceVaild, 0);
}

void StopMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId)
{
    MtpOnlyRecvThreadInfo *info = &mtpSession->onlyRecvInfo[sockId];
    if (!(mtpSession->sessionType == MTP_SESSION_TYPE_SERVER && mtpSession->dFileSession->isMultiPathMtp &&
        NSTACKX_ATOM_FETCH(&info->isValid) && info->tid != INVALID_TID)) {
        return;
    }
    DFILE_LOGI(TAG, "begin destroy mtp only recv thread, sockId: %d", sockId);
    NSTACKX_ATOM_SET(&info->isValid, 0);
    (void)MtpPostEvent(mtpSession->onlyRecvInfo[sockId].node,
        RecvPostErrorToRecvThead, &mtpSession->onlyRecvThreadCtx[sockId]);
    PthreadJoin(info->tid, NULL);
    info->tid = INVALID_TID;
    DFILE_LOGI(TAG, "stop mtp only recv thread succ");
}

void DestroyMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId)
{
    StopMtpOnlyRecvThread(mtpSession, sockId);
    ClearMtpOnlyRecvThreadResource(mtpSession, sockId);
}
#endif  /* DFILE_ADAPT_MTP */