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

#include "nstackx_dfile_send.h"

#include "nstackx_congestion.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_netlink.h"
#include "nstackx_dfile_session.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_link_seq.h"
#include "nstackx_dfile_log.h"
#include "nstackx_socket.h"
#include "securec.h"

#define TAG "nStackXDFile"

#define WAIT_DATA_FRAME_WAIT_US            5 /* Spend 5us to read one file data frame. */

#define MAX_NR_IOVCNT       20
#define MAX_UDP_PAYLOAD     65507

#define MBPS_TIMES 8
#define MB_TO_BYTE_TIMES (1024 * 1024)
#define DFILE_AVERAGE 2

static inline int32_t MinOfTwo(int32_t a, int32_t b)
{
    return (a < b) ? a : b;
}

static inline uint32_t GetIovListSize(void)
{
    // updated this value from 40 to 20 now
    return  MAX_NR_IOVCNT;
}

static int32_t AllocIovList(List *head)
{
    uint32_t size = GetIovListSize();
    IovList *ptr = malloc(sizeof(IovList) * size);
    if (ptr == NULL) {
        return NSTACKX_ENOMEM;
    }
    for (uint32_t i = 0; i < size; i++) {
        ptr[i].addr = NULL;
        ptr[i].len = 0;
        ListInsertTail(head, &ptr[i].entry);
    }
    return NSTACKX_EOK;
}

#ifndef BUILD_FOR_WINDOWS
__attribute__((unused))
#endif
static IovList *GetFreeIovList(DFileSession *s, int32_t tid)
{
    List *p = &s->freeIovList[tid];
    List *q = NULL;

    if (ListIsEmpty(p)) {
        int32_t err = AllocIovList(p);
        if (err != NSTACKX_EOK) {
            return NULL;
        }
    }

    q = ListPopFront(p);
    return (IovList *)q;
}

void DestroyIovList(const List *head, DFileSession *s, uint32_t tid)
{
    List *p = NULL;
    List *n = NULL;
    BlockFrame *block = NULL;

    (void)s;
    (void)tid;
    LIST_FOR_EACH_SAFE(p, n, head) {
        block = (BlockFrame *)p;
        ListRemoveNode(p);
        if (block->dtor) {
            block->dtor(block);
        }
    }
}

static inline void AddSendCount(DFileSession *session, PeerInfo *peerInfo, uint32_t num)
{
    NSTACKX_ATOM_FETCH_ADD(&peerInfo->sendCount, num);
    NSTACKX_ATOM_FETCH_ADD(&peerInfo->totalSendCount, num);
    NSTACKX_ATOM_FETCH_ADD(&peerInfo->intervalSendCount, num);
    NSTACKX_ATOM_FETCH_ADD(&session->totalSendBlocks, num);
}

static int32_t TcpSendFileDataFrame(const Socket *socket, PeerInfo *peerInfo, List *p, BlockFrame *block, uint16_t len)
{
    int32_t ret;
    DFileSession *session = peerInfo->session;

    ret = SocketSend(socket, (uint8_t *)block->fileDataFrame + block->sendLen, len - block->sendLen);
    if (ret > 0 && ret == (int32_t)(len - block->sendLen)) {
        block->sendLen = 0;
        if (!CapsZeroCopy(session) || !IsDfileBlockDataFrame(block->fileDataFrame)) {
            ListRemoveNode(p);
            if (block->dtor) {
                block->dtor(block);
            }
        }
        AddSendCount(session, peerInfo, 1);
    } else if (ret > 0) {
        NSTACKX_ATOM_FETCH_INC(&peerInfo->eAgainCount);
        block->sendLen = block->sendLen + (uint32_t)ret;
        ret = NSTACKX_EAGAIN;
    } else if (SocketOpWouldBlock()) {
        NSTACKX_ATOM_FETCH_INC(&peerInfo->eAgainCount);
        ret = NSTACKX_EAGAIN;
    } else {
        DFILE_LOGE(TAG, "session %u socket send failed ret is %d errno is %d", session->sessionId, ret, errno);
    }

    return ret;
}

static void UdpSendFileDataSuccess(DFileSession *session, PeerInfo *peerInfo, List *p, BlockFrame *block)
{
    ListRemoveNode(p);
    if (block->dtor) {
        block->dtor(block);
    }
    AddSendCount(session, peerInfo, 1);
}

#if !defined(NSTACKX_WITH_LITEOS)
static int TcpSendDataFramePayloadByZeroCopy(DFileSession *session, const Socket *socket, BlockFrame *block,
    FileInfo *fileInfo, uint32_t targetSequence)
{
    uint64_t fileOffset;
    uint16_t targetLenth;

    if (socket == NULL || fileInfo == NULL) {
        return NSTACKX_EFAILED;
    }

    if (FileInfoReadInit(session, fileInfo) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    fileOffset = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)targetSequence);
    if (targetSequence == fileInfo->totalBlockNum - 1) {
        targetLenth = (uint16_t)(fileInfo->fileSize - fileOffset);
    } else {
        targetLenth = fileInfo->standardBlockSize;
    }

    if (SetFileOffset(fileInfo, fileOffset + fileInfo->startOffset) != NSTACKX_EOK) {
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        DFILE_LOGE(TAG, "set file offset failed");
        return NSTACKX_EFAILED;
    }

    return NSendFile(block, socket->sockfd, fileInfo->fd, (int64_t)fileInfo->fileOffset, (size_t)targetLenth);
}

