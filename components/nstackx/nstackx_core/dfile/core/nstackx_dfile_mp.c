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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_send.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_file_manager.h"
#include "securec.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_poll.h"

#define TAG "nStackXDfileMp"

#if defined(BUILD_FOR_WINDOWS) || defined(NSTACKX_WITH_LITEOS)
static int32_t MpInitReadFds(const DFileSession *session, fd_set *readFds, SocketDesc *fd, uint8_t fdSize)
{
    if (memset_s(fd, sizeof(SocketDesc) * fdSize, 0, sizeof(SocketDesc) * fdSize) != EOK) {
        DFILE_LOGE(TAG, "memset failed.");
        return NSTACKX_EFAILED;
    }
    for (uint8_t i = 0; i < fdSize; i++) {
        if (session->mpPeerState[i] == DFILE_PEER_STATE_CLOSED) {
            continue;
        }
        fd[i] = (session->acceptFlag[i] == NSTACKX_TRUE) ?
            session->acceptSocket[i]->sockfd : session->socket[i]->sockfd;
#ifndef BUILD_FOR_WINDOWS
        if (fd[i] >= FD_SETSIZE) {
            DFILE_LOGE(TAG, "fd is too big");
            return NSTACKX_EFAILED;
        }
#endif
        FD_SET(fd[i], readFds);
    }
    return NSTACKX_EOK;
}
#endif

#ifdef BUILD_FOR_WINDOWS
int32_t RcverWaitSocketMp(DFileSession *session, uint32_t timeoutMs, uint8_t *canRead, uint8_t maxReadSize)
{
    fd_set writeFds, readFds;
    struct timeval tv;
    SocketDesc fd[NSTACKX_MULTI_PATH_NUM];
    int i;

    FD_ZERO(&readFds);
    FD_ZERO(&writeFds);
    if (MpInitReadFds(session, &readFds, fd, sizeof(fd)/sizeof(SocketDesc)) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    tv.tv_sec = timeoutMs / NSTACKX_MILLI_TICKS;
    tv.tv_usec = (timeoutMs % NSTACKX_MILLI_TICKS) * NSTACKX_MICRO_SEC_PER_MILLI_SEC;

    int32_t ret = select(NSTACKX_MULTI_PATH_NUM, &readFds, &writeFds, NULL, &tv);
    if (ret < 0) {
        if (errno == EINTR) {
            return NSTACKX_EOK;
        }
        return NSTACKX_EFAILED;
    }

    if (ret == 0) {
        return NSTACKX_EOK;
    }

    if (canRead != NULL) {
        if (memset_s(canRead, sizeof(uint8_t) * maxReadSize, 0, sizeof(uint8_t) * maxReadSize) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "memset failed.");
            return NSTACKX_EFAILED;
        }
        for (i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            if (FD_ISSET(fd[i], &readFds)) {
                canRead[i] = NSTACKX_TRUE;
            }
        }
    }

    return NSTACKX_EOK;
}
#elif defined(NSTACKX_WITH_LITEOS)
int32_t RcverWaitSocketMp(DFileSession *session, uint32_t timeoutMs, uint8_t *canRead, uint8_t maxReadSize)
{
    fd_set writeFds, readFds;
    struct timeval tv;
    SocketDesc fd[NSTACKX_MULTI_PATH_NUM];

    FD_ZERO(&readFds);
    FD_ZERO(&writeFds);
    if (MpInitReadFds(session, &readFds, fd, sizeof(fd)/sizeof(SocketDesc)) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    int32_t nfds = fd[0] > fd[1] ? fd[0] + 1 : fd[1] + 1;
    PipeDesc pipe = session->receiverPipe[PIPE_OUT];
    if (pipe >= FD_SETSIZE) {
        DFILE_LOGE(TAG, "pipe fd %d is too big", pipe);
        return NSTACKX_EFAILED;
    }
    if (nfds < pipe + 1) {
        nfds = pipe + 1;
    }
    FD_SET(pipe, &readFds);
    tv.tv_sec = timeoutMs / NSTACKX_MILLI_TICKS;
    tv.tv_usec = (timeoutMs % NSTACKX_MILLI_TICKS) * NSTACKX_MICRO_SEC_PER_MILLI_SEC;

    int32_t ret = select(nfds, &readFds, &writeFds, NULL, &tv);
    if (ret < 0) {
        if (errno == EINTR) {
            return NSTACKX_EOK;
        }
        return NSTACKX_EFAILED;
    }

    if (ret == 0) {
        return NSTACKX_EOK;
    }

    if (canRead != NULL) {
        memset_s(canRead, sizeof(uint8_t) * maxReadSize, 0, sizeof(uint8_t) * maxReadSize);
        for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            if (FD_ISSET(fd[i], &readFds)) {
                canRead[i] = NSTACKX_TRUE;
            }
        }
    }
    return NSTACKX_EOK;
}
#else
int32_t RcverWaitSocketMp(DFileSession *session, uint32_t timeoutMs, uint8_t *canRead, uint8_t maxReadSize)
{
    PollFD pollFds[NSTACKX_MULTI_PATH_NUM + 1];
    uint8_t sockIndex[NSTACKX_MULTI_PATH_NUM];
    int32_t nfds = 0;

    for (uint8_t i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        if (session->mpPeerState[i] == DFILE_PEER_STATE_CLOSED) {
            continue;
        }
        SocketDesc sock = (session->acceptFlag[i] == NSTACKX_TRUE) ?
            session->acceptSocket[i]->sockfd : session->socket[i]->sockfd;
        NStackPollInitFD(&pollFds[nfds], sock, NSTACK_POLLIN);
        sockIndex[nfds] = i;
        nfds++;
    }
    NStackPollInitFD(&pollFds[nfds], session->receiverPipe[PIPE_OUT], NSTACK_POLLIN);
    nfds++;

    int32_t ret = NStackPollScan(pollFds, (uint32_t)nfds, (int32_t)timeoutMs);
    if (ret < 0) {
        if (errno == EINTR) {
            return NSTACKX_EOK;
        }
        return NSTACKX_EFAILED;
    }

    if (ret == 0) {
        return NSTACKX_EOK;
    }

    if (canRead != NULL) {
        (void)memset_s(canRead, sizeof(uint8_t) * maxReadSize, 0, sizeof(uint8_t) * maxReadSize);
        for (int32_t i = 0; i < nfds - 1; i++) {
            if (NStackPollCanRead(&pollFds[i]) || NStackPollGetError(&pollFds[i])) {
                canRead[sockIndex[i]] = NSTACKX_TRUE;
            }
        }
    }
    return NSTACKX_EOK;
}
#endif

static int32_t SocketRecvMmsg(Socket *socket, struct mmsghdr *msgs, unsigned int len)
{
#if defined(BUILD_FOR_OHOS) && !defined(NSTACKX_WITH_LITEOS) && !defined(BUILD_FOR_WINDOWS)
    int32_t ret = NSTACKX_EFAILED;

    if (socket == NULL) {
        LOGE(TAG, "invalue socket input");
        return ret;
    }

    ret = (int32_t)recvmmsg(socket->sockfd, msgs, len, 0, NULL);
    if (ret < 0) {
        ret = CheckSocketError();
    } else if (ret == 0) {
        ret = NSTACKX_EAGAIN;
    }
    return ret;
#else
    (void)socket;
    (void)msgs;
    (void)len;
    return NSTACKX_NOTSUPPORT;
#endif
}

