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
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_mtp_file.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_session.h"
#include "securec.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_recv.h"
#include "nstackx_dfile_mtp_dpa.h"
#define TAG "nStackXDFileMTP"

#define MTP_SESSION_CLOSE_FLAG 0x01
#define MTP_TLS_SIZE 16295

static bool g_dFileDpaIsUsing = false;
static pthread_mutex_t g_dFileDpaLock = PTHREAD_MUTEX_INITIALIZER;

void SetDpaNoUsing(void)
{
    if (PthreadMutexLock(&g_dFileDpaLock) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return;
    }
    DFILE_LOGI(TAG, "no session using dpa");
    g_dFileDpaIsUsing = false;
    if (PthreadMutexUnlock(&g_dFileDpaLock) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
    }
}

uint8_t CheckIsSupportMtp(DFileSession *session, uint8_t socketIndex)
{
    MtpSocket *mtpSocket = calloc(1, sizeof(MtpSocket));
    if (mtpSocket == NULL) {
        DFILE_LOGE(TAG, "mtp socket malloc fail");
        return NSTACKX_FALSE;
    }

    SocketDesc mtp_sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_MINTP);
    if (mtp_sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "socket create fail, error :%d", GetErrno());
        goto L_END;
    }
    mtpSocket->sockfd = mtp_sockfd;
    session->mtpSocket[socketIndex] = mtpSocket;
    return NSTACKX_TRUE;

L_END:
    free(mtpSocket);
    return NSTACKX_FALSE;
}

static uint8_t IsLocalSupportUnorderTrans(void)
{
#ifdef DFILE_MTP_UNORDER_TRANS
    if (Get1vNOptimiState()) {
        DFILE_LOGI(TAG, "Local Support UnorderTrans");
        return NSTACKX_TRUE;
    }
#endif
    DFILE_LOGI(TAG, "Local Not Support UnorderTrans");
    return NSTACKX_FALSE;
}

static uint8_t IsBothUnorderTrans(const DFileSession *session)
{
    uint32_t remote = session->peerMtpCapability;
    uint32_t local = session->mtpCapability;
    if (!MtpCapsUnorderTrans(local)) {
        DFILE_LOGI(TAG, "Local Not Support UnorderTrans");
        return NSTACKX_FALSE;
    }
    if (!MtpCapsUnorderTrans(remote)) {
        DFILE_LOGI(TAG, "Peer Not Support UnorderTrans");
        return NSTACKX_FALSE;
    }
    DFILE_LOGI(TAG, "Both Support UnorderTrans");
    return NSTACKX_TRUE;
}

static uint8_t IsBothSupportMulticast(const DFileSession *session)
{
    uint32_t remote = session->peerMtpCapability;
    uint32_t local = session->mtpCapability;
    if (!MtpCapsMulticast(local)) {
        DFILE_LOGI(TAG, "Local Not Support Multicast");
        return NSTACKX_FALSE;
    }
    if (!MtpCapsMulticast(remote)) {
        DFILE_LOGI(TAG, "Peer Not Support Multicast");
        return NSTACKX_FALSE;
    }
    DFILE_LOGI(TAG, "Both Support Multicast");
    return NSTACKX_TRUE;
}

bool IsBothSupportMtp(const uint8_t local, const uint8_t remote)
{
    if (local == NSTACKX_TRUE && remote == NSTACKX_TRUE) {
        return true;
    }
    return false;
}

static void SetMtpSocketSendpageSize(MtpSocket *clientSocket)
{
    int ret;
    int size = MTP_MAX_SENDPAGE_MSG;
    ret = setsockopt(clientSocket->sockfd, SOL_MTP, MTP_SENDPAGE_MSG_SIZE, &size, sizeof(size));
    if (ret < 0) {
        DFILE_LOGW(TAG, "mtp set socket sendpage msg size failed, errno:%d", errno);
    }
}

static int32_t CreateMtpDpaCtrlConnInner(MtpSession *mtpSession, uint8_t skIndex, struct sockaddr_in *addr)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    if (ConnectMtpServerWithTargetDev(dFileSession, mtpSession->dpaCtx->mtpDpaCtlSocket, addr,
        &dFileSession->socket[skIndex]->srcAddr, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp client fail");
        return NSTACKX_EFAILED;
    }

    if (MtpCapsSetPipeSize(dFileSession->peerMtpCapability)) {
        SetMtpSocketSendpageSize(mtpSession->dpaCtx->mtpDpaCtlSocket);
    }
    int32_t ret;
    if (mtpSession->fileManager->keyLen > 0 || mtpSession->fileManager->addPathKeyLen > 0) {
        ret = setsockopt(mtpSession->dpaCtx->mtpDpaCtlSocket->sockfd, SOL_TLS, TLS_TX,
            &mtpSession->tlsKey[skIndex], sizeof(mtpSession->tlsKey[skIndex]));
        if (ret < 0) {
            DFILE_LOGE(TAG, "mtp client set tls key failed, ret:%d, errno:%d", ret, errno);
            return NSTACKX_EFAILED;
        }
    }
    SetMtpKeepAlive(mtpSession->dpaCtx->mtpDpaCtlSocket->sockfd);
    DFILE_LOGI(TAG, "create mtp dpa ctrl connect client success");
    return NSTACKX_EOK;
}

static int AddMtpSocketToDpaEpoll(MtpSession *mtpSession, MtpSocket *socket, mtpEpollTaskType type)
{
    if (socket == NULL) {
        DFILE_LOGE(TAG, "invalid sock");
        return NSTACKX_EFAILED;
    }

    if (socket->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "socket fd is invalid");
        return NSTACKX_EFAILED;
    }

    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed");
        return NSTACKX_EFAILED;
    }
    socket->sockTask = mtpSockTask;
    struct epoll_event ev;
    mtpSockTask->type = type;
    mtpSockTask->sockId = 0;
    ev.data.ptr = (void *)mtpSockTask;
    ev.events = EPOLLIN;
    DFILE_LOGI(TAG, "epoll type is %d, mtpSession->dpactx.epollFd: %d, sockfd: %d",
        mtpSockTask->type, mtpSession->dpaCtx->epollFd, socket->sockfd);

    if (epoll_ctl(mtpSession->dpaCtx->epollFd, EPOLL_CTL_ADD, socket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, fd: %d, errno: %d", socket->sockfd, errno);
        free(mtpSockTask);
        return NSTACKX_EFAILED; /* mtpSockTask will free when close fd, no need free here */
    }

    DFILE_LOGI(TAG, "dpa Socket added to epoll successfully, fd: %d", socket->sockfd);
    return NSTACKX_EOK;
}

