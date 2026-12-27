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

#include "nstackx_dmsg.h"
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <securec.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/eventfd.h>

#include "nstackx_log.h"
#include "nstackx_list.h"
#include "nstackx_error.h"
#include "nstackx_epoll.h"
#include "nstackx_timer.h"
#include "nstackx_event.h"
#include "nstackx_socket.h"
#include "nstackx_openssl.h"

#define TAG "nStackXDMsg"

#define NSTACKX_DMSG_BUFFER_LEN        40960
#define NSTACKX_DMSG_EPOLL_SIZE        128
#define NSTACKX_DMSG_EPOLL_TIMEOUT     10000
#define NSTACKX_DMSG_PROTOCOL          NSTACKX_PROTOCOL_TCP
#define NSTACKX_DMSG_CLIENT_SOCKET_NUM 1
#define NSTACKX_DMSG_SERVER_SOCKET_NUM 1

#define NSTACKX_DMSG_ID_QUEUE_MAX      1000
#define NSTACKX_DMSG_ID_MIN            1
#define NSTACKX_DMSG_DELAY_DEFAULT     10
#define NSTACKX_DMSG_ACCEPT_CLIENT_MAX 50
#define NSTACKX_DMSG_CONNECT_TIMEOUT   5000
#define NSTACKX_DMSG_CALLBACK_SLEEP    10000
#define NSTACKX_DMSG_CLIENT_MAX_MUL    2
#define MSGID_SIZE sizeof(uint32_t)

#define NATAXKZ_DMSG_GCM_AAD_CHAR      'A'

typedef enum {
    DMSG_SESSION_TYPE_CLIENT = 1,
    DMSG_SESSION_TYPE_SERVER = 2,
    DMSG_SESSION_TYPE_ACCEPTED = 3
} DMsgSessionType;

typedef enum {
    DMSG1_CONNECTION_IDLE = 0,
    DMSG1_CONNECTION_CONNECTING,
    DMSG1_CONNECTION_CONNECTED,
    DMSG1_CONNECTION_CLOSED,
} DMsg1ConnectionState;

typedef enum {
    SEND_FAIL,
    SEND_OK,
    SEND_NOTIFY,
} Dmsg1SendRet;

typedef struct DMsgDataUnit_ {
    List list;
    DMsg1PriorityType priority;
    uint32_t msgId;
    uint16_t maxSent;
    uint16_t hasSent;
    uint32_t intervalMs;
    size_t dataLength;
    uint8_t data[0];
} DMsg1DataUnit;

typedef struct SendListNode_ {
    List list;
    DMsg1DataUnit *dataUnit;
} Dmsg1SendListNode;

typedef struct DisorderQueueNode {
    List list;
    uint32_t id;
} DisorderQueueNode;

typedef struct SchedulerTaskNode {
    List list;
    EpollTask *task;
    DMsg1DataUnit *dataUnit;
    struct timespec ts;
    uint32_t timeout;
    uint8_t index;
} SchedulerTaskNode;

struct DMsg1SessionSt;

typedef struct DMsg1SessionNode {
    List list;
    uint16_t sessionId;
    int16_t ref;
    struct DMsg1SessionSt *session;
} DMsg1SessionNode;

typedef struct {
    uint32_t length;
    uint32_t msgId;
} __attribute__((packed)) DMsg1FrameHeader;

typedef struct {
    uint32_t msgId;
    uint8_t dataBuffer[0];
}  DMsg1EncryptData;

#define NSTACKX_DMSG_HEADER_SIZE sizeof(DMsg1FrameHeader)

typedef struct Dmsg1DataBlockInfo {
    uint32_t mallocLength;
    uint32_t dataLength;
    uint8_t *data;
} Dmsg1DataBlockInfo;

typedef struct DMsg1SessionSt {
    List list;
    pthread_mutex_t lock;
    int32_t epollFd;
    List eventNodeChain;
    uint16_t sessionId;
    DMsgSessionType sessionType;
    uint8_t activeSocket;
    Socket *socket[NSTACKX_DMSG_CLIENT_SOCKET_NUM];
    volatile uint8_t connectState;
    uint8_t connects;
    Timer *connectTimer;
    DMsg1Receiver msgReceiver;
    uint8_t terminateFlag;
    pthread_t tid;
    CryptPara cryptPara;
    /* for sending process */
    uint32_t msgId;
    EpollTask task[NSTACKX_DMSG_CLIENT_SOCKET_NUM];
    EpollTask wakeTask;
    List msgList;
    List schedulerTaskList;
    List sendList[NSTACKX_DMSG_CLIENT_SOCKET_NUM];
    uint8_t buffer[NSTACKX_DMSG_BUFFER_LEN];
    uint32_t bufferOffset[NSTACKX_DMSG_CLIENT_SOCKET_NUM];
    uint8_t respSocketIndex;
    /* for receiving process */
    Dmsg1DataBlockInfo dataBlockInfo[NSTACKX_DMSG_CLIENT_SOCKET_NUM];
    List disorderQueue;
    uint32_t disorderQueueLen;
    uint32_t lastId;
    /* for server */
    List sessionList;
    List recycleList; /* list accept session pending for Main Thread to free */
    uint32_t sessionListLen;
    struct DMsg1SessionSt *parentSession;
    void *node;
} DMsg1Session;

/* this lock will been destroy only when process exit. */
static pthread_mutex_t g_dMsgSessionChainMutex = PTHREAD_MUTEX_INITIALIZER;
static List g_dMsgSessionChain = {&(g_dMsgSessionChain), &(g_dMsgSessionChain)};

static void DMsgAcceptHandle(void *arg);
static void DMsgReadHandle(void *arg);
static void DMsgWriteHandle(void *arg);
static void DMsgErrorHandle(DMsg1Session *session);
static void *DMsgMainLoop(void *arg);
static void DMsgNotifyReceiver(DMsg1Session *session, DMsg1Type type, const DMsg1Data *msgData);
static void CloseCommonResources(DMsg1Session *session);

static Dmsg1SendRet DMsgSendDataBlock(DMsg1Session *session, EpollTask *task);
static int32_t PushDataBlock(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index);
static int32_t PopDataBlock(DMsg1Session *session, uint32_t targetLength, int32_t index);
static uint32_t DataBlockDecompositionCheck(DMsg1Session *session, uint32_t *id, int32_t index);
static void DataBlockDecomposition(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index);
static void CleanBlockInfo(DMsg1Session *session, int32_t index);
static int32_t DMsgClientConnectWaitInner(DMsg1Session *session);
static void NotifySendSuccess(DMsg1Session *session);

static inline void DMsgSessionLock(DMsg1Session *session)
{
    if (session->parentSession != NULL) {
        (void)pthread_mutex_lock(&session->parentSession->lock);
    } else {
        (void)pthread_mutex_lock(&session->lock);
    }
}

static inline void DMsgSessionUnlock(DMsg1Session *session)
{
    if (session->parentSession != NULL) {
        (void)pthread_mutex_unlock(&session->parentSession->lock);
    } else {
        (void)pthread_mutex_unlock(&session->lock);
    }
}

static int8_t MutexLockSessionChain(void)
{
    if (pthread_mutex_lock(&g_dMsgSessionChainMutex) != 0) {
        LOGE(TAG, "lock failed");
        return NSTACKX_EFAILED;
    } else {
        return NSTACKX_EOK;
    }
}

static int8_t MutexUnlockSessionChain(void)
{
    if (pthread_mutex_unlock(&g_dMsgSessionChainMutex) != 0) {
        LOGE(TAG, "unlock failed");
        return NSTACKX_EFAILED;
    } else {
        return NSTACKX_EOK;
    }
}

static uint16_t DMsgSessionSelectId(uint8_t *allSessionId, uint16_t allSessionIdLen)
{
    static uint16_t lastSessionID = 0;

    for (uint16_t i = lastSessionID; i < allSessionIdLen; i++) {
        if (allSessionId[i] == 0) {
            lastSessionID = i + 1;
            return lastSessionID;
        }
    }

    for (uint16_t i = 0; i < lastSessionID; i++) {
        if (allSessionId[i] == 0) {
            lastSessionID = i + 1;
            return lastSessionID;
        }
    }
    /* return invalid id(0) */
    return 0;
}

static int32_t GetDMsgSessionId(uint16_t *sessionId)
{
    DMsg1SessionNode *node = NULL;
    List *pos = NULL;
    List *tmp = NULL;
    List *next = NULL;
    static uint8_t initSessionChain = 0;
    uint8_t *allSessionId = NULL;
    DMsg1Session *client = NULL;

    allSessionId = calloc(UINT16_MAX, sizeof(uint8_t));
    if (allSessionId == NULL) {
        LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }
    if (initSessionChain == 0) {
        ListInitHead(&g_dMsgSessionChain);
        initSessionChain = 1;
    }

    LIST_FOR_EACH_SAFE(pos, next, &g_dMsgSessionChain) {
        node = (DMsg1SessionNode *)pos;
        if (node->ref <= 0) {
            LOGE(TAG, "node->ref %d error\n", node->ref);
            continue;
        }
        DMsg1Session *session = node->session;
        allSessionId[session->sessionId - 1] = 1;
        if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
            LIST_FOR_EACH(tmp, &session->sessionList) {
                client = (DMsg1Session *)tmp;
                allSessionId[client->sessionId - 1] = 1;
            }
            LIST_FOR_EACH(tmp, &session->recycleList) {
                client = (DMsg1Session *)tmp;
                allSessionId[client->sessionId - 1] = 1;
            }
        } else if (session->sessionType == DMSG_SESSION_TYPE_ACCEPTED && session->parentSession) {
            allSessionId[session->parentSession->sessionId - 1] = 1;
        }
    }

    *sessionId = DMsgSessionSelectId(allSessionId, UINT16_MAX);
    free(allSessionId);
    if (*sessionId == 0) {
        LOGE(TAG, "no available id");
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "create session id %u", *sessionId);
    return NSTACKX_EOK;
}