#ifndef BUILD_FOR_WINDOWS
/*
 * Here NSTACKX_UDP_MAX_SEGMENT is compatible with IPv6.
 * For details, see the conditions for enabling CapsRecvMmsg.
 */
static int32_t DFileSocketHandleRecvMmsg(DFileSession *session)
{
    size_t baseframeSize = session->maxFrameSize / NSTACKX_UDP_MAX_SEGMENT;
    size_t frameSize = NSTACKX_MAX(baseframeSize, (size_t)session->fileManager->maxFrameLength);
    uint32_t count = session->maxFrameSize / frameSize;
    struct sockaddr_in6 srcAddr[NSTACKX_UDP_MAX_SEGMENT] = {};
    struct mmsghdr msgs[NSTACKX_UDP_MAX_SEGMENT] = {};
    struct iovec iov[NSTACKX_UDP_MAX_SEGMENT] = {};
    uint8_t *buffer = session->recvBuffer[0];
    Socket *socket = session->socket[0];

    for (uint32_t i = 0; i < count; i++) {
        iov[i].iov_base = buffer + i * frameSize;
        iov[i].iov_len = frameSize;
        msgs[i].msg_hdr.msg_iov = &iov[i];
        msgs[i].msg_hdr.msg_iovlen = 1;
        msgs[i].msg_hdr.msg_name = (void *)&srcAddr[i];
        msgs[i].msg_hdr.msg_namelen = sizeof(struct sockaddr_in6);
    }

    int32_t ret = SocketRecvMmsg(socket, msgs, count);
    if (ret <= 0) {
        if (ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "session %u socket recvmmsg failed errno %d", session->sessionId, errno);
            return NSTACKX_EFAILED;
        }
        return NSTACKX_EAGAIN;
    }

    DFileFrame *dFileFrame = NULL;
    for (int i = 0; i < ret; i++) {
        if (msgs[i].msg_len > 0) {
            NSTACKX_ATOM_FETCH_INC(&session->totalRecvBlocks);
            int32_t err = DFileSessionBufferEnqueue(session, (const uint8_t *)iov[i].iov_base,
                msgs[i].msg_len, (struct sockaddr_in *)&srcAddr[i], &dFileFrame);
            if (err != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "handle readmmsg buffer failed");
                return err;
            }

            if (dFileFrame != NULL) {
                DFileRecvCalculateRate(session, dFileFrame, (struct sockaddr_in *)&srcAddr[i]);
            }
        }
    }

    PostReadEventToMainLoop(session);
    return NSTACKX_EOK;
}
#endif

int32_t DFileSocketRecvSP(DFileSession *session)
{
    struct sockaddr_in6 peerAddr6 = {0};
    struct sockaddr_in *peerAddr = (struct sockaddr_in *)&peerAddr6;
    socklen_t addrLen = sizeof(peerAddr6);
    int32_t ret;

    if (CapsTcp(session)) {
        if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
            if (session->acceptFlag[0] == 0) {
                ret = DFileAcceptSocket(session, 0);
                return ret;
            } else {
                ret = SocketRecvForTcp(session, session->recvBuffer[0], peerAddr, &addrLen, 0);
            }
        } else {
            ret = SocketRecvForTcp(session, session->recvBuffer[0], peerAddr, &addrLen, 0);
        }
        if (ret == NSTACKX_PEER_CLOSE) {
            return ret;
        }
    } else {
#ifndef BUILD_FOR_WINDOWS
        if (CapsRecvMmsg(session)) {
            return DFileSocketHandleRecvMmsg(session);
        }
#endif
        ret = SocketRecv(session->socket[0], session->recvBuffer[0], session->maxFrameSize, peerAddr, &addrLen);
    }

    if (ret <= 0) {
        if (ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "session %u socket recv failed errno %d", session->sessionId, errno);
            return ret;
        }
        return NSTACKX_EAGAIN;
    }
    NSTACKX_ATOM_FETCH_INC(&session->totalRecvBlocks);
    if (CapsTcp(session)) {
        ret = DFileSessionHandleReadBuffer(session, session->recvBuffer[0], (size_t)session->recvLen[0], peerAddr, 0);
        session->recvLen[0] = 0;
    } else {
        ret = DFileSessionHandleReadBuffer(session, session->recvBuffer[0], (size_t)ret, peerAddr, 0);
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "handle read buffer failed");
    }
    return ret;
}

static int PeerSocketRecv(DFileSession *session, int32_t i, struct sockaddr_in *peerAddr, socklen_t *addrLen)
{
    int ret;

    if (memset_s(peerAddr, (size_t)*addrLen, 0, (size_t)*addrLen) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "memset failed.");
        return NSTACKX_EFAILED;
    }
    if (CapsTcp(session)) {
        if (session->sessionType == DFILE_SESSION_TYPE_SERVER && session->acceptFlag[i] == 0) {
            ret = DFileAcceptSocket(session, i);
            if (ret == NSTACKX_EOK) {
                ret = NSTACKX_EAGAIN;
            }
            return ret;
        }

        ret = SocketRecvForTcp(session, session->recvBuffer[i], peerAddr, addrLen, i);
        if (ret == NSTACKX_PEER_CLOSE && session->mpPeerState[GetOtherSocketIndex(i)] == DFILE_PEER_STATE_CLOSED) {
            return NSTACKX_PEER_CLOSE;
        }
    } else {
        ret = SocketRecv(session->socket[i], session->recvBuffer[0], session->maxFrameSize, peerAddr, addrLen);
    }
    if (ret <= 0) {
        if (ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "MpEscape. Socket#%u Recv failed %d. errno:%d.", i, ret, GetErrno());
            session->mpPeerState[i] = DFILE_PEER_STATE_CLOSED;
            HandlePeerDown(session, i, ret);
        }
        return NSTACKX_EAGAIN;
    }

    return ret;
}

int32_t DFileSocketRecvMP(DFileSession *session, int8_t *canRead, uint8_t maxReadSize)
{
    struct sockaddr_in6 peerAddr6;
    struct sockaddr_in *peerAddr = (struct sockaddr_in *)&peerAddr6;
    socklen_t addrLen = sizeof(peerAddr6);
    int32_t ret, i;
    for (i = 0; i < maxReadSize; i++) {
        if (canRead[i] != NSTACKX_TRUE) {
            continue;
        }
        ret = PeerSocketRecv(session, i, peerAddr, &addrLen);
        if (ret <= 0) {
            if (ret != NSTACKX_EAGAIN) {
                return ret;
            } else {
                canRead[i] = NSTACKX_EAGAIN;
                continue;
            }
        }
        NSTACKX_ATOM_FETCH_INC(&session->totalRecvBlocks);
        if (CapsTcp(session)) {
            ret = DFileSessionHandleReadBuffer(session, session->recvBuffer[i], (size_t)session->recvLen[i],
                peerAddr, i);
            session->recvLen[i] = 0;
        } else {
            ret = DFileSessionHandleReadBuffer(session, session->recvBuffer[0], (size_t)ret, peerAddr, i);
        }
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "handle read buffer failed");
            return ret;
        }
    }

    for (i = 0; i < maxReadSize; i++) {
        if (canRead[i] != NSTACKX_TRUE) {
            return NSTACKX_EAGAIN;
        }
    }
    return NSTACKX_EOK;
}

