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

#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_frame.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_netlink.h"
#include "nstackx_dfile_retry.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_error.h"
#include "nstackx_link_seq.h"
#include "securec.h"

#define TAG "nStackXDFile"

#ifdef ABM_SWITCH
#include <linux/sock_diag.h>

static int32_t g_rmemBufferLevel = INVALID_BUFFER_LEVEL;
static int32_t g_preRmemLevel = INVALID_BUFFER_LEVEL;
#endif

#define HALF_DIVISOR 2

uint32_t GetElapseTime(const struct timespec *ts)
{
    struct timespec now;
    ClockGetTime(CLOCK_MONOTONIC, &now);
    return GetTimeDiffMs(&now, ts);
}

/* send retry node for receiver */
static inline void SetRetryUnitValue(DataRetryUnit *retryUnit, uint16_t fileId, uint32_t blockSequence)
{
    retryUnit->fileId = fileId;
    retryUnit->blockSequence = blockSequence;
}

#ifdef ABM_SWITCH
void ResetBufferLevelRetran()
{
    g_rmemBufferLevel = INVALID_BUFFER_LEVEL;
    g_preRmemLevel = INVALID_BUFFER_LEVEL;
    DFILE_LOGD(TAG, "ABM_SWITCH, Reset rmemBufferLevel:%d, pre_rmemLevel:%d", g_rmemBufferLevel, g_preRmemLevel);
}

static void UpdateAndPrint(int newVal, uint32_t total)
{
    if (g_preRmemLevel - newVal >= RMEM_LEVEL_DELTA || g_preRmemLevel - newVal <= RMEM_LEVEL_DELTA_RE) {
        DFILE_LOGI(TAG, "ABM_SWITCH, Rmem Changed: Total:%u, Level:%d", total, g_rmemBufferLevel);
        g_preRmemLevel = newVal;
    }
}

static int GetRmemLevel(DFileTrans *dFileTrans)
{
#if defined(SO_MEMINFO)
    uint32_t optVal[SK_MEMINFO_VARS] = {0};
    socklen_t optLen = sizeof(optVal);
    Socket *socket = dFileTrans->session->socket[0];
    if (getsockopt(socket->sockfd, SOL_SOCKET, SO_MEMINFO, optVal, &optLen) >= 0) {
        uint64_t currentRmemNumerator = ((uint64_t)optVal[SK_MEMINFO_RMEM_ALLOC]) * PERCENT_TIMES;
        g_rmemBufferLevel = (int32_t)(currentRmemNumerator / (optVal[SK_MEMINFO_RCVBUF] / HALF_DIVISOR));
        UpdateAndPrint(g_rmemBufferLevel, optVal[SK_MEMINFO_RCVBUF] / HALF_DIVISOR);
    } else {
        DFILE_LOGE(TAG, "GetRmemLevel, getsockopt SO_MEMINFO failed");
    }
#endif
    return g_rmemBufferLevel;
}

static bool EncodeBufferLevel(DFileTrans *dFileTrans, uint8_t *encodeBuff)
{
    if (dFileTrans->session == NULL) {
        DFILE_LOGE(TAG, "EncodeBufferLevel, session is NULL");
        return NSTACKX_FALSE;
    }
    if (dFileTrans->session->abmSwitchStatus == ABM_SWITCH_ON) {
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.rmemBufferLevel =
            htons((uint16_t)GetRmemLevel(dFileTrans));
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.writeBufferLevel =
            htons((uint16_t)GetWarningBufferWrite());
    }
    return NSTACKX_TRUE;
}

void EscapeFromAbm(DFileSession *session, uint32_t maxRetryListNodeCnt, uint32_t retryCount)
{
    if (session == NULL) {
        DFILE_LOGE(TAG, "session is null");
        return;
    }
    if (session->abmSwitchStatus == ABM_SWITCH_ON && (retryCount > maxRetryListNodeCnt / HALF_DIVISOR)) {
        session->abmSwitchStatus = ABM_SWITCH_OFF;
        DFILE_LOGW(TAG, "ABM_SWITCH, escape from ABM, abmSwitchStatus is set to %d", session->abmSwitchStatus);
    }
}
#endif