static int TcpSendFileDataFrameByZeroCopy(const Socket *socket, PeerInfo *peerInfo, List *p, BlockFrame *block)
{
    int ret;
    DFileSession *session = peerInfo->session;
    FileDataFrame *frame = block->fileDataFrame;

    FileListTask *fileList = GetFileListById(&session->fileManager->taskList, ntohs(frame->header.transId), NULL);
    if (!fileList) {
        DFILE_LOGE(TAG, "not found filelist, transId %u", ntohs(frame->header.transId));
        ret = NSTACKX_EFAILED;
        goto L_OUT;
    }

    if (block->headerSendOver != NSTACKX_TRUE) {
        ret = TcpSendFileDataFrame(socket, peerInfo, p, block, offsetof(FileDataFrame, blockPayload));
        if (ret == NSTACKX_EFAILED || ret == NSTACKX_EAGAIN) {
            return ret;
        }
        block->headerSendOver = NSTACKX_TRUE;
    }

    FileInfo *fileInfo = &fileList->fileInfo[ntohs(frame->fileId) - 1];
    ret = TcpSendDataFramePayloadByZeroCopy(session, socket, block, fileInfo, ntohl(frame->blockSequence));
    if (ret == NSTACKX_EFAILED || ret == NSTACKX_EAGAIN) {
        return ret;
    }

L_OUT:
    ListRemoveNode(p);
    free(block->fileDataFrame);
    free(block);
    return ret;
}
#else
static int TcpSendFileDataFrameByZeroCopy(const Socket *socket, PeerInfo *peerInfo, List *p, BlockFrame *block)
{
    (void)socket;
    (void)peerInfo;
    (void)p;
    (void)block;
    return NSTACKX_EFAILED;
}
#endif

static void UpdateLinkSeqNumber(const DFileSession *session, const BlockFrame *block)
{
    if (!CapsLinkSeq(session)) {
        return;
    }

    FileDataFrameZS *f = (FileDataFrameZS *)(void *)block->fileDataFrame;
    uint8_t socketIndex = block->socketIndex;

    if (f->header.type != NSTACKX_DFILE_FILE_DATA_FRAME) {
        return;
    }

    if (f->linkSequence == 0) {
        PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
        if (!peerInfo) {
            return;
        }
        uint32_t seq = LinkAddSeqOne(peerInfo->priv, ntohs(f->header.transId), ntohs(f->fileId),
                                     ntohl(f->blockSequence));
        f->linkSequence = htonl(seq);
    }

    if (InMpEscape(session)) {
        SetDfileFrameEscapeFlag(&f->header);
        EncodeEscapeSocketIndex(f, socketIndex);
    }
}

static int32_t TcpSendFileData(Socket *socket, PeerInfo *peerInfo, List *p, BlockFrame *block, uint16_t len)
{
    int ret;
    uint8_t lastFrameFlag = CheckDfileFrameEndFlag(block->fileDataFrame);
    if (lastFrameFlag) {
        SetTcpNoDelay(socket->sockfd, NSTACKX_TRUE);
    }
    if (CapsZeroCopy(peerInfo->session) && IsDfileBlockDataFrame(block->fileDataFrame)) {
        ret = TcpSendFileDataFrameByZeroCopy(socket, peerInfo, p, block);
    } else {
        ret = TcpSendFileDataFrame(socket, peerInfo, p, block, len);
    }
    if (lastFrameFlag) {
        SetTcpNoDelay(socket->sockfd, NSTACKX_FALSE);
    }

    return ret;
}

static int32_t SendFileDataFrame(DFileSession *session, PeerInfo *peerInfo, List *head, uint32_t tid)
{
    List *p = NULL;
    List *n = NULL;
    BlockFrame *block = NULL;
    int32_t ret = NSTACKX_EOK;
    Socket *socket = session->socket[peerInfo->socketIndex];

    if (CapsTcp(session) && (session->sessionType == DFILE_SESSION_TYPE_SERVER)) {
        socket = session->acceptSocket[peerInfo->socketIndex];
    }

    LIST_FOR_EACH_SAFE(p, n, head) {
        block = (BlockFrame *)p;
        FileDataFrameZS *f = (FileDataFrameZS *)(void *)block->fileDataFrame;
        UpdateLinkSeqNumber(session, block);
        uint16_t len = ntohs(f->header.length) + DFILE_FRAME_HEADER_LEN;
        if (CapsTcp(session)) {
            ret = TcpSendFileData(socket, peerInfo, p, block, len);
            if (ret == NSTACKX_EAGAIN) {
                return ret;
            } else if (ret >= NSTACKX_EOK) {
                continue;
            } else {
                break;
            }
        } else {
            ret = SocketSend(session->socket[peerInfo->socketIndex], (void *)f, len);
            if (ret > 0) {
                UdpSendFileDataSuccess(session, peerInfo, p, block);
            } else if (ret == NSTACKX_EAGAIN) {
                NSTACKX_ATOM_FETCH_INC(&peerInfo->eAgainCount);
                return ret;
            } else {
                DFILE_LOGE(TAG, "socket sendto failed");
                break;
            }
        }
    }

    DestroyIovList(head, session, tid);

    return ret;
}

static void FreeSendListNode(List *head, uint16_t mss)
{
    List *p = NULL;
    List *n = NULL;
    BlockFrame *block = NULL;
    uint16_t len;

    LIST_FOR_EACH_SAFE(p, n, head) {
        block = (BlockFrame *)p;
        len = ntohs(block->fileDataFrame->header.length) + DFILE_FRAME_HEADER_LEN;
        if (len < mss) {
            return;
        }
        ListRemoveNode(p);
        if (block->dtor) {
            block->dtor(block);
        }
    }
}

static int32_t SendFileDataFrameEx(DFileSession *session, PeerInfo *peerInfo, List *head, uint32_t tid)
{
    struct iovec iov[MAX_NR_IOVCNT];
    BlockFrame *block = NULL;
    FileDataFrame *frame = NULL;
    List *p = NULL;
    uint32_t i = 0;
    uint16_t mss = peerInfo->mtuInuse;
    int32_t ret;
    uint16_t len;

    if (!(PeerSupportGSO(session, peerInfo) && CapsGSO(session)) || CapsTcp(session)) {
        return SendFileDataFrame(session, peerInfo, head, tid);
    }
    LIST_FOR_EACH(p, head) {
        block = (BlockFrame *)p;
        frame = block->fileDataFrame;
        len = ntohs(frame->header.length) + DFILE_FRAME_HEADER_LEN;
        if (len < mss) {
            break;
        }
        UpdateLinkSeqNumber(session, block);
        iov[i].iov_base = (void *)frame;
        iov[i].iov_len = len;
        i++;
    }

    if (i == 0 || i == 1) {
        return SendFileDataFrame(session, peerInfo, head, tid);
    }
    ret = SocketSendEx(session->socket[peerInfo->socketIndex], mss, iov, i);
    if (ret > 0) {
        FreeSendListNode(head, mss);
        AddSendCount(session, peerInfo, i);
    } else if (ret == NSTACKX_EAGAIN) {
        NSTACKX_ATOM_FETCH_INC(&peerInfo->eAgainCount);
        return ret;
    } else {
        DFILE_LOGE(TAG, "socket sendmsg failed");
        DestroyIovList(head, session, tid);
    }
    if (ListIsEmpty(head)) {
        return ret;
    }

    return SendFileDataFrame(session, peerInfo, head, tid);
}