void AddTransInSlot(uint16_t transId, PeerInfo *peerInfo, DFileSession *session)
{
    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking == NSTACKX_FALSE) {
            session->transSlot[i].isWorking = NSTACKX_TRUE;
            session->transSlot[i].transId = transId;
            session->transSlot[i].peerInfo = peerInfo;
            DFILE_LOGI(TAG, "Add trans#%u in slot%u", transId, i);
            return;
        }
    }
}

DFileTrans *GetTransById(DFileSession *session, uint16_t transId)
{
    DFileTrans *tmpTrans = NULL;
    List *pos = NULL;

    LIST_FOR_EACH(pos, &session->dFileTransChain) {
        tmpTrans = (DFileTrans*)pos;
        if (tmpTrans->transId == transId) {
            return tmpTrans;
        }
    }
    return NULL;
}

void MpSingleModeCheck(DFileTrans *trans)
{
    DFileSession *session = trans->session;
    uint32_t transWorkingOnSocket[NSTACKX_MULTI_PATH_NUM] = {0};
    uint16_t lastTransId = 0;
    DFileTrans *lastTrans = NULL;
    PeerInfo *oriPeerInfo = NULL;
    PeerInfo *otherPeerInfo = NULL;

    if (session->isMultiPath == NSTACKX_FALSE) {
        return;
    }

    /* check: whether to turn off single mode */
    if (trans->closeMpSingleModeWhenFinish == NSTACKX_TRUE) {
        DFILE_LOGI(TAG, "Exit Mp Single Mode.");
        session->mpSingleMode = MP_SINGLE_MODE_OFF;
        return;
    }

    /* check: whether to turn on single mode */
    if (session->mpSingleMode != MP_SINGLE_MODE_OFF) {
        return;
    }

    /* only 1 last trans left */
    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking) {
            (transWorkingOnSocket[session->transSlot[i].peerInfo->socketIndex])++;
        }
    }
    if (transWorkingOnSocket[0] + transWorkingOnSocket[1] != 1) {
        return;
    }

    /* which peer belongs to the last trans */
    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking) {
            oriPeerInfo = session->transSlot[i].peerInfo;
            lastTransId = session->transSlot[i].transId;
        }
    }

    if (oriPeerInfo == NULL) {
        return;
    }

    /* Find the other peer */
    otherPeerInfo = GetPeerInfoBySocketIndex(GetOtherSocketIndex(oriPeerInfo->socketIndex), session);
    if (!otherPeerInfo) {
        return;
    }
    /* 1.3x faster will trigger single mode */
    float trigger = 1.3f;
    if (otherPeerInfo->sendFrameRate > (uint32_t)(oriPeerInfo->sendFrameRate * trigger)) {
        DFILE_LOGI(TAG, "Enter Mp Single Mode:%u.", otherPeerInfo->socketIndex);
        session->mpSingleMode = otherPeerInfo->socketIndex;
        session->mpPeerState[oriPeerInfo->socketIndex] = DFILE_PEER_STATE_CONNECTED;
        lastTrans = GetTransById(session, lastTransId);
        if (!lastTrans) {
            return;
        }
        lastTrans->closeMpSingleModeWhenFinish = NSTACKX_TRUE;
        /* change peerinfo of last trans for acks to find correct peerinfo */
        lastTrans->context = otherPeerInfo;
        /* wake up the fast peer */
        SemPost(&session->outboundQueueWait[otherPeerInfo->socketIndex]);
    }
}

static void SendPeerDownFrame(DFileSession *session, uint8_t socketIndex)
{
    size_t frameLen = 0;
    uint8_t otherIndex = GetOtherSocketIndex(socketIndex);

    /* send peer down frame */
    DFILE_LOGI(TAG, "MpEscape. Send PeerDown Frame:%u", socketIndex);
    PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherIndex, session);
    if (!otherPeerInfo) {
        DFILE_LOGE(TAG, "MpEscape. escape peer not found.");
        return;
    }

    uint16_t bufLen = DFileGetFrameLen(&otherPeerInfo->dstAddr);
    uint8_t *plaintBuff = session->plaintBuff;
    uint8_t *sendBuff = session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen = CapsEncryptCtrlMsg(session) ?
        (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;

    EncodePeerDownFrame(encodeBuff, encodeLen, &frameLen, socketIndex);
    if (CapsEncryptCtrlMsg(session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, otherPeerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        DFILE_LOGE(TAG, "MpEscape. Send PeerDown Frame failed. error:%d", ret);
    }
}

int32_t MoveOutBoundListToOtherList(DFileSession *session, uint8_t index, uint8_t otherIndex)
{
    int ret = NSTACKX_EOK;

    if (index == otherIndex || !session->outboundQueueSize[index]) {
        return NSTACKX_EOK;
    }

    if (PthreadMutexLock(&session->outboundQueueLock[index]) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexLock(&session->outboundQueueLock[otherIndex]) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        ret = NSTACKX_EFAILED;
        goto UNLOCK;
    }

    while (session->outboundQueueSize[index]) {
        QueueNode *queueNode = (QueueNode *)ListPopFront(&session->outboundQueue[index]);
        if (queueNode == NULL) {
            break;
        }
        ListInsertTail(&session->outboundQueue[otherIndex], &queueNode->list);
        session->outboundQueueSize[index]--;
        session->outboundQueueSize[otherIndex]++;
    }

    SemPost(&session->outboundQueueWait[otherIndex]);
    if (PthreadMutexUnlock(&session->outboundQueueLock[otherIndex]) != 0) {
        ret = NSTACKX_EFAILED;
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        goto UNLOCK;
    }

UNLOCK:
    if (PthreadMutexUnlock(&session->outboundQueueLock[index]) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    return ret;
}

static void UpdateMaxSize(FileManager *fm, PeerInfo *peerInfo)
{
    uint8_t socketIndex = peerInfo->socketIndex;
    SendBlockFrameListPara *para = &fm->sendBlockFrameListPara[socketIndex];
    uint32_t maxSize = NSTACKX_ATOM_FETCH(&para->sendBlockFrameList.maxSize);

    maxSize <<= 1;
#if defined(NSTACKX_WITH_LITEOS)
    if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        maxSize = NSTACKX_WLAN_MAX_SIZE;
    }
#endif

    NSTACKX_ATOM_SET(&para->sendBlockFrameList.maxSize, maxSize);
    DFILE_LOGI(TAG, "update socketIndex %hhu maxSize %u", socketIndex, maxSize);
}

void ShutDownPeer(void *arg)
{
    PeerInfo *peerInfo = (PeerInfo *)arg;
    uint8_t socketIndex = peerInfo->socketIndex;
    uint8_t otherSocketIndex = GetOtherSocketIndex(socketIndex);
    DFileSession *session = peerInfo->session;

    /* check if both peer shutted down */
    if (session->mpSingleMode == socketIndex) {
        DFileSessionSetFatalFlag(session);
        DFILE_LOGE(TAG, "MpEscape. Both peer shutted down.");
        return;
    }

    DFILE_LOGI(TAG, "MpEscape. Shut Down Peer:%u", socketIndex);
    /* Enter Mp Single Mode till the end of session */
    session->mpSingleMode = otherSocketIndex;

    if (MoveOutBoundListToOtherList(session, socketIndex, otherSocketIndex) != NSTACKX_EOK) {
        return;
    }

    /* wake up the fast peer */
    PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherSocketIndex, session);
    if (!otherPeerInfo) {
        DFileSessionSetFatalFlag(session);
        DFILE_LOGE(TAG, "MpEscape. Cannot find the other peer. Close session.");
        return;
    }

    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && CapsMpLinkSeq(session)) {
        UpdateMaxSize(session->fileManager, otherPeerInfo);
    }

    SemPost(&session->outboundQueueWait[otherPeerInfo->socketIndex]);
}