static int EncodeDataAckFrameNoRetry(DFileTrans *dFileTrans, uint16_t fileId, uint32_t sequenceStart, uint8_t flag)
{
    uint32_t payloadLen = 0;
    PeerInfo *peerInfo = dFileTrans->context;
    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
#ifdef ABM_SWITCH
    EscapeFromAbm(dFileTrans->session, dFileTrans->config.maxRetryListNodeCnt, dFileTrans->retryCount);
#endif
    if (peerInfo->remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION) {
        if (fileId != 0) {
            DataRetryUnit *retryUnit = &((FileDataAckFrame *)encodeBuff)->retryUnit[0];
            SetRetryUnitValue(retryUnit, htons(fileId), htonl(sequenceStart));
            payloadLen += sizeof(DataRetryUnit);
        }
        ((FileDataAckFrame *)encodeBuff)->feedback.recvFrameRate = htons((uint16_t)peerInfo->recvFrameRate);
        ((FileDataAckFrame *)encodeBuff)->feedback.curRetryCount = htonl(dFileTrans->retryCount);

        payloadLen += sizeof(DataRetryFeedback);
    } else {
        if (fileId != 0) {
            DataRetryUnit *retryUnit = &((FileDataAckFrameV2 *)encodeBuff)->retryUnit[0];
            SetRetryUnitValue(retryUnit, htons(fileId), htonl(sequenceStart));
            payloadLen += sizeof(DataRetryUnit);
        }
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.recvFrameRate =
            htons((uint16_t)peerInfo->recvFrameRate);
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.curRetryCount = htonl(dFileTrans->retryCount);

#ifdef ABM_SWITCH
        if (!EncodeBufferLevel(dFileTrans, encodeBuff)) {
            return NSTACKX_EFAILED;
        }
#endif
        payloadLen += sizeof(DataRetryFeedbackV2);
    }
    EncodeFileDataAckFrame(encodeBuff, payloadLen, flag, peerInfo->remoteDFileVersion);
    dFileTrans->sendBufferLength = DFILE_FRAME_HEADER_LEN + payloadLen;
    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void EncodeDataAckFrameNoRetryZS(DFileTrans *dFileTrans, PeerInfo *peerInfo, uint8_t flag, uint8_t *encodeBuff)
{
    uint32_t lastSeq = 0;
    uint32_t payloadLen = sizeof(DataRetryFeedbackZS);
    DataRetryFeedbackZS *f = &((FileDataAckFrameZS *)encodeBuff)->feedback;
    uint32_t maxSeq = LinkGetIntervals(peerInfo->priv, NULL, NULL, &lastSeq);

    if (InMpEscape(dFileTrans->session)) {
        f->socketIndex = peerInfo->socketIndex;
        flag |= NSTACKX_DFILE_HEADER_FRAME_ESCAPE_FLAG;
    }
    f->recvFrameRate = htons((uint16_t)peerInfo->recvFrameRate);
    f->curRetryCount = htonl(dFileTrans->retryCount);
    f->maxSequence = htonl(maxSeq);
    EncodeFileDataAckFrame(encodeBuff, payloadLen, flag, peerInfo->remoteDFileVersion);
    dFileTrans->sendBufferLength = DFILE_FRAME_HEADER_LEN + payloadLen;
    DFILE_LOGI(TAG, "socketIndex %hhu encode ACK with maxSequence %u recvFrameRate %u curRetryCount %u "
               "no retrans entries duplicate %u lastSequence %u",
               peerInfo->socketIndex, maxSeq, peerInfo->recvFrameRate, dFileTrans->retryCount,
               NSTACKX_ATOM_FETCH(&peerInfo->duplicateCount), lastSeq);
}

static int32_t HandleEncodeDataAckFrameFromRetryList(DFileTrans *dFileTrans, const PeerInfo *peerInfo,
    uint32_t *payloadLen, uint8_t *encodeBuff)
{
#ifdef ABM_SWITCH
    EscapeFromAbm(dFileTrans->session, dFileTrans->config.maxRetryListNodeCnt, dFileTrans->retryCount);
#endif
    if (peerInfo->remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION) {
        ((FileDataAckFrame *)encodeBuff)->feedback.recvFrameRate = htons((uint16_t)peerInfo->recvFrameRate);
        ((FileDataAckFrame *)encodeBuff)->feedback.curRetryCount = htonl(peerInfo->allDtransRetryCount);
        *payloadLen += sizeof(DataRetryFeedback);
    } else {
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.recvFrameRate =
            htons((uint16_t)peerInfo->recvFrameRate);
        ((FileDataAckFrameV2 *)encodeBuff)->feedback.curRetryCount = htonl(peerInfo->allDtransRetryCount);
#ifdef ABM_SWITCH
        if (!EncodeBufferLevel(dFileTrans, encodeBuff)) {
            return NSTACKX_EFAILED;
        }
#endif
        *payloadLen += sizeof(DataRetryFeedbackV2);
    }
    EncodeFileDataAckFrame(encodeBuff, *payloadLen, 0, peerInfo->remoteDFileVersion);
    dFileTrans->sendBufferLength = DFILE_FRAME_HEADER_LEN + *payloadLen;
    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void HandleBufferLength(uint16_t encodeLen, size_t *bufferLength, uint32_t remoteDFileVersion)
{
    if (remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION) {
        *bufferLength = encodeLen - sizeof(FileDataAckFrame);
    } else {
        *bufferLength = encodeLen - sizeof(FileDataAckFrameV2);
    }
}

static void SetRetryUnit(const PeerInfo *peerInfo, uint8_t *buffer, uint32_t i, const RetryNode *node)
{
    DataRetryUnit *retryUnit = NULL;
    if (peerInfo->remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION) {
        retryUnit = &((FileDataAckFrame *)buffer)->retryUnit[i];
    } else {
        retryUnit = &((FileDataAckFrameV2 *)buffer)->retryUnit[i];
    }
    SetRetryUnitValue(retryUnit, htons(node->retryUnit.fileId), htonl(node->retryUnit.blockSequence));
}

static void UpdateAllTransRetryCount(DFileSession *session, PeerInfo *peerInfo)
{
    List *pos = NULL;
    DFileTrans *trans = NULL;
    uint32_t allRetryCount = 0;
    LIST_FOR_EACH(pos, &session->dFileTransChain) { /* for client , only one peer */
        trans = (DFileTrans *)pos;
        allRetryCount += trans->retryCount;
    }
    peerInfo->allDtransRetryCount = allRetryCount;
}

static int32_t EncodeDataAckFrameFromRetryListNR(DFileTrans *dFileTrans, uint8_t *encodeBuff, uint32_t retryCount)
{
    PeerInfo *peerInfo = dFileTrans->context;
    uint32_t payloadLen = 0;
    RetryNode *node = NULL;
    List *pos = NULL;
    uint32_t j = 0;
    for (pos = (dFileTrans->retryPointer)->next; pos != (&dFileTrans->retryList); pos = pos->next) {
        if (j >= retryCount) {
            break;
        }
        node = (RetryNode *)pos;
        if (node->isRetrySend == 1) {
            continue;
        }
        SetRetryUnit(peerInfo, encodeBuff, j, node);
        node->isRetrySend = 1;
        dFileTrans->allRetrySendCount++;
        payloadLen += sizeof(DataRetryUnit);
        j++;
    }
    List *temp = NULL;
    if (pos == (&dFileTrans->retryList)) {
        LIST_FOR_EACH(temp, &dFileTrans->retryList) {
            node = (RetryNode *)temp;
            node->isRetrySend = 0;
        }
    }
    dFileTrans->retryPointer = pos;
    UpdateAllTransRetryCount(dFileTrans->session, peerInfo);
    if (HandleEncodeDataAckFrameFromRetryList(dFileTrans, peerInfo, &payloadLen, encodeBuff) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    return (int32_t)j;
}

static bool EncodeDataAckFrameFromRetryList(DFileTrans *dFileTrans, bool *isEncodeFail)
{
    size_t bufferLength;
    PeerInfo *peerInfo = dFileTrans->context;
    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    HandleBufferLength(encodeLen, &bufferLength, peerInfo->remoteDFileVersion);
    uint32_t payloadLen = 0;
    RetryNode *node = NULL;
    List *p = NULL;
    struct timespec now;
    ClockGetTime(CLOCK_MONOTONIC, &now);
    bool isFinished = NSTACKX_FALSE;
    uint32_t retryCount = (uint32_t)(bufferLength / sizeof(DataRetryUnit));
    uint32_t i = 0;
    for (p = (dFileTrans->retryPointer)->next; p != (&dFileTrans->retryList); p = p->next) {
        if (i >= retryCount) {
            break;
        }
        node = (RetryNode *)p;
        if (node->isRetrySend == 1) {
            continue;
        }
        uint32_t spendTime = GetTimeDiffMs(&now, &node->startTs);
        if ((dFileTrans->shouldSendAckDividor == NSTACKX_SEND_ACK_PER_THREE_RECYCLE) &&
            (spendTime < dFileTrans->ackInterval)) {
            isFinished = NSTACKX_TRUE;
            break;
        }
        SetRetryUnit(peerInfo, encodeBuff, i, node);
        node->isRetrySend = 1;
        dFileTrans->allRetrySendCount++;
        payloadLen += sizeof(DataRetryUnit);
        i++;
    }
    List *pos = NULL;
    if (p == (&dFileTrans->retryList)) {
        LIST_FOR_EACH(pos, &dFileTrans->retryList) {
            node = (RetryNode *)pos;
            node->isRetrySend = 0;
        }
    }
    dFileTrans->retryPointer = p;
    UpdateAllTransRetryCount(dFileTrans->session, peerInfo);
    if (HandleEncodeDataAckFrameFromRetryList(dFileTrans, peerInfo, &payloadLen, encodeBuff) != NSTACKX_EOK) {
        *isEncodeFail = NSTACKX_TRUE;
        return NSTACKX_FALSE;
    }
    return isFinished;
}

static uint32_t EncodeDataAckFrameFromRetryListZS(DFileTrans *dFileTrans, PeerInfo *peerInfo,
                                                  LinkSeqInterval *interval, uint32_t nr, uint32_t maxSeq)
{
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    uint32_t maxCnt = (uint32_t)((encodeLen - sizeof(FileDataAckFrameZS)) / sizeof(DataRetryUnitZS));
    uint32_t payloadLen = sizeof(DataRetryFeedbackZS);
    DataRetryUnitZS *dest = ((FileDataAckFrameZS *)encodeBuff)->linkSequence;
    DataRetryFeedbackZS *f = &((FileDataAckFrameZS *)encodeBuff)->feedback;
    uint8_t flag = 0;

    peerInfo->allDtransRetryCount = 0;
    if (interval == NULL) {
        DFILE_LOGE(TAG, "LinkGetIntervals failed! send ACK without retrans entries");
        goto L_OUT;
    }
    if (nr > maxCnt) {
        nr = maxCnt;
    }
    for (uint32_t i = 0; i < nr; i++) {
        dest[i].start = htonl(interval[i].start);
        dest[i].count = htonl(interval[i].count);
    }
    payloadLen += nr * sizeof(LinkSeqInterval);
    peerInfo->allDtransRetryCount += nr;
L_OUT:
    if (InMpEscape(dFileTrans->session)) {
        f->socketIndex = peerInfo->socketIndex;
        flag |= NSTACKX_DFILE_HEADER_FRAME_ESCAPE_FLAG;
    }
    f->recvFrameRate = htons((uint16_t)peerInfo->recvFrameRate);
    f->curRetryCount = htonl(peerInfo->allDtransRetryCount);
    f->maxSequence = htonl(maxSeq);
    EncodeFileDataAckFrame(encodeBuff, payloadLen, flag, peerInfo->remoteDFileVersion);
    dFileTrans->sendBufferLength = DFILE_FRAME_HEADER_LEN + payloadLen;
    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return 0;
    }
    DFILE_LOGI(TAG, "socketIndex %hhu encode ACK with maxSequence %u recvFrameRate %u curRetryCount %u "
               "intervals %u duplicate %u",
               peerInfo->socketIndex, maxSeq, peerInfo->recvFrameRate, peerInfo->allDtransRetryCount,
               nr, NSTACKX_ATOM_FETCH(&peerInfo->duplicateCount));
    return nr;
}

static int32_t SendEncodeRetransFileFrame(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    uint16_t fileId = dFileTrans->lastFileDataRecvFileId;
    uint32_t sequenceStart = dFileTrans->lastFileDataSequence + 1;
    (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
    int32_t ret;
    uint32_t sequenceEnd = 0;
    struct iovec iov;
    if (fileId != 0) {
        ret = FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, fileId, &sequenceEnd);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "FileManagerGetLastSequence failed! ret %d", ret);
            return ret;
        }
    }
    if ((fileId == 0) || (dFileTrans->lastFileDataSequence == sequenceEnd)) {
        /* do not need to consider if last fileId is equal fileIdEnd, because it should be less than fileIdEnd */
        fileId++;
        sequenceStart = 0;
    }

    DFILE_LOGI(TAG, "RetransFile transId %u, fileId %u sequenceStart %u sequenceEnd %u",
               dFileTrans->transId, fileId, sequenceStart, sequenceEnd);
    if (EncodeDataAckFrameNoRetry(dFileTrans, fileId,
        sequenceStart, NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "EncodeDataAckFrameNoRetry failed");
            *nextState = STATE_RECEIVE_FILE_FAIL;
            return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "transId %u, retryCount %u last fileId %u seq %u allRetrySendCount is %u allRetryCount %u "
               "recev %llu all %llu recvblocklist full times %llu not insert count %u totalSend %llu totalRecv %llu",
               dFileTrans->transId, dFileTrans->retryCount, dFileTrans->lastFileDataRecvFileId,
               dFileTrans->lastFileDataSequence, dFileTrans->allRetrySendCount, dFileTrans->allRetryCount,
               dFileTrans->receivedDataFrameCnt, dFileTrans->totalDataFrameCnt, dFileTrans->recvBlockListFullTimes,
               dFileTrans->notInsertCount, NSTACKX_ATOM_FETCH(&(dFileTrans->session->totalSendBlocks)),
               NSTACKX_ATOM_FETCH(&(dFileTrans->session->totalRecvBlocks)));

    iov.iov_base = dFileTrans->sendBuffer;
    iov.iov_len = dFileTrans->sendBufferLength;
    ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
    return ret;
}

static uint32_t GetCurrentPeerTransCount(const DFileTrans *dFileTrans)
{
    if (dFileTrans == NULL) {
        return 0;
    }

    PeerInfo *peer = (PeerInfo *)dFileTrans->context;
    if (peer != NULL) {
        return peer->currentTransCount;
    }

    return 0;
}