static int32_t CreateMtpDpaCtrlConnClient(MtpSession *mtpSession, uint8_t skIndex, struct sockaddr_in *addr)
{
    MtpSocket *mtpSocket = calloc(1, sizeof(MtpSocket));
    if (mtpSocket == NULL) {
        DFILE_LOGE(TAG, "mtp socket malloc fail");
        return NSTACKX_EFAILED;
    }

    SocketDesc mtp_sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_MINTP);
    if (mtp_sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "socket create fail, error :%d", GetErrno());
        free(mtpSocket);
        return NSTACKX_EFAILED;
    }
    mtpSocket->sockfd = mtp_sockfd;
    mtpSession->dpaCtx->mtpDpaCtlSocket = mtpSocket;
    int32_t ret = CreateMtpDpaCtrlConnInner(mtpSession, skIndex, addr);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp ctl conn failed");
        goto L_ERR_CLOSE_SOCKET;
    }

    if (AddMtpSocketToDpaEpoll(mtpSession, mtpSession->dpaCtx->mtpDpaCtlSocket, TASK_TYPE_DPA_CTRL_SOCKET)) {
        DFILE_LOGE(TAG, "add mtp ctl socket to epoll failed");
        goto L_ERR_CLOSE_SOCKET;
    }
    mtpSession->dpaCtx->hasConn = true;
    DFILE_LOGI(TAG, "create mtp ctl conn success");
    return NSTACKX_EOK;

L_ERR_CLOSE_SOCKET:
    DestroyMtpSocket(mtpSocket);
    mtpSession->dpaCtx->mtpDpaCtlSocket = NULL;
    return NSTACKX_EFAILED;
}

static int32_t CreateMtpDpaDataConnClient(MtpSession *mtpSession, uint8_t skIndex, struct sockaddr_in *addr)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    bool isIp4 = dFileSession->socket[skIndex]->dstAddr.sin_family == AF_INET;
    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(mtpSession->dFileSession, skIndex);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "search peerinfo by sock id %u failed", skIndex);
        return NSTACKX_EFAILED;
    }

    if (mtpSession->localUseDpa) {
        addr->sin_port = peerInfo->dpaPort;
        addr->sin_port = htons(addr->sin_port);
        DFILE_LOGI(TAG, "mtp dpa start udx client id %u, server port:%u", dFileSession->sessionId, peerInfo->dpaPort);
        int ret = UdxDssStartClient(dFileSession->sessionId, addr, sizeof(struct sockaddr_in), NULL, 0);
        if (ret != 0) {
            DFILE_LOGE(TAG, "notify dpa create client failed, ret %d", ret);
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "create udx client succ");
        return NSTACKX_EOK;
    } else {
        // remote has dpa, local hasn't, need create tcp conn
        if (isIp4) {
            addr->sin_port = peerInfo->dpaPort;
            addr->sin_port = htons(addr->sin_port);
        } else {
            ((struct sockaddr_in6*)addr)->sin6_port = peerInfo->dpaPort;
        }

        Socket *socket = ClientSocketWithTargetDev(NSTACKX_PROTOCOL_TCP, addr, NULL, NSTACKX_TRUE);
        if (socket == NULL) {
            DFILE_LOGE(TAG, "create dpa tcp socket failed");
            return NSTACKX_EFAILED;
        }
        mtpSession->dpaCtx->dpaSock.socket = socket;
        mtpSession->dpaCtx->dpaSock.sockId = skIndex;
        mtpSession->dpaCtx->isNeedAddToEpoll = true;
        DFILE_LOGI(TAG, "mtp dpa start client succ");
        return NSTACKX_EOK;
    }
}

static void NotifyTransferDpaEnable(void *arg)
{
    DFILE_LOGI(TAG, "NotifyTransferDpaEnable invoked");
    MtpSession *mtpSession = (MtpSession *)arg;
    mtpSession->isDpaEnable = true;
    mtpSession->dpaCtx->needWakeUp = true;
}

static void DFileMtpDpaSenderInit(MtpSession *mtpSession, uint8_t skIndex, struct sockaddr_in *addr)
{
    if (PthreadMutexLock(&g_dFileDpaLock) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return;
    }
    if (g_dFileDpaIsUsing) {
        DFILE_LOGI(TAG, "dpa is using");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        return;
    }
    if (CreateMtpDpaThread(mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp dpa thread failed");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        return;
    }
    struct sockaddr_in tmpAddr;
    (void)memcpy_s(&tmpAddr, sizeof(struct sockaddr_in), addr, sizeof(struct sockaddr_in));
    if (CreateMtpDpaDataConnClient(mtpSession, skIndex, &tmpAddr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp dpa data conn failed");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        StopMtpDpaThread(mtpSession);
        ClearMtpDpaThreadResource(mtpSession, true);
        return;
    }
    if (CreateMtpDpaCtrlConnClient(mtpSession, skIndex, addr) != NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        StopMtpDpaThread(mtpSession);
        ClearMtpDpaThreadResource(mtpSession, true);
        DFILE_LOGE(TAG, "create mtp ctrl conn failed");
        return;
    }
    if (MtpPostEvent(mtpSession->node, NotifyTransferDpaEnable, mtpSession) != NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        StopMtpDpaThread(mtpSession);
        ClearMtpDpaThreadResource(mtpSession, true);
        DFILE_LOGE(TAG, "notify transfer thread enable dpa failed");
        return;
    }
    DFILE_LOGI(TAG, "session %d using dpa", mtpSession->dFileSession->sessionId);
    g_dFileDpaIsUsing = true;
    (void)PthreadMutexUnlock(&g_dFileDpaLock);
    DFILE_LOGI(TAG, "dpa sender init succ, local dpa is %d", mtpSession->localUseDpa);
}

static int32_t DFileMtpSenderPrepare(MtpSession *mtpSession, uint8_t skIndex)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    struct sockaddr_in sockAddr;
    struct sockaddr_in6 sockAddr6;
    if (dFileSession->socket[skIndex] == NULL) {
        DFILE_LOGE(TAG, "DFile socket is NULL");
        return NSTACKX_EFAILED;
    }
    bool isIp4 = dFileSession->socket[skIndex]->dstAddr.sin_family == AF_INET;
    struct sockaddr_in *addr = isIp4 ? &sockAddr : (struct sockaddr_in *)&sockAddr6;
    socklen_t addrLen = isIp4 ? sizeof(sockAddr) : sizeof(sockAddr6);

    (void)memcpy_s(addr, addrLen, &dFileSession->socket[skIndex]->dstAddr, addrLen);
    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(dFileSession, skIndex);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "peerInfo NULL");
        return NSTACKX_EFAILED;
    }

    if (isIp4) {
        sockAddr.sin_port = peerInfo->mtpPort;
    } else {
        sockAddr6.sin6_port = peerInfo->mtpPort;
    }
    if (ConnectMtpServerWithTargetDev(dFileSession, mtpSession->mtpSocket[skIndex], addr,
        &dFileSession->socket[skIndex]->srcAddr, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp client fail");
        return NSTACKX_EFAILED;
    }
    if (mtpSession->dFileSession->isMultiPathMtp) {
        if (DFileSetMintpSocketNonBlocking(mtpSession->mtpSocket[skIndex]->sockfd, 1) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "set mtp client non block fail");
            return NSTACKX_EFAILED;
        }
    }
    if (MtpCapsSetPipeSize(dFileSession->peerMtpCapability)) {
        SetMtpSocketSendpageSize(mtpSession->mtpSocket[skIndex]);
    }

    if ((skIndex == 0 && mtpSession->fileManager->keyLen > 0) ||
        (skIndex == 1 && mtpSession->fileManager->addPathKeyLen > 0)) {
        int ret = setsockopt(mtpSession->mtpSocket[skIndex]->sockfd, SOL_TLS, TLS_TX,
            &mtpSession->tlsKey[skIndex], sizeof(mtpSession->tlsKey[skIndex]));
        if (ret < 0) {
            DFILE_LOGE(TAG, "mtp client set tls key failed, ret:%d, errno:%d", ret, errno);
            return NSTACKX_EFAILED;
        }
    }
    SetMtpKeepAlive(mtpSession->mtpSocket[skIndex]->sockfd);
    if (mtpSession->dFileSession->isMultiPathMtp &&
        mtpSession->isUseDpa && mtpSession->dFileSession->linkType[skIndex] == DFILE_LINK_WIRELESS) {
        DFileMtpDpaSenderInit(mtpSession, skIndex, addr);
    }
    DFILE_LOGI(TAG, "create mtp client success");
    return NSTACKX_EOK;
}