void RemoveTransInSlot(uint16_t transId, DFileSession *session)
{
    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking == NSTACKX_TRUE && session->transSlot[i].transId == transId) {
            session->transSlot[i].isWorking = NSTACKX_FALSE;
            session->transSlot[i].transId = 0;
            session->transSlot[i].peerInfo = NULL;
            DFILE_LOGI(TAG, "remove trans#%u in slot%u", transId, i);
            return;
        }
    }
}

int32_t FindFasterPeer(DFileSession *session, uint8_t *fastIndex)
{
    PeerInfo *peerinfo[NSTACKX_MULTI_PATH_NUM] = {0};

    for (uint8_t i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        peerinfo[i] = GetPeerInfoBySocketIndex(i, session);
        if (peerinfo[i] == NULL) {
            return NSTACKX_EFAILED;
        }
    }

    *fastIndex = (peerinfo[0]->totalSendCount >= peerinfo[1]->totalSendCount) ? 0 : 1;
    return NSTACKX_EOK;
}

PeerInfo *TransSelectPeerInfo(uint16_t transId, DFileSession *session)
{
    PeerInfo *peerInfo = NULL;
    List     *pos = NULL;
    uint32_t transWorkingOnSocket[NSTACKX_MULTI_PATH_NUM] = {0};
    uint8_t selectedPeer;
    uint8_t fastPeer;

    if (session->isMultiPath == NSTACKX_FALSE || CapsMpLinkSeq(session)) {
        LIST_FOR_EACH(pos, &session->peerInfoChain) {
            peerInfo = (PeerInfo *)pos;
            if (peerInfo->isValid) {
                DFILE_LOGD(TAG, "get valid peerinfo, index:%u.", peerInfo->socketIndex);
                break;
            }
        }
        return peerInfo;
    }

    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking
            && session->transSlot[i].peerInfo->socketIndex < NSTACKX_MULTI_PATH_NUM) {
            (transWorkingOnSocket[session->transSlot[i].peerInfo->socketIndex])++;
        }
    }

    /* already 3 trans working */
    if (transWorkingOnSocket[0] + transWorkingOnSocket[1] >= NSTACKX_FILE_MANAGER_THREAD_NUM) {
        return NULL;
    }

    if (FindFasterPeer(session, &fastPeer) != NSTACKX_EOK) {
        return NULL;
    }

    DFILE_LOGI(TAG, "trans working on socket0:%u, on socket1:%u.", transWorkingOnSocket[0], transWorkingOnSocket[1]);
    if (transWorkingOnSocket[0] == transWorkingOnSocket[1]) {
        /* if both peer same. choose faster peer */
        DFILE_LOGI(TAG, "<LB>choose fast peer:%u.", fastPeer);
        selectedPeer = fastPeer;
    } else {
        /* select idle peer. */
        selectedPeer = ((transWorkingOnSocket[0] == 0) ? 0 : 1);
        DFILE_LOGI(TAG, "<LB> only one peer idle. choose idle peer: %u.", selectedPeer);
    }

    if (session->mpSingleMode != MP_SINGLE_MODE_OFF) {
        selectedPeer = session->mpSingleMode;
    }

    DFILE_LOGI(TAG, "<LB> Select socket%u for trans#%u.", selectedPeer, transId);
    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        if (peerInfo->socketIndex == selectedPeer) {
            AddTransInSlot(transId, peerInfo, session);
            return peerInfo;
        }
    }
    return NULL;
}

/* only for client */
PeerInfo *ClientGetPeerInfoByTransId(uint16_t transId, DFileSession *session)
{
    if (session->isMultiPath == NSTACKX_FALSE || CapsMpLinkSeq(session)) {
        List     *pos = NULL;
        PeerInfo *peerInfo = NULL;
        LIST_FOR_EACH(pos, &session->peerInfoChain) {
            peerInfo = (PeerInfo *)pos;
            if (peerInfo->isValid) {
                DFILE_LOGI(TAG, "get valid peerinfo, index:%u.", peerInfo->socketIndex);
                break;
            }
        }
        return peerInfo;
    }

    for (uint32_t i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        if (session->transSlot[i].isWorking == NSTACKX_TRUE && session->transSlot[i].transId == transId) {
            return session->transSlot[i].peerInfo;
        }
    }

    return NULL;
}

/* only for client */
PeerInfo *GetPeerInfoBySocketIndex(uint8_t socketIndex, const DFileSession *session)
{
    PeerInfo *peerInfo = NULL;
    List     *pos = NULL;

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (peerInfo->socketIndex == socketIndex && peerInfo->isValid) {
            return peerInfo;
        }
    }
    return NULL;
}

void InitSessionMpConfig(DFileSession *session)
{
    session->isMultiPath = NSTACKX_TRUE;
    session->vtransDefaultSize = (session->sessionType == DFILE_SESSION_TYPE_CLIENT) ? NSTACKX_VTRANS_DEFAULT_SIZE : 0;
}

void FindBrotherPeer(DFileSession *session, PeerInfo *peerInfo)
{
    List *pos = NULL;
    PeerInfo *tmpPeerinfo = NULL;

    if (session->isMultiPath == NSTACKX_FALSE) {
        return;
    }

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        tmpPeerinfo = (PeerInfo *)pos;
        if (!tmpPeerinfo->isValid) {
            DFILE_LOGE(TAG, "PeerInfo is not valid, index: %u", tmpPeerinfo->socketIndex);
            continue;
        }
        if (tmpPeerinfo != peerInfo && tmpPeerinfo->brotherPeer == NULL &&
            tmpPeerinfo->remoteSessionId == peerInfo->remoteSessionId) {
            tmpPeerinfo->brotherPeer = peerInfo;
            peerInfo->brotherPeer = tmpPeerinfo;
        }
    }
}