static int32_t SendDataAckRetransFile(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    uint16_t fileId = dFileTrans->lastFileDataRecvFileId;
    uint16_t fileIdEnd = FileListGetNum(dFileTrans->fileList);
    uint32_t sequence = dFileTrans->lastFileDataSequence;

    if (dFileTrans->fileManager->recvListOverIo) {
        return NSTACKX_EOK;
    }

    if (fileIdEnd == 0) {
        DFILE_LOGI(TAG, "fileIdEnd is 0");
        return NSTACKX_EOK;
    }
    if (fileId != dFileTrans->prefileId || sequence != dFileTrans->preSequence ||
        (!CapsAlgNoRate(dFileTrans->session) && dFileTrans->retryCount > RETRANS_FILE_MIN_RETRY_COUNT)) {
        dFileTrans->prefileId = fileId;
        dFileTrans->preSequence = sequence;
        return NSTACKX_EOK;
    }

    if (dFileTrans->retryCount > 0 && fileId == dFileTrans->haveRetransFilefileId &&
        sequence == dFileTrans->haveRetransFilepreSequence) {
        return NSTACKX_EOK;
    }

    if (CapsAlgNoRate(dFileTrans->session) && dFileTrans->recvCount <= dFileTrans->retryCountPerAckNoRate) {
        // if recvcount < retry count, there is no data frame in sequence, might loss last packets,
        // try to retrans data frame
        dFileTrans->retransFileFlag = NSTACKX_TRUE;
    }

    if (!dFileTrans->retransFileFlag && dFileTrans->recvCount > 0) {
        return NSTACKX_EOK;
    }

    dFileTrans->haveRetransFilefileId = fileId;
    dFileTrans->haveRetransFilepreSequence = sequence;
    uint32_t sequenceEnd = 0;
    int32_t ret = FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, fileIdEnd, &sequenceEnd);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "FileManagerGetLastSequence failed! ret %d", ret);
        return ret;
    }
    if (fileId == fileIdEnd && sequence == sequenceEnd) {
        return NSTACKX_EOK;
    }

    dFileTrans->sendRetransFileCount++;
    if (dFileTrans->sendRetransFileCount < GetCurrentPeerTransCount(dFileTrans) &&
        dFileTrans->sendRetransFileCount < NSTACKX_FILE_MANAGER_THREAD_NUM) {
        return NSTACKX_EOK;
    }
    dFileTrans->sendRetransFileCount = 0;
    return SendEncodeRetransFileFrame(dFileTrans, nextState);
}

uint32_t GetRecvListWindowSize(const FileManager *fileManager)
{
    double value;

    value = (fileManager->iowMaxRate * DFILE_KILOBYTES / NSTACKX_MILLI_TICKS) * NSTACKX_ACK_INTERVAL
        * FILE_RECV_LIST_BACK_PRESSURE_THRESHOLD;

    return (uint32_t)value;
}

uint32_t GetBlockFrameSize(const FileManager *fileManager)
{
    return sizeof(BlockFrame) + fileManager->maxFrameLength;
}

static int32_t CheckBackPressureStatus(DFileTrans *dFileTrans)
{
    uint32_t blockFrameSize = GetBlockFrameSize(dFileTrans->fileManager);
    PeerInfo *peerInfo = (PeerInfo *)(dFileTrans->context);
    DFileSession *session = dFileTrans->session;
    uint32_t mainloopListSize, ioListSize;

    if (session->inboundQueueSize * dFileTrans->fileManager->maxFrameLength > FILE_RECV_LIST_MAX_MEM) {
        dFileTrans->fileManager->recvListOverIo = 1;
        DFILE_LOGI(TAG, "send press frame, inboundQueueSize %llu, maxFrameSize %u",
            session->inboundQueueSize, session->maxFrameSize);
        return NSTACKX_EOK;
    }

    if (dFileTrans->ioWriteStart == NSTACKX_FALSE && dFileTrans->fileManager->iowCount != 0) {
        dFileTrans->ioWriteStart = NSTACKX_TRUE;
    }
    if (dFileTrans->ioWriteStart == NSTACKX_FALSE) {
        return NSTACKX_EFAILED;
    }

    if (GetFileBlockListSize(&dFileTrans->fileManager->taskList, &mainloopListSize, &ioListSize) != NSTACKX_EOK) {
        dFileTrans->fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(dFileTrans->fileManager, FILE_MANAGER_INNER_ERROR);
        DFILE_LOGE(TAG, "failed to get GetFileBlockListSize");
        return NSTACKX_EFAILED;
    }
    uint32_t allSize = mainloopListSize + ioListSize + session->inboundQueueSize;
    uint32_t recvListWindowSize = GetRecvListWindowSize(dFileTrans->fileManager);
    if ((allSize >= (uint32_t)(dFileTrans->fileManager->iowCount * FILE_RECV_LIST_IO_WRITE_THRESHOLD)
        || allSize >= (uint32_t)(dFileTrans->fileManager->maxRecvBlockListSize * FILE_RECV_LIST_IO_WRITE_THRESHOLD)
        || allSize * blockFrameSize >= recvListWindowSize)
        && allSize > 0) {
        dFileTrans->fileManager->recvListOverIo = 1;
    } else {
        dFileTrans->fileManager->recvListOverIo = 0;
    }

#ifndef NSTACKX_WITH_LITEOS
    DFILE_LOGI(TAG, "recvListWindowSize:%u ioMaxRate:%u RecvListMemory:%u", recvListWindowSize,
        dFileTrans->fileManager->iowMaxRate, allSize * blockFrameSize);
#endif
    if (dFileTrans->fileManager->recvListOverIo == 1) {
        DFILE_LOGI(TAG, "socket %hhu send back pressure fileManager->recvListOverIo %hhu allSize %u iowCount %llu",
            peerInfo->socketIndex, dFileTrans->fileManager->recvListOverIo, allSize, dFileTrans->fileManager->iowCount);
    }

    return NSTACKX_EOK;
}

static void SendBackPressureFrame(DFileTrans *dFileTrans)
{
    PeerInfo *peerInfo = (PeerInfo *)(dFileTrans->context);
    size_t frameLen = 0;

    if (!CapsRecvFeedback(dFileTrans->session)) {
        return;
    }
    if (CheckBackPressureStatus(dFileTrans) != NSTACKX_EOK) {
        return;
    }
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = peerInfo->session->plaintBuff;
    uint8_t *sendBuff = peerInfo->session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen = CapsEncryptCtrlMsg(peerInfo->session) ?
        (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(peerInfo->session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;

    EncodeBackPressFrame(encodeBuff, encodeLen, &frameLen, dFileTrans->fileManager->recvListOverIo);
    if (CapsEncryptCtrlMsg(peerInfo->session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, peerInfo->session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, peerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        DFILE_LOGE(TAG, "send back pressure frame failed");
    }
    if (dFileTrans->fileManager->recvListOverIo == 1) {
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    }
}

static void ShowDiagnosis(DFileTrans *dFileTrans)
{
#ifdef NSTACKX_WITH_LITEOS
#define SHOW_COUNT_MAX 10
    dFileTrans->showcount++;
    if (dFileTrans->showcount < SHOW_COUNT_MAX) {
        return;
    }
    dFileTrans->showcount = 0;
#endif
    DFILE_LOGI(TAG,
        "transId %u, retryCount %u last fileId %u seq %u allRetrySendCount is %u allRetryCount %u "
        "recev %llu all %llu recvblocklist full times %llu innerBlockList empty times %llu "
        "frameListBigCount times %llu "
        "not insert count %u totalSend %llu totalRecv %llu",
        dFileTrans->transId, dFileTrans->retryCount, dFileTrans->lastFileDataRecvFileId,
        dFileTrans->lastFileDataSequence, dFileTrans->allRetrySendCount, dFileTrans->allRetryCount,
        dFileTrans->receivedDataFrameCnt, dFileTrans->totalDataFrameCnt, dFileTrans->recvBlockListFullTimes,
        dFileTrans->innerBlockListEmptyTimes, dFileTrans->fileManager->frameListBigCount, dFileTrans->notInsertCount,
        NSTACKX_ATOM_FETCH(&(dFileTrans->session->totalSendBlocks)),
        NSTACKX_ATOM_FETCH(&(dFileTrans->session->totalRecvBlocks)));
}

static int32_t SendDataAckListEmpty(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
    if (EncodeDataAckFrameNoRetry(dFileTrans, 0, 0, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "EncodeDataAckFrameNoRetry failed");
        *nextState = STATE_RECEIVE_FILE_FAIL;
        return NSTACKX_EFAILED;
    }
    ShowDiagnosis(dFileTrans);
    struct iovec iov = {
        .iov_base = dFileTrans->sendBuffer,
        .iov_len = dFileTrans->sendBufferLength,
    };
    int32_t ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
    return ret;
}

static int32_t SendDataAckListEmptyZS(DFileTrans *dFileTrans, PeerInfo *peerInfo, DFileReceiveState *nextState)
{
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    struct iovec iov;
    DataRetryFeedbackZS *f = &((FileDataAckFrameZS *)encodeBuff)->feedback;

    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
    EncodeDataAckFrameNoRetryZS(dFileTrans, peerInfo, 0, encodeBuff);
    if (ntohl(f->maxSequence) == 1) {
        dFileTrans->sendBufferLength = 0;
        return NSTACKX_EOK;
    }
    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        *nextState = STATE_RECEIVE_FILE_FAIL;
        return NSTACKX_EFAILED;
    }
    iov.iov_base = dFileTrans->sendBuffer;
    iov.iov_len = dFileTrans->sendBufferLength;
    return SendFrame(dFileTrans, &iov, peerInfo, NULL, nextState);
}

static uint32_t GetRetrySendPageCountForNormal(DFileTrans *dFileTrans, PeerInfo *peerInfo)
{
    size_t bufferLength = dFileTrans->mtu - sizeof(FileDataAckFrame);
    uint32_t retryCountPerPacket = (uint32_t)(bufferLength / sizeof(DataRetryUnit));
    uint32_t retrySendPageCount = peerInfo->recvFrameRate * peerInfo->rateStateInterval *
                                  dFileTrans->shouldSendAckDividor / DATA_FRAME_SEND_INTERVAL_US / retryCountPerPacket;
    if (dFileTrans->shouldSendAck != 0) {
        if (peerInfo->connType == CONNECT_TYPE_P2P) {
            retrySendPageCount = NSTACKX_P2P_MIN_RETRY_PAGE_COUNT;
        } else {
            retrySendPageCount = NSTACKX_WLAN_MIN_RETRY_PAGE_COUNT;
        }
    }
    if (retrySendPageCount > dFileTrans->transRetryCount) {
        retrySendPageCount = dFileTrans->transRetryCount;
    }
    if (peerInfo->connType == CONNECT_TYPE_P2P &&
        GetElapseTime(&dFileTrans->retryAllPacketTs) > TRANSFER_ALL_RETRY_COUNT_ELAPSE_TIME) {
        if (dFileTrans->retryCount > TRANSFER_ALL_RETRY_COUNT_MIN_NUM) {
            if (dFileTrans->retryCount > TRANSFER_ALL_RETRY_COUNT_MAX_NUM) {
                retrySendPageCount =
                    dFileTrans->retryCount * SEND_RETRY_DIVISOR / ALL_RETRY_DIVISOR / retryCountPerPacket;
            } else {
                retrySendPageCount = dFileTrans->retryCount / retryCountPerPacket;
            }
            DFILE_LOGI(TAG, "send max:trans %u recvFrameRate %u retrySendPageCount %u transRetryCount %u retryCount %u",
                       dFileTrans->transId, peerInfo->recvFrameRate, retrySendPageCount, dFileTrans->transRetryCount,
                       dFileTrans->retryCount);
            ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->retryAllPacketTs);
        }
    }
    return retrySendPageCount;
}

static uint32_t GetRetrySendPageCountWithFlag(DFileTrans *dFileTrans, PeerInfo *peerInfo, int32_t flag)
{
    size_t bufferLength = dFileTrans->mtu - sizeof(FileDataAckFrame);
    uint32_t retryCountPerPacket = (uint32_t)(bufferLength / sizeof(DataRetryUnit));
    uint32_t retrySendPageCount = peerInfo->recvFrameRate * peerInfo->rateStateInterval *
                                  dFileTrans->shouldSendAckDividor / DATA_FRAME_SEND_INTERVAL_US / retryCountPerPacket;
    DFILE_LOGI(TAG, "transId %u, peerInfo->recvFrameRate %u recv retry count is %u dFileTrans->transRetryCount %u",
               dFileTrans->transId, peerInfo->recvFrameRate, retrySendPageCount, dFileTrans->transRetryCount);
    if (((uint32_t)flag & 1) != 0) {
        if (GetElapseTime(&dFileTrans->retryAllPacketTs) > TRANSFER_ALL_RETRY_COUNT_ELAPSE_TIME) {
            retrySendPageCount = dFileTrans->retryCount / retryCountPerPacket + 1;
            DFILE_LOGI(TAG, "send max:trans %u recvFrameRate %u retrySendPageCount %u transRetryCount %u retryCount %u",
                       dFileTrans->transId, peerInfo->recvFrameRate, retrySendPageCount, dFileTrans->transRetryCount,
                       dFileTrans->retryCount);
            ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->retryAllPacketTs);
        }
    }
    return retrySendPageCount;
}