static int32_t CheckUnsentList(List *unsent, List *head, int32_t maxCount)
{
    int32_t cnt = 0;

    ListInitHead(head);
    while (cnt < maxCount && !ListIsEmpty(unsent)) {
        List *p = ListPopFront(unsent);
        if (p == NULL) {
            break;
        }
        ListInsertTail(head, p);
        cnt++;
    }

    return cnt;
}

static int32_t GetMaxSendCount(const DFileSession *session, const PeerInfo *peerInfo)
{
    int32_t maxCount;

    if (CapsTcp(session)) {
        return 1;
    }

    if (PeerSupportGSO(session, peerInfo) && CapsGSO(session)) {
        if ((uint16_t)peerInfo->amendSendRate >= NSTACKX_ATOM_FETCH(&(peerInfo->intervalSendCount))) {
            const int32_t limit = MAX_UDP_PAYLOAD / (int32_t)peerInfo->mtuInuse;
            maxCount = MinOfTwo(limit, MAX_NR_IOVCNT);
            maxCount = MinOfTwo(maxCount, peerInfo->amendSendRate -
                                (int32_t)NSTACKX_ATOM_FETCH(&(peerInfo->intervalSendCount)));
        } else {
            maxCount = 0;
        }
    } else {
#ifdef ABM_SWITCH
        if (peerInfo->session->abmSwitchStatus == ABM_SWITCH_ON) {
            if ((uint16_t)peerInfo->amendSendRate >= peerInfo->intervalSendCount) {
                maxCount = MinOfTwo(MAX_NR_IOVCNT, peerInfo->amendSendRate - (int32_t)peerInfo->intervalSendCount);
            } else {
                maxCount = 0;
            }
        } else {
            maxCount = 1;
        }
#else
        maxCount = 1;
#endif
    }

    return maxCount;
}

#ifdef ABM_SWITCH
static int32_t g_preQdiscLenLevel = INVALID_BUFFER_LEVEL;
static int32_t g_preRmemLevel = INVALID_BUFFER_LEVEL;
static int32_t g_preWriteLevel = INVALID_BUFFER_LEVEL;

void ResetBufferLevelSend()
{
    g_preQdiscLenLevel = INVALID_BUFFER_LEVEL;
    g_preRmemLevel = INVALID_BUFFER_LEVEL;
    g_preWriteLevel = INVALID_BUFFER_LEVEL;
    DFILE_LOGD(TAG, "ABM_SWITCH, Reset pre_qdiscLenLevel:%d, pre_rmemLevel:%d, pre_writeLevel:%d",
        g_preQdiscLenLevel, g_preRmemLevel, g_preWriteLevel);
}

static bool IsNeedPrint(int32_t *preValue, int32_t curValue, int32_t stopThreash, int32_t *result)
{
    if (curValue >= stopThreash) {
        DFILE_LOGI(TAG, "ABM_SWITCH, Buffer based flow Control: Stop to send data");
        *result = 0x01;
    }
    if (*preValue - curValue >= RMEM_LEVEL_DELTA || *preValue - curValue <= RMEM_LEVEL_DELTA_RE) {
        *preValue = curValue;
        return true;
    }
    return false;
}
#endif

#ifdef ABM_SWITCH
static void HandleBufferStatus(uint32_t curBufferLevel, BufferStatusPara *bufferStatusPara)
{
    if (curBufferLevel > PERCENT_TIMES) {
        return;
    }

    // handle buffer level duration
    if (curBufferLevel >= BUFFER_LEVEL_HIGH_TH && bufferStatusPara->highPercentStartTime == 0) {
        bufferStatusPara->highPercentStartTime = GetSystemTimeUs();
    }
    if (curBufferLevel < BUFFER_LEVEL_HIGH_TH && bufferStatusPara->preBufferLevel >= BUFFER_LEVEL_HIGH_TH &&
        bufferStatusPara->highPercentStartTime != 0) {
        bufferStatusPara->highPercentDuration += CalculateDiffForTimeUs(GetSystemTimeUs(),
            bufferStatusPara->highPercentStartTime);
        bufferStatusPara->highPercentStartTime = 0;
    }
    if (curBufferLevel <= BUFFER_LEVEL_LOW_TH && bufferStatusPara->lowPercentStartTime == 0) {
        bufferStatusPara->lowPercentStartTime = GetSystemTimeUs();
    }
    if (curBufferLevel > BUFFER_LEVEL_LOW_TH && bufferStatusPara->preBufferLevel != 0 &&
        bufferStatusPara->preBufferLevel <= BUFFER_LEVEL_LOW_TH && bufferStatusPara->lowPercentStartTime != 0) {
        bufferStatusPara->lowPercentDuration += CalculateDiffForTimeUs(GetSystemTimeUs(),
            bufferStatusPara->lowPercentStartTime);
        bufferStatusPara->lowPercentStartTime = 0;
    }
    bufferStatusPara->preBufferLevel = curBufferLevel;

    // save buffer frequency
    uint32_t bufferIndex = curBufferLevel / BUFFER_LEVEL_INDEX_CONVERT;
    if (bufferIndex < MODE_ARRAY_LEN) {
        bufferStatusPara->bufferValues[bufferIndex]++;
    } else {
        LOGE(TAG, "invalid bufferValues index");
    }
}
#endif

