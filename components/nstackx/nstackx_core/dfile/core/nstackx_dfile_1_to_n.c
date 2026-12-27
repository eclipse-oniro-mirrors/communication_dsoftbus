/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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

#include "nstackx_dfile_1_to_n.h"
#include "nstackx_error.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_private.h"
#include "nstackx_list.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_util.h"
 
#define TAG "nStackxDFile1vN"

#ifdef DFILE_ADAPT_MTP

static bool g_isEnable1vNOptimization = false;
static uint32_t g_maxParallelSendingNum = 0; // config 1vN Specifications is 1v4 or 1-to-8 or other
static uint16_t g_parallelResource = 0;
static pthread_mutex_t g_parallelMutex = PTHREAD_MUTEX_INITIALIZER;

/* if the number of sending session exceeds g_maxParallelSendingNum,
   last session will pending and store sessionId in g_waitingSessionIdList */
static List g_waitingSessionList;
static List g_sendingSessionList;
struct ParallelSession {
    List node;
    uint16_t sessionId;
    bool isNotify;
    bool notParallelCtrl; /* 0: parallele transfer 1: not parallel transfer */
};

#define IS_PARALLEL_SENDING_CONFIG (g_maxParallelSendingNum != 0)

static int32_t Set1vNOptimi(bool val)
{
    if (!IsSessionChainEmpty()) {
        DFILE_LOGE(TAG, "config 1vN optimization failed");
        return NSTACKX_EBUSY;
    }
    g_isEnable1vNOptimization = val;
    DFILE_LOGI(TAG, "config 1vN optimization %hhu success", val);
    return NSTACKX_EOK;
}

static int32_t SetMaxParallelSendingNum(uint32_t val)
{
    if (!IsSessionChainEmpty()) {
        DFILE_LOGE(TAG, "config 1vN max parallel sending number failed");
        return NSTACKX_EBUSY;
    }
    if (g_maxParallelSendingNum == val) {
        return NSTACKX_EOK;
    }

    if (IS_PARALLEL_SENDING_CONFIG) {
        DFILE_LOGE(TAG, "g_maxParallelSendingNum don't support setting twice, now %u, new val %u",
            g_maxParallelSendingNum, val);
        return NSTACKX_EFAILED;
    }

    g_maxParallelSendingNum = val;
    g_parallelResource = val;
    ListInitHead(&g_waitingSessionList);
    ListInitHead(&g_sendingSessionList);
    DFILE_LOGI(TAG, "config 1vN max parallel sending number %u success", val);
    return NSTACKX_EOK;
}

uint32_t GetMaxParallelSendingNum(void)
{
    return g_maxParallelSendingNum;
}

bool Get1vNOptimiState(void)
{
    return g_isEnable1vNOptimization;
}

static struct ParallelSession *FindNodeBySessionId(List *sessionList, uint16_t sessionId)
{
    struct ParallelSession *sessionIdNode = NULL;
    List *pos = NULL;
    struct ParallelSession *node = NULL;
    LIST_FOR_EACH(pos, sessionList) {
        node = (struct ParallelSession *)pos;
        if (node->sessionId == sessionId) {
            sessionIdNode = node;
            break;
        }
    }
    return sessionIdNode;
}

static int InsertWatingList(uint16_t sessionId)
{
    struct ParallelSession *waitingNode = calloc(1U, sizeof(struct ParallelSession));
    if (waitingNode == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NSTACKX_ENOMEM;
    }

    waitingNode->sessionId = sessionId;
    waitingNode->isNotify = false;
    ListInsertTail(&g_waitingSessionList, &waitingNode->node);
    DFILE_LOGI(TAG, "insert sessionId %hu in waiting list success", sessionId);
    return NSTACKX_EOK;
}