static uint32_t GetRetrySendPageCount(DFileTrans *dFileTrans, int32_t flag)
{
    PeerInfo *peerInfo = dFileTrans->context;
    uint32_t retrySendPageCount;

    if (flag == 0) {
        retrySendPageCount = GetRetrySendPageCountForNormal(dFileTrans, peerInfo);
    } else {
        retrySendPageCount = GetRetrySendPageCountWithFlag(dFileTrans, peerInfo, flag);
    }

    if (peerInfo->connType == CONNECT_TYPE_P2P && retrySendPageCount < NSTACKX_P2P_MIN_RETRY_PAGE_COUNT) {
        retrySendPageCount = NSTACKX_P2P_MIN_RETRY_PAGE_COUNT;
    }
    return retrySendPageCount;
}

/*
 * Calculate retry count per ack:
 * in order to prevent repeated retransmissions,
 * the time that inflight packets are cleared must be considered, before retransmitted packets arrived.
 * we also need to consider that when retransmitted packet is received, acks are sent
 * retrycount / retrycountperack * (ackinterval / mspersec)= inflightMB(sendbuf + recvbuf) / recvrateMB ->
 * retrycountperack = retrycount * recvrateMB * ackinterval / (sendbuf + recvbuf) * mspersec
 */
static uint32_t CalculateRetryCount(DFileTrans *dFileTrans)
{
    PeerInfo *peerInfo = dFileTrans->context;
    uint32_t retryCountPerAck = dFileTrans->retryCount * peerInfo->ackInterval * peerInfo->recvCountRateMB /
        (((SOCKET_SEND_BUFFER + peerInfo->recvBufByte) / DFILE_MEGABYTES) * MSEC_TICKS_PER_SEC);
    if (retryCountPerAck == 0) {
        retryCountPerAck = MIN_RETRY_COUNT;
    }
    if (retryCountPerAck >= dFileTrans->retryCount) {
        retryCountPerAck = dFileTrans->retryCount;
    }
    return retryCountPerAck;
}

static uint32_t GetRetryCountTotal(DFileTrans *dFileTrans)
{
    uint32_t retryCountTotal;
    if (dFileTrans->recvLastFramePrint == NSTACKX_TRUE) {
        retryCountTotal = dFileTrans->retryCount; // After the last packet is received, all lists are retransmitted.
    } else {
        retryCountTotal = CalculateRetryCount(dFileTrans);
    }
    return retryCountTotal;
}

static int32_t SendDataAckFromRetryListNR(DFileTrans *dFileTrans, DFileReceiveState *nextState, int32_t flag)
{
    size_t bufferLength;
    PeerInfo *peerInfo = dFileTrans->context;
    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    HandleBufferLength(encodeLen, &bufferLength, peerInfo->remoteDFileVersion);
    uint32_t retryCountPerPage = (uint32_t)(bufferLength / sizeof(DataRetryUnit));
    uint32_t retryCountTotal = GetRetryCountTotal(dFileTrans);
    uint32_t retryPage = 0;

    if (GetElapseTime(&dFileTrans->retryAllPacketTs) < dFileTrans->retryAllListTimeNR && flag == 0 &&
        (dFileTrans->recvLastFramePrint != NSTACKX_TRUE || dFileTrans->recvCount > MIN_RETRY_COUNT)) {
        retryCountTotal = MIN_RETRY_COUNT;
    }

    dFileTrans->retryCountPerAckNoRate = retryCountTotal;
    do {
        uint32_t retryCount = (retryCountTotal < retryCountPerPage) ? retryCountTotal : retryCountPerPage;
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
        int32_t encodeCount = EncodeDataAckFrameFromRetryListNR(dFileTrans, encodeBuff, retryCount);
        if (encodeCount < 0) {
            DFILE_LOGE(TAG, "EncodeDataAckFrameFromRetryListNR failed");
            return NSTACKX_EFAILED;
        }
        struct iovec iov = {
            .iov_base = dFileTrans->sendBuffer,
            .iov_len = dFileTrans->sendBufferLength,
        };
        int32_t ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        retryCountTotal -= (uint32_t)encodeCount;
        retryPage++;
        if (retryCountTotal == 0 || (retryPage >= dFileTrans->transRetryCount && flag == 0)) {
            break;
        }
    } while (dFileTrans->retryPointer != &dFileTrans->retryList);

    if (dFileTrans->retryPointer == &dFileTrans->retryList && dFileTrans->receivedDataFrameCnt > 0) {
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->retryAllPacketTs);
        if (dFileTrans->retransFileFlag || dFileTrans->recvCount == 0 ||
            dFileTrans->recvLastFramePrint == NSTACKX_TRUE) {
            // calculate the avg speed to calculate retrans all list time
            dFileTrans->retryAllListTimeNR = dFileTrans->retryCount * GetElapseTime(&dFileTrans->startTs) /
                                             (uint32_t)dFileTrans->receivedDataFrameCnt;
        } else {
            // calculate the time for clearing inflight
            dFileTrans->retryAllListTimeNR = (SOCKET_SEND_BUFFER + peerInfo->recvBufByte) * peerInfo->ackInterval /
                                             (dFileTrans->recvCount * peerInfo->dataFrameSize);
        }
        DFILE_LOGI(TAG, "retry list clear, recvcount %u retryAllListTimeNR %u",
            dFileTrans->recvCount, dFileTrans->retryAllListTimeNR);
    }
    ShowDiagnosis(dFileTrans);
    return NSTACKX_EOK;
}

static int32_t SendDataAckFromRetryList(DFileTrans *dFileTrans, DFileReceiveState *nextState, int32_t flag)
{
    int32_t ret;
    uint32_t sendRetryPageCount = 0;
    dFileTrans->retryPointer = &dFileTrans->retryList;

    if (CapsAlgNoRate(dFileTrans->session)) {
        ret = SendDataAckFromRetryListNR(dFileTrans, nextState, flag);
        return ret;
    }

    uint32_t retrySendPageCount = GetRetrySendPageCount(dFileTrans, flag);
    bool isEncodeFail = NSTACKX_FALSE;
    do {
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
        int32_t isFinished = EncodeDataAckFrameFromRetryList(dFileTrans, &isEncodeFail);
        if (isEncodeFail) {
            DFILE_LOGE(TAG, "EncodeDataAckFrameFromRetryList failed");
            return NSTACKX_EFAILED;
        }
        struct iovec iov = {
            .iov_base = dFileTrans->sendBuffer,
            .iov_len = dFileTrans->sendBufferLength,
        };
        ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        sendRetryPageCount++;
        if (sendRetryPageCount >= retrySendPageCount || isFinished == NSTACKX_TRUE) {
            break;
        }
    } while (dFileTrans->retryPointer != &dFileTrans->retryList);
    ShowDiagnosis(dFileTrans);
    return ret;
}