static bool IsAllowToSend(const DFileSession *session, const PeerInfo *peerInfo)
{
#ifndef ABM_SWITCH
    (void)session;
    (void)peerInfo;
    return true;
#else
    if (session->abmSwitchStatus == ABM_SWITCH_OFF) {
        return true;
    }

    int32_t qdiscUsedLen;
    int32_t ret = GetUsedQdiscLen(peerInfo->localInterfaceName, (int32_t)ROOT_QUEUE, &qdiscUsedLen);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "ABM_SWITCH, Get Qdisc Used Length failed");
        return false;
    }
    int32_t qdiscTotalLen = GetTotalQdiscLen(peerInfo->localInterfaceName);
    if (qdiscTotalLen == 0) {
        DFILE_LOGE(TAG, "ABM_SWITCH, qdiscTotalLen == 0");
        return false;
    }

    /* DFX */
    int32_t qdiscLenLevel = qdiscUsedLen * PERCENT_TIMES / qdiscTotalLen;
    int32_t rmemLevel = GetServerFeedbackBufferRmem();
    int32_t writeBufferLevel = GetServerFeedbackBufferWrite();

    DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(session->sessionId);
    if (dfileDfxTempData != NULL) {
        HandleBufferStatus(qdiscLenLevel, &dfileDfxTempData->qdiscStatusPara);
        HandleBufferStatus(rmemLevel, &dfileDfxTempData->rmemStatusPara);
        HandleBufferStatus(writeBufferLevel, &dfileDfxTempData->wbStatusPara);
    } else {
        LOGW(TAG, "dfileDfxTempData is null for sessionId:%d", session->sessionId);
    }

    int32_t result1 = RESULT_VALUE_DEFAULT;
    int32_t result2 = RESULT_VALUE_DEFAULT;
    int32_t result3 = RESULT_VALUE_DEFAULT;
    if (IsNeedPrint(&g_preQdiscLenLevel, qdiscLenLevel, WARNING_QDISC_LEN_THRESHOLD, &result1)) {
        DFILE_LOGI(TAG, "ABM_SWITCH, Qdisc Changed: TotalQdisc:%d, QdiscLevel:%d", qdiscTotalLen, qdiscLenLevel);
    }
    if (IsNeedPrint(&g_preRmemLevel, GetServerFeedbackBufferRmem(), WARNING_BUFFER_RMEM_THRESHOLD, &result2)) {
        DFILE_LOGI(TAG, "ABM_SWITCH, receiver Rmem Changed: %d", GetServerFeedbackBufferRmem());
    }
    if (IsNeedPrint(&g_preWriteLevel, GetServerFeedbackBufferWrite(), WARNING_BUFFER_WRITE_THRESHOLD, &result3)) {
        DFILE_LOGI(TAG, "ABM_SWITCH, receiver WriteBuffer Changed: %d", GetServerFeedbackBufferWrite());
    }
    if (result1 || result2 || result3) {
        return false;
    }
    return true;
#endif
}

#ifdef ABM_SWITCH
static void CalculateSendRateByTxRate(PeerInfo *peerInfo, const DFileSession *session)
{
    uint32_t curRate = (uint32_t)peerInfo->amendSendRate;
    if (session->abmSwitchStatus == ABM_SWITCH_ON && peerInfo->dataFrameSize != 0) {
        uint32_t is160MHzSupported = 0;
        DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(session->sessionId);
        if (dfileDfxTempData != NULL) {
            is160MHzSupported = dfileDfxTempData->dfileStatisticalEntry->is160MHzSupported;
        }
        uint32_t phyRate = GetCurrentTxRate(is160MHzSupported, peerInfo->socketIndex, &peerInfo->rxWifiStationInfo);
        curRate = phyRate / MBPS_TIMES * MB_TO_BYTE_TIMES / MSEC_TICKS_PER_SEC *
            DATA_FRAME_SEND_INTERVAL_MS / peerInfo->dataFrameSize + NSTACKX_P2P_COMPENSATION_RATE;
        if (curRate == NSTACKX_P2P_COMPENSATION_RATE) {
            curRate = (uint32_t)(NSTACKX_P2P_SEND_RATE / MSEC_TICKS_PER_SEC * DATA_FRAME_SEND_INTERVAL_MS /
                peerInfo->dataFrameSize + NSTACKX_P2P_COMPENSATION_RATE);
        }
    }
    peerInfo->amendSendRate = (int32_t)curRate;
    if (session->abmSwitchStatus == ABM_SWITCH_ON && !IsAllowToSend(session, peerInfo)) {
        peerInfo->amendSendRate = 1;
    }
}
#endif

static bool CheckCanSendData(DFileSession *session, const PeerInfo *peerInfo, SendParas sendPara)
{
    int32_t flag;
    uint16_t canSendCount;
    uint32_t stopCnt = 0;
    if (session->abmSwitchStatus == ABM_SWITCH_OFF && peerInfo->connType == CONNECT_TYPE_P2P &&
        peerInfo->maxSendRate > peerInfo->amendSendRate) {
        canSendCount = (peerInfo->maxSendRate + (uint16_t)peerInfo->amendSendRate) / DFILE_AVERAGE;
    } else {
        canSendCount = (uint16_t)peerInfo->amendSendRate;
    }

    flag = CapsTcp(session) ? (session->sendRemain[sendPara.socketIndex] ? 0 : 1) :
               (IsAllowToSend(session, peerInfo) &&
                (NSTACKX_ATOM_FETCH(&(peerInfo->intervalSendCount)) < canSendCount) &&
                !session->closeFlag);
    if (PthreadMutexLock(&session->backPressLock) != 0) {
        DFILE_LOGE(TAG, "pthread backPressLock mutex lock failed");
        return false;
    }
    stopCnt = session->stopSendCnt[sendPara.tid];
    if (PthreadMutexUnlock(&session->backPressLock) != 0) {
        DFILE_LOGE(TAG, "pthread backPressLock mutex unlock failed");
        return false;
    }
    if (flag && stopCnt == 0) {
        return true;
    } else {
        return false;
    }
}

