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

#include "nstackx_dfile.h"
#include "nstackx_dfile_config.h"
#include "nstackx_dfile_control.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_private.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_event.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_util.h"
#include "securec.h"
#ifdef MBEDTLS_INCLUDED
#include "nstackx_mbedtls.h"
#else
#include "nstackx_openssl.h"
#endif
#ifdef DFILE_ENABLE_HIDUMP
#include "nstackx_getopt.h"
#endif
#include "nstackx_dfile_1_to_n.h"

#define TAG "nStackXDFile"

/* this lock will been destroy only when process exit. */
pthread_mutex_t g_dFileSessionChainMutex = PTHREAD_MUTEX_INITIALIZER;
#define WAIT_FOR_MCAST_RECV_S 2

/* currently enabled capabilities */
static uint32_t g_capabilities;

typedef struct {
    DFileSession *session;
    char *path;
    int32_t ret;
} DFileSetStoragePathCtx;

static int32_t CheckSessionIdValid(int32_t sessionId)
{
    if (sessionId < 0 || sessionId > UINT16_MAX) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static int32_t CheckFileNum(uint32_t fileNum)
{
    if (fileNum == 0 || fileNum > NSTACKX_DFILE_MAX_FILE_NUM) {
        DFILE_LOGE(TAG, "invalid fileNum %u, MAX file num %u", fileNum, NSTACKX_DFILE_MAX_FILE_NUM);
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static void DFileSetStoragePathInner(void *arg)
{
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)arg;
    DFileSetStoragePathCtx *ctx = (DFileSetStoragePathCtx *)blockEvtArg->arg;
    if (IsNotNeedToRunBlockEvt(blockEvtArg->session)) {
        DFILE_LOGE(TAG, "not need to run DFileSetStoragePathInner");
        goto FREE_EXIT;
    }

    if (FileManagerSetWritePath(ctx->session->fileManager, ctx->path) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "filemanager set write path failed");
        ctx->ret = NSTACKX_EFAILED;
    }
FREE_EXIT:
    BlockEvtBreak(blockEvtArg->session);
    free(blockEvtArg);
}

static int32_t CheckSetStoragePathPara(int32_t sessionId, const char *path)
{
    size_t len;
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK || path == NULL) {
        DFILE_LOGE(TAG, "invalid arg input");
        return NSTACKX_EINVAL;
    }

    len = strnlen(path, NSTACKX_MAX_PATH_LEN + 1);
    if (len == 0 || len > NSTACKX_MAX_PATH_LEN) {
        DFILE_LOGE(TAG, "Invalid path name length");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileSetStoragePath(int32_t sessionId, const char *path)
{
    DFileSetStoragePathCtx *ctx = NULL;

    if (CheckSetStoragePathPara(sessionId, path) != NSTACKX_EOK) {
        return NSTACKX_EINVAL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EINVAL;
    }

    ctx = (DFileSetStoragePathCtx *)malloc(sizeof(DFileSetStoragePathCtx));
    if (ctx == NULL) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "malloc ctx failed");
        return NSTACKX_ENOMEM;
    }

    /* When second parameter is NULL, realpath() uses malloc() to allocate a buffer of up to PATH_MAX bytes. */
    ctx->path = DFileRealPath(node->session, path, NULL);
    if (ctx->path == NULL) {
        DFILE_LOGE(TAG, "can't get canonicalized absolute pathname");
        (void)SessionMtxUnlock();
        free(ctx);
        return NSTACKX_EFAILED;
    }

    if (!IsAccessiblePath(node->session, ctx->path, W_OK, S_IFDIR)) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "the input path isn't a valid writable folder");
        free(ctx->path);
        free(ctx);
        return NSTACKX_EFAILED;
    }

    ctx->session = node->session;
    int32_t ret = NSTACKX_EOK;
    ctx->ret = NSTACKX_EOK;
    if (PostEventBlock(node->session, DFileSetStoragePathInner, ctx) != NSTACKX_EOK || ctx->ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEventBlock error");
        ret = NSTACKX_EFAILED;
    }
    free(ctx->path);
    free(ctx);
    ctx = NULL;
    (void)SessionMtxUnlock();
    return ret;
}

static uint8_t HasRepeatedNumber(const uint16_t *data, uint16_t len)
{
    uint16_t i, j;
    for (i = 0; i < len; i++) {
        for (j = i + 1; j < len; j++) {
            if (data[i] == data[j]) {
                return NSTACKX_TRUE;
            }
        }
    }
    return NSTACKX_FALSE;
}


typedef struct {
    DFileSession *session;
    char *pathList[NSTACKX_MAX_STORAGE_PATH_NUM];
    uint16_t pathType[NSTACKX_MAX_STORAGE_PATH_NUM];
    uint16_t pathNum;
    int32_t ret;
} DFileSetStoragePathListCtx;

static void ClearStoragePathListCtx(DFileSetStoragePathListCtx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    for (uint16_t i = 0; i < ctx->pathNum; i++) {
        free(ctx->pathList[i]);
        ctx->pathList[i] = NULL;
    }
    free(ctx);
}

static void DFileSetStoragePathListInner(void *arg)
{
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)arg;
    DFileSetStoragePathListCtx *ctx = (DFileSetStoragePathListCtx *)blockEvtArg->arg;

    if (IsNotNeedToRunBlockEvt(blockEvtArg->session)) {
        DFILE_LOGE(TAG, "not need to run DFileSetStoragePathListInner");
        goto FREE_EXIT;
    }

    if (FileManagerSetWritePathList(ctx->session->fileManager, ctx->pathList, ctx->pathType, ctx->pathNum) !=
        NSTACKX_EOK) {
        DFILE_LOGE(TAG, "filemanager set write path failed");
        ctx->ret = NSTACKX_EFAILED;
    }

FREE_EXIT:
    /* if set filemanager write path list successfully, the pathList menmber will be freed in filemanager */
    BlockEvtBreak(blockEvtArg->session);
    free(blockEvtArg);
}