int CheckIfMtpSocketValid(MtpSession *mtpSession, uint16_t skIndex)
{
    return mtpSession->activePathFlags & (1u << skIndex);
}

int AddMultiPathToEpoll(MtpSession *mtpSession, uint16_t skIndex)
{
    if (skIndex >= NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGE(TAG, "MTP socket index %d is invalid", skIndex);
        return NSTACKX_EFAILED;
    }
    MtpSocket *socket = mtpSession->mtpSocket[skIndex];
    if (socket == NULL) {
        DFILE_LOGE(TAG, "MTP socket is NULL at path index %d", skIndex);
        return NSTACKX_EFAILED;
    }

    if (socket->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "MTP socket fd is invalid at path index %d", skIndex);
        return NSTACKX_EFAILED;
    }

    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed");
        return NSTACKX_EFAILED;
    }
    socket->sockTask = mtpSockTask;
    struct epoll_event ev;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        ev.events = EPOLLIN | EPOLLOUT | EPOLLRDHUP;
    } else {
        ev.events = EPOLLIN | EPOLLRDHUP;
    }
    mtpSockTask->type = TASK_TYPE_SOCKET;
    mtpSockTask->sockId = skIndex;
    ev.data.ptr = (void *)mtpSockTask;
    ev.events = EPOLLIN;
    DFILE_LOGI(TAG, "epoll type is %d, mtpSession->epollFd: %d, sockfd: %d",
        mtpSockTask->type, mtpSession->epollFd, socket->sockfd);

    if (epoll_ctl(mtpSession->epollFd, EPOLL_CTL_ADD, socket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, path: %d, fd: %d, errno: %d", skIndex, socket->sockfd, errno);
        return NSTACKX_EFAILED; /* mtpSockTask will free when close fd, no need free here */
    }
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT && mtpSession->dFileSession->isMultiPathMtp &&
        CreateMtpOnlySendThread(mtpSession, skIndex)) {
        DFILE_LOGE(TAG, "Create mtp transfer onlySendThread failed");
        return NSTACKX_EFAILED;
    }
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        mtpSession->activePathFlags |= (1u << skIndex);
        mtpSession->socketCanSendData[skIndex] = NSTACKX_TRUE;
    }

    DFILE_LOGI(TAG, "Socket added to epoll successfully, path: %d, fd: %d", skIndex, socket->sockfd);
    return NSTACKX_EOK;
}

static int32_t DFileMtpDpaRecverInit(MtpSession *mtpSession, struct sockaddr_in *sockAddr, uint8_t skIndex)
{
    Socket *socket = ServerSocket(NSTACKX_PROTOCOL_TCP, sockAddr);
    if (socket == NULL) {
        return NSTACKX_EFAILED;
    }

    if (CheckFdSetSize(socket->sockfd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "CheckFdSetSize failed");
        CloseSocket(socket);
        return NSTACKX_EFAILED;
    }
    mtpSession->dpaCtx->dpaSock.socket = socket;
    mtpSession->dpaCtx->dpaSock.sockId = skIndex;
    mtpSession->dpaCtx->dpaPort = ntohs(socket->srcAddr.sin_port);
    DFILE_LOGI(TAG, "create dpa server socket %d", socket->sockfd);
    int32_t optVal = 0;
    socklen_t optLen = sizeof(optVal);
    if (getsockopt(socket->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&optVal, &optLen) == 0) {
        DFILE_LOGI(TAG, "default recv buf is %d bytes", optVal);
    }

    return NSTACKX_EOK;
}

static int32_t CreateMtpDpaDataConnServer(MtpSession *mtpSession, uint8_t skIndex)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    struct sockaddr_in localAddr;
    (void)memcpy_s(&localAddr, sizeof(localAddr), &dFileSession->socket[skIndex]->srcAddr, sizeof(struct sockaddr_in));
    if (mtpSession->localUseDpa) {
        localAddr.sin_port = 0;
        DFILE_LOGI(TAG, "notify udx create server session_id %u", dFileSession->sessionId);
        int ret = UdxDssStartServer(dFileSession->sessionId, &localAddr,
            sizeof(struct sockaddr_in), NULL, 0);
        if (ret != 0) {
            DFILE_LOGE(TAG, "notify udx create server failed, ret %d", ret);
            return NSTACKX_EFAILED;
        }
        mtpSession->dpaCtx->dpaPort = ntohs(localAddr.sin_port);
        DFILE_LOGI(TAG, "notify udx create server succ, udx server port %u", mtpSession->dpaCtx->dpaPort);
    } else {
        localAddr.sin_port = 0;
        if (DFileMtpDpaRecverInit(mtpSession, &localAddr, skIndex) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "DFileMtpDpaRecverInit failed");
            return NSTACKX_EFAILED;
        }

        if (AddDpaSocketToEpoll(mtpSession->dpaCtx->epollFd,
            &mtpSession->dpaCtx->dpaSock, TASK_TYPE_DPA_DATA_LISTEN_SOCKET, EPOLLIN) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "dpa socket add to epoll failed");
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "mtp dpa create server succ");
    }
    return NSTACKX_EOK;
}