static int32_t SendDataAckFromRetryListZS(DFileTrans *dFileTrans, PeerInfo *peerInfo, DFileReceiveState *nextState)
{
    int32_t ret;
    LinkSeqInterval *interval = NULL;
    LinkSeqInterval *old = NULL;
    uint32_t nr, maxSeq, sent, lastSeq;
    struct iovec iov;

    maxSeq = LinkGetIntervals(peerInfo->priv, &interval, &nr, &lastSeq);
    if (interval == NULL) {
        DFILE_LOGE(TAG, "LinkGetIntervals failed");
        return NSTACKX_EFAILED;
    }
    old = interval;
    do {
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
        (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
        sent = EncodeDataAckFrameFromRetryListZS(dFileTrans, peerInfo, interval, nr, maxSeq);
        if (sent == 0) {
            DFILE_LOGE(TAG, "EncodeDataAckFrameFromRetryListZS failed");
            *nextState = STATE_RECEIVE_FILE_FAIL;
            break;
        }
        iov.iov_base = dFileTrans->sendBuffer;
        iov.iov_len = dFileTrans->sendBufferLength;
        ret = SendFrame(dFileTrans, &iov, peerInfo, NULL, nextState);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "SendFrame failed");
            break;
        }
        interval += sent;
        nr -= sent;
    } while (nr);

    DFILE_LOGI(TAG, "socketIndex %hhu last sequence %u", peerInfo->socketIndex, lastSeq);
    free(old);
    return ret;
}

void SendFileDataAck(DFileTrans *dFileTrans, DFileReceiveState *nextState, int32_t flag)
{
    List *pos = NULL;
    PeerInfo *peerInfo = dFileTrans->context;
    int32_t ret;

    SendBackPressureFrame(dFileTrans);

    if (CapsLinkSeq(dFileTrans->session)) {
        LIST_FOR_EACH(pos, &dFileTrans->session->peerInfoChain) {
            peerInfo = (PeerInfo *)pos;
            if (!peerInfo->isValid) {
                DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
                continue;
            }
            if (!LinkHaveInterval(peerInfo->priv)) {
                ret = SendDataAckListEmptyZS(dFileTrans, peerInfo, nextState);
            } else {
                ret = SendDataAckFromRetryListZS(dFileTrans, peerInfo, nextState);
            }
            AdjustAckInterval(peerInfo);
            if (ret != NSTACKX_EOK) {
                goto L_OUT;
            }
        }
    } else {
        /**
         * Old senders have no DATA_ACK (type 5) case and would re-queue the frame at the
         * head of their inbound list, starving all following frames and deadlocking both
         * sides (see tcp_negotiate_tcp_not_encrypted_send_4M_file_swap). Old receivers
         * never send per-block ACKs over TCP either, so suppress type-5 frames for old
         * TCP peers. Local build version is intentionally not checked: only the peer's
         * version decides whether it can process the frame.
         */
        bool oldTcpPeer = CapsTcp(dFileTrans->session) && peerInfo->remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION;
        if (oldTcpPeer) {
            DFILE_LOGD(TAG, "old peer over tcp, skip sending data ack, transId %u", dFileTrans->transId);
            ret = NSTACKX_EOK;
        } else {
            if (!CapsTcp(dFileTrans->session) ||
                (dFileTrans->session->mpSingleMode != MP_SINGLE_MODE_OFF &&
                dFileTrans->oriPeerInfo && ((PeerInfo *)dFileTrans->oriPeerInfo)->socketIndex !=
                dFileTrans->session->mpSingleMode)) {
                ret = SendDataAckRetransFile(dFileTrans, nextState);
                if (ret != NSTACKX_EOK) {
                    DFILE_LOGE(TAG, "SendDataAckRetransFile failed %d", ret);
                    *nextState = STATE_RECEIVE_FILE_FAIL;
                    return;
                }
            }

            if (ListIsEmpty(&dFileTrans->retryList)) {
                ret = SendDataAckListEmpty(dFileTrans, nextState);
            } else {
                ret = SendDataAckFromRetryList(dFileTrans, nextState, flag);
            }
        }
        dFileTrans->recvCount = 0;
    }
    AdjustAckInterval(peerInfo);

L_OUT:
    if (!dFileTrans->adjustToLastFrameAckInterval && dFileTrans->ackInterval != peerInfo->ackInterval) {
        dFileTrans->ackInterval = peerInfo->ackInterval;
    }

    dFileTrans->shouldSendAck++;
    dFileTrans->shouldSendAck = dFileTrans->shouldSendAck % dFileTrans->shouldSendAckDividor;
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->heartBeatTs);
    *nextState = (ret == NSTACKX_EOK) ? STATE_RECEIVE_FILE_DATA_ONGOING : STATE_RECEIVE_FILE_FAIL;
}

/* add retry node for receiver */
static int32_t InsertRetransSingleNode(DFileTrans *dFileTrans, uint16_t fileId, uint32_t sequence)
{
    RetryNode *retryNodeArray = malloc(sizeof(RetryNode));
    if (retryNodeArray == NULL) {
        return NSTACKX_ENOMEM;
    }
    SetRetryUnitValue(&retryNodeArray->retryUnit, fileId, sequence);
    retryNodeArray->isRetrySend = 0;

    ClockGetTime(CLOCK_MONOTONIC, &retryNodeArray->startTs);
    ListInsertTail(&dFileTrans->retryList, &retryNodeArray->list);

    dFileTrans->retryCount++;
    dFileTrans->allRetryCount++;
    return NSTACKX_EOK;
}

static int32_t InsertRetransFileNode(DFileTrans *dFileTrans, uint16_t fileId,
                                     uint32_t sequenceStart, uint32_t sequenceEnd)
{
    for (uint32_t i = sequenceStart; i < sequenceEnd; i++) {
        int32_t ret = InsertRetransSingleNode(dFileTrans, fileId, i);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    return NSTACKX_EOK;
}

static int32_t InsertRetransMultiFileNodes(DFileTrans *dFileTrans, uint16_t lastFileId, uint16_t newFileId,
                                           uint32_t sequenceStart, uint32_t newSequenceEnd)
{
    uint32_t sequenceEnd;
    int32_t ret = NSTACKX_EOK;

    if (FileListGetFileSize(dFileTrans->fileList, lastFileId) > 0) {
        if (FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, lastFileId,
            &sequenceEnd) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        ret = InsertRetransFileNode(dFileTrans, lastFileId, sequenceStart, sequenceEnd + 1);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }

    for (uint16_t j = lastFileId + 1; j < newFileId; j++) {
        if (FileListGetFileSize(dFileTrans->fileList, j) == 0) {
            continue;
        }
        if  (dFileTrans->fileList->list[j - 1].flags & NSTACKX_FLAGS_FILE_RECEIVE_FAIL) {
            DFILE_LOGI(TAG, "Skip reset file");
            continue;
        }
        if (FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, j,
            &sequenceEnd) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }

        ret = InsertRetransFileNode(dFileTrans, j, 0, sequenceEnd + 1);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }

    if (newSequenceEnd) {
        ret = InsertRetransFileNode(dFileTrans, newFileId, 0, newSequenceEnd);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    return ret;
}

static int32_t DetectRetryListOverflow(DFileTrans *dFileTrans, uint16_t lastFileId, uint16_t newFileId,
                                       uint32_t sequenceStart, uint32_t newSequenceEnd)
{
    uint32_t leftRetryNum = dFileTrans->config.maxRetryListNodeCnt - dFileTrans->retryCount;
    uint32_t needRetryNum = 0;
    uint32_t sequenceEnd;

    if (newFileId == lastFileId) {
        needRetryNum = newSequenceEnd - sequenceStart;
        if (needRetryNum > leftRetryNum) {
            return NSTACKX_OVERFLOW;
        }
    } else {
        if (FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, lastFileId,
            &sequenceEnd) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        needRetryNum += sequenceEnd + 1 - sequenceStart;
        if (needRetryNum > leftRetryNum) {
            return NSTACKX_OVERFLOW;
        }
        for (uint16_t j = lastFileId + 1; j < newFileId; j++) {
            if (FileListGetFileSize(dFileTrans->fileList, j) == 0) {
                continue;
            }
            if (FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, j,
                &sequenceEnd) != NSTACKX_EOK) {
                return NSTACKX_EFAILED;
            }
            needRetryNum += sequenceEnd + 1;
            if (needRetryNum > leftRetryNum) {
                return NSTACKX_OVERFLOW;
            }
        }
        if (newSequenceEnd) {
            if (FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, newFileId,
                &sequenceEnd) != NSTACKX_EOK) {
                return NSTACKX_EFAILED;
            }
            if (newSequenceEnd > sequenceEnd) {
                return NSTACKX_EFAILED;
            }
            needRetryNum += newSequenceEnd;
            if (needRetryNum > leftRetryNum) {
                return NSTACKX_OVERFLOW;
            }
        }
    }
    return NSTACKX_EOK;
}

static int32_t InsertRetransNodes(DFileTrans *dFileTrans, uint16_t lastFileId, uint16_t newFileId,
                                  uint32_t sequenceStart, uint32_t newSequenceEnd)
{
    DFileReceiveState nextState;

    if (dFileTrans->retryCount > dFileTrans->config.maxRetryListNodeCnt) {
        DFILE_LOGE(TAG, "retry list error");
        return NSTACKX_EFAILED;
    }
    int32_t ret = DetectRetryListOverflow(dFileTrans, lastFileId, newFileId, sequenceStart, newSequenceEnd);
    if (ret != NSTACKX_EOK) {
        if ((ret == NSTACKX_OVERFLOW) && (dFileTrans->retransFileFlag == NSTACKX_FALSE) &&
            ListIsEmpty(&dFileTrans->retryList)) {
            DFILE_LOGE(TAG, "retry list overflow");
            dFileTrans->retransFileFlag = NSTACKX_TRUE;
            if (SendDataAckRetransFile(dFileTrans, &nextState) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "retry list overflow and send RetransFile failed");
            }
        }
        return ret;
    }
    if (newFileId == lastFileId) {
        ret = InsertRetransFileNode(dFileTrans, lastFileId, sequenceStart, newSequenceEnd);
    } else {
        ret = InsertRetransMultiFileNodes(dFileTrans, lastFileId, newFileId, sequenceStart, newSequenceEnd);
    }
    return ret;
}