static int32_t DoSendDataFrame(DFileSession *session, List *head, int32_t count, SendParas sendPara)
{
    BlockFrame *block = NULL;
    int32_t ret;
    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(sendPara.socketIndex, session);
    if (!peerInfo) {
        return NSTACKX_EFAILED;
    }
#ifdef ABM_SWITCH
    CalculateSendRateByTxRate(peerInfo, session);
#endif
    int32_t maxCount = GetMaxSendCount(session, peerInfo);
    do {
        while (count < maxCount && FileManagerHasPendingData(session->fileManager, sendPara.socketIndex)) {
            ret = FileManagerFileRead(session->fileManager, sendPara.index, sendPara.socketIndex,
                                      &block, maxCount - count);
            if (ret < 0) {
                break;
            }
            if (ret == 0) {
                NSTACKX_ATOM_FETCH_INC(&session->sendBlockListEmptyTimes);
                (void)usleep(WAIT_DATA_FRAME_WAIT_US);
                continue;
            }
            while (block) {
                List *next = block->list.next;
                ListInsertTail(head, &block->list);
                block = (BlockFrame *)(void *)next;
            }
            count += ret;
        }

        if (count == 0) {
            NSTACKX_ATOM_FETCH_INC(&peerInfo->noPendingDataTimes);
            ret = NSTACKX_EOK;
            break;
        }
        ret = SendFileDataFrameEx(session, peerInfo, head, sendPara.index);
        if (ret <= 0) {
            break;
        }

        count = 0;
        maxCount = GetMaxSendCount(session, peerInfo);
        if (CapsLinkSeq(session)) {
            sendPara.index = (sendPara.index + 1) % session->fileManager->sendFrameListNum;
        }
    } while (CheckCanSendData(session, peerInfo, sendPara));
    return ret;
}

static bool SingleSenderMultiIo(const DFileSession *session)
{
    FileManager *fileManager = session->fileManager;
    uint32_t processCnt;

    if ((fileManager->sendFrameListNum == NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO) &&
        (session->clientSendThreadNum == 1)) {
#ifdef NSTACKX_SMALL_FILE_SUPPORT
        processCnt = session->fileListProcessingCnt + session->smallListProcessingCnt;
#else
        processCnt = session->fileListProcessingCnt;
#endif

        if (processCnt == 1) {
            return false;
        }

        return true;
    }

    return false;
}

/*
 * if backpress frame count is not zero then sleep one ack interval and update stopSendCnt
 * if backpress frame count is zero then send packet normally
 */
static void CheckSendByBackPress(DFileSession *session, uint32_t tid, uint8_t socketIndex)
{
    uint32_t fileProcessCnt;
    uint32_t sleepTime;
    uint32_t stopCnt;
    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    if (peerInfo == NULL) {
        return;
    }
    if (PthreadMutexLock(&session->backPressLock) != 0) {
        DFILE_LOGE(TAG, "pthread backPressLock mutex lock failed");
        return;
    }
    if (session->stopSendCnt[tid] != 0) {
        stopCnt = session->stopSendCnt[tid];
        if (stopCnt == 0) {
            if (PthreadMutexUnlock(&session->backPressLock) != 0) {
                DFILE_LOGE(TAG, "pthread backPressLock mutex unlock failed");
            }
            return;
        }

        /* fileProcessCnt corresponds to trans one-to-one, one ack interval recv fileProcessCnt backpress frame */
        fileProcessCnt = session->fileListProcessingCnt + session->smallListProcessingCnt;

        session->stopSendCnt[tid] = (session->stopSendCnt[tid] > fileProcessCnt) ? (session->stopSendCnt[tid] -
            fileProcessCnt) : 0;

        sleepTime = CapsTcp(session) ? NSTACKX_RATE_STAT_INTERVAL : peerInfo->rateStateInterval;

#ifndef NSTACKX_WITH_LITEOS
        DFILE_LOGI(TAG, "tid %u sleep %u us fileProCnt %u Interval %u lastStopCnt %u stopSendCnt %u", tid, sleepTime,
                   fileProcessCnt, peerInfo->rateStateInterval, stopCnt, session->stopSendCnt[tid]);
#endif
        if (PthreadMutexUnlock(&session->backPressLock) != 0) {
            DFILE_LOGE(TAG, "pthread backPressLock mutex unlock failed");
            return;
        }
        (void)usleep(sleepTime);
    } else {
        if (PthreadMutexUnlock(&session->backPressLock) != 0) {
            DFILE_LOGE(TAG, "pthread backPressLock mutex unlock failed");
            return;
        }
    }
}

int32_t SendDataFrame(DFileSession *session, List *unsent, uint32_t tid, uint8_t socketIndex)
{
    int32_t ret = NSTACKX_EOK;
    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    List tmpq;
    uint32_t index = tid;
    SendParas sendPara;

    if (peerInfo == NULL) {
        return NSTACKX_EFAILED;
    }

    if (peerInfo->amendSendRate == 0) {
        return ret;
    }

    if (session->speedLimit <= DFILE_MAX_POSSIBLE_RATE_MB && peerInfo->dataFrameSize != 0) {
        int32_t userSpeedLimitPack = session->speedLimit * DFILE_MEGABYTES /
            peerInfo->dataFrameSize / (MSEC_TICKS_PER_SEC / DATA_FRAME_SEND_INTERVAL_MS);
        peerInfo->amendSendRate = MinOfTwo(peerInfo->amendSendRate, userSpeedLimitPack);
    }

    CheckSendByBackPress(session, tid, socketIndex);

    int32_t maxCount = GetMaxSendCount(session, peerInfo);
    int32_t count = CheckUnsentList(unsent, &tmpq, maxCount);

    if (SingleSenderMultiIo(session)) {
        index = (index + session->listIndex) % NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO;
        session->listIndex = (session->listIndex + 1) % NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO;
    }

    sendPara.index = index;
    sendPara.tid = tid;
    sendPara.socketIndex = socketIndex;
    ret = DoSendDataFrame(session, &tmpq, count, sendPara);
    if (ret == NSTACKX_EAGAIN) {
        ListMove(&tmpq, unsent);
    }
    if (ret < 0 && ret != NSTACKX_EAGAIN) {
        DFILE_LOGI(TAG, "MpEscape. socket:%u Send Data Frame error. errno:%d", socketIndex, GetErrno());
        HandlePeerDown(session, socketIndex, ret);
    }
    return ret;
}