static DFileSetStoragePathListCtx *CreateStoragePathListCtx(DFileSession *session, const char *path[],
                                                            const uint16_t *pathType, uint16_t pathNum)
{
    DFileSetStoragePathListCtx *ctx = NULL;
    uint16_t i, pos;

    if (pathNum > NSTACKX_MAX_STORAGE_PATH_NUM) {
        DFILE_LOGE(TAG, "invalid pathNum");
        return NULL;
    }

    ctx = (DFileSetStoragePathListCtx *)malloc(sizeof(DFileSetStoragePathListCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "malloc ctx failed");
        return NULL;
    }

    for (i = 0; i < pathNum; i++) {
        /* When second parameter is NULL, realpath() uses malloc() to allocate a buffer of up to PATH_MAX bytes. */
        ctx->pathList[i] = DFileRealPath(session, path[i], NULL);
        if (ctx->pathList[i] == NULL) {
            DFILE_LOGE(TAG, "can't get canonicalized absolute pathname");
            pos = i;
            goto L_ERR;
        }
        if (!IsAccessiblePath(session, ctx->pathList[i], W_OK, S_IFDIR)) {
            DFILE_LOGE(TAG, "the input path isn't a valid writable folder");
            pos = i + 1;
            goto L_ERR;
        }
        ctx->pathType[i] = pathType[i];
    }
    ctx->pathNum = pathNum;
    ctx->session = (DFileSession *)session;
    return ctx;

L_ERR:
    while (pos > 0) {
        free(ctx->pathList[pos - 1]);
        ctx->pathList[pos - 1] = NULL;
        pos--;
    }
    free(ctx);
    return NULL;
}

static int32_t CheckSetStoragePathListPara(int32_t sessionId, const char *path[], const uint16_t *pathType,
                                           uint16_t pathNum)
{
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK || path == NULL || pathType == NULL || pathNum == 0 ||
        pathNum > NSTACKX_MAX_STORAGE_PATH_NUM) {
        DFILE_LOGE(TAG, "invalid arg input");
        return NSTACKX_EINVAL;
    }

    if (HasRepeatedNumber(pathType, pathNum)) {
        DFILE_LOGE(TAG, "has repeated type");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileSetStoragePathList(int32_t sessionId, const char *path[], const uint16_t *pathType,
                                        uint16_t pathNum)
{
    DFileSetStoragePathListCtx *ctx = NULL;

    if (CheckSetStoragePathListPara(sessionId, path, pathType, pathNum) != NSTACKX_EOK) {
        return NSTACKX_EINVAL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EINVAL;
    }

    ctx = CreateStoragePathListCtx(node->session, path, pathType, pathNum);
    if (ctx == NULL) {
        (void)SessionMtxUnlock();
        return NSTACKX_ENOMEM;
    }
    ctx->ret = NSTACKX_EOK;
    if (PostEventBlock(node->session, DFileSetStoragePathListInner, ctx) != NSTACKX_EOK || ctx->ret != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "PostEventBlock error");
        ClearStoragePathListCtx(ctx);
        return NSTACKX_EFAILED;
    }
    free(ctx);
    ctx = NULL;
    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
}

static uint8_t IsValidStringArray(const char *str[], uint32_t fileNum, size_t maxLen)
{
    if (str == NULL || fileNum == 0) {
        DFILE_LOGE(TAG, "invalid input, str = null or fileNum = 0");
        return NSTACKX_FALSE;
    }
    for (uint32_t i = 0; i < fileNum; i++) {
        if (str[i] == NULL) {
            DFILE_LOGE(TAG, "invalid input, str[%u] = null", i);
            return NSTACKX_FALSE;
        }
        size_t len = strnlen(str[i], maxLen + 1);
        if (len == 0 || len > maxLen) {
            DFILE_LOGE(TAG, "invalid input, str[%u] length = %u, maxLen %u", i, len, maxLen);
            return NSTACKX_FALSE;
        }
    }
    return NSTACKX_TRUE;
}

static int32_t CheckSendFilesPara(int32_t sessionId, const char *files[], uint32_t fileNum, const char *userData)
{
    size_t userDataLen;
    if (CheckFileNum(fileNum) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "fileNum %u is out of range (0, %d]", fileNum, NSTACKX_DFILE_MAX_FILE_NUM);
        return NSTACKX_EINVAL;
    }

    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK ||
        !IsValidStringArray(files, fileNum, NSTACKX_MAX_PATH_LEN)) {
        return NSTACKX_EINVAL;
    }

    if (userData == NULL) {
        userDataLen = 0;
        DFILE_LOGW(TAG, "send file with no user data.");
    } else {
        userDataLen = strnlen(userData, NSTACKX_MAX_USER_DATA_SIZE + 1);
    }

    if (userDataLen > NSTACKX_MAX_USER_DATA_SIZE) {
        DFILE_LOGE(TAG, "send file with too long user data len");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileSendFiles(int32_t sessionId, const char *files[], uint32_t fileNum, const char *userData)
{
    if (CheckSendFilesPara(sessionId, files, fileNum, userData) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "CheckSendFilesPara failed");
        return NSTACKX_EINVAL;
    }

    return SendFilesInner(sessionId, files, NULL, fileNum, userData);
}