static int32_t DeleteRetransNode(DFileTrans *dFileTrans, uint16_t fileId, uint32_t sequence)
{
    List *p = NULL;
    List *tmp = NULL;
    int32_t ret = NSTACKX_NOEXIST;

    if (ListIsEmpty(&dFileTrans->retryList)) {
        return NSTACKX_NOEXIST;
    }

    LIST_FOR_EACH_SAFE(p, tmp, &dFileTrans->retryList) {
        RetryNode *tmpRetryNode = (RetryNode *)p;
        if (tmpRetryNode->retryUnit.fileId == fileId) {
            if (tmpRetryNode->retryUnit.blockSequence == sequence) {
                ListRemoveNode(p);
                free(tmpRetryNode);
                dFileTrans->retryCount--;
                ret = NSTACKX_EOK;
                break;
            } else if (tmpRetryNode->retryUnit.blockSequence > sequence) {
                break;
            }
        } else if (tmpRetryNode->retryUnit.fileId > fileId) {
            break;
        }
    }

    return ret;
}

static int32_t RetransFirstFile(DFileTrans *dFileTrans, uint16_t fileId, uint32_t blockSequence)
{
    DFILE_LOGI(TAG, "transId %hu, last fileId 0, new fileId %hu new blockSequence %u",
               dFileTrans->transId, fileId, blockSequence);
    if (fileId > 1 || blockSequence > 0) {
        int32_t ret = InsertRetransNodes(dFileTrans, 1, fileId, 0, blockSequence);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }

    dFileTrans->lastFileDataRecvFileId = fileId; /* the first file id */
    dFileTrans->lastFileDataSequence = blockSequence;

    return NSTACKX_EOK;
}

static int32_t RetransCurrentFile(DFileTrans *dFileTrans, uint16_t fileId, uint32_t blockSequence, int32_t *action)
{
    int32_t ret = NSTACKX_EOK;
    uint32_t lastSequence = dFileTrans->lastFileDataSequence;
    if (blockSequence == lastSequence + 1) { /* block sequence is continuous */
        dFileTrans->lastFileDataSequence = blockSequence;
    } else if (blockSequence > lastSequence + 1) {
        /* new block sequence is greater than old, need to insert retrans structure */
        ret = InsertRetransNodes(dFileTrans, fileId, fileId, lastSequence + 1, blockSequence);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        dFileTrans->lastFileDataSequence = blockSequence;
    } else { /* new block sequence is less than old, need to delete retrans structure */
        ret = DeleteRetransNode(dFileTrans, fileId, blockSequence);
        if (ret == NSTACKX_EOK) {
            *action = FRAME_INSERT_HEAD;
        } else {
            *action = FRAME_NOT_INSERT;
        }
    }

    return ret;
}

static int32_t RetransNewFile(DFileTrans *dFileTrans, uint16_t fileId, uint32_t blockSequence)
{
    int32_t ret;
    uint16_t lastFileId = dFileTrans->lastFileDataRecvFileId;

    if (FileListGetLastBlockReceived(dFileTrans->fileList, lastFileId) == 0) {
        /* not receive the last packet for last fileID  */
        ret = InsertRetransNodes(dFileTrans, lastFileId, fileId, dFileTrans->lastFileDataSequence + 1, blockSequence);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    } else {
        ret = InsertRetransNodes(dFileTrans, lastFileId + 1, fileId, 0, blockSequence);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    dFileTrans->lastFileDataRecvFileId = fileId;
    dFileTrans->lastFileDataSequence = blockSequence;

    return NSTACKX_EOK;
}

static int32_t RetransOldFile(DFileTrans *dFileTrans, uint16_t fileId, uint32_t blockSequence, int32_t *action)
{
    int32_t ret = DeleteRetransNode(dFileTrans, fileId, blockSequence);
    if (ret == NSTACKX_EOK) {
        *action = FRAME_INSERT_HEAD;
    } else {
        *action = FRAME_NOT_INSERT;
    }
    return ret;
}

static int32_t HandleLinkSeq(DFileTrans *dFileTrans, FileDataFrameZS *dataFrame)
{
    PeerInfo *peerInfo = dFileTrans->context;
    uint32_t seq = ntohl(dataFrame->linkSequence);

    return LinkReceiveFrame(peerInfo->priv, seq);
}

int32_t HandleRetransFileData(DFileTrans *dFileTrans, FileDataFrame *dataFrame)
{
    int32_t ret;
    dFileTrans->idleTimeoutCnt = 0;
    dFileTrans->timeout = dFileTrans->config.initialRecvIdleTimeout;

    uint16_t fileId = ntohs(dataFrame->fileId);
    if (fileId == 0) { /* fileid start from 1 */
        DFILE_LOGE(TAG, "tarnsId %u: fileId is 0", dFileTrans->transId);
        return NSTACKX_EFAILED;
    }
    if (CapsLinkSeq(dFileTrans->session)) {
        return HandleLinkSeq(dFileTrans, (FileDataFrameZS *)(void *)dataFrame);
    }

    uint32_t blockSequence = ntohl(dataFrame->blockSequence);
    int32_t action = FRAME_INSERT_TAIL;
    uint16_t lastFileId = dFileTrans->lastFileDataRecvFileId;

    if (lastFileId == 0) {
        ret = RetransFirstFile(dFileTrans, fileId, blockSequence);
    } else if (lastFileId == fileId) {
        ret = RetransCurrentFile(dFileTrans, fileId, blockSequence, &action);
    } else if (lastFileId < fileId) { /* receive the new file id */
        ret = RetransNewFile(dFileTrans, fileId, blockSequence);
    } else { /* receive the old file id */
        ret = RetransOldFile(dFileTrans, fileId, blockSequence, &action);
    }
    if (action == FRAME_NOT_INSERT) {
        dFileTrans->notInsertCount++;
    }
    if (ret == NSTACKX_EOK) {
        dFileTrans->retransFileFlag = NSTACKX_FALSE;
    }
    return ret;
}

typedef struct {
    DFileSession *session;
    uint16_t fileId;
    uint16_t transId;
    uint32_t blockSequence;
    uint32_t ioError;
} DFilePostTransRetryNodeCtx;

typedef struct {
    DFileSession *session;
    uint16_t fileId;
    uint16_t transId;
    uint32_t linkSequence;
    uint32_t socketIndex;
} DFilePostTransRetryNodeCtxZS;

static void PostTransAddRetryNode(void *arg)
{
    List *p = NULL;
    DFilePostTransRetryNodeCtx *ctx = (DFilePostTransRetryNodeCtx *)arg;
    DFileTrans *dFileTrans = GetTransById(ctx->session, ctx->transId);
    if (dFileTrans == NULL) {
        free(ctx);
        return;
    }

    if (ctx->ioError) {
        dFileTrans->receivedDataFrameCnt--;
    }

    LIST_FOR_EACH(p, &dFileTrans->retryList) {
        RetryNode *node = (RetryNode *)p;
        if (node->retryUnit.fileId == ctx->fileId &&
            node->retryUnit.blockSequence == ctx->blockSequence) {
            free(ctx);
            return;
        }
    }

    int ret = InsertRetransSingleNode(dFileTrans, ctx->fileId, ctx->blockSequence);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "transId %u insert fileId %u, seq %u failed",
            dFileTrans->transId, ctx->fileId, ctx->blockSequence);
    }
    DFILE_LOGE(TAG, "retryList add transId %u insert fileId %u, seq %u",
        dFileTrans->transId, ctx->fileId, ctx->blockSequence);
    free(ctx);
    return;
}