int32_t SendControlFrame(DFileSession *session, QueueNode *queueNode)
{
    int32_t ret;
    Socket *socket = NULL;
    DFileFrame *frame = (DFileFrame *)queueNode->frame;

    DFilePrintControlFrame(frame, NSTACKX_TRUE);
    /* single mode */
    uint8_t socketIndex = queueNode->socketIndex;
    uint8_t otherIndex = GetOtherSocketIndex(socketIndex);
    if (session->isMultiPath && session->mpSingleMode == otherIndex) {
        socketIndex = otherIndex;
    }

    if (CapsTcp(session)) {
        socket = (session->sessionType == DFILE_SESSION_TYPE_SERVER) ?
            session->acceptSocket[socketIndex] : session->socket[socketIndex];
        SetTcpNoDelay(socket->sockfd, NSTACKX_TRUE);
        ret = SocketSend(socket, queueNode->frame + queueNode->sendLen, queueNode->length - queueNode->sendLen);
        if (ret > 0 && ret == (int32_t)(queueNode->length - queueNode->sendLen)) {
            queueNode->sendLen = 0;
        } else if (ret > 0) {
            queueNode->sendLen = queueNode->sendLen + (uint32_t)ret;
            ret = NSTACKX_EAGAIN;
        } else if (SocketOpWouldBlock()) {
            ret = NSTACKX_EAGAIN;
        } else {
            DFILE_LOGE(TAG, "socket send failed ret is %d errno is %d", ret, errno);
        }
        SetTcpNoDelay(socket->sockfd, NSTACKX_FALSE);
        return ret;
    }

    ret = SocketSend(session->socket[socketIndex], queueNode->frame, queueNode->length);
    if (ret <= 0) {
        if (ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "MpEscape. socket:%u send failed. Errno:%d", socketIndex, errno);
        }
    }

    return ret;
}

int32_t SendOutboundFrame(DFileSession *session, QueueNode **preQueueNode, uint8_t index)
{
    QueueNode *queueNode = *preQueueNode;
    int32_t ret;

    do {
        if (PthreadMutexLock(&session->outboundQueueLock[index]) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex lock failed");
            ret = NSTACKX_EFAILED;
            break;
        }
        if (queueNode == NULL && session->outboundQueueSize[index]) {
            queueNode = (QueueNode *)ListPopFront(&session->outboundQueue[index]);
            session->outboundQueueSize[index]--;
        }
        if (PthreadMutexUnlock(&session->outboundQueueLock[index]) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
            ret = NSTACKX_EFAILED;
            break;
        }
        if (queueNode == NULL) {
            ret = NSTACKX_EOK;
            break;
        }

        uint32_t socketIndex = queueNode->socketIndex;
        if (session->socket[socketIndex]->protocol == NSTACKX_PROTOCOL_UDP &&
            session->socket[socketIndex]->isServer == NSTACKX_TRUE) {
            session->socket[socketIndex]->dstAddr6 = queueNode->peerAddr6;
        }

        ret = SendControlFrame(session, queueNode);
        if (ret <= 0) {
            break;
        }
        /* Send ok, try to get next frame. */
        DestroyQueueNode(queueNode);
        queueNode = NULL;
        NSTACKX_ATOM_FETCH_INC(&session->totalSendBlocks);
    } while (!session->closeFlag);

    if (ret == NSTACKX_EAGAIN) {
        *preQueueNode = queueNode;
    } else {
        if (ret < 0 && ret != NSTACKX_PEER_CLOSE && queueNode) {
            DFILE_LOGI(TAG, "MpEscape. socket:%u Send Control Frame error. errno:%d", queueNode->socketIndex, errno);
            HandlePeerDown(session, queueNode->socketIndex, ret);
        }
        *preQueueNode = NULL;
        DestroyQueueNode(queueNode);
        queueNode = NULL;
    }
    return ret;
}

int32_t TcpSocketRecv(DFileSession *session, uint8_t *buffer, size_t length, TcpRecvParas *para)
{
    int32_t ret;
    int recvLen = 0;
    uint8_t index = para->index;
    Socket *socket = session->socket[index];

    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        socket = session->acceptSocket[index];
    }

    while (recvLen < (int32_t)length) {
        ret = SocketRecv(socket, buffer + session->recvLen[index], length - (size_t)recvLen,
            para->srcAddr, para->addrLen);
        if (ret == 0) {
            return NSTACKX_PEER_CLOSE;
        }
        if (ret < 0) {
            return CheckSocketError();
        }
        recvLen = recvLen + ret;
        session->recvLen[index] = session->recvLen[index] + (uint32_t)ret;
    }

    return recvLen;
}

int32_t SocketRecvForTcp(DFileSession *session, uint8_t *buffer, struct sockaddr_in *srcAddr,
    const socklen_t *addrLen, uint8_t index)
{
    int32_t ret;
    uint16_t payloadLen;
    DFileFrameHeader *frameHeader = NULL;
    size_t length = sizeof(DFileFrameHeader);
    TcpRecvParas para;

    para.srcAddr = srcAddr;
    para.addrLen = addrLen;
    para.index = index;
    if (session->recvLen[index] < length) {
        ret = TcpSocketRecv(session, buffer, (size_t)(length - session->recvLen[index]), &para);
        if (ret <= 0) {
            return ret;
        }
    }

    frameHeader = (DFileFrameHeader *)(buffer);
    payloadLen = ntohs(frameHeader->length);
    if (frameHeader->type >= NSTACKX_DFILE_TYPE_MAX || payloadLen > session->maxFrameSize - length) {
        DFILE_LOGI(TAG, "header length is %u recv length is %u payloadLen is %u type %u, index %d", length,
                   session->recvLen[index], payloadLen, frameHeader->type, index);
        session->recvLen[index] = 0;
        return NSTACKX_EAGAIN;
    }

    if ((session->recvLen[index] - length) < payloadLen) {
        ret = TcpSocketRecv(session, buffer, payloadLen - (uint16_t)(session->recvLen[index] - length), &para);
        if (ret <= 0) {
            return ret;
        }
    }

    return (int32_t)(session->recvLen[index]);
}