int32_t CreateSenderThread(DFileSession *session)
{
    SenderThreadPara *para1 = NULL;
    SenderThreadPara *para2 = NULL;

    para1 = malloc(sizeof(SenderThreadPara));
    if (para1 == NULL) {
        return NSTACKX_ENOMEM;
    }
    para1->session = session;
    para1->socketIndex = 0;
    int ret = PthreadCreate(&(session->senderTid[0]), NULL, DFileSenderHandle, para1);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create sender thread 0 failed, ret %d", ret);
        free(para1);
        return NSTACKX_EFAILED;
    }

    if (session->isMultiPath) {
        para2 = malloc(sizeof(SenderThreadPara));
        if (para2 == NULL) {
            return NSTACKX_ENOMEM;
        }
        para2->session = session;
        para2->socketIndex = 1;
        ret = PthreadCreate(&(session->senderTid[1]), NULL, DFileSenderHandle, para2);
        if (ret != 0) {
            DFILE_LOGE(TAG, "Create sender thread 1 failed, ret %d", ret);
            free(para2);
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

static void AddOneVFile(VFilePara *para, DFileRebuildFileList *rebuildList)
{
    uint16_t index = rebuildList->transNum;
    rebuildList->files[index] = para->file;
    rebuildList->remotePath[index] = para->remotePath;
    rebuildList->fileSize[index] = para->vFileSize;
    rebuildList->startOffset[index] = para->offset;
    rebuildList->realFileId[index] = para->realFileId;
    rebuildList->transNum++;
}

static void DivideBigFile(VFilePara *para, DFileRebuildFileList *rebuildList)
{
    uint64_t offset = 0;
    uint64_t remainFileSize = para->totalFileSize;
    uint64_t curVFileSize;

    if (para->totalFileSize == 0) {
        para->offset = 0;
        para->vFileSize = 0;
        AddOneVFile(para, rebuildList);
        return;
    }

    while (remainFileSize > 0) {
        curVFileSize = (remainFileSize < para->vtranSize) ? remainFileSize : para->vtranSize;
        if (curVFileSize == 0) {
            break;
        }
        para->offset = offset;
        para->vFileSize = curVFileSize;
        AddOneVFile(para, rebuildList);
        offset += curVFileSize;
        remainFileSize -= curVFileSize;
    }
}

static int32_t GetAllFileSize(DFileSession *session, const char *files[], uint32_t fileNum, uint64_t *fileSizeArray)
{
    int32_t ret;
    uint64_t fileSize = 0;

    for (uint32_t i = 0; i < fileNum; i++) {
        ret = GetTargetFileSize(session, files[i], &fileSize);
        if ((ret != NSTACKX_EOK) || (fileSize > NSTACKX_MAX_FILE_SIZE)) {
            DFILE_LOGE(TAG, "GetTargetFileSize error: %d", ret);
            return NSTACKX_EFAILED;
        }
        fileSizeArray[i] = fileSize;
    }
    return NSTACKX_EOK;
}

static int32_t ProbeVtransSize(uint32_t fileNum, const uint64_t *fileSize, uint64_t *vtransSize)
{
    uint64_t vtransNum;
    uint64_t tmpSize = *vtransSize;

    while (tmpSize <= (NSTACKX_MAX_FILE_SIZE + NSTACKX_VTRANS_STEP_SIZE)) {
        vtransNum = 0;
        for (uint32_t i = 0; i < fileNum; i++) {
            if (fileSize[i] == 0) {
                vtransNum++;
                continue;
            }
            vtransNum += (fileSize[i] / tmpSize + (fileSize[i] % tmpSize == 0 ? 0 : 1));
        }
        if (vtransNum <= NSTACKX_MAX_FILE_LIST_NUM) {
            *vtransSize = tmpSize;
            return NSTACKX_EOK;
        }

        tmpSize += NSTACKX_VTRANS_STEP_SIZE;
    }

    return NSTACKX_EFAILED;
}

int32_t RebuildFilelist(const char *files[], const char *remotePath[], uint32_t fileNum,
    DFileSession *session, DFileRebuildFileList *rebuildList)
{
    uint64_t vtransSize = session->vtransDefaultSize;
    uint64_t fileSize[NSTACKX_DFILE_MAX_FILE_NUM];

    if (session->allTaskCount >= NSTACKX_MAX_FILE_LIST_NUM) {
        DFILE_LOGI(TAG, "more than %d send task", NSTACKX_MAX_FILE_LIST_NUM);
        return NSTACKX_EBUSY;
    }

    if (fileNum > NSTACKX_MAX_FILE_LIST_NUM) {
        DFILE_LOGI(TAG, "fileNum %u more than max %d", fileNum, NSTACKX_MAX_FILE_LIST_NUM);
        return NSTACKX_EFAILED;
    }

    if (session->isMultiPath == NSTACKX_FALSE || CapsMpLinkSeq(session)) {
        rebuildList->transNum = 1;
        for (uint32_t i = 0; i < fileNum; i++) {
            rebuildList->files[i] = files[i];
            if (remotePath) {
                rebuildList->remotePath[i] = remotePath[i];
            }
        }
        return NSTACKX_EOK;
    }

    if (GetAllFileSize(session, files, fileNum, fileSize) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (ProbeVtransSize(fileNum, fileSize, &vtransSize) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    for (uint32_t i = 0; i < fileNum; i++) {
        VFilePara para;
        para.file = files[i];
        para.remotePath = remotePath ? remotePath[i] : NULL;
        para.totalFileSize = fileSize[i];
        para.vtranSize = vtransSize;
        para.realFileId = (uint16_t)i;
        DivideBigFile(&para, rebuildList);
        rebuildList->totalFileSize += fileSize[i];
    }
    if (PthreadMutexLock(&session->transIdLock) != 0) {
        return NSTACKX_EFAILED;
    }
    session->lastDFileTransId++;
    rebuildList->realTransId = session->lastDFileTransId == 0 ?
        ++(session->lastDFileTransId) : session->lastDFileTransId;
    if (PthreadMutexUnlock(&session->transIdLock) != 0) {
        return NSTACKX_EFAILED;
    }
    rebuildList->totalFileNum = (uint16_t)fileNum;

    return NSTACKX_EOK;
}

static DFileVtransManager *FindVtransManagerInSession(const DFileSession *session, uint16_t vtransRealTransId)
{
    List *pos = NULL;
    DFileVtransManager *vtransManager = NULL;
    LIST_FOR_EACH(pos, &session->vtransManagerList) {
        vtransManager = (DFileVtransManager*)pos;
        if (vtransManager->vtransRealTransId == vtransRealTransId) {
            return vtransManager;
        }
    }
    return NULL;
}

void InitVtransManager(DFileVtransManager *vtransManager, DFileTrans *trans)
{
    ListInitHead(&vtransManager->vtransListHead);
    vtransManager->vtransRealTransId = trans->fileList->vtransRealTransId;
    vtransManager->vtransTotalNum = trans->fileList->vtransTotalNum;
}

DFileVtrans *FindVtransInManager(DFileVtransManager *vtransManager, DFileTrans *trans)
{
    List *pos = NULL;
    DFileVtrans *vtrans = NULL;
    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        if (vtrans->trans->transId == trans->transId) {
            return vtrans;
        }
    }
    return NULL;
}

static void VtransRemoveExistingFile(DFileSession *session, FileListTask *fileListTask, char *newFileName)
{
/* Windows don't support Mp. And Windows use fopen wb mode, don't need to truncate. */
#ifndef BUILD_FOR_WINDOWS
    const char *storagePath = NULL;
 
    /* single path: use O_TRUNC mode. no need to remove here. */
    if (fileListTask->vtransFlag == NSTACKX_FALSE) {
        return;
    }
    /* multipath: only first vtrans need remove the existing file */
    if (!fileListTask->isFirstVtransOfFile) {
        return;
    }
    DFILE_LOGI(TAG, "First Vtrans of File. Remove Existing.");
 
    storagePath = GetStoragePathByType(session->fileManager, fileListTask->pathType);
    if (storagePath == NULL) {
        DFILE_LOGE(TAG, "can't get storage path for pathType %u", fileListTask->pathType);
        return;
    }
 
    char *fullPath = GetFullFilePath(storagePath, newFileName);
    if (fullPath != NULL) {
        if (DFileRemove(session, fullPath) == 0) {
            DFILE_LOGI(TAG, "remove existing file");
        }
        free(fullPath);
    }
#endif
    return;
}

int32_t VtransRenameFileIfExisting(DFileSession *session, DFileRenamePara *renamePara, int32_t isFileExisting,
    FileListTask *fileListTask)
{
    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, fileListTask->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "vtransManager is NULL");
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexLock(&vtransManager->fileCreatedMutex) != 0) {
        DFILE_LOGE(TAG, "lock vtransManager mutex failed");
        return NSTACKX_EFAILED;
    }
    if (vtransManager->realFileInfo[fileListTask->vtransRealFileId].fileCreated == NSTACKX_FALSE) {
        if (isFileExisting == NSTACKX_EEXIST && fileListTask->onRenameFile == NULL) {
            DFILE_LOGE(TAG, "vtrans rename failed, isFileExisting %d onRenameFile is NULL ? %d", isFileExisting,
                fileListTask->onRenameFile == NULL);
            (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
            return NSTACKX_EFAILED;
        }
        vtransManager->realFileInfo[fileListTask->vtransRealFileId].fileCreated = NSTACKX_TRUE;
        fileListTask->isFirstVtransOfFile = NSTACKX_TRUE;
        DFILE_LOGI(TAG, "Vtrans: set trans#%u as the FirstVtransOfFile", fileListTask->transId);
    }
    if (fileListTask->isFirstVtransOfFile) {
        if (isFileExisting == NSTACKX_EOK) {
            if (strcpy_s(vtransManager->realFileInfo[fileListTask->vtransRealFileId].newfileName,
                NSTACKX_MAX_REMOTE_PATH_LEN, renamePara->initFileName) != EOK) {
                DFILE_LOGE(TAG, "strcpy_s error");
                (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
                return NSTACKX_EFAILED;
            }
            (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
            return NSTACKX_EOK;
        }
        /* First Vtrans: Rename and Save new filename */
        CallRenameFile(fileListTask, renamePara);
        if (strcpy_s(vtransManager->realFileInfo[fileListTask->vtransRealFileId].newfileName,
            NSTACKX_MAX_REMOTE_PATH_LEN, renamePara->newFileName) != EOK) {
            DFILE_LOGE(TAG, "strcpy_s error");
            (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
            return NSTACKX_EFAILED;
        }
        VtransRemoveExistingFile(session, fileListTask, renamePara->newFileName);
    } else {
        /* Following Vtrans: use the saved filename */
        if (strcpy_s(renamePara->newFileName, NSTACKX_MAX_REMOTE_PATH_LEN,
            vtransManager->realFileInfo[fileListTask->vtransRealFileId].newfileName) != EOK) {
            DFILE_LOGE(TAG, "strcpy_s error");
            (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "transId %u is not the first trans", fileListTask->transId);
    }
    (void)PthreadMutexUnlock(&vtransManager->fileCreatedMutex);
    return NSTACKX_EOK;
}

int32_t AddVtransToSession(DFileTrans *trans)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;

    if (!trans->fileList->vtransFlag) {
        return NSTACKX_EOK;
    }

    DFILE_LOGI(TAG, "Vtrans:Add vtrans#%u of trans#%u to session", trans->transId, trans->fileList->vtransRealTransId);

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        if (session->allTaskCount >= NSTACKX_MAX_FILE_LIST_NUM) {
            DFILE_LOGE(TAG, "more than %d recv task", NSTACKX_MAX_FILE_LIST_NUM);
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "Vtrans:creating manager of trans#%u", trans->fileList->vtransRealTransId);
        vtransManager = calloc(1, sizeof(DFileVtransManager));
        if (vtransManager == NULL) {
            return NSTACKX_ENOMEM;
        }
        vtransManager->realFileInfo = calloc(trans->fileList->vtransTotalFileNum, sizeof(RealFileInfo));
        if (vtransManager->realFileInfo == NULL) {
            free(vtransManager);
            return NSTACKX_ENOMEM;
        }
        InitVtransManager(vtransManager, trans);
        if (PthreadMutexInit(&vtransManager->fileCreatedMutex, NULL) != 0) {
            free(vtransManager->realFileInfo);
            free(vtransManager);
            DFILE_LOGE(TAG, "vtransManager fileCreatedMutex init failed");
            return NSTACKX_EFAILED;
        }

        ListInsertTail(&session->vtransManagerList, &vtransManager->list);
        session->allTaskCount++;
    }

    DFileVtrans *vtrans = FindVtransInManager(vtransManager, trans);
    if (vtrans) {
        return NSTACKX_EOK;
    }

    vtrans = calloc(1, sizeof(DFileVtrans));
    if (vtrans == NULL) {
        return NSTACKX_ENOMEM;
    }
    DFILE_LOGI(TAG, "Vtrans:Insert vtrans#%u to transManager#%u", trans->transId, trans->fileList->vtransRealTransId);
    ListInsertTail(&vtransManager->vtransListHead, &vtrans->list);
    vtrans->trans = trans;
    vtrans->status = -1;
    return NSTACKX_EOK;
}

int32_t InitVtrans(DFileTrans *trans, FileListInfo *fileListInfo)
{
    trans->fileList->vtransFlag = fileListInfo->vtransFlag;
    trans->fileList->vtransTotalNum = fileListInfo->vtransTotalNum;
    trans->fileList->vtransRealTransId = fileListInfo->vtransRealTransId;
    trans->fileList->vtransRealFileId = fileListInfo->vtransRealFileId;
    trans->fileList->vtransTotalFileNum = fileListInfo->vtransTotalFileNum;
    trans->fileList->vtransTotalFileSize = fileListInfo->vtransTotalFileSize;
    if (AddVtransToSession(trans) != NSTACKX_EOK) {
        return NSTACKX_ENOMEM;
    }
    return NSTACKX_EOK;
}

static DFileVtrans *GetVtrans(DFileTrans *trans)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NULL;
    }

    DFileVtrans *vtrans = FindVtransInManager(vtransManager, trans);
    if (!vtrans) {
        DFILE_LOGE(TAG, "Vtrans #%u not found.", trans->transId);
    }

    return vtrans;
}

int32_t MarkVtransDelete(DFileTrans *trans)
{
    DFileVtrans *vtrans = GetVtrans(trans);
    if (!vtrans) {
        return NSTACKX_EFAILED;
    }

    vtrans->deleted = NSTACKX_TRUE;
    return NSTACKX_EOK;
}

int32_t UpdateVtransStatus(DFileTrans *trans, uint8_t status)
{
    DFileVtrans *vtrans = GetVtrans(trans);
    if (!vtrans) {
        return NSTACKX_EFAILED;
    }

    vtrans->status = status;
    return NSTACKX_EOK;
}

static int32_t CheckAllVtransCreated(DFileTrans *trans, uint8_t *result)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    List *pos = NULL;
    uint16_t count = 0;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans: Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NSTACKX_EFAILED;
    }

    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        count++;
    }

    if (count < vtransManager->vtransTotalNum) {
        *result = NSTACKX_FALSE;
    } else {
        *result = NSTACKX_TRUE;
    }

    return NSTACKX_EOK;
}