static DMsg1SessionNode *GetDMsgSessionNodeById(uint16_t sessionId)
{
    List *pos = NULL;
    List *tmp = NULL;
    DMsg1SessionNode *node = NULL;
    uint8_t isFound = NSTACKX_FALSE;

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return NULL;
    }
    if (ListIsEmpty(&g_dMsgSessionChain)) {
        goto L_OUT;
    }
    LOGI(TAG, "sessionID %d get Session", sessionId);
    int cnt = 0;
    LIST_FOR_EACH_SAFE(pos, tmp, &g_dMsgSessionChain) {
        node = (DMsg1SessionNode *)pos;
        if ((node->sessionId == sessionId) && (node->ref > 0)) {
            isFound = NSTACKX_TRUE;
            node->ref++;
            break;
        }
        ++cnt;
        if (cnt > NSTACKX_DMSG_ACCEPT_CLIENT_MAX * NSTACKX_DMSG_CLIENT_MAX_MUL) {
            LOGW(TAG, "list err cnt:%d nodeid:%d", cnt, node->sessionId);
            break;
        }
    }

L_OUT:
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        return NULL;
    }

    if (isFound) {
        return node;
    }
    return NULL;
}

static int32_t AddDMsgSessionNode(DMsg1Session *session)
{
    DMsg1SessionNode *node = calloc(1, sizeof(DMsg1SessionNode));
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    node->session = session;
    node->sessionId = session->sessionId;
    ListInsertTail(&g_dMsgSessionChain, &node->list);
    session->node = node;
    return NSTACKX_EOK;
}

static void FreeDMsgSessionNodeById(uint16_t sessionId)
{
    List *pos = NULL;
    List *tmp = NULL;
    DMsg1SessionNode *node = NULL;

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return;
    }
    if (ListIsEmpty(&g_dMsgSessionChain)) {
        goto L_OUT;
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &g_dMsgSessionChain) {
        node = (DMsg1SessionNode *)pos;
        if (node->sessionId == sessionId) {
            ListRemoveNode(&node->list);
            ListInitHead(&node->list);
            free(node);
            node = NULL;
            break;
        }
    }
L_OUT:
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        LOGE(TAG, "MutexUnlockSessionChain fail");
    }

    return;
}

static DMsg1SessionNode *PopDMsgSessionNodeById(uint16_t sessionId)
{
    List *pos = NULL;
    List *tmp = NULL;
    DMsg1SessionNode *node = NULL;
    uint8_t isFound = NSTACKX_FALSE;

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return NULL;
    }
    if (ListIsEmpty(&g_dMsgSessionChain)) {
        goto L_OUT;
    }
    LOGI(TAG, "sessionID %d get Session", sessionId);
    LIST_FOR_EACH_SAFE(pos, tmp, &g_dMsgSessionChain) {
        node = (DMsg1SessionNode *)pos;
        if ((node->sessionId == sessionId) && (node->ref > 0)) {
            isFound = NSTACKX_TRUE;
            node->ref++;
            ListRemoveNode(&node->list);
            ListInitHead(&node->list);
            break;
        }
    }
L_OUT:
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        LOGE(TAG, "MutexUnlockSessionChain fail");
    }

    if (isFound) {
        LOGI(TAG, "pop sid %u", sessionId);
        return node;
    }

    return NULL;
}

static void PutDMsg1SessionNode(DMsg1SessionNode *node)
{
    DMsg1Session *sessionDestroy = NULL;
    if (node == NULL) {
        LOGI(TAG, "node NULL");
        return;
    }

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        LOGI(TAG, "MutexLockSessionChain failed");
        return;
    }

    if (node->ref <= 0) {
        LOGI(TAG, "ref %d error", node->ref);
        goto LOUT;
    }

    node->ref--;
    if (node->ref == 0) {
        sessionDestroy = node->session;
        ListRemoveNode(&node->list);
        ListInitHead(&node->list);
        free(node);
        node = NULL;
    }

LOUT:
    if (sessionDestroy != NULL) {
        LOGI(TAG, "sid %u close finish", sessionDestroy->sessionId);
        (void)memset_s(sessionDestroy, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
        free(sessionDestroy);
    }
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        LOGI(TAG, "MutexUnlockSessionChain failed");
        return;
    }
}

static void DecDMsg1SessionNode(DMsg1SessionNode *node)
{
    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return;
    }
    node->ref--;
    if (node->ref <= 0) {
        LOGE(TAG, "ref %d", node->ref);
    }
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        return;
    }
}

static void IncDMsg1SessionNode(DMsg1SessionNode *node)
{
    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return;
    }
    node->ref++;
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        return;
    }
}

static int32_t GetSocketIndex(const DMsg1Session *session, EpollTask *task)
{
    if (session->activeSocket > NSTACKX_DMSG_CLIENT_SOCKET_NUM) {
        LOGD(TAG, "unexpected internal error has occurred, activeSocket = %u", session->activeSocket);
        return NSTACKX_EFAILED;
    }

    for (int32_t i = 0; i < session->activeSocket; i++) {
        if (session->task[i].taskfd == task->taskfd) {
            return i;
        }
    }
    return NSTACKX_EFAILED;
}

static void AddToSessionList(DMsg1Session *clientSession)
{
    List *pos = NULL;
    DMsg1Session *session = NULL;
    DMsg1Session *parentSession = clientSession->parentSession;

    LIST_FOR_EACH(pos, &(parentSession->sessionList)) {
        session = (DMsg1Session *)pos;
        if (session->sessionId == clientSession->sessionId) {
            LOGI(TAG, "session already in list");
            return;
        }
    }
    ListInsertTail(&(parentSession->sessionList), &(clientSession->list));
    IncDMsg1SessionNode((DMsg1SessionNode *)parentSession->node);
}

static void DetachFromSessionList(DMsg1Session *clientSession)
{
    DMsg1Session *parentSession = clientSession->parentSession;

    LOGI(TAG, "[CLOSE SESSION]listLen = %u, sessionId = %u, epollfd = %d", parentSession->sessionListLen,
        clientSession->sessionId, clientSession->epollFd);
    clientSession->connectState = DMSG1_CONNECTION_CLOSED;
    CloseCommonResources(clientSession);
    ListRemoveNode(&clientSession->list);
    parentSession->sessionListLen--;
    ListInsertTail(&parentSession->recycleList, &clientSession->list);
    DMsg1SessionNode *parentNode = parentSession->node;
    PutDMsg1SessionNode(parentNode);
}

static void DestroyRecycleList(DMsg1Session *serverSession)
{
    List *pos = NULL;
    List *tmp = NULL;
    DMsg1Session *session = NULL;

    LIST_FOR_EACH_SAFE(pos, tmp, &(serverSession->recycleList)) {
        session = (DMsg1Session *)pos;
        ListRemoveNode(pos);
        PutDMsg1SessionNode((DMsg1SessionNode *)session->node);
    }
}

static void DestroySessionList(DMsg1Session *serverSession)
{
    List *pos = NULL;
    List *tmp = NULL;
    DMsg1Session *session = NULL;
    DMsg1Data msgData;
    DMsg1SessionNode *serverNode = (DMsg1SessionNode *)serverSession->node;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));

    LIST_FOR_EACH_SAFE(pos, tmp, &(serverSession->sessionList)) {
        session = (DMsg1Session *)pos;
        DMsg1SessionNode *sessionNode = (DMsg1SessionNode *)session->node;
        if (MutexLockSessionChain() != NSTACKX_EOK) {
            return;
        }
        if (ListIsEmpty(&sessionNode->list)) {
            /* it is being close in another thread */
            if (MutexUnlockSessionChain() != NSTACKX_EOK) {
                return;
            }
            continue;
        }
        ListRemoveNode(&sessionNode->list);
        ListInitHead(&sessionNode->list);
        if (MutexUnlockSessionChain() != NSTACKX_EOK) {
            return;
        }
        CloseCommonResources(session);
        ListRemoveNode(&session->list);
        serverSession->sessionListLen--;
        msgData.errorCode = NSTACKX_EFAILED;
        DMsgNotifyReceiver(session, DMSG1_ON_CLOSE, &msgData);
        LOGI(TAG, "[REMOVE SESSION NODE], sid %u, listLen = %u, eppolfd = %d",
            session->sessionId, serverSession->sessionListLen, session->epollFd);
        PutDMsg1SessionNode(sessionNode);
        PutDMsg1SessionNode(serverNode);
    }
}

static DMsg1DataUnit *CreateDMsgDataUnit(DMsg1Session *session, const uint8_t *userData, size_t dataLength,
    DMsg1PriorityType priority)
{
    DMsg1DataUnit *dataUnit = NULL;
    DMsg1FrameHeader frameHeader;
    uint8_t *flushData = (uint8_t *)userData;
    uint32_t flushDataLen = (uint32_t)dataLength;

    /* prepare payload firstly, then, prepare header */
    if (session->cryptPara.keylen > 0) {
        flushDataLen += (uint32_t)MSGID_SIZE;
        DMsg1EncryptData *encryptData = (DMsg1EncryptData *)calloc(1, sizeof(DMsg1EncryptData) + dataLength);
        if (encryptData == NULL) {
            LOGE(TAG, "calloc fail");
            return NULL;
        }
        encryptData->msgId = htonl(session->msgId);
        if (memcpy_s(encryptData->dataBuffer, dataLength, userData, dataLength) != EOK) {
            LOGE(TAG, "memcpy_s fail");
            free(encryptData);
            return NULL;
        }
        dataUnit = calloc(1, offsetof(DMsg1DataUnit, data) + flushDataLen + NSTACKX_DMSG_HEADER_SIZE + GCM_ADDED_LEN);
        if (dataUnit == NULL) {
            LOGE(TAG, "Alloc fail");
            free(encryptData);
            return NULL;
        }
        uint8_t *out = dataUnit->data + NSTACKX_DMSG_HEADER_SIZE;

        flushDataLen = AesGcmEncrypt((uint8_t *)encryptData, flushDataLen,
            &session->cryptPara, out, flushDataLen + GCM_ADDED_LEN);
        if (flushDataLen == 0) {
            LOGE(TAG, "encrypt fail");
            free(encryptData);
            goto L_SEND_ERR;
        }
        free(encryptData);
    } else {
        dataUnit = calloc(1, offsetof(DMsg1DataUnit, data) + flushDataLen + NSTACKX_DMSG_HEADER_SIZE);
        if (dataUnit == NULL) {
            LOGE(TAG, "Alloc fail");
            return NULL;
        }
        if (memcpy_s(dataUnit->data + NSTACKX_DMSG_HEADER_SIZE, flushDataLen, flushData, flushDataLen) != EOK) {
            LOGE(TAG, "memcpy payload fail");
            goto L_SEND_ERR;
        }
    }

    frameHeader.msgId = htonl(session->msgId);
    frameHeader.length = htonl(flushDataLen);
    if (memcpy_s(dataUnit->data, NSTACKX_DMSG_HEADER_SIZE, (char *)&frameHeader, sizeof(DMsg1FrameHeader)) != EOK) {
        LOGE(TAG, "memcpy header fail");
        goto L_SEND_ERR;
    }
    dataUnit->dataLength = flushDataLen + NSTACKX_DMSG_HEADER_SIZE;
    dataUnit->priority = priority;
    dataUnit->msgId = session->msgId;
    LOGI(TAG, "create data unit, length = %u, msgId = %u %s encrypt", dataUnit->dataLength, session->msgId,
         (session->cryptPara.keylen > 0) ? "with" : "without");
    session->msgId++;
    return dataUnit;
L_SEND_ERR:
    free(dataUnit);
    return NULL;
}