void NotifyTransAddRetryNode(DFileSession *session, const DFileFrame *frame, uint32_t ioError)
{
    if (frame->header.type != NSTACKX_DFILE_FILE_DATA_FRAME) {
        return;
    }

    DFilePostTransRetryNodeCtx *ctx = calloc(1, sizeof(DFilePostTransRetryNodeCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        return;
    }
    FileDataFrame *data = (FileDataFrame *)frame;
    ctx->session = session;
    ctx->transId = ntohs(data->header.transId);
    ctx->fileId = ntohs(data->fileId);
    ctx->blockSequence = ntohl(data->blockSequence);
    ctx->ioError = ioError;
    if (PostEvent(&session->eventNodeChain, session->epollfd, PostTransAddRetryNode, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post event failed");
        free(ctx);
        return;
    }
}

static void PostTransAddRetryNodeZS(void *arg)
{
    PeerInfo *peerInfo = NULL;
    DFilePostTransRetryNodeCtxZS *ctx = (DFilePostTransRetryNodeCtxZS *)arg;
    DFileTrans *dFileTrans = GetTransById(ctx->session, ctx->transId);
    if (dFileTrans == NULL) {
        free(ctx);
        return;
    }

    dFileTrans->receivedDataFrameCnt--;

    peerInfo = GetPeerInfoBySocketIndex(ctx->socketIndex, ctx->session);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can not find peerInfo by socket index %u", ctx->socketIndex);
        free(ctx);
        return;
    }

    DeleteSeqInRbtree(peerInfo->priv, ctx->linkSequence);

    DFILE_LOGE(TAG, "link sequence transId %u insert fileId %u, link seq %u socket %u",
        dFileTrans->transId, ctx->fileId, ctx->linkSequence, ctx->socketIndex);
    free(ctx);
    return;
}

void NotifyTransAddRetryNodeZS(DFileSession *session, const DFileFrame *frame, uint8_t socketIndex)
{
    if (frame->header.type != NSTACKX_DFILE_FILE_DATA_FRAME) {
        return;
    }

    DFilePostTransRetryNodeCtxZS *ctx = calloc(1, sizeof(DFilePostTransRetryNodeCtxZS));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        return;
    }
    FileDataFrameZS *data = (FileDataFrameZS *)frame;
    ctx->session = session;
    ctx->transId = ntohs(data->header.transId);
    ctx->fileId = ntohs(data->fileId);
    ctx->linkSequence = ntohl(data->linkSequence);
    ctx->socketIndex = socketIndex;
    if (PostEvent(&session->eventNodeChain, session->epollfd, PostTransAddRetryNodeZS, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post event failed");
        free(ctx);
        return;
    }
}

static uint16_t DFileGetMTU(bool isIp6, SocketProtocol protocol)
{
    /* for udp, return NSTACKX_DEFAULT_FRAME_SIZE, for MTP, need call MTP MTU interface */
    uint16_t mtu = 0;
    if (protocol == NSTACKX_PROTOCOL_UDP) {
        mtu = isIp6 ? NSTACKX_DEFAULT_FRAME_SIZE_V6 : NSTACKX_DEFAULT_FRAME_SIZE;
    } else if (protocol == NSTACKX_PROTOCOL_MTP) {
        DFILE_LOGE(TAG, "mtp not support");
    } else if (protocol == NSTACKX_PROTOCOL_TCP) {
        mtu = isIp6 ? NSTACKX_DEFAULT_FRAME_SIZE_V6 : NSTACKX_DEFAULT_FRAME_SIZE;
    }

    return mtu;
}

PeerInfo *CreatePeerInfo(DFileSession *session, const struct sockaddr_in *dstAddr, uint16_t peerMtu,
    uint16_t connType, uint8_t socketIndex)
{
    if (socketIndex >= NSTACKX_MULTI_PATH_NUM || session->socket[socketIndex] == NULL) {
        DFILE_LOGE(TAG, "session %d socketIndex: %u is invalid or socket is NULL", session->sessionId, socketIndex);
        return NULL;
    }
    bool isIp4 = session->socket[socketIndex]->srcAddr.sin_family == AF_INET;
    if (session->peerInfoCnt >= MAX_PEERINFO_SIZE) {
        return NULL;
    }
    PeerInfo *peerInfo = calloc(1, sizeof(PeerInfo));
    if (peerInfo == NULL) {
        return NULL;
    }
    peerInfo->priv = LinkMapInit(session->sessionType);
    if (!peerInfo->priv) {
        free(peerInfo);
        return NULL;
    }
    peerInfo->session = session;
    if (isIp4) {
        peerInfo->dstAddr = *dstAddr;
    } else {
        peerInfo->dstAddr6 = *(struct sockaddr_in6 *)dstAddr;
    }
    peerInfo->connType = connType;
    peerInfo->socketIndex = socketIndex;
    peerInfo->localMtu = DFileGetMTU(!isIp4, session->protocol);
    session->peerInfoCnt++;
#ifndef NSTACKX_WITH_LITEOS
    peerInfo->gotWifiRate = 0;
#endif
    peerInfo->ackInterval = NSTACKX_INIT_ACK_INTERVAL;
    peerInfo->rateStateInterval = NSTACKX_INIT_RATE_STAT_INTERVAL;
    peerInfo->linkType = session->linkType[socketIndex];
    if (isIp4 && GetInterfaceNameByIP(session->socket[socketIndex]->srcAddr.sin_addr.s_addr,
        peerInfo->localInterfaceName, sizeof(peerInfo->localInterfaceName)) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "GetInterfaceNameByIP failed %d", errno);
    }
    if (session->isMultiPathMtp && socketIndex == 1) {
        // peerInfo for addmppath in mpv2
        peerInfo->isValid = NSTACKX_FALSE;
    } else {
        peerInfo->isValid = NSTACKX_TRUE;
    }
    if (peerMtu == 0) {
        return peerInfo;
    }
    peerInfo->mtu = peerMtu;
    peerInfo->mtuInuse = (peerInfo->localMtu < peerInfo->mtu) ? peerInfo->localMtu : peerInfo->mtu;
    uint32_t recvBufByte = 0;
    socklen_t optLen = sizeof(recvBufByte);
    if (getsockopt(session->socket[socketIndex]->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&recvBufByte, &optLen) == 0) {
        DFILE_LOGI(TAG, "peerInfo recv buf is %d bytes", recvBufByte);
    }
    peerInfo->recvBufByte = recvBufByte;
    ClockGetTime(CLOCK_MONOTONIC, &peerInfo->timeStamp);
    return peerInfo;
}

const char *GetSendStateMessage(DFileSendState state)
{
    static const char *message[] = {
        [STATE_SEND_FILE_INIT] = "send file init",
        [STATE_SEND_FILE_HEADER_ONGOING] = "send file header ongoing",
        [STATE_WAIT_FOR_FILE_HEADER_CONFIRM] = "wait for file header confirm",
        [STATE_SEND_FILE_DATA_ONGOING] = "send file data ongoing",
        [STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME] = "wait for file transfer done frame",
        [STATE_SEND_RST_FRAME] = "send reset frame",
        [STATE_SEND_FILE_TRANSFER_DONE_ACK] = "send file transfer done ack",
        [STATE_SEND_FILE_DONE] = "send file done",
        [STATE_SEND_FILE_FAIL] = "send file fail",
    };

    for (uint32_t i = 0; i < sizeof(message) / sizeof(message[0]); i++) {
        if (state == i) {
            return message[i];
        }
    }
    return "unknown";
}

const char *GetReceiveStateMessage(DFileReceiveState state)
{
    static const char *message[] = {
        [STATE_RECEIVE_FILE_INIT] = "receive file init",
        [STATE_RECEIVE_FILE_HEADER_ONGOING] = "receive file header ongoing",
        [STATE_SEND_FILE_HEADER_CONFIRM] = "send file header confirm",
        [STATE_RECEIVE_FILE_DATA_ONGOING] = "receive file data ongoing",
        [STATE_SEND_FILE_DATA_ACK] = "send file data ack",
        [STATE_SEND_FILE_TRANSFER_DONE] = "send file transfer done",
        [STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK] = "wait for file transfer done ack",
        [STATE_RECEIVE_FILE_DONE] = "receive file done",
        [STATE_RECEIVE_FILE_FAIL] = "receive file fail",
    };

    for (uint32_t i = 0; i < sizeof(message) / sizeof(message[0]); i++) {
        if (state == i) {
            return message[i];
        }
    }
    return "unknown";
}

const char *GetErrorMessage(DFileTransErrorCode errorCode)
{
    static const char *message[] = {
        [DFILE_TRANS_NO_ERROR] = "No error",
        [DFILE_TRANS_SOCKET_ERROR] = "Socket IO error",
        [DFILE_TRANS_INTERNAL_ERROR] = "Internal error",
        [DFILE_TRANS_FILE_HEADER_CONFIRM_TIMEOUT] = "Sender wait for HEADER CONFIRM frame timeout",
        [DFILE_TRANS_FILE_DATA_ACK_TIMEOUT] = "Sender wait for heart beat (DATA ACK frame) timeout",
        [DFILE_TRANS_TRANSFER_DONE_TIMEOUT] = "Sender wait for TRANSFER DONE frame timeout",
        [DFILE_TRANS_FILE_HEADER_TIMEOUT] = "Receiver wait for HEADER frame timeout (partially received)",
        [DFILE_TRANS_FILE_DATA_TIMEOUT] = "Receive file data timeout (partially received)",
        [DFILE_TRANS_TRANSFER_DONE_ACK_TIMEOUT] = "Receiver wait for TRANSFER DONE ACK frame timeout",
        [DFILE_TRANS_FILE_SEND_TASK_ERROR] = "Send task error",
        [DFILE_TRANS_FILE_RECEIVE_TASK_ERROR] = "Receive task error",
        [DFILE_TRANS_FILE_WRITE_FAIL] = "Write file list fail",
        [DFILE_TRANS_FILE_RENAME_FAIL] = "Rename file failed",
        [DFILE_TRANS_FILE_EXIST] = "File exist",
        [DFILE_TRANS_FILE_RECV_EDQUOT] = "File recv edquot",
    };

    for (uint32_t i = 0; i < sizeof(message) / sizeof(message[0]); i++) {
        if (errorCode == i) {
            return message[i];
        }
    }
    return "unknown";
}

int32_t ConvertTransError(DFileTransErrorCode errorCode)
{
    switch (errorCode) {
        case DFILE_TRANS_NO_ERROR:
            return NSTACKX_EOK;
        case DFILE_TRANS_SOCKET_ERROR:
        case DFILE_TRANS_INTERNAL_ERROR:
        case DFILE_TRANS_FILE_SEND_TASK_ERROR:
        case DFILE_TRANS_FILE_RECEIVE_TASK_ERROR:
        case DFILE_TRANS_FILE_WRITE_FAIL:
        case DFILE_TRANS_FILE_RENAME_FAIL:
            return NSTACKX_EFAILED;
        case DFILE_TRANS_FILE_HEADER_CONFIRM_TIMEOUT:
        case DFILE_TRANS_FILE_DATA_ACK_TIMEOUT:
        case DFILE_TRANS_TRANSFER_DONE_TIMEOUT:
        case DFILE_TRANS_FILE_HEADER_TIMEOUT:
        case DFILE_TRANS_FILE_DATA_TIMEOUT:
        case DFILE_TRANS_TRANSFER_DONE_ACK_TIMEOUT:
            return NSTACKX_ETIMEOUT;
        case DFILE_TRANS_FILE_EXIST:
            return NSTACKX_EEXIST;
        case DFILE_TRANS_FILE_RECV_EDQUOT:
            return NSTACKX_EDQUOT;
        case DFILE_TRANS_FILE_SIZE_ERROR:
            return NSTACKX_FILE_SIZE_ERROR;
        default:
            break;
    }

    return NSTACKX_EFAILED;
}