static int32_t CheckSendFilesWithRemotePathPara(int32_t sessionId, const char *files[], const char *remotePath[],
                                                uint32_t fileNum, const char *userData)
{
    if (CheckFileNum(fileNum) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "fileNum to send is 0 or too large");
        return NSTACKX_EINVAL;
    }

    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK ||
        !IsValidStringArray(files, fileNum, NSTACKX_MAX_PATH_LEN) ||
        !IsValidStringArray(remotePath, fileNum, NSTACKX_MAX_REMOTE_PATH_LEN)) {
        DFILE_LOGE(TAG, "invalid arg input");
        return NSTACKX_EINVAL;
    }

    if (userData != NULL && strnlen(userData, NSTACKX_MAX_USER_DATA_SIZE + 1) > NSTACKX_MAX_USER_DATA_SIZE) {
        DFILE_LOGE(TAG, "send file with too long user data len");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileSendFilesWithRemotePath(int32_t sessionId, const char *files[], const char *remotePath[],
                                             uint32_t fileNum, const char *userData)
{
    if (remotePath == NULL) {
        DFILE_LOGI(TAG, "remotePath is NULL");
        return NSTACKX_DFileSendFiles(sessionId, files, fileNum, userData);
    }

    if (CheckSendFilesWithRemotePathPara(sessionId, files, remotePath, fileNum, userData) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "CheckSendFilesWithRemotePathPara failed");
        return NSTACKX_EINVAL;
    }

    return SendFilesInner(sessionId, files, remotePath, fileNum, userData);
}