static void DFileMtpDpaReceiverInit(MtpSession *mtpSession, uint8_t skIndex)
{
    if (PthreadMutexLock(&g_dFileDpaLock) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return;
    }
    if (g_dFileDpaIsUsing) {
        DFILE_LOGE(TAG, "dpa is using");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        return;
    }
    if (CreateMtpDpaThread(mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp dpa thread failed");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        return;
    }
    if (CreateMtpDpaDataConnServer(mtpSession, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp dpa data conn server failed");
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        StopMtpDpaThread(mtpSession);
        ClearMtpDpaThreadResource(mtpSession, true);
        return;
    }
    if (MtpPostEvent(mtpSession->node, NotifyTransferDpaEnable, mtpSession) != NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&g_dFileDpaLock);
        StopMtpDpaThread(mtpSession);
        ClearMtpDpaThreadResource(mtpSession, true);
        DFILE_LOGE(TAG, "notify transfer thread enable dpa failed");
        return;
    }
    DFILE_LOGI(TAG, "session %d using dpa", mtpSession->dFileSession->sessionId);
    g_dFileDpaIsUsing = true;
    (void)PthreadMutexUnlock(&g_dFileDpaLock);
    DFILE_LOGI(TAG, "dpa receiver init succ, local dpa is %d", mtpSession->localUseDpa);
}

static int32_t DFileMtpReceiverPrepare(MtpSession *mtpSession, uint8_t skIndex)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    if (dFileSession->socket[skIndex] == NULL) {
        DFILE_LOGE(TAG, "DFile socket is NULL");
        return NSTACKX_EFAILED;
    }
    if (CreateMtpServer(mtpSession->mtpSocket[skIndex], &dFileSession->socket[skIndex]->srcAddr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp server fail");
        return NSTACKX_EFAILED;
    }
    if (mtpSession->dFileSession->isMultiPathMtp &&
        mtpSession->isUseDpa && mtpSession->dFileSession->linkType[skIndex] == DFILE_LINK_WIRELESS) {
        DFileMtpDpaReceiverInit(mtpSession, skIndex);
    }
    DFILE_LOGI(TAG, "create mtp server success");
    return NSTACKX_EOK;
}

int32_t DFileMtpTransferPrepare(MtpSession *mtpSession, uint8_t skIndex)
{
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        return DFileMtpSenderPrepare(mtpSession, skIndex);
    }
    return DFileMtpReceiverPrepare(mtpSession, skIndex);
}

int32_t CheckMtpSocketsValidity(MtpSession *mtpSession, uint8_t skIndex)
{
    if (mtpSession == NULL || skIndex >= NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGE(TAG, "mtpSession is NULL or mtp socket index %u is invalid", skIndex);
        return NSTACKX_EFAILED;
    }

    if (mtpSession->mtpSocket[skIndex] == NULL) {
        DFILE_LOGI(TAG, "mtp socket is NULL at index %d", skIndex);
        return NSTACKX_EFAILED;
    }
    if (mtpSession->mtpSocket[skIndex]->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "mtp socket fd is invalid at index %d", skIndex);
        return NSTACKX_EFAILED;
    }

    DFILE_LOGI(TAG, "MtpSocket at path %d is valid, fd: %d", skIndex, mtpSession->mtpSocket[skIndex]->sockfd);
    return NSTACKX_EOK;
}

static int32_t MtpEventModuleInit(MtpSession *mtpSession)
{
    mtpEventNode *node = CreateMtpEventNode(mtpSession->epollFd);
    if (node == NULL) {
        DFILE_LOGE(TAG, "mtp create mtp event node failed");
        return NSTACKX_EFAILED;
    }
    mtpSession->node = node;
    return NSTACKX_EOK;
}