static void DMsgNotifyReceiver(DMsg1Session *session, DMsg1Type type, const DMsg1Data *msgData)
{
    LOGD(TAG, "DMsg post event type = %d id= %d", type, session->sessionId);
    if (session->msgReceiver != NULL) {
        DMsgSessionUnlock(session);
        session->msgReceiver(session->sessionId, type, msgData);
        DMsgSessionLock(session);
    }
    LOGI(TAG, "DMsg post event type = %d, over", type);
}

static uint32_t DataBlockDecompositionCheck(DMsg1Session *session, uint32_t *id, int32_t index)
{
    uint32_t targetLength;
    DMsg1FrameHeader *frameHeader = NULL;

    if (session->dataBlockInfo[index].dataLength < NSTACKX_DMSG_HEADER_SIZE) {
        return NSTACKX_FALSE;
    }

    frameHeader = (DMsg1FrameHeader *)(session->dataBlockInfo[index].data);
    targetLength = ntohl(frameHeader->length);
    if (targetLength == 0 || targetLength > (NSTACKX_DMSG1_MAX_LEN + GCM_ADDED_LEN)) {
        LOGE(TAG, "invalid frame header, %u", targetLength);
        CleanBlockInfo(session, index);
        return NSTACKX_FALSE;
    }
    *id = ntohl(frameHeader->msgId);
    if (*id == 0 || *id == UINT32_MAX) {
        LOGE(TAG, "invalid msgId: %u", *id);
        return NSTACKX_FALSE;
    }
    if (*id == 1) {
        if (session->lastId != UINT32_MAX - 1 && session->lastId != 0) {
            LOGE(TAG, "invalid msgId: %u, lastId: %u", *id, session->lastId);
            return NSTACKX_FALSE;
        }
    } else if (*id != session->lastId + 1) {
        LOGE(TAG, "invalid msgId: %u, lastId: %u", *id, session->lastId);
        return NSTACKX_FALSE;
    }
    if (targetLength > session->dataBlockInfo[index].dataLength - NSTACKX_DMSG_HEADER_SIZE) {
        LOGE(TAG, "invalid msgId: %u, lastId: %u", *id, session->lastId);
        return NSTACKX_FALSE;
    }

    return targetLength;
}

static void CleanBlockInfo(DMsg1Session *session, int32_t index)
{
    free(session->dataBlockInfo[index].data);
    session->dataBlockInfo[index].data = NULL;
    session->dataBlockInfo[index].dataLength = 0;
    session->dataBlockInfo[index].mallocLength = 0;
}

static int32_t PushBlockOnInitialState(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index,
                                       uint32_t needMallocLen)
{
    uint8_t *buffer = NULL;

    if (needMallocLen == 0 ||
        needMallocLen > NSTACKX_DMSG_HEADER_SIZE + NSTACKX_DMSG1_MAX_LEN + NSTACKX_DMSG_BUFFER_LEN + GCM_ADDED_LEN) {
        LOGE(TAG, "invalid malloc len");
        return NSTACKX_EINVAL;
    }

    buffer = (uint8_t *)malloc(needMallocLen);
    if (buffer == NULL) {
        LOGE(TAG, "calloc fail");
        return NSTACKX_ENOMEM;
    }
    (void)memset_s(buffer, needMallocLen, 0, needMallocLen);
    if (memcpy_s(buffer, needMallocLen, data, dataLength) != EOK) {
        LOGE(TAG, "memcpy fail");
        free(buffer);
        return NSTACKX_EFAILED;
    }
    session->dataBlockInfo[index].data = buffer;
    session->dataBlockInfo[index].dataLength = (uint32_t)dataLength;
    session->dataBlockInfo[index].mallocLength = needMallocLen;
    return NSTACKX_EOK;
}

static int32_t PushBlockOnPendingState(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index,
                                       uint32_t needMallocLen)
{
    uint8_t *buffer = NULL;
    uint32_t remainDataLength;

    if (needMallocLen == 0 ||
        needMallocLen > NSTACKX_DMSG_HEADER_SIZE + NSTACKX_DMSG1_MAX_LEN + NSTACKX_DMSG_BUFFER_LEN + GCM_ADDED_LEN) {
        LOGE(TAG, "invalid malloc len");
        return NSTACKX_EINVAL;
    }

    buffer = (uint8_t *)malloc(needMallocLen);
    if (buffer == NULL) {
        LOGE(TAG, "calloc fail");
        return NSTACKX_ENOMEM;
    }
    (void)memset_s(buffer, needMallocLen, 0, needMallocLen);
    remainDataLength = session->dataBlockInfo[index].dataLength;
    if (needMallocLen <= remainDataLength) {
        LOGE(TAG, "check memcpy_s destMax fail");
        free(buffer);
        return NSTACKX_EFAILED;
    }
    if (memcpy_s(buffer, needMallocLen, session->dataBlockInfo[index].data, remainDataLength) != EOK ||
        memcpy_s(buffer + remainDataLength, needMallocLen - remainDataLength, data, dataLength) != EOK) {
        LOGE(TAG, "memcpy fail");
        free(buffer);
        return NSTACKX_EFAILED;
    }

    free(session->dataBlockInfo[index].data);
    session->dataBlockInfo[index].data = buffer;
    session->dataBlockInfo[index].dataLength += (uint32_t)dataLength;
    session->dataBlockInfo[index].mallocLength = needMallocLen;
    return NSTACKX_EOK;
}

static int32_t AppendToBlockTail(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index)
{
    if (session->dataBlockInfo[index].mallocLength <= session->dataBlockInfo[index].dataLength) {
        LOGE(TAG, "check memcpy_s destMax fail");
        return NSTACKX_EFAILED;
    }
    if (memcpy_s(session->dataBlockInfo[index].data + session->dataBlockInfo[index].dataLength,
        session->dataBlockInfo[index].mallocLength - session->dataBlockInfo[index].dataLength,
        data, dataLength) != EOK) {
        LOGE(TAG, "memcpy fail, remain dataLength = %u, mallocLength = %u, dataLength = %u",
             session->dataBlockInfo[index].dataLength, session->dataBlockInfo[index].mallocLength, dataLength);
        return NSTACKX_EFAILED;
    }
    session->dataBlockInfo[index].dataLength += (uint32_t)dataLength;
    return NSTACKX_EOK;
}

static int32_t PushDataBlock(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index)
{
    DMsg1FrameHeader *frameHeader = NULL;
    uint32_t targetLength, needMallocLen;

    /* initial state */
    if (session->dataBlockInfo[index].data == NULL) {
        if (dataLength < NSTACKX_DMSG_HEADER_SIZE) {
            needMallocLen = (uint32_t)dataLength + NSTACKX_DMSG_BUFFER_LEN;
        } else {
            frameHeader = (DMsg1FrameHeader *)data;
            targetLength = ntohl(frameHeader->length);
            if (targetLength == 0 || targetLength > (NSTACKX_DMSG1_MAX_LEN + GCM_ADDED_LEN)) {
                LOGE(TAG, "invalid frame header len %u", targetLength);
                return NSTACKX_EFAILED;
            }
            needMallocLen = targetLength + NSTACKX_DMSG_BUFFER_LEN + NSTACKX_DMSG_HEADER_SIZE;
        }
        return PushBlockOnInitialState(session, data, dataLength, index, needMallocLen);
    }

    /* pending state */
    if (session->dataBlockInfo[index].dataLength >= NSTACKX_DMSG_HEADER_SIZE) {
        frameHeader = (DMsg1FrameHeader *)session->dataBlockInfo[index].data;
        targetLength = ntohl(frameHeader->length);
        if (targetLength == 0 || targetLength > (NSTACKX_DMSG1_MAX_LEN + GCM_ADDED_LEN)) {
            LOGE(TAG, "invalid frame header len %u", targetLength);
            return NSTACKX_EFAILED;
        }
        needMallocLen = targetLength + NSTACKX_DMSG_BUFFER_LEN + NSTACKX_DMSG_HEADER_SIZE;
        if (needMallocLen == session->dataBlockInfo[index].mallocLength) {
            return AppendToBlockTail(session, data, dataLength, index);
        }
    } else {
        if (session->dataBlockInfo[index].dataLength + dataLength >= NSTACKX_DMSG_HEADER_SIZE) {
            if (memcpy_s(session->dataBlockInfo[index].data + session->dataBlockInfo[index].dataLength,
                         session->dataBlockInfo[index].mallocLength - session->dataBlockInfo[index].dataLength,
                         data, dataLength) != EOK) {
                LOGE(TAG, "memcpy fail");
                return NSTACKX_EFAILED;
            }
            frameHeader = (DMsg1FrameHeader *)session->dataBlockInfo[index].data;
            targetLength = ntohl(frameHeader->length);
            if (targetLength == 0 || targetLength > (NSTACKX_DMSG1_MAX_LEN + GCM_ADDED_LEN)) {
                LOGE(TAG, "invalid frame header, %u", targetLength);
                return NSTACKX_EFAILED;
            }
            needMallocLen = targetLength + NSTACKX_DMSG_BUFFER_LEN + NSTACKX_DMSG_HEADER_SIZE;
        } else {
            needMallocLen = session->dataBlockInfo[index].dataLength + (uint32_t)dataLength + NSTACKX_DMSG_BUFFER_LEN;
        }
    }
    return PushBlockOnPendingState(session, data, dataLength, index, needMallocLen);
}