static void AmendPeerInfoSendRate(PeerInfo *peerInfo)
{
    peerInfo->amendSendRate = peerInfo->sendRate;
#ifndef NSTACKX_WITH_LITEOS
    DFILE_LOGI(TAG, "current: sendrate %u, realsendframerate %u---new amendSendRate %d",
               peerInfo->sendRate, peerInfo->sendFrameRate, peerInfo->amendSendRate);
#endif
}

void DFileSendCalculateRate(DFileSession *session, PeerInfo *peerInfo)
{
    uint64_t sendCount;

    if (session->sessionType != DFILE_SESSION_TYPE_CLIENT) {
        return;
    }

    ClockGetTime(CLOCK_MONOTONIC, &peerInfo->periodStartTime);
    uint64_t measureElapse = GetTimeDiffUs(&peerInfo->periodStartTime, &peerInfo->startTime);
    /* just calculate io rate */
    if (measureElapse > peerInfo->rateStateInterval) {
        /* ONLY PEER 0 calculate io rate */
        sendCount = (uint64_t)NSTACKX_ATOM_FETCH(&(peerInfo->sendCount));
        if (peerInfo->socketIndex == 0) {
            session->fileManager->iorRate = (uint32_t)(session->fileManager->iorBytes *
                NSTACKX_MICRO_TICKS / measureElapse / DFILE_MEGABYTES);
#ifndef NSTACKX_WITH_LITEOS
            DFILE_LOGI(TAG, "IO read rate: %u MB/s", session->fileManager->iorRate);
#endif
            session->fileManager->iorBytes = 0;
        }

        peerInfo->sendFrameRate = (uint32_t)(sendCount  * DATA_FRAME_SEND_INTERVAL_US / measureElapse);
        peerInfo->sendCountRateMB = (uint32_t)(sendCount * peerInfo->dataFrameSize *
            NSTACKX_MICRO_TICKS / measureElapse / DFILE_MEGABYTES);
        if (peerInfo->qdiscSearchNum != 0) {
            peerInfo->qdiscAveLeft = peerInfo->qdiscAveLeft / peerInfo->qdiscSearchNum;
        }
#ifndef NSTACKX_WITH_LITEOS
        DFILE_LOGI(TAG, "framesize %u maxsendrate %u sendRate %u, amendSendRate %d sendCount %llu,"
            "measureElapse %llu sendFrameRate %u %uMB/s,"
            "total send block num %llu eAgainCount %llu send list empty times %llu sleep times %u,"
            "noPendingData %llu, min qdisc %u max qdisc %u search num %u ave qdisc %u "
            "totalRecvBlocks %llu socket:%u sendListFullTimes %u "
            "overRun %lld maxRetryCountPerSec %u maxRetryCountLastSec %u wlanCategory %u",
            peerInfo->dataFrameSize, peerInfo->maxSendRate, peerInfo->sendRate, peerInfo->amendSendRate,
            NSTACKX_ATOM_FETCH(&(peerInfo->sendCount)), measureElapse, peerInfo->sendFrameRate,
            peerInfo->sendCountRateMB,
            NSTACKX_ATOM_FETCH(&(session->totalSendBlocks)), NSTACKX_ATOM_FETCH(&(peerInfo->eAgainCount)),
            NSTACKX_ATOM_FETCH(&(session->sendBlockListEmptyTimes)), peerInfo->sleepTimes,
            NSTACKX_ATOM_FETCH(&(peerInfo->noPendingDataTimes)),
            peerInfo->qdiscMinLeft, peerInfo->qdiscMaxLeft, peerInfo->qdiscSearchNum, peerInfo->qdiscAveLeft,
            NSTACKX_ATOM_FETCH(&(session->totalRecvBlocks)), peerInfo->socketIndex,
            NSTACKX_ATOM_FETCH(&session->fileManager->sendBlockFrameListPara[peerInfo->socketIndex].sendListFullTimes),
            peerInfo->overRun, peerInfo->maxRetryCountPerSec, peerInfo->maxRetryCountLastSec, session->wlanCategory);
#endif
        NSTACKX_ATOM_SET(&session->fileManager->sendBlockFrameListPara[peerInfo->socketIndex].sendListFullTimes, 0);
        AmendPeerInfoSendRate(peerInfo);
        ClearSessionStats(session);
        ClearPeerinfoStats(peerInfo);
        ClockGetTime(CLOCK_MONOTONIC, &peerInfo->startTime);
        (void)memcpy_s(&peerInfo->periodStartTime, sizeof(peerInfo->periodStartTime), &peerInfo->startTime,
            sizeof(peerInfo->startTime));
    }
}

static int64_t CheckElapseTime(const struct timespec *before, PeerInfo *peerInfo)
{
    struct timespec afterSleep;

    int64_t elapseUs = GetTimeDiffUs(&peerInfo->periodStartTime, before);
    elapseUs += peerInfo->overRun;
    if (elapseUs < DATA_FRAME_SEND_INTERVAL_US) {
        int64_t expectUs = (int64_t)DATA_FRAME_SEND_INTERVAL_US - elapseUs;
        peerInfo->sleepTimes++;
        if (usleep((useconds_t)expectUs) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "usleep(DATA_FRAME_SEND_INTERVAL_US - elapseUs) failed %d", errno);
        }
        ClockGetTime(CLOCK_MONOTONIC, &afterSleep);
        int64_t sleepUs = GetTimeDiffUs(&afterSleep, &peerInfo->periodStartTime);
        return (sleepUs - expectUs);
    } else {
        int64_t delta = (elapseUs - DATA_FRAME_SEND_INTERVAL_US);
        return delta;
    }
}