static int32_t CreateMtpThread(MtpSession *mtpSession)
{
    if (CheckMtpSocketsValidity(mtpSession, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MTP sockets validity check failed, all paths are invalid");
        return NSTACKX_EINVAL;
    }

    mtpSession->epollFd = CreateEpollDesc();
    if (!IsEpollDescValid(mtpSession->epollFd)) {
        DFILE_LOGE(TAG, "dfile mtp epoll create failed");
        return NSTACKX_EINVAL;
    }

    if (MtpEventModuleInit(mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dfile mtp event module failed");
        goto L_ERR_THREAD;
    }

    if (DFileMtpTransferPrepare(mtpSession, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dfile mtp transfer prepare failed");
        goto L_ERR_EVENT_MODULE;
    }

    if (AddMultiPathToEpoll(mtpSession, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Register mtp session epoll task failed");
        goto L_ERR_EVENT_MODULE;
    }

    int ret = PthreadCreate(&(mtpSession->mtpTransferTid), NULL, DFileMtpTransferHandle, mtpSession);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create mtp transfer thread failed, ret %d", ret);
        goto L_ERR_ONLY_SEND_THREAD;
    }

    ret = PthreadCreate(&(mtpSession->mtpFileTid), NULL, DFileMtpFileHandle, mtpSession);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create mtp file thread failed, ret %d", ret);
        goto L_ERR_FILE_THREAD;
    }

    DFILE_LOGI(TAG, "create mtp all thread success");
    return NSTACKX_EOK;

L_ERR_FILE_THREAD:
    mtpSession->closeFlag |= MTP_SESSION_CLOSE_FLAG;
    SemPost(&mtpSession->mtpTransferTaskQueueWait);
    PthreadJoin(mtpSession->mtpTransferTid, NULL);
    mtpSession->mtpTransferTid = INVALID_TID;
L_ERR_ONLY_SEND_THREAD:
    mtpSession->closeFlag |= MTP_SESSION_CLOSE_FLAG;
    DestroyMtpOnlySendThread(mtpSession, 0);
L_ERR_EVENT_MODULE:
    DestroyMtpEventNode(mtpSession->node);
L_ERR_THREAD:
    CloseEpollDesc(mtpSession->epollFd);
    mtpSession->epollFd = INVALID_EPOLL_DESC;
    return NSTACKX_EFAILED;
}

static int32_t MtpSessionWaitInit(MtpSession *session)
{
    if (SemInit(&session->mtpTransferTaskQueueWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp transfer task queue wait init failed");
        return NSTACKX_EFAILED;
    }

    if (SemInit(&session->mtpFileTaskQueueWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp file task queue wait init failed");
        SemDestroy(&session->mtpTransferTaskQueueWait);
        return NSTACKX_EFAILED;
    }

    if (SemInit(&session->mtpReceiverWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp receiver wait init failed");
        SemDestroy(&session->mtpFileTaskQueueWait);
        SemDestroy(&session->mtpTransferTaskQueueWait);
        return NSTACKX_EFAILED;
    }

    if (SemInit(&session->mtpFileThreadExitWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp file thread exit wait init failed");
        SemDestroy(&session->mtpReceiverWait);
        SemDestroy(&session->mtpFileTaskQueueWait);
        SemDestroy(&session->mtpTransferTaskQueueWait);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static void MtpSessionWaitDeInit(MtpSession *session)
{
    SemDestroy(&session->mtpFileTaskQueueWait);
    SemDestroy(&session->mtpTransferTaskQueueWait);
    SemDestroy(&session->mtpReceiverWait);
    SemDestroy(&session->mtpFileThreadExitWait);
}

static void ClearMtpTransferTaskQueue(MtpSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->mtpTransferTaskQueue) {
        MtpTransferTask *node = (MtpTransferTask *)pos;
        ListRemoveNode(&node->list);
        DestroyMtpTransferTask(node);
    }
}

static void ClearMtpFileTaskQueue(MtpSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->mtpFileTaskQueue) {
        MtpFileTask *node = (MtpFileTask *)pos;
        ListRemoveNode(&node->list);
        DestroyMtpFileTask(node);
    }
}

void ClearMtpSendInfoList(List *mtpPacketList)
{
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, mtpPacketList)
    {
        ListRemoveNode(pos);
        free(pos);
    }
}

static void MtpMpFree(MtpSession *mtpSession)
{
    if (mtpSession->dFileSession->isMultiPathMtp) {
#ifdef ENABLE_IOURING
        LibUringDestroy(mtpSession, 0);
        LibUringDestroy(mtpSession, 1);
#endif
        LfQueueDestroy(&mtpSession->freeQueueBuffers[0]);
        LfQueueDestroy(&mtpSession->freeQueueBuffers[1]);
        MtpMpDestroyDataPipe(mtpSession, 0);
        MtpMpDestroyDataPipe(mtpSession, 1);
        ClearMtpSendInfoList(&mtpSession->mtpSendInfoList[0]);
        ClearMtpSendInfoList(&mtpSession->mtpSendInfoList[1]);
    }
}

static int32_t MtpMpInit(MtpSession *mtpSession)
{
    if (mtpSession->dFileSession->isMultiPathMtp) {
        mtpSession->bufferPoolSize = BUFFER_POOL_SIZE;
        mtpSession->bufferSize = BUFFER_SIZE;
        mtpSession->USBSockId = mtpSession->dFileSession->linkType[0] == DFILE_LINK_WIRED ? 0 : 1;
        ListInitHead(&mtpSession->swapMtpSendInfoList[0]);
        ListInitHead(&mtpSession->swapMtpSendInfoList[1]);
        ListInitHead(&mtpSession->mtpSendInfoList[0]);
        ListInitHead(&mtpSession->mtpSendInfoList[1]);
#ifdef ENABLE_IOURING
        if (!mtpSession->dFileSession->notUseIoUring) {
            DFILE_LOGI(TAG, "use iouring");
        } else {
            DFILE_LOGI(TAG, "not use iouring");
        }
        if (LibUringInit(mtpSession, BUFFER_POOL_SIZE, 0) < 0) {
            DFILE_LOGE(TAG, "LibUringInit 0 failed");
            return NSTACKX_EFAILED;
        }

        if (LibUringInit(mtpSession, BUFFER_POOL_SIZE, 1) < 0) {
            DFILE_LOGE(TAG, "LibUringInit 1 failed");
            goto FREE_LIBURING0;
        }
#else
        DFILE_LOGI(TAG, "not use iouring");
#endif
        /* 创建无锁栈 */
        if (LfQueueInit(&mtpSession->freeQueueBuffers[0], BUFFER_POOL_SIZE, BUFFER_SIZE) < 0) {
            DFILE_LOGE(TAG, "LfQueueInit0 failed");
            goto FREE_LIBURING1;
        }

        if (LfQueueInit(&mtpSession->freeQueueBuffers[1], BUFFER_POOL_SIZE, BUFFER_SIZE) < 0) {
            DFILE_LOGE(TAG, "LfQueueInit1 failed");
            goto FREE_QUEUE0;
        }

        if (MtpMpInitDataPipe(mtpSession) != NSTACKX_EOK) {
            goto FREE_QUEUE1;
        }

        if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
            mtpSession->socketCanSendData[0] = NSTACKX_TRUE;
            mtpSession->socketCanSendData[1] = NSTACKX_TRUE;
            mtpSession->epollTimeOut = 0;
        }
    }
    return NSTACKX_EOK;
FREE_QUEUE1:
    LfQueueDestroy(&mtpSession->freeQueueBuffers[1]);
FREE_QUEUE0:
    LfQueueDestroy(&mtpSession->freeQueueBuffers[0]);
FREE_LIBURING1:
#ifdef ENABLE_IOURING
    LibUringDestroy(mtpSession, 1);
FREE_LIBURING0:
    LibUringDestroy(mtpSession, 0);
#endif
    return NSTACKX_EFAILED;
}

static int32_t MtpSessionBaseInit(DFileSession *dFileSession, MtpSession *mtpSession)
{
    if (dFileSession->mtpSocket[0] == NULL) {
        DFILE_LOGE(TAG, "mtp socket has been destroyed.");
        return NSTACKX_EFAILED;
    }
    mtpSession->dFileSession = dFileSession;
    mtpSession->maxFrameSize = MTP_MAX_FRAME;
    mtpSession->usbType = DFILE_USB2;
    mtpSession->mtpBuffer = (uint8_t *)calloc(mtpSession->maxFrameSize, sizeof(uint8_t));
    if (mtpSession->mtpBuffer == NULL) {
        DFILE_LOGE(TAG, "calloc mtp buffer failed");
        return NSTACKX_EFAILED;
    }
    mtpSession->sessionType = (MtpSessionType)dFileSession->sessionType;
    DFILE_LOGE(TAG, "sessionType:%u, isMultiPathMtp: %u",
        mtpSession->sessionType, mtpSession->dFileSession->isMultiPathMtp);
    if (MtpMpInit(mtpSession) != NSTACKX_EOK) {
        free(mtpSession->mtpBuffer);
        mtpSession->mtpBuffer = NULL;
        DFILE_LOGE(TAG, "MtpMpInit failed");
        return NSTACKX_EFAILED;
    }
    mtpSession->mtpSocket[0] = dFileSession->mtpSocket[0];
    DFileSetSockTosMtp(mtpSession->mtpSocket[0]->sockfd, dFileSession->tos);
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        mtpSession->receiverStatus = MTP_RECEIVER_STATUS_HEADER;
    }
    mtpSession->fileManager = dFileSession->fileManager;
    size_t msgSize = MTP_TLS_SIZE;
    if (MtpCapsSetPipeSize(mtpSession->dFileSession->peerMtpCapability)) {
        msgSize = MTP_MAX_SENDPAGE_MSG;
    }
    mtpSession->msgSize = msgSize;
    if (mtpSession->fileManager->keyLen > 0) {
        if (UpdateMtpKey(mtpSession, 0) != NSTACKX_EOK) {
            free(mtpSession->mtpBuffer);
            mtpSession->mtpBuffer = NULL;
            MtpMpFree(mtpSession);
            return NSTACKX_EFAILED;
        }
    }
    ListInitHead(&mtpSession->mtpTransferTaskQueue);
    ListInitHead(&mtpSession->mtpFileTaskQueue);
    ListInitHead(&mtpSession->mtpBreakQueue);
    mtpSession->isUseDpa = dFileSession->isUseDpa;
    mtpSession->localUseDpa = dFileSession->localUseDpa;
    return NSTACKX_EOK;
}

static int32_t MtpSessionMutexInit(MtpSession *mtpSession)
{
    if (PthreadMutexInit(&mtpSession->mtpTransferTaskQueueLock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp transfer thread mutex init failed");
        goto L_ERR_MTP_TRANSFER_TASK_QUEUE_LOCK;
    }
    if (PthreadMutexInit(&mtpSession->mtpFileTaskQueueLock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp file thread mutex init failed");
        goto L_ERR_MTP_FILE_TASK_QUEUE_LOCK;
    }
    if (PthreadMutexInit(&mtpSession->transferThreadWorkingLock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp file thread mutex init failed");
        goto L_ERR_MTP_TRANSFER_THREAD_WORKING_LOCK;
    }
    if (PthreadMutexInit(&mtpSession->swapMtpSendInfoListLock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp file thread mutex init failed");
        goto L_ERR_MTP_SWAP_SENDINFO_LIST_LOCK;
    }
    mtpSession->isTransferThreadWorking =
        mtpSession->sessionType == MTP_SESSION_TYPE_SERVER ? NSTACKX_TRUE : NSTACKX_FALSE;

    return NSTACKX_EOK;
L_ERR_MTP_SWAP_SENDINFO_LIST_LOCK:
    PthreadMutexDestroy(&mtpSession->transferThreadWorkingLock);
L_ERR_MTP_TRANSFER_THREAD_WORKING_LOCK:
    PthreadMutexDestroy(&mtpSession->mtpFileTaskQueueLock);
L_ERR_MTP_FILE_TASK_QUEUE_LOCK:
    PthreadMutexDestroy(&mtpSession->mtpTransferTaskQueueLock);
L_ERR_MTP_TRANSFER_TASK_QUEUE_LOCK:
    return NSTACKX_EFAILED;
}

static void MtpSessionMutexDestroy(MtpSession *mtpSession)
{
    PthreadMutexDestroy(&mtpSession->swapMtpSendInfoListLock);
    PthreadMutexDestroy(&mtpSession->transferThreadWorkingLock);
    PthreadMutexDestroy(&mtpSession->mtpFileTaskQueueLock);
    PthreadMutexDestroy(&mtpSession->mtpTransferTaskQueueLock);
}

static void DestroyMtpPipe(MtpSession *mtpSession)
{
    if (mtpSession->mtpPipe[PIPE_OUT] != INVALID_PIPE_DESC) {
        CloseDesc(mtpSession->mtpPipe[PIPE_OUT]);
        mtpSession->mtpPipe[PIPE_OUT] = INVALID_PIPE_DESC;
    }
    if (mtpSession->mtpPipe[PIPE_IN] != INVALID_PIPE_DESC) {
        CloseDesc(mtpSession->mtpPipe[PIPE_IN]);
        mtpSession->mtpPipe[PIPE_IN] = INVALID_PIPE_DESC;
    }
}

static int32_t CreateMtpPipe(MtpSession *mtpSession)
{
    if (pipe(mtpSession->mtpPipe) < 0) {
        DFILE_LOGE(TAG, "create pipe errno: %d", errno);
        return NSTACKX_EFAILED;
    }

    int32_t ret;
    DFileSession *session = mtpSession->dFileSession;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER && MtpCapsSetPipeSize(session->mtpCapability)) {
        ret = fcntl(mtpSession->mtpPipe[PIPE_IN], F_SETPIPE_SZ, MTP_MAX_PIPE_SIZE);
        if (ret < 0) {
            DFILE_LOGW(TAG, "set mtp pipe size failed: %d", errno);
        }
    }
    ret = fcntl(mtpSession->mtpPipe[PIPE_IN], F_GETPIPE_SZ);

    return NSTACKX_EOK;
}

static void DestroyMtpFileFdPipe(MtpSession *mtpSession)
{
    if (mtpSession->mtpFileFdPipe[PIPE_OUT] != INVALID_PIPE_DESC) {
        CloseDesc(mtpSession->mtpFileFdPipe[PIPE_OUT]);
        mtpSession->mtpFileFdPipe[PIPE_OUT] = INVALID_PIPE_DESC;
    }
    if (mtpSession->mtpFileFdPipe[PIPE_IN] != INVALID_PIPE_DESC) {
        CloseDesc(mtpSession->mtpFileFdPipe[PIPE_IN]);
        mtpSession->mtpFileFdPipe[PIPE_IN] = INVALID_PIPE_DESC;
    }
}

static int32_t CreateMtpFileFdPipe(MtpSession *mtpSession)
{
    if (pipe(mtpSession->mtpFileFdPipe) < 0) {
        DFILE_LOGE(TAG, "create pipe errno: %d", errno);
        return NSTACKX_EFAILED;
    }

    int32_t ret = fcntl(mtpSession->mtpFileFdPipe[PIPE_IN], F_SETPIPE_SZ, MTP_MAX_PIPE_SIZE);
    if (ret < 0) {
        DFILE_LOGW(TAG, "set mtp pipe size failed: %d", errno);
    }
    DFILE_LOGI(TAG, "set mtpFileFdPipe size: %d", ret);

    return NSTACKX_EOK;
}

static int32_t MtpSessionResourcesInit(MtpSession *mtpSession)
{
    if (MtpSessionWaitInit(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_WAIT_INIT;
    }

    if (MtpSessionMutexInit(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_MUTEX_INIT;
    }

    if (CreateMtpPipe(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_CREATE_PIPE;
    }

    if (CreateMtpFileFdPipe(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_CREATE_FILE_FD_PIPE;
    }
    return NSTACKX_EOK;

L_ERR_MTP_CREATE_FILE_FD_PIPE:
    DestroyMtpPipe(mtpSession);
L_ERR_MTP_CREATE_PIPE:
    MtpSessionMutexDestroy(mtpSession);
L_ERR_MTP_MUTEX_INIT:
    MtpSessionWaitDeInit(mtpSession);
L_ERR_MTP_WAIT_INIT:
    return NSTACKX_EFAILED;
}

static int32_t GetSmallCpuCnt(void)
{
    int fd = open("/sys/devices/system/cpu/core_ctl/cluster0/active_cpus", O_RDONLY);
    if (fd < 0) {
        DFILE_LOGE(TAG, "open active cpus failed, errno %d", errno);
        return -1;
    }
    char buf[16] = {0};
    if (read(fd, buf, sizeof(buf) - 1) <= 0) {
        DFILE_LOGE(TAG, "read active cpus failed, errno %d", errno);
        close(fd);
        return -1;
    }
    close(fd);
    char *end;
    errno = 0;
    long val = strtol(buf, &end, 10);
    if (errno == ERANGE || end == buf || *end != '\n') {
        DFILE_LOGE(TAG, "strtol failed, errno %d", errno);
        return -1;
    }
    return (int32_t)val;
}

static int32_t CreateMtpSessionInner(DFileSession *session)
{
    MtpSession *mtpSession = calloc(1, sizeof(MtpSession));
    if (mtpSession == NULL) {
        DFILE_LOGE(TAG, "calloc mtp session failed");
        goto L_ERR_CALLOC_MTP_SESSION;
    }

    if (MtpSessionBaseInit(session, mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_SESSION_BASE_INIT;
    }

    if (MtpSessionResourcesInit(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_SESSION_RESOURCES_INIT;
    }
    mtpSession->cpuStartIdx = GetSmallCpuCnt();
    DFILE_LOGI(TAG, "start cpu idx is %d", mtpSession->cpuStartIdx);
    mtpSession->unorderTransSupport = IsBothUnorderTrans(session);
    session->isBothSupportMulticast = IsBothSupportMulticast(session);
    CreateBuffItemIfNeeded(mtpSession);
    session->mtpSession = mtpSession;
    if (CreateMtpThread(mtpSession) != NSTACKX_EOK) {
        goto L_ERR_MTP_CREATE_THREAD;
    }

    return NSTACKX_EOK;

L_ERR_MTP_CREATE_THREAD:
    session->mtpSession = NULL;
    DestroyMtpFileFdPipe(mtpSession);
    DestroyMtpPipe(mtpSession);
    MtpSessionMutexDestroy(mtpSession);
    MtpSessionWaitDeInit(mtpSession);
L_ERR_MTP_SESSION_RESOURCES_INIT:
    free(mtpSession->mtpBuffer);
    MtpMpFree(mtpSession);
    mtpSession->mtpBuffer = NULL;
L_ERR_MTP_SESSION_BASE_INIT:
    (void)memset_s(mtpSession, sizeof(MtpSession), 0, sizeof(MtpSession));
    free(mtpSession);
L_ERR_CALLOC_MTP_SESSION:
    return NSTACKX_EFAILED;
}

int32_t CreateMtpSession(DFileSession *session)
{
    if (session->mtpSessionCreateState == DFILE_MTP_CREATE_STATE_FAILED) {
        return NSTACKX_EFAILED;
    }
    if (session->mtpSessionCreateState != DFILE_MTP_CREATE_STATE_START) {
        return NSTACKX_EOK;
    }
    session->mtpSessionCreateState = DFILE_MTP_CREATE_STATE_ONGOING;

    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        MtpClientCreateEvent();
    } else {
        MtpServerCreateEvent();
    }

    if (CreateMtpSessionInner(session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create mtp session failed");
        session->mtpSessionCreateState = DFILE_MTP_CREATE_STATE_FAILED;
        return NSTACKX_EFAILED;
    }

    session->mtpSessionCreateState = DFILE_MTP_CREATE_STATE_DONE;
    DFILE_LOGI(TAG, "create mtp session success");
    return NSTACKX_EOK;
}

void SendMtpFile(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    MtpSession *mtpSession = dFileTrans->session->mtpSession;
    if (mtpSession == NULL) {
        DFILE_LOGE(TAG, "mtp session is null");
        goto L_ERR_MTP_SEND_FILE;
    }

    MtpFileTask *mtpFileTask = CreateMtpFileOpenTask(mtpSession, dFileTrans);
    if (mtpFileTask == NULL) {
        DFILE_LOGE(TAG, "create mtp file task failed");
        goto L_ERR_MTP_SEND_FILE;
    }

    MtpTransferTask *mtpTransferTask = CreateMtpTransferTask(dFileTrans, mtpFileTask);
    if (mtpTransferTask == NULL) {
        DFILE_LOGE(TAG, "create mtp send task failed");
        DestroyMtpFileTask(mtpFileTask);
        goto L_ERR_MTP_SEND_FILE;
    }

    if (PushMtpFileTask(mtpSession, mtpFileTask) != NSTACKX_EOK) {
        DestroyMtpTransferTask(mtpTransferTask);
        goto L_ERR_MTP_SEND_FILE;
    }

    if (PushMtpTransferTask(mtpSession, mtpTransferTask) != NSTACKX_EOK) {
        goto L_ERR_MTP_SEND_FILE;
    }

    *nextState = STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME;
    DFILE_LOGI(TAG, "mtp create send task success, sessionId %u", dFileTrans->session->sessionId);
    return;

L_ERR_MTP_SEND_FILE:
    *nextState = STATE_SEND_FILE_FAIL;
    return;
}

void RecvMtpFile(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    MtpSession *mtpSession = dFileTrans->session->mtpSession;
    if (mtpSession == NULL) {
        DFILE_LOGE(TAG, "mtp session is null");
        goto L_ERR_MTP_RECV_FILE;
    }

    if (mtpSession->receiverStatus != MTP_RECEIVER_STATUS_FILE) {
        DFILE_LOGD(TAG, "wait recv all file name");
        return;
    }

    MtpFileTask *mtpFileTask = CreateMtpFileOpenTask(mtpSession, dFileTrans);
    if (mtpFileTask == NULL) {
        DFILE_LOGE(TAG, "create mtp file task failed");
        goto L_ERR_MTP_RECV_FILE;
    }

    MtpTransferTask *mtpTransferTask = CreateMtpTransferTask(dFileTrans, mtpFileTask);
    if (mtpTransferTask == NULL) {
        DFILE_LOGE(TAG, "create mtp recv task failed");
        DestroyMtpFileTask(mtpFileTask);
        goto L_ERR_MTP_RECV_FILE;
    }

    if (PushMtpFileTask(mtpSession, mtpFileTask) != NSTACKX_EOK) {
        DestroyMtpTransferTask(mtpTransferTask);
        goto L_ERR_MTP_RECV_FILE;
    }

    if (PushMtpTransferTask(mtpSession, mtpTransferTask) != NSTACKX_EOK) {
        goto L_ERR_MTP_RECV_FILE;
    }

    *nextState = STATE_MTP_WAIT_RECV_FILE_DONE;
    return;

L_ERR_MTP_RECV_FILE:
    *nextState = STATE_RECEIVE_FILE_FAIL;
    return;
}

void MtpWaitRecvFileDone(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    if (dFileTrans->mtpRecvDoneFlag == NSTACKX_TRUE) {
        *nextState = STATE_SEND_FILE_TRANSFER_DONE;
    }
}

void DestroyMtpSocket(MtpSocket *mtpSocket)
{
    if (mtpSocket == NULL) {
        return;
    }
    CloseMtpSocket(mtpSocket);
    DFILE_LOGI(TAG, "finish to destroy mtp socket");
}

void StopMtpThreads(MtpSession *mtpSession)
{
    if (mtpSession == NULL) {
        return;
    }
    mtpSession->closeFlag |= MTP_SESSION_CLOSE_FLAG;

    DFILE_LOGI(TAG, "start stop mtp transfer thread");
    if (mtpSession->dpaCtx != NULL) {
        StopMtpDpaThread(mtpSession);
    }
    SemPost(&mtpSession->mtpReceiverWait);
    SemPost(&mtpSession->mtpTransferTaskQueueWait);
#if !defined(NSTACKX_WITH_LITEOS) && !defined(WIN32)
    (void)pthread_kill(mtpSession->mtpTransferTid, SIGUSR2);
#endif
    PthreadJoin(mtpSession->mtpTransferTid, NULL);
    mtpSession->mtpTransferTid = INVALID_TID;
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        StopMtpOnlySendThread(mtpSession, i);
        StopMtpOnlyRecvThread(mtpSession, i);
    }
    DFILE_LOGI(TAG, "start stop mtp file thread");
    SemPost(&mtpSession->mtpFileThreadExitWait);
    SemPost(&mtpSession->mtpFileTaskQueueWait);
#if !defined(NSTACKX_WITH_LITEOS) && !defined(WIN32)
    (void)pthread_kill(mtpSession->mtpFileTid, SIGUSR2);
#endif
    PthreadJoin(mtpSession->mtpFileTid, NULL);
    mtpSession->mtpFileTid = INVALID_TID;
    DFILE_LOGI(TAG, "stop mtp threads success");
}

static void MtpSessionClean(MtpSession *mtpSession)
{
    MtpSessionWaitDeInit(mtpSession);
    MtpSessionMutexDestroy(mtpSession);
}

void DestroyMtpSession(MtpSession *mtpSession)
{
    if (mtpSession == NULL) {
        return;
    }
    FreeBuffItemIfNeeded(mtpSession);
    DestroyMtpEventNode(mtpSession->node);
    DFileSession *dfileSession = mtpSession->dFileSession;
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        ClearMtpOnlySendThreadResource(mtpSession, i);
        ClearMtpOnlyRecvThreadResource(mtpSession, i);
    }
    if (dfileSession->isJoinMultiGroup) {
        McastRemoveSession(dfileSession);
    }
    if (mtpSession->dpaCtx != NULL) {
        ClearMtpDpaThreadResource(mtpSession, false);
    }
    MtpMpFree(mtpSession);
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        DestroyMtpSocket(mtpSession->mtpSocket[i]);
        mtpSession->mtpSocket[i] = NULL;
        DestroyMtpSocket(mtpSession->mtpAcceptSocket[i]);
        mtpSession->mtpAcceptSocket[i] = NULL;
        (void)memset_s(&mtpSession->tlsKey[i], sizeof(mtpSession->tlsKey[i]),
            0, sizeof(mtpSession->tlsKey[i]));
    }
    if (IsEpollDescValid(mtpSession->epollFd)) {
        CloseEpollDesc(mtpSession->epollFd);
        mtpSession->epollFd = INVALID_EPOLL_DESC;
    }
    DestroyMtpFileFdPipe(mtpSession);
    DestroyMtpPipe(mtpSession);
    ClearMtpFileTaskQueue(mtpSession);
    ClearMtpTransferTaskQueue(mtpSession);
    /* 清理组播发送任务队列中属于本 session 的任务 */
    MtpSessionClean(mtpSession);
    free(mtpSession->mtpBuffer);
    (void)memset_s(mtpSession, sizeof(MtpSession), 0, sizeof(MtpSession));
    free(mtpSession);
    dfileSession->mtpSessionCreateState = DFILE_MTP_CREATE_STATE_START;
    DFILE_LOGI(TAG, "finish to destroy mtp session");
}

bool MtpSessionCheckCloseFlag(const MtpSession *mtpSession)
{
    return mtpSession->closeFlag == MTP_SESSION_CLOSE_FLAG;
}

uint32_t GetMtpCapability(DFileSession *session)
{
    if (session->isSupportMtp == NSTACKX_FALSE) {
        return 0;
    }

    uint32_t MtpCapability = 0;
    MtpCapability |= DFILE_MTP_CAPS_SET_PIPE_SIZE;
    MtpCapability |= DFILE_MTP_CAPS_MULTICAST;
    if (IsLocalSupportUnorderTrans() && !session->isMultiPathMtp) {
        MtpCapability |= DFILE_MTP_CAPS_UNORDER_TRANS;
    }
    return MtpCapability;
}
#endif  /* DFILE_ADAPT_MTP */
