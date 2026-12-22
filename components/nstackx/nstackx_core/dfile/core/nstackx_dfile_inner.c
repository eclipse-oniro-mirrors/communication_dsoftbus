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

#include "nstackx_dfile_inner.h"
#ifndef DFILE_ADAPT_MTP
#define NO_USE_IO_URING_FILESIZE 204800
#endif

#include "nstackx_dfile.h"
#include "nstackx_error.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_mtp_recv.h"
#include "securec.h"
#ifdef ENABLE_IOURING
#include "parameter.h"
#endif
/* currently enabled capabilities */
static uint32_t g_capabilities = NSTACKX_CAPS_WLAN_CATEGORY;

#define TAG "nStackXDFile"

static pthread_mutex_t g_dFileSessionIdMutex = PTHREAD_MUTEX_INITIALIZER;
/* wlan category from APP */
static uint32_t g_wlanCategory = NSTACKX_WLAN_CAT_TCP;
static uint16_t g_dFileSessionId = 0;
/* supported capabilities by default */
static uint32_t g_defaultCaps = 0;
static uint32_t g_internalCaps = 0;
static int32_t g_setCapsResult = 0;
List g_dFileSessionChain = {&(g_dFileSessionChain), &(g_dFileSessionChain)};

#ifdef BUILD_FOR_WINDOWS
#define DFILE_WINDOWS_MAPPED_ADDR_START 12
#endif
#if NSTACKX_DFILE_CAPS_CONFIGURABLE
static void CheckCapabilities(void)
{
    g_defaultCaps |= NSTACKX_CAPS_UDP_GSO | NSTACKX_CAPS_LINK_SEQUENCE;

#ifndef NSTACKX_WITH_LITEOS
    g_defaultCaps |= NSTACKX_CAPS_ZEROCOPY;
#endif
#if defined(NSTACKX_WITH_LITEOS)
    g_defaultCaps |= NSTACKX_CAPS_WLAN_CATEGORY | NSTACKX_CAPS_ALG_NORATE | NSTACKX_CAPS_RESUMABLE_TRANS;
#else
    g_defaultCaps |= (NSTACKX_CAPS_WLAN_CATEGORY | NSTACKX_CAPS_NO_RTT | NSTACKX_CAPS_DPA
                        | NSTACKX_CAPS_ALG_NORATE | NSTACKX_CAPS_RESUMABLE_TRANS);
#endif
}
#endif

uint32_t GetWlanCategory(void)
{
    return g_wlanCategory;
}

void RemovePeerInfo(DFileSession *session)
{
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->peerInfoChain) {
        PeerInfo *peerInfo = (PeerInfo *)pos;
        if (peerInfo->settingTimer != NULL) {
            TimerDelete(peerInfo->settingTimer);
            peerInfo->settingTimer = NULL;
        }
        ListRemoveNode(&peerInfo->list);
        LinkMapClean(peerInfo->priv);
        free(peerInfo);
        session->peerInfoCnt--;
    }
}

DFileSessionNode *GetDFileSessionNodeById(uint16_t sessionId)
{
    List *pos = NULL;
    DFileSessionNode *node = NULL;
    uint8_t isFound = NSTACKX_FALSE;

    LIST_FOR_EACH(pos, &g_dFileSessionChain) {
        node = (DFileSessionNode *)pos;
        if (node->sessionId == sessionId) {
            isFound = NSTACKX_TRUE;
            break;
        }
    }

    return isFound ? node : NULL;
}
static int32_t CapabilitiesVerification(uint32_t capabilities, uint32_t value)
{
    bool linkSequence = capabilities & NSTACKX_CAPS_LINK_SEQUENCE;
    bool tcp = (capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (value == NSTACKX_WLAN_CAT_TCP);
    bool zeroCopy = capabilities & NSTACKX_CAPS_ZEROCOPY;

    DFILE_LOGI(TAG, "linkSequence:%d tcp:%d", linkSequence, tcp);

    if (zeroCopy && !tcp) {
        DFILE_LOGI(TAG, "zeroCopy need to coexist with tcp.");
        return NSTACKX_CAPS_FAILED;
    }
#ifdef NSTACKX_WITH_LITEOS
    if (zeroCopy) {
        DFILE_LOGI(TAG, "liteos no support zeroCopy.");
        return NSTACKX_CAPS_FAILED;
    }
#endif

    return NSTACKX_EOK;
}
int32_t NSTACKX_DFileSetCapabilities(uint32_t capabilities, uint32_t value)
{
    int32_t ret;
    if (capabilities > NSTACKX_CAPS_MASK || value >= NSTACKX_WLAN_MAX) {
        DFILE_LOGE(TAG, "invalid capabilities");
        return NSTACKX_CAPS_FAILED;
    }
#if NSTACKX_DFILE_CAPS_CONFIGURABLE
    if (g_defaultCaps == 0) {
        CheckCapabilities();
    }
#endif
    g_capabilities = capabilities & g_defaultCaps;
    if (g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) {
        g_wlanCategory = value;
    } else {
        g_wlanCategory = 0;
    }
    ret = CapabilitiesVerification(capabilities, value);
    DFILE_LOGI(TAG, "currently set capabilities 0x%x (user 0x%x value %u) ret %d",
               g_capabilities, capabilities, value, ret);
    g_setCapsResult = ret;
    return ret;
}

int32_t AddDFileSessionNode(DFileSession *session)
{
    DFileSessionNode *node = calloc(1, sizeof(DFileSessionNode));
    if (node == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }

    node->session = session;
    node->sessionId = session->sessionId;
    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        free(node);
        return NSTACKX_EFAILED;
    }
    ListInsertTail(&g_dFileSessionChain, &node->list);
    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
}