static int32_t PopDataBlock(DMsg1Session *session, uint32_t targetLength, int32_t index)
{
    uint32_t tailLength;

    if (targetLength ==
        session->dataBlockInfo[index].dataLength - NSTACKX_DMSG_HEADER_SIZE) {
        free(session->dataBlockInfo[index].data);
        session->dataBlockInfo[index].data = NULL;
        session->dataBlockInfo[index].dataLength = 0;
        return NSTACKX_EOK;
    }

    tailLength = (session->dataBlockInfo[index].dataLength - NSTACKX_DMSG_HEADER_SIZE) -
        targetLength;
    if (memmove_s(session->dataBlockInfo[index].data, tailLength,
        session->dataBlockInfo[index].data + NSTACKX_DMSG_HEADER_SIZE +
        targetLength, tailLength) != EOK) {
        LOGE(TAG, "memmove fail");
        return NSTACKX_EFAILED;
    }
    session->dataBlockInfo[index].dataLength -= (targetLength + NSTACKX_DMSG_HEADER_SIZE);
    return NSTACKX_EOK;
}

static int32_t PushDisorderQueue(DMsg1Session *session, uint32_t start, uint32_t end)
{
    uint32_t i;
    DisorderQueueNode *node = NULL;

    for (i = 1; i < (end - start); i++) {
        if (session->disorderQueueLen >= NSTACKX_DMSG_ID_QUEUE_MAX) {
            node = (DisorderQueueNode *)ListPopFront(&(session->disorderQueue));
            session->disorderQueueLen--;
            free(node);
        }

        node = calloc(1, sizeof(DisorderQueueNode));
        if (node == NULL) {
            LOGE(TAG, "malloc fail");
            return NSTACKX_ENOMEM;
        }
        node->id = (start + i);
        ListInsertTail(&(session->disorderQueue), &(node->list));
        session->disorderQueueLen++;
    }
    return NSTACKX_EOK;
}

static void DetachFromDisorderQueue(DMsg1Session *session, uint32_t msgId)
{
    List *pos = NULL;
    List *tmp = NULL;
    DisorderQueueNode *node = NULL;

    /* check in disorder queue */
    LIST_FOR_EACH_SAFE(pos, tmp, &(session->disorderQueue)) {
        node = (DisorderQueueNode *)pos;
        if (node->id == msgId) {
            ListRemoveNode(&node->list);
            free(node);
            session->disorderQueueLen--;
            return;
        }
    }
}

static uint32_t NeedNotifyReceiver(DMsg1Session *session, uint32_t msgId)
{
    List *pos = NULL;
    List *tmp = NULL;
    DisorderQueueNode *node = NULL;

    if (msgId == session->lastId || msgId == 0 || msgId == UINT32_MAX) {
        return NSTACKX_FALSE;
    }

    /* msg id increase, add queue */
    if (msgId > session->lastId) {
        if ((msgId - session->lastId - 1) > NSTACKX_DMSG_ID_QUEUE_MAX) {
            LOGE(TAG, "disorder heavily, maybe attack, msgId %u", msgId);
            return NSTACKX_FALSE;
        }
        if (PushDisorderQueue(session, session->lastId, msgId) != NSTACKX_EOK) {
            LOGE(TAG, "push disorder queue fail");
        }
        session->lastId = msgId;
        return NSTACKX_TRUE;
    }
    /* msg id increase and wraparound, add queue */
    if (msgId < session->lastId && (session->lastId - msgId) > INT32_MAX) {
        if (((UINT32_MAX - session->lastId - 1) + (msgId - 1)) > NSTACKX_DMSG_ID_QUEUE_MAX) {
            LOGE(TAG, "disorder heavily, maybe attack, msgId %u", msgId);
            return NSTACKX_FALSE;
        }
        if (PushDisorderQueue(session, session->lastId, UINT32_MAX) != NSTACKX_EOK ||
            PushDisorderQueue(session, 0, msgId) != NSTACKX_EOK) {
            LOGE(TAG, "push disorder queue fail");
        }
        session->lastId = msgId;
        return NSTACKX_TRUE;
    }
    /* check in disorder queue */
    LIST_FOR_EACH_SAFE(pos, tmp, &(session->disorderQueue)) {
        node = (DisorderQueueNode *)pos;
        if (node->id == msgId) {
            return NSTACKX_TRUE;
        }
    }
    return NSTACKX_FALSE;
}

static int32_t ProcessingReceivedData(DMsg1Session *session, uint32_t msgId, int32_t index, uint32_t targetLength)
{
    uint8_t *buffer = NULL;
    DMsg1Data msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));

    if (session->cryptPara.keylen > 0) {
        buffer = (uint8_t *)calloc(1, targetLength);
        if (buffer == NULL) {
            LOGE(TAG, "calloc fail");
            return NSTACKX_EFAILED;
        }

        uint32_t outLen = AesGcmDecrypt(session->dataBlockInfo[index].data + NSTACKX_DMSG_HEADER_SIZE,
            targetLength, &session->cryptPara, buffer, targetLength);
        if (outLen) {
            DMsg1EncryptData *encryptData = (DMsg1EncryptData *)buffer;
            DMsg1FrameHeader *frameHeader = (DMsg1FrameHeader *)(session->dataBlockInfo[index].data);
            if (ntohl(frameHeader->msgId) != ntohl(encryptData->msgId)) {
                LOGE(TAG, "decrypt fail, frameHeader->msgId = %u, encryptData->msgId = %u",
                    frameHeader->msgId, encryptData->msgId);
                free(buffer);
                msgData.errorCode = NSTACKX_EFAILED;
                DMsgNotifyReceiver(session, DMSG1_ON_FATAL_ERROR, &msgData);
                return NSTACKX_EFAILED;
            }
            msgData.msg.msgLength = outLen - MSGID_SIZE;
            msgData.msg.msg = (uint8_t *)encryptData->dataBuffer;
        } else {
            LOGE(TAG, "decrypt fail, discard, outLen = %u, targetLength = %u", outLen, targetLength);
            free(buffer);
            msgData.errorCode = NSTACKX_EFAILED;
            DMsgNotifyReceiver(session, DMSG1_ON_FATAL_ERROR, &msgData);
            return NSTACKX_EFAILED;
        }
    } else {
        msgData.msg.msgLength = targetLength;
        msgData.msg.msg = session->dataBlockInfo[index].data + NSTACKX_DMSG_HEADER_SIZE;
    }
    DetachFromDisorderQueue(session, msgId);
    LOGI(TAG, "Notify receiver, targetLength = %u index = %d id = %u %s decrypt", msgData.msg.msgLength, index, msgId,
        (session->cryptPara.keylen > 0) ? "with" : "without");
    DMsgNotifyReceiver(session, DMSG1_ON_MESSAGE_RECEIVED, &msgData);
    free(buffer);
    return NSTACKX_EOK;
}

/* Caller should make sure that "index" less than NSTACKX_DMSG_CLIENT_SOCKET_NUM */
static void DataBlockDecomposition(DMsg1Session *session, const uint8_t *data, size_t dataLength, int32_t index)
{
    uint32_t targetLength;
    uint32_t msgId = 0;

    if (PushDataBlock(session, data, dataLength, index) != NSTACKX_EOK) {
        LOGE(TAG, "push block fail");
        CleanBlockInfo(session, index);
        return;
    }
    targetLength = DataBlockDecompositionCheck(session, &msgId, index);

    while (targetLength) {
        if (NeedNotifyReceiver(session, msgId)) {
            session->respSocketIndex = (uint8_t)index;
            int32_t ret = ProcessingReceivedData(session, msgId, index, targetLength);
            if (ret == NSTACKX_EFAILED || session->connectState != DMSG1_CONNECTION_CONNECTED) {
                break;
            }
        }

        if (PopDataBlock(session, targetLength, index) != NSTACKX_EOK) {
            LOGE(TAG, "pop block fail");
            return;
        }
        targetLength = DataBlockDecompositionCheck(session, &msgId, index);
    }
}