static void UpdatePeerinfoQdiscInfo(PeerInfo *peerInfo, uint32_t qDiscLeft)
{
    if (peerInfo->qdiscMinLeft == 0) {
        peerInfo->qdiscMinLeft = (uint16_t)qDiscLeft;
    } else if (peerInfo->qdiscMinLeft > qDiscLeft) {
        peerInfo->qdiscMinLeft = (uint16_t)qDiscLeft;
    }
    if (peerInfo->qdiscMaxLeft < qDiscLeft) {
        peerInfo->qdiscMaxLeft = (uint16_t)qDiscLeft;
    }
    peerInfo->qdiscSearchNum++;
    peerInfo->qdiscAveLeft += qDiscLeft;
}

static void UpdatePeerinfoAmendSendrateByQdisc(PeerInfo *peerInfo)
{
    uint32_t qDiscLeft;
    uint32_t qDiscLeftSendRate;

    if (GetQdiscLen(peerInfo->localInterfaceName, ROOT_QUEUE, &qDiscLeft) == NSTACKX_EOK) {
        if (peerInfo->mtuInuse == 0) {
            return;
        }
        uint32_t mtuNumInOneFrame = peerInfo->dataFrameSize / peerInfo->mtuInuse;
        if (mtuNumInOneFrame == 0) {
            mtuNumInOneFrame = 1;
        }
        UpdatePeerinfoQdiscInfo(peerInfo, qDiscLeft);
        qDiscLeftSendRate = qDiscLeft / mtuNumInOneFrame;
        if (peerInfo->sendRate >= qDiscLeftSendRate) {
            peerInfo->amendSendRate = (int32_t)qDiscLeftSendRate;
        } else {
            peerInfo->amendSendRate = peerInfo->sendRate;
        }
    }
    return;
}

static void UpdateInfoAfterSend(DFileSession *session, PeerInfo *peerInfo, int32_t curAmendSendRate,
    struct timespec *before, uint8_t socketIndex)
{
    session->cycleRunning[socketIndex] = NSTACKX_FALSE;
    if (curAmendSendRate > 0 && peerInfo->intervalSendCount >= (uint32_t)curAmendSendRate) {
        if (peerInfo->decreaseStatus == 1) {
            peerInfo->overRun = 0;
            peerInfo->decreaseStatus = 0;
        }
        peerInfo->overRun = CheckElapseTime(before, peerInfo);
    }
    peerInfo->intervalSendCount = 0;

    UpdatePeerinfoAmendSendrateByQdisc(peerInfo);
}

static void InitUnsentList(List *unsent, QueueNode **preQueueNode)
{
    List *p;

    LIST_FOR_EACH(p, unsent) {
        BlockFrame *frame = (BlockFrame *)p;
        frame->sendLen = 0;
    }

    QueueNode *node = *preQueueNode;
    if (node) {
        node->sendLen = 0;
    }
}

static int MoveUnsentDataToList(DFileSession *session, QueueNode **preQueueNode, List *unsent,
    uint8_t index, uint8_t otherIndex)
{
    List *pos, *tmp;
    FileManager *fileManager = session->fileManager;
    uint32_t targetListIdx = GetTargetSendBlockListIdx(fileManager, otherIndex);
    SendBlockFrameListPara *targetListPara = &fileManager->sendBlockFrameListPara[targetListIdx];

    InitUnsentList(unsent, preQueueNode);
    if (PthreadMutexLock(&targetListPara->sendBlockFrameList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }

    LIST_FOR_EACH_SAFE(pos, tmp, unsent) {
        BlockFrame *block = (BlockFrame *)pos;
        ListRemoveNode(&block->list);
        ListInsertTail(&targetListPara->sendBlockFrameList.head, &block->list);
        targetListPara->sendBlockFrameList.size++;
    }

    if (PthreadMutexUnlock(&targetListPara->sendBlockFrameList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }

    QueueNode *node = *preQueueNode;
    if (node == NULL) {
        return MoveOutBoundListToOtherList(session, index, otherIndex);
    }

    if (PthreadMutexLock(&session->outboundQueueLock[otherIndex]) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }

    ListInsertTail(&session->outboundQueue[otherIndex], &node->list);
    session->outboundQueueSize[otherIndex]++;

    if (PthreadMutexUnlock(&session->outboundQueueLock[otherIndex]) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    SemPost(&session->outboundQueueWait[otherIndex]);
    return MoveOutBoundListToOtherList(session, index, otherIndex);
}

int32_t DFileSessionSendFrame(DFileSession *session, QueueNode **preQueueNode, List *unsent,
    struct timespec *before, uint8_t socketIndex)
{
    int32_t ret;

    uint8_t otherIndex = GetOtherSocketIndex(socketIndex);
    if (session->isMultiPath && session->mpSingleMode == otherIndex) {
        return MoveUnsentDataToList(session, preQueueNode, unsent, socketIndex, otherIndex);
    }

    if (CapsTcp(session) && !ListIsEmpty(unsent)) {
        session->sendRemain[socketIndex] = 1;
        ret = SendDataFrame(session, unsent, (uint32_t)(session->clientSendThreadNum - 1), socketIndex);
        session->sendRemain[socketIndex] = 0;
        if ((ret < 0 && ret != NSTACKX_PEER_CLOSE) || session->closeFlag) {
            return ret;
        }
    }

    ret = SendOutboundFrame(session, preQueueNode, socketIndex);
    if (session->sessionType != DFILE_SESSION_TYPE_CLIENT) {
        return ret;
    }
    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return NSTACKX_EFAILED;
    }
    if (peerInfo->mtuInuse == 0) {
        return ret;
    }

    if (ret == NSTACKX_EOK) {
        if (!session->cycleRunning[socketIndex]) {
            session->cycleRunning[socketIndex] = NSTACKX_TRUE;
        }
        ret = SendDataFrame(session, unsent, (uint32_t)(session->clientSendThreadNum - 1), socketIndex);
    }
    int32_t curAmendSendRate = peerInfo->amendSendRate;
    DFileSendCalculateRate(session, peerInfo);

    if ((ret < 0 && ret != NSTACKX_PEER_CLOSE) || session->closeFlag) {
        return ret;
    }

    UpdateInfoAfterSend(session, peerInfo, curAmendSendRate, before, socketIndex);

    for (uint16_t i = 0; i < session->clientSendThreadNum - 1; i++) {
        SemPost(&session->sendThreadPara[i].semNewCycle);
    }
    return ret;
}