bool IsSessionChainEmpty(void)
{
    bool stateOk = false;
    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return false;
    }

    stateOk = ListIsEmpty(&g_dFileSessionChain);
    (void)SessionMtxUnlock();
    return stateOk;
}
DFileSessionNode *PopDFileSessionNodeById(uint16_t sessionId)
{
    DFileSessionNode *node = NULL;
    List *pos = NULL;
    List *tmp = NULL;
    uint8_t isFound = NSTACKX_FALSE;

    LIST_FOR_EACH_SAFE(pos, tmp, &g_dFileSessionChain) {
        node = (DFileSessionNode *)pos;
        if (node->sessionId == sessionId) {
            ListRemoveNode(&node->list);
            isFound = NSTACKX_TRUE;
            break;
        }
    }

    if (isFound) {
        return node;
    }
    return NULL;
}

static inline void PostSessionCreate(DFileSession *session)
{
    session->capability = g_capabilities | NSTACKX_CAPS_RESUMABLE_TRANS;
    session->internalCaps = g_internalCaps | NSTACKX_INTERNAL_CAPS_CLEAR_POLICY | NSTACKX_INTERNAL_CAPS_DPA;
    session->cipherCapability = NSTACKX_CIPHER_AES_GCM | NSTACKX_CIPHER_CHACHA;
    if (session->isMultiPath == NSTACKX_FALSE) {
        session->internalCaps |= NSTACKX_INTERNAL_CAPS_EMPTY_DIR;
    }
    if (session->isMultiPathMtpV2) {
        session->internalCaps |= NSTACKX_INTERNAL_CAPS_MULTIPATH_MTPV2;
    }
    session->wlanCategory = g_wlanCategory;
}
#ifdef ENABLE_IOURING
static bool CheckNotUseIoUring()
{
    char key[] = "persist.dataclone.io_uring.switch";
    char valueGet[2] = "1";
    int32_t ret = GetParameter(key, "1", valueGet, 2);
    if (ret < 0) {
        DFILE_LOGE(TAG, "GetParameter ret: %d, errno: %d", ret, errno);
        return NSTACKX_TRUE;
    }
    if (valueGet[0] == '1') {
        DFILE_LOGI(TAG, "valueGet 1");
        return NSTACKX_FALSE;
    }
    DFILE_LOGI(TAG, "valueGet 0");
    return NSTACKX_TRUE;
}
#endif

static void DFileSessionBaseInit(DFileSession *session, DFileSessionType type, DFileMsgReceiver msgReceiver,
    uint16_t sessionId, uint8_t pathType)
{
    uint32_t i;

    session->sessionId = sessionId;
    session->transFlag = NSTACKX_FALSE;
    session->closeFlag = NSTACKX_FALSE;
    session->resetFlag = NSTACKX_FALSE;
    session->bindType = INIT_STATUS;
    session->sessionType = type;
    session->msgReceiver = msgReceiver;
    session->peerInfoCnt = 0;
    session->mpSingleMode = MP_SINGLE_MODE_OFF;
    session->wantTransId = 1;
    session->state = SETTING_NEGOTIATING;
    ListInitHead(&session->eventNodeChain);
    ListInitHead(&session->dFileTransChain);
    ListInitHead(&session->peerInfoChain);
    for (i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        ListInitHead(&session->outboundQueue[i]);
    }
    ListInitHead(&session->inboundQueue);
    ListInitHead(&session->pendingFileLists);
    ListInitHead(&session->vtransManagerList);
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    ListInitHead(&session->smallFileLists);
#endif
    for (i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        session->recvBuffer[i] = NULL;
        session->socket[i] = NULL;
        session->acceptSocket[i] = NULL;
    }
    for (i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        session->transSlot[i].isWorking = NSTACKX_FALSE;
        session->transSlot[i].transId = 0;
        session->transSlot[i].peerInfo = NULL;
    }

    for (i = 0; i < NSTACKX_MAX_CLIENT_SEND_THREAD_NUM; i++) {
        ListInitHead(&session->freeIovList[i]);
    }

    bool isTcp = (g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (g_wlanCategory == NSTACKX_WLAN_CAT_TCP);
    session->maxFrameSize = isTcp ? NSTACKX_TCP_MAX_FRAME_SIZE : NSTACKX_UDP_MAX_FRAME_SIZE;
    session->hasDpa = CheckHasDpa();
    if (type == DFILE_SESSION_TYPE_CLIENT) {
        session->localUseDpa =
            (g_capabilities & NSTACKX_CAPS_DPA) == NSTACKX_CAPS_DPA ? session->hasDpa : NSTACKX_FALSE;
    }
    session->localUseHeaderEnc = NSTACKX_TRUE;
    session->remoteUseHeaderEnc = NSTACKX_FALSE;
    session->settingUseHeaderEnc = NSTACKX_FALSE;
    session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_NONE;
    session->setClearPolicyWaitInited = false;
    session->clearPolicy = CLEAR_POLICY_ALL;
    session->hasReportFilesState = NSTACKX_FALSE;
    session->hasReportConnSucc = NSTACKX_FALSE;
    session->speedLimit = UINT32_MAX;
#ifdef DFILE_ADAPT_MTP
    session->toUseMcast = 0;
    session->isJoinMultiGroup = 0;
    session->mcastNegotiateTimeout = 0;
    session->mcastNegotiateAcked = 0;
    session->multicastGroupId = 0;
#endif
    (void)memset_s(&session->fileCallbacks, sizeof(DFileFileCallback), 0, sizeof(DFileFileCallback));
    if (pathType == PATH_MULTIPATH_UDP) {
        InitSessionMpConfig(session);
        if (isTcp) {
            g_capabilities |= NSTACKX_CAPS_LINK_SEQUENCE;
        }
    }
    if (pathType == PATH_MULTIPATH_MTP) {
        session->isMultiPathMtp = NSTACKX_TRUE;
        session->isMultiPathMtpV2 = NSTACKX_TRUE;
        DFILE_LOGI(TAG, "NO_USE_IO_URING_FILESIZE: %u", NO_USE_IO_URING_FILESIZE);
#ifdef ENABLE_IOURING
        session->notUseIoUring = CheckNotUseIoUring();
#endif
        if (isTcp) {
            g_capabilities |= NSTACKX_CAPS_LINK_SEQUENCE;
        }
    }
}

void DestroyOutboundQueueLock(DFileSession *session)
{
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        PthreadMutexDestroy(&session->outboundQueueLock[i]);
    }
}