int32_t CheckAllVtransRecvFilelist(DFileTrans *trans, uint8_t *result)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;
    List *pos = NULL;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NSTACKX_EFAILED;
    }

    *result = NSTACKX_TRUE;
    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        if (vtrans->status < DFILE_TRANS_MSG_FILE_LIST_RECEIVED) {
            *result = NSTACKX_FALSE;
            break;
        }
    }

    return NSTACKX_EOK;
}


int32_t CheckAllVtransMarkedDelete(DFileTrans *trans, uint8_t *result)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;
    List *pos = NULL;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NSTACKX_EFAILED;
    }

    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        if (vtrans->deleted == NSTACKX_FALSE) {
            *result = NSTACKX_FALSE;
            return NSTACKX_EOK;
        }
    }
    *result = NSTACKX_TRUE;
    DFILE_LOGI(TAG, "Vtrans: trans#%u all marked deleted.", trans->fileList->vtransRealTransId);
    return NSTACKX_EOK;
}

int32_t CheckAllVtransFinished(DFileTrans *trans, uint8_t *finished, DFileTransMsgType *status,
    DFileTransErrorCode *errorCode)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;
    List *pos = NULL;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NSTACKX_EFAILED;
    }

    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        if (vtrans->status != DFILE_TRANS_MSG_FILE_RECEIVED && vtrans->status != DFILE_TRANS_MSG_FILE_SEND_FAIL &&
            vtrans->status != DFILE_TRANS_MSG_FILE_SENT && vtrans->status != DFILE_TRANS_MSG_FILE_RECEIVE_FAIL) {
            *finished = NSTACKX_FALSE;
            return NSTACKX_EOK;
        }
    }
    *finished = NSTACKX_TRUE;

    if (trans->isSender) {
        *status = DFILE_TRANS_MSG_FILE_SENT;
    } else {
        *status = DFILE_TRANS_MSG_FILE_RECEIVED;
    }
    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        if (vtrans->status == DFILE_TRANS_MSG_FILE_RECEIVE_FAIL ||
            vtrans->status == DFILE_TRANS_MSG_FILE_SEND_FAIL) {
            *status = vtrans->status;
            *errorCode = vtrans->trans->errorCode;
            break;
        }
    }

    return NSTACKX_EOK;
}