static int WaitingListRemoveSession(uint16_t sessionId)
{
    struct ParallelSession *waitingNode = FindNodeBySessionId(&g_waitingSessionList, sessionId);
    if (waitingNode == NULL) {
        return NSTACKX_EFAILED;
    }

    ListRemoveNode(&waitingNode->node);
    free(waitingNode);
    DFILE_LOGI(TAG, "remove sessionId %hu from list success", sessionId);
    return NSTACKX_EOK;
}

static bool TryGetResource(const DFileSession *session)
{
    if (g_parallelResource == 0) {
        DFILE_LOGI(TAG, "session %hu get resource failed, please wait other session close", session->sessionId);
        return false;
    }
    if (!ListIsEmpty(&g_sendingSessionList)) {
        if (session->notParallelCtrl) {
            return false;
        }
        struct ParallelSession *parallelSession = NULL;
        parallelSession = (struct ParallelSession *)ListGetFront(&g_sendingSessionList);
        if (parallelSession->notParallelCtrl) {
            return false;
        }
    }
    struct ParallelSession *sendingNode = calloc(1U, sizeof(struct ParallelSession));
    if (sendingNode == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return false;
    }
    sendingNode->sessionId = session->sessionId;
    sendingNode->notParallelCtrl = session->notParallelCtrl;
    g_parallelResource--;
    ListInsertTail(&g_sendingSessionList, &sendingNode->node);
    DFILE_LOGI(TAG, "sessionId %hu get resource success, now only %hu resource left",
        session->sessionId, g_parallelResource);
    return true;
}

static inline void PostResource(void)
{
    g_parallelResource++;
    DFILE_LOGI(TAG, "now %hu resoure left", g_parallelResource);
}

bool CanParallelTx(DFileSession *session)
{
    if (!IS_PARALLEL_SENDING_CONFIG) {
        return true;
    }

    if (PthreadMutexLock(&g_parallelMutex) != 0) {
        DFILE_LOGE(TAG, "lock g_parallelMutex failed");
        return false;
    }

    if (FindNodeBySessionId(&g_sendingSessionList, session->sessionId) != NULL) {
        /* if session is sending, no mater what transId, keep origin process */
        (void)PthreadMutexUnlock(&g_parallelMutex);
        return true;
    }

    bool ret;

    struct ParallelSession *notifiedSession = FindNodeBySessionId(&g_waitingSessionList, session->sessionId);
    if (ListIsEmpty(&g_waitingSessionList) || (g_parallelResource != 0 && notifiedSession == NULL)) {
        ret = TryGetResource(session);
        if (!ret) {
            (void)InsertWatingList(session->sessionId);
        }
        (void)PthreadMutexUnlock(&g_parallelMutex);
        return ret;
    }

    if (notifiedSession == NULL) {
        (void)InsertWatingList(session->sessionId);
        (void)PthreadMutexUnlock(&g_parallelMutex);
        DFILE_LOGD(TAG, "no resource, sessionId %hu need to wait other close", session->sessionId);
        return false;
    }

    if (!notifiedSession->isNotify) {
        (void)PthreadMutexUnlock(&g_parallelMutex);
        DFILE_LOGD(TAG, "sessionId %hu need to wait notify", session->sessionId);
        return false;
    }
    DFILE_LOGD(TAG, "TryGetResource from waitList %hu", session->sessionId);
    ret = TryGetResource(session);
    if (ret) {
        ListRemoveNode(&notifiedSession->node);
        free(notifiedSession);
    }
    (void)PthreadMutexUnlock(&g_parallelMutex);
    return ret;
}

static void NotifyHandle(void *arg)
{
    DFILE_LOGI(TAG, "notify session %hu to send success", (uint16_t)((uintptr_t)arg));
}

static int32_t SetSessionNotify(DFileSessionNode *sessionNode, struct ParallelSession *toNotifySession)
{
    int32_t ret = PostEvent(&sessionNode->session->eventNodeChain, sessionNode->session->epollfd,
        NotifyHandle, (void *)(uintptr_t)toNotifySession->sessionId);
    toNotifySession->isNotify = true;
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "notify session %hu failed, now rely on himself to wake up", toNotifySession->sessionId);
        return ret;
    }
    DFILE_LOGE(TAG, "notify session %hu success", toNotifySession->sessionId);
    return NSTACKX_EOK;
}