static void DFileClearTransferDoneAckList(DFileSession *session)
{
    List *pos = NULL;
    List *tmp = NULL;
    TransferDoneAckNode *transferDoneAckNode = NULL;
    if (PthreadMutexLock(&session->transferDoneAckList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &session->transferDoneAckList.head) {
        transferDoneAckNode = (TransferDoneAckNode *)pos;
        ListRemoveNode(&transferDoneAckNode->list);
        free(transferDoneAckNode->sendBuff);
        free(transferDoneAckNode);
        session->transferDoneAckList.size--;
    }
    if (PthreadMutexUnlock(&session->transferDoneAckList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return;
    }
    return;
}

static void DFileSessionClean(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;

    LIST_FOR_EACH_SAFE(pos, tmp, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (peerInfo->settingTimer != NULL) {
            TimerDelete(peerInfo->settingTimer);
            peerInfo->settingTimer = NULL;
        }
        ListRemoveNode(&peerInfo->list);
        LinkMapClean(peerInfo->priv);
        free(peerInfo);
    }
    if (IsEpollDescValid(session->epollfd)) {
        CloseEpollDesc(session->epollfd);
        session->epollfd = INVALID_EPOLL_DESC;
    }
    DestroyOutboundQueueWait(session);
    PthreadMutexDestroy(&session->inboundQueueLock);
    DestroyOutboundQueueLock(session);
    PthreadMutexDestroy(&session->transIdLock);
    PthreadMutexDestroy(&session->socketLock);
    PthreadMutexDestroy(&session->backPressLock);
    PthreadMutexDestroy(&session->eventChainLock);
    DFileClearTransferDoneAckList(session);
    MutexListDestory(&session->transferDoneAckList);
    MutexListDestory(&session->tranIdStateList);
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        free(session->recvBuffer[i]);
    }
    SemDestroy(&session->blockEvtSem);
    ClearCryptCtx(session->cryptPara.ctx);
    (void)memset_s(&session->cryptPara, sizeof(CryptPara), 0, sizeof(CryptPara));
    free(session);
    return;
}

static void DFileRecverDestory(DFileSession *session)
{
    CloseSocket(session->socket[0]);
    CloseSocket(session->socket[1]);
    session->socket[0] = NULL;
    session->socket[1] = NULL;
}

static int32_t StartDFileThreads(DFileSession *session)
{
    if (CreateReceiverPipe(session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Create pipe failed");
        goto L_ERR_PIPE;
    }

    if (EventModuleInit(&session->eventNodeChain, session->epollfd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Event module init failed!");
        goto L_ERR_EVENT;
    }

    if (StartDFileThreadsInner(session) == NSTACKX_EOK) {
        return NSTACKX_EOK;
    }

    EventNodeChainClean(&session->eventNodeChain);
    CloseEpollDesc(session->epollfd);
    session->epollfd = INVALID_EPOLL_DESC;
L_ERR_EVENT:
    DestroyReceiverPipe(session);
L_ERR_PIPE:
    return NSTACKX_EFAILED;
}

static void StopDFileThreads(DFileSession *session)
{
    /* Clear event callback */
    ClearEvent(&session->eventNodeChain, session->epollfd);
    PthreadJoin(session->senderTid[0], NULL);
    session->senderTid[0] = INVALID_TID;
    if (session->isMultiPath) {
        PthreadJoin(session->senderTid[1], NULL);
        session->senderTid[1] = INVALID_TID;
    }

    PthreadJoin(session->receiverTid, NULL);
    session->receiverTid = INVALID_TID;
    PthreadJoin(session->controlTid, NULL);
    session->controlTid = INVALID_TID;

    /* Terminate file IO thread */
    StopFileManagerThreads(session->fileManager);
    /* Clear event callback */
    ClearEvent(&session->eventNodeChain, session->epollfd);
    if (PthreadMutexLock(&session->eventChainLock) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "eventChainLock lock failed in StopDFileThreads");
    }
    EventNodeChainClean(&session->eventNodeChain);
    (void)PthreadMutexUnlock(&session->eventChainLock);
    CloseEpollDesc(session->epollfd);
    session->epollfd = INVALID_EPOLL_DESC;
    DestroyReceiverPipe(session);
}

int32_t StartSessionRunning(DFileSession *session, uint16_t SendThreadNum)
{
    session->clientSendThreadNum = SendThreadNum;
    if (StartDFileThreads(session) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (AddDFileSessionNode(session) != NSTACKX_EOK) {
        StopDFileThreads(session);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t NSTACKX_DFileInit(void)
{
    static pthread_mutex_t dfileInitMtx = PTHREAD_MUTEX_INITIALIZER;
    static bool isDfileInit = false;

    (void)PthreadMutexLock(&dfileInitMtx);
    if (isDfileInit) {
        (void)PthreadMutexUnlock(&dfileInitMtx);
        return NSTACKX_EOK;
    }
    if (SocketModuleInit() != NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&dfileInitMtx);
        return NSTACKX_EFAILED;
    }
    if (CongModuleInit() != NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&dfileInitMtx);
        goto L_ERR_CONG;
    }
#ifdef NSTACKX_WITH_LITEOS
    EpollEventPtrInit();
#endif

    isDfileInit = true;
    (void)PthreadMutexUnlock(&dfileInitMtx);
    return NSTACKX_EOK;

L_ERR_CONG:
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile server ");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileServer(struct sockaddr_in *localAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DFileMsgReceiver msgReceiver)
{
    DFILE_LOGI(TAG, "Begin to create dfile server ");
    struct sockaddr_in6 sockAddr;

    if (NSTACKX_DFileAddrChkCov(localAddr, addrLen, &sockAddr) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    DFileSession *session = DFileSessionCreate(DFILE_SESSION_TYPE_SERVER, msgReceiver, DFILE_SINGLE_PATH);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }
    if (DFileRecverInit(session, (struct sockaddr_in *)&sockAddr, 0) != NSTACKX_EOK) {
        goto L_ERR_RECVER_INIT;
    }

    if (CreateFileManager(session, key, keyLen, NSTACKX_FALSE, CONNECT_TYPE_NONE) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, 1) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }

    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileRecverDestory(session);
L_ERR_RECVER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile server ");
    return NSTACKX_EFAILED;
}

static void HandleAbmSwitchStatus(DFileSession *session, uint32_t abmSwitchStatus)
{
#ifdef ABM_SWITCH
    session->abmSwitchStatus = (abmSwitchStatus == ABM_SWITCH_ON) ? abmSwitchStatus : ABM_SWITCH_OFF;
    SetAbmSwitchStatus(session->abmSwitchStatus);
#else
    (void)session;
    (void)abmSwitchStatus;
#endif
}

/* DFX */
static void InitDFileDfxData(const char *localInterfaceName, DFileSession *session, bool isClient)
{
    if (session->abmSwitchStatus == ABM_SWITCH_OFF) {
        return;
    }
    InitDFileDfx();
    DfileStatisticalEntry* dfileStatisticalEntry = CreateDfxInstance(session->sessionId);
    if (dfileStatisticalEntry == NULL) {
        DFILE_LOGE(TAG, "dfileStatisticalEntry is null for sessionId:%u", session->sessionId);
        return;
    }
    dfileStatisticalEntry->abmSwitchStatus = session->abmSwitchStatus;
    dfileStatisticalEntry->transferFailReason = TRANSFER_FAIL_REASON_DEF;
    DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(session->sessionId);
    if (dfileDfxTempData == NULL) {
        DFILE_LOGE(TAG, "dfileDfxTempData is null for sessionId:%u", session->sessionId);
        return;
    }
    dfileDfxTempData->isClient = isClient;
    if (!dfileDfxTempData->isClient) {
        return;
    }
    if (localInterfaceName == NULL) {
        DFILE_LOGE(TAG, "localInterfaceName is null for sessionId:%u", session->sessionId);
        return;
    }
}

int32_t NSTACKX_DFileServerV2(struct sockaddr_in *localAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver, uint32_t abmSwitchStatus)
{
    DFILE_LOGI(TAG, "Begin to create dfile server ");
    DFileSession *session = NULL;
    struct sockaddr_in6 sockAddr;

    if (NSTACKX_DFileAddrChkCov(localAddr, addrLen, &sockAddr) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    session = DFileSessionCreate(DFILE_SESSION_TYPE_SERVER, msgReceiver, DFILE_SINGLE_PATH);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }

    HandleAbmSwitchStatus(session, abmSwitchStatus);

    if (DFileRecverInit(session, (struct sockaddr_in *)&sockAddr, 0) != NSTACKX_EOK) {
        goto L_ERR_RECVER_INIT;
    }

    if (CreateFileManager(session, key, keyLen, NSTACKX_FALSE, CONNECT_TYPE_NONE) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, 1) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }

    /* DFX */
    InitDFileDfxData(NULL, session, false);

    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileRecverDestory(session);
L_ERR_RECVER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile server ");
    return NSTACKX_EFAILED;
}

static void DFileSenderDestory(DFileSession *session)
{
    CloseSocket(session->socket[0]);
    CloseSocket(session->socket[1]);
    session->socket[0] = NULL;
    session->socket[1] = NULL;
    RemovePeerInfo(session);
}

static uint16_t GetClientSendThreadNum(const DFileSession *session, ConnectType connType)
{
    if (connType == CONNECT_TYPE_WLAN) {
        return NSTACKX_WLAN_CLIENT_SEND_THREAD_NUM;
    } else if (connType == CONNECT_TYPE_P2P) {
#if defined(NSTACKX_DEVICE_L1) || defined(BUILD_FOR_WINDOWS)
        return 1;
#endif

        if (CapsTcp(session)) {
            return 1;
        }

        if (session->abmSwitchStatus == ABM_SWITCH_ON) {
            return CapsGSO(session) ? NSTACKX_P2P_CLIENT_SEND_THREAD_NUM_GSO :
                NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO_ABM;
        } else {
            return CapsGSO(session) ? NSTACKX_P2P_CLIENT_SEND_THREAD_NUM_GSO :
                NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO;
        }
    } else {
        return 1;
    }
}

static void SendSettingToServer(DFileSession *session)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;
    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        peerInfo->state = SETTING_NEGOTIATING;
        DFileSessionSendSetting(peerInfo);
    }
}