static int32_t InitOutBoundQueueLock(DFileSession *session)
{
    if (PthreadMutexInit(&session->outboundQueueLock[0], NULL) != 0) {
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexInit(&session->outboundQueueLock[1], NULL) != 0) {
        PthreadMutexDestroy(&session->outboundQueueLock[0]);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t DFileSessionMutexInit(DFileSession *session)
{
    if (session == NULL) {
        return NSTACKX_EFAILED;
    }

    if (InitOutBoundQueueLock(session) != NSTACKX_EOK) {
        goto L_ERR_OUTBOUND_QUEUE_LOCK;
    }
    if (PthreadMutexInit(&session->eventChainLock, NULL) != 0) {
        goto L_ERR_EVENT_CHAIN_LOCK;
    }
    if (PthreadMutexInit(&session->inboundQueueLock, NULL) != 0) {
        goto L_ERR_INBOUND_QUEUE_LOCK;
    }

    if (PthreadMutexInit(&session->transIdLock, NULL) != 0) {
        goto L_ERR_TRANS_ID_LOCK;
    }

    if (PthreadMutexInit(&session->socketLock, NULL) != 0) {
        goto L_ERR_BACKPRESS_LOCK;
    }

    if (PthreadMutexInit(&session->backPressLock, NULL) != 0) {
        goto L_ERR_PATH_NUM_LOCK;
    }

    if (MutexListInit(&session->transferDoneAckList, MAX_TRANSFERDONE_ACK_NODE_COUNT) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "transferDoneAckList InitList error");
        goto L_ERR_TRANS_DONE_ACK_LOCK;
    }

    if (MutexListInit(&session->tranIdStateList, MAX_TRANSTATELISTSIZE) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "tranIdStateList InitList error");
        goto L_ERR_TRANS_STATE_LOCK;
    }
    return NSTACKX_EOK;
L_ERR_TRANS_STATE_LOCK:
    MutexListDestory(&session->transferDoneAckList);
L_ERR_TRANS_DONE_ACK_LOCK:
    PthreadMutexDestroy(&session->backPressLock);
L_ERR_PATH_NUM_LOCK:
    PthreadMutexDestroy(&session->socketLock);
L_ERR_BACKPRESS_LOCK:
    PthreadMutexDestroy(&session->transIdLock);
L_ERR_TRANS_ID_LOCK:
    PthreadMutexDestroy(&session->inboundQueueLock);
L_ERR_INBOUND_QUEUE_LOCK:
    PthreadMutexDestroy(&session->eventChainLock);
L_ERR_EVENT_CHAIN_LOCK:
    DestroyOutboundQueueLock(session);
L_ERR_OUTBOUND_QUEUE_LOCK:
    return NSTACKX_EFAILED;
}