static int8_t CheckAndNotifySession(struct ParallelSession **toNotifySession,
    struct ParallelSession *sessionOfSendList, uint16_t *alreadyFound)
{
    DFileSessionNode *sessionNodeOfWaitList = NULL;
    uint16_t resourceLeft = g_parallelResource;
    List *pos = NULL, *temp = NULL;
    if (resourceLeft == 0) {
        DFILE_LOGI(TAG, "resource left is 0");
        return NSTACKX_FALSE;
    }
    LIST_FOR_EACH_SAFE(pos, temp, &g_waitingSessionList) {
        *toNotifySession = (struct ParallelSession *)pos;
        if ((*toNotifySession)->isNotify) {
            continue;
        }
        sessionNodeOfWaitList = GetDFileSessionNodeById((*toNotifySession)->sessionId);
        if (CheckDFileSessionNodeValid(sessionNodeOfWaitList) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "session %hu invalid", (*toNotifySession)->sessionId);
            ListRemoveNode(&(*toNotifySession)->node);
            free(*toNotifySession);
            continue;
        }
        if (!ListIsEmpty(&g_sendingSessionList)) {
            if (sessionOfSendList->notParallelCtrl) {
                break;
            }
            if (sessionNodeOfWaitList->session->notParallelCtrl) {
                continue;
            }
        }
        if (sessionNodeOfWaitList->session->notParallelCtrl) {
            // if already found session to notify,
            // then skip if current node frome waitlist not supports parallel transfer
            if (*alreadyFound) {
                continue;
            }
            if (SetSessionNotify(sessionNodeOfWaitList, *toNotifySession) != NSTACKX_EOK) {
                return NSTACKX_FALSE;
            }
            (*alreadyFound)++;
            break;
        }
        // if sessionNodeOfWaitList can run in parallel mode
        resourceLeft--;
        if (SetSessionNotify(sessionNodeOfWaitList, *toNotifySession) != NSTACKX_EOK) {
            return NSTACKX_FALSE;
        }
        (*alreadyFound)++;
        if (resourceLeft == 0) {
            break;
        }
    }
    return NSTACKX_TRUE;
}

static void NotifyNextSession(uint16_t sessionId)
{
    struct ParallelSession *toNotifySession = NULL;

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return;
    }
    struct ParallelSession *sessionOfSendList = NULL;
    if (!ListIsEmpty(&g_sendingSessionList)) {
        sessionOfSendList = (struct ParallelSession *)ListGetFront(&g_sendingSessionList);
        DFILE_LOGI(TAG, "sessionOfSendList notParallelCtrl %hhu", sessionOfSendList->notParallelCtrl);
    } else {
        DFILE_LOGI(TAG, "g_sendingSessionList is NULL");
    }
    uint16_t alreadyFound = 0;

    if (CheckAndNotifySession(&toNotifySession, sessionOfSendList, &alreadyFound) != NSTACKX_TRUE) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "notify session %hu failed, now rely on himself to wake up", toNotifySession->sessionId);
        return;
    }

    if (!alreadyFound) {
        (void)SessionMtxUnlock();
        DFILE_LOGI(TAG, "session %hu closed, not valid waiting session to notify", sessionId);
        return;
    }
    (void)SessionMtxUnlock();
    DFILE_LOGI(TAG, "session %hu send over, has notified %hu session%s",
        sessionId, alreadyFound, alreadyFound > 1 ? "s" : "");
}