#ifdef NSTACKX_DFILE_SUPPORT_MP
int32_t CheckSessionParaMpV2(const NSTACKX_SessionParaMpV2 sessionPara[], uint8_t paraNum)
{
    if (sessionPara == NULL || paraNum != 1) {
        LOGE(TAG, "sessionPara NULL is: %u, paraNum: %u", sessionPara == NULL, paraNum);
        return NSTACKX_EINVAL;
    }
    uint32_t wlanCategory = GetWlanCategory();
    bool linkSequence = g_capabilities & NSTACKX_CAPS_LINK_SEQUENCE;
    bool isTcp = (g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (wlanCategory == NSTACKX_WLAN_CAT_TCP);
    if (linkSequence && !isTcp) {
        LOGE(TAG, "mpudp and linkSequence can not coexist");
        return NSTACKX_EFAILED;
    }
    if (sessionPara[0].linkType >= DFILE_LINK_MAX) {
        LOGE(TAG, "linkType: %u is't valid", sessionPara[0].linkType);
        return NSTACKX_EFAILED;
    }
    if (sessionPara[0].addr == NULL) {
        LOGE(TAG, "addr is NULL");
        return NSTACKX_EFAILED;
    }
    if (sessionPara[0].addr->sin_family == AF_INET) {
        if (sessionPara[0].addrLen != sizeof(struct sockaddr_in)) {
            LOGE(TAG, "sin_family=AF_INET but addrLen %u is not sockaddr_in %u", sessionPara[0].addrLen,
                sizeof(struct sockaddr_in));
            return NSTACKX_EFAILED;
        }
    } else if (sessionPara[0].addr->sin_family == AF_INET6) {
        if (sessionPara[0].addrLen != sizeof(struct sockaddr_in6)) {
            LOGE(TAG, "sin_family=AF_INET6 but addrLen %u is not sockaddr_in6 %u ", sessionPara[0].addrLen,
                sizeof(struct sockaddr_in6));
            return NSTACKX_EFAILED;
        }
    } else {
        LOGE(TAG, "sin_family is neither AF_INET6 nor AF_INET");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CheckServerParaMp(const NSTACKX_ServerParaMp para[], uint8_t paraNum)
{
    if (para == NULL || paraNum != NSTACKX_MULTI_PATH_NUM) {
        return NSTACKX_EFAILED;
    }
    uint32_t wlanCategory = GetWlanCategory();
    bool linkSequence = g_capabilities & NSTACKX_CAPS_LINK_SEQUENCE;
    bool isTcp = (g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (wlanCategory == NSTACKX_WLAN_CAT_TCP);
    if (linkSequence && !isTcp) {
        LOGI(TAG, "mpudp and linkSequence can not coexist");
        return NSTACKX_EFAILED;
    }

    for (uint8_t i = 0; i < paraNum; i++) {
        if (para[i].addr == NULL) {
            return NSTACKX_EFAILED;
        }

        if (para[i].addr->sin_family == AF_INET) {
            if (para[i].addrLen != sizeof(struct sockaddr_in)) {
                return NSTACKX_EFAILED;
            }
        } else if (para[i].addr->sin_family  == AF_INET6) {
            if (para[i].addrLen != sizeof(struct sockaddr_in6)) {
                return NSTACKX_EFAILED;
            }
        } else {
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

static int32_t DFileServerMpStart(DFileSession *session, NSTACKX_ServerParaMp para[], uint8_t paraNum)
{
    uint16_t family = 0;
    struct sockaddr_in6 sockAddr;

    for (uint8_t i = 0; i < paraNum; i++) {
        InitSockaddr(para[i].addr, (struct sockaddr_in *)&sockAddr);
        if (family == 0) {
            family = sockAddr.sin6_family;
        } else if (family != sockAddr.sin6_family) {
            DFILE_LOGE(TAG, "Currently, multipath addr family consistency is required");
            return NSTACKX_EFAILED;
        }
        if (DFileRecverInit(session, (struct sockaddr_in *)&sockAddr, i) != NSTACKX_EOK) {
            if (i == 1) {
                CloseSocket(session->socket[0]);
                session->socket[0] = NULL;
            }
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileServerMp(NSTACKX_ServerParaMp para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    DFILE_LOGI(TAG, "Begin to create dfile server ");
    DFileSession *session = NULL;

    if (CheckServerParaMp(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (SocketModuleInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CongModuleInit() != NSTACKX_EOK) {
        goto L_ERR_CONG;
    }

    session = DFileSessionCreate(DFILE_SESSION_TYPE_SERVER, msgReceiver, PATH_MULTIPATH_UDP);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }

    if (DFileServerMpStart(session, para, paraNum) != NSTACKX_EOK) {
        goto L_ERR_RECVER_INIT;
    }

    if (CreateFileManager(session, key, keyLen, NSTACKX_FALSE, CONNECT_TYPE_NONE) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, 1) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }
    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileRecverDestory(session);
L_ERR_RECVER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
L_ERR_CONG:
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile server ");
    return NSTACKX_EFAILED;
}

#else
int32_t NSTACKX_DFileServerMp(NSTACKX_ServerParaMp para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    (void)para;
    (void)paraNum;
    (void)key;
    (void)keyLen;
    (void)msgReceiver;
    DFILE_LOGE(TAG, "multipath not supported");
    return NSTACKX_EFAILED;
}
#endif /* NSTACKX_DFILE_SUPPORT_MP */

#if defined NSTACKX_DFILE_SUPPORT_MP && defined DFILE_ADAPT_MTP

int32_t NSTACKX_DFileServerMpV2(NSTACKX_SessionParaMpV2 para[], uint8_t paraNum,
    const uint8_t *key, uint32_t keyLen, DFileMsgReceiver msgReceiver)
{
    DFILE_LOGI(TAG, "Begin to create dfile serverMpV2 ");
    DFileSession *session = NULL;
    struct sockaddr_in6 sockAddr;
    if (CheckSessionParaMpV2(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (NSTACKX_DFileAddrCov(para[0].addr, para[0].addrLen, &sockAddr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "NSTACKX_DFileAddrCov failed");
        return NSTACKX_EFAILED;
    }
    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    session = DFileSessionCreate(DFILE_SESSION_TYPE_SERVER, msgReceiver, PATH_MULTIPATH_MTP);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }
    session->linkType[0] = para[0].linkType;
    if (DFileRecverInit(session, (struct sockaddr_in *)&sockAddr, 0) != NSTACKX_EOK) {
        goto L_ERR_RECVER_INIT;
    }

    if (CreateFileManager(session, key, keyLen, NSTACKX_FALSE, CONNECT_TYPE_NONE) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, 1) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }
    DFILE_LOGI(TAG, "create dfile serverMpV2 linktype: %u success", session->linkType[0]);
    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileRecverDestory(session);
L_ERR_RECVER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile server ");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileClientMpV2(NSTACKX_SessionParaMpV2 para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    DFILE_LOGI(TAG, "begin to Create Dfile client MpV2");
    struct sockaddr_in6 sockAddr;

    if (CheckSessionParaMpV2(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    InitSockaddr(para[0].addr, (struct sockaddr_in *)&sockAddr);
    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    DFileSession *session = DFileSessionCreate(DFILE_SESSION_TYPE_CLIENT, msgReceiver, PATH_MULTIPATH_MTP);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }
    session->linkType[0] = para[0].linkType;
    ConnectType type = CONNECT_TYPE_NONE;
    if (DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr, &type,
        para[0].localInterfaceName, 0) != NSTACKX_EOK) {
        goto L_ERR_SENDER_INIT;
    }

    if (CreateFileManager(session, key, keyLen, NSTACKX_TRUE, type) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, GetClientSendThreadNum(session, type)) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }
    session->isSupportMtp = CheckIsSupportMtp(session, 0);
    if (!session->isSupportMtp) {
        session->isMultiPathMtp = NSTACKX_FALSE;
        session->isMultiPathMtpV2 = NSTACKX_FALSE;
    }
    session->mtpCapability = GetMtpCapability(session);
    SendSettingToServer(session);
    DFILE_LOGI(TAG, "create dfile clientMpV2 linktype: %u success", session->linkType[0]);
    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileSenderDestory(session);
L_ERR_SENDER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile clientMpV2");
    return NSTACKX_EFAILED;
}
#else
int32_t NSTACKX_DFileServerMpV2(NSTACKX_SessionParaMpV2 para[], uint8_t paraNum,
    const uint8_t *key, uint32_t keyLen, DFileMsgReceiver msgReceiver)
{
    (void)para;
    (void)paraNum;
    (void)key;
    (void)keyLen;
    (void)msgReceiver;
    DFILE_LOGE(TAG, "MULTIPATH_MTP not supported");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileClientMpV2(NSTACKX_SessionParaMpV2 para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    (void)para;
    (void)paraNum;
    (void)key;
    (void)keyLen;
    (void)msgReceiver;
    DFILE_LOGE(TAG, "multipath not supported");
    return NSTACKX_EFAILED;
}
#endif

static int32_t CheckSessionPara(NSTACKX_SessionPara *sessionPara)
{
    if (sessionPara == NULL) {
        return NSTACKX_EFAILED;
    }

    if (sessionPara->addr == NULL) {
        return NSTACKX_EFAILED;
    }

    if (sessionPara->addr->sin_family == AF_INET) {
        if (sessionPara->addrLen != sizeof(struct sockaddr_in)) {
            return NSTACKX_EFAILED;
        }
    } else if (sessionPara->addr->sin_family == AF_INET6) {
        if (sessionPara->addrLen != sizeof(struct sockaddr_in6)) {
            return NSTACKX_EFAILED;
        }
    } else {
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileClientWithTargetDev(NSTACKX_SessionPara *para)
{
    DFILE_LOGI(TAG, "begin to Create Dfile client");
    struct sockaddr_in6 sockAddr;

    if (CheckSessionPara(para) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    InitSockaddr(para->addr, (struct sockaddr_in *)&sockAddr);
    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    DFileSession *session = DFileSessionCreate(DFILE_SESSION_TYPE_CLIENT, para->msgReceiver, DFILE_SINGLE_PATH);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }
    ConnectType type = CONNECT_TYPE_NONE;
    if (DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr, &type,
        para->localInterfaceName, 0) != NSTACKX_EOK) {
        goto L_ERR_SENDER_INIT;
    }

    if (CreateFileManager(session, para->key, para->keyLen, NSTACKX_TRUE, type) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, GetClientSendThreadNum(session, type)) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }
#ifdef DFILE_ADAPT_MTP
    session->isSupportMtp = CheckIsSupportMtp(session, 0);
    session->mtpCapability = GetMtpCapability(session);
#endif  /* DFILE_ADAPT_MTP */
    DFILE_LOGI(TAG, "begin to Create SendSettingToServer");

    SendSettingToServer(session);

    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileSenderDestory(session);
L_ERR_SENDER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile client");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileClientWithTargetDevV2(NSTACKX_SessionPara *para, uint32_t abmSwitchStatus)
{
    DFILE_LOGI(TAG, "begin to Create Dfile client");
    struct sockaddr_in6 sockAddr;

    if (CheckSessionPara(para) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    InitSockaddr(para->addr, (struct sockaddr_in *)&sockAddr);

    if (NSTACKX_DFileInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    DFileSession *session = DFileSessionCreate(DFILE_SESSION_TYPE_CLIENT, para->msgReceiver, DFILE_SINGLE_PATH);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }
    HandleAbmSwitchStatus(session, abmSwitchStatus);

    /* DFX */
    InitDFileDfxData(para->localInterfaceName, session, true);

    ConnectType type = CONNECT_TYPE_NONE;
    if (DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr, &type,
        para->localInterfaceName, 0) != NSTACKX_EOK) {
        goto L_ERR_SENDER_INIT;
    }

    if (CreateFileManager(session, para->key, para->keyLen, NSTACKX_TRUE, type) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (StartSessionRunning(session, GetClientSendThreadNum(session, type)) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }
#ifdef DFILE_ADAPT_MTP
    session->isSupportMtp = CheckIsSupportMtp(session, 0);
    session->mtpCapability = GetMtpCapability(session);
#endif  /* DFILE_ADAPT_MTP */
    SendSettingToServer(session);

    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileSenderDestory(session);
L_ERR_SENDER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGE(TAG, "fail to create dfile client");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DFileClient(struct sockaddr_in *srvAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DFileMsgReceiver msgReceiver)
{
    NSTACKX_SessionPara sessionPara;

    (void)memset_s(&sessionPara, sizeof(sessionPara), 0, sizeof(sessionPara));
    sessionPara.addr = srvAddr;
    sessionPara.addrLen = addrLen;
    sessionPara.key = key;
    sessionPara.keyLen = keyLen;
    sessionPara.msgReceiver = msgReceiver;
    sessionPara.localInterfaceName = NULL;
    return NSTACKX_DFileClientWithTargetDev(&sessionPara);
}

int32_t NSTACKX_DFileClientV2(struct sockaddr_in *srvAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                              DFileMsgReceiver msgReceiver, uint32_t abmSwitchStatus)
{
    NSTACKX_SessionPara sessionPara;

    (void)memset_s(&sessionPara, sizeof(sessionPara), 0, sizeof(sessionPara));
    sessionPara.addr = srvAddr;
    sessionPara.addrLen = addrLen;
    sessionPara.key = key;
    sessionPara.keyLen = keyLen;
    sessionPara.msgReceiver = msgReceiver;
    sessionPara.localInterfaceName = NULL;
    return NSTACKX_DFileClientWithTargetDevV2(&sessionPara, abmSwitchStatus);
}

#ifdef NSTACKX_DFILE_SUPPORT_MP
static int32_t DFileSenderInitWithTargetDevMp(DFileSession *session, NSTACKX_SessionParaMp para[],
    ConnectType *type)
{
    struct sockaddr_in6 sockAddr0;
    struct sockaddr_in6 sockAddr1;

    InitSockaddr(para[0].addr, (struct sockaddr_in *)&sockAddr0);
    InitSockaddr(para[1].addr, (struct sockaddr_in *)&sockAddr1);

    int32_t ret = DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr0, type,
        para[0].localInterfaceName, 0);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    ret = DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr1, type,
        para[1].localInterfaceName, 1);
    if (ret != NSTACKX_EOK) {
        CloseSocket(session->socket[0]);
        session->socket[0] = NULL;
        RemovePeerInfo(session);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CheckSessionParaMp(const NSTACKX_SessionParaMp sessionPara[], uint8_t paraNum)
{
    if (sessionPara == NULL || paraNum != NSTACKX_MULTI_PATH_NUM) {
        return NSTACKX_EFAILED;
    }
    uint32_t wlanCategory = GetWlanCategory();
    bool linkSequence = g_capabilities & NSTACKX_CAPS_LINK_SEQUENCE;
    bool isTcp = (g_capabilities & NSTACKX_CAPS_WLAN_CATEGORY) && (wlanCategory == NSTACKX_WLAN_CAT_TCP);
    if (linkSequence && !isTcp) {
        LOGI(TAG, "mpudp and linkSequence can not coexist");
        return NSTACKX_EFAILED;
    }

    for (uint8_t i = 0; i < paraNum; i++) {
        if (sessionPara[i].addr == NULL ||
            sessionPara[i].addr->sin_family != AF_INET ||
            sessionPara[i].addrLen != sizeof(struct sockaddr_in)) {
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileClientMp(NSTACKX_SessionParaMp para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    if (CheckSessionParaMp(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (SocketModuleInit() != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CongModuleInit() != NSTACKX_EOK) {
        goto L_ERR_CONG;
    }
    DFileSession *session = DFileSessionCreate(DFILE_SESSION_TYPE_CLIENT, msgReceiver, PATH_MULTIPATH_UDP);
    if (session == NULL) {
        goto L_ERR_SESSION;
    }

    // type is overwriten, enlarge list to 1.5x size of P2P
    ConnectType type = CONNECT_TYPE_NONE;
    if (DFileSenderInitWithTargetDevMp(session, para, &type) != NSTACKX_EOK) {
        goto L_ERR_SENDER_INIT;
    }

    /* use lower type for now */
    if (CreateFileManager(session, key, keyLen, NSTACKX_TRUE, type) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    // MP must support GSO
    if (StartSessionRunning(session, 1) != NSTACKX_EOK) {
        goto L_ERR_THREAD;
    }

    SendSettingToServer(session);

    return session->sessionId;
L_ERR_THREAD:
    StopFileManagerThreads(session->fileManager);
    FileManagerDestroy(session->fileManager);
L_ERR_FILE_MANAGER:
    DFileSenderDestory(session);
L_ERR_SENDER_INIT:
    DFileSessionClean(session);
L_ERR_SESSION:
    CongModuleClean();
L_ERR_CONG:
    SocketModuleClean();
    return NSTACKX_EFAILED;
}

#else
int32_t NSTACKX_DFileClientMp(NSTACKX_SessionParaMp para[], uint8_t paraNum, const uint8_t *key, uint32_t keyLen,
    DFileMsgReceiver msgReceiver)
{
    (void)para;
    (void)paraNum;
    (void)key;
    (void)keyLen;
    (void)msgReceiver;
    DFILE_LOGE(TAG, "multipath not supported");
    return NSTACKX_EFAILED;
}
#endif /* NSTACKX_DFILE_SUPPORT_MP */

static inline void ClearPendingFileList(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->pendingFileLists) {
        FileListInfo *fileListInfo = (FileListInfo *)pos;
        ListRemoveNode(&fileListInfo->list);
        DestroyFileListInfo(fileListInfo);
    }
}

#ifdef NSTACKX_SMALL_FILE_SUPPORT
static inline void ClearSmallFileList(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->smallFileLists) {
        FileListInfo *fileListInfo = (FileListInfo *)pos;
        ListRemoveNode(&fileListInfo->list);
        DestroyFileListInfo(fileListInfo);
    }
}
#endif

static inline void ClearTransChain(DFileSession *session)
{
    while (!ListIsEmpty(&session->dFileTransChain)) {
        DFileTrans *trans = (DFileTrans *)ListPopFront(&session->dFileTransChain);
        if (trans == NULL) {
            return;
        }
        DFileTransDestroy(trans, NSTACKX_TRUE);
    }
}

static inline void ClearOutboundQueue(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        LIST_FOR_EACH_SAFE(pos, tmp, &session->outboundQueue[i]) {
            QueueNode *node = (QueueNode *)pos;
            ListRemoveNode(&node->list);
            free(node->frame);
            free(node);
        }
    }
}

static inline void ClearInboundQueue(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->inboundQueue) {
        QueueNode *node = (QueueNode *)pos;
        ListRemoveNode(&node->list);
        free(node->frame);
        free(node);
    }
}

static inline void CloseSessionSocket(DFileSession *session)
{
    CloseSocket(session->socket[0]);
    CloseSocket(session->socket[1]);
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            CloseSocket(session->acceptSocket[i]);
        }
    }
}

static void StopDFileMainLoop(DFileSession *session)
{
    /* Notify main loop thread to terminate */
    if (PostEvent(&session->eventNodeChain, session->epollfd, TerminateMainThreadInner, session) != NSTACKX_EOK) {
        DFileSessionSetTerminateFlag(session);

        /* Notify sender thread to terminate */
        PostOutboundQueueWait(session);

        /* Unblock "select" and notify receiver thread to terminate */
        NotifyPipeEvent(session);
    }
    DFileSessionSetTerminateFlag(session);

    /* Terminate 3 handling threads */
    PthreadJoin(session->tid, NULL);
    session->tid = INVALID_TID;
}

static void *NSTACKX_DFileCloseInner(void *arg)
{
    int32_t sessionId = *(int32_t *)arg;
    free(arg);

    PthreadDetach();

    DFILE_LOGI(TAG, "begin to close session %d", sessionId);
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid session id (%d) for close", sessionId);
        return NULL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NULL;
    }

    DFileSessionNode *sessionNode = PopDFileSessionNodeById((uint16_t)sessionId);
    (void)SessionMtxUnlock();
    if (CheckDFileSessionNodeValid(sessionNode) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return NULL;
    }
#ifdef DFILE_ADAPT_MTP
    if (sessionNode->session->toUseMcast) {
        sleep(WAIT_FOR_MCAST_RECV_S);
    }
#endif

    if (CapsMemLog(sessionNode->session)) {
        FlushMemLog();
    }
    StopDFileMainLoop(sessionNode->session);
#ifdef DFILE_ADAPT_MTP
    StopMtpThreads(sessionNode->session->mtpSession);
#endif
    StopDFileThreads(sessionNode->session);
#ifdef DFILE_ADAPT_MTP
    if (sessionNode->session->mtpSession == NULL) {
        DestroyMtpSocket(sessionNode->session->mtpSocket[0]);
        sessionNode->session->mtpSocket[0] = NULL;
    }
    DestroyMtpSession(sessionNode->session->mtpSession);
#endif  /* DFILE_ADAPT_MTP */
    ClearPendingFileList(sessionNode->session);
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    ClearSmallFileList(sessionNode->session);
#endif
    ClearTransChain(sessionNode->session);
    ClearOutboundQueue(sessionNode->session);
    ClearInboundQueue(sessionNode->session);
    ClearTransStateList(sessionNode->session);
    FileManagerDestroy(sessionNode->session->fileManager);
    CloseSessionSocket(sessionNode->session);

    DFileSessionClean(sessionNode->session);
    free(sessionNode);
    CongModuleClean();
    SocketModuleClean();
    DFILE_LOGI(TAG, "finish to close session %d", sessionId);
    return NULL;
}

void NSTACKX_DFileClose(int32_t sessionId)
{
    int32_t *sid = malloc(sizeof(int32_t));
    if (sid == NULL) {
        DFILE_LOGE(TAG, "Close thread malloc faild");
        return;
    }
    pthread_t closetid;

    *sid = sessionId;
    int ret = PthreadCreate(&closetid, NULL, NSTACKX_DFileCloseInner, (void *)sid);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create close thread failed, ret %d", ret);
        free(sid);
        return;
    }
}

static DFileLogImpl g_userLogImpl;

static void LogWrapper(const char *tag, uint32_t level, const char *format, va_list args)
{
    if (g_userLogImpl) {
        g_userLogImpl(tag, level, format, args);
    }
}

int32_t NSTACKX_DFileRegisterLog(DFileLogImpl logImpl)
{
    if (logImpl == NULL) {
        (void)printf("NULL pointer\n");
        return NSTACKX_EFAILED;
    }
    g_userLogImpl = logImpl;
    SetLogImpl(LogWrapper);
    return NSTACKX_EOK;
}

#ifdef DFILE_ENABLE_HIDUMP
int32_t NSTACKX_DFileDump(uint32_t argc, const char **argv, void *softObj, DFileDumpFunc dump)
{
    int32_t ret;
    ret = DFileDfxDump(argc, argv, softObj, dump);
    return ret;
}
#endif

/* Attention: Don't call SessionMtxLock inside DFileMainLoop thread.
              Otherwise PostEvent and SessionMtxLock will result in deadlock */
int32_t SessionMtxLock(void)
{
    if (PthreadMutexLock(&g_dFileSessionChainMutex) != 0) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t SessionMtxUnlock(void)
{
    if (PthreadMutexUnlock(&g_dFileSessionChainMutex) != 0) {
        DFILE_LOGE(TAG, "unlock g_dFileSessionChainMutex failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}