static int32_t GetDFileSessionId(uint16_t *sessionId)
{
    if (PthreadMutexLock(&g_dFileSessionIdMutex) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return NSTACKX_EFAILED;
    }

    if (g_dFileSessionId == 0) {
        ListInitHead(&g_dFileSessionChain);
#ifdef DFILE_ADAPT_MTP
        InitBufferManager();
#endif
    }
    if (g_dFileSessionId == UINT16_MAX) {
        g_dFileSessionId = 1;
    } else {
        g_dFileSessionId++;
    }
    *sessionId = g_dFileSessionId;

    if (PthreadMutexUnlock(&g_dFileSessionIdMutex) != 0) {
        *sessionId = 0;
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

bool CheckHasDpa(void)
{
    const char *dpaFileName = "/proc/net/bridge_dfx_info";
    if (access(dpaFileName, F_OK) == 0) {
        DFILE_LOGI(TAG, "dpa file exist");
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

DFileSession *DFileSessionCreate(DFileSessionType type, DFileMsgReceiver msgReceiver, uint8_t pathType)
{
    uint16_t sessionId = 0;
    if ((g_setCapsResult == NSTACKX_CAPS_FAILED) || (GetDFileSessionId(&sessionId) != NSTACKX_EOK)) {
        DFILE_LOGE(TAG, "not ready to create session, g_setCapsResult %u", g_setCapsResult);
        return NULL;
    }

    if (type == DFILE_SESSION_TYPE_CLIENT) {
        DFileClientCreateEvent();
    }
    if (type == DFILE_SESSION_TYPE_SERVER) {
        DFileServerCreateEvent();
    }

    DFileSession *session = calloc(1, sizeof(DFileSession));
    if (session == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NULL;
    }

    DFileSessionBaseInit(session, type, msgReceiver, sessionId, pathType);
#ifdef DFILE_ADAPT_MTP
    if (pathType == PATH_MULTIPATH_MTP) {
        uint64_t expectVal = MTP_MP_PATH_NOT_INIT;
        if (!NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[0], &expectVal, MTP_MP_PATH_WORKING)) {
            DFILE_LOGE(TAG, "socket %u was inited", 0);
            goto L_ERR_SEM;
        }
    }
#endif
    if (InitOutboundQueueWait(session) != NSTACKX_EOK) {
        goto L_ERR_SEM;
    }

    session->epollfd = CreateEpollDesc();
    if (!IsEpollDescValid(session->epollfd)) {
        goto L_ERR_EPOLL;
    }

    if (SemInit(&session->blockEvtSem, 0, 0) != 0) {
        goto L_ERR_SEM_BLOCK_INIT;
    }

    if (SemInit(&session->rstFrameAckWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "rst frame wait init failed");
        goto L_ERR_SEM_RST_INIT;
    }

    if (DFileSessionMutexInit(session) != NSTACKX_EOK) {
        goto L_ERR_MUTEX;
    }
    PostSessionCreate(session);
    return session;
L_ERR_MUTEX:
    SemDestroy(&session->rstFrameAckWait);
L_ERR_SEM_RST_INIT:
    SemDestroy(&session->blockEvtSem);
L_ERR_SEM_BLOCK_INIT:
    CloseEpollDesc(session->epollfd);
    session->epollfd = INVALID_EPOLL_DESC;
L_ERR_EPOLL:
    DestroyOutboundQueueWait(session);
L_ERR_SEM:
    free(session);
    return NULL;
}

uint32_t NSTACKX_DFileGetCapabilities(void)
{
#if NSTACKX_DFILE_CAPS_CONFIGURABLE
    if (g_defaultCaps) {
        return g_capabilities;
    }
    CheckCapabilities();
    g_capabilities = g_defaultCaps & NSTACKX_CAPS_UDP_GSO;
#endif
    return g_defaultCaps;
}

void NSTACKX_DFileSetInternalCapabilities(uint32_t capabilities)
{
    if (capabilities & NSTACKX_INTERNAL_CAPS_MEMLOG) {
        if (EnableMemLog() == 0) {
            DFILE_LOGI(TAG, "memlog is not enabled");
        } else {
            DFILE_LOGI(TAG, "memlog is enabled");
        }
    }
    g_internalCaps = capabilities & (NSTACKX_INTERNAL_CAPS_NORW |
        NSTACKX_INTERNAL_CAPS_MEMLOG | NSTACKX_INTERNAL_CAPS_EMPTY_DIR);

    DFILE_LOGI(TAG, "currently set internal capabilities 0x%x", capabilities);
}

static void DFileSessionInitSocket(DFileSession *session, Socket *socket, uint8_t socketIndex)
{
    session->protocol = CapsTcp(session) ? NSTACKX_PROTOCOL_TCP : NSTACKX_PROTOCOL_UDP;
    session->socket[socketIndex] = socket;
    if (!CapsTcp(session)) {
        int32_t sockSendBufLen = (session->abmSwitchStatus == ABM_SWITCH_ON) ?
            SOCKET_SEND_BUFFER_ABM : SOCKET_SEND_BUFFER;
        if (setsockopt(socket->sockfd, SOL_SOCKET, SO_SNDBUF, (void *)&sockSendBufLen, sizeof(int32_t)) != 0) {
            DFILE_LOGE(TAG, "set sender socket send buffer size failed");
        }
    }

    if (CapsTcp(session)) {
        SetTcpKeepAlive(socket->sockfd);
    }
}

static void CompatCheckCapabilities(DFileSession *session, Socket *socket)
{
    struct sockaddr_in *addr = (session->sessionType == DFILE_SESSION_TYPE_CLIENT) ?
        &socket->dstAddr : &socket->srcAddr;
    if (!CapsTcp(session)) {
        socket->supportGSO = UtilCheckGSOSupport(socket->sockfd, addr);
    } else {
        socket->supportGSO = NSTACKX_TRUE;
    }
    if (g_defaultCaps == 0) {
        if (socket->supportGSO) {
            session->capability |= NSTACKX_CAPS_UDP_GSO;
        }
    } else {
        if (session->capability & NSTACKX_CAPS_UDP_GSO) {
            if (socket->supportGSO) {
                session->capability |= NSTACKX_CAPS_UDP_GSO;
            } else {
                session->capability &= ~NSTACKX_CAPS_UDP_GSO;
            }
        }
    }
#if defined(NSTACKX_WITH_LITEOS) || defined(BUILD_FOR_OHOS)
    if (!CapsTcp(session)) {
        session->capability |= NSTACKX_CAPS_ALG_NORATE;
    }
#endif
    if (session->isMultiPath && CapsTcp(session)) {
        session->capability |= NSTACKX_CAPS_NO_RTT;
    }

#if defined(NSTACKX_DEVICE_L2)
    session->capsCheck |= NSTACKX_INTERNAL_CAPS_DEVICE_L2;
#endif
    session->capsCheck |= NSTACKX_INTERNAL_CAPS_CRC_CHECK;

    if (!((g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (g_wlanCategory != NSTACKX_WLAN_CAT_TCP))) {
        if (addr->sin_family == AF_INET6) {
            session->maxFrameSize = NSTACKX_UDP_MAX_FRAME_SIZE_V6;
        }
    }

#if defined(BUILD_FOR_OHOS) && !defined(NSTACKX_WITH_LITEOS) && !defined(BUILD_FOR_WINDOWS)
    /*
    * The size of a received UDP message is up to MTU value.
    * SO use recvmmsg to reduce the number of syscalls and context switches.
    */
    if (socket->protocol == NSTACKX_PROTOCOL_UDP) {
        if (NSTACKX_UDP_MAX_SEGMENT > 1 && NSTACKX_UDP_MAX_SEGMENT == NSTACKX_UDP_MAX_SEGMENT_V6) {
            session->capsCheck |= NSTACKX_INTERNAL_CAPS_RECVMMSG;
        }
    }
#endif
    DFILE_LOGI(TAG, "current capabilities gso:%d link_sequence:%d tcp:%d norw:%d"
        " memlog:%d AlgNoRate:%d CrcCheck:%d RecvMmsg:%d",
        CapsGSO(session), CapsLinkSeq(session), CapsTcp(session), CapsNoRW(session), CapsMemLog(session),
        CapsAlgNoRate(session), CapsCrcCheck(session), CapsRecvMmsg(session));
}

static int32_t DFileCreateRecvBuffer(DFileSession *session, uint8_t index)
{
    if (session->recvBuffer[index] != NULL) {
        DFILE_LOGW(TAG, "already created recv buffer");
        return NSTACKX_EOK;
    }
    session->recvBuffer[index] = calloc(1, session->maxFrameSize);
    if (session->recvBuffer[index] == NULL) {
        DFILE_LOGE(TAG, "can not get memory");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}
int32_t DFileRecverInit(DFileSession *session, struct sockaddr_in *sockAddr, uint8_t socketIndex)
{
    SocketProtocol protocol;
    if (CapsTcp(session)) {
        protocol = NSTACKX_PROTOCOL_TCP;
    } else {
        protocol = NSTACKX_PROTOCOL_UDP;
    }

    Socket *socket = ServerSocket(protocol, sockAddr);
    if (socket == NULL) {
        return NSTACKX_EFAILED;
    }

    /* Note: If the monitoring method is not select, this restriction should be removed */
    if (CheckFdSetSize(socket->sockfd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "CheckFdSetSize failed");
        CloseSocket(socket);
        return NSTACKX_EFAILED;
    }
    session->socket[socketIndex] = socket;
    session->protocol = protocol;
    DFILE_LOGI(TAG, "create server socket %d protocol is %d", socket->sockfd, protocol);
    int32_t optVal = 0;
    socklen_t optLen = sizeof(optVal);
    if (getsockopt(socket->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&optVal, &optLen) == 0) {
        DFILE_LOGI(TAG, "default recv buf is %d bytes", optVal);
    }

#if defined(NSTACKX_WITH_LITEOS)
    if (!CapsTcp(session)) {
#endif
        int32_t sockRecvBufLen = (session->abmSwitchStatus == ABM_SWITCH_ON) ?
            SOCKET_RECV_BUFFER_ABM : SOCKET_RECV_BUFFER;
        if (setsockopt(socket->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&sockRecvBufLen, sizeof(int32_t)) != 0) {
            DFILE_LOGE(TAG, "set receiver socket recv buffer size failed, error %d", GetErrno());
        }
        LOGI(TAG, "abmSwitchStatus is %d, sockRecvBufLen is %d, socketIndex is %u", session->abmSwitchStatus,
            sockRecvBufLen, socketIndex);
        if (getsockopt(socket->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&optVal, &optLen) == 0) {
            DFILE_LOGI(TAG, "recv buf is %d bytes", optVal);
        }
#if defined(NSTACKX_WITH_LITEOS)
    }
#endif
    CompatCheckCapabilities(session, socket);
    int32_t ret = DFileCreateRecvBuffer(session, socketIndex);
    if (ret != NSTACKX_EOK) {
        CloseSocket(session->socket[socketIndex]);
        session->socket[socketIndex] = NULL;
    }
    return ret;
}

static void FixConnType(ConnectType *connType)
{
    if ((*connType != CONNECT_TYPE_P2P && *connType != CONNECT_TYPE_WLAN)) {
#if defined(__x86_64__)
        *connType = CONNECT_TYPE_P2P;
#else
        *connType = CONNECT_TYPE_WLAN;
#endif
        DFILE_LOGI(TAG, "connet type isn't wlan or p2p, and will be set to %s by default",
            (*connType == CONNECT_TYPE_P2P) ? ("P2P") : ("WLAN"));
    }
}

int32_t DFileSenderInitWithTargetDev(DFileSession *session, const struct sockaddr_in *sockAddr,
    ConnectType *connType, const char *localInterface, uint8_t socketIndex)
{
    SocketProtocol protocol = CapsTcp(session) ? NSTACKX_PROTOCOL_TCP : NSTACKX_PROTOCOL_UDP;
    Socket *socket = ClientSocketWithTargetDev(protocol, sockAddr, localInterface, NSTACKX_TRUE);
    if (socket == NULL) {
        DFILE_LOGE(TAG, "socket is null");
        return NSTACKX_EFAILED;
    }

    /* Note: If the monitoring method is not select, this restriction should be removed */
    if (!(session->isMultiPathMtp && socketIndex == 1)) {
        if (CheckFdSetSize(socket->sockfd) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "CheckFdSetSize failed");
            CloseSocket(socket);
            return NSTACKX_EFAILED;
        }
    }

    DFileSessionInitSocket(session, socket, socketIndex);
    int32_t ret;
    if (sockAddr->sin_family == AF_INET) {
        ret = GetConnectionType(socket->srcAddr.sin_addr.s_addr, socket->dstAddr.sin_addr.s_addr, connType);
    } else {
        ret = GetConnectionTypeIp6(&socket->srcAddr6, connType);
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get connect type failed, ret = %d", ret);
        goto L_ERR_PEER_SOCK;
    }
    FixConnType(connType);
    PeerInfo *peerInfo = NULL;
    if (!(session->isMultiPathMtp && socketIndex == 1 && session->peerInfoCnt == NSTACKX_MULTI_PATH_NUM)) {
        peerInfo = CreatePeerInfo(session, &socket->dstAddr, 0, *connType, socketIndex);
        if (peerInfo == NULL) {
            goto L_ERR_PEER_SOCK;
        }
        ListInsertTail(&session->peerInfoChain, &peerInfo->list);
    }
    CompatCheckCapabilities(session, socket);
    if (DFileCreateRecvBuffer(session, socketIndex) == NSTACKX_EFAILED) {
        goto L_ERR_PEER_INFO;
    }
    return NSTACKX_EOK;
L_ERR_PEER_INFO:
    if (peerInfo != NULL) {
        ListRemoveNode(&peerInfo->list);
        LinkMapClean(peerInfo->priv);
        free(peerInfo);
        session->peerInfoCnt--;
    }
L_ERR_PEER_SOCK:
    CloseSocket(session->socket[socketIndex]);
    session->socket[socketIndex] = NULL;
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileAddrChkCov(struct sockaddr_in *addr, socklen_t addrLen, struct sockaddr_in6 *sockAddr)
{
    if (addr == NULL || (uint32_t)addrLen < sizeof(struct sockaddr_in)) {
        DFILE_LOGE(TAG, "addr NULL or addrLen too small");
        return NSTACKX_EFAILED;
    }
    if ((addr->sin_family == AF_INET && (uint32_t)addrLen != sizeof(struct sockaddr_in)) ||
        (addr->sin_family == AF_INET6 && (uint32_t)addrLen != sizeof(struct sockaddr_in6))) {
        DFILE_LOGE(TAG, "addrLen error");
        return NSTACKX_EFAILED;
    }
    if (NSTACKX_DFileAddrCov(addr, addrLen, sockAddr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "NSTACKX_DFileAddrCov failed");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileAddrCov(struct sockaddr_in *addr, socklen_t addrLen, struct sockaddr_in6 *sockAddr)
{
    int ret = memcpy_s(sockAddr, sizeof(*sockAddr), addr, addrLen);
    if (ret != EOK) {
        DFILE_LOGE(TAG, "memcpy_s addr failed");
        return NSTACKX_EFAILED;
    }
    if (sockAddr->sin6_family == AF_INET6) {
        sockAddr->sin6_port = htons(sockAddr->sin6_port);
        if (IN6_IS_ADDR_V4MAPPED(&sockAddr->sin6_addr)) {
            struct sockaddr_in *sockAddr4 = (struct sockaddr_in *)sockAddr;
            sockAddr4->sin_family = AF_INET;
#ifdef BUILD_FOR_WINDOWS
            uint32_t sAddr;
            (void)memcpy_s(&sAddr, sizeof(sAddr), &sockAddr->sin6_addr.u.Byte[DFILE_WINDOWS_MAPPED_ADDR_START],
                sizeof(sAddr));
            sockAddr4->sin_addr.s_addr = htonl(sAddr);
#else
            sockAddr4->sin_addr.s_addr = htonl(sockAddr->sin6_addr.s6_addr32[3]);
#endif
        }
    } else if (sockAddr->sin6_family == AF_INET) {
        struct sockaddr_in *sockAddr4 = (struct sockaddr_in *)sockAddr;
        sockAddr4->sin_port = htons(sockAddr4->sin_port);
        sockAddr4->sin_addr.s_addr = htonl(sockAddr4->sin_addr.s_addr);
    } else {
        DFILE_LOGE(TAG, "sin_family error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

void InitSockaddr(const struct sockaddr_in *inSockAddr, struct sockaddr_in *sockAddr)
{
    bool isIp4 = inSockAddr->sin_family == AF_INET;
    socklen_t addrlen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);
    (void)memset_s(sockAddr, addrlen, 0, addrlen);
    if (isIp4) {
        sockAddr->sin_family = AF_INET;
        sockAddr->sin_port = htons(inSockAddr->sin_port);
        sockAddr->sin_addr.s_addr = htonl(inSockAddr->sin_addr.s_addr);
        DFILE_LOGI(TAG, "DFile server port %u", inSockAddr->sin_port);
    } else {
        struct sockaddr_in6 *sockAddr6 = (struct sockaddr_in6 *)sockAddr;
        *sockAddr6 = *(const struct sockaddr_in6 *)inSockAddr;
        sockAddr6->sin6_port = htons(sockAddr6->sin6_port);
        DFILE_LOGI(TAG, "DFile server port %u", sockAddr6->sin6_port);
        if (IN6_IS_ADDR_V4MAPPED(&sockAddr6->sin6_addr)) {
            sockAddr->sin_family = AF_INET;
#ifdef BUILD_FOR_WINDOWS
            (void)memcpy_s(&sockAddr->sin_addr.s_addr, sizeof(uint32_t),
                &sockAddr6->sin6_addr.u.Byte[DFILE_WINDOWS_MAPPED_ADDR_START], sizeof(uint32_t));
#else
            sockAddr->sin_addr.s_addr = sockAddr6->sin6_addr.s6_addr32[3];
#endif
        }
    }
}
#if defined NSTACKX_DFILE_SUPPORT_MP && defined DFILE_ADAPT_MTP

static void PostRemoveDFileSocket(void *arg)
{
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)arg;
    if (IsNotNeedToRunBlockEvt(blockEvtArg->session)) {
        goto EXIT;
    }
    DFileSession *session = blockEvtArg->session;
    DFILE_LOGI(TAG, "PostRemoveDFileSocket");
    RemoveDFileSocket(session, 1);
EXIT:
    BlockEvtBreak(blockEvtArg->session);
    free(blockEvtArg);
}

void PostToClearDfileSocket(DFileSession *session, uint8_t sockId)
{
    if (PostEventBlock(session, PostRemoveDFileSocket, (void *)&sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEventBlock failed");
        RemoveDFileSocket(session, sockId);
    }
}

void CloseInvalidPathSocketMainLoop(DFileSession *session, uint8_t sockId)
{
    MtpSession *mtpSession = session->mtpSession;
    if (mtpSession == NULL) {
        DFILE_LOGE(TAG, "mtpSession is null");
        return;
    }
    DFILE_LOGI(TAG, "CloseInvalidPathSocketMainLoop");
    RemoveDFileSocket(session, sockId);
    RemoveMtpSocket(session, sockId);
}

int32_t ClearPeerInfo(const DFileSession *session, uint8_t socketIndex)
{
    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(session, socketIndex);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't find peerInfo of index: %u", socketIndex);
        return NSTACKX_EFAILED;
    }
    peerInfo->state = SETTING_NEGOTIATING;
    peerInfo->settingTimeoutCnt = 0;
    peerInfo->createMtpServerSuccess = NSTACKX_FALSE;
    return NSTACKX_EOK;
}

static void ClearErrorPathRecodedByte(MtpTransferTask *mtpTransferTask, uint8_t socketIndex)
{
    if (mtpTransferTask->recBytesTranferred[socketIndex].inited) {
        mtpTransferTask->recBytesTranferred[socketIndex].inited = NSTACKX_FALSE;
        mtpTransferTask->recBytesTranferred[socketIndex].bytesTransferred = 0;
    }
}

void ClearTransferTaskMpStatus(MtpTransferTask *mtpTransferTask, MtpSession *mtpSession, int sockId)
{
    if (mtpTransferTask != NULL) {
        ClearErrorPathRecodedByte(mtpTransferTask, sockId);
        if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
            mtpTransferTask->sendStatus = MTP_EVENT_TRANSMIT_ACK;
            mtpTransferTask->ackAndSockerr[sockId].isError = NSTACKX_TRUE;
            mtpTransferTask->errSockId = sockId;
        }
        if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
            mtpTransferTask->sendStatus = MTP_EVENT_RETRANSMIT_FILE;
            mtpTransferTask->errSockId = sockId;
            mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
            mtpSession->onlySendInfo[0].canPostData = NSTACKX_TRUE;
            mtpSession->epollTimeOut = 0;
        }
        mtpTransferTask->sendHeaderFlags &= ~(1u << sockId);
    } else {
        mtpSession->isRemoveInHeaderLoop = NSTACKX_TRUE;
    }
    mtpSession->needToClearFlags &= ~(1u << sockId);
}

void RemoveDFileSocket(DFileSession *session, uint8_t sockId)
{
    if (session->socket[sockId] != NULL) {
        CloseSocket(session->socket[sockId]);
        session->socket[sockId] = NULL;
    }
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER && session->acceptSocket[sockId] != NULL) {
        CloseSocket(session->acceptSocket[sockId]);
        session->acceptSocket[sockId] = NULL;
        session->acceptFlag[sockId] = NSTACKX_FALSE;
    }
}

void RemoveMtpSocket(DFileSession *session, uint8_t sockId)
{
    MtpSession *mtpSession = session->mtpSession;
    if (mtpSession->mtpSocket[sockId] != NULL) {
        MtpDeRegisterEpollTask(mtpSession->mtpSocket[sockId]->sockfd, mtpSession->epollFd);
        DestroyMtpSocket(mtpSession->mtpSocket[sockId]);
        mtpSession->mtpSocket[sockId] = NULL;
        session->mtpSocket[sockId] = NULL;
    }

    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        if (mtpSession->mtpAcceptSocket[sockId] != NULL) {
            MtpDeRegisterEpollTask(mtpSession->mtpAcceptSocket[sockId]->sockfd, mtpSession->epollFd);
            DestroyMtpSocket(mtpSession->mtpAcceptSocket[sockId]);
            mtpSession->mtpAcceptSocket[sockId] = NULL;
            mtpSession->acceptFlag[sockId] = NSTACKX_FALSE;
        }
    }
}

static void SetMtpMpPathStatus(MtpSession *mtpSession, int sockId, uint64_t expectVal, uint64_t desiredVal)
{
    NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
        &expectVal, desiredVal);
}

int32_t HandleSocketFailure(MtpTransferTask *mtpTransferTask, MtpSession *mtpSession, uint16_t sockId)
{
    int32_t ret = NSTACKX_EOK;
    if (PthreadMutexLock(&mtpSession->dFileSession->socketLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_END;
    }
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (sockId == 0 || (!IsNeedToHandleSockFail(mtpSession, 1) &&
        !NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[sockId],
        &expectVal, MTP_MP_PATH_DELETING))) {
        ret = NSTACKX_EFAILED;
        (void)PthreadMutexUnlock(&mtpSession->dFileSession->socketLock);
        goto L_END;
    }

    DFILE_LOGI(TAG, "HandleSocketFailure sockid: %d", sockId);
    if (CheckIfMtpSocketValid(mtpSession, sockId)) {
        DestroyMtpOnlySendThread(mtpSession, sockId);
        DestroyMtpOnlyRecvThread(mtpSession, sockId);
        mtpSession->activePathFlags &= ~(1u << sockId);
        mtpSession->dFileSession->hasReportMpAddPathConnSucc = NSTACKX_FALSE;
        mtpSession->socketCanSendData[sockId] = NSTACKX_FALSE;
    }
    if (ClearPeerInfo(mtpSession->dFileSession, sockId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "can't found peerInfo!");
    }
    RemoveMtpSocket(mtpSession->dFileSession, sockId);
    (void)PthreadMutexUnlock(&mtpSession->dFileSession->socketLock);
    // PostToClearDfileSocket 是阻塞post给主线程处理，因为MpReq和MpRes处理要加锁，所以需要提前解锁socketLock
    PostToClearDfileSocket(mtpSession->dFileSession, sockId);
    ClearTransferTaskMpStatus(mtpTransferTask, mtpSession, sockId);
    mtpSession->socketCanSendData[sockId] = NSTACKX_FALSE;
    mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
    SetMtpMpPathStatus(mtpSession, sockId, MTP_MP_PATH_DELETING, MTP_MP_PATH_NOT_INIT);
    DFileNotifyPathNumberChange(mtpSession->dFileSession, MP_DOUBLE_TO_SINGLE,
        mtpSession->dFileSession->linkType[sockId]);
L_END:
    mtpSession->handleSockFailFlags &= ~(1u << sockId);
    return ret;
}

PeerInfo *SearchPeerByLinkType(const DFileSession *session, DFileLinkType linkType)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (peerInfo->session->sessionId != session->sessionId || peerInfo->linkType != linkType) {
            continue;
        }
        return peerInfo;
    }
    return NULL;
}

int32_t ReadMtpFileCtxFromPipe(MtpSession *mtpSession, MtpFileCtx *curMtpFileCtx)
{
    uint8_t *fileOffset = (uint8_t *)curMtpFileCtx;
    int length = sizeof(MtpFileCtx);
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        int ret = read(mtpSession->mtpFileFdPipe[PIPE_OUT], fileOffset, (size_t)length);
        if (ret < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                continue;
            }
            DFILE_LOGE(TAG, "read file ctx failed, errno:%d, ret:%d", errno, ret);
            return NSTACKX_EFAILED;
        }
        if (ret != length) {
            fileOffset = fileOffset + ret;
            length = length - ret;
            continue;
        }
        return NSTACKX_EOK;
    }
    return NSTACKX_EFAILED;
}
#endif