/* Attention: only call this function inside DFileMainLoop */
void FileTransCloseNotify(uint16_t sessionId)
{
    if (!IS_PARALLEL_SENDING_CONFIG) {
        return;
    }

    if (PthreadMutexLock(&g_parallelMutex) != 0) {
        DFILE_LOGE(TAG, "lock g_parallelMutex failed");
        return;
    }

    if (WaitingListRemoveSession(sessionId) == NSTACKX_EOK) {
        (void)PthreadMutexUnlock(&g_parallelMutex);
        DFILE_LOGI(TAG, "session %hu not get resource, remove from waiting list", sessionId);
        return;
    }

    struct ParallelSession *sendingSession = FindNodeBySessionId(&g_sendingSessionList, sessionId);
    if (sendingSession == NULL) {
        (void)PthreadMutexUnlock(&g_parallelMutex);
        DFILE_LOGI(TAG, "session %hu not send, ignore it", sessionId);
        return;
    }

    PostResource();
    ListRemoveNode(&sendingSession->node);
    free(sendingSession);

    NotifyNextSession(sessionId);
    (void)PthreadMutexUnlock(&g_parallelMutex);
}

static void updateLatestUnmarkBlock(MtpFileCtx *dFileCtx, uint32_t blockIndex)
{
    uint32_t startIndex = dFileCtx->latestUnmarkBlock;
    if (blockIndex !=  startIndex) {
        return;
    }

    int mainIndex = (startIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = startIndex & UINT8_BITWIDTH_MASK;
    for (uint32_t i = startIndex; i < dFileCtx->totalBlock; i++) {
        if (dFileCtx->blockBitmap[mainIndex] & (1 << secIndex)) {
            if (secIndex == UINT8_BITWIDTH_MAX_INDEX) {
                mainIndex++;
                secIndex = 0;
            } else {
                secIndex++;
            }
        } else {
            dFileCtx->latestUnmarkBlock = i;
            return;
        }
    }
    dFileCtx->latestUnmarkBlock = dFileCtx->totalBlock;
    return;
}

void MarkMtpFileBlock(MtpFileCtx *dFileCtx, uint32_t blockIndex)
{
    if (blockIndex > dFileCtx->totalBlock - 1) {
        DFILE_LOGE(TAG, "block index %u is exceed the limitation", blockIndex);
        return;
    }
    int mainIndex = (blockIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = blockIndex & UINT8_BITWIDTH_MASK;
    dFileCtx->blockBitmap[mainIndex] |= (1 << secIndex);

    updateLatestUnmarkBlock(dFileCtx, blockIndex);
}

bool IsMtpFileBlockMarked(MtpFileCtx *dFileCtx, uint32_t blockIndex)
{
    if (blockIndex > dFileCtx->totalBlock - 1) {
        DFILE_LOGE(TAG, "block index %u is exceed the limitation", blockIndex);
        return true;
    }
    int mainIndex = (blockIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = blockIndex & UINT8_BITWIDTH_MASK;
    return (dFileCtx->blockBitmap[mainIndex] & (1 << secIndex)) != 0;
}

static void InitMtpSendFileCtxBlockBitmaps(MtpFileCtx *mtpFileCtx)
{
    // mtpFileCtx->blockBitmap won't be used during unorder trans if ino == 0 or filesize == 0
    if (mtpFileCtx->ino == 0) {
        return;
    }
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        mtpFileCtx->ino = 0;
        return;
    }
    mtpFileCtx->totalBlock = (uint32_t)((mtpFileCtx->fileListEntry.fileSize - 1) / FILE_BLOCK_SIZE + 1);
    mtpFileCtx->blockBitmapSize = ((mtpFileCtx->totalBlock - 1) >> UINT8_BITWIDTH_SHIFT) + 1;
    mtpFileCtx->blockBitmap = calloc(mtpFileCtx->blockBitmapSize, sizeof(char));
    if (mtpFileCtx->blockBitmap == NULL) {
        DFILE_LOGE(TAG, "mtp file bitmap calloc failed, bitmap size=%u", mtpFileCtx->blockBitmapSize);
        mtpFileCtx->ino = 0;
    }
}

void AddFileCtxToUnorderTransInfo(FileUnorderTransInfo *info, MtpFileCtx *fileCtx)
{
    InitMtpSendFileCtxBlockBitmaps(fileCtx);
    if (fileCtx->ino == 0) {
        return;
    }
    if (info->ctxCount >= info->ctxTotal) {
        DFILE_LOGE(TAG, "ctxCount is invalid");
        return;
    }
    info->searchTable[info->ctxCount] = fileCtx;
    info->ctxCount++;
}

int32_t InitFileUnorderTransInfo(FileUnorderTransInfo *info, int ctxTotal)
{
    if (ctxTotal == 0) {
        DFILE_LOGE(TAG, "FileUnorderTransInfo ctxTotal is 0");
        return NSTACKX_EFAILED;
    }
    info->searchTable = (MtpFileCtx **)calloc(ctxTotal, sizeof(MtpFileCtx *));
    if (info->searchTable == NULL) {
        DFILE_LOGE(TAG, "calloc FileUnorderTransInfo searchTable failed");
        return NSTACKX_EFAILED;
    }
    info->ctxTotal = ctxTotal;
    info->ctxCount = 0;
    return NSTACKX_EOK;
}

static int SearchTableCmp(const void *a, const void *b)
{
    const MtpFileCtx *f1 = *(const MtpFileCtx **)a;
    const MtpFileCtx *f2 = *(const MtpFileCtx **)b;
    if (f1->ino > f2->ino) {
        return (int)(f1->ino - f2->ino);
    }
    return 0 - (int)(f2->ino - f1->ino);
}

void SortFileUnorderTransInfo(FileUnorderTransInfo *info)
{
    qsort(info->searchTable,  info->ctxCount, sizeof(void *), SearchTableCmp);
}

MtpFileCtx *GetUnorderTransInfoByIno(FileUnorderTransInfo *info, uint64_t ino)
{
    int left = 0;
    int right = info->ctxCount - 1;

    if (info->cacheCtx != NULL && ino == info->cacheCtx->ino) {
        return info->cacheCtx;
    }

    while (left <= right) {
        int mid = (left + right) >> 1;
        if (info->searchTable[mid]->ino == ino) {
            info->cacheCtx = info->searchTable[mid];
            return info->searchTable[mid];
        }
        if (info->searchTable[mid]->ino < ino) {
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }
    return NULL;
}
#endif /* DFILE_ADAPT_MTP */

int32_t DFileSet1vNOptimi(const void *value, uint32_t valLen)
{
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }

#ifdef DFILE_ADAPT_MTP
    if (valLen < sizeof(uint32_t)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    return Set1vNOptimi(*(uint32_t *)value != 0);
#else
    DFILE_LOGE(TAG, "not support 1vN opt");
    return NSTACKX_NOTSUPPORT;
#endif
}

int32_t DFileGet1vNOptimiState(void *value, uint32_t valLen)
{
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }
#ifdef DFILE_ADAPT_MTP
    if (valLen < sizeof(uint32_t)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    *(uint32_t *)value = (uint32_t)Get1vNOptimiState();
    return NSTACKX_EOK;
#else
    DFILE_LOGE(TAG, "not support 1vN opt");
    return NSTACKX_NOTSUPPORT;
#endif
}

int32_t DFileSetMaxParallelSendingNum(const void *value, uint32_t valLen)
{
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }

#ifdef DFILE_ADAPT_MTP
    if (valLen < sizeof(uint32_t)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    return SetMaxParallelSendingNum(*(uint32_t *)value);
#else
    DFILE_LOGE(TAG, "not support set max parallel sending num");
    return NSTACKX_NOTSUPPORT;
#endif
}

int32_t DFileGetMaxParallelSendingNum(void *value, uint32_t valLen)
{
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }
#ifdef DFILE_ADAPT_MTP
    if (valLen < sizeof(uint32_t)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    *(uint32_t *)value = GetMaxParallelSendingNum();
    return NSTACKX_EOK;
#else
    DFILE_LOGE(TAG, "not support set max parallel sending num");
    return NSTACKX_NOTSUPPORT;
#endif
}