int32_t SendFrame(DFileTrans *dFileTrans, struct iovec *iov, PeerInfo *peerInfo,
    DFileSendState *nextSend, DFileReceiveState *nextRecv)
{
    uint8_t *frame = iov->iov_base;
    size_t frameLength = iov->iov_len;
    SetDfileFrameTransID((DFileFrame *)frame, dFileTrans->transId);
    int32_t ret = dFileTrans->writeHandle(frame, frameLength, peerInfo);
    if (ret != (int32_t)frameLength) {
        /* Data was not sent. */
        if (ret != NSTACKX_EAGAIN) {
            if (dFileTrans->isSender && nextSend != NULL) {
                *nextSend = STATE_SEND_FILE_FAIL;
            }
            if (!dFileTrans->isSender && nextRecv != NULL) {
                *nextRecv = STATE_RECEIVE_FILE_FAIL;
            }
            ret = NSTACKX_EFAILED;
            dFileTrans->errorCode = DFILE_TRANS_SOCKET_ERROR;
        }
        return ret;
    }
    return NSTACKX_EOK;
}

#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_WITH_LITEOS)
int32_t NSendFileUnix(BlockFrame *block, int tofd, int fromfd, int64_t offset, size_t count)
{
    int64_t newOffset = (int64_t)(offset + (int64_t)block->sendLen);
    int32_t ret = (int32_t)sendfile(tofd, fromfd, (off_t *)&newOffset, count - block->sendLen);
    if (ret > 0 && ret == (int32_t)(count - block->sendLen)) {
        block->sendLen = 0;
    } else if (ret > 0) {
        block->sendLen += (uint32_t)ret;
        ret =  NSTACKX_EAGAIN;
    } else if (errno == EAGAIN) {
        ret = NSTACKX_EAGAIN;
    } else {
        DFILE_LOGE(TAG, "socket send failed, ret is %d, errno %d", ret, errno);
        ret =  NSTACKX_EFAILED;
    }

    return ret;
}
#endif

void ClearTransStateList(DFileSession *session)
{
    List *tmp = NULL;
    List *pos = NULL;
    if (session == NULL || ListIsEmpty(&session->tranIdStateList.head)) {
        return;
    }

    if (PthreadMutexLock(&session->tranIdStateList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }

    LIST_FOR_EACH_SAFE(pos, tmp, &session->tranIdStateList.head) {
        TransStateNode *node = (TransStateNode *)pos;
        ListRemoveNode(&node->list);
        free(node);
        session->tranIdStateList.size--;
    }

    if (PthreadMutexUnlock(&session->tranIdStateList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    return;
}

int32_t SetTransIdState(DFileSession *session, uint16_t transId, TransIdState state)
{
    List *curFront = NULL;
    uint8_t errorFlag = NSTACKX_FALSE;
    uint8_t isPoped;

    if (session == NULL) {
        return NSTACKX_EFAILED;
    }

    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        return NSTACKX_EOK;
    }
    TransIdState curState = STATE_TRANS_INIT;
    TransStateNode *node = GetTransIdState(session, transId, &curState);
    if (node == NULL) {
        node = (TransStateNode *)calloc(1, sizeof(TransStateNode));
        if (node == NULL) {
            return NSTACKX_EFAILED;
        }
        node->transId = transId;
        node->transIdState = state;
        if (MutexListAddNode(&session->tranIdStateList, &node->list, 0) != NSTACKX_EOK) {
            free(node);
            return NSTACKX_EFAILED;
        }
        if (session->tranIdStateList.size == session->tranIdStateList.maxSize) {
            if (MutexListPopFront(&session->tranIdStateList, &curFront, &isPoped) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "Pop tranIdStateList head error");
                errorFlag = NSTACKX_TRUE;
            }
            if (isPoped) {
                TransStateNode *tmp = (TransStateNode *)curFront;
                free(tmp);
                tmp = NULL;
            }
        }
        return (errorFlag ? NSTACKX_EFAILED : NSTACKX_EOK);
    }

    if (curState == state) {
        return NSTACKX_EOK;
    }

    node->transIdState = state;
    return NSTACKX_EOK;
}

TransStateNode *GetTransIdState(DFileSession *session, uint16_t transId, TransIdState *state)
{
    List *pos = NULL;
    TransStateNode *node = NULL;
    uint8_t find = NSTACKX_FALSE;

    if (session == NULL || ListIsEmpty(&session->tranIdStateList.head))
        return NULL;

    if (PthreadMutexLock(&session->tranIdStateList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NULL;
    }
    LIST_FOR_EACH(pos, &session->tranIdStateList.head) {
        node = (TransStateNode *)pos;
        if (node->transId == transId) {
            *state = node->transIdState;
            find = NSTACKX_TRUE;
            break;
        }
    }

    if (PthreadMutexUnlock(&session->tranIdStateList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NULL;
    }
    return (find ? node : NULL);
}

int32_t IsTransIdDone(DFileSession *session, uint16_t transId)
{
    TransIdState state = STATE_TRANS_INIT;
    TransStateNode *node = NULL;

    if (session != NULL && session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        return NSTACKX_EOK;
    }
    node = GetTransIdState(session, transId, &state);
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    if (state == STATE_TRANS_DONE) {
        DFILE_LOGE(TAG, "trans %u is transfer done already", transId);
        return NSTACKX_EOK;
    }

    return NSTACKX_EFAILED;
}

void EncodeFileTransferDoneZS(DFileTrans *trans, uint8_t *buffer, size_t length,
    uint16_t *fileIdList, uint32_t fileIdNum)
{
    DFileSession *session = trans->session;
    List *cur = NULL;
    PeerInfo *peerInfo = NULL;
    uint32_t i;
    uint32_t maxIdNum;
    uint16_t payloadLength;
    FileTransferDoneFrameZS *frame = (FileTransferDoneFrameZS *)buffer;

    maxIdNum = (uint32_t)((length - sizeof(FileTransferDoneFrameZS)) / sizeof(uint16_t));
    if (maxIdNum > fileIdNum) {
        maxIdNum = fileIdNum;
    }

    for (i = 0; i < maxIdNum; i++) {
        frame->fileId[i] = htons(fileIdList[i]);
    }

    LIST_FOR_EACH(cur, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)cur;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        frame->maxSequence[peerInfo->socketIndex] = htonl(LinkGetIntervals(peerInfo->priv, NULL, NULL, NULL));
    }

    frame->header.type = NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME;

    payloadLength = (uint16_t)(maxIdNum * sizeof(uint16_t) + sizeof(frame->maxSequence));
    frame->header.length = htons(payloadLength);

    trans->sendBufferLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    DFILE_LOGI(TAG, "maxSequence[0] %u maxSequence[1] %u maxIdNum %u",
               ntohl(frame->maxSequence[0]), ntohl(frame->maxSequence[1]), maxIdNum);
}

static inline void HandleTransferDoneZS(PeerInfo *peerInfo, uint32_t maxSeq)
{
    if (peerInfo == NULL || maxSeq == 0) {
        DFILE_LOGE(TAG, "parameters error");
        return;
    }

    LinkEraseSeqUntil(peerInfo->priv, maxSeq);
    if (maxSeq != peerInfo->lastMaxSeq) {
        peerInfo->lastMaxSeq = maxSeq;
        peerInfo->lastTimes = 0;
    }
}

int32_t DecodeFileTransferDoneZS(DFileTrans *trans, FileTransferDoneFrameZS *frame)
{
    DFileSession *session = trans->session;
    uint32_t i, fileIdNum;
    uint16_t fileId;
    FileList *fileList = trans->fileList;
    uint16_t length = ntohs(frame->header.length) - sizeof(frame->maxSequence);
    if (length == 0 || length % sizeof(uint16_t) != 0) {
        return NSTACKX_EFAILED;
    }
    fileIdNum = length / sizeof(uint16_t);

    DFILE_LOGI(TAG, "transId %u frame maxIdNum %u local maxIdNum %u maxSequence[0] %u maxSequence[1] %u",
               ntohs(frame->header.transId), fileIdNum, FileListGetNum(fileList),
               ntohl(frame->maxSequence[0]), ntohl(frame->maxSequence[1]));
    for (i = 0; i < fileIdNum; i++) {
        fileId = ntohs(frame->fileId[i]);
        if (fileId == 0 || fileId > FileListGetNum(fileList)) {
            continue;
        }
        FileListSetFileSendSuccess(fileList, fileId);
    }

    HandleTransferDoneZS(GetPeerInfoBySocketIndex(0, session), ntohl(frame->maxSequence[0]));
    if (session->isMultiPath) {
        HandleTransferDoneZS(GetPeerInfoBySocketIndex(1, session), ntohl(frame->maxSequence[1]));
    }
    return NSTACKX_EOK;
}

uint64_t DFileTransGetTotalBytes(const DFileTrans *dFileTrans)
{
    if (dFileTrans == NULL) {
        return 0;
    }
    return GetFilesTotalBytes(dFileTrans->fileList);
}

int32_t DFileTransSetMtu(DFileTrans *dFileTrans, uint16_t mtu)
{
    if (mtu <= offsetof(FileDataFrame, blockPayload) || mtu > dFileTrans->session->maxFrameSize) {
        DFILE_LOGE(TAG, "mtu %hu min %d max %d", mtu, offsetof(FileDataFrame, blockPayload),
                   dFileTrans->session->maxFrameSize);
        return NSTACKX_EINVAL;
    }

    if (dFileTrans->mtu == mtu) {
        return NSTACKX_EOK;
    }

    dFileTrans->mtu = mtu;
    return NSTACKX_EOK;
}