static int32_t GetVtransAllFiles(DFileTrans *trans, char *files[], uint32_t *fileNum, uint8_t flag)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;
    List *pos = NULL;
    FileList *filelist = NULL;
    uint32_t copyNum = 0;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return NSTACKX_EFAILED;
    }

    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        filelist = vtrans->trans->fileList;
        for (uint32_t i = 0; i < filelist->num; i++) {
            if (filelist->list[i].startOffset > 0) {
                continue;
            }

            if (!flag || (((filelist->list[i]).flags) & flag)) {
                if (filelist->noticeFileNameType == NOTICE_FILE_NAME_TYPE) {
                    files[copyNum] = filelist->list[i].fileName;
                } else {
                    files[copyNum] = filelist->list[i].fullFileName;
                }
                copyNum++;
                if (copyNum >= *fileNum) {
                    DFILE_LOGI(TAG, "copied file num %u reaches input array size %u", copyNum, *fileNum);
                    return NSTACKX_EOK;
                }
            }
        }
    }

    *fileNum = copyNum;

    return NSTACKX_EOK;
}

void GetVtransTotalProgress(DFileTrans *trans, DFileTransMsg *oldMsg, DFileTransMsg *newMsg)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;
    List *pos = NULL;
    uint64_t totalTransferred = 0;

    if (!trans->fileList->vtransFlag) {
        return;
    }

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return;
    }

    trans->bytesTransferred = oldMsg->transferUpdate.bytesTransferred;

    LIST_FOR_EACH(pos, &vtransManager->vtransListHead) {
        vtrans = (DFileVtrans*)pos;
        totalTransferred += vtrans->trans->bytesTransferred;
    }

    newMsg->transferUpdate.transId = vtransManager->vtransRealTransId;
    newMsg->transferUpdate.totalBytes = trans->fileList->vtransTotalFileSize;
    newMsg->transferUpdate.bytesTransferred = totalTransferred;
    return;
}

DFileMsgType ConvertTransMsgToDFileMsg(DFileTransMsgType msgType)
{
    switch (msgType) {
        case DFILE_TRANS_MSG_FILE_LIST_RECEIVED:
            return DFILE_ON_FILE_LIST_RECEIVED;
        case DFILE_TRANS_MSG_FILE_SENT:
            return DFILE_ON_FILE_SEND_SUCCESS;
        case DFILE_TRANS_MSG_FILE_RECEIVED:
            return DFILE_ON_FILE_RECEIVE_SUCCESS;
        case DFILE_TRANS_MSG_FILE_SEND_FAIL:
            return DFILE_ON_FILE_SEND_FAIL;
        case DFILE_TRANS_MSG_FILE_RECEIVE_FAIL:
            return DFILE_ON_FILE_RECEIVE_FAIL;
        case DFILE_TRANS_MSG_IN_PROGRESS:
            return DFILE_ON_TRANS_IN_PROGRESS;
        default:
            return DFILE_ON_FATAL_ERROR;
    }
}

void NotifySessionProgress(DFileSession *session)
{
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    if (FileManagerGetTotalBytes(session->fileManager, &data.transferUpdate.totalBytes) == NSTACKX_EOK &&
        FileManagerGetBytesTransferred(session->fileManager, &data.transferUpdate.bytesTransferred) == NSTACKX_EOK
        && data.transferUpdate.bytesTransferred <= data.transferUpdate.totalBytes
        && data.transferUpdate.bytesTransferred > 0) {
        NotifyMsgRecver(session, DFILE_ON_SESSION_IN_PROGRESS, &data);
    }
}