static int32_t SetCryptPara(DMsg1Session *sess, const uint8_t *key, uint32_t keyLen)
{
    uint32_t aadLen;

    if (key == NULL) {
        return NSTACKX_EOK;
    }
    if (keyLen != AES_128_KEY_LENGTH) {
        return NSTACKX_EFAILED;
    }

    if (memcpy_s(sess->cryptPara.key, sizeof(sess->cryptPara.key), key, keyLen) != EOK) {
        return NSTACKX_EFAILED;
    }
    sess->cryptPara.keylen = keyLen;
    aadLen = sizeof(sess->cryptPara.aad);
    (void)memset_s(sess->cryptPara.aad, aadLen, NATAXKZ_DMSG_GCM_AAD_CHAR, aadLen);
    sess->cryptPara.aadLen = aadLen;
    sess->cryptPara.ctx = CreateCryptCtx();
    if (sess->cryptPara.ctx == NULL) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void AddLockAttr(DMsg1Session *session)
{
    pthread_mutexattr_t attr;
    (void)pthread_mutexattr_init(&attr);
    (void)pthread_mutex_init(&session->lock, &attr);
    (void)pthread_mutexattr_destroy(&attr);
}

static void DmsgSessionInit(DMsg1Session *session, uint16_t sessionId, DMsgSessionType type, DMsg1Receiver msgReceiver)
{
    AddLockAttr(session);
    session->sessionId = sessionId;
    session->sessionType = type;
    session->msgReceiver = msgReceiver;
    session->activeSocket = 0;

    session->epollFd = -1;
    session->tid = 0;
    session->terminateFlag = NSTACKX_FALSE;
    session->msgId = NSTACKX_DMSG_ID_MIN;
    session->lastId = 0;
    session->connectState = DMSG1_CONNECTION_IDLE;

    for (int32_t i = 0; i < NSTACKX_DMSG_CLIENT_SOCKET_NUM; i++) {
        ListInitHead(&(session->sendList[i]));
        session->dataBlockInfo[i].data = NULL;
        session->dataBlockInfo[i].dataLength = 0;
    }
    ListInitHead(&(session->eventNodeChain));
    ListInitHead(&(session->schedulerTaskList));
    ListInitHead(&(session->msgList));
    ListInitHead(&(session->disorderQueue));
    ListInitHead(&(session->sessionList));
    ListInitHead(&(session->recycleList));
    session->disorderQueueLen = 0;
    session->sessionListLen = 0;
}

static DMsg1Session *DMsgSessionCreate(DMsgSessionType type, const uint8_t *key, uint32_t keyLen,
                                       DMsg1Receiver msgReceiver)
{
    uint16_t sessionId = 0;

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        return NULL;
    }
    if (GetDMsgSessionId(&sessionId) != NSTACKX_EOK) {
        goto OUT;
    }

    DMsg1Session *session = calloc(1, sizeof(DMsg1Session));
    if (session == NULL) {
        goto OUT;
    }

    DmsgSessionInit(session, sessionId, type, msgReceiver);

    if (type != DMSG_SESSION_TYPE_ACCEPTED) {
        if (SetCryptPara(session, key, keyLen) != NSTACKX_EOK) {
            LOGE(TAG, "SetCryptPara fail");
            (void)memset_s(session, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
            free(session);
            session = NULL;
            goto OUT;
        }
        if (AddDMsgSessionNode(session) != NSTACKX_EOK) {
            LOGE(TAG, "AddDMsgSessionNode fail");
            ClearCryptCtx(session->cryptPara.ctx);
            (void)memset_s(session, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
            free(session);
            session = NULL;
        }
    }

OUT:
    if (MutexUnlockSessionChain() != NSTACKX_EOK) {
        return NULL;
    }
    return session;
}

static void DMsgWriteHandle(void *arg)
{
    EpollTask *task = arg;
    DMsg1Session *session = task->ptr;

    DMsgSessionLock(session);
    if (session->connectState == DMSG1_CONNECTION_CLOSED) {
        DMsgSessionUnlock(session);
        return;
    }
    Dmsg1SendRet ret = DMsgSendDataBlock(session, task);
    if (ret == SEND_FAIL) {
        DMsgErrorHandle(session);
    } else if (ret == SEND_NOTIFY) {
        NotifySendSuccess(session);
    }
    DMsgSessionUnlock(session);
}

static void NotifyReceiverNewSession(DMsg1Session *srvSession, const DMsg1Session *cliSession, const Socket *cliSocket)
{
    DMsg1Data msgData;
    struct in_addr addr = cliSocket->dstAddr.sin_addr;
    char ipStr[NSTACKX_DMSG_MAX_IP_STRING_LEN] = {0};

    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    if (inet_ntop(AF_INET, (void *)&addr, ipStr, NSTACKX_DMSG_MAX_IP_STRING_LEN) == NULL) {
        LOGE(TAG, "convert ip to string failed");
    }
    if (memcpy_s(msgData.newSession.peerIp, sizeof(msgData.newSession.peerIp), ipStr, strlen(ipStr) + 1) != EOK) {
        LOGE(TAG, "memcpy fail");
        (void)memset_s(msgData.newSession.peerIp, sizeof(msgData.newSession.peerIp), '\0',
            sizeof(msgData.newSession.peerIp));
    }
    msgData.newSession.id = cliSession->sessionId;
    DMsgNotifyReceiver(srvSession, DMSG1_ON_NEW_SESSION, &msgData);
}

static int32_t IsOverload(const DMsg1Session *srvSession)
{
    if (srvSession->sessionListLen >= NSTACKX_DMSG_ACCEPT_CLIENT_MAX) {
        LOGE(TAG, "server overload");
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

static void AcceptErrorHandle(DMsg1Session *session)
{
    if (session->socket[0] == NULL) {
        return;
    }
    /* We only clean task and close server fd, don't report disconnect msg. */
    if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        for (int32_t i = 0; i < session->activeSocket; i++) {
            DeRegisterEpollTask(&(session->task[i]));
            CloseSocket(session->socket[i]);
            session->socket[i] = NULL;
        }
    }
}

static int32_t DMsgClientParaInit(DMsg1Session *clientSession, Socket *clientSocket,
    const DMsg1Session *serverSession)
{
    if (clientSession == NULL || clientSocket == NULL || serverSession == NULL) {
        return NSTACKX_EFAILED;
    }

    clientSession->socket[clientSession->activeSocket] = clientSocket;
    clientSession->task[clientSession->activeSocket].epollfd = serverSession->epollFd;
    clientSession->task[clientSession->activeSocket].taskfd = clientSocket->sockfd;
    clientSession->task[clientSession->activeSocket].readHandle = DMsgReadHandle;
    clientSession->task[clientSession->activeSocket].writeHandle = DMsgWriteHandle;
    clientSession->task[clientSession->activeSocket].ptr = clientSession;
    if (RegisterEpollTask(&(clientSession->task[clientSession->activeSocket]), EPOLLIN) != NSTACKX_EOK) {
        LOGE(TAG, "fail to create client session");
        return NSTACKX_EFAILED;
    }

    clientSession->activeSocket++;
    return NSTACKX_EOK;
}

static int32_t AddDMsgAcceptSessionNode(DMsg1Session *session)
{
    DMsg1SessionNode *node = calloc(1, sizeof(DMsg1SessionNode));
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    if (MutexLockSessionChain() != NSTACKX_EOK) {
        free(node);
        return NSTACKX_EFAILED;
    }
    node->session = session;
    node->sessionId = session->sessionId;
    node->ref = 1;
    ListInsertTail(&g_dMsgSessionChain, &node->list);
    session->node = node;
    (void)MutexUnlockSessionChain();
    return NSTACKX_EOK;
}

static int32_t DMsg1AcceptSessionInit(DMsg1Session *serverSession, DMsg1Session *clientSession,
    Socket *clientSocket)
{
    clientSession->epollFd = serverSession->epollFd;
    clientSession->parentSession = serverSession;
    clientSession->cryptPara = serverSession->cryptPara;
    clientSession->tid = serverSession->tid;
    clientSession->connectState = DMSG1_CONNECTION_CONNECTED;

    LOGI(TAG, "activeSocket = %u, fd = %d", clientSession->activeSocket, clientSocket->sockfd);
    int32_t ret = DMsgClientParaInit(clientSession, clientSocket, serverSession);
    if (ret == NSTACKX_EFAILED) {
        return ret;
    }
    AddToSessionList(clientSession);
    serverSession->sessionListLen++;
    if (AddDMsgAcceptSessionNode(clientSession) != NSTACKX_EOK) {
        LOGE(TAG, "AddDMsgSessionNode fail");
        serverSession->sessionListLen--;
        ListRemoveNode(&clientSession->list);
        PutDMsg1SessionNode(serverSession->node);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void DMsgAcceptHandle(void *arg)
{
    EpollTask *task = arg;
    DMsg1Session *serverSession = task->ptr;
    DMsg1Session *clientSession = NULL;
    LOGI(TAG, "start DMsgAcceptHandle");
    DMsgSessionLock(serverSession);
    if (serverSession->connectState == DMSG1_CONNECTION_CLOSED) {
        DMsgSessionUnlock(serverSession);
        LOGE(TAG, "serverSession->connectState == DMSG1_CONNECTION_CLOSED");
        return;
    }

    Socket *clientSocket = AcceptSocket(serverSession->socket[0]);
    if (clientSocket == NULL) {
        AcceptErrorHandle(serverSession);
        DMsgSessionUnlock(serverSession);
        LOGE(TAG, "clientSocket is null");
        return;
    }

    if (IsOverload(serverSession) == NSTACKX_TRUE) {
        goto L_SERVER_FAIL;
    }

    /* Passive sessions should be allocated as server type which distinguishing with active client */
    clientSession = DMsgSessionCreate(DMSG_SESSION_TYPE_ACCEPTED, NULL, NSTACKX_FALSE, serverSession->msgReceiver);
    if (clientSession == NULL) {
        LOGE(TAG, "fail to create client session");
        goto L_SERVER_FAIL;
    }
    if (DMsg1AcceptSessionInit(serverSession, clientSession, clientSocket) != NSTACKX_EOK) {
        goto L_SERVER_FAIL;
    }
    NotifyReceiverNewSession(serverSession, clientSession, clientSocket);
    DMsgSessionUnlock(serverSession);
    LOGI(TAG, "stop DMsgAcceptHandle");
    return;
L_SERVER_FAIL:
    CloseSocket(clientSocket);
    DMsgSessionUnlock(serverSession);
    if (clientSession != NULL) {
        (void)memset_s(clientSession, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
        free(clientSession);
    }
}

static void DMsgErrorHandle(DMsg1Session *session)
{
    DMsg1Data msgData;

    if (session->socket[0] == NULL) {
        return;
    }
    for (int32_t i = 0; i < session->activeSocket; i++) {
        if (DeRegisterEpollTask(&(session->task[i])) != NSTACKX_EOK) {
            LOGE(TAG, "DeRegisterEpollTask fail");
        }
        CloseSocket(session->socket[i]);
        session->socket[i] = NULL;
    }

    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    msgData.errorCode = NSTACKX_EFAILED;
    DMsgNotifyReceiver(session, DMSG1_ON_DISCONNETCTED, &msgData);
}

static void DMsgReadHandle(void *arg)
{
    EpollTask *task = arg;
    DMsg1Session *session = task->ptr;
    Socket *socket = NULL;
    ssize_t nRead;
    struct sockaddr_in peerAddr;
    socklen_t addrLen = sizeof(struct sockaddr_in);
    int32_t index;

    if (session == NULL) {
        LOGE(TAG, "session NULL");
        return;
    }
    DMsgSessionLock(session);
    if (session->connectState == DMSG1_CONNECTION_CLOSED) {
        DMsgSessionUnlock(session);
        return;
    }
    index = GetSocketIndex(session, task);
    if (index < 0) {
        LOGE(TAG, "internal error occurred");
        DMsgSessionUnlock(session);
        return;
    }
    socket = session->socket[index];
    if (socket == NULL) {
        DMsgSessionUnlock(session);
        return;
    }

    nRead = SocketRecv(socket, session->buffer, sizeof(session->buffer), &peerAddr, &addrLen);
    if ((nRead == 0) || (nRead < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        LOGE(TAG, "connection has closed by peer, fd = %d, nRead = %ld, errno = %d", socket->sockfd, nRead, errno);
        DMsgErrorHandle(session);
        DMsgSessionUnlock(session);
        return;
    }

    if (nRead <= 0 || nRead > NSTACKX_DMSG_BUFFER_LEN || session->connectState == DMSG1_CONNECTION_CLOSED) {
        DMsgSessionUnlock(session);
        return;
    }
    DataBlockDecomposition(session, session->buffer, (size_t)nRead, index);
    DMsgSessionUnlock(session);
}

static void DetachFromMsgList(List *msgList, DMsg1DataUnit *dataUnit)
{
    DMsg1DataUnit *unit = NULL;
    List *pos = NULL;
    List *tmp = NULL;

    LIST_FOR_EACH_SAFE(pos, tmp, msgList) {
        unit = (DMsg1DataUnit*)pos;
        if (unit->msgId == dataUnit->msgId) {
            ListRemoveNode(&dataUnit->list);
            free(dataUnit);
            return;
        }
    }
}

static void NotifySendSuccess(DMsg1Session *session)
{
    DMsg1Data msgData;

    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    msgData.errorCode = NSTACKX_EOK;
    DMsgNotifyReceiver(session, DMSG1_ON_MESSAGE_SEND_SUCCESS, &msgData);
}

static Dmsg1SendRet DMsgSendDataBlock(DMsg1Session *session, EpollTask *task)
{
    bool notifySend = false;
    int32_t index = GetSocketIndex(session, task);
    if (index < 0) {
        LOGE(TAG, "internal error occurred");
        return SEND_FAIL;
    }
    while (notifySend == false) {
        if (ListIsEmpty(&(session->sendList[index]))) {
            /* No pending outgoing data, we should stop monitoring output event */
            if (session->socket[index] != NULL && RefreshEpollTask(task, EPOLLIN) != NSTACKX_EOK) {
                LOGE(TAG, "Refersh epoll task fail");
                return SEND_FAIL;
            }
            break;
        }
        Dmsg1SendListNode *node = (Dmsg1SendListNode *)ListGetFront(&(session->sendList[index]));
        DMsg1DataUnit *dataUnit = node->dataUnit;

        ssize_t ret = SocketSend(session->socket[index], dataUnit->data + session->bufferOffset[index],
            dataUnit->dataLength - session->bufferOffset[index]);
        if (ret <= 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                LOGE(TAG, "send data fail");
                return SEND_FAIL;
            }
            break;
        } else {
            session->bufferOffset[index] += (uint32_t)ret;
            if (session->bufferOffset[index] < dataUnit->dataLength) {
                break;
            }
            session->bufferOffset[index] = 0;
            dataUnit->hasSent++;
            /* notify user when send success firstly */
            if (dataUnit->hasSent == 1) {
                notifySend = true;
            }
            /* pop send list */
            node = (Dmsg1SendListNode *)ListPopFront(&(session->sendList[index]));
            if (node == NULL) {
                continue;
            }
            dataUnit = node->dataUnit;
            free(node);
            if (dataUnit->hasSent >= dataUnit->maxSent) {
                DetachFromMsgList(&session->msgList, dataUnit);
                dataUnit = NULL;
            }
        }
    }

    return notifySend ? SEND_NOTIFY : SEND_OK;
}

static void DMsgConnectionDetectionHandle(EpollTask *task, const struct epoll_event *event)
{
    DMsg1Session *session = NULL;
    DMsg1Data msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    /* when fd is writable and not readable, connection was established success */
    if (!(event->events & EPOLLIN) && (event->events & EPOLLOUT)) {
        session = task->ptr;
        if (session == NULL) {
            LOGD(TAG, "session is NULL");
            return;
        }
        DMsgSessionLock(session);
        if (session->sessionType == DMSG_SESSION_TYPE_CLIENT &&
            session->connectState == DMSG1_CONNECTION_CONNECTING) {
            session->connects++;
            LOGI(TAG, "socket establish, fd = %d", task->taskfd);
            if (session->connects == NSTACKX_DMSG_CLIENT_SOCKET_NUM) {
                LOGI(TAG, "multi-socket connection establish");
                session->connectState = DMSG1_CONNECTION_CONNECTED;
                TimerDelete(session->connectTimer);
                session->connectTimer = NULL;
                msgData.errorCode = NSTACKX_EOK;
                DMsgNotifyReceiver(session, DMSG1_ON_CONNETCTED, &msgData);
            }
        }
        DMsgSessionUnlock(session);
    }
}

static int32_t DMsgEpollWaitProcess(int32_t epollfd, struct epoll_event *eventList, int64_t timeout)
{
    int32_t nfds, i;
    EpollTask *task = NULL;

    nfds = epoll_wait(epollfd, eventList, NSTACKX_DMSG_EPOLL_SIZE, (int32_t)timeout);
    if (nfds < 0) {
        if (errno != EINTR) {
            LOGE(TAG, "epoll_wait returned n=%d, error(%d)", nfds, errno);
            return NSTACKX_EFAILED;
        } else {
            return NSTACKX_EOK;
        }
    }

    for (i = 0; i < nfds; i++) {
        task = eventList[i].data.ptr;
        if (task == NULL) {
            continue;
        }

        DMsgConnectionDetectionHandle(task, &eventList[i]);
        if (eventList[i].events & EPOLLIN) { /* read event */
            if (task->readHandle != NULL) {
                task->readHandle(task);
            }
        }
        if (eventList[i].events & EPOLLOUT) { /* write event */
            if (task->writeHandle != NULL) {
                task->writeHandle(task);
            }
        }
    }

    return NSTACKX_EOK;
}

static int64_t GetRemainTime(const SchedulerTaskNode *node)
{
    struct timespec now;
    uint32_t elapseTime;

    clock_gettime(CLOCK_MONOTONIC, &now);
    elapseTime = GetTimeDiffMs(&now, &node->ts);
    if (elapseTime >= node->timeout) {
        return 0;
    } else {
        return node->timeout - elapseTime;
    }
}

static int32_t DistributeSendTask(DMsg1Session *client, int64_t *minTime)
{
    List *pos = NULL;
    List *tmp = NULL;
    int64_t remainTime;
    SchedulerTaskNode *taskNode = NULL;
    Dmsg1SendListNode *sendNode = NULL;

    if (client == NULL || minTime == NULL) {
        LOGD(TAG, "invalid para");
        return NSTACKX_EINVAL;
    }
    *minTime = NSTACKX_DMSG_EPOLL_TIMEOUT;
    if (client->socket[0] == NULL) {
        return NSTACKX_EOK;
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &client->schedulerTaskList) {
        taskNode = (SchedulerTaskNode *)pos;
        remainTime = GetRemainTime(taskNode);
        if (remainTime > 0) {
            if (remainTime < *minTime) {
                *minTime = remainTime;
            }
            continue;
        }

        sendNode = calloc(1, sizeof(Dmsg1SendListNode));
        if (sendNode == NULL) {
            LOGE(TAG, "calloc fail");
            return NSTACKX_ENOMEM;
        }
        sendNode->dataUnit = taskNode->dataUnit;
        ListInsertTail(&(client->sendList[taskNode->index]), &(sendNode->list));

        if (RefreshEpollTask(&client->task[taskNode->index], EPOLLIN | EPOLLOUT) != NSTACKX_EOK) {
            LOGE(TAG, "refresh task fail");
            return NSTACKX_EFAILED;
        }

        ListRemoveNode(&taskNode->list);
        free(taskNode);
        taskNode = NULL;
    }

    return NSTACKX_EOK;
}

static int MainLoopDistributeSendTask(DMsg1Session *session, int64_t *timeOut)
{
    List *pos = NULL;
    int64_t minTime;
    int ret;
    DMsg1Session *client = NULL;

    if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
        *timeOut = NSTACKX_DMSG_EPOLL_TIMEOUT;
        LIST_FOR_EACH(pos, &session->sessionList) {
            client = (DMsg1Session *)pos;
            ret = DistributeSendTask(client, &minTime);
            if (ret != NSTACKX_EOK) {
                LOGD(TAG, "distribute task fail");
                return NSTACKX_EFAILED;
            }
            if (minTime > 0 && minTime < *timeOut) {
                *timeOut = minTime;
            }
        }
    } else {
        client = session;
        ret = DistributeSendTask(client, timeOut);
        if (ret != NSTACKX_EOK) {
            LOGD(TAG, "distribute task fail");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static void DMsgWakeHandle(void *arg)
{
    (void)arg;
}

static int32_t InitWakeTask(DMsg1Session *session)
{
    session->wakeTask.epollfd = session->epollFd;
    session->wakeTask.taskfd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (session->wakeTask.taskfd == -1) {
        LOGE(TAG, "session->wakeTask.taskfd cannot be created");
        return NSTACKX_EFAILED;
    }
    session->wakeTask.readHandle = DMsgWakeHandle;
    session->wakeTask.writeHandle = NULL;
    session->wakeTask.ptr = session;
    if (RegisterEpollTask(&(session->wakeTask), EPOLLIN) != NSTACKX_EOK) {
        (void)close(session->wakeTask.taskfd);
        session->wakeTask.taskfd = -1;
        LOGE(TAG, "Register epoll task fail");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void *DMsgMainLoop(void *arg)
{
    DMsg1Session *session = arg;
    struct epoll_event events[NSTACKX_DMSG_EPOLL_SIZE];
    int32_t i;
    int32_t epollFd;
    int32_t ret = NSTACKX_EOK;
    int64_t timeOut = 0;
    (void)memset_s(events, sizeof(struct epoll_event) * NSTACKX_DMSG_EPOLL_SIZE,
        0, sizeof(struct epoll_event) * NSTACKX_DMSG_EPOLL_SIZE);
    for (i = 0; i < session->activeSocket; i++) {
        session->task[i].epollfd = session->epollFd;
        if (RegisterEpollTask(&(session->task[i]), EPOLLIN | EPOLLOUT) != NSTACKX_EOK) {
            LOGE(TAG, "Register epoll task fail");
            ret = NSTACKX_EFAILED;
            goto L_THREAD_ERR;
        }
    }
    ret = InitWakeTask(session);
    if (ret != NSTACKX_EOK) {
        goto L_THREAD_ERR;
    }
    LOGI(TAG, "[RUN THREAD]sessionId = %hu, epollfd = %d", session->sessionId, session->epollFd);
    while (session->terminateFlag == NSTACKX_FALSE) {
        DMsgSessionLock(session);
        if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
            DestroyRecycleList(session);
        }
        if (MainLoopDistributeSendTask(session, &timeOut) != NSTACKX_EOK) {
            DMsgSessionUnlock(session);
            break;
        }
        epollFd = session->epollFd;
        DMsgSessionUnlock(session);
        if (DMsgEpollWaitProcess(epollFd, events, timeOut) != NSTACKX_EOK) {
            break;
        }
    }
L_THREAD_ERR:
    LOGI(TAG, "[STOP THREAD]exit thread, sessionId = %hu, reason = %d", session->sessionId, ret);
    return NULL;
}

static int32_t StartDMsgMainThread(DMsg1Session *session)
{
    session->epollFd = epoll_create(NSTACKX_DMSG_EPOLL_SIZE);
    if (session->epollFd <= 0) {
        LOGE(TAG, "epoll create fail");
        return NSTACKX_EFAILED;
    }
    if (EventModuleInit(&session->eventNodeChain, session->epollFd) != NSTACKX_EOK) {
        LOGE(TAG, "event init fail");
        goto L_ERR_EVENT;
    }

    if (DMsgClientConnectWaitInner(session) != NSTACKX_EOK) {
        LOGE(TAG, "set connect timeout fail");
        goto L_ERR_EVENT;
    }

    if (pthread_create(&(session->tid), NULL, DMsgMainLoop, session)) {
        LOGE(TAG, "pthread create fail");
        goto L_ERR_PTHREAD;
    }

    LOGI(TAG, "[START THREAD]pthread_create sessionId = %hu, epollfd = %d", session->sessionId, session->epollFd);
    return NSTACKX_EOK;

L_ERR_PTHREAD:
    TimerDelete(session->connectTimer);
    session->connectTimer = NULL;
    EventNodeChainClean(&session->eventNodeChain);
L_ERR_EVENT:
    (void)close(session->epollFd);
    session->epollFd = -1;
    return NSTACKX_EFAILED;
}

static void StopDMsgMainThread(DMsg1Session *session)
{
    int32_t ret;

    if (session->terminateFlag == NSTACKX_FALSE) {
        session->terminateFlag = NSTACKX_TRUE;
        LOGI(TAG, "Wake up the I/O thread %ld to exit", session->tid);
        uint64_t addVal = 1;
        ret = write(session->wakeTask.taskfd, &addVal, sizeof(uint64_t));
        if (ret < 0) {
            LOGE(TAG, "eventfd_write failed, ret = %d", ret);
        }
    }

    /* need release the lock for the MainThread may acquire it */
    DMsgSessionUnlock(session);
    LOGI(TAG, "[STOP THREAD]%ld pthread_join() tid = %ld", pthread_self(), session->tid);
    ret = pthread_join(session->tid, NULL);
    if (ret != 0) {
        LOGE(TAG, "pthread_join failed: %d", ret);
    }

    LOGI(TAG, "main thread finish");
    session->tid = 0;
    DMsgSessionLock(session);
    EventNodeChainClean(&session->eventNodeChain);
    (void)close(session->wakeTask.taskfd);
    session->wakeTask.taskfd = -1;
    (void)close(session->epollFd);
    session->epollFd = -1;
}

static inline void InitSockaddr(const struct sockaddr_in *inSockAddr, struct sockaddr_in *sockAddr)
{
    sockAddr->sin_family = AF_INET;
    sockAddr->sin_port = htons(inSockAddr->sin_port);
    sockAddr->sin_addr.s_addr = htonl(inSockAddr->sin_addr.s_addr);
}

static int ServerCheckParaValid(const struct sockaddr_in *localAddr, socklen_t addrLen)
{
    if (localAddr == NULL) {
        return NSTACKX_EFAILED;
    }

    if (localAddr->sin_family != AF_INET || sizeof(struct sockaddr_in) != addrLen) {
        LOGE(TAG, "family %d addrLen %u", localAddr->sin_family, addrLen);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static void ServerInitPara(DMsg1Session *session, Socket *serverSocket)
{
    session->socket[0] = serverSocket;
    session->activeSocket = NSTACKX_DMSG_SERVER_SOCKET_NUM;
    session->task[0].taskfd = serverSocket->sockfd;
    session->task[0].readHandle = DMsgAcceptHandle;
    session->task[0].writeHandle = DMsgWriteHandle;
    session->task[0].ptr = session;
}

int32_t NSTACKX_DMsg1Server(const struct sockaddr_in *localAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DMsg1Receiver msgReceiver)
{
    DMsg1Session *session = NULL;
    Socket *serverSocket = NULL;
    struct sockaddr_in sockAddr;

    if (ServerCheckParaValid(localAddr, addrLen) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "port %u, msgReceiver is %s NULL ", localAddr->sin_port, (msgReceiver != NULL) ? "not" : "");
    session = DMsgSessionCreate(DMSG_SESSION_TYPE_SERVER, key, keyLen, msgReceiver);
    if (session == NULL) {
        LOGE(TAG, "DMsgSession create fail");
        return NSTACKX_EFAILED;
    }
    DMsgSessionLock(session);
    (void)memset_s(&sockAddr, sizeof(sockAddr), 0, sizeof(sockAddr));
    sockAddr.sin_family = AF_INET;
    sockAddr.sin_port = htons(localAddr->sin_port);
    sockAddr.sin_addr.s_addr = htonl(localAddr->sin_addr.s_addr);
    serverSocket = ServerSocket(NSTACKX_DMSG_PROTOCOL, &sockAddr);
    if (serverSocket == NULL) {
        LOGE(TAG, "create server socket fail");
        goto L_FREE_SESSION;
    }

    ServerInitPara(session, serverSocket);
    if (StartDMsgMainThread(session) != NSTACKX_EOK) {
        LOGE(TAG, "DMsgMainThread start fail");
        goto L_CLOSE_SOCKET;
    }
    ((DMsg1SessionNode *)(session->node))->ref = 1;
    LOGI(TAG, "[CREATE SESSION]type %d, epollfd = %d sid=%hu", session->sessionType,
        session->epollFd, session->sessionId);
    DMsgSessionUnlock(session);
    return session->sessionId;
L_CLOSE_SOCKET:
    CloseSocket(session->socket[0]);
    session->socket[0] = NULL;
L_FREE_SESSION:
    FreeDMsgSessionNodeById(session->sessionId);
    ClearCryptCtx(session->cryptPara.ctx);
    DMsgSessionUnlock(session);
    (void)memset_s(session, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
    free(session);
    return NSTACKX_EFAILED;
}

static void ClientConnectTimeoutHandle(void *arg)
{
    DMsg1Session *session = arg;
    DMsg1Data msgData;

    DMsgSessionLock(session);
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    if (session->connectState != DMSG1_CONNECTION_CONNECTED ||
        session->connects != NSTACKX_DMSG_CLIENT_SOCKET_NUM) {
        LOGE(TAG, "connect fail, timeout, sid %d, type %d, connectState %d, connects %d",
            session->sessionId, session->sessionType, session->connectState, session->connects);
        if (session->socket[0] == NULL) {
            goto L_FINISH;
        }
        for (int32_t i = 0; i < session->activeSocket; i++) {
            if (DeRegisterEpollTask(&(session->task[i])) != NSTACKX_EOK) {
                LOGE(TAG, "DeRegisterEpollTask fail");
            }
            CloseSocket(session->socket[i]);
            session->socket[i] = NULL;
        }
        msgData.errorCode = NSTACKX_ETIMEOUT;
        DMsgNotifyReceiver(session, DMSG1_ON_DISCONNETCTED, &msgData);
    }
L_FINISH:
    TimerDelete(session->connectTimer);
    session->connectTimer = NULL;
    DMsgSessionUnlock(session);
}

static int32_t DMsgClientConnectWaitInner(DMsg1Session *session)
{
    if (session->sessionType != DMSG_SESSION_TYPE_CLIENT) {
        return NSTACKX_EOK;
    }

    session->connectTimer = TimerStart(session->epollFd, NSTACKX_DMSG_CONNECT_TIMEOUT,
                                       NSTACKX_FALSE, ClientConnectTimeoutHandle, session);
    if (session->connectTimer == NULL) {
        LOGE(TAG, "setting timer creat fail");
        return NSTACKX_EFAILED;
    }
    session->connectState = DMSG1_CONNECTION_CONNECTING;
    return NSTACKX_EOK;
}

static void DMsgClientDestroySocket(DMsg1Session *session)
{
    for (int32_t i = 0; i < session->activeSocket; i++) {
        CloseSocket(session->socket[i]);
        session->socket[i] = NULL;
    }
}

static int32_t DMsgClientSocketCreate(DMsg1Session *session, const struct sockaddr_in *sockAddr,
    const char *localInterface)
{
    Socket *clientSocket = NULL;
    int32_t i, j;

    for (i = 0; i <  NSTACKX_DMSG_CLIENT_SOCKET_NUM; i++) {
        clientSocket = ClientSocketWithTargetDev(NSTACKX_DMSG_PROTOCOL, sockAddr, localInterface, NSTACKX_FALSE);
        if (clientSocket == NULL) {
            LOGE(TAG, "create client socket fail");
            goto L_SOCKET_ERROR;
        }
        session->socket[i] = clientSocket;
        session->task[i].taskfd = clientSocket->sockfd;
        session->task[i].readHandle = DMsgReadHandle;
        session->task[i].writeHandle = DMsgWriteHandle;
        session->task[i].ptr = session;
    }
    session->activeSocket = NSTACKX_DMSG_CLIENT_SOCKET_NUM;
    return NSTACKX_EOK;

L_SOCKET_ERROR:
    for (j = 0; j < i; j++) {
        CloseSocket(session->socket[j]);
        session->socket[j] = NULL;
    }
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_DMsg1Client(struct sockaddr_in *srvAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DMsg1Receiver msgReceiver)
{
    NSTACKX_DMsg1SessionPara sessionPara;
    (void) memset_s(&sessionPara, sizeof(sessionPara), 0, sizeof(sessionPara));
    sessionPara.srvAddr = srvAddr;
    sessionPara.addrLen = addrLen;
    sessionPara.key = key;
    sessionPara.keyLen = keyLen;
    sessionPara.msgReceiver = msgReceiver;
    sessionPara.localInterfaceName = NULL;
    return NSTACKX_DMsg1ClientWithTargetDev(&sessionPara);
}

int32_t NSTACKX_DMsg1ClientWithTargetDev(const NSTACKX_DMsg1SessionPara *sessionPara)
{
    struct sockaddr_in sockAddr;
    (void)memset_s(&sockAddr, sizeof(sockAddr), 0, sizeof(sockAddr));
    if (sessionPara == NULL || sessionPara->srvAddr == NULL) {
        return NSTACKX_EFAILED;
    }

    LOGI(TAG, "[CREATE SESSION]DMsg client, msgReceiver is %s NULL", (sessionPara->msgReceiver != NULL) ? "not" : "");
    if (sessionPara->srvAddr->sin_family != AF_INET || sizeof(struct sockaddr_in) != sessionPara->addrLen) {
        LOGE(TAG, "para invalid, family %d addrLen %u", sessionPara->srvAddr->sin_family, sessionPara->addrLen);
        return NSTACKX_EFAILED;
    }
    InitSockaddr(sessionPara->srvAddr, &sockAddr);
    DMsg1Session *session = DMsgSessionCreate(DMSG_SESSION_TYPE_CLIENT, sessionPara->key, sessionPara->keyLen,
                                              sessionPara->msgReceiver);
    if (session == NULL) {
        LOGE(TAG, "DMsgSession create fail");
        return NSTACKX_EFAILED;
    }

    DMsgSessionLock(session);
    if (DMsgClientSocketCreate(session, &sockAddr, sessionPara->localInterfaceName) != NSTACKX_EOK) {
        LOGE(TAG, "socket create fail");
        goto L_CLOSE_SESSION;
    }
    if (StartDMsgMainThread(session) != NSTACKX_EOK) {
        LOGE(TAG, "main thread create fail");
        goto L_CLOSE_SESSION;
    }
    ((DMsg1SessionNode *)(session->node))->ref = 1;
    LOGI(TAG, "[CREATE SESSION]type %d, epollfd = %d session = %d", session->sessionType,
        session->epollFd, session->sessionId);
    DMsgSessionUnlock(session);
    return session->sessionId;
L_CLOSE_SESSION:
    FreeDMsgSessionNodeById(session->sessionId);
    DMsgClientDestroySocket(session);
    ClearCryptCtx(session->cryptPara.ctx);
    DMsgSessionUnlock(session);
    (void)memset_s(session, sizeof(DMsg1Session), 0, sizeof(DMsg1Session));
    free(session);
    return NSTACKX_EFAILED;
}

static bool DMsg1SessionEpollValid(DMsg1Session *session, int32_t idx)
{
    if (session->socket[idx] == NULL) {
        return false;
    }
    if (session->parentSession != NULL) {
        return (session->parentSession->epollFd != -1);
    }
    return (session->epollFd != -1);
}

static void CloseCommonResources(DMsg1Session *session)
{
    int32_t i;
    List *pos = NULL;
    List *tmp = NULL;

    for (i = 0; i < session->activeSocket; i++) {
        if (DMsg1SessionEpollValid(session, i)) {
            (void)DeRegisterEpollTask(&session->task[i]);
        }
        CloseSocket(session->socket[i]);
        session->socket[i] = NULL;
        free(session->dataBlockInfo[i].data);
        session->dataBlockInfo[i].data = NULL;

        LIST_FOR_EACH_SAFE(pos, tmp, &(session->sendList[i])) {
            ListRemoveNode(pos);
            free(pos);
        }
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &(session->msgList)) {
        ListRemoveNode(pos);
        free(pos);
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &(session->disorderQueue)) {
        ListRemoveNode(pos);
        free(pos);
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &(session->schedulerTaskList)) {
        ListRemoveNode(pos);
        free(pos);
        pos = NULL;
    }
    TimerDelete(session->connectTimer);
    session->connectTimer = NULL;
}

static void DMsg1SessionDestroy(DMsg1Session *session)
{
    if (session == NULL) {
        LOGE(TAG, "session NULL");
        return;
    }
    LOGI(TAG, "[CLOSE SESSION]type %d, sessionId = %hu, epollfd = %d", session->sessionType,
        session->sessionId, session->epollFd);
    DMsgSessionLock(session);
    if (session->connectState == DMSG1_CONNECTION_CLOSED) {
        DMsgSessionUnlock(session);
        return;
    }

    session->connectState = DMSG1_CONNECTION_CLOSED;
    /* now the session thread is stop, no need to acqure the session lock */
    if (session->sessionType == DMSG_SESSION_TYPE_ACCEPTED) {
        DetachFromSessionList(session);
        DMsgSessionUnlock(session);
        return;
    } else {
        StopDMsgMainThread(session);
    }
    CloseCommonResources(session);
    if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
        DestroySessionList(session);
        DestroyRecycleList(session);
    }
    ClearCryptCtx(session->cryptPara.ctx);
    DMsgSessionUnlock(session);
    return;
}

int32_t NSTACKX_DMsg1Close(int32_t sessionId)
{
    if (sessionId <= 0 || sessionId > UINT16_MAX) {
        LOGE(TAG, "invalid session id (%d) for close", sessionId);
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "close session %d", sessionId);
    DMsg1SessionNode *sessionNode = PopDMsgSessionNodeById(sessionId);
    if (sessionNode == NULL) {
        LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EFAILED;
    }
    DMsgSessionType type = sessionNode->session->sessionType;
    DMsg1SessionDestroy(sessionNode->session);
    if (type != DMSG_SESSION_TYPE_ACCEPTED) {
        DecDMsg1SessionNode(sessionNode);
    }
    PutDMsg1SessionNode(sessionNode);
    return NSTACKX_EOK;
}

static void GenerateSchedulerStrategy(const DMsg1Session *session, DMsg1DataUnit *dataUnit)
{
    dataUnit->hasSent = 0;
    if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
        dataUnit->maxSent = NSTACKX_DMSG_SERVER_SOCKET_NUM;
    } else {
        if (dataUnit->priority == DMSG1_DEFAULT_PRIORITY) {
            dataUnit->maxSent = NSTACKX_DMSG_SERVER_SOCKET_NUM;
        } else {
            dataUnit->maxSent = NSTACKX_DMSG_CLIENT_SOCKET_NUM;
        }
    }
    dataUnit->intervalMs = NSTACKX_DMSG_DELAY_DEFAULT;
}

static void ParallelTransportScheduler(DMsg1Session *session, DMsg1DataUnit *dataUnit)
{
    uint16_t i;
    struct timespec now;
    DMsg1Data msgData;
    SchedulerTaskNode *node = NULL;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    GenerateSchedulerStrategy(session, dataUnit);
    for (i = 0; i < dataUnit->maxSent; i++) {
        node = calloc(1, sizeof(SchedulerTaskNode));
        if (node == NULL) {
            LOGE(TAG, "calloc fail");
            msgData.errorCode = NSTACKX_ENOMEM;
            DMsgNotifyReceiver(session, DMSG1_ON_MESSAGE_SEND_FAIL, &msgData);
            return;
        }
        node->index = (uint8_t)i;
        node->task = &(session->task[i]);
        node->dataUnit = dataUnit;

        clock_gettime(CLOCK_MONOTONIC, &now);
        node->ts = now;
        node->timeout = i * NSTACKX_DMSG_DELAY_DEFAULT;
        if (session->sessionType == DMSG_SESSION_TYPE_SERVER) {
            node->index = session->respSocketIndex;
            node->task = &(session->task[session->respSocketIndex]);
            node->timeout = 0;
        }
        ListInsertTail(&(session->schedulerTaskList), &(node->list));
    }
}

static void InsertToMsgList(List *msgList, DMsg1DataUnit *dataUnit)
{
    DMsg1DataUnit *unit = NULL;
    List *pos = NULL;
    List *tmp = NULL;

    LIST_FOR_EACH_SAFE(pos, tmp, msgList) {
        unit = (DMsg1DataUnit *)pos;
        if (dataUnit->priority > unit->priority) {
            ListInsertHead(&unit->list, &dataUnit->list);
            return;
        }
    }
    ListInsertTail(msgList, &dataUnit->list);
}

static int32_t IsMainThreadTerminated(const DMsg1Session *session)
{
    if (session == NULL) {
        return NSTACKX_TRUE;
    }

    if (session->sessionType == DMSG_SESSION_TYPE_CLIENT ||
        session->sessionType == DMSG_SESSION_TYPE_SERVER) {
        return session->terminateFlag;
    } else if (session->sessionType == DMSG_SESSION_TYPE_ACCEPTED) {
        return session->parentSession->terminateFlag;
    } else {
        return NSTACKX_TRUE;
    }
}

static int DMsgSendDataInner(DMsg1Session *session, const uint8_t *userData, size_t length,
    DMsg1PriorityType priority)
{
    DMsg1DataUnit *dataUnit = NULL;

    if (IsMainThreadTerminated(session) == NSTACKX_TRUE) {
        return NSTACKX_EFAILED;
    }

    if (session->socket[0] == NULL) {
        LOGE(TAG, "sid %d socket has closed", session->sessionId);
        return NSTACKX_EFAILED;
    }

    if (session->msgId >= UINT32_MAX) {
        session->msgId = NSTACKX_DMSG_ID_MIN;
    }

    dataUnit = CreateDMsgDataUnit(session, userData, length, priority);
    if (dataUnit == NULL) {
        LOGE(TAG, "create data unit fail");
        return NSTACKX_EFAILED;
    }
    /* producer */
    InsertToMsgList(&(session->msgList), dataUnit);
    /* consumer */
    ParallelTransportScheduler(session, dataUnit);
    for (uint8_t i = 0; i < session->activeSocket; i++) {
        RefreshEpollTask(&session->task[i], EPOLLIN | EPOLLOUT);
    }
    return NSTACKX_EOK;
}

int32_t NSTACKX_DMsg1SendData(int32_t sessionId, const uint8_t *msgData,
    size_t length, DMsg1PriorityType priority)
{
    int ret = NSTACKX_EOK;

    if (sessionId < 0 || sessionId > UINT16_MAX || msgData == NULL || (!length) || length > NSTACKX_DMSG1_MAX_LEN) {
        LOGE(TAG, "Invalid para.");
        return NSTACKX_EINVAL;
    }

    DMsg1SessionNode *node = GetDMsgSessionNodeById(sessionId);
    if (node == NULL) {
        LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EINVAL;
    }
    LOGI(TAG, "session %d senddata", sessionId);
    DMsg1Session *session = node->session;
    DMsgSessionLock(session);
    if (session->sessionType == DMSG_SESSION_TYPE_SERVER ||
        session->connectState != DMSG1_CONNECTION_CONNECTED) {
        goto L_OUT;
    }

    if (DMsgSendDataInner(session, msgData, length, priority) != NSTACKX_EOK) {
        ret = NSTACKX_EFAILED;
    }
L_OUT:
    DMsgSessionUnlock(session);
    PutDMsg1SessionNode(node);
    return ret;
}

int32_t NSTACKX_DMsg1RegisterLogCallback(DMsg1LogCallback userLogCallback)
{
#ifdef ENABLE_USER_LOG
    if (userLogCallback == NULL) {
        LOGE(TAG, "userLogCallback null");
        return NSTACKX_EFAILED;
    }
    return SetLogCallback(userLogCallback);
#else
    (void)userLogCallback;
    LOGE(TAG, "disabled user log");
    return NSTACKX_EFAILED;
#endif
}