void VtransNotifyMsg(DFileTrans *dFileTrans, DFileTransMsgType msgType, DFileTransMsg *oldMsg)
{
    PeerInfo *peerInfo = dFileTrans->context;
    DFileSession *session = peerInfo->session;
    uint8_t result = 0;
    DFileTransErrorCode errorCode = DFILE_TRANS_NO_ERROR;
    DFileTransMsg newMsg;
    char *files[NSTACKX_DFILE_MAX_FILE_NUM] = {0};

    (void)memset_s(&newMsg, sizeof(newMsg), 0, sizeof(newMsg));
    newMsg.fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
    newMsg.fileList.userData = dFileTrans->fileList->userData;
    newMsg.fileList.transId = dFileTrans->fileList->vtransRealTransId;

    switch (msgType) {
        case DFILE_TRANS_MSG_IN_PROGRESS:
            GetVtransTotalProgress(dFileTrans, oldMsg, &newMsg);
            DFileCopyTransMsg(dFileTrans, &newMsg);
            break;
        case DFILE_TRANS_MSG_FILE_LIST_RECEIVED:
            if (UpdateVtransStatus(dFileTrans, msgType) != NSTACKX_EOK ||
                (CheckAllVtransCreated(dFileTrans, &result) != NSTACKX_EOK || result == NSTACKX_FALSE) ||
                (CheckAllVtransRecvFilelist(dFileTrans, &result) != NSTACKX_EOK || result == NSTACKX_FALSE)) {
                return;
            }
            break;
        case DFILE_TRANS_MSG_FILE_SENT:
            NotifySessionProgress(session);
            /* -fallthrough */
        case DFILE_TRANS_MSG_FILE_RECEIVED:
            if (UpdateVtransStatus(dFileTrans, msgType) != NSTACKX_EOK ||
                (CheckAllVtransCreated(dFileTrans, &result) != NSTACKX_EOK || result == NSTACKX_FALSE) ||
                (CheckAllVtransFinished(dFileTrans, &result, &msgType, &errorCode) != NSTACKX_EOK ||
                result == NSTACKX_FALSE)) {
                return;
            }
            newMsg.errorCode = ConvertTransError(errorCode);
            break;
        case DFILE_TRANS_MSG_FILE_SEND_FAIL:
        case DFILE_TRANS_MSG_FILE_RECEIVE_FAIL:
            newMsg.errorCode = ConvertTransError(dFileTrans->errorCode);
            break;
        default:
            break;
    }

    if (GetVtransAllFiles(dFileTrans, files, &newMsg.fileList.fileNum, 0) != NSTACKX_EOK) {
        return;
    }
    newMsg.fileList.files = (const char **)files;
    if (msgType == DFILE_TRANS_MSG_IN_PROGRESS) {
        return;
    }
    NotifyMsgRecver(session, ConvertTransMsgToDFileMsg(msgType), &newMsg);
}

void DestroyAllVtrans(DFileTrans *trans)
{
    PeerInfo *peerInfo = trans->context;
    DFileSession *session = peerInfo->session;
    DFileVtrans *vtrans = NULL;

    DFileVtransManager *vtransManager = FindVtransManagerInSession(session, trans->fileList->vtransRealTransId);
    if (!vtransManager) {
        DFILE_LOGE(TAG, "Vtrans: Manager of trans#%u not found.", trans->fileList->vtransRealTransId);
        return;
    }

    while (!ListIsEmpty(&vtransManager->vtransListHead)) {
        vtrans = (DFileVtrans *)ListPopFront(&vtransManager->vtransListHead);
        if (vtrans != NULL) {
            RealTransDestroy(vtrans->trans);
            free(vtrans);
        }
    }

    PthreadMutexDestroy(&vtransManager->fileCreatedMutex);
    ListRemoveNode(&vtransManager->list);
    free(vtransManager->realFileInfo);
    free(vtransManager);

    session->allTaskCount--;

    return;
}

void DFileVtransForceDestroy(DFileTrans *trans)
{
    DestroyAllVtrans(trans);
}

void DFileVtransDelayDestroy(DFileTrans *trans)
{
    uint8_t result = 0;

    if (MarkVtransDelete(trans) != NSTACKX_EOK) {
        return;
    }

    if (CheckAllVtransCreated(trans, &result) != NSTACKX_EOK || result != NSTACKX_TRUE) {
        return;
    }

    if (CheckAllVtransMarkedDelete(trans, &result) != NSTACKX_EOK || result != NSTACKX_TRUE) {
        return;
    }

    DestroyAllVtrans(trans);
}

int32_t InitOutboundQueueWait(DFileSession *session)
{
    if (SemInit(&session->outboundQueueWait[0], 0, 0) != 0) {
        return NSTACKX_EFAILED;
    }

    if (session->isMultiPath) {
        if (SemInit(&session->outboundQueueWait[1], 0, 0) != 0) {
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

void DestroyOutboundQueueWait(DFileSession *session)
{
    SemDestroy(&session->outboundQueueWait[0]);
    if (session->isMultiPath) {
        SemDestroy(&session->outboundQueueWait[1]);
    }
}

void PostOutboundQueueWait(DFileSession *session)
{
    SemPost(&session->outboundQueueWait[0]);
    if (session->isMultiPath) {
        SemPost(&session->outboundQueueWait[1]);
    }
}

void HandlePeerDown(DFileSession *session, uint8_t socketIndex, int32_t errorCode)
{
    PeerShuttedEvent(socketIndex);

    if (session->isMultiPath == NSTACKX_FALSE) {
        PostFatalEvent(session, errorCode);
        return;
    }

    DFILE_LOGI(TAG, "MpEscape. Socket:%hhu error.", socketIndex);
    session->mpPeerState[socketIndex] = DFILE_PEER_STATE_CLOSED;

    /* check if this peer already shutted down. Handle only once. */
    uint8_t otherIndex = GetOtherSocketIndex(socketIndex);
    if (session->mpSingleMode == otherIndex) {
        DFILE_LOGI(TAG, "MpEscape. Peer:%hhu already down.", socketIndex);
        return;
    }

    /* send peer down frame to notify remote */
    SendPeerDownFrame(session, socketIndex);

    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    if (!peerInfo) {
        PostFatalEvent(session, errorCode);
        return;
    }

    if (PostEvent(&session->eventNodeChain, session->epollfd, ShutDownPeer, peerInfo) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent ShutDownPeer failed");
        DFileSessionSetFatalFlag(session);
    }
}

void RealTransDestroy(DFileTrans *dFileTrans)
{
    uint16_t transId = dFileTrans->transId;
    uint16_t sessionId = dFileTrans->session->sessionId;

    free(dFileTrans->remainDataFrame);
    dFileTrans->remainDataFrame = NULL;

    if (dFileTrans->fileManagerTaskStarted) {
        DFILE_LOGI(TAG, "transId %u FileManagerStopTask", dFileTrans->transId);
        if (FileManagerStopTask(dFileTrans->fileManager, dFileTrans->transId, FILE_LIST_TRANSFER_FINISH) !=
            NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u FileManagerStopTask failed", dFileTrans->transId);
        }
    }

    while (!ListIsEmpty(&dFileTrans->retryList)) {
        RetryNode *retryNode = (RetryNode *)ListPopFront(&dFileTrans->retryList);
        free(retryNode);
    }
    while (!ListIsEmpty(&dFileTrans->resetList)) {
        ResetNode *resetNode = (ResetNode *)ListPopFront(&dFileTrans->resetList);
        free(resetNode);
    }
    TimerDelete(dFileTrans->notifyProgressTimer);
    dFileTrans->notifyProgressTimer = NULL;
    FileListDestroy(dFileTrans->fileList);
    if (dFileTrans->list.next) {
        ListRemoveNode(&dFileTrans->list);
    }
    free(dFileTrans);
    DFILE_LOGI(TAG, "real trans destroy finish, transId %u, sessionId %u", transId, sessionId);
}
