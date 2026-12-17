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
#include "nstackx_dfile_mtp_transfer.h"
#include <sys/sendfile.h>
#include <sys/time.h>
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_mtp_file.h"
#include "securec.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_recv.h"
#include "nstackx_dfile_mtp_dpa.h"

#define TAG "nStackXDFileMTP"

#define MCAST_RECV_MAX_INTERVAL 50000000LL
#define MCAST_WAIT_RECV_SLEEP 50000
#define MCAST_WAIT_REFRESH 50000000
#define MCAST_WAIT_FOR_MCASTING 50000
#define MCAST_WAIT_FOR_END 50000
#define MCAST_DEBUG_INTERVAL 500
#define MCAST_WAIT_NS 1000000000L
#define MCAST_WAIT_1S 1
#define MCAST_WAIT_S 5
#define MCAST_HASH 16
#define MCAST_MAX_RETRY_TIME 15
#define MCAST_MAX_RETRY_RETRANS_TIME 50
#define MCAST_MAX_SESSION_NUM 8
#define MILLIS_PER_SECOND 1000
#define MCAST_PRINT_INTERVAl 1000 // ms
#define BYTES_PER_MEBIBYTE 1048576 // 1024 * 1024
#define DECIMAL_TO_PERCENT 100
#define MCAST_VERSION 1 // mcast version

typedef enum {
    NSTACKX_MULTICAST_RECV_FRAME,
    NSTACKX_RTX_RECV_FRAME,
} McastRecvFrameType;

typedef struct {
    uint32_t tmpGlobalBlockIndex;
    uint32_t packetIndex;
    uint32_t fileBlockSequence;
    uint32_t fileId;
    uint32_t globalBlockIndex;
    uint32_t invalidFileNum;
    McastRecvFrameType recvType;
} McastRecvFrameCtx;

static struct DFileMultiCastGroup g_multicastGroup;
static int32_t MtpWaitRetransmitStateMachine(MtpTransferTask *mtpTransferTask);
static int32_t McastPushSendTask(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task);
static void McastSendThreadDestroy(void);
static pthread_mutex_t g_multicastGroupCreateLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_multicastGroupSessionChainLock = PTHREAD_MUTEX_INITIALIZER;
static uint16_t McastCalculateFileHash(MtpTransferTask *task);
static int IsMtpMcastBitMapPacketMarked(const uint8_t *packetBitmap, uint32_t bitmapLen, uint32_t packetIndex);
int32_t CheckInvalidFd(const MtpSession *session, const MtpFileCtx *curMtpFileCtx)
{
    if (session->sessionType == MTP_SESSION_TYPE_SERVER) {
        return (curMtpFileCtx->fileListEntry.specState != DFILE_SPEC_STATE_ISDIR &&
            curMtpFileCtx->fd == NSTACKX_INVALID_FD);
    } else if (session->sessionType == MTP_SESSION_TYPE_CLIENT) {
        return (curMtpFileCtx->fileListEntry.specState != DFILE_SPEC_STATE_ISDIR &&
            curMtpFileCtx->fileListEntry.specState != DFILE_SPEC_STATE_OPEN_FAIL &&
            curMtpFileCtx->fd == NSTACKX_INVALID_FD);
    }
    return NSTACKX_TRUE;
}

static int32_t MtpSendRstFrame(MtpSession *mtpSession, uint8_t rstFrameType, MtpFileCtx *curMtpFileCtx)
{
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG in MtpSendRstFrame");
        return NSTACKX_EFAILED;
    }
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;
    int32_t ret = NSTACKX_EOK;

    RstFramePara rstFramePara;
    (void)memset_s(&rstFramePara, sizeof(RstFramePara), 0, sizeof(RstFramePara));
    rstFramePara.type = rstFrameType;
    rstFramePara.transId = curMtpFileCtx->dFileTrans->transId;
    rstFramePara.totalSend = curMtpFileCtx->totalSend;
    rstFramePara.fileId = curMtpFileCtx->fileListEntry.fileId;
    rstFramePara.errorType = curMtpFileCtx->fileListEntry.fileError;
    LIST_FOR_EACH(pos, &(mtpSession->dFileSession->peerInfoChain)) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        ret = DFileSessionSendRstFrame(peerInfo, &rstFramePara);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    return NSTACKX_EOK;
}

static int32_t MtpWaitForRstFrameAck(MtpSession *mtpSession, uint8_t rstFrameType, MtpFileCtx *curMtpFileCtx)
{
    DFileSession *session = mtpSession->dFileSession;
    struct timespec expire = {0};
    uint32_t timeoutCnt = 0;
    uint32_t timeoutValue = NSTACKX_MAX_WAIT_RST_ACK_TIMEOUT;
    while (!session->closeFlag) {
        expire.tv_sec = timeoutValue;
        int ret = SemTimedWait(&session->rstFrameAckWait, expire);
        if (ret == NSTACKX_EOK) {
            return NSTACKX_EOK;
        }
        if (ret == NSTACKX_EAGAIN || ret == NSTACKX_ETIMEOUT) {
            if (++timeoutCnt > NSTACKX_MAX_WAIT_RST_ACK_RETRY_CNT) {
                DFILE_LOGE(TAG, "cannot recv rst frame ack, ret %d", ret);
                PostFatalEvent(session, ret);
                return ret;
            }
            int sendret = MtpSendRstFrame(mtpSession, rstFrameType, curMtpFileCtx);
            if (sendret != NSTACKX_EOK) {
                return sendret;
            }
            continue;
        }
        DFILE_LOGE(TAG, "Unexpected SemTimedWait fail, ret %d", ret);
        PostFatalEvent(session, ret);
        return ret;
    }
    return NSTACKX_EFAILED;
}

static int32_t MarkMtpMpFileBlock(MtpFileCtx *dFileCtx, uint32_t blockIndex)
{
    if (blockIndex > dFileCtx->totalBlock - 1) {
        DFILE_LOGE(TAG, "block index %u is exceed the limitation", blockIndex);
        return NSTACKX_EFAILED;
    }
    int mainIndex = (blockIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = blockIndex & UINT8_BITWIDTH_MASK;
    if ((dFileCtx->blockBitmap[mainIndex] & (1 << secIndex)) != 0) {
        DFILE_LOGD(TAG, "block index %u has recved", blockIndex);
        return NSTACKX_EAGAIN;
    }
    dFileCtx->blockBitmap[mainIndex] |= (1 << secIndex);
    return NSTACKX_EOK;
}

static void UnMarkMtpMpFileBlock(MtpFileCtx *dFileCtx, uint32_t blockIndex)
{
    int mainIndex = (blockIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = blockIndex & UINT8_BITWIDTH_MASK;
    dFileCtx->blockBitmap[mainIndex] &= ~(1 << secIndex);
}

static int32_t MtpDecodeMcastFileDataFrame(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray,
    const uint8_t *buf, McastFileDataFrame *hostdataframe)
{
    McastFileDataFrame *netdataframe = (McastFileDataFrame *)buf;
    hostdataframe->header.transId = ntohs(netdataframe->header.transId);
    hostdataframe->fileId = ntohs(netdataframe->fileId);
    hostdataframe->packetIndex = ntohs(netdataframe->packetIndex);
    hostdataframe->fileBlockSequence = ntohl(netdataframe->fileBlockSequence);
    hostdataframe->globalBlockIndex = be64toh(netdataframe->globalBlockIndex);
    hostdataframe->payloadLen = ntohs(netdataframe->payloadLen);
    DFILE_LOGD(TAG, "globalBlockIndex %d blockIndex %d packetIndex %d",
        hostdataframe->globalBlockIndex, hostdataframe->fileBlockSequence, hostdataframe->packetIndex);
    /* 检查 fileHash，过滤前一批次的残留报文 */
    if (hostdataframe->header.transId != mtpTransferTask->transId) {
        DFILE_LOGI(TAG, "transId mismatch, discard stale data. frame transId:%u, task transId:%u",
                   hostdataframe->header.transId, mtpTransferTask->transId);
        return NSTACKX_EAGAIN;
    }
    if (hostdataframe->fileId == 0 || hostdataframe->fileId > mtpTransferTask->fileNum) {
        /* 前一批次的残留数据，丢弃并继续接收 */
        DFILE_LOGW(TAG, "fileId is out of current task range, discard stale data. fileId:%d fileNum:%u",
                   hostdataframe->fileId, mtpTransferTask->fileNum);
        return NSTACKX_EAGAIN;
    }
    if (hostdataframe->fileBlockSequence > mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock) {
        DFILE_LOGE(TAG,
            "MCAST failed: blockIndex is too large, fileId:%d, blockIndex:%u, totalblock:%u", hostdataframe->fileId,
            hostdataframe->fileBlockSequence, mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock);
        return NSTACKX_EFAILED;
    }
    if (hostdataframe->payloadLen == 0 ||
        hostdataframe->payloadLen > mtpFileCtxArray[hostdataframe->fileId - 1].fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "MCAST failed: length is illegal, fileId:%d, length:%lu", hostdataframe->fileId,
            hostdataframe->payloadLen);
        return NSTACKX_EFAILED;
    }
    if (!mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
        return NSTACKX_EOK;
    }

    return NSTACKX_EOK;
}

static int32_t MtpDecodeFileLargeDataFrame(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray,
    const uint8_t *buf, FileLargeDataFrame *hostdataframe)
{
    FileLargeDataFrame *netdataframe = (FileLargeDataFrame *)buf;
    hostdataframe->fileId = ntohs(netdataframe->fileId);
    hostdataframe->blockSequence = ntohl(netdataframe->blockSequence);
    hostdataframe->payloadLen = be64toh(netdataframe->payloadLen);
    if (hostdataframe->fileId == 0 || hostdataframe->fileId > mtpTransferTask->fileNum) {
        DFILE_LOGE(TAG, "fileId is illegal, fileId:%d", hostdataframe->fileId);
        return NSTACKX_EFAILED;
    }
    if (hostdataframe->blockSequence > mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock - 1) {
        DFILE_LOGE(TAG, "blockIndex is too large, fileId:%d, blockIndex:%u",
                   hostdataframe->fileId, hostdataframe->blockSequence);
        return NSTACKX_EFAILED;
    }
    if (hostdataframe->payloadLen == 0 ||
        hostdataframe->payloadLen > mtpFileCtxArray[hostdataframe->fileId - 1].fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "length is illegal, fileId:%d, length:%lu", hostdataframe->fileId, hostdataframe->payloadLen);
        return NSTACKX_EFAILED;
    }
    if (!mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
        return NSTACKX_EOK;
    }
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    size_t frameSize = (mtpTransferTask->mtpSession->msgSize - frameOffset);
    if (((uint64_t)hostdataframe->blockSequence * frameSize + hostdataframe->payloadLen) >
        mtpFileCtxArray[hostdataframe->fileId - 1].fileListEntry.fileSize) {
        DFILE_LOGW(TAG, "frame invalid file id: %u", hostdataframe->fileId);
        return NSTACKX_EINVAL;
    }
    if (!((hostdataframe->blockSequence < mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock - 1 &&
        hostdataframe->payloadLen == frameSize) ||
        (hostdataframe->blockSequence == mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock - 1 &&
        hostdataframe->payloadLen <= frameSize))) {
        DFILE_LOGW(TAG, "frame invalid blockSequence: %u, payloadLen: %lu msgSize %lu totalBlock %d",
            hostdataframe->blockSequence, hostdataframe->payloadLen, frameSize,
            mtpFileCtxArray[hostdataframe->fileId - 1].totalBlock);
        return NSTACKX_EINVAL;
    }

    return NSTACKX_EOK;
}

static int32_t MtpDecodeRtxFileLargeDataFrame(const MtpTransferTask *mtpTransferTask, const MtpFileCtx *mtpFileCtxArray,
    const uint8_t *buf, RtxFileLargeDataFrame *retransframe)
{
    (void)mtpTransferTask;
    (void)mtpFileCtxArray;
    RtxFileLargeDataFrame *netdataframe = (RtxFileLargeDataFrame *)buf;
    retransframe->fileId = ntohs(netdataframe->fileId);
    retransframe->globalBlockIndex = ntohl(netdataframe->globalBlockIndex);
    retransframe->packetIndex = ntohs(netdataframe->packetIndex);
    retransframe->fileBlockSequence = ntohl(netdataframe->fileBlockSequence);
    retransframe->payloadLen = ntohs(netdataframe->payloadLen);
    uint16_t tmpGlobalBlockIndex = retransframe->globalBlockIndex % MCAST_N_BLOCK;

    if (retransframe->fileId == 0 || retransframe->fileId > mtpTransferTask->fileNum) {
        DFILE_LOGE(TAG, "fileId is illegal, fileId:%d", retransframe->fileId);
        return NSTACKX_EFAILED;
    }
    if (retransframe->fileBlockSequence > mtpFileCtxArray[retransframe->fileId - 1].totalBlock - 1) {
        DFILE_LOGE(TAG, "blockIndex is too large, fileId:%d, blockIndex:%u",
                   retransframe->fileId, retransframe->fileBlockSequence);
        return NSTACKX_EFAILED;
    }
    if (retransframe->globalBlockIndex > g_multicastGroup.mcastSendProgress.EndGlobalBlockIndex ||
        retransframe->globalBlockIndex < g_multicastGroup.mcastSendProgress.StartGlobalBlockIndex) {
        DFILE_LOGE(TAG, "globalBlockIndex is too large or too small, fileId:%d, globalBlockIndex:%u, blockIndex:%u",
                   retransframe->fileId, retransframe->globalBlockIndex, retransframe->fileBlockSequence);
        return NSTACKX_EFAILED;
    }
    if (retransframe->packetIndex > mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]) {
        DFILE_LOGE(TAG, "blockIndex is too large, fileId:%d, globalBlockIndex:%u, blockIndex:%u packetIndex: %u, "
            "bitmapLen %u", retransframe->fileId, retransframe->globalBlockIndex,
            retransframe->fileBlockSequence, retransframe->packetIndex,
            mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]);
        return NSTACKX_EFAILED;
    }
    if (retransframe->payloadLen == 0 ||
        retransframe->payloadLen > mtpFileCtxArray[retransframe->fileId - 1].fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "length is illegal, fileId:%d, length:%lu", retransframe->fileId, retransframe->payloadLen);
        return NSTACKX_EFAILED;
    }

    DFILE_LOGD(TAG, "MCAST Recv RtxFileLargeDataFrame Header global %lu block %lu packet %lu len %llu",
        retransframe->globalBlockIndex, retransframe->fileBlockSequence, retransframe->packetIndex,
        retransframe->payloadLen);
    return NSTACKX_EOK;
}

static int32_t MtpDecodeFileTransferNotifyDoneFrame(const MtpTransferTask *mtpTransferTask,
    const MtpFileCtx *mtpFileCtxArray, const uint8_t *buf, FileTransferNotifyDoneFrame *transferNotifyDoneFrame)
{
    (void)mtpTransferTask;
    (void)mtpFileCtxArray;
    FileTransferNotifyDoneFrame *netdataframe = (FileTransferNotifyDoneFrame *)buf;
    transferNotifyDoneFrame->notifyType = ntohs(netdataframe->notifyType);
    transferNotifyDoneFrame->StartGlobalBlockIndex = ntohl(netdataframe->StartGlobalBlockIndex);
    transferNotifyDoneFrame->EndGlobalBlockIndex = ntohl(netdataframe->EndGlobalBlockIndex);
    transferNotifyDoneFrame->payloadLen = ntohl(netdataframe->payloadLen);
    pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastUpdateLock);
    g_multicastGroup.mcastSendProgress.StartGlobalBlockIndex = transferNotifyDoneFrame->StartGlobalBlockIndex;
    g_multicastGroup.mcastSendProgress.EndGlobalBlockIndex = transferNotifyDoneFrame->EndGlobalBlockIndex;
    pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastUpdateLock);
    if (transferNotifyDoneFrame->StartGlobalBlockIndex > transferNotifyDoneFrame->EndGlobalBlockIndex ||
        transferNotifyDoneFrame->EndGlobalBlockIndex -
        transferNotifyDoneFrame->StartGlobalBlockIndex > MCAST_N_BLOCK) {
        DFILE_LOGE(TAG, "MCAST transferNotifyDoneFrame global blockindex is invalid! start %u end %u",
            transferNotifyDoneFrame->StartGlobalBlockIndex, transferNotifyDoneFrame->EndGlobalBlockIndex);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t InitMtpRecvFileCtxBitmaps(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx, uint32_t *emptyFileNum, uint32_t blockSize)
{
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
        FileListSetFileReceiveSuccess(dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, mtpFileCtx) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        *emptyFileNum = *emptyFileNum + 1;
        return NSTACKX_EOK;
    }
    mtpFileCtx->totalBlock = (uint32_t)((mtpFileCtx->fileListEntry.fileSize - 1) / blockSize + 1);
    mtpFileCtx->blockBitmapSize = ((mtpFileCtx->totalBlock - 1) >> UINT8_BITWIDTH_SHIFT) + 1;
    mtpFileCtx->blockBitmap = calloc(mtpFileCtx->blockBitmapSize, sizeof(char));
    if (mtpFileCtx->blockBitmap == NULL) {
        DFILE_LOGE(TAG, "mtp file bitmap calloc failed, bitmap size=%u", mtpFileCtx->blockBitmapSize);
        mtpFileCtx->ino = 0;
        return NSTACKX_ENOMEM;
    }
    return NSTACKX_EOK;
}

int32_t GetNextFileCtx(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray,
    uint16_t fileId, MtpRecvFileCtx *ctx)
{
    bool isDpa = mtpTransferTask->mtpSession->isDpaEnable;
    if (isDpa && !mtpTransferTask->mtpSession->localUseDpa) {
        return NSTACKX_EOK;
    }
    if (isDpa && PthreadMutexLock(&mtpTransferTask->lock) != 0) {
        DFILE_LOGE(TAG, "lock failed");
        return NSTACKX_EFAILED;
    }
    while (fileId > ctx->maxFileIndex) {
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[ctx->maxFileIndex];
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "server read mintp file ctx failed!");
            goto FAIL;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "server pipe get file fd is wrong");
            goto FAIL;
        }
        mtpTransferTask->fdList[ctx->maxFileIndex] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[ctx->maxFileIndex] = curMtpFileCtx->mtpFileId;
        uint32_t emptyFileNum = 0;
        if (InitMtpRecvFileCtxBitmaps(mtpTransferTask, curMtpFileCtx, &emptyFileNum,
            mtpTransferTask->mtpSession->msgSize - sizeof(FileLargeDataFrame)) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "InitMtpRecvFileCtxBitmaps failed");
            goto FAIL;
        }
        ctx->maxFileIndex += 1;
    }
    if (isDpa) {
        PthreadMutexUnlock(&mtpTransferTask->lock);
    }
    return NSTACKX_EOK;
FAIL:
    if (isDpa) {
        PthreadMutexUnlock(&mtpTransferTask->lock);
    }
    return NSTACKX_EFAILED;
}

static void NotifyDpaThreadRecvFile(MtpSession *mtpSession, uint16_t fileId, bool isDpaData)
{
    if (mtpSession->isDpaEnable && !mtpSession->localUseDpa && isDpaData) {
        UpdateRecvFileListCtx *ctx = calloc(1, sizeof(UpdateRecvFileListCtx));
        if (ctx == NULL) {
            DFILE_LOGE(TAG, "calloc UpdateRecvFileListCtx failed");
            return;
        }
        ctx->mtpSession = mtpSession;
        ctx->fileId = fileId;
        if (MtpPostEvent(mtpSession->dpaCtx->node, NotifyDpaThreadUpdateRecvFileList, (void *)ctx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "NotifyDpaThreadUpdateRecvFileList failed");
            free(ctx);
        }
    }
}

static int32_t MtpMpRecvFileNonZeroCopy(MtpTransferTask *mtpTransferTask, Buffer *buffer,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileCtx *ctx, int16_t sockId)
{
    uint8_t *data = buffer->data;
    FileLargeDataFrame *filedata = (FileLargeDataFrame *)data;
    FileLargeDataFrame hostdataframe;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpTransferTask->emptyFileNum == 0 &&
        GetNextFileCtx(mtpTransferTask, mtpFileCtxArray, ntohs(filedata->fileId), ctx) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (MtpDecodeFileLargeDataFrame(mtpTransferTask, mtpFileCtxArray,
        data, &hostdataframe) != NSTACKX_EOK) {
        return NSTACKX_EAGAIN;
    }

    uint64_t recvRet = hostdataframe.payloadLen;
    if (recvRet == 0) {
        DFILE_LOGW(TAG, "recvRet: %llu", recvRet);
        return NSTACKX_EOK;
    }
    MtpFileCtx *mtpFileCtx = &mtpFileCtxArray[hostdataframe.fileId - 1];
    if (MarkMtpMpFileBlock(mtpFileCtx, hostdataframe.blockSequence) != NSTACKX_EOK) {
        DFILE_LOGD(TAG, "sock: %d, MarkMtpMpFileBlock", sockId);
        return NSTACKX_EAGAIN;
    }

    int32_t ret = NSTACKX_EFAILED;
    uint32_t seq = hostdataframe.blockSequence;
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    uint32_t blocksize = (uint32_t)(mtpSession->msgSize - frameOffset);
    uint64_t fileOffset = (uint64_t)seq * blocksize;
    DFILE_LOGD(TAG, "cnt: %d, recv sockid: %u, fileid %d, blockIndex:%u,"
        "fileOffset:%llu, datalen: %d, fizesize: %llu, totalwrite: %llu, canRecvData:%d",
        LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]),
        sockId, mtpFileCtx->fileListEntry.fileId,
        seq, fileOffset, recvRet, mtpFileCtx->fileListEntry.fileSize, mtpFileCtx->totalWrite,
        NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].canRecvData));
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
    FileListSetFileReceiveProcessing(dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
    ctx->fileFd = mtpFileCtx->fd;
    ctx->totalWrite = fileOffset;
#ifdef ENABLE_IOURING
    if (mtpFileCtx->fileListEntry.fileSize >= USE_IO_URING_MAX_FILESIZE || mtpSession->dFileSession->notUseIoUring) {
        ret = MtpWriteFile(ctx, filedata->blockPayload, (int)recvRet);
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], buffer->bufferId);
        if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].canRecvData) &&
            HasEnoughBufferToRecv(mtpSession, sockId)) {
            NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 1);
            ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, EPOLLIN, sockId);
            DFILE_LOGD(TAG, "set EPOLLIN");
        }
    } else {
        ret = MtpMpWriteSQE(mtpSession, mtpFileCtx->fd, fileOffset, recvRet, sockId, buffer);
    }
#else
    ret = MtpWriteFile(ctx, filedata->blockPayload, (int)recvRet);
#endif
    if (ret != NSTACKX_EOK) {
        UnMarkMtpMpFileBlock(mtpFileCtx, hostdataframe.blockSequence);
        return ret;
    }
    mtpTransferTask->bytesTransferred += recvRet;
    mtpFileCtx->totalWrite += recvRet;
    ctx->recvDataPerRound += recvRet;
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred, recvRet, sockId);
    if (mtpFileCtx->totalWrite == mtpFileCtx->fileListEntry.fileSize) {
        ctx->fileRecvNum += 1;
        ctx->recvDataPerRound = MTP_RECV_DATA_PER_ROUND;
#ifdef ENABLE_IOURING
        if (ctx->fileRecvNum % OPENFD_PRINT_MAX == 0) {
            MtpSession *mtpSession = mtpTransferTask->mtpSession;
            struct io_uring *ring0 = &mtpSession->libUring[0].ring;
            int32_t cqeCnt0 = (*ring0->cq.ktail - *ring0->cq.khead);
            int32_t sqeCnt0 = (*ring0->sq.ktail - *ring0->sq.khead);
            struct io_uring *ring1 = &mtpSession->libUring[1].ring;
            int32_t cqeCnt1 = (*ring1->cq.ktail - *ring1->cq.khead);
            int32_t sqeCnt1 = (*ring1->sq.ktail - *ring1->sq.khead);
            DFILE_LOGI(TAG, "sockid %d fileRecvNum: %u, fileid: %u, "
                "sockid 0, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, noConsumeEntries: %d, "
                "sockid 1, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, noConsumeEntries: %d",
                sockId, ctx->fileRecvNum, mtpFileCtx->fileListEntry.fileId,
                LfQueueGetCnt(&mtpSession->freeQueueBuffers[0]), cqeCnt0, sqeCnt0,
                NSTACKX_ATOM_FETCH(&mtpSession->libUring[0].noConsumeEntries),
                LfQueueGetCnt(&mtpSession->freeQueueBuffers[1]), cqeCnt1, sqeCnt1,
                NSTACKX_ATOM_FETCH(&mtpSession->libUring[1].noConsumeEntries));
        }
#endif
        FileListSetFileReceiveSuccess(dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, mtpFileCtx) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t MtpCalRecvLenAndRecv(int sockfd, uint8_t *buf, int maxFrameSize, int64_t lengthLeft)
{
    int recvLen = maxFrameSize;
    if (lengthLeft == 0) {
        recvLen = sizeof(FileLargeDataFrame);
    } else if (lengthLeft < maxFrameSize) {
        recvLen = lengthLeft;
    }
    return (int32_t)recv(sockfd, buf, recvLen, 0);
}

static int32_t MtpWriteFileUnordered(const MtpSession *mtpSession, int32_t fileFd, const uint8_t *buf,
    int64_t length, int64_t offset)
{
    int64_t written = 0;
    do {
        ssize_t ret = pwrite64(fileFd, buf + written, length - written, (off_t)(offset + written));
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "mtp write unordered failed: ret %lld, fd:%d, errno %d", ret, fileFd, errno);
            return ret;
        }
        written += ret;
    } while (!MtpSessionCheckCloseFlag(mtpSession) && written < length);
    if (written < length) {
        DFILE_LOGE(TAG, "mtp write unordered failed: written %d length %lld", written, length);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CheckFileRecvDoneAndPost(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileUnorderedCtx *ctx, FileLargeDataFrame *hostdataframe)
{
    MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[hostdataframe->fileId - 1];
    MarkMtpFileBlock(curMtpFileCtx, hostdataframe->blockSequence);
    uint64_t tmpTrans = 0;
    if (hostdataframe->blockSequence == curMtpFileCtx->totalBlock - 1) {
        tmpTrans = (curMtpFileCtx->fileListEntry.fileSize - (uint64_t)hostdataframe->blockSequence * FILE_BLOCK_SIZE);
    } else {
        tmpTrans = FILE_BLOCK_SIZE;
    }
    mtpTransferTask->bytesTransferred += tmpTrans;
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred, (uint64_t)tmpTrans, 0);
    DFILE_LOGD(TAG, "CheckFileRecvDoneAndPost file %u blockIndex %u bytesTransferred %llu",
        hostdataframe->fileId, hostdataframe->blockSequence, mtpTransferTask->bytesTransferred);
    if ((hostdataframe->blockSequence == 0 && hostdataframe->payloadLen > FILE_BLOCK_SIZE) ||
        (IsMtpFileAllMarked(curMtpFileCtx))) {
        ctx->fileRecvNum++;
        DFILE_LOGI(TAG, "MCAST recv file success, fd:%d fileId %u, recvNum %u",
            curMtpFileCtx->fd, curMtpFileCtx->fileListEntry.fileId, ctx->fileRecvNum);
        DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
        FileListSetFileReceiveSuccess(dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, curMtpFileCtx) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t SendReTransferPacketFrame(MtpTransferTask *mtpTransferTask, SocketDesc sockfd,
    uint32_t StartGlobalBlockIndex, uint32_t EndGlobalBlockIndex, uint16_t sockId, uint32_t *losscnt)
{
    if (mtpTransferTask->mtpSession->mtpSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }

    DFILE_LOGI(TAG, "MCAST sid %u start to retrans start = %lu, end = %lu",
        mtpTransferTask->mtpSession->dFileSession->sessionId, StartGlobalBlockIndex, EndGlobalBlockIndex);
    uint32_t detailenPerBlock = sizeof(PacketLostDetail) + MCAST_PACKET_BITMAP_SIZE;
    uint32_t palyloadlen = detailenPerBlock * (EndGlobalBlockIndex - StartGlobalBlockIndex + 1);
    uint32_t sendLen = sizeof(FileReTransferPacketFrame) + palyloadlen;
    sendLen = sendLen + 7;
    DFILE_LOGI(TAG, "MCAST retransferpacket frame size %lu sendLen %lu", sendLen, palyloadlen);
    FileReTransferPacketFrame *reTransferPacketFrame = (FileReTransferPacketFrame *)calloc(1, sendLen);
    if (reTransferPacketFrame == NULL) {
        DFILE_LOGE(TAG, "calloc FileRetransferAckFrame failed");
        return NSTACKX_EFAILED;
    }

    reTransferPacketFrame->header.type = NSTACKX_DFILE_FILE_PACKET_BITMAP_FRAME;
    reTransferPacketFrame->StartGlobalBlockIndex = htonl(StartGlobalBlockIndex);
    reTransferPacketFrame->EndGlobalBlockIndex = htonl(EndGlobalBlockIndex);
    reTransferPacketFrame->payloadLen = htonl(palyloadlen);
    reTransferPacketFrame->header.transId = htons(mtpTransferTask->transId);
    reTransferPacketFrame->mcastValidByteRound = htonl(mtpTransferTask->bytesReceivedValidMcast);
    mtpTransferTask->bytesReceivedValidMcast = 0;

    pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastUpdateLock);
    for (int i = StartGlobalBlockIndex; i <= EndGlobalBlockIndex; i++) {
        uint16_t tmpGlobalBlockIndex = (uint16_t)(i % MCAST_N_BLOCK);
        PacketLostDetail *pDetail =
            (PacketLostDetail *)(reTransferPacketFrame->detail + (i - StartGlobalBlockIndex) * detailenPerBlock);
        pDetail->fileId = htons(g_multicastGroup.mcastSendProgress.fileId[tmpGlobalBlockIndex]);
        pDetail->blockSequence = htonl((uint32_t)(g_multicastGroup.mcastSendProgress.blockIndex[tmpGlobalBlockIndex]));
        uint16_t size = MCAST_PACKET_BITMAP_SIZE;
        pDetail->packetBitmapLen = htonl(size);
        memcpy_s(pDetail->lossBitmap, size, mtpTransferTask->packetBitmap[tmpGlobalBlockIndex], size);
        DFILE_LOGD(TAG, "reTransferPacketFrame global %d block %d fd %d detail %d size %u", i,
            g_multicastGroup.mcastSendProgress.blockIndex[tmpGlobalBlockIndex],
            g_multicastGroup.mcastSendProgress.fileId[tmpGlobalBlockIndex], detailenPerBlock, size);
    }
    pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastUpdateLock);
    (*losscnt) = 0;
    uint32_t all_cnt = 0;
    for (uint32_t i = StartGlobalBlockIndex; i <= EndGlobalBlockIndex; i++) {
        uint16_t tmpGlobalBlockIndex = i % MCAST_N_BLOCK;
        for (uint32_t j = 0; j < mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]; j++) {
            all_cnt++;
            PacketLostDetail *pDetail =
                (PacketLostDetail *)(reTransferPacketFrame->detail + (i - StartGlobalBlockIndex) * detailenPerBlock);
            if (!IsMtpMcastBitMapPacketMarked(pDetail->lossBitmap,
                mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex], j)) {
                (*losscnt)++;
            }
        }
    }
    DFILE_LOGI(TAG, "MCAST sid %u start to retrans start = %u, end = %u losscnt %u allcnt %u",
        mtpTransferTask->mtpSession->dFileSession->sessionId, StartGlobalBlockIndex, EndGlobalBlockIndex,
        (*losscnt), all_cnt);
    int ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)reTransferPacketFrame, sendLen, sendLen);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send MCAST bitmap failed: %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    DFILE_LOGI(TAG,
        "MCAST send reTransferPacketFrame success start = %u, end = %u losscnt %u",
        StartGlobalBlockIndex, EndGlobalBlockIndex, (*losscnt));
    free(reTransferPacketFrame);
    return ret;
}

static int32_t SendFileRetransferAck(MtpTransferTask *mtpTransferTask, SocketDesc sockfd, uint16_t sockId)
{
    if (mtpTransferTask->mtpSession->mtpSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }
    uint32_t sendLen = sizeof(FileRetransferAckFrame);
    FileRetransferAckFrame *retransferAckFrame = (FileRetransferAckFrame *)calloc(1, sendLen);
    if (retransferAckFrame == NULL) {
        DFILE_LOGE(TAG, "calloc FileRetransferAckFrame failed");
        return NSTACKX_EFAILED;
    }
    retransferAckFrame->header.type = NSTACKX_DFILE_RETRANSFER_ACK_FRAME;
    retransferAckFrame->header.transId = htons(mtpTransferTask->transId);
    retransferAckFrame->header.length = htons((uint16_t)(sendLen - sizeof(DFileFrameHeader)));

    int ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)retransferAckFrame, (int)sendLen, sendLen);
    free(retransferAckFrame);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send filen retrans ack failed: %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    return ret;
}

static int MarkMtpMcastPacket(MtpTransferTask *mtpTransferTask, uint32_t bitmapIndex, uint32_t packetIndex)
{
    if (packetIndex > mtpTransferTask->packetBitmapLen[bitmapIndex]) {
        DFILE_LOGE(TAG, "block index %u is exceed the limitation %u",
            packetIndex, mtpTransferTask->packetBitmapLen[bitmapIndex]);
        return NSTACKX_TRUE;
    }
    int mainIndex = (int)(packetIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = packetIndex & UINT8_BITWIDTH_MASK;
    int ret = ((mtpTransferTask->packetBitmap[bitmapIndex][mainIndex] & (1 << secIndex)) != 0);
    mtpTransferTask->packetBitmap[bitmapIndex][mainIndex] |= (1 << secIndex);

    return ret;
}

static int IsMtpMcastPacketMarked(const MtpTransferTask *mtpTransferTask, uint32_t bitmapIndex, uint32_t packetIndex)
{
    if (packetIndex > mtpTransferTask->packetBitmapLen[bitmapIndex]) {
        DFILE_LOGE(TAG, "MCAST failed: block index %u packet %u is exceed the limitation",
            bitmapIndex, packetIndex);
        return NSTACKX_TRUE;
    }
    int mainIndex = (int)(packetIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = packetIndex & UINT8_BITWIDTH_MASK;
    return ((mtpTransferTask->packetBitmap[bitmapIndex][mainIndex] & (1 << secIndex)) != 0);
}

static int IsMtpMcastBitMapPacketMarked(const uint8_t *packetBitmap, uint32_t bitmapLen, uint32_t packetIndex)
{
    if (packetIndex > bitmapLen) {
        DFILE_LOGE(TAG, "block index %u is exceed the limitation", packetIndex);
        return NSTACKX_TRUE;
    }
    int mainIndex = (int)(packetIndex >> UINT8_BITWIDTH_SHIFT);
    int secIndex = packetIndex & UINT8_BITWIDTH_MASK;
    return ((packetBitmap[mainIndex] & (1 << secIndex)) != 0);
}

static int32_t DFileMcastCheckBitmap(MtpTransferTask *mtpTransferTask, uint32_t bitmapIndex, uint32_t bitmapLen)
{
    for (uint32_t i = 0; i < bitmapLen; i++) {
        if (!IsMtpMcastPacketMarked(mtpTransferTask, bitmapIndex, i)) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static uint32_t McastCheckBatchReceived(MtpTransferTask *mtpTransferTask, uint32_t fileId, uint32_t fileBlockSequence,
    uint32_t globalBlockIndex, struct DFileMcastSendProgress *mcastSendProgress,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileUnorderedCtx *ctx, McastRecvFrameCtx *mcastRecvFrameCtx)
{
    bool batchAllReceived = 1;
    MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[fileId - 1];
    uint32_t packetBitmapLen = mtpTransferTask->packetBitmapLen[globalBlockIndex];
    if ((DFileMcastCheckBitmap(mtpTransferTask, globalBlockIndex, packetBitmapLen) != NSTACKX_EOK)) {
        return NSTACKX_EOK;
    }
    bool isAlreadyMarked = IsMtpFileBlockMarked(curMtpFileCtx, fileBlockSequence);
    MarkMtpFileBlock(curMtpFileCtx, fileBlockSequence);
    DFILE_LOGD(TAG, "IsMtpFileAllMarked fileId %u blockindex %d total block %d bytesTransferred %llu",
        fileId, fileBlockSequence, curMtpFileCtx->totalBlock, mtpTransferTask->bytesTransferred);
    for (int i = mcastSendProgress->StartGlobalBlockIndex; i <= mcastSendProgress->EndGlobalBlockIndex; i++) {
        uint16_t tmpGlobalBlockIndex = (uint16_t)(i % MCAST_N_BLOCK);
        if (mcastSendProgress->fileId[tmpGlobalBlockIndex] == 0 ||
            !IsMtpFileBlockMarked(&mtpFileCtxArray[mcastSendProgress->fileId[tmpGlobalBlockIndex] - 1],
            (uint32_t)mcastSendProgress->blockIndex[tmpGlobalBlockIndex])) {
            DFILE_LOGI(TAG, "i %u fileId %u blockIndex %u bitmaplen %u not marked",
                i, mcastSendProgress->fileId[tmpGlobalBlockIndex],
                mcastSendProgress->blockIndex[tmpGlobalBlockIndex],
                mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]);
            batchAllReceived = 0;
            break;
        }
        DFILE_LOGD(TAG, "i %u fileId %u blockIndex %u bitmaplen %u marked",
            i, mcastSendProgress->fileId[tmpGlobalBlockIndex],
            mcastSendProgress->blockIndex[tmpGlobalBlockIndex],
            mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]);
    }
    if (batchAllReceived) {
        SendFileRetransferAck(mtpTransferTask, ctx->sockfd, 0);
        DFILE_LOGI(TAG, "MCAST batchAllReceived!! bytesTransferred %llu", mtpTransferTask->bytesTransferred);
        for (int i = 0; i < MCAST_N_BLOCK; i++) {
            if (mtpTransferTask->packetBitmap[i] == NULL) {
                DFILE_LOGE(TAG, "MCAST mcastSendProgress packetBitmap calloc failed");
                DestroyAllPacketBitmaps(mtpTransferTask);
                return NSTACKX_EFAILED;
            }
            (void)memset_s(mtpTransferTask->packetBitmap[i], MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
        }
        (void)memset_s(&mtpTransferTask->packetBitmapLen,
            sizeof(mtpTransferTask->packetBitmapLen), 0, sizeof(mtpTransferTask->packetBitmapLen));
        (void)memset_s(&mcastSendProgress->fileId,
            sizeof(mcastSendProgress->fileId), 0, sizeof(mcastSendProgress->fileId));
        (void)memset_s(&mcastSendProgress->blockIndex,
            sizeof(mcastSendProgress->blockIndex), 0, sizeof(mcastSendProgress->blockIndex));
        (void)memset_s(&mcastSendProgress->globalBlockIndex,
            sizeof(mcastSendProgress->globalBlockIndex), 0, sizeof(mcastSendProgress->globalBlockIndex));
    }
    if (IsMtpFileAllMarked(curMtpFileCtx) && !isAlreadyMarked) {
        ctx->fileRecvNum++;
        DFILE_LOGI(TAG, "MCAST recv file success, fd:%d fileId %u, recvNum %u",
            curMtpFileCtx->fd, curMtpFileCtx->fileListEntry.fileId, ctx->fileRecvNum);
        DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
        FileListSetFileReceiveSuccess(dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, curMtpFileCtx) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        if (ctx->fileRecvNum + mcastRecvFrameCtx->invalidFileNum >= mtpTransferTask->fileNum &&
            !batchAllReceived) {
            SendFileRetransferAck(mtpTransferTask, ctx->sockfd, 0);
        }
    }
    return NSTACKX_EOK;
}

static bool mcastReceivedLastBatch(const struct timespec *t1, const struct timespec *t2, long long time_diff)
{
    // 计算纳秒差值
    long long diff = (t2->tv_sec - t1->tv_sec) * 1000000000LL + (t2->tv_nsec - t1->tv_nsec);

    // 取绝对值
    if (diff < 0) {
        diff = -diff;
    }

    // 20ms = 20,000,000 纳秒
    return diff > time_diff;
}

static int32_t McastUpdateByteTransferred(MtpTransferTask *mtpTransferTask, MtpFileCtx *curMtpFileCtx,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileUnorderedCtx *ctx, McastRecvFrameCtx *mcastRecvFrameCtx)
{
    uint64_t tmpBlockSize = GetMinFrameSize(FILE_BLOCK_SIZE,
        curMtpFileCtx->fileListEntry.fileSize - (uint64_t)mcastRecvFrameCtx->fileBlockSequence * FILE_BLOCK_SIZE);
    uint64_t tmpTrans = GetMinFrameSize(MSG_SIZE_MCAST,
        tmpBlockSize - (uint64_t)mcastRecvFrameCtx->packetIndex * MSG_SIZE_MCAST);
    curMtpFileCtx->totalSend += tmpTrans;
    if (mtpTransferTask->bytesTransferred + tmpTrans > mtpTransferTask->totalBytes &&
        mcastRecvFrameCtx->packetIndex % MCAST_DEBUG_INTERVAL == 0) {
        DFILE_LOGE(TAG,
            "MCAST failed: McastUpdateByteTransferred globalBlockIndex %lu fileId %u blockIndex %lu packetIndex "
            "%u recvType %u bytesTransferred %llu tmpTrans %llu sum %llu",
            mcastRecvFrameCtx->globalBlockIndex,
            mcastRecvFrameCtx->fileId,
            mcastRecvFrameCtx->fileBlockSequence, mcastRecvFrameCtx->packetIndex, mcastRecvFrameCtx->recvType,
            mtpTransferTask->bytesTransferred, tmpTrans, mtpTransferTask->bytesTransferred + tmpTrans);
    }
    uint64_t tmpTransMcast = mcastRecvFrameCtx->recvType ? 0 : tmpTrans;
    mtpTransferTask->bytesTransferred += tmpTrans;
    mtpTransferTask->bytesTransferredMcast += tmpTransMcast;
    mtpTransferTask->bytesReceivedValidMcast += tmpTransMcast;
    MtpRefreshBytesTransferredMcast(mtpTransferTask, mtpTransferTask->bytesTransferred,
        mtpTransferTask->bytesTransferredMcast, NSTACKX_TRUE);

    DFILE_LOGD(TAG,
        "MCAST RtxFileLargeDataFrame globalBlockIndex %lu fileId %u blockIndex %lu packetIndex "
        "%lu recvType %u", mcastRecvFrameCtx->globalBlockIndex, mcastRecvFrameCtx->fileId,
        mcastRecvFrameCtx->fileBlockSequence, mcastRecvFrameCtx->packetIndex, mcastRecvFrameCtx->recvType);

    return (int32_t)McastCheckBatchReceived(mtpTransferTask,
        mcastRecvFrameCtx->fileId, mcastRecvFrameCtx->fileBlockSequence,
        mcastRecvFrameCtx->tmpGlobalBlockIndex, &g_multicastGroup.mcastSendProgress, mtpFileCtxArray,
        ctx, mcastRecvFrameCtx);
}

static int32_t MtpRecvFileUnorderedInner(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileUnorderedCtx *ctx, uint32_t emptyFileNum)
{
    DFILE_LOGI(TAG, "MtpRecvFileUnorderedInner");
    int64_t lengthLeft = 0;
    int64_t offset = 0;
    int32_t fileFd = 0;
    FileLargeDataFrame hostdataframe;
    RtxFileLargeDataFrame retransframe;
    FileTransferNotifyDoneFrame transferNotifyDoneFrame;
    uint8_t type = 0;
    int32_t ret = NSTACKX_EFAILED;
    uint8_t *mcast_buf = (uint8_t *)calloc(FILE_BLOCK_SIZE, sizeof(uint8_t));
    if (mcast_buf == NULL) {
        DFILE_LOGE(TAG, "calloc MCAST buffer failed");
        return NSTACKX_EFAILED;
    }
    uint32_t losscnt = 0;
    uint8_t *buf = mcast_buf;
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    bool flag = false;
    uint32_t duplicatePacketCnt = 0;
    uint32_t errFileNum = 0;
    DFILE_LOGD(TAG, "MCAST start to check file state");
    for (uint32_t i = 0; i < mtpTransferTask->fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[i];
        DFILE_LOGD(TAG, "MCAST specstate i %u, state %d", i, curMtpFileCtx->fileListEntry.specState);
        if(curMtpFileCtx->fileListEntry.specState == DFILE_SPEC_STATE_OPEN_FAIL) {
            mtpTransferTask->dFileTrans->fileList->list[i].fileError = NSTACKX_EFAILED;
            errFileNum++;
        }
    }
    do {
        int recvRet = MtpCalRecvLenAndRecv(ctx->sockfd, buf, ctx->mtpSession->maxFrameSize, lengthLeft);
        if (recvRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "mtp recv file failed ret:%d, fd:%d, errno:%d", ret, ctx->sockfd, errno);
            free(mcast_buf);
            return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
        } else if (recvRet == 0) {
            DFILE_LOGE(TAG, "mtp recv file ret = 0, errno:%d", errno);
            free(mcast_buf);
            return NSTACKX_EFAILED;
        }
        if (lengthLeft == 0) {
            DFileFrameHeader *header = (DFileFrameHeader *)buf;
            type = header->type;
            if (type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME &&
                MtpDecodeFileLargeDataFrame(mtpTransferTask, mtpFileCtxArray, buf, &hostdataframe) == NSTACKX_EOK) {
                offset = ((int64_t)hostdataframe.blockSequence) * FILE_BLOCK_SIZE;
                fileFd = mtpFileCtxArray[hostdataframe.fileId - 1].fd;
                lengthLeft = hostdataframe.payloadLen;
                DFILE_LOGI(TAG, "MCAST Recv FileLargeDataFrame Header len %d fileId %u blockIndex %u",
                    recvRet, hostdataframe.fileId, hostdataframe.blockSequence);
                continue;
            } else if (type == NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME) {
                ret = MtpDecodeRtxFileLargeDataFrame(mtpTransferTask, mtpFileCtxArray, buf, &retransframe);
                flag = (ret == NSTACKX_EOK);
                offset = ((int64_t)retransframe.fileBlockSequence) * FILE_BLOCK_SIZE +
                         ((int64_t)retransframe.packetIndex) * MSG_SIZE_MCAST;

                fileFd = mtpFileCtxArray[retransframe.fileId - 1].fd;
                lengthLeft = retransframe.payloadLen;
                continue;
            } else if (type == NSTACKX_DFILE_ALL_FILE_TRANSFER_DONE_NOTIFY &&
                       MtpDecodeFileTransferNotifyDoneFrame(
                           mtpTransferTask, mtpFileCtxArray, buf, &transferNotifyDoneFrame) == NSTACKX_EOK) {
                DFILE_LOGI(TAG, "FileTransferNotifyDoneFrame received len %u done ? %d",
                    transferNotifyDoneFrame.payloadLen, mtpTransferTask->mcastDone);
                lengthLeft = transferNotifyDoneFrame.payloadLen;
                continue;
            }
            DFILE_LOGI(TAG, "type error %u", type);
            free(mcast_buf);
            return NSTACKX_EFAILED;
        }

        lengthLeft -= recvRet;
        if (type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME || type == NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME) {
            if (!flag && type == NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME) {
                DFILE_LOGI(TAG, "MCAST flag %u Recv payload type = %u fileFd %u offset %u len %u", flag, type, fileFd, offset, recvRet);
                continue;
            }
            ret = MtpWriteFileUnordered(ctx->mtpSession, fileFd, buf, recvRet, offset);
            if (ret != NSTACKX_EOK) {
                free(mcast_buf);
                return ret;
            }
        } else if (type == NSTACKX_DFILE_ALL_FILE_TRANSFER_DONE_NOTIFY) {
            if (recvRet != sizeof(mtpTransferTask->packetBitmapLen)) {
                DFILE_LOGE(TAG, "recv failed len %d recvret %d",
                    sizeof(mtpTransferTask->packetBitmapLen), recvRet);
            }
            DFILE_LOGE(TAG, "MCAST transferNotifyDoneFrame received, type %d %u",
                type, sizeof(mtpTransferTask->packetBitmapLen));
            uint32_t *peerPacketBitmaplen = (uint32_t *)buf;
            pthread_mutex_lock(&mcastSendProgress->mcastUpdateLock);
            for (uint32_t i = transferNotifyDoneFrame.StartGlobalBlockIndex; i <= transferNotifyDoneFrame.EndGlobalBlockIndex; ++i) {
                uint16_t tmpGlobalBlockIndex = i % MCAST_N_BLOCK;
                mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex] = peerPacketBitmaplen[tmpGlobalBlockIndex];
                if (i > g_multicastGroup.mcastSendProgress.globalBlockIndex[tmpGlobalBlockIndex]) {
                    memset_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex],
                        MCAST_PACKET_BITMAP_SIZE,
                        0,
                        MCAST_PACKET_BITMAP_SIZE);
                    g_multicastGroup.mcastSendProgress.globalBlockIndex[tmpGlobalBlockIndex] = i;
                    g_multicastGroup.mcastSendProgress.fileId[tmpGlobalBlockIndex] = 0;
                }
            }
            pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
            struct timespec current_time;
            clock_gettime(CLOCK_REALTIME, &current_time);
            uint8_t cnt = 0;
            long long maxRecvInterval = MCAST_RECV_MAX_INTERVAL;
            while (!mcastReceivedLastBatch(&mcastSendProgress->lastMcastReceivedts, &current_time, maxRecvInterval) &&
                (!MtpSessionCheckCloseFlag(ctx->mtpSession)) &&
                ctx->fileRecvNum + emptyFileNum < mtpTransferTask->fileNum) {
                DFILE_LOGI(TAG, "waiting till MCAST recv done, cnt %d", cnt);
                usleep(MCAST_WAIT_RECV_SLEEP);
                clock_gettime(CLOCK_REALTIME, &current_time);
                cnt++;
                if (cnt >= MCAST_MAX_RETRY_RETRANS_TIME) {
                    DFILE_LOGE(TAG, "MCAST wait mcast exceed max time, send retransferpacketframe");
                    break;
                }
            }
            mtpTransferTask->mcastDone = transferNotifyDoneFrame.notifyType == MCAST_NOTIFY_TYPE_ALLDONE;
            SendReTransferPacketFrame(mtpTransferTask, ctx->sockfd, transferNotifyDoneFrame.StartGlobalBlockIndex,
                transferNotifyDoneFrame.EndGlobalBlockIndex, 0, &losscnt);
        } else {
            DFILE_LOGE(TAG, " invalid type %d", type);
            free(mcast_buf);
            return NSTACKX_EFAILED;
        }
        offset += recvRet;
        if (lengthLeft == 0) {
            if (type == NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
                if (CheckFileRecvDoneAndPost(mtpTransferTask, mtpFileCtxArray, ctx, &hostdataframe) != NSTACKX_EOK) {
                    free(mcast_buf);
                    return NSTACKX_EFAILED;
                }
            } else if (type == NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME) {
                if (!flag) {
                    continue;
                }
                MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[retransframe.fileId - 1];
                uint16_t tmpGlobalBlockIndex = retransframe.globalBlockIndex % MCAST_N_BLOCK;
                pthread_mutex_lock(&mcastSendProgress->mcastUpdateLock);
                bool needToRecordGlobalIndex = (mcastSendProgress->fileId[tmpGlobalBlockIndex] == 0) ||
                    (retransframe.globalBlockIndex > mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]);
                if ((IsMtpFileBlockMarked(curMtpFileCtx, retransframe.fileBlockSequence) && !needToRecordGlobalIndex)) {
                    pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                    continue;
                }
                if (retransframe.globalBlockIndex < mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]) {
                    DFILE_LOGE(TAG, "ignore the packet global %d validGlobal %d",
                        retransframe.globalBlockIndex, mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]);
                    pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                    continue;
                }
                if (needToRecordGlobalIndex) {
                    if (IsMtpFileBlockMarked(curMtpFileCtx, retransframe.fileBlockSequence)) {
                        memset_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex],
                            MCAST_PACKET_BITMAP_SIZE, 0XFF, MCAST_PACKET_BITMAP_SIZE);
                    } else {
                        memset_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex],
                            MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
                    }
                    mcastSendProgress->fileId[tmpGlobalBlockIndex] = retransframe.fileId;
                    mcastSendProgress->blockIndex[tmpGlobalBlockIndex] = retransframe.fileBlockSequence;
                    mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex] = retransframe.globalBlockIndex;
                    uint64_t blocksize = retransframe.fileBlockSequence == (curMtpFileCtx->totalBlock - 1) ?
                        (curMtpFileCtx->fileListEntry.fileSize - (uint64_t)retransframe.fileBlockSequence * FILE_BLOCK_SIZE) : FILE_BLOCK_SIZE;
                    mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex] =
                        (uint32_t)((blocksize + MSG_SIZE_MCAST - 1) / MSG_SIZE_MCAST);
                    DFILE_LOGI(TAG,
                        "set params globalIndex %u fileId %u blockIndex %u packetBitmapLen %u bytetransferred %u",
                        retransframe.globalBlockIndex, mcastSendProgress->fileId[tmpGlobalBlockIndex],
                        mcastSendProgress->blockIndex[tmpGlobalBlockIndex],
                        mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex], mtpTransferTask->bytesTransferred);
                }
                if (MarkMtpMcastPacket(mtpTransferTask, tmpGlobalBlockIndex, retransframe.packetIndex)
                    && !needToRecordGlobalIndex) {
                    duplicatePacketCnt++;
                    if (duplicatePacketCnt % MCAST_DEBUG_INTERVAL == 0) {
                        DFILE_LOGI(TAG, "marked RtxFileLargeDataFrame globalBlockIndex %lu fileId %u blockIndex %lu "
                            "packetIndex %lu len %llu duplicatePacketCnt %u", tmpGlobalBlockIndex,
                            retransframe.fileId, retransframe.fileBlockSequence,
                            retransframe.packetIndex, retransframe.payloadLen, duplicatePacketCnt);
                    }
                    DFILE_LOGD(TAG, "marked RtxFileLargeDataFrame globalBlockIndex %lu fileId %u blockIndex %lu "
                        "packetIndex %lu len %llu", tmpGlobalBlockIndex,
                        retransframe.fileId, retransframe.fileBlockSequence,
                        retransframe.packetIndex, retransframe.payloadLen);
                    pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                    continue;
                }
                McastRecvFrameCtx mcastRecvFrameCtx = {
                    .tmpGlobalBlockIndex = tmpGlobalBlockIndex,
                    .packetIndex = retransframe.packetIndex,
                    .fileBlockSequence = retransframe.fileBlockSequence,
                    .fileId = retransframe.fileId,
                    .globalBlockIndex = retransframe.globalBlockIndex,
                    .invalidFileNum = errFileNum + emptyFileNum,
                    .recvType = NSTACKX_RTX_RECV_FRAME
                };
                ret = McastUpdateByteTransferred(mtpTransferTask,
                    curMtpFileCtx, mtpFileCtxArray,
                    ctx, &mcastRecvFrameCtx);
                pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                if (ret != NSTACKX_EOK) {
                    free(mcast_buf);
                    return ret;
                }
            }
        }
    } while (!MtpSessionCheckCloseFlag(ctx->mtpSession) &&
        ctx->fileRecvNum + errFileNum + emptyFileNum < mtpTransferTask->fileNum);
    free(mcast_buf);
    DFILE_LOGI(TAG, "MCAST file recvnum %u, errfile %u, emptyFileNum %u filenum %u",
        ctx->fileRecvNum, errFileNum, emptyFileNum, mtpTransferTask->fileNum);
    if (ctx->fileRecvNum + errFileNum + emptyFileNum < mtpTransferTask->fileNum) {
        DFILE_LOGE(TAG, "recv files failed, recv data:%lu, fileRecvNum:%u, emptyNum:%u, TotalNum:%u",
            mtpTransferTask->bytesTransferred, ctx->fileRecvNum, emptyFileNum, mtpTransferTask->fileNum);
        return NSTACKX_EFAILED;
    }
    mtpTransferTask->recvCtx = NULL;
    return NSTACKX_EOK;
}

#define MULTICAST_RECV_BUFFER_LENGTH 1500
#define MULTICAST_RECV_LENGTH 1300

static int32_t PayLoadDecrypt(uint8_t **payLoad, uint16_t *payloadLength, CryptPara *cryptPara, uint8_t **buffer)
{
#if DFILE_SUPPORT_ENCRYPT
    uint32_t dataLen;
    if (cryptPara->keylen > 0 && (*payloadLength) > 0) {
        *buffer = (uint8_t *)calloc(*payloadLength, 1);
        if (*buffer == NULL) {
            return NSTACKX_ENOMEM;
        }
        dataLen = AesGcmDecrypt((*payLoad), *payloadLength, cryptPara, *buffer, *payloadLength);
        if (dataLen == 0) {
            *payLoad = NULL;
            free(*buffer);
            *buffer = NULL;
            DFILE_LOGE(TAG, "data decrypt error");
            return NSTACKX_EFAILED;
        } else {
            *payLoad = *buffer;
            *payloadLength = (uint16_t)dataLen;
        }
    }
#endif
    return NSTACKX_EOK;
}

static int32_t MtpMulticastRecvFileUnorderedInner(MtpTransferTask *mtpTransferTask)
{
    uint8_t buf[MULTICAST_RECV_BUFFER_LENGTH];
    int64_t offset = 0;
    int32_t fileFd = 0;
    McastFileDataFrame hostdataframe;
    DFileFrameHeader *Header = (DFileFrameHeader *)buf;
    long sec = MCAST_WAIT_1S;
    long usec = 0;
    SocketDesc mcastSockfd = ((MtpSocket*)g_multicastGroup.mtpMcastSocket)->sockfd;
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    do {
        struct timeval timeout;
        timeout.tv_sec = sec;    // 秒
        timeout.tv_usec = usec;  // 微秒
        if (setsockopt(mcastSockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
            DFILE_LOGE(TAG, "MCAST failed: SO_RCVTIMEO failed");
        }
        int32_t recvRet = (int32_t)recvfrom(mcastSockfd, buf, MCAST_MAX_MSG_SIZE, 0,
            NULL, NULL);
        if (recvRet < 0) {
            int32_t ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "MCAST failed: mtp recv file failed ret:%d, fd:%d, errno:%d", ret, mcastSockfd, errno);
            return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
        } else if (recvRet == 0) {
            DFILE_LOGE(TAG, "MCAST failed: mtp recv file ret = 0, errno:%d", errno);
            return NSTACKX_EFAILED;
        }

        if (Header->type != NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
            DFILE_LOGE(TAG, "MCAST failed decode: recvRet = %d, sizeof(McastFileDataFrame) = %lu, payloadlen "
                "%lu, keylen %u", recvRet, sizeof(McastFileDataFrame), hostdataframe.payloadLen, GCM_ADDED_LEN);
            return NSTACKX_EFAILED;
        }
        int32_t decodeRet =
            MtpDecodeMcastFileDataFrame(mtpTransferTask, mtpTransferTask->mtpFileCtxArray, buf, &hostdataframe);
        DFILE_LOGD(TAG, "MCAST recv global %d block %d packet %d", hostdataframe.globalBlockIndex,
            hostdataframe.fileBlockSequence, hostdataframe.packetIndex);
        clock_gettime(CLOCK_REALTIME, &mcastSendProgress->lastMcastReceivedts);
        if (decodeRet == NSTACKX_EAGAIN) {
            /* 前一批次的残留数据，丢弃并继续接收 */
            DFILE_LOGI(TAG, "MCAST discard stale data from previous batch, continue receiving");
            continue;
        }
        if (decodeRet != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed decode: recvRet = %d, sizeof(McastFileDataFrame) = %lu, payloadlen %lu, "
                "keylen %u", recvRet, sizeof(McastFileDataFrame), hostdataframe.payloadLen, GCM_ADDED_LEN);
            return NSTACKX_EFAILED;
        }

        uint8_t *buffer = NULL;
        uint8_t *payLoad = NULL;
        payLoad = buf + sizeof(McastFileDataFrame);

        uint16_t payloadLength = ntohs(Header->length) + sizeof(DFileFrameHeader) - sizeof(McastFileDataFrame);

        PayLoadDecrypt(&payLoad, &payloadLength, &g_multicastGroup.cryptPara, &buffer);
        if (payloadLength != hostdataframe.payloadLen) {
            DFILE_LOGE(TAG, "MCAST failed AesGcmDecrypt, payloadLength %lu, payloadlen %lu",
                payloadLength, hostdataframe.payloadLen);
            free(buffer);
            return NSTACKX_EFAILED;
        }

        offset = ((int64_t)hostdataframe.fileBlockSequence) * FILE_BLOCK_SIZE
            + ((int64_t)hostdataframe.packetIndex) * MSG_SIZE_MCAST;
        MtpFileCtx *curMtpFileCtx = &mtpTransferTask->mtpFileCtxArray[hostdataframe.fileId - 1];
        uint64_t blocksize;
        uint16_t tmpGlobalBlockIndex = hostdataframe.globalBlockIndex % MCAST_N_BLOCK;
        if (hostdataframe.globalBlockIndex < mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]) {
            DFILE_LOGE(TAG, "MCAST failed: ignore the packet global %d validGlobal %d", hostdataframe.globalBlockIndex,
                mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]);
            free(buffer);
            continue;
        }
        pthread_mutex_lock(&mcastSendProgress->mcastUpdateLock);
        if (!mcastSendProgress->fileId[tmpGlobalBlockIndex] ||
            hostdataframe.globalBlockIndex > mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex]) {
            memset_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex],
                MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
            mcastSendProgress->fileId[tmpGlobalBlockIndex] = hostdataframe.fileId;
            mcastSendProgress->blockIndex[tmpGlobalBlockIndex] = hostdataframe.fileBlockSequence;
            mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex] = hostdataframe.globalBlockIndex;
            blocksize = hostdataframe.fileBlockSequence == (curMtpFileCtx->totalBlock - 1) ?
                (curMtpFileCtx->fileListEntry.fileSize - (uint64_t)hostdataframe.fileBlockSequence * FILE_BLOCK_SIZE) :
                FILE_BLOCK_SIZE;
            mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex] =
                (uint32_t)((blocksize + MSG_SIZE_MCAST - 1) / MSG_SIZE_MCAST);
            DFILE_LOGI(TAG, "MCAST recv packet set params globalIndex %u fileId %u blockIndex %u packetBitmapLen %u",
                mcastSendProgress->globalBlockIndex[tmpGlobalBlockIndex],
                mcastSendProgress->fileId[tmpGlobalBlockIndex],
                mcastSendProgress->blockIndex[tmpGlobalBlockIndex],
                mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]);
        }
        if (!IsMtpFileBlockMarked(curMtpFileCtx, hostdataframe.fileBlockSequence)) {
            if (MarkMtpMcastPacket(mtpTransferTask, tmpGlobalBlockIndex, hostdataframe.packetIndex)) {
                free(buffer);
                pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                continue;
            }
            McastRecvFrameCtx mcastRecvFrameCtx = {
                .tmpGlobalBlockIndex = tmpGlobalBlockIndex,
                .packetIndex = hostdataframe.packetIndex,
                .fileBlockSequence = hostdataframe.fileBlockSequence,
                .fileId = hostdataframe.fileId,
                .globalBlockIndex = hostdataframe.globalBlockIndex,
                .invalidFileNum = 0,
                .recvType = NSTACKX_MULTICAST_RECV_FRAME
            };
            int32_t ret = McastUpdateByteTransferred(mtpTransferTask, curMtpFileCtx, mtpTransferTask->mtpFileCtxArray,
                    mtpTransferTask->recvCtx, &mcastRecvFrameCtx);
            if (ret != NSTACKX_EOK) {
                free(buffer);
                pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
                return ret;
            }
            pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
            // 添加单播block mark，添加一个bool 数组[NBLOCK] 记录该block是否收完
            fileFd = curMtpFileCtx->fd;
            ret = MtpWriteFileUnordered(mtpTransferTask->mtpSession, fileFd, payLoad, payloadLength, offset);
            if (ret != NSTACKX_EOK) {
                free(buffer);
                DFILE_LOGE(TAG, "MCAST failed: MtpWriteFileUnordered");
                return ret;
            }
        } else {
            (void)memset_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex],
                MCAST_PACKET_BITMAP_SIZE, 0XFF, MCAST_PACKET_BITMAP_SIZE);
            pthread_mutex_unlock(&mcastSendProgress->mcastUpdateLock);
            DFILE_LOGI(TAG, "MCAST already marked, set params fileId %u blockIndex %u packetBitmapLen %u",
                mcastSendProgress->fileId[tmpGlobalBlockIndex], mcastSendProgress->blockIndex[tmpGlobalBlockIndex],
                mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]);
        }
        free(buffer);
    } while (!mtpTransferTask->mcastDone && !MtpSessionCheckCloseFlag(mtpTransferTask->mtpSession));
    DFILE_LOGI(TAG, "MCAST finish mcast recv mcastDone %u closeFlag %u bytetransferred %u",
        mtpTransferTask->mcastDone, MtpSessionCheckCloseFlag(mtpTransferTask->mtpSession),
        mtpTransferTask->bytesTransferred);
    return NSTACKX_EOK;
}

static int32_t MtpMulticastRecvFileUnordered(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "MtpMulticastRecvFileUnordered. fileNum:%u, emptyFileNum:%u",
        mtpTransferTask->fileNum, mtpTransferTask->emptyFileNum);
    if (mtpTransferTask->fileNum == mtpTransferTask->emptyFileNum) {
        return NSTACKX_EOK;
    }

    return MtpMulticastRecvFileUnorderedInner(mtpTransferTask);
}

static int32_t MtpRecvFileUnordered(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, uint32_t emptyFileNum)
{
    DFILE_LOGI(TAG, "MtpRecvFileUnordered. fileNum:%u, emptyFileNum:%u", mtpTransferTask->fileNum, emptyFileNum);
    if (mtpTransferTask->fileNum == emptyFileNum) {
        return NSTACKX_EOK;
    }

    MtpRecvFileUnorderedCtx ctx;
    (void)memset_s(&ctx, sizeof(MtpRecvFileUnorderedCtx), 0, sizeof(MtpRecvFileUnorderedCtx));
    ctx.sockfd = mtpTransferTask->mtpSession->mtpAcceptSocket[0]->sockfd;
    ctx.mtpSession = mtpTransferTask->mtpSession;
    mtpTransferTask->recvCtx = &ctx;
    PushMtpMulticastTransferTask(mtpTransferTask);
    return MtpRecvFileUnorderedInner(mtpTransferTask, mtpFileCtxArray, &ctx, emptyFileNum);
}

static void UpdateAckAndSockErr(MtpTransferTask *mtpTransferTask, const uint8_t *buf, uint16_t sockId)
{
    FileLargeDataFrame *netdataframe = (FileLargeDataFrame *)buf;
    if (ntohs(netdataframe->fileId) > mtpTransferTask->ackAndSockerr[sockId].fileId ||
        (ntohs(netdataframe->fileId) == mtpTransferTask->ackAndSockerr[sockId].fileId &&
        ntohl(netdataframe->blockSequence) > mtpTransferTask->ackAndSockerr[sockId].blockSequence)) {
        mtpTransferTask->ackAndSockerr[sockId].sockId = sockId;
        mtpTransferTask->ackAndSockerr[sockId].fileId = ntohs(netdataframe->fileId);
        mtpTransferTask->ackAndSockerr[sockId].blockSequence = ntohl(netdataframe->blockSequence);
        mtpTransferTask->ackAndSockerr[sockId].datalen = (uint32_t)be64toh(netdataframe->payloadLen);
    }
}

static void UpdateAckAndSockErrV2(MtpTransferTask *mtpTransferTask, const uint8_t *buf, uint16_t sockId)
{
    FileLargeDataFrame *netdataframe = (FileLargeDataFrame *)buf;
    mtpTransferTask->ackAndSockerr[sockId].sockId = sockId;
    mtpTransferTask->ackAndSockerr[sockId].fileId = ntohs(netdataframe->fileId);
    mtpTransferTask->ackAndSockerr[sockId].blockSequence = ntohl(netdataframe->blockSequence);
    mtpTransferTask->ackAndSockerr[sockId].datalen = (uint32_t)be64toh(netdataframe->payloadLen);
}

static void CleanErrorSockAckStatus(MtpTransferTask *mtpTransferTask, uint16_t sockId)
{
    mtpTransferTask->ackAndSockerr[sockId].fileId = 1;
    mtpTransferTask->ackAndSockerr[sockId].blockSequence = 0;
    mtpTransferTask->ackAndSockerr[sockId].datalen = 0;
    mtpTransferTask->ackAndSockerr[sockId].isError = NSTACKX_FALSE;
}

static int32_t MtpSendReceiverFileAckFrame(MtpTransferTask *mtpTransferTask, uint16_t sockId)
{
    if (mtpTransferTask->mtpSession->mtpSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd;
    if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        if (mtpTransferTask->mtpSession->mtpAcceptSocket[sockId] == NULL ||
            mtpTransferTask->mtpSession->mtpAcceptSocket[sockId]->sockfd < 0) {
            return NSTACKX_EFAILED;
        }
        sockfd = mtpTransferTask->mtpSession->mtpAcceptSocket[sockId]->sockfd;
    }
    const int32_t ackNumber = NSTACKX_MULTI_PATH_NUM;
    uint32_t sendLen = sizeof(FileAckFrame) + (ackNumber * sizeof(AckAndSockerr));
    FileAckFrame *fileAckFrame = (FileAckFrame *)calloc(1, sendLen);
    if (fileAckFrame == NULL) {
        DFILE_LOGE(TAG, "calloc fileAckFrame failed");
        return NSTACKX_EFAILED;
    }
    fileAckFrame->header.type = NSTACKX_DFILE_ACK_AND_SOCKERR;
    fileAckFrame->header.transId = htons(mtpTransferTask->transId);
    fileAckFrame->header.length = htons(sendLen - sizeof(DFileFrameHeader));

    fileAckFrame->ackNumber = htons(ackNumber);
    for (int i = 0; i < ackNumber; i++) {
        if (mtpTransferTask->isTransferDone) {
            // if recv done, no need to retry send
            mtpTransferTask->ackAndSockerr[i].isError = NSTACKX_FALSE;
        }
        fileAckFrame->ackAndSockerr[i].sockId = htons(mtpTransferTask->ackAndSockerr[i].sockId);
        fileAckFrame->ackAndSockerr[i].fileId = htons(mtpTransferTask->ackAndSockerr[i].fileId);
        fileAckFrame->ackAndSockerr[i].blockSequence = htonl(mtpTransferTask->ackAndSockerr[i].blockSequence);
        fileAckFrame->ackAndSockerr[i].datalen = htonl(mtpTransferTask->ackAndSockerr[i].datalen);
        fileAckFrame->ackAndSockerr[i].isError = mtpTransferTask->ackAndSockerr[i].isError;
        DFILE_LOGE(TAG, "sockId: %u, ackSockid:%u, fileid:%u, Seq: %u, sendLen: %u, isError: %u",
            sockId, mtpTransferTask->ackAndSockerr[i].sockId, mtpTransferTask->ackAndSockerr[i].fileId,
            mtpTransferTask->ackAndSockerr[i].blockSequence, sendLen, mtpTransferTask->ackAndSockerr[i].isError);
        if (mtpTransferTask->ackAndSockerr[i].isError) {
            CleanErrorSockAckStatus(mtpTransferTask, i);
        }
    }
    int ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)fileAckFrame, sendLen, sendLen);
    free(fileAckFrame);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send ack by sockid failed: %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    return ret;
}

static int32_t SendMtpMpTransferDoneFrame(MtpTransferTask *mtpTransferTask, uint16_t sockId)
{
    if (mtpTransferTask->mtpSession->mtpAcceptSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpAcceptSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpAcceptSocket[sockId]->sockfd;
    uint32_t sendLen = sizeof(DFileFrameHeader);
    DFileFrameHeader *header = (DFileFrameHeader *)calloc(1, sendLen);
    if (header == NULL) {
        DFILE_LOGE(TAG, "calloc fileAckFrame failed");
        return NSTACKX_EFAILED;
    }
    header->type = NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME;
    header->transId = htons(mtpTransferTask->transId);
    header->length = htons(0);
    int ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)header, (int)sendLen, sendLen);
    free(header);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send TransferDone by sockid failed: %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    return ret;
}

static void SendMtpMpV2EndFrame(MtpTransferTask *mtpTransferTask, uint16_t sockId)
{
    if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtpV2) {
        DFILE_LOGI(TAG, "SendMtpMpV2EndFrame transId:%d", mtpTransferTask->transId);
        SendMtpMpTransferDoneFrame(mtpTransferTask, 0);
        SendMtpMpTransferDoneFrame(mtpTransferTask, 1);
    } else {
        MtpSendReceiverFileAckFrame(mtpTransferTask, sockId);
    }
}

MtpSocket *AcceptMtpSocket(MtpSession *mtpSession, int sockId)
{
    MtpSocket *serverSocket = mtpSession->mtpSocket[sockId];
    if (serverSocket == NULL) {
        DFILE_LOGE(TAG, "invalid Socket for accept, maybe has been remove");
        return NULL;
    }

    struct sockaddr_mtp clientAddr;
    socklen_t addrLen = sizeof(clientAddr);
    (void)memset_s(&clientAddr, addrLen, 0, addrLen);

    MtpSocket *clientSocket = calloc(1, sizeof(MtpSocket));
    if (clientSocket == NULL) {
        DFILE_LOGE(TAG, "client socket malloc fail");
        return NULL;
    }
    clientSocket->protocol = NSTACKX_PROTOCOL_MTP;
    clientSocket->isServer = NSTACKX_FALSE;
    clientSocket->sockfd = accept(serverSocket->sockfd, (struct sockaddr *)&clientAddr, &addrLen);
    if (clientSocket->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "accept return error: %d", GetErrno());
        goto L_SOCKET_FAIL;
    }

    if ((sockId == 0 && mtpSession->fileManager->keyLen > 0) ||
        (sockId == 1 && mtpSession->fileManager->addPathKeyLen > 0)) {
        int ret = setsockopt(clientSocket->sockfd, SOL_TLS, TLS_RX,
            &mtpSession->tlsKey[sockId], sizeof(mtpSession->tlsKey[sockId]));
        if (ret < 0) {
            DFILE_LOGE(TAG, "mtp server set tls key failed, ret:%d, errno:%d", ret, errno);
            goto L_SOCKET_FAIL;
        }
    }

    clientSocket->dstAddr = *(struct sockaddr_mtp *)&clientAddr;

    return clientSocket;
L_SOCKET_FAIL:
    if (clientSocket->sockfd != INVALID_SOCKET) {
        CloseSocketInner(clientSocket->sockfd);
        clientSocket->sockfd = INVALID_SOCKET;
    }
    free(clientSocket);
    return NULL;
}

uint8_t DFileMtpAcceptSocket(MtpSession *mtpSession, int sockId)
{
    AcceptSocketEvent();
    mtpSession->mtpAcceptSocket[sockId] = AcceptMtpSocket(mtpSession, sockId);
    if (mtpSession->mtpAcceptSocket[sockId] == NULL) {
        DFILE_LOGI(TAG, "mtp accept socket failed");
        return NSTACKX_FALSE;
    }
    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed");
        return NSTACKX_FALSE;
    }
    mtpSession->mtpAcceptSocket[sockId]->sockTask = mtpSockTask;
    struct epoll_event ev;
    mtpSockTask->type = TASK_TYPE_SOCKET;
    mtpSockTask->sockId = sockId;
    ev.data.ptr = (void *)mtpSockTask;
    ev.events = EPOLLIN | EPOLLRDHUP;
    if (epoll_ctl(mtpSession->epollFd, EPOLL_CTL_ADD, mtpSession->mtpAcceptSocket[sockId]->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Add socket to epoll failed, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->mtpAcceptSocket[sockId]->sockfd, errno);
        return NSTACKX_FALSE;
    }
    epoll_ctl(mtpSession->epollFd, EPOLL_CTL_DEL, mtpSession->mtpSocket[sockId]->sockfd, NULL);
    mtpSession->activePathFlags |= (1u << sockId);

    DFILE_LOGI(TAG, "mtp accept socket success");
    SetMtpKeepAlive(mtpSession->mtpAcceptSocket[sockId]->sockfd);
    DFileSetSockTosMtp(mtpSession->mtpAcceptSocket[sockId]->sockfd, mtpSession->dFileSession->tos);

    if (mtpSession->dFileSession->isMultiPathMtp) {
        ModEpollEvents(mtpSession->epollFd, mtpSession, 0, sockId);
        if (CreateMtpOnlyRecvThread(mtpSession, sockId) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "create mtp only send thread fail");
            return NSTACKX_EFAILED;
        }
        if (sockId == 1) {
            DFileNotifyPathNumberChange(mtpSession->dFileSession, MP_SINGLE_TO_DOUBLE,
                mtpSession->dFileSession->linkType[sockId]);
        }
        if (mtpSession->isDpaEnable && mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRELESS) {
            // reuse this listen socket to create dpa ctrl connect
            ev.data.ptr = (void *)mtpSession->mtpSocket[sockId]->sockTask;
            ev.events = EPOLLIN;
            mtpSession->mtpSocket[sockId]->sockTask->type = TASK_TYPE_DPA_CTRL_LISTEN_SOCKET;
            if (epoll_ctl(mtpSession->dpaCtx->epollFd, EPOLL_CTL_ADD, mtpSession->mtpSocket[sockId]->sockfd, &ev) < 0) {
                DFILE_LOGE(TAG, "Failed to add socket to dpa epoll, path: %d, fd: %d, errno: %d",
                    sockId, mtpSession->mtpSocket[sockId]->sockfd, errno);
                return NSTACKX_EFAILED;
            }
            DFILE_LOGI(TAG, "add dpa ctrl listen socket succ");
        }
    }
    if (DFileSetMintpSocketNonBlocking(mtpSession->mtpAcceptSocket[sockId]->sockfd, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "set mtp client non block fail");
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "mtp accept socket fd: %u, sockid: %d", mtpSession->mtpAcceptSocket[sockId]->sockfd, sockId);
    return NSTACKX_TRUE;
}

bool HasEnoughBufferToRecv(MtpSession *mtpSession, int sockId)
{
    return LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]) < mtpSession->freeQueueBuffers[sockId].capacity / 2;
}

static int32_t CheckDataFrameVaild(int sockId, int32_t size,
    uint8_t *frame, MtpTransferTask *mtpTransferTask)
{
    FileLargeDataFrame *netdataframe = (FileLargeDataFrame *)frame;
    DFileFrameHeader *frameHeader = (DFileFrameHeader *)(frame);
    if ((uint32_t)size < sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "sockid: %d recv invalid size frame %d",
            sockId, size);
        return NSTACKX_EINVAL;
    }
    uint16_t inTransId = ntohs(frameHeader->transId);
    if (inTransId != mtpTransferTask->dFileTrans->transId) {
        DFILE_LOGD(TAG, "sockid: %d recv frameHeader is inval, transId:%u, wantTransId:%u",
            sockId, inTransId, mtpTransferTask->dFileTrans->transId);
        return NSTACKX_EINVAL;
    }
    if ((uint32_t)size < sizeof(FileLargeDataFrame)) {
        DFILE_LOGE(TAG, "sockid: %d recv invalid size frame %d",
            sockId, size);
        return NSTACKX_EINVAL;
    }
    if (frameHeader->type != NSTACKX_DFILE_FILE_LARGE_DATA_FRAME) {
        DFILE_LOGD(TAG, "sockid: %d recv invalid type %u",
            sockId, frameHeader->type);
        return NSTACKX_EINVAL;
    }
    uint16_t fileId = ntohs(netdataframe->fileId);
    if (fileId == 0 || fileId > mtpTransferTask->fileNum) {
        DFILE_LOGE(TAG, "sockid: %d fileId is illegal, fileId:%d", sockId, fileId);
        return NSTACKX_EINVAL;
    }
    uint64_t payloadLen = be64toh(netdataframe->payloadLen);
    if (payloadLen > (BUFFER_SIZE - sizeof(FileLargeDataFrame)) ||
        ((int32_t)(payloadLen + sizeof(FileLargeDataFrame))) != size) {
        DFILE_LOGW(TAG, "recv frameHeader is inval, payloadLen:%llu, size:%d, headLen: %u",
            payloadLen, size, sizeof(FileLargeDataFrame));
        return NSTACKX_EAGAIN;
    }

    return NSTACKX_EOK;
}

static int32_t MtpDpaDecodeFileLargeDataFrame(const MtpTransferTask *mtpTransferTask, const MtpFileCtx *mtpFileCtxArray,
    const uint8_t *buf, FileLargeDataFrame *hostdataframe)
{
    FileLargeDataFrame *netdataframe = (FileLargeDataFrame *)buf;
    hostdataframe->fileId = ntohs(netdataframe->fileId);
    hostdataframe->blockSequence = ntohl(netdataframe->blockSequence);
    hostdataframe->payloadLen = be64toh(netdataframe->payloadLen);
    if (hostdataframe->fileId == 0 || hostdataframe->fileId > mtpTransferTask->fileNum) {
        DFILE_LOGE(TAG, "fileId is illegal, fileId:%d", hostdataframe->fileId);
        return NSTACKX_EFAILED;
    }

    if (hostdataframe->payloadLen == 0 ||
        hostdataframe->payloadLen > mtpFileCtxArray[hostdataframe->fileId - 1].fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "length is illegal, fileId:%d, length:%lu", hostdataframe->fileId, hostdataframe->payloadLen);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t MtpDpaRecvFileWithoutLocalDpa(MtpTransferTask *mtpTransferTask, Buffer *buffer,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileCtx *ctx, int16_t sockId)
{
    uint8_t *data = buffer->data;
    FileLargeDataFrame hostdataframe;

    if (MtpDpaDecodeFileLargeDataFrame(mtpTransferTask, mtpFileCtxArray,
        data, &hostdataframe) != NSTACKX_EOK) {
        return NSTACKX_EAGAIN;
    }

    uint64_t recvRet = hostdataframe.payloadLen;
    if (recvRet == 0) {
        DFILE_LOGW(TAG, "recvRet: %llu", recvRet);
        return NSTACKX_EOK;
    }
    MtpFileCtx *mtpFileCtx = &mtpFileCtxArray[hostdataframe.fileId - 1];
    int32_t ret = NSTACKX_EFAILED;
    uint32_t seq = hostdataframe.blockSequence;
    DFILE_LOGD(TAG, "cnt: %d, recv sockid: %u, fileid %d, blockIndex:%u,"
        " datalen: %d, fizesize: %llu, totalwrite: %llu, canRecvData:%d",
        LfQueueGetCnt(&mtpTransferTask->mtpSession->freeQueueBuffers[sockId]),
        sockId, mtpFileCtx->fileListEntry.fileId,
        seq, recvRet, mtpFileCtx->fileListEntry.fileSize, mtpFileCtx->totalWrite,
        NSTACKX_ATOM_FETCH(&mtpTransferTask->mtpSession->onlyRecvInfo[sockId].canRecvData));
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
    FileListSetFileReceiveProcessing(dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
    ctx->fileFd = mtpFileCtx->fd;
    ctx->totalWrite = mtpFileCtx->totalWrite;
#ifdef ENABLE_IOURING
    ret = MtpMpWriteSQE(mtpTransferTask->mtpSession, mtpFileCtx->fd, ctx->totalWrite, recvRet, sockId, buffer);
#else
    FileLargeDataFrame *filedata = (FileLargeDataFrame *)data;
    ret = MtpWriteFile(ctx, filedata->blockPayload, (int)recvRet);
#endif
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    mtpTransferTask->bytesTransferred += recvRet;
    mtpFileCtx->totalWrite += recvRet;
    ctx->recvDataPerRound += (uint32_t)recvRet;
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred, recvRet, sockId);
    if (mtpFileCtx->totalWrite == mtpFileCtx->fileListEntry.fileSize) {
        ctx->fileRecvNum += 1;
        ctx->recvDataPerRound = MTP_RECV_DATA_PER_ROUND;
        DFILE_LOGI(TAG, "fileRecvNum: %u, fileid: %u", ctx->fileRecvNum, mtpFileCtx->fileListEntry.fileId);
        FileListSetFileReceiveSuccess(dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, mtpFileCtx) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        NotifyDpaThreadRecvFile(mtpTransferTask->mtpSession,
            mtpFileCtx->fileListEntry.fileId, buffer->isDpaSocketData);
    }
    return NSTACKX_EOK;
}

static int32_t CheckAndHandleBuffer(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileCtx *ctx, int i)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    Buffer *buffer = &mtpSession->onlyRecvInfo[i].buffer;
    int32_t ret = MtpMpReadDataPipe(mtpSession, (uint8_t)i, &buffer);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EAGAIN;
    }
#ifndef ENABLE_IOURING
    if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[i].canRecvData) && HasEnoughBufferToRecv(mtpSession, i)) {
        NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[i].canRecvData, 1);
        ModEpollEvents(mtpSession->onlyRecvInfo[i].epollFd, mtpSession, EPOLLIN, i);
        DFILE_LOGD(TAG, "set EPOLLIN");
    }
#endif
    if (CheckDataFrameVaild(i, buffer->size, buffer->data, mtpTransferTask) != NSTACKX_EOK) {
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[i], (uint8_t)buffer->bufferId);
        DFILE_LOGD(TAG, "sock: %d, data no valid", i);
        return NSTACKX_EAGAIN;
    }
    if (buffer->isDpaSocketData) {
        ret = MtpDpaRecvFileWithoutLocalDpa(mtpTransferTask, buffer, mtpFileCtxArray, ctx, (int16_t)i);
        if (ret != NSTACKX_EOK) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[i], (uint8_t)buffer->bufferId);
            return ret;
        }
    } else {
        ret = MtpMpRecvFileNonZeroCopy(mtpTransferTask, buffer, mtpFileCtxArray, ctx, (int16_t)i);
        if (ret != NSTACKX_EOK) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[i], (uint8_t)buffer->bufferId);
            return ret;
        }
        if (mtpSession->dFileSession->isMultiPathMtpV2) {
            UpdateAckAndSockErrV2(mtpTransferTask, buffer->data, (uint16_t)i);
        } else {
            UpdateAckAndSockErr(mtpTransferTask, buffer->data, (uint16_t)i);
        }
    }
#ifdef ENABLE_IOURING
    ret = MtpMpConsumeAllCQE(mtpSession, 0);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    ret = MtpMpConsumeAllCQE(mtpSession, 1);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
#else
    LfQueueUpdateFront(&mtpSession->freeQueueBuffers[i], (uint8_t)buffer->bufferId);
#endif
    return NSTACKX_EOK;
}

static int32_t ProcessRecvQueue(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, MtpRecvFileCtx *ctx, int sockId)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    int32_t ret;

    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        ret = CheckAndHandleBuffer(mtpTransferTask, mtpFileCtxArray, ctx, sockId);
        if (ret != NSTACKX_EOK) {
            return ret;
        }

        if (ctx->recvDataPerRound >= MTP_RECV_DATA_PER_ROUND) {
            ctx->recvDataPerRound = 0;
            return NSTACKX_EAGAIN;
        }
    }
    return NSTACKX_EAGAIN;
}

static int32_t MtpSendFileHeaderConfirmFrame(MtpTransferTask *mtpTransferTask, uint16_t sockId)
{
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd;
    if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        sockfd = mtpTransferTask->mtpSession->mtpAcceptSocket[sockId]->sockfd;
    }
    FileHeaderConfirmFrame fileHeaderConfirmFrame;
    fileHeaderConfirmFrame.header.type = NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME;
    fileHeaderConfirmFrame.header.transId = htons(mtpTransferTask->dFileTrans->transId);
    fileHeaderConfirmFrame.header.length = htons(sizeof(FileHeaderConfirmFrame) - sizeof(DFileFrameHeader));

    return MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)&fileHeaderConfirmFrame,
        sizeof(FileHeaderConfirmFrame), sizeof(FileHeaderConfirmFrame));
}

static int32_t ProcessRecvSocketWritable(MtpTransferTask *mtpTransferTask, int sockId)
{
    if (!mtpTransferTask->headerConfirm && mtpTransferTask->sendStatus == MTP_EVENT_DEFAULT) {
        mtpTransferTask->sendStatus = MTP_EVENT_TRANSMIT_HEADER_CONFIRM_FRAME;
    }
    int32_t result;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (!CheckIfMtpSocketValid(mtpTransferTask->mtpSession, sockId)) {
        DFILE_LOGE(TAG, "CheckIfMtpSocketValid sockId %u invalid", sockId);
        return NSTACKX_EFAILED;
    }
    switch (mtpTransferTask->sendStatus) {
        case MTP_EVENT_TRANSMIT_HEADER_CONFIRM_FRAME:
            result = MtpSendFileHeaderConfirmFrame(mtpTransferTask, sockId);
            if (result != NSTACKX_EOK) {
                return NSTACKX_EOK;
            }
            mtpTransferTask->headerConfirm = NSTACKX_TRUE;
            DFILE_LOGI(TAG, "MtpSendFileHeaderConfirmFrame");
            break;
        case MTP_EVENT_TRANSMIT_ACK:
            DFILE_LOGI(TAG, "sock0 writeLimit: %u, writeLimitBlockTime: %u ms; "
                "sock1 writeLimit: %u, writeLimitBlockTime: %u ms",
                mtpSession->writeLimit[0], mtpSession->writeLimitBlockTime[0],
                mtpSession->writeLimit[1], mtpSession->writeLimitBlockTime[1]);
            result = MtpSendReceiverFileAckFrame(mtpTransferTask, sockId);
            if (CheckIfMtpSocketValid(mtpTransferTask->mtpSession, 1) &&
                mtpTransferTask->mtpSession->dFileSession->isMultiPathMtpV2) {
                MtpSendReceiverFileAckFrame(mtpTransferTask, 1);
            }
            break;
        default:
            break;
    }
    mtpTransferTask->sendStatus = MTP_EVENT_DEFAULT;

    return NSTACKX_EOK;
}

int32_t HandleRecvEpollEvent(MtpTransferTask *mtpTransferTask, int sockId, uint32_t eventFlags)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;

    if ((eventFlags & (EPOLLHUP | EPOLLERR))) {
        DFILE_LOGE(TAG, "Socket error detected on path %d, eventFlags: %u, error: %d", sockId, eventFlags, errno);
        if (sockId == 0) {
            return NSTACKX_EFAILED;
        } else {
            HandleSocketFailure(mtpTransferTask, mtpSession, sockId);
            return NSTACKX_EAGAIN;
        }
    }
    if (eventFlags & EPOLLIN) {
        if (!(mtpSession->acceptFlag[sockId]) && !(mtpSession->activePathFlags & (1u << sockId))) {
            mtpSession->acceptFlag[sockId] = DFileMtpAcceptSocket(mtpSession, sockId);
            return NSTACKX_EOK;
        }
    }
    return NSTACKX_EAGAIN;
}

static int32_t SetupEpollForReceiving(MtpSession *mtpSession, MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask->mtpSession->isRemoveInHeaderLoop) {
        ClearTransferTaskMpStatus(mtpTransferTask, mtpTransferTask->mtpSession, 1);
        MtpSendReceiverFileAckFrame(mtpTransferTask, 0);
        mtpTransferTask->sendStatus = MTP_EVENT_DEFAULT;
        mtpTransferTask->mtpSession->isRemoveInHeaderLoop = NSTACKX_FALSE;
    }
    mtpSession->epollTimeOut = -1;
    return NSTACKX_EOK;
}

static void WakeUpDpaThread(MtpTransferTask *mtpTransferTask, MtpFileCtxArr *fileCtxArr)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    mtpSession->dpaCtx->dpaSendDone = false;
    mtpSession->dpaCtx->transInfo.curTransferTask = mtpTransferTask;
    NSTACKX_ATOM_FETCH_INC(&mtpTransferTask->refCnt);
    mtpSession->dpaCtx->transInfo.fileCtxArr = fileCtxArr;
    NSTACKX_ATOM_FETCH_INC(&fileCtxArr->refCnt);
    SemPost(&mtpSession->dpaCtx->transSem);
    mtpSession->dpaCtx->needWakeUp = false;
    DFILE_LOGI(TAG, "wakeup dpa thread transid %d, ref is %d",
        mtpTransferTask->transId, NSTACKX_ATOM_FETCH(&mtpTransferTask->refCnt));
}

static int32_t MtpRecvFileMPInnerPostEvents(MtpTransferTask *mtpTransferTask,
    struct epoll_event *events, MtpRecvFileCtx *ctx, MtpFileCtxArr *fileCtxArr)
{
    MtpFileCtx *mtpFileCtxArray = fileCtxArr->mtpFileCtxArray;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    int32_t i = 0;
    List *pos = NULL;
    mtpTaskList *node = NULL;
    mtpEpollTask *task = NULL;
    List *taskList = MtpGetEpollTaskList();
    int ret = NSTACKX_EAGAIN;
    LIST_FOR_EACH(pos, taskList) {
        node = (mtpTaskList *)pos;
        if (node->task == NULL) {
            LOGI(TAG, "node->task is NULL");
            i++;
            continue;
        }
        task = node->task;
        if (task->type == TASK_TYPE_EVENT) {
            HandleMtpEvent(events[i], task);
            if (IsNeedToCloseSocket(mtpSession, 1)) {
                ClearTransferTaskMpStatus(mtpTransferTask, mtpSession, 1);
            }
            if (IsNeedToHandleSockFail(mtpSession, 0)) {
                MtpCleanTaskList();
                return NSTACKX_EFAILED;
            }
            if (IsNeedToHandleSockFail(mtpSession, 1)) {
                HandleSocketFailure(mtpTransferTask, mtpSession, 1);
            }
            if (mtpTransferTask->mtpSession->isDpaEnable && mtpTransferTask->mtpSession->dpaCtx->needWakeUp) {
                mtpTransferTask->mtpSession->dpaCtx->transInfo.recvFileCtx = ctx;
                WakeUpDpaThread(mtpTransferTask, fileCtxArr);
            }
        } else if (task->type == TASK_TYPE_SOCKET) {
            int sockId = (int)task->sockId;
            uint32_t eventFlags = events[i].events;

            ret = HandleRecvEpollEvent(mtpTransferTask, sockId, eventFlags);
            if (ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK) {
                MtpCleanTaskList();
                return ret;
            }
        } else if (task->type == TASK_TYPE_DATA_PIPE) {
            int sockId = (int)task->sockId;
            ret = ProcessRecvQueue(mtpTransferTask, mtpFileCtxArray, ctx, sockId);
            if (ret != NSTACKX_EAGAIN) {
                // EOK means all file recv done, could return; EAGAIN means has other data to recv
                return ret;
            }
        }
#ifdef ENABLE_IOURING
        else if (task->type == TASK_TYPE_URING) {
            int sockId = (int)task->sockId;
            ret = MtpMpConsumeAllCQE(mtpSession, sockId);
            if (ret != NSTACKX_EOK) {
                return ret;
            }
        }
#endif
        i++;
    }
    return NSTACKX_EAGAIN;
}

static int32_t MtpRecvFileMpInnerPrepare(MtpRecvFileCtx *ctx, MtpTransferTask *mtpTransferTask, uint32_t emptyFileNum)
{
    ctx->pipeOut = mtpTransferTask->mtpSession->mtpPipe[PIPE_OUT];
    ctx->pipeIn = mtpTransferTask->mtpSession->mtpPipe[PIPE_IN];
    if (ctx->pipeOut == INVALID_PIPE_DESC || ctx->pipeIn == INVALID_PIPE_DESC) {
        DFILE_LOGE(TAG, "mtp pipe is closed");
        return NSTACKX_EFAILED;
    }
    ctx->bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;
    ctx->mtpSession = mtpTransferTask->mtpSession;
    ctx->mtpTransferTask = mtpTransferTask;
    ctx->maxFileIndex = 0;
    ctx->fileRecvNum += emptyFileNum;
    return NSTACKX_EOK;
}

static void NotifyDpaThreadTransRecvDone(void *arg)
{
    DFILE_LOGI(TAG, "NotifyDpaThreadTransRecvDone");
    MtpSession *mtpSession = (MtpSession *)arg;
    mtpSession->dpaCtx->state = DPA_TRANS_RECV_DONE;
}

static int32_t MtpRecvFileMPInner(MtpTransferTask *mtpTransferTask, MtpFileCtxArr *fileCtxArr, uint32_t emptyFileNum)
{
    DFILE_LOGI(TAG, "MtpRecvFileMPInner. fileNum:%u, emptyFileNum: %u", mtpTransferTask->fileNum, emptyFileNum);
    if (emptyFileNum == mtpTransferTask->fileNum) {
        return NSTACKX_EOK;
    }

    MtpRecvFileCtx ctx;
    (void)memset_s(&ctx, sizeof(MtpRecvFileCtx), 0, sizeof(MtpRecvFileCtx));
    if (MtpRecvFileMpInnerPrepare(&ctx, mtpTransferTask, emptyFileNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpSession->isDpaEnable) {
        mtpSession->dpaCtx->transInfo.recvFileCtx = &ctx;
        WakeUpDpaThread(mtpTransferTask, fileCtxArr);
        DFILE_LOGI(TAG, "post trans sem here");
    }
    int32_t ret = SetupEpollForReceiving(mtpSession, mtpTransferTask);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    struct epoll_event events[MAX_EPOLL_SIZE];
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        int nfds = epoll_wait(mtpSession->epollFd, events, MAX_EPOLL_SIZE, mtpSession->epollTimeOut);
        if (nfds < 0 || MtpSessionCheckCloseFlag(mtpSession)) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            break;
        }
        if (MtpAddALLTaskToList(events, nfds) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        ret = MtpRecvFileMPInnerPostEvents(mtpTransferTask, events, &ctx, fileCtxArr);
        MtpCleanTaskList();
        if (ret != NSTACKX_EAGAIN) {
            return ret;
        }
        if (ctx.fileRecvNum == mtpTransferTask->fileNum) {
            if (mtpSession->isDpaEnable && MtpPostEvent(mtpTransferTask->mtpSession->dpaCtx->node,
                NotifyDpaThreadTransRecvDone, (void *)mtpTransferTask->mtpSession) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "post event to transfer task failed");
                return NSTACKX_EFAILED;
            }
            return NSTACKX_EOK;
        }
        ret = ProcessRecvSocketWritable(mtpTransferTask, 0);
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    return ctx.fileRecvNum == mtpTransferTask->fileNum ? NSTACKX_EOK : NSTACKX_EFAILED;
}

static int32_t MtpRecvFileInnerPrepare(MtpRecvFileCtx *ctx, MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx)
{
    ctx->pipeOut = mtpTransferTask->mtpSession->mtpPipe[PIPE_OUT];
    ctx->pipeIn = mtpTransferTask->mtpSession->mtpPipe[PIPE_IN];
    if (ctx->pipeOut == INVALID_PIPE_DESC || ctx->pipeIn == INVALID_PIPE_DESC) {
        DFILE_LOGE(TAG, "mtp pipe is closed");
        return NSTACKX_EFAILED;
    }
    ctx->fileFd = mtpFileCtx->fd;
    ctx->sockfd = mtpTransferTask->mtpSession->mtpAcceptSocket[0]->sockfd;
    ctx->fileRecvSize = mtpFileCtx->fileListEntry.fileSize;
    ctx->bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;
    ctx->mtpSession = mtpTransferTask->mtpSession;
    ctx->mtpTransferTask = mtpTransferTask;
    return NSTACKX_EOK;
}

static int32_t MtpCheckRecvFileZeroCopyFailedReason(MtpRecvFileCtx *ctx, int32_t ret)
{
    if (ctx->totalRecv == 0) {
        return NSTACKX_NOTSUPPORT;
    }

    if (ctx->totalWrite == 0) {
        return MtpWriteFileFromPipe(ctx);
    }
    return ret;
}

static int32_t MtpSpliceEpollhandle(MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx, uint64_t minFrameSize)
{
    int32_t ret;
    do {
        ret = MtpSpliceFromSocket(ctx, minFrameSize);
    } while (ret == NSTACKX_EAGAIN);
    if (ret <= 0) {
        return ret;
    }

    ctx->totalRecv += (uint64_t)ret;
    DFILE_LOGD(TAG, "recv fd progress: %d, original size: %llu, totalRecv: %llu",
               mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, ctx->totalRecv);

    return MtpSpliceToFile(ctx, ctx->totalRecv - ctx->totalWrite);
}

static int32_t MtpRecvAndWriteEpollhandle(MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx)
{
    int32_t ret = NSTACKX_EOK;
    int recvRet;
    uint8_t *buf = ctx->mtpSession->mtpBuffer;
    do {
        uint32_t recvSize = GetMinFrameSize(mtpFileCtx->fileListEntry.fileSize -
            ctx->totalRecv, ctx->mtpSession->maxFrameSize);
        if (recvSize == 0) {
            return NSTACKX_EOK;
        }
        recvRet = (int32_t)recv(ctx->sockfd, buf, recvSize, 0);
        if (recvRet > 0) {
            ctx->totalRecv += recvRet;
            ret = MtpWriteFile(ctx, buf, recvRet);
            if (ret != NSTACKX_EOK) {
                return ret;
            }
            ctx->totalWrite += (uint64_t)recvRet;
        } else if (recvRet == 0) {
            DFILE_LOGI(TAG, "mtp recv ret 0!");
            return NSTACKX_EOK;
        } else if (recvRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                break;
            }
            DFILE_LOGE(TAG, "mtp recv file failed ret:%d, fd:%d, errno:%d", ret, ctx->sockfd, errno);
            return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
        }
    } while (true);

    DFILE_LOGD(TAG, "recv fd progress: %d, original size: %llu, totalRecv: %llu",
               mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, ctx->totalRecv);

    return NSTACKX_EOK;
}

static int32_t MtpHandleSocketRecvZeroCopy(uint32_t eventFlags, MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx)
{
    int32_t ret;
    if ((eventFlags & (EPOLLHUP | EPOLLERR))) {
        DFILE_LOGE(TAG, "Socket error detected, eventFlags: %u, error: %d", eventFlags, errno);
        return NSTACKX_EFAILED;
    }
    if (eventFlags & EPOLLRDHUP) {
        DFILE_LOGE(TAG, "socket is down fd:%d, errno:%d", ctx->sockfd, errno);
        return NSTACKX_ENETDOWN;
    }
    if (eventFlags & EPOLLIN) {
        uint64_t minFrameSize = GetMinFrameSize(ctx->fileRecvSize, ctx->mtpSession->maxFrameSize);
        ret = MtpSpliceEpollhandle(mtpFileCtx, ctx, minFrameSize);
        if (ret < 0) {
            return MtpCheckRecvFileZeroCopyFailedReason(ctx, ret);
        }
        ctx->fileRecvSize -= ret;
    }
    return NSTACKX_EOK;
}

static int32_t MtpCheckRstBreak(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    MtpBreakQueueNode *lastNode = (struct MtpBreakQueueNode*)ListGetTail(&mtpSession->mtpBreakQueue);
    if (mtpTransferTask->dFileTrans->transId == lastNode->breakTransId &&
        mtpSession->dFileSession->resetFlag) {
        if (lastNode->breakFileId == mtpFileCtx->fileListEntry.fileId) {
            // set file size to breakpoint size immediately
            mtpTransferTask->totalBytes -= mtpFileCtx->fileListEntry.fileSize - lastNode->breakPointSize;
            mtpFileCtx->fileListEntry.fileSize = lastNode->breakPointSize;
            DFILE_LOGI(TAG, "recv reset msg, breakpoint: %u", lastNode->breakPointSize);
            mtpFileCtx->dFileTrans->fileList->list[lastNode->breakFileId - 1].fileError = lastNode->breakErrorType;
            mtpTransferTask->mtpSession->dFileSession->resetFlag = NSTACKX_FALSE;
            mtpFileCtx->breakFlag = NSTACKX_TRUE;
            ListRemoveNode(&lastNode->list);
            return NSTACKX_EOK;
        } else if (lastNode->breakFileId > mtpFileCtx->fileListEntry.fileId) {
            // leave reset info in queue for future handle
            DFILE_LOGI(TAG, "recv reset msg, break fileId:%u, current fileId:%u, breakpoint: %u",
                       lastNode->breakFileId, mtpFileCtx->fileListEntry.fileId, lastNode->breakPointSize);
            mtpSession->dFileSession->resetFlag = NSTACKX_FALSE;
        }
    }
    return NSTACKX_EFAILED;
}

static int32_t MtpRecvFileZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx)
{
#ifndef MTP_ZERO_COPY
    return NSTACKX_NOTSUPPORT;
#endif
    int32_t ret;
    bool hasSetProcess = false;
    bool hasSetRst = false;
    struct epoll_event events[MAX_EPOLL_SIZE];
    do {
        // Event-driven architecture to support interupts during transfer
        int nfds = epoll_wait(mtpTransferTask->mtpSession->epollFd, events, MAX_EPOLL_SIZE, -1);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            break;
        }
        for (int i = 0; i < nfds; i++) {
            mtpEpollTask *task = (mtpEpollTask *)events[i].data.ptr;
            if (task->type == TASK_TYPE_EVENT) {
                HandleMtpEvent(events[i], task);
            } else if (task->type == TASK_TYPE_SOCKET) {
                uint32_t eventFlags = events[i].events;
                ret = MtpHandleSocketRecvZeroCopy(eventFlags, mtpFileCtx, ctx);
                if (ret != NSTACKX_EOK) {
                    return ret;
                }
                if (!hasSetProcess && ctx->totalRecv > 0) {
                    FileListSetFileReceiveProcessing(mtpFileCtx->dFileTrans->fileList,
                        mtpFileCtx->fileListEntry.fileId);
                    hasSetProcess = true;
                }
                MtpRefreshBytesTransferred(mtpTransferTask,
                    ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv, (uint64_t)ret, 0);
            } else {
                DFILE_LOGE(TAG, "epoll_wait invalid task type, fd %d", events[i].data.fd);
            }
        }
        if (!hasSetRst) {
            hasSetRst = (MtpCheckRstBreak(mtpTransferTask, mtpFileCtx) == NSTACKX_EOK);
        }
    } while (!MtpSessionCheckCloseFlag(ctx->mtpSession) && ctx->totalRecv < mtpFileCtx->fileListEntry.fileSize);

    if (mtpFileCtx->breakFlag) {
        return NSTACKX_EFAILED;
    }
    mtpTransferTask->bytesTransferred = ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv;
    if (ctx->totalWrite != ctx->totalRecv || ctx->totalWrite != mtpFileCtx->fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "recv file fd:%d failed, recv data:%lu, write data:%lu",
            mtpFileCtx->fd, ctx->totalRecv, ctx->totalWrite);
        ret = NSTACKX_EFAILED;
        return MtpCheckRecvFileZeroCopyFailedReason(ctx, ret);
    }
    return NSTACKX_EOK;
}

static int32_t MtpHandleSocketRecvNonZeroCopy(uint32_t eventFlags, MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx)
{
    int32_t ret;
    if ((eventFlags & (EPOLLHUP | EPOLLERR))) {
        DFILE_LOGE(TAG, "Socket error detected, eventFlags: %u, error: %d", eventFlags, errno);
        return NSTACKX_EFAILED;
    }
    if (eventFlags & EPOLLRDHUP) {
        DFILE_LOGE(TAG, "socket is down fd:%d, errno:%d", ctx->sockfd, errno);
        return NSTACKX_ENETDOWN;
    }
    if (eventFlags & EPOLLIN) {
        ret = MtpRecvAndWriteEpollhandle(mtpFileCtx, ctx);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    return NSTACKX_EOK;
}

int32_t MtpRecvFileNonZeroCopy(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx)
{
    int32_t ret = NSTACKX_EFAILED;
    bool hasSetProcess = false;
    bool hasSetRst = false;
    struct epoll_event events[MAX_EPOLL_SIZE];
    do {
        // Event-driven architecture to support interupts during transfer
        int nfds = epoll_wait(mtpTransferTask->mtpSession->epollFd, events, MAX_EPOLL_SIZE, -1);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            break;
        }
        for (int i = 0; i < nfds; i++) {
            mtpEpollTask *task = (mtpEpollTask *)events[i].data.ptr;
            if (task->type == TASK_TYPE_EVENT) {
                HandleMtpEvent(events[i], task);
            } else if (task->type == TASK_TYPE_SOCKET) {
                uint32_t eventFlags = events[i].events;
                ret = MtpHandleSocketRecvNonZeroCopy(eventFlags, mtpFileCtx, ctx);
                if (ret != NSTACKX_EOK) {
                    return ret;
                }
                if (!hasSetProcess && ctx->totalRecv > 0) {
                    FileListSetFileReceiveProcessing(mtpFileCtx->dFileTrans->fileList,
                        mtpFileCtx->fileListEntry.fileId);
                    hasSetProcess = true;
                }
                MtpRefreshBytesTransferred(mtpTransferTask,
                    ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv, ret, 0);
            } else {
                DFILE_LOGE(TAG, "epoll_wait invalid task type, fd %d", events[i].data.fd);
            }
        }
        if (!hasSetRst) {
            hasSetRst = (MtpCheckRstBreak(mtpTransferTask, mtpFileCtx) == NSTACKX_EOK);
        }
    } while (!MtpSessionCheckCloseFlag(ctx->mtpSession) && ctx->totalRecv < mtpFileCtx->fileListEntry.fileSize);

    if (mtpFileCtx->breakFlag) {
        return NSTACKX_EFAILED;
    }
    mtpTransferTask->bytesTransferred = ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv;
    if (ctx->totalWrite != ctx->totalRecv || ctx->totalWrite != mtpFileCtx->fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "recv file fd:%d failed, recv data:%lu, write data:%lu",
            mtpFileCtx->fd, ctx->totalRecv, ctx->totalWrite);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpRecvFileInner(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        return NSTACKX_EOK;
    }

    MtpRecvFileCtx ctx;
    (void)memset_s(&ctx, sizeof(MtpRecvFileCtx), 0, sizeof(MtpRecvFileCtx));
    if (MtpRecvFileInnerPrepare(&ctx, mtpTransferTask, mtpFileCtx) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    int32_t ret = MtpRecvFileZeroCopy(mtpTransferTask, mtpFileCtx, &ctx);
    if (ret == NSTACKX_NOTSUPPORT) {
        ret = MtpRecvFileNonZeroCopy(mtpTransferTask, mtpFileCtx, &ctx);
    }
    return ret;
}

void InitMtpMpSendFileCtx(MtpFileCtx *mtpFileCtx, MtpTransferTask *mtpTransferTask)
{
    mtpFileCtx->fileSendSize = mtpFileCtx->fileListEntry.fileSize;
    mtpTransferTask->maxSendFileid =
        (uint16_t)NSTACKX_MAX(mtpTransferTask->maxSendFileid, (uint16_t)mtpFileCtx->mtpFileId);
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        return;
    }
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    uint32_t blocksize = (mtpTransferTask->mtpSession->msgSize - frameOffset);
    mtpFileCtx->totalBlock = (uint32_t)((mtpFileCtx->fileListEntry.fileSize - 1) /
        blocksize + 1);
}

int32_t MtpSendFileNonZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    uint64_t totalSend = 0;
    mtpFileCtx->totalSend = 0;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    uint64_t fileSendSize = mtpFileCtx->fileListEntry.fileSize;
    uint64_t bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;

    uint8_t *buf = mtpSession->mtpBuffer;

    int32_t ret = NSTACKX_EFAILED;
    bool hasSetProcess = false;
    uint16_t sessionId = mtpSession->dFileSession->sessionId;
    do {
        if (mtpTransferTask->periodRunning == NSTACKX_FALSE) {
            ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodStartTime);
            mtpTransferTask->periodRunning = NSTACKX_TRUE;
        }
        int readRet = pread64(mtpFileCtx->fd, buf, GetMinFrameSize(mtpSession->maxFrameSize, fileSendSize), totalSend);
        DFILE_LOGD(TAG, "sid %u send fd progress: %d, original size: %llu, totalSend: %llu readret %d",
            sessionId, mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, (uint64_t)totalSend, readRet);
        if (readRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "read failed: ret %d, fd:%d, errno %d", ret, mtpFileCtx->fd, errno);
            if (mtpFileCtx->fileListEntry.specState != DFILE_SPEC_STATE_ISDIR && errno == EISDIR) {
                mtpFileCtx->fileListEntry.specState = DFILE_SPEC_STATE_ISDIR;
            }
            return ret;
        } else if (readRet == 0 || (totalSend + (uint64_t)readRet) == mtpFileCtx->fileListEntry.fileSize) {
            ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, (totalSend + readRet), true);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed, IsFileSizeChange error: %d", ret);
                return ret;
            }
        }
        ret = MtpSocketSend(mtpSession, sockfd, buf, readRet, mtpSession->msgSize);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        totalSend += (uint64_t)readRet;
        mtpFileCtx->totalSend = totalSend;
        fileSendSize -= (uint64_t)readRet;
        if (!hasSetProcess && totalSend > 0) {
            FileListSetFileSendProcessing(mtpFileCtx->dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
            hasSetProcess = true;
        }
        mtpTransferTask->intervalSendCount++;
        MtpRefreshBytesTransferred(mtpTransferTask,
            bytesTransferredBeforeCurrentFile + (uint64_t)totalSend, readRet, 0);
    } while (!MtpSessionCheckCloseFlag(mtpSession) && (uint64_t)totalSend < mtpFileCtx->fileListEntry.fileSize);

    mtpTransferTask->bytesTransferred = bytesTransferredBeforeCurrentFile + (uint64_t)totalSend;
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG");
        return NSTACKX_EFAILED;
    }
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);
    return NSTACKX_EOK;
}

static bool McastShouldUseMulticast(const struct DFileMultiCastGroup *mcastGroup)
{
    if (mcastGroup == NULL) {
        return false;
    }

    /* 条件1: 组播socket存在 */
    if (mcastGroup->mtpMcastSocket == NULL) {
        return false;
    }

    /* 条件2: 组播组内Client数量 >= 2 */
    if (mcastGroup->sessionNum <= 1) {
        return false;
    }
    if (mcastGroup->mcastSendTaskQueueSize == 0) {
        return false;
    }
    return true;
}

#define MCAST_RUNNING          (mcastSendProgress->curSessionId != 0)
#define MCAST_BASE_DONE        (MCAST_RUNNING && (mcastSendProgress->initialSend + mcastSendProgress->curSend) >= mtpTransferTask->totalBytes)

static int32_t MtpSendFileNonZeroCopyMcast(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    uint64_t totalSend = 0;
    uint64_t uniPeriodBytes = 0;
    uint64_t uniPeriodTimeDiffMs = 0;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    uint64_t fileSendSize = mtpFileCtx->fileListEntry.fileSize;
    uint64_t bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;
    uint16_t sessionId = mtpSession->dFileSession->sessionId;
    if (IsMtpFileAllMarked(mtpFileCtx)) {
        DFILE_LOGI(TAG, "MCAST filed is sent: sid %u fileId %u", sessionId, mtpFileCtx->fileListEntry.fileId);
        return NSTACKX_EOK;
    }

    int32_t ret = NSTACKX_EFAILED;
    bool hasSetProcess = false;
    /* blockIndex 基于 4MB 块大小计算 */
    uint32_t blockIndex = 0;
    uint64_t maxFrameSize = FILE_BLOCK_SIZE;
    uint8_t *mcast_buf = (uint8_t *)calloc(FILE_BLOCK_SIZE, sizeof(uint8_t));
    if (mcast_buf == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: calloc MCAST buffer failed");
        return NSTACKX_EFAILED;
    }
    uint8_t *buf = mcast_buf;
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    do {
        /* 检测是否需要切换到组播 */
        DFILE_LOGI(TAG, "MCAST judge: mcasting %d tousemcast %d McastShouldUseMulticast %d sessionId %d "
            "curMcastSessionId %d mcastSendTaskQueueSize %d initial %d current %d total %d isMcastBaseDone %u",
            mtpTransferTask->mcasting, mtpSession->dFileSession->toUseMcast, McastShouldUseMulticast(&g_multicastGroup),
            sessionId, mcastSendProgress->curSessionId,
            g_multicastGroup.mcastSendTaskQueueSize, mcastSendProgress->initialSend, mcastSendProgress->curSend,
            mtpTransferTask->totalBytes, MCAST_BASE_DONE);
        if (!mtpTransferTask->mcasting && mtpSession->dFileSession->toUseMcast &&
            McastShouldUseMulticast(&g_multicastGroup) &&
            g_multicastGroup.currentFileHash == mtpTransferTask->fileHash && (MCAST_RUNNING) &&
            (mtpTransferTask->isMcastBaseTask || (!MCAST_BASE_DONE))) {
            while (MCAST_BASE_DONE && NSTACKX_ATOM_FETCH(&mcastSendProgress->McastingTaskNum) > 1 &&
                   g_multicastGroup.currentFileHash == mtpTransferTask->fileHash &&
                   mcastSendProgress->curSessionId != 0) {
                pthread_mutex_lock(&mcastSendProgress->mcastBatchLock);
                struct timespec timeout;
                clock_gettime(CLOCK_REALTIME, &timeout);
                timeout.tv_sec += 1;  // 1秒超时

                int waitRet = pthread_cond_timedwait(&mcastSendProgress->mcastBatchDone,
                                                     &mcastSendProgress->mcastBatchLock, &timeout);
                DFILE_LOGI(TAG,
                    "MCAST MULTY sid %u cur task done, totalSend=%llu mcastingtaskNum %u isMcastBaseDone %d "
                    "curSessionId %u mcast filehash %u cur filehash %u", sessionId, totalSend,
                    NSTACKX_ATOM_FETCH(&mcastSendProgress->McastingTaskNum), MCAST_BASE_DONE,
                    mcastSendProgress->curSessionId, g_multicastGroup.currentFileHash, mtpTransferTask->fileHash);
                if (waitRet == ETIMEDOUT) {
                    // 超时，检查是否应该退出等待
                    // 继续等待
                    pthread_mutex_unlock(&mcastSendProgress->mcastBatchLock);
                    continue;
                }
                pthread_mutex_unlock(&mcastSendProgress->mcastBatchLock);
            }
            if (mcastSendProgress->curSessionId == 0 ||
                g_multicastGroup.currentFileHash != mtpTransferTask->fileHash ||
                (MCAST_BASE_DONE && sessionId != mcastSendProgress->curSessionId)) {
                DFILE_LOGI(TAG,
                    "cursessionId %u mcast filehash %u cur filehash %u isMcastBaseDone %d mcastSendTaskQueueSize %d "
                    "sessionId %u", mcastSendProgress->curSessionId, g_multicastGroup.currentFileHash,
                    mtpTransferTask->fileHash, MCAST_BASE_DONE, g_multicastGroup.mcastSendTaskQueueSize, sessionId);
                continue;
            }
            NSTACKX_ATOM_FETCH_INC(&mcastSendProgress->McastingTaskNum);

            DFILE_LOGI(TAG,
                "MCAST enter wait retransmit state1, sid %u switch to multicast flag detected, totalSend=%llu "
                "mcastingtaskNum %u", sessionId, totalSend,
                NSTACKX_ATOM_FETCH(&mcastSendProgress->McastingTaskNum));
            mtpTransferTask->mcasting = 1;
            /* 保存已发送的数据量 */
            mtpTransferTask->bytesTransferred = bytesTransferredBeforeCurrentFile + (uint64_t)totalSend;

            /* 进入等待重传状态机 */
            ret = MtpWaitRetransmitStateMachine(mtpTransferTask);
            NSTACKX_ATOM_FETCH_DEC(&mcastSendProgress->McastingTaskNum);
            /* 检查等待重传状态机是否异常退出 */
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: sid %u MtpWaitRetransmitStateMachine, ret=%d", sessionId, ret);
                free(mcast_buf);
                return ret;
            }
            /* 检查是否需要回退到单播模式（组播失败） */
            if (mtpTransferTask->mcastFallback) {
                DFILE_LOGI(TAG, "MCAST fallback to unicast sid %u , bytesTransferred=%llu totalBytes=%llu",
                    sessionId, mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                /* 更新进度，继续单播发送剩余数据 */
                bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;
                totalSend = 0;
                blockIndex = 0;
                fileSendSize = mtpFileCtx->fileListEntry.fileSize - mtpFileCtx->totalSend;
                mtpTransferTask->mcastFallback = 0;
                continue;  /* 继续单播发送循环 */
            }
            bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;

            if (IsMtpFileAllMarked(mtpFileCtx)) {
                DFILE_LOGI(TAG, "MCAST file sent process: sid %u fileId %u",
                    sessionId, mtpFileCtx->fileListEntry.fileId);
                break;
            }
            while (blockIndex < mtpFileCtx->totalBlock && IsMtpFileBlockMarked(mtpFileCtx, blockIndex)) {
                uint64_t sendSize = (blockIndex == (mtpFileCtx->totalBlock - 1)) ?
                    (mtpFileCtx->fileListEntry.fileSize - (uint64_t)blockIndex * FILE_BLOCK_SIZE) : FILE_BLOCK_SIZE;
                totalSend += sendSize;
                DFILE_LOGI(TAG, "MCAST&UNI block sent process: sid %u fileid %d block %d marked totalSend %llu",
                    sessionId, mtpFileCtx->fileListEntry.fileId, blockIndex, totalSend);
                blockIndex++;
            }
            fileSendSize = mtpFileCtx->fileListEntry.fileSize - mtpFileCtx->totalSend;
        }
        struct timespec uniStartTime;
        ClockGetTime(CLOCK_MONOTONIC, &uniStartTime);
        while (blockIndex < mtpFileCtx->totalBlock && IsMtpFileBlockMarked(mtpFileCtx, blockIndex)) {
            uint64_t sendSize = (blockIndex == (mtpFileCtx->totalBlock - 1)) ?
                (mtpFileCtx->fileListEntry.fileSize - (uint64_t)blockIndex * FILE_BLOCK_SIZE) : FILE_BLOCK_SIZE;
            totalSend += sendSize;
            DFILE_LOGI(TAG, "MCAST&UNI block sent process: sid %u fileid %d block %d marked totalSend %llu",
                sessionId, mtpFileCtx->fileListEntry.fileId, blockIndex, totalSend);
            blockIndex++;
        }
        if (mtpTransferTask->periodRunning == NSTACKX_FALSE) {
            ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodStartTime);
            mtpTransferTask->periodRunning = NSTACKX_TRUE;
        }
        int readRet = (int)pread64(mtpFileCtx->fd,
            buf, GetMinFrameSize(maxFrameSize, fileSendSize), (off64_t)blockIndex * FILE_BLOCK_SIZE);
        DFILE_LOGI(TAG, "MCAST MTP pread info sid %u send fd progress: %d, original size: %llu, uniTotalSend %llu "
            "totalSend %llu readRet %d", sessionId, mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize,
            (uint64_t)totalSend, mtpFileCtx->totalSend, readRet);

        if (readRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "MCAST failed to read: ret %d, fd:%d, errno %d, readLen %llu,"
                "offset %llu, fileSendSize %llu",
                ret, mtpFileCtx->fd, errno,
                GetMinFrameSize(maxFrameSize, fileSendSize), (off64_t)blockIndex * FILE_BLOCK_SIZE, fileSendSize);
            free(mcast_buf);
            return ret;
        } else if (readRet == 0 || (totalSend + readRet) == mtpFileCtx->fileListEntry.fileSize) {
            ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, (totalSend + readRet), false);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
                mtpFileCtx->totalSend = (uint64_t)totalSend;
                free(mcast_buf);
                return ret;
            }
        }
        ret = MtpSendFileLargeDataFrameHeader(mtpTransferTask, mtpFileCtx->fileListEntry.fileId,
            (uint64_t)readRet, blockIndex);
        if (ret != NSTACKX_EOK) {
            free(mcast_buf);
            return ret;
        }
        DFILE_LOGD(TAG, "MCAST MTP Send Header sid %u len %lu", sessionId, sizeof(FileLargeDataFrame));
        ret = MtpSocketSend(mtpSession, sockfd, buf, readRet, mtpSession->maxFrameSize);
        if (ret != NSTACKX_EOK) {
            free(mcast_buf);
            return ret;
        }
        DFILE_LOGD(TAG, "MCAST MTP Send Payload sid %u len %lu", sessionId, readRet);
        /* 更新当前块内发送偏移 */
        totalSend += (uint64_t)readRet;
        mtpFileCtx->totalSend += (uint64_t)readRet;
        fileSendSize -= (uint64_t)readRet;
        /* 标记当前 blockIndex 为已发送 */
        MarkMtpFileBlock(mtpFileCtx, blockIndex);
        DFILE_LOGI(TAG, "MCAST UNI block process: sid %u MTP fileId %u MCAST block %u sent, totalSend = %llu, "
            "Header len %lu, Payload len %lu", sessionId, mtpFileCtx->fileListEntry.fileId, blockIndex,
            (uint64_t)mtpFileCtx->totalSend, sizeof(FileLargeDataFrame), readRet);
        blockIndex++;

        if (!hasSetProcess && totalSend > 0) {
            FileListSetFileSendProcessing(mtpFileCtx->dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
            hasSetProcess = true;
        }
        mtpTransferTask->intervalSendCount++;
        mtpTransferTask->bytesTransferred += (uint64_t)readRet;
        mtpTransferTask->bytesTransferredUniMcast += (uint64_t)readRet;
        uniPeriodBytes += (uint64_t)readRet;

        // 单播发送速率
        struct timespec uniEndTime;
        ClockGetTime(CLOCK_MONOTONIC, &uniEndTime);
        uint32_t uniPacketTimeDiff = GetTimeDiffMs(&uniEndTime, &uniStartTime);
        uniPeriodTimeDiffMs += uniPacketTimeDiff;
        mtpTransferTask->mcastUniTime += uniPacketTimeDiff;
        if (uniPeriodTimeDiffMs >= MCAST_PRINT_INTERVAl && uniPeriodBytes > 0) {
            double uniRate = 1.0 * uniPeriodBytes / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND / uniPeriodTimeDiffMs;
            DFILE_LOGI(TAG,
                "MCAST uni send rate: sid %u totalSentBytes %llu bytes %llu totalTime %llu time %llu rate %.2f MB/s",
                sessionId, mtpTransferTask->bytesTransferredUniMcast, uniPeriodBytes, mtpTransferTask->mcastUniTime,
                uniPeriodTimeDiffMs, uniRate);
            uniPeriodTimeDiffMs = 0;
            uniPeriodBytes = 0;
        }

        MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred, (uint64_t)readRet, 0);
    } while (!MtpSessionCheckCloseFlag(mtpSession) &&
             (uint64_t)mtpFileCtx->totalSend < mtpFileCtx->fileListEntry.fileSize);

    DFILE_LOGI(TAG, "MCAST UNI send done sid %u , totalSend %u mtpFileCtx total %llu",
        sessionId, totalSend, (uint64_t)mtpFileCtx->totalSend);
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MCAST failed: MTP_SESSION_CLOSE_FLAG");
        free(mcast_buf);
        return NSTACKX_EFAILED;
    }
    free(mcast_buf);
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);
    return NSTACKX_EOK;
}

static int32_t MtpSendFileWithSharedBuf(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    uint64_t totalSend = 0;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    uint64_t bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;
    uint32_t readRet;
    uint8_t *buf;
    BufItemResult bufItemRet;
    bufItemRet.bufItem = NULL;
    if (IsMtpFileAllMarked(mtpFileCtx)) {
        return NSTACKX_EOK;
    }

    int32_t ret = NSTACKX_EFAILED;
    do {
        GetBuffItem(mtpTransferTask, bufItemRet.bufItem, mtpFileCtx, &bufItemRet);
        if (bufItemRet.bufItem != NULL) {
            buf = bufItemRet.bufItem->buf;
            readRet = bufItemRet.bufItem->usedLen;
            MarkMtpFileBlock(bufItemRet.targetFileCtx, bufItemRet.bufItem->blockIndex);
        } else {
            return NSTACKX_EFAILED;
        }
        if (readRet == 0 || IsMtpFileAllMarked(mtpFileCtx)) {
            ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, (totalSend + readRet), false);
            if (ret != NSTACKX_EOK) {
                ReturnBufItem(bufItemRet.bufItem);
                DFILE_LOGE(TAG, "MCAST failed, IsFileSizeChange error: %d", ret);
                return ret;
            }
        }
        ret = MtpSendFileLargeDataFrameHeader(mtpTransferTask, bufItemRet.targetFileCtx->fileListEntry.fileId,
            readRet, bufItemRet.bufItem->blockIndex);
        if (ret != NSTACKX_EOK) {
            ReturnBufItem(bufItemRet.bufItem);
            return ret;
        }

        ret = MtpSocketSend(mtpSession, sockfd, buf, readRet, mtpSession->msgSize);
        if (ret != NSTACKX_EOK) {
            ReturnBufItem(bufItemRet.bufItem);
            return ret;
        }

        totalSend += readRet;
        MtpRefreshBytesTransferred(mtpTransferTask,
            bytesTransferredBeforeCurrentFile + (uint64_t)totalSend, (uint64_t)readRet, 0);
    } while (!MtpSessionCheckCloseFlag(mtpSession) && (!IsMtpFileAllMarked(mtpFileCtx)));

    mtpTransferTask->bytesTransferred = bytesTransferredBeforeCurrentFile + totalSend;
    ReturnBufItem(bufItemRet.bufItem);
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG");
        return NSTACKX_EFAILED;
    }
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);
    DFILE_LOGI(TAG, "send a file with fileid:%u, ino:%llu", mtpFileCtx->fileListEntry.fileId, mtpFileCtx->ino);
    return NSTACKX_EOK;
}

static int32_t MtpSendFileUnordered(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        return NSTACKX_EOK;
    }

    if (mtpFileCtx->ino == 0 || mtpTransferTask->mtpSession->unorderTransBackoff == 1) {
        uint64_t fileSendSize = mtpFileCtx->fileListEntry.fileSize;
        if (MtpSendFileLargeDataFrameHeader(mtpTransferTask, mtpFileCtx->fileListEntry.fileId, fileSendSize, 0)
            != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "cannot send LargeDataFrameHeader %llu", fileSendSize);
            return NSTACKX_EFAILED;
        }
        return MtpSendFileNonZeroCopy(mtpTransferTask, mtpFileCtx);
    }
    return MtpSendFileWithSharedBuf(mtpTransferTask, mtpFileCtx);
}

static int32_t ProcessMtpSendEpollEvents(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtxArray, struct epoll_event *events)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    int ret;
    int32_t i = 0;
    List *pos = NULL;
    mtpTaskList *node = NULL;
    mtpEpollTask *task = NULL;
    List *taskList = MtpGetEpollTaskList();
    LIST_FOR_EACH(pos, taskList) {
        node = (mtpTaskList *)pos;
        if (node->task == NULL) {
            LOGI(TAG, "node->task is NULL");
            i++;
            continue;
        }
        task = node->task;
        if (task->type == TASK_TYPE_EVENT) {
            HandleMtpEvent(events[i], task);
            if (IsNeedToCloseSocket(mtpSession, 1)) {
                ClearTransferTaskMpStatus(mtpTransferTask, mtpSession, 1);
            }
            if (IsNeedToHandleSockFail(mtpSession, 0)) {
                return NSTACKX_EFAILED;
            }
            if (IsNeedToHandleSockFail(mtpSession, 1)) {
                HandleSocketFailure(mtpTransferTask, mtpSession, 1);
            }
            // 新克隆给老
            if (mtpSession->transferDoneTransId == mtpTransferTask->transId) {
                mtpTransferTask->sendStatus = MTP_PEER_RECV_DONE;
                mtpSession->transIdSendDone = mtpTransferTask->transId;
                DFILE_LOGI(TAG, "MTP_PEER_RECV_DONE 111");
                return NSTACKX_EOK;
            }
        } else if (task->type == TASK_TYPE_SOCKET) {
            int sockId = (int)task->sockId;
            uint32_t eventFlags = events[i].events;
            if (!CheckIfMtpSocketValid(mtpSession, sockId)) {
                continue;
            }
            ret = HandleSendEpollEvent(mtpTransferTask, sockId, eventFlags, mtpFileCtxArray);
            if (ret != NSTACKX_EAGAIN) {
                return ret;
            }
        } else {
            DFILE_LOGE(TAG, "epoll_wait invalid task type, type %d, fd %d", task->type, events[i].data.fd);
        }
        i++;
    }
    return NSTACKX_EOK;
}

int32_t CheckTwoLinkWork(const MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask->recBytesTranferred[0].inited && mtpTransferTask->recBytesTranferred[1].inited) {
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

static bool IsDFileTransferFinishAllSend(MtpTransferTask *mtpTransferTask)
{
    return !mtpTransferTask->hasFileSendByMtp || (mtpTransferTask->sendStatus == MTP_EVENT_DFILE_SEND_DONE ||
                (mtpTransferTask->sendStatus == MTP_PEER_RECV_DONE && mtpTransferTask->isTransferDone));
}

static int32_t MtpMpSendFileList(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "mtp send file list start, transid %d", mtpTransferTask->dFileTrans->transId);
    uint32_t fileNum = mtpTransferTask->fileNum;
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    MtpFileCtx *mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        return NSTACKX_ENOMEM;
    }
    MtpFileCtxArr *fileCtxArr = calloc(1, sizeof(MtpFileCtxArr));
    if (fileCtxArr == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        free(mtpFileCtxArray);
        return NSTACKX_ENOMEM;
    }
    fileCtxArr->mtpFileCtxArray = mtpFileCtxArray;
    NSTACKX_ATOM_SET(&fileCtxArr->refCnt, 1);
    int ret = NSTACKX_EFAILED;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpTransferTask->emptyFileNum == fileNum) {
        DFILE_LOGI(TAG, "all empty file, jump, filenum %d", fileNum);
        goto REFRESH;
    }
    mtpTransferTask->mtpSession->epollTimeOut = 0;
    if (mtpTransferTask->mtpSession->isDpaEnable) {
        WakeUpDpaThread(mtpTransferTask, fileCtxArr);
        DFILE_LOGI(TAG, "post trans sem here");
    }
    struct epoll_event events[MAX_EPOLL_SIZE];
    mtpTransferTask->fastRetrySockId = -1;
    mtpSession->mtpMpBytesTransferred[0] = 0;
    mtpSession->mtpMpBytesTransferred[1] = 0;
    //for GetSendSockId to send first file first block by sock 0
    mtpTransferTask->mtpMpWorkIndex = 1;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        int nfds = epoll_wait(mtpSession->epollFd, events, MAX_EPOLL_SIZE, mtpSession->epollTimeOut);
        if (nfds < 0 || MtpSessionCheckCloseFlag(mtpSession)) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            goto L_ERR_SEND_FILE_LIST;
        }
        if (MtpAddALLTaskToList(events, nfds) != NSTACKX_EOK) {
            goto L_ERR_SEND_FILE_LIST;
        }
        ret = ProcessMtpSendEpollEvents(mtpTransferTask, mtpFileCtxArray, events);
        MtpCleanTaskList();
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "ProcessMtpSendEpollEvents failed errno: %d", errno);
            goto L_ERR_SEND_FILE_LIST;
        }
        if (mtpTransferTask->mtpSession->isDpaEnable && mtpTransferTask->mtpSession->dpaCtx->needWakeUp) {
            WakeUpDpaThread(mtpTransferTask, fileCtxArr);
        }
        if (mtpSession->isDpaEnable && mtpSession->dpaCtx->isDpaError &&
            mtpSession->dpaCtx->errCode != NSTACKX_EFAILED) {
            DFILE_LOGE(TAG, "err %d, stop transfer", mtpSession->dpaCtx->errCode);
            ret = mtpSession->dpaCtx->errCode;
            goto L_ERR_SEND_FILE_LIST;
        }
        if (mtpSession->isDpaEnable && mtpSession->dpaCtx->isDpaError && !mtpTransferTask->isTransferDone) {
            DFILE_LOGW(TAG, "dpa error, send remain file by mtp");
            mtpTransferTask->sendStatus = MTP_EVENT_DPA_ERROR;
            mtpTransferTask->mtpSession->epollTimeOut = 0;
        }
        ret = ProssSendData(mtpTransferTask, mtpFileCtxArray);
        if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "ProssSendData failed errno: %d", errno);
            goto L_ERR_SEND_FILE_LIST;
        }
        if (mtpSession->isDpaEnable) {
            if (IsDFileTransferFinishAllSend(mtpTransferTask) &&
                mtpTransferTask->mtpSession->dpaCtx->dpaSendDone) {
                if (!ListIsEmpty(&mtpSession->dpaCtx->retranFileList)) {
                    DFILE_LOGI(TAG, "retran error file");
                    mtpTransferTask->sendStatus = MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE;
                } else {
                    DFILE_LOGI(TAG, "transfer set done");
                    mtpTransferTask->sendStatus = MTP_EVENT_SET_DONE;
                }
            }
            if (mtpTransferTask->sendStatus == MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE) {
                ret = ProssDpaErrorFilesData(mtpTransferTask);
                if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
                    goto L_ERR_SEND_FILE_LIST;
                }
            }
        } else {
            if (mtpTransferTask->sendStatus == MTP_PEER_RECV_DONE && mtpTransferTask->isTransferDone) {
                mtpTransferTask->sendStatus = MTP_EVENT_SET_DONE;
            }
        }
        if (mtpTransferTask->sendStatus == MTP_EVENT_SET_DONE) {
            mtpSession->sendLimitBlock[0] = NSTACKX_FALSE;
            mtpSession->sendLimitBlock[1] = NSTACKX_FALSE;
            DFILE_LOGI(TAG, "sock0 sendLimit: %u, sendLimitBlockTime: %u ms; "
                "sock1 sendLimit: %u, sendLimitBlockTime: %u ms",
                mtpSession->sendLimit[0], mtpSession->sendLimitBlockTime[0],
                mtpSession->sendLimit[1], mtpSession->sendLimitBlockTime[1]);
            break;
        }
    }
    if (mtpSession->isDpaEnable && mtpSession->dpaCtx->isDpaError) {
        DFILE_LOGI(TAG, "dpa error, disable dpa");
        mtpSession->isDpaEnable = false;
    }
REFRESH:
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->totalBytes, 0, 0);
    FreeMtpFileCtxArray(fileCtxArr);
#ifndef ENABLE_IOURING
    ClearMtpSendInfoList(&mtpSession->mtpSendInfoList[0]);
    ClearMtpSendInfoList(&mtpSession->mtpSendInfoList[1]);
#endif
    if (mtpTransferTask->mtpSession->isDpaEnable) {
        DFILE_LOGI(TAG, "wait for recv transferDoneFrame");
        SemWait(&mtpTransferTask->mtpSession->dpaCtx->transDoneSem);
    }
    PrintMtpSockStat(mtpTransferTask->mtpSession);
    DFILE_LOGI(TAG, "session %d mtp send file list success", mtpTransferTask->mtpSession->dFileSession->sessionId);
    return NSTACKX_EOK;
L_ERR_SEND_FILE_LIST:
    FreeMtpFileCtxArray(fileCtxArr);
    return ret;
}

static int32_t MtpSendFileInner(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        return NSTACKX_EOK;
    }

    int32_t ret = MtpSendFileZeroCopy(mtpTransferTask, mtpFileCtx);
    if (ret == NSTACKX_NOTSUPPORT) {
        ret = MtpSendFileNonZeroCopy(mtpTransferTask, mtpFileCtx);
    }

    return ret;
}

static int32_t MtpSkipFailFile(MtpSession* session, MtpFileCtx *curMtpFileCtx)
{
    int32_t ret;
    ret = MtpSendRstFrame(session, DFILE_RST_FRAME_TYPE_NOTIFY, curMtpFileCtx);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp send rst frame failed");
        return NSTACKX_EFAILED;
    }
    ret = MtpWaitForRstFrameAck(session, DFILE_RST_FRAME_TYPE_NOTIFY, curMtpFileCtx);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp wait rst frame ack failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

/* 初始化组播发送的文件上下文，使用 4MB 块大小 */
static int32_t InitMtpMcastSendFileCtx(MtpFileCtx *mtpFileCtx)
{
    mtpFileCtx->fileSendSize = mtpFileCtx->fileListEntry.fileSize;

    if (mtpFileCtx->fileListEntry.fileSize == 0) {
        return NSTACKX_EOK;
    }

    /* 使用 4MB 作为块大小计算总块数 */
    mtpFileCtx->totalBlock = (uint32_t)((mtpFileCtx->fileListEntry.fileSize - 1) / FILE_BLOCK_SIZE + 1);
    mtpFileCtx->blockBitmapSize = ((mtpFileCtx->totalBlock - 1) >> UINT8_BITWIDTH_SHIFT) + 1;
    mtpFileCtx->blockBitmap = calloc(mtpFileCtx->blockBitmapSize, sizeof(char));
    if (mtpFileCtx->blockBitmap == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: mtp file bitmap calloc failed, bitmap size=%u", mtpFileCtx->blockBitmapSize);
        return NSTACKX_ENOMEM;
    }
    mtpFileCtx->latestUnmarkBlock = 0;
    DFILE_LOGI(TAG, "MCAST InitMtpMcastSendFileCtx: fileSize=%llu, totalBlock=%u, bitmapSize=%u",
        (unsigned long long)mtpFileCtx->fileListEntry.fileSize, mtpFileCtx->totalBlock, mtpFileCtx->blockBitmapSize);
    return NSTACKX_EOK;
}

static int32_t MtpSendFileListMcast(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "MCAST mtp send file list start, sid %u", mtpTransferTask->mtpSession->dFileSession->sessionId);
    DFILE_LOGI(TAG, "MCAST current version disable zerocopy");
    uint32_t fileNum = mtpTransferTask->fileNum;
    mtpTransferTask->mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (mtpTransferTask->mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "mtpTransferTask->mtpFileCtxArray malloc failed");
        return NSTACKX_ENOMEM;
    }
    DFileOptValueClearPolicy policy = mtpTransferTask->mtpSession->dFileSession->clearPolicy;
    /* 第一步：先打开所有文件 */
    int32_t ret = NSTACKX_EFAILED;
    DFILE_LOGI(TAG, "filenum = %lu", fileNum);
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpTransferTask->mtpFileCtxArray[i];
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: client read mintp file ctx failed!");
            goto L_ERR_SEND_FILE_LIST;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "MCAST failed: client pipe get file fd is wrong");
            goto L_ERR_SEND_FILE_LIST;
        }
        mtpTransferTask->fdList[i] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[i] = curMtpFileCtx->mtpFileId;
        /* 初始化 bitmap，非 isMultiPathMtp 时使用 4MB 块大小 */
        if (!mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
            ret = InitMtpMcastSendFileCtx(curMtpFileCtx);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: InitMtpMcastSendFileCtx failed for file %u", i + 1);
                goto L_ERR_SEND_FILE_LIST;
            }
        }
        if (policy != CLEAR_POLICY_ALL &&
            (curMtpFileCtx->fileListEntry.flags & NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL)) {
            // this file cant be opened during prepare phase, skip it
            DFILE_LOGE(TAG, "MCAST failed: mtp open file fail before transfer, skip file %u", i + 1);
            mtpTransferTask->dFileTrans->fileList->list[i].fileError = NSTACKX_EFAILED;
            FileListSetFileSendFail(mtpTransferTask->dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
            continue;
        }
        DFILE_LOGI(TAG, "MCAST initial fileInfo: filenum i %d fileId %lu", i, curMtpFileCtx->mtpFileId);
    }
    ret = McastPushSendTask(&g_multicastGroup, mtpTransferTask);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "push to mcast queue failed, ret %d", ret);
        goto L_ERR_SEND_FILE_LIST;
    }
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpTransferTask->mtpFileCtxArray[i];
        DFILE_LOGI(TAG, "MCAST enter MtpSendFileListMcast done, sid %u file %u totalbytes %lu",
            mtpTransferTask->mtpSession->dFileSession->sessionId, i, mtpTransferTask->totalBytes);
        if (mtpTransferTask->dFileTrans->fileList->list[i].fileError == NSTACKX_EFAILED) {
            DFILE_LOGE(TAG, "mtp open file fail before transfer, skip file %u", i + 1);
            continue;
        }
        ret = MtpSendFileNonZeroCopyMcast(mtpTransferTask, curMtpFileCtx);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: MtpSendFileWithSharedBufMcast failed, ret %d", ret);
            goto L_ERR_SEND_FILE_LIST;
        }
    }
    uint16_t sessionId = mtpTransferTask->mtpSession->dFileSession->sessionId;
    DFILE_LOGI(TAG, "MtpSendFileListMcast done, totalbytes %lu", mtpTransferTask->totalBytes);
    // 打印单播线程四个整体速率
    if (mtpTransferTask->mcastTime) {
        uint32_t mcastRate = 1.0 * mtpTransferTask->bytesTransferredMcast / BYTES_PER_MEBIBYTE *
        MILLIS_PER_SECOND / mtpTransferTask->mcastTime;
        uint32_t mcastValidRate = 1.0 * mtpTransferTask->bytesTransferredValidMcast / BYTES_PER_MEBIBYTE *
        MILLIS_PER_SECOND / mtpTransferTask->mcastTime;
        DFILE_LOGI(TAG, "MCAST uniThread total mcastSendRate sid %u  bytes %llu, time %llu, rate %u MB/s",
            sessionId, mtpTransferTask->bytesTransferredMcast, mtpTransferTask->mcastTime, mcastRate);
        DFILE_LOGI(TAG, "MCAST uniThread total mcastInvalidSendRate sid %u bytes %llu, time %llu, rate %u MB/s",
            sessionId, mtpTransferTask->bytesTransferredValidMcast, mtpTransferTask->mcastTime, mcastValidRate);
    }
    if (mtpTransferTask->mcastRetransTime) {
        uint32_t mcastRetransRate = 1.0 * mtpTransferTask->bytesTransferredRetransMcast / BYTES_PER_MEBIBYTE *
        MILLIS_PER_SECOND / mtpTransferTask->mcastRetransTime;
        DFILE_LOGI(TAG, "MCAST uniThread total mcastRetransSendRate sid %u bytes %llu, time %llu, rate %u MB/s",
            sessionId, mtpTransferTask->bytesTransferredRetransMcast,
            mtpTransferTask->mcastRetransTime, mcastRetransRate);
    }
    if (mtpTransferTask->mcastUniTime) {
        uint32_t mcastUniRate = 1.0 * mtpTransferTask->bytesTransferredUniMcast / BYTES_PER_MEBIBYTE *
        MILLIS_PER_SECOND / mtpTransferTask->mcastUniTime;
        DFILE_LOGI(TAG, "MCAST uniThread total mcastUniSendRate sid %u bytes %llu, time %llu, rate %u MB/s",
            sessionId, mtpTransferTask->bytesTransferredUniMcast, mtpTransferTask->mcastUniTime, mcastUniRate);
    }
    uint64_t mcastTotalTime = mtpTransferTask->mcastTime + mtpTransferTask->mcastRetransTime +
        mtpTransferTask->mcastWaitAckTime + mtpTransferTask->mcastRetransWaitAckTime;
    DFILE_LOGI(TAG,
        "MCAST uniThread total: sid %u mcastTotalTime %llu, mcastWaitAckTime %llu, mcastRetransWaitAckTime %llu",
        sessionId, mcastTotalTime, mtpTransferTask->mcastWaitAckTime, mtpTransferTask->mcastRetransWaitAckTime);
L_ERR_SEND_FILE_LIST:
    return ret;
}

static int32_t MtpSendFileList(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "mtp send file list start");
    DFILE_LOGI(TAG, "current version disable zerocopy.");
    uint32_t fileNum = mtpTransferTask->fileNum;
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    MtpFileCtx *mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    DFileOptValueClearPolicy policy = mtpTransferTask->mtpSession->dFileSession->clearPolicy;
    if (mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        return NSTACKX_ENOMEM;
    }
    int32_t ret;
    if (mtpTransferTask->emptyFileNum == fileNum) {
        DFILE_LOGI(TAG, "all empty file, jump, filenum %d", fileNum);
        goto REFRESH;
    }
    mtpTransferTask->mtpSession->epollTimeOut = 0;
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[i];
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "client read mintp file ctx failed!");
            goto L_ERR_SEND_FILE_LIST;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "client pipe get file fd is wrong");
            goto L_ERR_SEND_FILE_LIST;
        }
        mtpTransferTask->fdList[i] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[i] = curMtpFileCtx->mtpFileId;
        if (policy != CLEAR_POLICY_ALL &&
            (curMtpFileCtx->fileListEntry.flags & NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL)) {
            // this file cant be opened during prepare phase, skip it
            DFILE_LOGE(TAG, "mtp open file fail before transfer, skip file %u", i + 1);
            mtpTransferTask->dFileTrans->fileList->list[i].fileError = NSTACKX_EFAILED;
            FileListSetFileSendFail(mtpTransferTask->dFileTrans->fileList,
                curMtpFileCtx->fileListEntry.fileId);
            continue;
        }
        if (mtpTransferTask->mtpSession->unorderTransSupport) {
            mtpTransferTask->mtpFileCtxArray[i].fd = curMtpFileCtx->fd;
            MtpFileCtx *mCtx = &mtpTransferTask->mtpFileCtxArray[i];
            DFILE_LOGI(TAG, "start send a file i:%d, fileid%d, fino%llu size %llu", i, mCtx->fileListEntry.fileId,
                mCtx->ino, mCtx->fileListEntry.fileSize);
            ret = MtpSendFileUnordered(mtpTransferTask, mCtx);
        } else {
            ret = MtpSendFileInner(mtpTransferTask, curMtpFileCtx);
            if (policy != CLEAR_POLICY_ALL && (ret == NSTACKX_FILE_SIZE_ERROR || ret == NSTACKX_EPERM
                || (ret == NSTACKX_EFAILED && curMtpFileCtx->fileListEntry.specState == DFILE_SPEC_STATE_ISDIR))) {
                // skip file based error during transfer
                DFILE_LOGE(TAG, "mtp file fail during transfer , skip file %u", i + 1);
                mtpTransferTask->totalBytes -= curMtpFileCtx->fileListEntry.fileSize;
                curMtpFileCtx->dFileTrans->fileList->list[i].fileError = ret;
                curMtpFileCtx->fileListEntry.fileError = ret;
                FileListSetFileSendFail(curMtpFileCtx->dFileTrans->fileList,
                    curMtpFileCtx->fileListEntry.fileId);
                ret = MtpSkipFailFile(mtpTransferTask->mtpSession, curMtpFileCtx);
                if (ret != NSTACKX_EOK) {
                    goto L_ERR_SEND_FILE_LIST;
                }
                DFILE_LOGI(TAG, "mtp send file continue");
                continue;
            }
        }
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "mtp send file inner failed ret: %d", ret);
            free(mtpFileCtxArray);
            return ret;
        }
    }
REFRESH:
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->totalBytes, 0, 0);
    free(mtpFileCtxArray);
    DFILE_LOGI(TAG, "session %d mtp send file list success", mtpTransferTask->mtpSession->dFileSession->sessionId);
    return NSTACKX_EOK;

L_ERR_SEND_FILE_LIST:
    free(mtpFileCtxArray);
    return NSTACKX_EFAILED;
}

static void SetMtpSocketQdiscAndBindCore(DFileSession *dFileSession, MtpSocket *clientSocket, uint8_t skIndex)
{
    int32_t ret;
    int32_t qdisc = 1;
    ret = setsockopt(clientSocket->sockfd, SOL_MTP, MTP_QDISC, &qdisc, sizeof(qdisc));
    if (ret < 0) {
        DFILE_LOGW(TAG, "mtp set socket qdisc failed, errno:%d", errno);
    }
    if (!dFileSession->isMultiPathMtp) {
        int32_t bindCore = MTP_BIND_CORE;
        ret = setsockopt(clientSocket->sockfd, SOL_MTP, MTP_CPU_ID, &bindCore, sizeof(bindCore));
        if (ret < 0) {
            DFILE_LOGW(TAG, "mtp socket bind core failed, errno:%d", errno);
        }
    } else {
        int32_t bindCore = dFileSession->linkType[skIndex] == DFILE_LINK_WIRED ?
            (dFileSession->mtpSession->cpuStartIdx + 2) : (dFileSession->mtpSession->cpuStartIdx + 3);
        ret = setsockopt(clientSocket->sockfd, SOL_MTP, MTP_CPU_ID, &bindCore, sizeof(bindCore));
        if (ret < 0) {
            DFILE_LOGW(TAG, "mtp socket bind core failed, errno:%d", errno);
        }
    }
}

static void SetMtpSocketCongConfig(MtpSocket *clientSocket)
{
    int32_t ret;
    struct mtp_cong_config cfg;
    cfg.init_cwnd = MTP_CONG_CONFIG_INIT_CWND;
    cfg.cong_avoid_ratio = MTP_CONG_CONFIG_AVOID_RATIO;
    ret = setsockopt(clientSocket->sockfd, SOL_MTP, MTP_CONG_CONFIG, &cfg, sizeof(cfg));
    if (ret < 0) {
        DFILE_LOGW(TAG, "mtp set socket cong config failed, errno:%d", errno);
    }
    cfg.init_cwnd = 0;
    cfg.cong_avoid_ratio = 0;
    socklen_t len = sizeof(cfg);
    ret = getsockopt(clientSocket->sockfd, SOL_MTP, MTP_CONG_CONFIG, &cfg, &len);
    DFILE_LOGI(TAG, "now mtp init cwnd %u, cong avoid ratio %u, len %u, ret:%d", cfg.init_cwnd, cfg.cong_avoid_ratio,
        len, ret);
}

static int32_t MtpSocketBind(MtpSocket *mSock, const struct sockaddr_in *inAddr)
{
    struct sockaddr_in6 *addr6 = NULL;
    bool isIp4 = inAddr->sin_family == AF_INET;
    struct sockaddr_mtp tmpAddr;
    socklen_t addrlen;

    (void)memset_s(&tmpAddr, sizeof(tmpAddr), 0, sizeof(tmpAddr));
    tmpAddr.sa_family = inAddr->sin_family;
    tmpAddr.port = 0;
    tmpAddr.type = isIp4 ? MTP_ADDR_TYPE_IPV4 : MTP_ADDR_TYPE_IPV6;
    if (isIp4) {
        tmpAddr.ip.addr = inAddr->sin_addr.s_addr;
    } else {
        addr6 = (struct sockaddr_in6 *)inAddr;
        tmpAddr.ip6.flowinfo = addr6->sin6_flowinfo;
        tmpAddr.ip6.scope = addr6->sin6_scope_id;
        (void)memcpy_s(tmpAddr.ip6.addr, sizeof(tmpAddr.ip6.addr), &addr6->sin6_addr, sizeof(addr6->sin6_addr));
    }
    mSock->srcAddr = tmpAddr;
    addrlen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(tmpAddr); /* avoid HM kernel failure */
    return bind(mSock->sockfd, (struct sockaddr *)&tmpAddr, addrlen);
}

int32_t ConnectMtpServerWithTargetDev(DFileSession *dFileSession, MtpSocket *clientSocket,
    const struct sockaddr_in *serverAddr, const struct sockaddr_in *clientAddr, uint8_t skIndex)
{
    if (SetMtpSocketMsgSize(clientSocket->sockfd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "set mtp socket msg size failed");
        goto FAIL_SOCKET;
    }

    int32_t ret = MtpSocketBind(clientSocket, clientAddr);
    if (ret < 0) {
        DFILE_LOGE(TAG, "MtpSocketBind failed errno:%d", errno);
        goto FAIL_SOCKET;
    }

    SetMtpSocketCongConfig(clientSocket);

    bool isIp4 = serverAddr->sin_family == AF_INET;
    struct sockaddr_mtp tmpAddr;
    tmpAddr.sa_family = serverAddr->sin_family;
    tmpAddr.port = serverAddr->sin_port;
    tmpAddr.type = isIp4 ? MTP_ADDR_TYPE_IPV4 : MTP_ADDR_TYPE_IPV6;
    if (isIp4) {
        tmpAddr.ip.addr = serverAddr->sin_addr.s_addr;
    } else {
        struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)serverAddr;
        tmpAddr.ip6.flowinfo = addr6->sin6_flowinfo;
        tmpAddr.ip6.scope = addr6->sin6_scope_id;
        (void)memcpy_s(tmpAddr.ip6.addr, sizeof(tmpAddr.ip6.addr), &addr6->sin6_addr, sizeof(addr6->sin6_addr));
    }

    socklen_t addrlen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(tmpAddr); /* avoid HM kernel failure */
    ret = connect(clientSocket->sockfd, (struct sockaddr *)&tmpAddr, addrlen);
    if (ret != 0) {
        if (errno != EINPROGRESS && errno != EINTR) {
            DFILE_LOGE(TAG, "connect error, %d", GetErrno());
            goto FAIL_SOCKET;
        }
    }

    SetMtpSocketQdiscAndBindCore(dFileSession, clientSocket, skIndex);

    DFILE_LOGI(TAG, "connect success");
    clientSocket->dstAddr = tmpAddr;
    return NSTACKX_EOK;

FAIL_SOCKET:
    return NSTACKX_EFAILED;
}

void WaitMtpTransferTask(const MtpTransferTask *mtpTransferTask, MtpSession *session)
{
    if (mtpTransferTask == NULL && session->mtpTransferTaskQueueSize == 0) {
        SemWait(&session->mtpTransferTaskQueueWait);
    }
}

int32_t PopFrontMtpTransferTaskQueue(MtpSession *session, MtpTransferTask **curMtpSendTask)
{
    if (PthreadMutexLock(&session->mtpTransferTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }
    if (session->mtpTransferTaskQueueSize > 0) {
        *curMtpSendTask = (MtpTransferTask *)ListPopFront(&session->mtpTransferTaskQueue);
        session->mtpTransferTaskQueueSize--;
    }
    if (PthreadMutexUnlock(&session->mtpTransferTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpSendFileHeader(MtpTransferTask *mtpTransferTask)
{
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
    uint32_t maxFrameSize = mtpTransferTask->mtpSession->maxFrameSize < NSTACKX_UDP_MAX_FRAME_SIZE ?
        mtpTransferTask->mtpSession->maxFrameSize : NSTACKX_UDP_MAX_FRAME_SIZE;
    uint32_t fileNum;
    if (dFileTrans->fileList->tarFlag == NSTACKX_TRUE) {
        fileNum = 1;
    } else {
        fileNum = FileListGetNum(dFileTrans->fileList);
    }

    do {
        if (MtpSessionCheckCloseFlag(mtpTransferTask->mtpSession)) {
            DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG detected in send loop, transId=%u", mtpTransferTask->transId);
            return NSTACKX_EFAILED;
        }
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));

        int32_t lastEncodeHeaderFileId = dFileTrans->lastSentHeaderFileId;
        if (CapsEmptyDir(mtpTransferTask->mtpSession->dFileSession)) {
            EncodeFileHeaderFrameV2(dFileTrans->fileList, &lastEncodeHeaderFileId, dFileTrans->sendBuffer,
                maxFrameSize, &dFileTrans->sendBufferLength);
        } else {
            EncodeFileHeaderFrame(dFileTrans->fileList, &lastEncodeHeaderFileId, dFileTrans->sendBuffer,
                maxFrameSize, &dFileTrans->sendBufferLength);
        }
        ((DFileFrame *)dFileTrans->sendBuffer)->header.transId = htons(dFileTrans->transId);

        int32_t ret =
            SendMtpFrame(mtpTransferTask, dFileTrans->sendBuffer, dFileTrans->sendBufferLength, NSTACKX_TRUE, 0);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "send mtp file header frame error");
            return ret;
        }
        if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
            FileHeaderList *headerListNode = calloc(1, sizeof(FileHeaderList));
            if (headerListNode == NULL) {
                DFILE_LOGE(TAG, "calloc headerList error");
                return NSTACKX_EFAILED;
            }
            headerListNode->ptr = calloc(1, dFileTrans->sendBufferLength);
            if (headerListNode->ptr == NULL) {
                free(headerListNode);
                DFILE_LOGE(TAG, "calloc headerList ptr error");
                return NSTACKX_EFAILED;
            }
            headerListNode->sendBufferLength = dFileTrans->sendBufferLength;
            (void)memcpy_s(headerListNode->ptr, dFileTrans->sendBufferLength,
                dFileTrans->sendBuffer, dFileTrans->sendBufferLength);
            ListInsertTail(&mtpTransferTask->headerList, &headerListNode->list);
        }

        dFileTrans->lastSentHeaderFileId = lastEncodeHeaderFileId;
        if (dFileTrans->lastSentHeaderFileId == (int32_t)fileNum) {
            DFILE_LOGI(TAG, "dFileTrans->transId: %u sessionId %d isMultiPathMtp %d", dFileTrans->transId,
                mtpTransferTask->mtpSession->dFileSession->sessionId,
                mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp);
            break;
        }
    } while (NSTACKX_TRUE);
    return NSTACKX_EOK;
}

static int32_t ProcessMtpSendTask(MtpTransferTask *mtpTransferTask)
{
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->dFileTrans->transStartTs);
    mtpTransferTask->dFileTrans->startCpu = GetCpuCount();
    int32_t ret = MtpSendFileHeader(mtpTransferTask);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp send file header failed");
        return ret;
    }
    if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
        ret = MtpMpSendFileList(mtpTransferTask);
    } else if (mtpTransferTask->mtpSession->dFileSession->toUseMcast &&
        !mtpTransferTask->mcastFirstBatchSent &&
        mtpTransferTask->totalBytes != 0) {
        mtpTransferTask->mcastFirstBatchSent = 1;
        ret = MtpSendFileListMcast(mtpTransferTask);
        if (!mtpTransferTask->isMcastBaseTask) {
            DFILE_LOGI(TAG, "not base MCAST transfertask, should call DestroyMtpTransferTask manually sid %d",
                mtpTransferTask->mtpSession->dFileSession->sessionId);
            McastRemoveTransferTask(mtpTransferTask);
        } else {
            DFILE_LOGI(TAG, "MCAST mode: unicast thread releases its ref, task handled by MCAST thread sid %d",
                mtpTransferTask->mtpSession->dFileSession->sessionId);
        }
    } else {
        ret = MtpSendFileList(mtpTransferTask);
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp send file list failed");
        return ret;
    }
    return ret;
}

void SendFileIdSuccFrameHandle(void *arg)
{
    SendFileIdSuccFramCtx *ctx = (SendFileIdSuccFramCtx *)arg;
    (void)SendFileIdSuccFrame(ctx->dFileTrans, ctx->fileId);
    free(ctx);
}

int32_t PostSendFileIdSuccFrameEvent(
    MtpTransferTask *mtpTransferTask, DFileTrans *dFileTrans, MtpFileCtx *curMtpFileCtx)
{
    SendFileIdSuccFramCtx *sendFileIdSuccFramCtx = (SendFileIdSuccFramCtx *)calloc(1, sizeof(SendFileIdSuccFramCtx));
    if (sendFileIdSuccFramCtx == NULL) {
        DFILE_LOGE(TAG, "calloc tmp mtp file sendFileIdSuccFramCtx failed");
        return NSTACKX_EFAILED;
    }
    sendFileIdSuccFramCtx->dFileTrans = dFileTrans;
    sendFileIdSuccFramCtx->fileId = curMtpFileCtx->fileListEntry.fileId;
    DFileSession *dFileSession = mtpTransferTask->mtpSession->dFileSession;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd, SendFileIdSuccFrameHandle,
                  sendFileIdSuccFramCtx) != NSTACKX_EOK) {
        free(sendFileIdSuccFramCtx);
        DFILE_LOGE(TAG, "post mtp process dfile frame handle failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CheckMtpRecvSkipFile(MtpTransferTask *mtpTransferTask, MtpFileCtx *curMtpFileCtx, int i)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    DFileOptValueClearPolicy policy = mtpSession->dFileSession->clearPolicy;
    curMtpFileCtx->breakFlag = NSTACKX_FALSE;
    if (policy != CLEAR_POLICY_ALL &&
        curMtpFileCtx->fileListEntry.specState == DFILE_SPEC_STATE_OPEN_FAIL) {
        DFILE_LOGI(TAG, "mtp recv skip open fail file %u", i + 1);
        mtpTransferTask->dFileTrans->fileList->list[i].fileError = NSTACKX_EFAILED;
        FileListSetFileReceiveFail(curMtpFileCtx->dFileTrans->fileList,
            curMtpFileCtx->fileListEntry.fileId);
        return NSTACKX_EOK;
    }
    // handle breakQueue
    List *tmp = NULL;
    List *p = NULL;
    LIST_FOR_EACH_SAFE(p, tmp, &mtpSession->mtpBreakQueue) {
        MtpBreakQueueNode *tmpNode = (MtpBreakQueueNode *)p;
        uint16_t breakFileId = tmpNode->breakFileId;
        if (breakFileId == curMtpFileCtx->fileListEntry.fileId) {
            curMtpFileCtx->dFileTrans->fileList->list[i].fileError = tmpNode->breakErrorType;
            mtpTransferTask->totalBytes -= curMtpFileCtx->fileListEntry.fileSize - tmpNode->breakPointSize;
            curMtpFileCtx->fileListEntry.fileSize = tmpNode->breakPointSize;
            FileListSetFileReceiveFail(curMtpFileCtx->dFileTrans->fileList,
                curMtpFileCtx->fileListEntry.fileId);
            curMtpFileCtx->breakFlag = NSTACKX_TRUE;
            ListRemoveNode(p);
            free(tmpNode);
            return NSTACKX_EOK;
        } else if (breakFileId < curMtpFileCtx->fileListEntry.fileId) {
            ListRemoveNode(p);
            free(tmpNode);
        }
    }
    return NSTACKX_EFAILED;
}

static int32_t CheckMtpRecvReset(MtpTransferTask *mtpTransferTask, MtpFileCtx *curMtpFileCtx)
{
    DFileOptValueClearPolicy policy = mtpTransferTask->mtpSession->dFileSession->clearPolicy;
    if (policy != CLEAR_POLICY_ALL && curMtpFileCtx->breakFlag) {
        FileListSetFileReceiveFail(curMtpFileCtx->dFileTrans->fileList,
            curMtpFileCtx->fileListEntry.fileId);
        DFILE_LOGI(TAG, "mtp current file send fail, begin to recv next file");
        return NSTACKX_EOK;
    } else {
        DFILE_LOGE(TAG, "mtp recv file inner failed");
        free(curMtpFileCtx);
        return NSTACKX_EFAILED;
    }
}

int32_t ProcessMtpRecvTask(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "ProcessMtpRecvTask start");
    DFILE_LOGI(TAG, "current version disable zerocopy.");
    uint32_t fileNum = mtpTransferTask->fileNum;
    MtpFileCtx *curMtpFileCtx = calloc(1, sizeof(MtpFileCtx));
    if (curMtpFileCtx == NULL) {
        DFILE_LOGE(TAG, "calloc tmp mtp file ctx failed");
        return NSTACKX_ENOMEM;
    }
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    for (uint32_t i = 0; i < fileNum; i++) {
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "server read mintp file ctx failed!");
            goto L_ERR_MTP_RECV_TASK;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "server pipe get file fd is wrong");
            goto L_ERR_MTP_RECV_TASK;
        }
        mtpTransferTask->fdList[i] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[i] = curMtpFileCtx->mtpFileId;
        if (CheckMtpRecvSkipFile(mtpTransferTask, curMtpFileCtx, i) == NSTACKX_EOK) {
            continue;
        }
        int32_t ret = MtpRecvFileInner(mtpTransferTask, curMtpFileCtx);
        if (ret != NSTACKX_EOK) {
            if (CheckMtpRecvReset(mtpTransferTask, curMtpFileCtx) == NSTACKX_EOK) {
                continue;
            }
            return ret;
        }
        DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
        FileListSetFileReceiveSuccess(dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
        if (PostSendFileIdSuccFrameEvent(mtpTransferTask, dFileTrans, curMtpFileCtx) != NSTACKX_EOK) {
            goto L_ERR_MTP_RECV_TASK;
        }
    }
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->totalBytes, 0, 0);
    MtpUpdataDFileTransFSM(mtpTransferTask->mtpSession->dFileSession, mtpTransferTask->dFileTrans, NSTACKX_TRUE);
    free(curMtpFileCtx);
    DFILE_LOGI(TAG, "mtp recv file list success");
    return NSTACKX_EOK;

L_ERR_MTP_RECV_TASK:
    free(curMtpFileCtx);
    return NSTACKX_EFAILED;
}

static int32_t OpenAllFile(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray, uint32_t *emptyFileNum)
{
    uint32_t fileNum = mtpTransferTask->fileNum;
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[i];
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "server read mintp file ctx failed!");
            return NSTACKX_EFAILED;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "server pipe get file fd is wrong");
            return NSTACKX_EFAILED;
        }
        mtpTransferTask->fdList[i] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[i] = curMtpFileCtx->mtpFileId;
        if (InitMtpRecvFileCtxBitmaps(mtpTransferTask, curMtpFileCtx, emptyFileNum,
            mtpTransferTask->mtpSession->msgSize - sizeof(FileLargeDataFrame)) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "InitMtpRecvFileCtxBitmaps failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

int32_t ProcessMtpMpRecvTask(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "ProcessMtpRecvTask start");
    DFILE_LOGI(TAG, "current version disable zerocopy.");
    uint32_t fileNum = mtpTransferTask->fileNum;
    MtpFileCtx *mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        return NSTACKX_ENOMEM;
    }
    MtpFileCtxArr *fileCtxArr = calloc(1, sizeof(MtpFileCtxArr));
    if (fileCtxArr == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        free(mtpFileCtxArray);
        return NSTACKX_ENOMEM;
    }
    fileCtxArr->mtpFileCtxArray = mtpFileCtxArray;
    NSTACKX_ATOM_SET(&fileCtxArr->refCnt, 1);
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    uint32_t emptyFileNum = 0;
    DFILE_LOGI(TAG, "fileNum:%u, emptyFileNum: %u", mtpTransferTask->fileNum, emptyFileNum);
    if (mtpTransferTask->dFileTrans->emptyFileNum > 0 ||
        (mtpTransferTask->mtpSession->isDpaEnable && !mtpTransferTask->mtpSession->localUseDpa)) {
        if (OpenAllFile(mtpTransferTask, mtpFileCtxArray, &emptyFileNum) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "OpenAllFile failed");
            goto L_ERR_MTP_RECV_TASK;
        }
    }
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    int32_t ret = MtpRecvFileMPInner(mtpTransferTask, fileCtxArr, emptyFileNum);
    mtpSession->writeLimitBlock[0] = NSTACKX_FALSE;
    mtpSession->writeLimitBlock[1] = NSTACKX_FALSE;
    DFILE_LOGI(TAG, "sock0 writeLimit: %u, writeLimitBlockTime: %u ms; "
        "sock1 writeLimit: %u, writeLimitBlockTime: %u ms",
        mtpSession->writeLimit[0], mtpSession->writeLimitBlockTime[0],
        mtpSession->writeLimit[1], mtpSession->writeLimitBlockTime[1]);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp recv file inner failed");
        goto L_ERR_MTP_RECV_TASK;
    }
    SendMtpMpV2EndFrame(mtpTransferTask, 0);
    DFileMpLinkSpeedSampling(mtpTransferTask);
#ifdef ENABLE_IOURING
    ret = ClearQueueByRecvDone(mtpTransferTask->mtpSession, 0);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "ClearQueueByRecvDone failed errno: %d", errno);
        goto L_ERR_MTP_RECV_TASK;
    }
    ret = ClearQueueByRecvDone(mtpTransferTask->mtpSession, 1);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "ClearQueueByRecvDone failed errno: %d", errno);
        goto L_ERR_MTP_RECV_TASK;
    }
#endif
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->totalBytes, 0, 0);
    MtpUpdataDFileTransFSM(mtpTransferTask->mtpSession->dFileSession, mtpTransferTask->dFileTrans, NSTACKX_TRUE);
    for (uint32_t i = 0; i < fileNum; i++) {
        free(mtpFileCtxArray[i].blockBitmap);
    }
    FreeMtpFileCtxArray(fileCtxArr);
    DFILE_LOGI(TAG, "mtp recv file list success");
    return NSTACKX_EOK;
L_ERR_MTP_RECV_TASK:
    for (uint32_t i = 0; i < fileNum; i++) {
        free(mtpFileCtxArray[i].blockBitmap);
    }
    FreeMtpFileCtxArray(fileCtxArr);
    return NSTACKX_EFAILED;
}

int32_t ProcessMtpUnorderRecvTask(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "ProcessMtpUnorderRecvTask transId %u", mtpTransferTask->transId);
    uint32_t fileNum = mtpTransferTask->fileNum;
    uint32_t emptyFileNum = 0;
    MtpFileCtx *MtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (MtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file ctx array failed");
        return NSTACKX_ENOMEM;
    }
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    int32_t ret = NSTACKX_EFAILED;
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &MtpFileCtxArray[i];
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, curMtpFileCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "server read mintp file ctx failed!");
            goto L_ERR_MTP_RECV_TASK;
        }
        if (CheckInvalidFd(mtpTransferTask->mtpSession, curMtpFileCtx)) {
            DFILE_LOGE(TAG, "server pipe get file fd is wrong");
            goto L_ERR_MTP_RECV_TASK;
        }
        mtpTransferTask->fdList[i] = curMtpFileCtx->fd;
        mtpTransferTask->mtpFileIdList[i] = curMtpFileCtx->mtpFileId;
        if (CheckMtpRecvSkipFile(mtpTransferTask, curMtpFileCtx, i) == NSTACKX_EOK) {
            continue;
        }
        if (InitMtpRecvFileCtxBitmaps(mtpTransferTask, curMtpFileCtx, &emptyFileNum, FILE_BLOCK_SIZE) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "server init ctx bitmaps failed");
            goto L_ERR_MTP_RECV_TASK;
        }
    }
    mtpTransferTask->mtpFileCtxArray = MtpFileCtxArray;
    mtpTransferTask->emptyFileNum = emptyFileNum;

    ret = MtpRecvFileUnordered(mtpTransferTask, MtpFileCtxArray, emptyFileNum);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp unorder recv file inner failed");
        goto L_ERR_MTP_RECV_TASK;
    }
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->totalBytes, 0, 0);
    MtpUpdataDFileTransFSM(mtpTransferTask->mtpSession->dFileSession, mtpTransferTask->dFileTrans, NSTACKX_TRUE);
    if (mtpTransferTask->mtpSession->dFileSession->toUseMcast) {
        mtpTransferTask->mcastDone = 1;
    }
    DFILE_LOGI(TAG, "mtp unorder recv file list success");
    ret = NSTACKX_EOK;

L_ERR_MTP_RECV_TASK:
    /* 组播场景：MtpFileCtxArray 由组播接收线程在 DestroyMtpTransferTask 中释放 */
    if (!mtpTransferTask->mtpSession->dFileSession->toUseMcast) {
        for (uint32_t i = 0; i < fileNum; i++) {
            free(MtpFileCtxArray[i].blockBitmap);
        }
        free(MtpFileCtxArray);
        mtpTransferTask->mtpFileCtxArray = NULL;
    }
    return ret;
}

int32_t CreateMtpServer(MtpSocket *serverSocket, const struct sockaddr_in *sockAddr)
{
    if (sockAddr == NULL) {
        DFILE_LOGE(TAG, "sockAddr is null");
        return NSTACKX_EFAILED;
    }
    int32_t reuse = 1;
    struct sockaddr_mtp localAddr;
    socklen_t len = sizeof(localAddr);

    int optName;
#if defined(_WIN32) || defined(_WIN64)
    optName = SO_REUSEADDR;
#else
    optName = SO_REUSEPORT;
#endif
    if (setsockopt(serverSocket->sockfd, SOL_SOCKET, optName, &reuse, sizeof(reuse)) != 0) {
        DFILE_LOGE(TAG, "Failed to set server socket! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }
    int32_t ret = MtpSocketBind(serverSocket, sockAddr);
    if (ret < 0) {
        DFILE_LOGE(TAG, "Failed to bind socket, error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (getsockname(serverSocket->sockfd, (struct sockaddr *)(&serverSocket->srcAddr), &len) != 0) {
        DFILE_LOGE(TAG, "Failed to get socket name! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }
    if (SetMtpSocketMsgSize(serverSocket->sockfd) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "set mtp socket msg size failed");
        goto FAIL_SOCKET;
    }
    if (listen(serverSocket->sockfd, 1) != 0) {
        DFILE_LOGE(TAG, "Failed to listen MTP port! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    return NSTACKX_EOK;
FAIL_SOCKET:
    return NSTACKX_EFAILED;
}

static bool CheckUSB3(const uint32_t *speedTime, const DFileMsg *msgData, uint8_t sockId)
{
    if (msgData->notifyLinkRate[sockId].rate >= DFILE_POSSIBLE_USB3_RATE_MB &&
        speedTime[sockId] > MAX_RATE_UPDATE_INTERVAL) {
        return true;
    }
    return false;
}

// 2）USB、HML传输的速度统计打点（依赖传输告知DFile链路类型）
void DFileMpLinkSpeedSampling(MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask == NULL ||
        !mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp ||
        MtpSessionCheckCloseFlag(mtpTransferTask->mtpSession)) {
        return;
    }
#ifdef ENABLE_IOURING
    if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        mtpTransferTask->recBytesTranferred[0].bytesTransferred =
            mtpTransferTask->mtpSession->mtpMpBytesTransferred[0];
        mtpTransferTask->recBytesTranferred[1].bytesTransferred =
            mtpTransferTask->mtpSession->mtpMpBytesTransferred[1];
    }
#endif
    struct timespec endTs;
    ClockGetTime(CLOCK_MONOTONIC, &endTs);
    uint32_t speedTime[2];
    DFileMsg msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    msgData.notifyLinkRate[0].linkType = DFILE_LINK_MAX;
    msgData.notifyLinkRate[1].linkType = DFILE_LINK_MAX;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpTransferTask->recBytesTranferred[0].inited == NSTACKX_TRUE) {
        msgData.notifyLinkRate[0].linkType = mtpTransferTask->recBytesTranferred[0].linkType;
        speedTime[0] = GetTimeDiffMs(&endTs, &mtpTransferTask->recBytesTranferred[0].startTime);
        msgData.notifyLinkRate[0].rate =
            speedTime[0] == 0 ? 0 : 1.0 * mtpTransferTask->recBytesTranferred[0].bytesTransferred /
            DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / speedTime[0];
    } else if (CheckIfMtpSocketValid(mtpSession, 0)) {
        msgData.notifyLinkRate[0].linkType = mtpSession->dFileSession->linkType[0];
        msgData.notifyLinkRate[0].rate = 0;
    }
    if (mtpTransferTask->recBytesTranferred[1].inited == NSTACKX_TRUE) {
        msgData.notifyLinkRate[1].linkType = mtpTransferTask->recBytesTranferred[1].linkType;
        speedTime[1] = GetTimeDiffMs(&endTs, &mtpTransferTask->recBytesTranferred[1].startTime);
        msgData.notifyLinkRate[1].rate =
            speedTime[1] == 0 ? 0 : 1.0 * mtpTransferTask->recBytesTranferred[1].bytesTransferred /
            DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / speedTime[1];
    } else if (CheckIfMtpSocketValid(mtpSession, 1)) {
        msgData.notifyLinkRate[1].linkType = mtpSession->dFileSession->linkType[1];
        msgData.notifyLinkRate[1].rate = 0;
    }

    if (mtpSession->usbType == DFILE_USB2) {
        if ((msgData.notifyLinkRate[0].linkType == DFILE_LINK_WIRED && CheckUSB3(speedTime, &msgData, 0)) ||
            (msgData.notifyLinkRate[1].linkType == DFILE_LINK_WIRED && CheckUSB3(speedTime, &msgData, 1))) {
            mtpSession->usbType = DFILE_USB3;
        }
    }
    msgData.fileList.transId = mtpTransferTask->dFileTrans->transId;
    DFILE_LOGI(TAG, "index0: linktype: %u, rate: %u;index1: linktype: %u, rate: %u",
        msgData.notifyLinkRate[0].linkType, msgData.notifyLinkRate[0].rate,
        msgData.notifyLinkRate[1].linkType, msgData.notifyLinkRate[1].rate);
    NotifyMsgRecver(mtpSession->dFileSession, DFILE_ON_MP_SPEED, &msgData);
}

static int32_t SetTransferThreadWorking(MtpSession *mtpSession, uint8_t flag)
{
    if (PthreadMutexLock(&mtpSession->transferThreadWorkingLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }
    mtpSession->isTransferThreadWorking = flag;
    (void)PthreadMutexUnlock(&mtpSession->transferThreadWorkingLock);
    return NSTACKX_EOK;
}

void DFileMtpSenderHandle(MtpSession *mtpSession)
{
    MtpTransferTask *mtpTransferTask = NULL;
    int32_t ret = NSTACKX_EAGAIN;
    while (!mtpSession->closeFlag) {
        WaitMtpTransferTask(mtpTransferTask, mtpSession);
        if (mtpSession->closeFlag) {
            break;
        }
        if (SetTransferThreadWorking(mtpSession, NSTACKX_TRUE) != NSTACKX_EOK) {
            break;
        }
        if (mtpTransferTask == NULL) {
            ret = PopFrontMtpTransferTaskQueue(mtpSession, &mtpTransferTask);
            if (ret != NSTACKX_EOK) {
                break;
            }
        }
        if (mtpTransferTask == NULL) {
            continue;
        }
        mtpSession->mtpTransferTask = mtpTransferTask;
        mtpTransferTask->dFileTrans->startProcess = NSTACKX_TRUE;
        ret = ProcessMtpSendTask(mtpTransferTask);
        mtpTransferTask->dFileTrans->startProcess = NSTACKX_FALSE;
        mtpSession->mtpTransferTask = NULL;
        if (ret != NSTACKX_EOK || MtpSessionCheckCloseFlag(mtpSession)) {
            if (MtpSessionCheckCloseFlag(mtpSession)) {
                ret = NSTACKX_EAGAIN;
            }
            MtpPeerShuttedEvent();
            DestroyMtpTransferTask(mtpTransferTask);
            break;
        }

        if (SetTransferThreadWorking(mtpSession, NSTACKX_FALSE) != NSTACKX_EOK) {
            break;
        }
        DFileMpLinkSpeedSampling(mtpTransferTask);

        MtpFileTask *mtpFileTask = CreateMtpFileCloseTask(mtpSession, mtpTransferTask->fdList,
            mtpTransferTask->mtpFileIdList, mtpTransferTask->fileNum);
        if (mtpFileTask == NULL) {
            DestroyMtpTransferTask(mtpTransferTask);
            ret = NSTACKX_ENOMEM;
            break;
        }
        ret = PushMtpFileTask(mtpSession, mtpFileTask);
        if (ret != NSTACKX_EOK) {
            DestroyMtpTransferTask(mtpTransferTask);
            break;
        }
        DestroyMtpTransferTask(mtpTransferTask);
        mtpTransferTask = NULL;
    }
    DFILE_LOGI(TAG, "sender handle end");
    if (ret < 0 && ret != NSTACKX_EAGAIN) {
        PostFatalEvent(mtpSession->dFileSession, ret);
    }
    DFILE_LOGI(TAG, "sender handle end");
}

void MtpProcessDFileFrameHandle(void *arg)
{
    MtpSession *mtpSession = (MtpSession *)arg;
    int32_t ret = MtpProcessDFileFrame(mtpSession, mtpSession->mtpBuffer);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp process DFile frame failed");
        PostFatalEvent(mtpSession->dFileSession, ret);
    }
    SemPost(&mtpSession->mtpReceiverWait);
}

int32_t RecvMtpFrame(MtpSession *mtpSession, uint8_t *frame, size_t *length, int sockId)
{
    int32_t ret;
    DFileFrameHeader *frameHeader = NULL;
    size_t sizeHeader = sizeof(DFileFrameHeader);
    uint16_t payloadLen;

    MtpSocket *socket = mtpSession->mtpSocket[sockId];
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        socket = mtpSession->mtpAcceptSocket[sockId];
    }
    ret = (int32_t)recv(socket->sockfd, frame, mtpSession->maxFrameSize, 0);
    if (ret < 0) {
        if (errno == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "sockId: %d, mtp recv frame failed ret:%d, fd:%d, errno:%d",
            sockId, ret, socket->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    } else if (ret == 0) {
        DFILE_LOGD(TAG, "sockId: %d, mtp recv frame ret = 0, errno:%d, eagain", sockId, errno);
        return NSTACKX_EAGAIN;
    }
    if ((uint32_t)ret < sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "sockid: %d recv invalid size frame %d",
            sockId, ret);
        return NSTACKX_EINVAL;
    }
    frameHeader = (DFileFrameHeader *)(frame);
    payloadLen = ntohs(frameHeader->length);
    uint16_t inTransId = ntohs(frameHeader->transId);
    if ((frameHeader->type != NSTACKX_DFILE_FILE_HEADER_FRAME
        && frameHeader->type != NSTACKX_DFILE_FILE_HEADER_FRAME_V2)
        || payloadLen > mtpSession->maxFrameSize - sizeHeader) {
        DFILE_LOGI(TAG, "header length is %u recv length is %u payloadLen is %u type %u, sockid: %d", sizeHeader,
            ret, payloadLen, frameHeader->type, sockId);
        return NSTACKX_EAGAIN;
    }
    if (payloadLen + sizeof(DFileFrameHeader) != ret) {
        DFILE_LOGE(TAG, "recv frameHeader is inval, payloadLen:%hu, ret:%d, type: %u, sockid: %d",
            payloadLen, ret, frameHeader->type, sockId);
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->dFileSession->isMultiPathMtp && inTransId != mtpSession->dFileSession->wantTransId) {
        DFILE_LOGE(TAG, "sockid: %d recv frameHeader is inval, transId:%u, wantTransId:%u",
            sockId, inTransId, mtpSession->dFileSession->wantTransId);
        return NSTACKX_EAGAIN;
    }
    *length = (size_t)ret;
    return NSTACKX_EOK;
}

int32_t ProcessReceivedFrame(MtpSession *mtpSession)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd,
        MtpProcessDFileFrameHandle, mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post mtp process dfile frame handle failed");
        return NSTACKX_EFAILED;
    }

    struct timespec expire;
    expire.tv_sec = MTP_RECV_SEMWAIT_TIMEOUT_SEC;
    expire.tv_nsec = 0;
    int32_t ret = SemTimedWait(&mtpSession->mtpReceiverWait, expire);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    DFILE_LOGI(TAG, "mtpSession->receiverStatus: %d", mtpSession->receiverStatus);
    return NSTACKX_EOK;
}

int32_t GetRetBySocketError(int sockId, MtpSession *mtpSession)
{
    int error = 0;
    int ret;
    int fd = mtpSession->mtpSocket[sockId]->sockfd;
    if (mtpSession->acceptFlag[sockId]) {
        fd = mtpSession->mtpAcceptSocket[sockId]->sockfd;
    }
    socklen_t errlen = sizeof(error);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &errlen) == 0) {
        // error 现在包含具体的 errno 值（如 ECONNRESET）
        if (error == 0 || error == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(error);
        DFILE_LOGE(TAG, "sockId: %d, mtp recv frame failed ret:%d, fd:%d, errno:%d",
            sockId, ret, fd, error);
        return (ret == NSTACKX_EAGAIN) ? NSTACKX_ENETDOWN : ret;
    }
    return NSTACKX_ENETDOWN;
}

int32_t GetRetInSocketError(uint32_t eventFlags, int sockId, MtpSession *mtpSession)
{
    if ((eventFlags & EPOLLERR)) {
        return GetRetBySocketError(sockId, mtpSession);
    }
    return NSTACKX_PEER_CLOSE;
}

int32_t CheckHeaderFrameVaild(MtpSession *mtpSession, int sockId,
    uint8_t *frame, int32_t ret)
{
    if ((uint32_t)ret < sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "sockid: %d recv invalid size frame %d",
            sockId, ret);
        return NSTACKX_EINVAL;
    }
    DFileFrameHeader *frameHeader = (DFileFrameHeader *)(frame);
    uint16_t payloadLen = ntohs(frameHeader->length);
    uint16_t inTransId = ntohs(frameHeader->transId);
    size_t sizeHeader = sizeof(DFileFrameHeader);

    if ((frameHeader->type != NSTACKX_DFILE_FILE_HEADER_FRAME &&
        frameHeader->type != NSTACKX_DFILE_FILE_HEADER_FRAME_V2) ||
        payloadLen > mtpSession->maxFrameSize - sizeHeader) {
        DFILE_LOGD(TAG, "header length is %u recv length is %u payloadLen is %u type %u, sockid: %d", sizeHeader,
            ret, payloadLen, frameHeader->type, sockId);
        return NSTACKX_EINVAL;
    }
    if (payloadLen + sizeof(DFileFrameHeader) != ret) {
        DFILE_LOGE(TAG, "recv frameHeader is inval, payloadLen:%hu, ret:%d, type: %u, sockid: %d",
            payloadLen, ret, frameHeader->type, sockId);
        return NSTACKX_EINVAL;
    }
    if (mtpSession->dFileSession->isMultiPathMtp && inTransId != mtpSession->dFileSession->wantTransId) {
        DFILE_LOGD(TAG, "sockid: %d recv frameHeader is inval, transId:%u, wantTransId:%u",
            sockId, inTransId, mtpSession->dFileSession->wantTransId);
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t PushMtpMulticastTransferTask(MtpTransferTask *mtpTransferTask)
{
    DFILE_LOGI(TAG, "PushMtpMulticastTransferTask");
    if (mtpTransferTask->totalBytes == 0) {
        DFILE_LOGI(TAG, "MCAST totalBytes is 0, no need to call mcast");
        return NSTACKX_EOK;
    }
    // 给每个 block 分配一张独立位图
    for (int i = 0; i < MCAST_N_BLOCK; i++) {
        mtpTransferTask->packetBitmap[i] = (uint8_t *)calloc(MCAST_PACKET_BITMAP_SIZE, sizeof(uint8_t));
        (void)memset_s(mtpTransferTask->packetBitmap[i], MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
        if (mtpTransferTask->packetBitmap[i] == NULL) {
            DFILE_LOGE(TAG, "MCAST mcastSendProgress packetBitmap calloc failed");
            DestroyAllPacketBitmaps(mtpTransferTask);
            return NSTACKX_EFAILED;
        }
    }
    (void)memset_s(&g_multicastGroup.mcastSendProgress.fileId, sizeof(g_multicastGroup.mcastSendProgress.fileId),
        0, sizeof(g_multicastGroup.mcastSendProgress.fileId));
    if (PthreadMutexLock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }
    mtpTransferTask->isMcastBaseTask = 0;
    /* 组播接收线程持有引用 */
    NSTACKX_ATOM_FETCH_INC(&mtpTransferTask->refCnt);
    DFILE_LOGI(TAG, "PushMtpMulticastTransferTask: task transId=%u refCnt=%d",
               mtpTransferTask->transId, mtpTransferTask->refCnt);

    ListInsertTail(&g_multicastGroup.mcastRecvTaskQueue, &mtpTransferTask->list);
    g_multicastGroup.mcastRecvTaskQueueSize++;
    if (PthreadMutexUnlock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    SemPost(&g_multicastGroup.mcastRecvTaskQueueWait);
    return NSTACKX_EOK;
}

static int32_t PopFrontMtpMulticastTransferTaskQueue(MtpTransferTask **curMtpSendTask)
{
    if (PthreadMutexLock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }
    if (g_multicastGroup.mcastRecvTaskQueueSize > 0) {
        *curMtpSendTask = (MtpTransferTask *)ListPopFront(&g_multicastGroup.mcastRecvTaskQueue);
        g_multicastGroup.mcastRecvTaskQueueSize--;
    } else {
        *curMtpSendTask = NULL;
    }
    if (PthreadMutexUnlock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int InitMcastProgress(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task)
{
    // 组播全局变量创建和销毁 - 创建部分
    DFILE_LOGI(TAG, "MCAST init global variables: curSend=0 RtxdoneCnt=0");
    mcastGroup->mcastSendProgress.mcastNotifyFlag = MCAST_NOTIFY_TYPE_BLOCK;
    mcastGroup->mcastSendProgress.curSend = 0;  /* 新任务开始，重置累计发送字节数 */
    mcastGroup->mcastSendProgress.RtxdoneCnt = 0;  /* 重置累计发送字节数 */
    mcastGroup->mcastSendProgress.RtxdoneCntResetDone = 0;  /* 重置重置标志 */
    if (task == NULL) {
        return NSTACKX_EOK;
    }
    for (int i = 0; i < MCAST_N_BLOCK; i++) {
        if (task->packetBitmap[i] == NULL) {
            DFILE_LOGE(TAG, "MCAST failed: mcastSendProgress packetBitmap calloc failed");
            DestroyAllPacketBitmaps(task);
            return NSTACKX_EFAILED;
        }
        (void)memset_s(task->packetBitmap[i], MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
    }
    return NSTACKX_EOK;
}

static void *DFileMtpMcastRecvFileLoop(void *arg)
{
    struct DFileMultiCastGroup *mcastGroup = (struct DFileMultiCastGroup *)arg;
    MtpTransferTask *mtpTransferTask = NULL;
    NSTACKX_ATOM_SET(&mcastGroup->mcastRecvThreadRunning, 1);
    while (NSTACKX_ATOM_FETCH(&mcastGroup->mcastRecvThreadRunning) != 0) {
        /* Wait for task in queue */
        struct timespec expire = {0};
        expire.tv_sec = 5;
        int32_t ret = SemTimedWait(&g_multicastGroup.mcastRecvTaskQueueWait, expire);
        if (ret != NSTACKX_EOK) {
            /* Timeout or interrupted, continue to check close flag */
            continue;
        }

        /* Pop task from queue */
        if (PopFrontMtpMulticastTransferTaskQueue(&mtpTransferTask) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: PopFrontMtpMulticastTransferTaskQueue failed");
            continue;
        }
        if (InitMcastProgress(mcastGroup, mtpTransferTask) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: InitMcastProgress failed");
            continue;
        }
        if (mtpTransferTask == NULL) {
            DFILE_LOGI(TAG, "MCAST failed: mtpTransferTask is NULL!");
            continue;
        }
        mtpTransferTask->isMcastBaseTask = 1;
        DFILE_LOGI(TAG, "PopFrontMtpMulticastTransferTaskQueue success");

        ret = MtpMulticastRecvFileUnordered(mtpTransferTask);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: MtpMulticastRecvFileUnordered failed, ret: %d", ret);
        }

        /* 组播接收线程释放引用 */
        DFILE_LOGI(TAG, "MCAST recv thread task done, releasing task ref, bytesTransferred %llu",
            mtpTransferTask->bytesTransferred);
        DestroyMtpTransferTask(mtpTransferTask);
        mtpTransferTask = NULL;
    }
    return NULL;
}

static int32_t CreateMtpMulticastRecvThread(void)
{
    if (PthreadMutexInit(&g_multicastGroup.mcastRecvTaskQueueLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: mtp multicast transfer task queue mutex init failed");
        return NSTACKX_EFAILED;
    }
    if (SemInit(&g_multicastGroup.mcastRecvTaskQueueWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: mtp multicast transfer task queue wait init failed");
        PthreadMutexDestroy(&g_multicastGroup.mcastRecvTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    ListInitHead(&g_multicastGroup.mcastRecvTaskQueue);
    g_multicastGroup.recvThreadInited = NSTACKX_TRUE;

    /* 初始化组播组进度 */
    (void)memset_s(g_multicastGroup.mcastSendProgress.fileId, sizeof(g_multicastGroup.mcastSendProgress.fileId),
        0, sizeof(g_multicastGroup.mcastSendProgress.fileId));
    (void)memset_s(g_multicastGroup.mcastSendProgress.blockIndex, sizeof(g_multicastGroup.mcastSendProgress.blockIndex),
        0, sizeof(g_multicastGroup.mcastSendProgress.blockIndex));
    (void)memset_s(g_multicastGroup.mcastSendProgress.globalBlockIndex,
        sizeof(g_multicastGroup.mcastSendProgress.globalBlockIndex),
        0, sizeof(g_multicastGroup.mcastSendProgress.globalBlockIndex));
    (void)memset_s(g_multicastGroup.mcastSendProgress.packetBitmapLen,
        sizeof(g_multicastGroup.mcastSendProgress.packetBitmapLen),
        0, sizeof(g_multicastGroup.mcastSendProgress.packetBitmapLen));
    (void)memset_s(g_multicastGroup.mcastSendProgress.usetoMcastSent,
        sizeof(g_multicastGroup.mcastSendProgress.usetoMcastSent),
        0, sizeof(g_multicastGroup.mcastSendProgress.usetoMcastSent));

    int ret = PthreadCreate(&g_multicastGroup.mcastRecvThreadId, NULL, DFileMtpMcastRecvFileLoop, &g_multicastGroup);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST failed: CreateMtpMulticast Recv Thread failed");
        SemDestroy(&g_multicastGroup.mcastRecvTaskQueueWait);
        PthreadMutexDestroy(&g_multicastGroup.mcastRecvTaskQueueLock);
        g_multicastGroup.recvThreadInited = NSTACKX_FALSE;
        return ret;
    }
    DFILE_LOGI(TAG, "MCAST CreateMtpMulticast Recv Thread success");
    return ret;
}

static void SetMtpSocketTimeo(SocketDesc fd)
{
    struct timeval timeout;
    timeout.tv_sec = 1;    // 秒
    timeout.tv_usec = 0;  // 微秒
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1) {
        DFILE_LOGE(TAG, "SO_SNDTIMEO failed");
    }
    timeout.tv_sec = 1;    // 秒
    timeout.tv_usec = 0;  // 微秒
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
        DFILE_LOGE(TAG, "SO_RCVTIMEO failed");
    }
}

static int32_t InitMtpMcastClient(SocketDesc fd, struct sockaddr_mtp *localAddr)
{
    DFILE_LOGI(TAG, "MCAST start init multicast client fd: %u", fd);
    struct mtp_multicast val;
    val.role = MTP_MCAST_ROLE_SEND;
    val.op_type = MTP_MCAST_OPTYPE_INIT;
    val.addr.port = localAddr->port;
    val.addr.type = MTP_ADDR_TYPE_MAC;
    val.addr.sa_family = localAddr->sa_family;
    (void)memcpy_s(val.addr.mac.addr, ETH_ALEN, localAddr->mac.addr, ETH_ALEN);
    DFILE_LOGI(TAG, "MCAST local addr sa_family:%u port:%u", val.addr.sa_family, val.addr.port);

    val.mcast_addr.port = g_multicastGroup.multicastPort;
    val.mcast_addr.type = MTP_ADDR_TYPE_MAC;
    val.mcast_addr.sa_family = localAddr->sa_family;
    (void)memcpy_s(val.mcast_addr.mac.addr, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);
    DFILE_LOGI(TAG, "MCAST addr sa_family:%u port:%u", val.mcast_addr.sa_family, val.mcast_addr.port);

    int opt = MAX_SNDBUF_MCAST;
    if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &opt, sizeof(opt)) < 0) {
        DFILE_LOGE(TAG, "set sender socket send buffer size failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST set sender socket send buffer size to %d", opt);

    socklen_t optLen = sizeof(opt);
    if (getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &opt, &optLen) < 0) {
        DFILE_LOGE(TAG, "MCAST failed: get sender socket send buffer size failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST get sender socket send buffer size: %d", opt);

    if (setsockopt(fd, SOL_MTP, MTP_MULTICAST, &val, sizeof(val)) < 0) {
        DFILE_LOGE(TAG, "init multicast client failed, error: %d", GetErrno());
        return NSTACKX_EFAILED;
    }

    optLen = sizeof(val);
    if (getsockopt(fd, SOL_MTP, MTP_MULTICAST, &val, &optLen) < 0) {
        DFILE_LOGE(TAG, "MCAST failed:get client multicast id failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST init MCAST client success, mcast_id: %u", val.mcast_id);
    if (DFileSetMintpSocketNonBlocking(fd, 0) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST failed: set mtp client non block fail");
        return NSTACKX_EFAILED;
    }
    struct timeval timeout;
    timeout.tv_sec = 1;    // 秒
    timeout.tv_usec = 0;  // 微秒
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1) {
        DFILE_LOGE(TAG, "MCAST failed: SO_RCVTIMEO failed");
    }
    g_multicastGroup.multicastId = val.mcast_id;
    return NSTACKX_EOK;
}

static int32_t InitMtpMcastServer(SocketDesc fd, struct sockaddr_mtp *localAddr)
{
    DFILE_LOGI(TAG, "MCAST start init multicast server fd %u", fd);
    struct mtp_multicast val;
    val.role = MTP_MCAST_ROLE_RECV;
    val.op_type = MTP_MCAST_OPTYPE_INIT;
    val.mcast_id = g_multicastGroup.multicastId;
    val.addr.port = localAddr->port;
    val.addr.type = MTP_ADDR_TYPE_MAC;
    val.addr.sa_family = localAddr->sa_family;
    (void)memcpy_s(val.addr.mac.addr, ETH_ALEN, localAddr->mac.addr, ETH_ALEN);
    DFILE_LOGI(TAG, "MCAST local addr sa_family:%u port:%u", val.addr.sa_family, val.addr.port);

    val.mcast_addr.port = g_multicastGroup.multicastPort;
    val.mcast_addr.type = MTP_ADDR_TYPE_MAC;
    val.mcast_addr.sa_family = localAddr->sa_family;
    (void)memcpy_s(val.mcast_addr.mac.addr, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);
    DFILE_LOGI(TAG, "MCAST addr sa_family:%u port:%u", val.mcast_addr.sa_family, val.mcast_addr.port);

    DFILE_LOGI(TAG, "MCAST init mcast server fd done, mcast_id: %u", val.mcast_id);

    int opt = MAX_RCVBUF_MCAST;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &opt, sizeof(opt)) < 0) {
        DFILE_LOGE(TAG, "MCAST failed: set receiver socket recv buffer size failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST set receiver socket recv buffer size to %d", opt);

    socklen_t optLen = sizeof(opt);
    if (getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &opt, &optLen) < 0) {
        DFILE_LOGE(TAG, "MCAST failed: get receiver socket recv buffer size failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST get receiver socket recv buffer size: %d", opt);

    if (setsockopt(fd, SOL_MTP, MTP_MULTICAST, &val, sizeof(val)) < 0) {
        DFILE_LOGE(TAG, "MCAST failed: init multicast server failed, error %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST init MCAST server fd success, mcast_id: %u, fd : %u", val.mcast_id, fd);
    if (listen(fd, MCAST_WAIT_S) != 0) {
        perror("MCAST listen error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

MtpSocket *CreateMtpMulticastSocket(MtpSession *mtpSession)
{
    if (mtpSession == NULL) {
        return NULL;
    }
    MtpSocket *mtpSocket = calloc(1, sizeof(MtpSocket));
    if (mtpSocket == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: mtp socket malloc fail");
        return NULL;
    }
    mtpSocket->sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_MINTP);
    if (mtpSocket->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "MCAST failed: socket create fail, error :%d", GetErrno());
        goto L_ERR;
    }
    MtpSocketBind(mtpSocket, &mtpSession->dFileSession->socket[0]->srcAddr);

    struct sockaddr_mtp localAddr;
    socklen_t len = (socklen_t)sizeof(localAddr);
    int ret = getsockname(mtpSocket->sockfd, (struct sockaddr *)&localAddr, &len);
    if (ret != 0) {
        DFILE_LOGE(TAG, "MCAST failed: get mintp socket name! errno :%d", GetErrno());
        goto L_ERR;
    }

    size_t max_msg_size = MCAST_MAX_MSG_SIZE;
    ret = setsockopt(mtpSocket->sockfd, SOL_MTP, MTP_MAX_MSG_SIZE, &max_msg_size, sizeof(max_msg_size));
    if (ret < 0) {
        DFILE_LOGE(TAG, "MCAST failed: set socket msg size failed, error %d", GetErrno());
        goto L_ERR;
    }

    if (mtpSession->dFileSession->sessionType == DFILE_SESSION_TYPE_SERVER) {
        ret = InitMtpMcastServer(mtpSocket->sockfd, &localAddr);
    } else {
        ret = InitMtpMcastClient(mtpSocket->sockfd, &localAddr);
    }
    if (ret < 0) {
        DFILE_LOGE(TAG, "MCAST failed: init multicast socket failed");
        goto L_ERR;
    }

    return mtpSocket;
L_ERR:
    CloseMtpSocket(mtpSocket);
    return NULL;
}

static int32_t secure_random_byte(uint8_t *buf, size_t len)
{
    int fd = open("/dev/random", O_RDONLY);
    if (fd < 0) {
        DFILE_LOGE(TAG, "open random file failed, errno :%d", GetErrno());
        return NSTACKX_EFAILED;
    }
    ssize_t ret = read(fd, buf, len);
    close(fd);
    if (ret != (ssize_t)len) {
        DFILE_LOGE(TAG, "read random file wrong, ret:%d, errno :%d", (int32_t)ret, GetErrno());
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

#define RANDOWN_STR_LEN 40

static void GenerateMulticastKeyAndAddr(const DFileSession *session)
{
    uint8_t randomstr[RANDOWN_STR_LEN];
    if (secure_random_byte(randomstr, RANDOWN_STR_LEN) != NSTACKX_EOK) {
        return;
    }
    int32_t i = 0;
    uint8_t keyLen = AES_256_KEY_LENGTH;
    for (i = 0; i < keyLen; i++) {
        g_multicastGroup.multicastKey[i] = randomstr[i] & 0xFF;
    }
    g_multicastGroup.multicastKeyLen = keyLen;
    if (session->socket[0]->srcAddr.sin_family == MTP_ADDR_TYPE_IPV4) {
        g_multicastGroup.multicastMac[0] = 0x01;
        g_multicastGroup.multicastMac[1] = 0x00;
        g_multicastGroup.multicastMac[2] = 0x5E;
    } else {
        g_multicastGroup.multicastMac[0] = 0x33;
        g_multicastGroup.multicastMac[1] = 0x33;
        g_multicastGroup.multicastMac[2] = randomstr[i++] & 0xFF;
    }
    g_multicastGroup.multicastMac[3] = randomstr[i++] & 0x7F;
    g_multicastGroup.multicastMac[4] = randomstr[i++] & 0xFF;
    g_multicastGroup.multicastMac[5] = randomstr[i++] & 0xFF;
    g_multicastGroup.multicastPort = randomstr[i++] % 127 + 1;

    DFILE_LOGI(TAG, "MCAST multicast group general key and addr, port:%u", g_multicastGroup.multicastPort);
}

static void *McastSendThreadProc(void *arg);

static void DeInitMcastCryptPara()
{
    if (g_multicastGroup.cryptPara.ctx != NULL) {
        ClearCryptCtx(g_multicastGroup.cryptPara.ctx);
        g_multicastGroup.cryptPara.ctx = NULL;
    }
    (void)memset_s(&g_multicastGroup.cryptPara, sizeof(CryptPara), 0, sizeof(CryptPara));
    (void)memset_s(g_multicastGroup.multicastKey, AES_256_KEY_LENGTH, 0, AES_256_KEY_LENGTH);
    DFILE_LOGI(TAG, "MCAST deinit MCAST cryptPara and key");
}

static int32_t InitMcastCryptPara(DFileSession *session)
{
    uint32_t keyLenNew = session->cryptPara.keylen;
    CryptPara *cryptPara = &g_multicastGroup.cryptPara;
    if (cryptPara->ctx != NULL) {
        DFILE_LOGW(TAG, "MCAST crypt ctx has created");
        return NSTACKX_EOK;
    }
    if (session->cryptPara.ctx == NULL) {
        DFILE_LOGW(TAG, "MCAST session crypt ctx is not created, use CIPHER_AES_GCM");
        keyLenNew = AES_256_KEY_LENGTH;
        cryptPara->cipherType = CIPHER_AES_GCM;
    } else {
        cryptPara->cipherType = session->cryptPara.cipherType;
        if (cryptPara->cipherType == CIPHER_AES_GCM) {
            keyLenNew = AES_256_KEY_LENGTH;
        }
    }
    cryptPara->keylen = keyLenNew;
    if (memcpy_s(cryptPara->key, sizeof(cryptPara->key), g_multicastGroup.multicastKey, keyLenNew) != EOK) {
        DFILE_LOGE(TAG, "MCAST failed: memcpy key failed");
        return NSTACKX_EFAILED;
    }

    uint32_t aadLen = sizeof(cryptPara->aad);
    if (memset_s(cryptPara->aad, aadLen, GCM_AAD_CHAR, aadLen) != EOK) {
        DFILE_LOGE(TAG, "MCAST failed: memset aad failed");
        return NSTACKX_EFAILED;
    }
    cryptPara->aadLen = aadLen;
    cryptPara->ctx = CreateCryptCtx();
    if (cryptPara->ctx == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: failed to create crypt ctx");
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST success init encrypt/decrypt, type is %d", cryptPara->cipherType);
    return NSTACKX_EOK;
}

static int32_t McastSendThreadInit(void)
{
    g_multicastGroup.mcastSendProgress.RtxdoneCnt = 0;
    NSTACKX_ATOM_SET(&g_multicastGroup.mcastSendThreadRunning, 0);
    g_multicastGroup.mcastSendThreadId = INVALID_TID;
    g_multicastGroup.mcastSendProgress.curProcessIndex = 0;
    g_multicastGroup.mcastSendProgress.batchProcessIndex = 0;
    g_multicastGroup.mcastSendProgress.StartGlobalBlockIndex = 0;
    g_multicastGroup.mcastSendProgress.EndGlobalBlockIndex = 0;
    g_multicastGroup.mcastSendProgress.mcastNotifyFlag = MCAST_NOTIFY_TYPE_BLOCK;
    g_multicastGroup.mcastSendTaskQueueSize = 0;
    ListInitHead(&g_multicastGroup.mcastSendTaskQueue);

    /* 初始化组播任务队列管理 */
    ListInitHead(&g_multicastGroup.mcastActiveTaskList);
    ListInitHead(&g_multicastGroup.mcastPendingTaskList);
    g_multicastGroup.mcastActiveTaskListSize = 0;
    g_multicastGroup.mcastPendingTaskListSize = 0;
    g_multicastGroup.currentFileHash = 0;
    g_multicastGroup.hasCurrentHash = 0;

    /* 初始化组播组进度 */
    (void)memset_s(g_multicastGroup.mcastSendProgress.fileId, sizeof(g_multicastGroup.mcastSendProgress.fileId),
        0, sizeof(g_multicastGroup.mcastSendProgress.fileId));
    (void)memset_s(g_multicastGroup.mcastSendProgress.blockIndex, sizeof(g_multicastGroup.mcastSendProgress.blockIndex),
        0, sizeof(g_multicastGroup.mcastSendProgress.blockIndex));
    (void)memset_s(g_multicastGroup.mcastSendProgress.globalBlockIndex,
        sizeof(g_multicastGroup.mcastSendProgress.globalBlockIndex),
        0, sizeof(g_multicastGroup.mcastSendProgress.globalBlockIndex));
    (void)memset_s(g_multicastGroup.mcastSendProgress.packetBitmapLen,
        sizeof(g_multicastGroup.mcastSendProgress.packetBitmapLen),
        0, sizeof(g_multicastGroup.mcastSendProgress.packetBitmapLen));
    (void)memset_s(g_multicastGroup.mcastSendProgress.usetoMcastSent,
        sizeof(g_multicastGroup.mcastSendProgress.usetoMcastSent),
        0, sizeof(g_multicastGroup.mcastSendProgress.usetoMcastSent));

    if (PthreadMutexInit(&g_multicastGroup.mcastSendTaskQueueLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: send task queue mutex init failed");
        return NSTACKX_EFAILED;
    }

    if (pthread_cond_init(&g_multicastGroup.mcastSendTaskQueueCond, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: send task queue cond init failed");
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexInit(&g_multicastGroup.mcastSendProgress.mcastNotifyLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: notify mutex init failed");
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    if (pthread_cond_init(&g_multicastGroup.mcastSendProgress.mcastNotifyCond, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: notify cond init failed");
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    /* 初始化 RtxdoneCnt 等待锁和条件变量 */
    if (PthreadMutexInit(&g_multicastGroup.mcastSendProgress.rtxDoneLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: rtxDoneLock mutex init failed");
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    if (pthread_cond_init(&g_multicastGroup.mcastSendProgress.rtxDoneCond, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: rtxDoneCond cond init failed");
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    /* 初始化 BatchDone 等待锁和条件变量 */
    if (PthreadMutexInit(&g_multicastGroup.mcastSendProgress.mcastBatchLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: batchDoneLock mutex init failed");
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.rtxDoneCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    if (pthread_cond_init(&g_multicastGroup.mcastSendProgress.mcastBatchDone, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: batchDone cond init failed");
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastBatchLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.rtxDoneCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    /* 初始化 BatchDone 等待锁和条件变量 */
    if (PthreadMutexInit(&g_multicastGroup.mcastSendProgress.mcastUpdateLock, NULL) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: mcastUpdateLock mutex init failed");
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastBatchDone);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.rtxDoneCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
        PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
        return NSTACKX_EFAILED;
    }

    g_multicastGroup.sendThreadInited = NSTACKX_TRUE;
    DFILE_LOGI(TAG, "MCAST send thread init");
    return NSTACKX_EOK;
}

void DestroyAllPacketBitmaps(MtpTransferTask *mtpTransferTask)
{
    for (int i = 0; i < MCAST_N_BLOCK; i++) {
        if (mtpTransferTask->packetBitmap[i] != NULL) {
            free(mtpTransferTask->packetBitmap[i]);
            mtpTransferTask->packetBitmap[i] = NULL;
        }
    }
    DFILE_LOGI(TAG, "MCAST free PacketBitmaps");
}

static int32_t CreateMtpMulticastSendThread(void)
{
    int32_t ret = McastSendThreadInit();
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST Send Thread init failed, ret %d", ret);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST send thread init success");

    ret = PthreadCreate(&g_multicastGroup.mcastSendThreadId, NULL, McastSendThreadProc, &g_multicastGroup);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST CreateMtpMulticast Recv Thread failed, errno:%d", GetErrno());
        McastSendThreadDestroy();
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST create multicast send thread success");
    return NSTACKX_EOK;
}

static int32_t CreateMtpMulticastThread(const DFileSession *session)
{
    // 组播组创建和销毁 - 创建部分
    DFILE_LOGI(TAG, "MCAST create multicast group: sessionType=%d", session->sessionType);
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        if (CreateMtpMulticastSendThread() != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: multicast send thread create failed");
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "MCAST send thread created, threadId %lu", (unsigned long)g_multicastGroup.mcastSendThreadId);
    } else if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        if (CreateMtpMulticastRecvThread() != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: multicast recv thread create failed");
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "MCAST recv thread created, threadId %lu", (unsigned long)g_multicastGroup.mcastRecvThreadId);
    }
    return NSTACKX_EOK;
}

static uint8_t CanJoinMcastGroup(DFileSession *session)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFILE_LOGI(TAG, "MCAST server group only has one session");
        return NSTACKX_FALSE;
    }
    if (PthreadMutexLock(&g_multicastGroupSessionChainLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: sessionChain lock");
        return NSTACKX_FALSE;
    }

    /* 查询链表确认 session 是否已在组播组内 */
    List *pos = NULL;
    LIST_FOR_EACH(pos, &g_multicastGroup.sessionChain) {
        DFileSession *s = (DFileSession *)pos;
        if (s == session) {
            DFILE_LOGI(TAG, "MCAST session %u already in mcast group", session->sessionId);
            (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
            return NSTACKX_FALSE;
        }
    }
    if (g_multicastGroup.sessionNum >= MCAST_MAX_SESSION_NUM) {
        DFILE_LOGI(TAG, "mcast SessionNum: %d, exceed the limit '8'", g_multicastGroup.sessionNum);
        (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
        return NSTACKX_FALSE;
    }
    (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
    if (g_multicastGroup.groupId != session->multicastGroupId) {
        DFILE_LOGI(TAG, "MCAST group has been grabbed, groupId:%u, session->groupId:%u, sessionId:%u",
            g_multicastGroup.groupId, session->multicastGroupId, session->sessionId);
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

static void RemoveServerFromMulcastClient(DFileSession *session)
{
    if (session == NULL) {
        DFILE_LOGE(TAG, "session is NULL");
        return;
    }
    if (session->mtpSocket[0] == NULL) {
        DFILE_LOGE(TAG, "mtp socket is NULL");
        return;
    }
    if (session->mtpSocket[0]->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "mtp socket fd is invalid");
        return;
    }
    struct sockaddr_mtp *peerAddr = &session->mcastPeerAddr;
    struct mtp_multicast val;
    val.role = MTP_MCAST_ROLE_SEND;
    val.op_type = MTP_MCAST_OPTYPE_DEL;
    val.addr.port = peerAddr->port;
    val.addr.type = MTP_ADDR_TYPE_MAC;
    val.addr.sa_family = peerAddr->sa_family;
    (void)memcpy_s(val.addr.mac.addr, ETH_ALEN, peerAddr->mac.addr, ETH_ALEN);
    DFILE_LOGI(TAG, "peer addr sa_family:%u port:%u", val.addr.sa_family, val.addr.port);

    val.mcast_addr.port = g_multicastGroup.multicastPort;
    val.mcast_addr.type = MTP_ADDR_TYPE_MAC;
    val.mcast_addr.sa_family = peerAddr->sa_family;
    val.mcast_id = g_multicastGroup.multicastId;
    (void)memcpy_s(val.mcast_addr.mac.addr, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);
    DFILE_LOGI(TAG, "mcast addr sa_family:%u port:%u", val.mcast_addr.sa_family, val.mcast_addr.port);
    SocketDesc sockfd = ((MtpSocket*)g_multicastGroup.mtpMcastSocket)->sockfd;
    int ret = setsockopt(sockfd, SOL_MTP, MTP_MULTICAST, &val, sizeof(val));
    if (ret != 0) {
        DFILE_LOGE(TAG, "multicast client del member failed, errno %d, sessionId %u", GetErrno(), session->sessionId);
        return;
    }
    DFILE_LOGI(TAG, "multicast client del member ret %d, sessionId %u", ret, session->sessionId);
}

uint8_t DFileGrabAndCreateMulticastGroup(DFileSession *session, MulticastNegotiateFrame *multicastNegotiateFrame)
{
    int ret = NSTACKX_EOK;
    DFILE_LOGI(TAG, "lock g_multicastGroupCreateLock");
    if (PthreadMutexLock(&g_multicastGroupCreateLock) != 0) {
        DFILE_LOGE(TAG, "MCAST Create mutex lock failed");
        return NSTACKX_EFAILED;
    }
    if (g_multicastGroup.grabFlag == 0) {
        g_multicastGroup.grabFlag = 1;
        DFILE_LOGI(TAG, "MCAST group grab flag success, sessionId:%u, sessionType:%hu, groupId:%u",
            session->sessionId, session->sessionType, session->multicastGroupId);
        NSTACKX_ATOM_SET(&g_multicastGroup.mcastSendProgress.McastingTaskNum, 0);  /* 重置重置标志 */
    } else if (CanJoinMcastGroup(session)) {
        ret = AddServerToMulcastClient(session);
        DFILE_LOGI(TAG, "MCAST group already create, sessionId:%u, sessionType:%hu, groupId:%u, session cnt:%d",
            session->sessionId, session->sessionType, session->multicastGroupId, g_multicastGroup.sessionNum);
        DFILE_LOGI(TAG, "unlock g_multicastGroupCreateLock");
        (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
        return (uint8_t)ret;
    } else {
        DFILE_LOGE(TAG, "MCAST failed on grab flag, sessionId:%u, sessionType:%hu, groupId:%u",
            session->sessionId, session->sessionType, session->multicastGroupId);
        DFILE_LOGI(TAG, "unlock g_multicastGroupCreateLock");
        (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
        return NSTACKX_EFAILED;
    }

    g_multicastGroup.groupId = session->multicastGroupId;
    if (multicastNegotiateFrame == NULL) {
        GenerateMulticastKeyAndAddr(session);
    } else {
        g_multicastGroup.multicastKeyLen = multicastNegotiateFrame->multicastKeyLen;
        g_multicastGroup.multicastPort = multicastNegotiateFrame->multicastPort;
        g_multicastGroup.multicastId = multicastNegotiateFrame->multicastId;
        DFILE_LOGI(TAG, "MCAST mcast_id = %u", g_multicastGroup.multicastId);
        (void)memcpy_s(g_multicastGroup.multicastKey, AES_256_KEY_LENGTH,
            multicastNegotiateFrame->multicastKey, multicastNegotiateFrame->multicastKeyLen);
        (void)memcpy_s(g_multicastGroup.multicastMac, ETH_ALEN, multicastNegotiateFrame->multicastMac, ETH_ALEN);
    }
    if (InitMcastCryptPara(session) != NSTACKX_EOK) {
        goto L_ERR_MULTICAST_GROUP_CREATE;
    }
    ListInitHead(&g_multicastGroup.sessionChain);
    g_multicastGroup.mtpMcastSocket = (void*)CreateMtpMulticastSocket(session->mtpSession);
    if (g_multicastGroup.mtpMcastSocket == NULL) {
        DFILE_LOGE(TAG, "MCAST failed, multicast session create failed");
        goto L_ERR_MULTICAST_GROUP_CREATE;
    }
    DFILE_LOGI(TAG, "MCAST multicast socket create success, multicastId:%u", g_multicastGroup.multicastId);
    if (AddServerToMulcastClient(session) != NSTACKX_EOK) {
        goto L_ERR_MULTICAST_GROUP_CREATE;
    }
    if (CreateMtpMulticastThread(session) != NSTACKX_EOK) {
        goto L_ERR_MULTICAST_SESSION_JOIN;
    }
    DFILE_LOGI(TAG, "unlock g_multicastGroupCreateLock");
    (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
    return NSTACKX_EOK;
L_ERR_MULTICAST_SESSION_JOIN:
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        (void)PthreadMutexLock(&g_multicastGroupSessionChainLock);
        g_multicastGroup.sessionNum--;
        ListRemoveNode(&session->list);
        session->isJoinMultiGroup = 0;
        (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
        RemoveServerFromMulcastClient(session);
    }
L_ERR_MULTICAST_GROUP_CREATE:
    g_multicastGroup.grabFlag = 0;
    DeInitMcastCryptPara();
    CloseMtpSocket((MtpSocket*)g_multicastGroup.mtpMcastSocket);
    g_multicastGroup.mtpMcastSocket = NULL;
    (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
    DFILE_LOGI(TAG, "unlock g_multicastGroupCreateLock");
    return NSTACKX_EFAILED;
}

void CopyKeyAndAddrFromMulticastGruop(MulticastNegotiateFrame *multicastNegotiateFrame)
{
    multicastNegotiateFrame->multicastId = g_multicastGroup.multicastId;
    multicastNegotiateFrame->multicastPort = g_multicastGroup.multicastPort;
    multicastNegotiateFrame->multicastKeyLen = g_multicastGroup.multicastKeyLen;
    (void)memcpy_s(multicastNegotiateFrame->multicastKey, AES_256_KEY_LENGTH,
        g_multicastGroup.multicastKey, g_multicastGroup.multicastKeyLen);
    (void)memcpy_s(multicastNegotiateFrame->multicastMac, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);

    DFILE_LOGI(TAG, "send multicastSettingFrame before, port:%u, mcast_id:%u",
        multicastNegotiateFrame->multicastPort, multicastNegotiateFrame->multicastId);
}

int AddSessionToMulcastGroup(DFileSession *session)
{
    if (PthreadMutexLock(&g_multicastGroupSessionChainLock) != 0) {
        DFILE_LOGE(TAG, "MCAST sessionChainLock failed");
        return NSTACKX_EFAILED;
    }
    /* 检查 session 是否已在组播组内，防止重复加入 */
    List *pos = NULL;
    LIST_FOR_EACH(pos, &g_multicastGroup.sessionChain) {
        DFileSession *s = (DFileSession *)pos;
        if (s == session) {
            DFILE_LOGI(TAG, "MCAST session %u already in MCAST group, skip add", session->sessionId);
            PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
            return NSTACKX_EFAILED;
        }
    }
    g_multicastGroup.sessionNum++;
    ListInsertTail(&g_multicastGroup.sessionChain, &session->list);
    // 加入组播组、退出组播组 - 加入部分
    session->isJoinMultiGroup = 1;
    DFILE_LOGI(TAG, "MCAST add session to multicastgroup, sessionId:%u, sessionType:%hu, groupId:%u, session cnt:%d",
        session->sessionId, session->sessionType, session->multicastGroupId, g_multicastGroup.sessionNum);
    /* 确认session加入组播组后，将mtpsession单播fd设置发送接收超时，防止后续一直阻塞无法退出 */
    SetMtpSocketTimeo(session->mtpSession->mtpSocket[0]->sockfd);
    (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
    return NSTACKX_EOK;
}

static int McastSendFileTransferNotifyDone(MtpTransferTask *mtpTransferTask, McastNotifyType mcastNotifyType,
    uint16_t sockId, uint32_t StartGlobalBlockIndex, uint32_t EndGlobalBlockIndex)
{
    if (mtpTransferTask->mtpSession->mtpSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd;
    uint32_t sendLen = sizeof(FileTransferNotifyDoneFrame);
    FileTransferNotifyDoneFrame *transferNotifyDoneFrame = (FileTransferNotifyDoneFrame *)calloc(1, sendLen);
    if (transferNotifyDoneFrame == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: calloc FileTransferNotifyDoneFrame");
        return NSTACKX_EFAILED;
    }
    transferNotifyDoneFrame->header.type = NSTACKX_DFILE_ALL_FILE_TRANSFER_DONE_NOTIFY;
    transferNotifyDoneFrame->header.transId = htons(mtpTransferTask->transId);
    transferNotifyDoneFrame->header.length = htons(sendLen - sizeof(DFileFrameHeader));
    transferNotifyDoneFrame->notifyType = htons(mcastNotifyType);
    transferNotifyDoneFrame->StartGlobalBlockIndex = htonl(StartGlobalBlockIndex);
    transferNotifyDoneFrame->EndGlobalBlockIndex = htonl(EndGlobalBlockIndex);
    transferNotifyDoneFrame->payloadLen = htonl(sizeof(mtpTransferTask->packetBitmapLen));
    DFILE_LOGI(TAG,
        "MCAST transferNotifyDoneFrame sid %u payloadLen %u, StartGlobalBlockIndex %u EndGlobalBlockIndex %u",
        mtpTransferTask->mtpSession->dFileSession->sessionId,
        sizeof(mtpTransferTask->packetBitmapLen),
        StartGlobalBlockIndex, EndGlobalBlockIndex);

    int ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)transferNotifyDoneFrame, sendLen, sendLen);
    if (ret != NSTACKX_EOK) {
        free(transferNotifyDoneFrame);
        DFILE_LOGE(TAG, "MCAST failed: send transfer notifydone: %u, ret: %d, errno: %d", sockId, ret, errno);
        return ret;
    }

    DFILE_LOGI(TAG, "MCAST transfernotifydone start %d end %d", StartGlobalBlockIndex, EndGlobalBlockIndex);
    ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, (uint8_t *)mtpTransferTask->packetBitmapLen,
        sizeof(mtpTransferTask->packetBitmapLen), sizeof(mtpTransferTask->packetBitmapLen));
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "transfer notify done send bitmpalen failed %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    free(transferNotifyDoneFrame);
    return ret;
}

static int CheckSessionAndSendNotifyDone(MtpTransferTask *mtpTransferTask,
    McastNotifyType mcastNotifyType, uint16_t sockId, uint32_t StartGlobalBlockIndex, uint32_t EndGlobalBlockIndex)
{
    for (int i = StartGlobalBlockIndex; i <= EndGlobalBlockIndex; i++) {
        uint16_t tmp = (uint16_t)(i % MCAST_N_BLOCK);
        DFILE_LOGD(TAG,
            "MCAST sid %u transfernotifydone CheckSessionAndSendNotifyDone global %d bitmaplen %d",
            mtpTransferTask->mtpSession->dFileSession->sessionId, i, mtpTransferTask->packetBitmapLen[tmp]);
    }
    DFileSession *session = mtpTransferTask->mtpSession->dFileSession;
    struct sockaddr_mtp *peerAddr = &session->mcastPeerAddr;
    struct mtp_multicast val;
    DFILE_LOGI(TAG, "MCAST CheckSessionAndSendNotifyDone !!!!! sockfd %lu", session->mtpSocket[0]->sockfd);

    val.op_type = MTP_MCAST_OPTYPE_QUERY;
    val.role = MTP_MCAST_ROLE_SEND;
    val.addr.port = peerAddr->port;
    val.addr.type = MTP_ADDR_TYPE_MAC;
    val.addr.sa_family = peerAddr->sa_family;
    (void)memcpy_s(val.addr.mac.addr, ETH_ALEN, peerAddr->mac.addr, ETH_ALEN);

    val.mcast_addr.port = g_multicastGroup.multicastPort;
    val.mcast_addr.type = MTP_ADDR_TYPE_MAC;
    val.mcast_addr.sa_family = peerAddr->sa_family;
    val.mcast_id = g_multicastGroup.multicastId;
    (void)memcpy_s(val.mcast_addr.mac.addr, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);
    DFILE_LOGI(TAG, "quary peer addr sa_family:%u port:%u", val.addr.sa_family, val.addr.port);

    int ret = setsockopt(((MtpSocket*)g_multicastGroup.mtpMcastSocket)->sockfd,
        SOL_MTP, MTP_MULTICAST, &val, sizeof(val));
    if (ret != 0) {
        DFILE_LOGE(TAG, "set sockopt failed, errno %d", GetErrno());
        return ret;
    }

    return McastSendFileTransferNotifyDone(mtpTransferTask, mcastNotifyType, sockId,
        StartGlobalBlockIndex, EndGlobalBlockIndex);
}

int AddServerToMulcastClient(DFileSession *session)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        return NSTACKX_EOK;
    }
    if (session->mtpSocket[0]->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "mtp socket fd is invalid");
        return NSTACKX_EFAILED;
    }
    struct sockaddr_mtp peerAddr;
    socklen_t len = (socklen_t)sizeof(peerAddr);
    if (getpeername(session->mtpSocket[0]->sockfd, (struct sockaddr *)&peerAddr, &len) != 0) {
        DFILE_LOGE(TAG, "get peer name failed, fd:%u, errno:%d", session->mtpSocket[0]->sockfd, GetErrno());
        return NSTACKX_EFAILED;
    }
    (void)memcpy_s(&session->mcastPeerAddr, sizeof(peerAddr), &peerAddr, sizeof(peerAddr));

    struct mtp_multicast val;
    val.role = MTP_MCAST_ROLE_SEND;
    val.op_type = MTP_MCAST_OPTYPE_ADD;
    val.addr.port = peerAddr.port;
    val.addr.type = MTP_ADDR_TYPE_MAC;
    val.addr.sa_family = peerAddr.sa_family;
    (void)memcpy_s(val.addr.mac.addr, ETH_ALEN, peerAddr.mac.addr, ETH_ALEN);
    DFILE_LOGI(TAG, "peer addr sa_family:%u port:%u", val.addr.sa_family, val.addr.port);

    val.mcast_addr.port = g_multicastGroup.multicastPort;
    val.mcast_addr.type = MTP_ADDR_TYPE_MAC;
    val.mcast_addr.sa_family = peerAddr.sa_family;
    val.mcast_id = g_multicastGroup.multicastId;
    (void)memcpy_s(val.mcast_addr.mac.addr, ETH_ALEN, g_multicastGroup.multicastMac, ETH_ALEN);
    DFILE_LOGI(TAG, "MCAST addr sa_family:%u port:%u", val.mcast_addr.sa_family, val.mcast_addr.port);
    SocketDesc sockfd = ((MtpSocket*)g_multicastGroup.mtpMcastSocket)->sockfd;
    int ret = setsockopt(sockfd, SOL_MTP, MTP_MULTICAST, &val, sizeof(val));
    if (ret != 0) {
        DFILE_LOGE(TAG, "multicast client add member failed, errno %d, sessionId %u", GetErrno(), session->sessionId);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "multicast client add member ret %d, sessionId %u", ret, session->sessionId);
    return AddSessionToMulcastGroup(session);
}

static int32_t MtpSocketSendInMcast(const MtpSession *mtpSession, const uint8_t *buf, int length, size_t msgSize)
{
    int offset = 0;
    int ret;
    int cnt = 0;
    (void)mtpSession;
    SocketDesc sockfd = ((MtpSocket*)g_multicastGroup.mtpMcastSocket)->sockfd;
    do {
        ret = (int)send(sockfd, buf + offset, GetMinFrameSize((uint64_t)(length - offset), (uint64_t)msgSize), 0);
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN && cnt < MCAST_MAX_RETRY_TIME) {
                cnt++;
                continue;
            }
            DFILE_LOGE(TAG, "MCAST failed to send: ret %d errno %d cnt %d", ret, errno, cnt);
            return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
        }
        offset += ret;
    } while (!MtpSessionCheckCloseFlag(mtpSession) && offset < length);
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MCAST failed: MtpSessionCheckCloseFlag");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static uint64_t GetTimeUs(void)
{
    struct timespec ts = {0};
    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000;
}

static void MtpBuildMcastFileDataFrameHeaderMcast(MtpTransferTask *mtpTransferTask, uint16_t fileId,
    uint64_t dataLen, uint32_t blockIndex, uint16_t packetindex, McastFileDataFrame *mcastFileDataFrame)
{
    mcastFileDataFrame->header.type = NSTACKX_DFILE_FILE_LARGE_DATA_FRAME;
    mcastFileDataFrame->header.transId = htons(mtpTransferTask->dFileTrans->transId);
    mcastFileDataFrame->header.length = htons(sizeof(McastFileDataFrame) - sizeof(DFileFrameHeader));
    mcastFileDataFrame->fileId = htons(fileId);
    mcastFileDataFrame->packetIndex = htons(packetindex);
    mcastFileDataFrame->fileBlockSequence = htonl(blockIndex);
    mcastFileDataFrame->globalBlockIndex = htobe64(g_multicastGroup.mcastSendProgress.curProcessIndex);
    mcastFileDataFrame->payloadLen = htons((uint16_t)dataLen);
}

static int32_t GetEncryptedDataFrameMcast(uint8_t *sendBuff, uint8_t *encodeBuff,
    McastFileDataFrame *mcastFileDataFrame, int readRet)
{
    uint16_t frameOffset, targetLenth, crcLen = 0;
    uint32_t payLoadLen;
    uint16_t headerEncLen = 0;

    targetLenth = (uint16_t)readRet;
    targetLenth += headerEncLen;
    payLoadLen = targetLenth + GCM_ADDED_LEN + crcLen;

    frameOffset = offsetof(McastFileDataFrame, blockPayload);
    mcastFileDataFrame->header.length = htons((uint16_t)(frameOffset + payLoadLen - sizeof(DFileFrameHeader)));

    CryptPara *cryptPara = &g_multicastGroup.cryptPara;
    if (AesGcmEncrypt(encodeBuff, targetLenth, cryptPara, sendBuff + frameOffset, payLoadLen - crcLen) == 0) {
        DFILE_LOGE(TAG, "MCAST failed: data encrypt failed");
        mcastFileDataFrame = NULL;
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpSendFileNonZeroCopyInMcastEncrypt(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
    PeerInfo *peerInfo = MtpSearchPeerInfoNode(mtpFileCtx->dFileTrans->session);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: can't find peerInfo");
        return NSTACKX_EFAILED;
    }
    DFileSession *session =  mtpFileCtx->dFileTrans->session;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint64_t maxFrameSize = FILE_BLOCK_SIZE;
    uint8_t *mcast_buf = (uint8_t *)calloc(FILE_BLOCK_SIZE, sizeof(uint8_t));
    if (mcast_buf == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: calloc MtpSendFileNonZeroCopyInMcastEncrypt buffer failed");
        return NSTACKX_EFAILED;
    }
    uint8_t *plaintBuff = mcast_buf;
    uint8_t *sendBuff = session->sendBuff;
    size_t frameLen = 0;

    uint64_t fileSendSize = mtpFileCtx->fileListEntry.fileSize - mtpFileCtx->totalSend;
    if (fileSendSize <= 0) {
        DFILE_LOGE(TAG, "MCAST failed: fileId %u already sent, file size:%llu, sent size:%llu",
            mtpFileCtx->fileListEntry.fileId, mtpFileCtx->fileListEntry.fileSize);
        free(mcast_buf);
        return NSTACKX_EOK;
    }
    uint64_t fileBlockSendSize = FILE_BLOCK_SIZE;
    uint64_t totalSend =  mtpFileCtx->totalSend;
    uint64_t readSize = 0;
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    DFILE_LOGI(TAG, "MCAST version %hu fileId %d sessionId %d encrypt %d totalSend %llu fileSendSize %llu",
        MCAST_VERSION, mtpFileCtx->fileListEntry.fileId, mtpFileCtx->dFileTrans->session->sessionId,
        CapsEncryptCtrlMsg(session), totalSend, fileSendSize);

    int32_t ret = NSTACKX_EFAILED;
    bool hasSetProcess = false;
    uint32_t blockIndex = 0;
    uint64_t blockSendOffset = 0; /* 当前块内已发送的字节数 */
    McastFileDataFrame *mcastFileDataFrame = (McastFileDataFrame *)sendBuff;
    uint64_t cpu_time_used_all = 0;

    uint32_t packetIndex = 0;
    bool isFinalFile = mtpFileCtx->fileListEntry.fileId == mtpTransferTask->fileNum;
    uint8_t McastingTaskNum = 0;
    uint32_t curSessionId = mtpTransferTask->mtpSession->dFileSession->sessionId;
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    int readRet = 0;
    do {
        if (!McastShouldUseMulticast(&g_multicastGroup)) {
            DFILE_LOGI(TAG, "MCAST exit for session <= 1, sid %u", curSessionId);
            free(mcast_buf);
            ret = NSTACKX_EFAILED;
            goto mcast_exit;
        }
        if (mtpTransferTask->periodRunning == NSTACKX_FALSE) {
            ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodStartTime);
            mtpTransferTask->periodRunning = NSTACKX_TRUE;
        }
        while (blockIndex < mtpFileCtx->totalBlock && IsMtpFileBlockMarked(mtpFileCtx, blockIndex)) {
            DFILE_LOGI(TAG, "MCAST skip to send marked block, fileid %d block %d", mtpFileCtx->mtpFileId, blockIndex);
            blockIndex++;
        }

        maxFrameSize = GetMinFrameSize(fileSendSize, maxFrameSize);
        readSize = GetMinFrameSize(maxFrameSize, fileBlockSendSize);
        readRet = (int)pread64(mtpFileCtx->fd, plaintBuff, readSize,
            (off64_t)blockIndex * FILE_BLOCK_SIZE + (off64_t)blockSendOffset);
        DFILE_LOGI(TAG,
            "MCAST read fileInfo fd %d, readret %d fileSendSize %llu maxFrameSize %llu"
            "fileBlockSendSize %llu blockIndex %u blockSendOffset %llu, errno %d",
            mtpFileCtx->fd, readRet, fileSendSize, maxFrameSize,
            fileBlockSendSize, blockIndex, blockSendOffset, errno);
        if (readRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "MCAST failed: readret %d, fd:%d, errno %d", ret, mtpFileCtx->fd, errno);
            free(mcast_buf);
            goto mcast_exit;
        } else if (readRet == 0) {
            DFILE_LOGE(TAG, "MCAST failed: readret == 0");
            break;
        }
        mcastSendProgress->usetoMcastSent[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] =
        mcastSendProgress->curProcessIndex;
        mcastSendProgress->blockIndex[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] = blockIndex;
        mcastSendProgress->fileId[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] =
            mtpFileCtx->fileListEntry.fileId;

        /* 在4MB数据内部循环发送，每次发送MSG_SIZE_MCAST长度 */
        uint64_t blockOffset = 0;
        McastNotifyType mcastNotifyFlag = MCAST_NOTIFY_TYPE_MAX;
        struct timespec loopStartTs;
        ClockGetTime(CLOCK_MONOTONIC, &loopStartTs);

        while (blockOffset < (uint64_t)readRet) {
            uint64_t sendSize = GetMinFrameSize(MSG_SIZE_MCAST, (uint64_t)readRet - blockOffset);
            uint8_t *blockData = plaintBuff + blockOffset;
            MtpBuildMcastFileDataFrameHeaderMcast(mtpTransferTask, mtpFileCtx->fileListEntry.fileId,
                sendSize, blockIndex, (uint16_t)packetIndex, mcastFileDataFrame);
            frameLen = sizeof(McastFileDataFrame) + sendSize;

            uint64_t start, end;
            start = GetTimeUs();
            if (GetEncryptedDataFrameMcast(sendBuff, blockData, mcastFileDataFrame, (int)sendSize) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: get encrypt frame failed");
                free(mcast_buf);
                ret = NSTACKX_EFAILED;
                goto mcast_exit;
            }
            end = GetTimeUs();
            if (end > start) {
                cpu_time_used_all += (end - start);
            }
            if (packetIndex == 0) {
                ret = NSTACKX_EOK;
            } else {
                ret = MtpSocketSendInMcast(mtpSession,
                    sendBuff, (int)(frameLen + GCM_ADDED_LEN), frameLen + GCM_ADDED_LEN);
            }
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: send a block failed %d %d", blockIndex, ret);
                free(mcast_buf);
                goto mcast_exit;
            }

            packetIndex++;

            blockOffset += sendSize;
        }
        // 组播线程速率打印
        g_multicastGroup.mcastBytesTransferred += blockOffset;
        struct timespec loopEndTs;
        ClockGetTime(CLOCK_MONOTONIC, &loopEndTs);
        g_multicastGroup.mcastDurationTime += GetTimeDiffMs(&loopEndTs, &loopStartTs);
        if (g_multicastGroup.mcastDurationTime - g_multicastGroup.mcastDurationTimeLastRecord >= MCAST_PRINT_INTERVAl) {
            uint64_t dataPeriod = g_multicastGroup.mcastBytesTransferred -
                g_multicastGroup.mcastBytesTransferredLastRecord;
            uint64_t timePeriod = g_multicastGroup.mcastDurationTime - g_multicastGroup.mcastDurationTimeLastRecord;
            double rateMcast = 1.0 * dataPeriod / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND / timePeriod;
            g_multicastGroup.mcastBytesTransferredLastRecord = g_multicastGroup.mcastBytesTransferred;
            g_multicastGroup.mcastDurationTimeLastRecord = g_multicastGroup.mcastDurationTime;
            DFILE_LOGI(TAG, "MCAST mcastThread send rate: fileId %d mcastbytes %llu bytes %llu durationTime %llu "
                "periodtime %llu ms rate %.2f MB/s",
                mtpFileCtx->fileListEntry.fileId, g_multicastGroup.mcastBytesTransferred, dataPeriod,
                g_multicastGroup.mcastDurationTime, timePeriod, rateMcast);
        }

        blockSendOffset += (uint64_t)readRet;
        totalSend += (uint64_t)readRet;
        fileBlockSendSize -= (uint64_t)readRet;
        /* 检查是否完成一个 4MB 块的发送 */
        if (blockSendOffset >= FILE_BLOCK_SIZE || totalSend >= mtpFileCtx->fileListEntry.fileSize ||
            ((int32_t)mcastSendProgress->curProcessIndex - mtpTransferTask->StartGlobalBlockIndex + 1) >=
            MCAST_HALF_N_BLOCK) {
            blockIndex++;
            packetIndex = 0;
            mcastSendProgress->curSend += blockSendOffset;
            size_t minBlock = blockSendOffset < FILE_BLOCK_SIZE ? blockSendOffset : FILE_BLOCK_SIZE;
            size_t totalPacket = (minBlock + MSG_SIZE_MCAST - 1) / MSG_SIZE_MCAST;
            mcastSendProgress->packetBitmapLen[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] =
                (uint32_t)totalPacket;
            mcastSendProgress->EndGlobalBlockIndex = mcastSendProgress->curProcessIndex;

            blockSendOffset %= FILE_BLOCK_SIZE;
            uint8_t isBaseDone =
                (mcastSendProgress->curSend + mcastSendProgress->initialSend) >= mtpTransferTask->totalBytes;
            uint8_t isNblock =
                ((int32_t)mcastSendProgress->curProcessIndex - mtpTransferTask->StartGlobalBlockIndex + 1) >=
                MCAST_HALF_N_BLOCK;
            if (isBaseDone) {
                mcastNotifyFlag = MCAST_NOTIFY_TYPE_ALLDONE;
            } else if (isNblock) {
                mcastNotifyFlag = MCAST_NOTIFY_TYPE_NBLOCK;
                mcastSendProgress->batchProcessIndex = mcastSendProgress->curProcessIndex + 1;
            } else {
                mcastNotifyFlag = MCAST_NOTIFY_TYPE_BLOCK;
            }

            // 组播数据发送,每4MB发送完打印blockIndex,fileId
            DFILE_LOGI(TAG,
                "MCAST progress info: sid %u MTP mcast block %u sent, fileId %u totalSend=%llu cur %u init %u sent %u "
                "totalBytes %u totalPacket %d curProcessIndex %d mcastNotifyFlag %u",
                mtpTransferTask->mtpSession->dFileSession->sessionId, blockIndex - 1,
                mtpFileCtx->fileListEntry.fileId, (uint64_t)totalSend, mcastSendProgress->curSend,
                mcastSendProgress->initialSend, mcastSendProgress->curSend + mcastSendProgress->initialSend,
                mtpTransferTask->totalBytes, totalPacket, mcastSendProgress->curProcessIndex, mcastNotifyFlag);

            if (mcastNotifyFlag == MCAST_NOTIFY_TYPE_NBLOCK) {
                /* 只有第一个到达的 session 才重置计数器 */
                pthread_mutex_lock(&mcastSendProgress->rtxDoneLock);
                McastingTaskNum = (uint8_t)NSTACKX_ATOM_FETCH(&mcastSendProgress->McastingTaskNum);
                DFILE_LOGI(TAG, "MCAST reset cnt: session %u sessionNum %d McastingTaskNum %u mcastNotifyFlag %u",
                    mtpTransferTask->mtpSession->dFileSession->sessionId, g_multicastGroup.sessionNum,
                    NSTACKX_ATOM_FETCH(&mcastSendProgress->McastingTaskNum),
                    mcastNotifyFlag);
                pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
            }
            pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
            g_multicastGroup.mcastSendProgress.mcastNotifyFlag = mcastNotifyFlag;
            g_multicastGroup.mcastSendProgress.curProcessIndex++;
            pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
            pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);

            if (mcastNotifyFlag == MCAST_NOTIFY_TYPE_NBLOCK) {
                /* 正确的wait模式：条件检查必须在锁内进行 */
                pthread_mutex_lock(&mcastSendProgress->rtxDoneLock);
                // 基准任务等待单播兜底完成
                DFILE_LOGI(TAG, "MCAST wating UNI...: sid %u MTP mcast block %u sent, totalSend=%llu RtxdoneCnt %u "
                    "queueSize %u sessionNum %u McastingTaskNum %u",
                    mtpTransferTask->mtpSession->dFileSession->sessionId, blockIndex, (uint64_t)totalSend,
                    mcastSendProgress->RtxdoneCnt, g_multicastGroup.mcastSendTaskQueueSize,
                    g_multicastGroup.sessionNum, McastingTaskNum);
                while (mcastSendProgress->RtxdoneCnt < McastingTaskNum) {
                    /* 检查 session 是否已关闭 */
                    if (MtpSessionCheckCloseFlag(mtpSession)) {
                        DFILE_LOGE(TAG, "MCAST failed: sid %u session closed during mcast wait for RTXDONE2, break",
                            mtpTransferTask->mtpSession->dFileSession->sessionId);
                        mcastSendProgress->tmpMcastingTaskNum = McastingTaskNum;
                        pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
                        goto mcast_send_done;
                    }
                    DFILE_LOGI(TAG,
                        "MCAST wait UNI updated: sid %u MTP mcast block %u sent, totalSend=%llu RtxdoneCnt %u "
                        "queueSize %u sessionNum %u McastingTaskNum %u",
                        curSessionId, blockIndex, (uint64_t)totalSend, mcastSendProgress->RtxdoneCnt,
                        g_multicastGroup.mcastSendTaskQueueSize, g_multicastGroup.sessionNum, McastingTaskNum);
                    pthread_cond_wait(&mcastSendProgress->rtxDoneCond, &mcastSendProgress->rtxDoneLock);
                }
                mcastSendProgress->RtxdoneCnt = 0;
                pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
                /* 新一轮开始：累加 initialSend，重置 curSend */
                mcastSendProgress->initialSend += mcastSendProgress->curSend;
                mcastSendProgress->curSend = 0;
                mcastSendProgress->StartGlobalBlockIndex = mcastSendProgress->curProcessIndex;
                DFILE_LOGI(TAG, "MCAST round done, initialSend %llu curSend reset to 0",
                    mcastSendProgress->initialSend);
            }

            fileBlockSendSize = FILE_BLOCK_SIZE;
            if (IsMtpFileAllMarked(mtpFileCtx)) {
                DFILE_LOGI(TAG, "MCAST file all done: isFinalFile %d fileId %d fileNum %d cpu_time_used_all %llu",
                    isFinalFile, mtpFileCtx->fileListEntry.fileId, mtpTransferTask->fileNum, cpu_time_used_all);
                break;
            }
        }
        fileSendSize -= (uint64_t)readRet;
        if (!hasSetProcess && totalSend > 0) {
            FileListSetFileSendProcessing(mtpFileCtx->dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
            hasSetProcess = true;
        }
        mtpTransferTask->intervalSendCount++;
    } while (!MtpSessionCheckCloseFlag(mtpSession) && totalSend < mtpFileCtx->fileListEntry.fileSize);

mcast_send_done:
    DFILE_LOGI(TAG, "MCAST enter mcast_send_done: fileId %d isFinalFile %d fileNum %d cpu_time_used_all %llu",
        mtpFileCtx->fileListEntry.fileId, isFinalFile, mtpTransferTask->fileNum, cpu_time_used_all);

    free(mcast_buf);
    if (totalSend != mtpFileCtx->fileListEntry.fileSize) {
        DFILE_LOGE(TAG, "MCAST failed to total send, file size:%llu, sent size:%llu, last block index %d",
            mtpFileCtx->fileListEntry.fileSize, (uint64_t)totalSend, blockIndex);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST Encrypt send success, file size:%llu, sent size:%llu, last block index %d",
        mtpFileCtx->fileListEntry.fileSize, (uint64_t)totalSend, blockIndex);
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);

    return NSTACKX_EOK;
mcast_exit:
    if (mcastSendProgress->usetoMcastSent[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] !=
        mcastSendProgress->curProcessIndex) {
        return ret;
    }
    DFILE_LOGI(TAG, "MCAST exit sid %u notify processIndex %u",
        mtpTransferTask->mtpSession->dFileSession->sessionId, mcastSendProgress->curProcessIndex);
    pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
    mcastSendProgress->blockIndex[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] = blockIndex;
    mcastSendProgress->fileId[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] =
        mtpFileCtx->fileListEntry.fileId;
    if (readRet < 0) {
        readRet = 0;
    }
    size_t minBlock = (uint32_t)readRet < FILE_BLOCK_SIZE ? readRet : FILE_BLOCK_SIZE;
    size_t totalPacket = (minBlock + MSG_SIZE_MCAST - 1) / MSG_SIZE_MCAST;
    mcastSendProgress->packetBitmapLen[mcastSendProgress->curProcessIndex % MCAST_N_BLOCK] =
        (uint32_t)totalPacket;
    g_multicastGroup.mcastSendProgress.curProcessIndex++;
    pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
    pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
    return ret;
}

static int32_t MtpSendFileListAsMcastCluster(MtpTransferTask *mtpTransferTask)
{
    uint32_t curSessionId = mtpTransferTask->mtpSession->dFileSession->sessionId;
    DFILE_LOGI(TAG, "MCAST mtp send before info: session %hu start %lu total %lu", curSessionId,
        mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
    uint32_t fileNum = mtpTransferTask->fileNum;
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    int32_t ret;
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = &mtpTransferTask->mtpFileCtxArray[i];
        if (IsMtpFileAllMarked(curMtpFileCtx)) {
            continue;
        }

        // differ from MtpSendFileList start herer
        if (curMtpFileCtx->fileListEntry.fileSize == 0) {
            ret = NSTACKX_EOK;
        } else {
            ret = MtpSendFileNonZeroCopyInMcastEncrypt(mtpTransferTask, curMtpFileCtx);
        }

        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "MCAST failed: mtp send file inner failed");
            return ret;
        }
    }

    DFILE_LOGI(TAG, "MCAST mtp send after info: session %hu transId %hu success %lu", curSessionId,
        mtpTransferTask->dFileTrans->transId, mtpTransferTask->bytesTransferred);
    return NSTACKX_EOK;
}

static int32_t MtpSendRtxFileLargeDataFrame(MtpTransferTask *mtpTransferTask,
    uint32_t packetindex, uint32_t bitmapindex, uint16_t sockId)
{
    if (mtpTransferTask->mtpSession->mtpSocket[sockId] == NULL ||
        mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd < 0) {
        return NSTACKX_EFAILED;
    }
    uint16_t tmpGlobalBlockIndex = bitmapindex % MCAST_N_BLOCK;
    uint32_t fileBlockIndex = (uint32_t)mtpTransferTask->blockIndex[tmpGlobalBlockIndex];
    uint32_t fileId = mtpTransferTask->fileId[tmpGlobalBlockIndex];
    MtpFileCtx *mtpFileCtx = &mtpTransferTask->mtpFileCtxArray[fileId - 1];
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[sockId]->sockfd;
    uint64_t offsetLen = (uint64_t)fileBlockIndex * FILE_BLOCK_SIZE + (uint64_t)packetindex * MSG_SIZE_MCAST;
    uint64_t payloadlen = GetMinFrameSize(mtpFileCtx->fileListEntry.fileSize - offsetLen, MSG_SIZE_MCAST);
    payloadlen = GetMinFrameSize(payloadlen, FILE_BLOCK_SIZE - packetindex * MSG_SIZE_MCAST);
    uint64_t sendLen = sizeof(RtxFileLargeDataFrame) + payloadlen;
    RtxFileLargeDataFrame *retransframe = (RtxFileLargeDataFrame *)calloc(1, sendLen);
    if (retransframe == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: calloc RtxFileLargeDataFrame failed");
        return NSTACKX_EFAILED;
    }
    retransframe->header.type = NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME;
    retransframe->header.transId = htons(mtpTransferTask->transId);
    retransframe->header.length = htons((uint16_t)(sendLen - sizeof(DFileFrameHeader)));
    int readRet = (int)pread64(mtpFileCtx->fd, retransframe->packetPayload, payloadlen, offsetLen);

    retransframe->fileId = htons((uint16_t)fileId);
    retransframe->globalBlockIndex = htonl(bitmapindex);
    retransframe->packetIndex = htons((uint16_t)packetindex);
    retransframe->fileBlockSequence = htonl(fileBlockIndex);
    retransframe->payloadLen = htons((uint16_t)payloadlen);

    if (readRet != (int)payloadlen) {
        DFILE_LOGE(TAG, "MCAST failed: read payload failed fd %d, readret %d payload %llu offset %llu,"
            "fileid %u, filesize %llu, fileBlockIndex %u bitmap %u",
            mtpFileCtx->fd, readRet, payloadlen, offsetLen, fileId,
            mtpFileCtx->fileListEntry.fileSize, fileBlockIndex, bitmapindex);
        free(retransframe);
        return NSTACKX_EFAILED;
    }

    int ret = MtpSocketSend(mtpTransferTask->mtpSession,
        sockfd, (uint8_t *)retransframe, sizeof(RtxFileLargeDataFrame), sizeof(RtxFileLargeDataFrame));
    DFILE_LOGD(TAG, "MCAST sid %u MCAST Send RtxFileLargeDataFrame Header global %d block %d packet %d sendlen %d",
        mtpTransferTask->mtpSession->dFileSession->sessionId,
        bitmapindex, fileBlockIndex, packetindex, sizeof(RtxFileLargeDataFrame));
    if (ret != NSTACKX_EOK) {
        free(retransframe);
        return ret;
    }
    ret = MtpSocketSend(mtpTransferTask->mtpSession, sockfd, retransframe->packetPayload, (int)payloadlen, payloadlen);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST failed: send ack by sockid failed: %u, ret: %d, errno: %d", sockId, ret, errno);
    }
    free(retransframe);
    return ret;
}

/* ==================== 等待重传状态机 ==================== */
#define MTP_WAIT_RETRANS_TIMEOUT_MS 100  /* 等待重传超时时间 */
#define MTP_WAIT_RETRANS_CHECK_MS 10     /* 重传检查间隔 */

static int32_t MtpCheckReTransferPacketFrame(const MtpTransferTask *mtpTransferTask,
    const uint8_t *buf, int32_t recvLen)
{
    const FileReTransferPacketFrame *frame = (const FileReTransferPacketFrame *)buf;
    uint32_t detailenPerBlock = sizeof(PacketLostDetail) + MCAST_PACKET_BITMAP_SIZE;
    uint32_t expectStart = (uint32_t)mtpTransferTask->StartGlobalBlockIndex;
    uint32_t expectEnd = (uint32_t)mtpTransferTask->EndGlobalBlockIndex;
    uint32_t expectPayloadLen = detailenPerBlock * (expectEnd - expectStart + 1);
    uint32_t frameStart;
    uint32_t frameEnd;
    uint32_t framePayloadLen;
    if (recvLen <= 0 || (uint32_t)recvLen < sizeof(FileReTransferPacketFrame) ||
        frame->header.type != NSTACKX_DFILE_FILE_PACKET_BITMAP_FRAME ||
        ntohs(frame->header.transId) != mtpTransferTask->transId) {
        return NSTACKX_EFAILED;
    }
    frameStart = ntohl(frame->StartGlobalBlockIndex);
    frameEnd = ntohl(frame->EndGlobalBlockIndex);
    framePayloadLen = ntohl(frame->payloadLen);
    if (frameStart != expectStart || frameEnd != expectEnd || framePayloadLen != expectPayloadLen) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpDecodeReTransferPacketFrame(const uint8_t *buf, FileReTransferPacketFrame *reTransferPacketFrame)
{
    FileReTransferPacketFrame *netdataframe  = (FileReTransferPacketFrame *)buf;
    reTransferPacketFrame->header.transId = ntohs(netdataframe->header.transId);
    reTransferPacketFrame->StartGlobalBlockIndex = ntohl(netdataframe->StartGlobalBlockIndex);
    reTransferPacketFrame->EndGlobalBlockIndex = ntohl(netdataframe->EndGlobalBlockIndex);
    reTransferPacketFrame->payloadLen = ntohl(netdataframe->payloadLen);
    reTransferPacketFrame->mcastValidByteRound = ntohl(netdataframe->mcastValidByteRound);
    if (reTransferPacketFrame->header.type != NSTACKX_DFILE_FILE_PACKET_BITMAP_FRAME ||
        reTransferPacketFrame->StartGlobalBlockIndex > reTransferPacketFrame->EndGlobalBlockIndex ||
        reTransferPacketFrame->EndGlobalBlockIndex -
        reTransferPacketFrame->StartGlobalBlockIndex > MCAST_N_BLOCK) {
        DFILE_LOGE(TAG, "MCAST retransferpacket global blockindex is invalid! start %u end %u type %u",
            reTransferPacketFrame->StartGlobalBlockIndex, reTransferPacketFrame->EndGlobalBlockIndex,
            reTransferPacketFrame->header.type);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpDecodeReTransferPacketFrameBitmap(FileReTransferPacketFrame *reTransferPacketFrame,
    MtpTransferTask *mtpTransferTask, uint32_t StartGlobalBlockIndex, uint32_t EndGlobalBlockIndex)
{
    uint32_t packetbitmaplen = 0;
    PacketLostDetail *firstDetail = (PacketLostDetail *)reTransferPacketFrame->detail;
    packetbitmaplen = ntohl(firstDetail->packetBitmapLen);
    if (packetbitmaplen != MCAST_PACKET_BITMAP_SIZE) {
        DFILE_LOGE(TAG, "MCAST invalid retransfer packetBitmapLen %u, expect %u, drop frame",
            packetbitmaplen, MCAST_PACKET_BITMAP_SIZE);
        return NSTACKX_EFAILED;
    }
    uint32_t detailenPerBlock = sizeof(PacketLostDetail) + packetbitmaplen;
    for (int i = 0; i < (EndGlobalBlockIndex - StartGlobalBlockIndex + 1); i++) {
        PacketLostDetail *pDetail =
            (PacketLostDetail *)(reTransferPacketFrame->detail +
            i * detailenPerBlock);

        uint8_t *lossBitmap = (uint8_t *)pDetail->lossBitmap;
        uint16_t size = MCAST_PACKET_BITMAP_SIZE;
        uint16_t tmpGlobalBlockIndex = (uint16_t)((i + StartGlobalBlockIndex) % MCAST_N_BLOCK);
        memcpy_s(mtpTransferTask->packetBitmap[tmpGlobalBlockIndex], size, lossBitmap, size);
    }
    return NSTACKX_EOK;
}

static int32_t MtpClientRecvPacketFrame(MtpTransferTask *mtpTransferTask,
    uint32_t StartGlobalBlockIndex, uint32_t EndGlobalBlockIndex)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint16_t sessionId = mtpSession->dFileSession->sessionId;
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[0]->sockfd;
    uint8_t *buf = mtpTransferTask->mtpSession->mtpBuffer;
    uint32_t detailenPerBlock = sizeof(PacketLostDetail) + MCAST_PACKET_BITMAP_SIZE;
    uint32_t palyloadlen = detailenPerBlock * (EndGlobalBlockIndex - StartGlobalBlockIndex + 1);
    FileReTransferPacketFrame *reTransferPacketFrame = (FileReTransferPacketFrame *)buf;
    int recvRet;
    int cnt = 0;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        recvRet = (int)recv(sockfd, buf, mtpSession->maxFrameSize, 0);
        if (recvRet <= 0) {
            int ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN && cnt < MCAST_MAX_RETRY_TIME) {
                cnt++;
                continue;
            }
            DFILE_LOGE(TAG, "MCAST failed MtpClientRecvPacketFrame sid %u, recvRet %d errno %d",
                sessionId, recvRet, errno);
            return NSTACKX_EFAILED;
        }
        if (MtpCheckReTransferPacketFrame(mtpTransferTask, buf, recvRet) != NSTACKX_EOK) {
            DFILE_LOGW(TAG, "MCAST discard non-target retransfer frame, sid %u, recvLen %d, drop and continue",
                sessionId, recvRet);
            continue;
        }
        break;
    }
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "sid %u, MtpClientRecvPacketFrame faild for session close", sessionId);
        return NSTACKX_EFAILED;
    }
    int ret = MtpDecodeReTransferPacketFrame(buf, reTransferPacketFrame);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST invalid retransfer packet frame, sid %u, drop", sessionId);
        return ret;
    }
    DFILE_LOGI(TAG,
        "MCAST MtpClientRecvPacketFrame received recvRet %d sid %u recvlen %d payloadLen %u oripalyloadlen %lu "
        "end %u start %u roundByte %u totalByte %llu",
        recvRet, mtpTransferTask->mtpSession->dFileSession->sessionId, mtpSession->maxFrameSize,
        reTransferPacketFrame->payloadLen, palyloadlen, EndGlobalBlockIndex, StartGlobalBlockIndex,
        reTransferPacketFrame->mcastValidByteRound, mtpTransferTask->bytesTransferredValidMcast);
    ret = MtpDecodeReTransferPacketFrameBitmap(reTransferPacketFrame, mtpTransferTask,
        StartGlobalBlockIndex, EndGlobalBlockIndex);
    return ret;
}

static int32_t MtpClientRecvRetransAckFrame(MtpTransferTask *mtpTransferTask)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpTransferTask->mtpSession->mtpSocket[0]->sockfd;
    uint16_t sessionId = mtpTransferTask->mtpSession->dFileSession->sessionId;
    uint8_t *buf = mtpTransferTask->mtpSession->mtpBuffer;
    FileRetransferAckFrame *retransferAckFrame = (FileRetransferAckFrame *)buf;
    int readRet;
    int cnt = 0;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        /* 一次 recv(maxFrameSize) 可读得完整一条 MINTP 消息，校验为 RetransferAck
         * 帧才算收到，否则作为非目标帧丢弃继续等待。 */
        readRet = (int)recv(sockfd, buf, mtpSession->maxFrameSize, 0);
        if (readRet <= 0) {
            int ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN && cnt < MCAST_MAX_RETRY_TIME) {
                cnt++;
                continue;
            }
            DFILE_LOGE(TAG, "mcast client recv ack failed! readRet %d errno %u sid %u",
                readRet, errno, sessionId);
            return NSTACKX_EFAILED;
        }
        if ((uint32_t)readRet >= sizeof(FileRetransferAckFrame) &&
            retransferAckFrame->header.type == NSTACKX_DFILE_RETRANSFER_ACK_FRAME) {
            break;
        }
        DFILE_LOGW(TAG, "mcast client recv non-target frame, readRet %d type %u sid %u, drop and continue",
            readRet, retransferAckFrame->header.type, sessionId);
    }
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "sid %u, mcast client recv ack failed for session close", sessionId);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "MCAST MtpClientRecvRetransAckFrame received! sid %u", sessionId);
    return NSTACKX_EOK;
}

/*
 * 检查是否应该退出组播等待
 * 返回值: true - 应该退出等待; false - 继续等待
 * 参数:
 *   mtpTransferTask - 传输任务
 *   curQueueSize - 当前任务队列大小
 *   lastQueueSize - 上次记录的队列大小指针 (会被更新)
 *   bytesTransferredBeforeCurrentFile - 当前文件已传输字节数
 *   initSend - 组播发送起始偏移
 *   totalSend - 输出参数，当前已发送总量
 */
static bool McastShouldExitWait(const MtpTransferTask *mtpTransferTask,
                                uint64_t curQueueSize, uint64_t *lastQueueSize,
                                uint64_t bytesTransBeforeCurFile,
                                uint64_t initSend)
{
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    uint16_t sessionId = mtpTransferTask->mtpSession->dFileSession->sessionId;
    bool isBaseTask = mtpTransferTask->isMcastBaseTask;
    bool mcastRunning = mcastSendProgress->curSessionId != 0;
    bool isCurDone = mtpTransferTask->bytesTransferred >= mtpTransferTask->totalBytes;

    DFILE_LOGD(TAG, "MCAST sid %u check exit wait, curQueueSize=%llu lastQueueSize=%llu isBaseTask=%d mcastRunning=%d "
        "isCurDone=%d", sessionId, curQueueSize, *lastQueueSize, isBaseTask, mcastRunning, isCurDone);
    if (NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning) == 0) {
        DFILE_LOGI(TAG, "sid %u mcast thread stopped", sessionId);
        return true;
    }
    // 自己已完成，退出等待
    if (isCurDone) {
        DFILE_LOGI(TAG, "MCAST sid %u cur task done, exit mcast wait", sessionId);
        return true;
    }

    // 情况1: 任务队列减少（McastSendThreadProc完成了一个task的处理）
    // 当curSessionId变为0时，说明McastSendThreadProc已经完成了当前base task的组播发送
    if (curQueueSize < *lastQueueSize) {
        *lastQueueSize = curQueueSize;
        DFILE_LOGI(TAG,
            "MCAST sid %u queue reduced, initialSend %llu curSend %llu initSend %llu "
            "bytesTransBeforeCurFile %llu mcastRunning %d", sessionId, mcastSendProgress->initialSend,
            mcastSendProgress->curSend, initSend, bytesTransBeforeCurFile, mcastRunning);
        // 组播发送已结束(curSessionId=0)，且自己未完成，需要退出组播回退单播
        if (!mcastRunning) {
            DFILE_LOGI(TAG, "MCAST sid %u not running after queue reduced, exit mcast wait", sessionId);
            return true;
        }
    }

    // 情况2: 不是base task 且组播发送已结束
    if (!isBaseTask) {
        if (!mcastRunning) {
            DFILE_LOGI(TAG, "MCAST sid %u not base and MCAST not running, exit MCAST wait", sessionId);
            return true;
        }
    }

    return false;
}

typedef enum {
    MCAST_EXIT_NONE = 0,
    MCAST_EXIT_SESSION_NUM_TOO_FEW,
    MCAST_EXIT_THREAD_NOT_RUNNING,
    MCAST_EXIT_FALLBACK,
    MCAST_EXIT_WAIT_ETIMEOUT,
    MCAST_EXIT_BUTT,
} McastExitReason;

static const char *McastExitReasonStr(McastExitReason reason)
{
    switch (reason) {
        case MCAST_EXIT_NONE: return "NONE";
        case MCAST_EXIT_SESSION_NUM_TOO_FEW: return "SESSION_NUM_TOO_FEW";
        case MCAST_EXIT_THREAD_NOT_RUNNING: return "THREAD_NOT_RUNNING";
        case MCAST_EXIT_FALLBACK: return "FALLBACK";
        case MCAST_EXIT_WAIT_ETIMEOUT: return "SHOULD_EXIT_WAIT";
        default: return "UNKNOWN";
    }
}

/* 每批报数守卫：同一批仅上报一次 RtxDone 并通知 base 发送线程(wait UNI) */
static void MtpReportRtxDoneOnce(MtpTransferTask *mtpTransferTask, uint8_t *rtxDoneReported)
{
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    pthread_mutex_lock(&mcastSendProgress->rtxDoneLock);
    if (!(*rtxDoneReported)) {
        *rtxDoneReported = 1;
        mcastSendProgress->RtxdoneCnt++;
        pthread_cond_signal(&mcastSendProgress->rtxDoneCond);
    }
    pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
}

static int32_t MtpWaitRetransmitStateMachine(MtpTransferTask *mtpTransferTask)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint64_t bytesTransBeforeCurFile = mtpTransferTask->bytesTransferred;
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    uint64_t initSend = mcastSendProgress->initialSend + mcastSendProgress->curSend;  /* 记录进入时的总发送量 */
    uint64_t mcastLastRound = mtpTransferTask->bytesTransferredMcast; // 记录每一轮组播task发送的初始值
    struct timespec mcastSendStartTs;
    ClockGetTime(CLOCK_MONOTONIC, &mcastSendStartTs);
    mtpTransferTask->StartGlobalBlockIndex = (int32_t)mcastSendProgress->curProcessIndex;
    mtpTransferTask->EndGlobalBlockIndex = (int32_t)mcastSendProgress->curProcessIndex - 1;
    uint64_t curProcessIndex = (uint64_t)mtpTransferTask->EndGlobalBlockIndex + 1;
    uint16_t sessionId = mtpSession->dFileSession->sessionId;
    uint64_t lastQueueSize = g_multicastGroup.mcastSendTaskQueueSize;
    uint32_t mcastProcessIndex;
    McastNotifyType mcastNotifyFlag;
    McastNotifyType globalMcastNotifyFlag;
    uint8_t usedToSend = 0;
    uint8_t rtxDoneReported = 0;
    McastExitReason exitReason = MCAST_EXIT_NONE;
    DFILE_LOGI(TAG,
        "MCAST enter wait retransmit state2, sid=%u, bytesTransBeforeCurFile=%u StartGlobalBlockIndex %d endblock %d "
        "blockIndex %u initialSend %llu curSend %llu initSend %llu", sessionId, bytesTransBeforeCurFile,
        mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex,
        mcastSendProgress->blockIndex[mtpTransferTask->StartGlobalBlockIndex % MCAST_N_BLOCK],
        mcastSendProgress->initialSend, mcastSendProgress->curSend, initSend);
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        if ((NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning) == 0) || mtpTransferTask->mcastFallback) {
            if (NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning) == 0) {
                exitReason = MCAST_EXIT_THREAD_NOT_RUNNING;
            } else {
                exitReason = MCAST_EXIT_FALLBACK;
            }
            bool isCurDone = mtpTransferTask->bytesTransferred >= mtpTransferTask->totalBytes;
            if (!usedToSend) {
                DFILE_LOGI(TAG, "MCAST no need to retrans sid %u StartGlobalBlockIndex %d EndGlobalBlockIndex %d "
                        "isCurDone %d", sessionId, mtpTransferTask->StartGlobalBlockIndex,
                        mtpTransferTask->EndGlobalBlockIndex, isCurDone);
                if (!isCurDone) {
                    // 未完成且无block进度需要重传，回退到单播继续发送剩余数据
                    DFILE_LOGI(TAG,
                        "MCAST sid %u not done but has block progress1, retrans then MCAST fallback to unicast, "
                        "StartGlobalBlockIndex %d EndGlobalBlockIndex %d bytesTransferred %llu totalBytes %llu",
                        sessionId, mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex,
                        mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                    mtpTransferTask->mcastFallback = 1;
                }
                break;
            }
            if (!isCurDone) {
                // 未完成但有block进度需要兜底重传，重传完成后回退到单播
                DFILE_LOGI(TAG, "MCAST sid %u not done but has block progress2, retrans then MCAST fallback to unicast,"
                    "StartGlobalBlockIndex %d EndGlobalBlockIndex %d bytesTransferred %llu totalBytes %llu",
                    sessionId, mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex,
                    mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                mtpTransferTask->mcastFallback = 1;
            }
            DFILE_LOGI(TAG,
                "sid %d sessionNum %u mcastSendThreadRunning %u mcastFallback %u", g_multicastGroup.sessionNum,
                NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning), mtpTransferTask->mcastFallback);
            goto mcast_retrans;
        }
        globalMcastNotifyFlag = MCAST_NOTIFY_TYPE_BLOCK;
        pthread_mutex_lock(&mcastSendProgress->mcastNotifyLock);
        // 使用 timedwait，超时时检查任务队列状态
        struct timespec timeout;
        clock_gettime(CLOCK_REALTIME, &timeout);
        timeout.tv_nsec += MCAST_WAIT_REFRESH;
        if (timeout.tv_nsec >= MCAST_WAIT_NS) {
            timeout.tv_sec += timeout.tv_nsec / MCAST_WAIT_NS;
            timeout.tv_nsec %= MCAST_WAIT_NS;
        }
        int waitRet = pthread_cond_timedwait(&mcastSendProgress->mcastNotifyCond,
                                             &mcastSendProgress->mcastNotifyLock, &timeout);
        if (waitRet == ETIMEDOUT) {
            // 超时，检查是否应该退出等待
            uint64_t curQueueSize = g_multicastGroup.mcastSendTaskQueueSize;
            if (McastShouldExitWait(mtpTransferTask, curQueueSize, &lastQueueSize,
                                    bytesTransBeforeCurFile, initSend)) {
                bool isCurDone = mtpTransferTask->bytesTransferred >= mtpTransferTask->totalBytes;
                mtpTransferTask->mcasting = 0;
                exitReason = MCAST_EXIT_WAIT_ETIMEOUT;
                if (!usedToSend) {
                    DFILE_LOGI(TAG, "MCAST no need to retrans sid %u StartGlobalBlockIndex %d EndGlobalBlockIndex %d "
                        "isCurDone %d", sessionId, mtpTransferTask->StartGlobalBlockIndex,
                        mtpTransferTask->EndGlobalBlockIndex, isCurDone);
                    pthread_mutex_unlock(&mcastSendProgress->mcastNotifyLock);
                    if (!isCurDone) {
                        // 未完成且无block进度需要重传，回退到单播继续发送剩余数据
                        DFILE_LOGI(TAG, "MCAST fallback to unicast, sid %u not done and no block progress, "
                            "bytesTransferred %llu totalBytes %llu",
                            sessionId, mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                        mtpTransferTask->mcastFallback = 1;
                    }
                    break;
                }
                if (!isCurDone) {
                    // 未完成但有block进度需要兜底重传，重传完成后回退到单播
                    DFILE_LOGI(TAG,
                        "MCAST sid %u not done but has block progress3, retrans then MCAST fallback to unicast, "
                        "StartGlobalBlockIndex %d EndGlobalBlockIndex %d bytesTransferred %llu totalBytes %llu",
                        sessionId, mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex,
                        mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                    mtpTransferTask->mcastFallback = 1;
                }
                goto mcast_retrans;
            }
            // 继续等待
            DFILE_LOGD(TAG, "sid %u wait for broadcast timeout try to refresh", sessionId);
        }
        if (mcastSendProgress->curProcessIndex == 0 || mcastSendProgress->curProcessIndex <= curProcessIndex) {
            if (mcastSendProgress->mcastNotifyFlag != MCAST_NOTIFY_TYPE_NBLOCK || rtxDoneReported) {
                DFILE_LOGD(TAG, "MCAST global curProcessIndex %u has not refresh, local curProcessIndex %u "
                    "rtxDoneReported %u", mcastSendProgress->curProcessIndex, curProcessIndex, rtxDoneReported);
                pthread_mutex_unlock(&mcastSendProgress->mcastNotifyLock);
                continue;
            }
            DFILE_LOGI(TAG, "MCAST sid %u NBLOCK arrived at batch tail %u, proceed retrans", sessionId,
                mcastSendProgress->curProcessIndex);
        }

        globalMcastNotifyFlag = mcastSendProgress->mcastNotifyFlag;
mcast_retrans:
        mcastProcessIndex = mcastSendProgress->curProcessIndex;
        pthread_mutex_unlock(&mcastSendProgress->mcastNotifyLock);
        if (g_multicastGroup.currentFileHash != mtpTransferTask->fileHash && !mtpTransferTask->mcastFallback) {
            DFILE_LOGI(TAG, "sid %u MCAST filehash change cur %u, task %u",
                sessionId, g_multicastGroup.currentFileHash, mtpTransferTask->fileHash);
            mtpTransferTask->mcastFallback = 1; // mcast hash change, fallback to unicast
            continue;
        }
        DFILE_LOGI(TAG, "MCAST print mcast status before fresh process: "
            "sid %d curSend %llu initSend %llu bytesTransBeforeCurFile %llu total %llu cur %lu mcast %lu "
            "globalMcastNotifyFlag %u", sessionId, mcastSendProgress->curSend, initSend, bytesTransBeforeCurFile,
            mtpTransferTask->totalBytes, curProcessIndex, mcastProcessIndex, globalMcastNotifyFlag);
        bool isBaseTask = mtpTransferTask->isMcastBaseTask;
        while ((curProcessIndex < mcastProcessIndex) &&
            (g_multicastGroup.currentFileHash == mtpTransferTask->fileHash)) {
            rtxDoneReported = 0;
            uint32_t fileId = mcastSendProgress->fileId[curProcessIndex % MCAST_N_BLOCK];
            uint32_t blockIndex = (uint32_t)mcastSendProgress->blockIndex[curProcessIndex % MCAST_N_BLOCK];
            MtpFileCtx *curFileCtx =  &mtpTransferTask->mtpFileCtxArray[fileId - 1];
            uint16_t tmpIdx = curProcessIndex % MCAST_N_BLOCK;
            mtpTransferTask->fileId[tmpIdx] = (uint16_t)fileId;
            mtpTransferTask->blockIndex[tmpIdx] = blockIndex;
            mtpTransferTask->packetBitmapLen[tmpIdx] = mcastSendProgress->packetBitmapLen[tmpIdx];
            if (IsMtpFileBlockMarked(curFileCtx, blockIndex)) {
                DFILE_LOGW(TAG,
                    "MCAST block is already marked, sid %u Uni&Mcast already mark fileId = %lu globalIndex %u "
                    "blockIndex = %u notify %d curFileCtx->totalSend %llu, EndGlobalBlockIndex %d", sessionId, fileId,
                    curProcessIndex, blockIndex, mcastSendProgress->mcastNotifyFlag, curFileCtx->totalSend,
                    mtpTransferTask->EndGlobalBlockIndex);
                mtpTransferTask->EndGlobalBlockIndex = (int32_t)curProcessIndex;
                curProcessIndex++;
                continue;
            }
            MarkMtpFileBlock(curFileCtx, blockIndex);
            uint64_t sendSize = (blockIndex == (curFileCtx->totalBlock - 1))
                                    ? (curFileCtx->fileListEntry.fileSize - (uint64_t)blockIndex * FILE_BLOCK_SIZE)
                                    : FILE_BLOCK_SIZE;
            curFileCtx->totalSend += sendSize;
            DFILE_LOGI(TAG,
                "MCAST mark block and refresh progress sid %u Uni&Mcast mark fileId = %lu globalIndex %u "
                "blockIndex = %u notify %d curFileCtx->totalSend %llu endblock %d",
                sessionId, fileId, curProcessIndex, blockIndex, mcastSendProgress->mcastNotifyFlag,
                curFileCtx->totalSend, mtpTransferTask->EndGlobalBlockIndex);
            mtpTransferTask->bytesTransferred += sendSize;
            mtpTransferTask->bytesTransferredMcast += sendSize;
            MtpRefreshBytesTransferredMcast(mtpTransferTask, mtpTransferTask->bytesTransferred,
                mtpTransferTask->bytesTransferredValidMcast, NSTACKX_TRUE);

            mtpTransferTask->EndGlobalBlockIndex = (int32_t)curProcessIndex;
            curProcessIndex++;
            if (!usedToSend) {
                usedToSend = 1;
            }
        }

        bool isCurDone = mtpTransferTask->bytesTransferred >= mtpTransferTask->totalBytes;
        if (isCurDone) {
            mcastNotifyFlag = MCAST_NOTIFY_TYPE_ALLDONE;
        } else if (exitReason != MCAST_EXIT_NONE || globalMcastNotifyFlag == MCAST_NOTIFY_TYPE_NBLOCK) {
            mcastNotifyFlag = MCAST_NOTIFY_TYPE_NBLOCK;
        } else {
            mcastNotifyFlag = MCAST_NOTIFY_TYPE_BLOCK;
        }
        DFILE_LOGD(TAG, "MCAST start to retrans sid %d isBaseTask %d start %d end %d mcastNotifyFlag %u isCurDone %u",
            sessionId, isBaseTask, mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex,
            mcastNotifyFlag, isCurDone);

        /* 晚加入 session 无本批记录、无重传数据源，仅报 RtxDone 放行 base（缺失 block 后续单播兜底） */
        if (mcastNotifyFlag >= MCAST_NOTIFY_TYPE_NBLOCK &&
            mtpTransferTask->EndGlobalBlockIndex < (int32_t)mtpTransferTask->StartGlobalBlockIndex) {
            DFILE_LOGI(TAG, "MCAST sid %u empty retrans range, start %d end %d, notify %u, "
                "directly report RTXDONE", sessionId, mtpTransferTask->StartGlobalBlockIndex,
                mtpTransferTask->EndGlobalBlockIndex, mcastNotifyFlag);
            MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
            usedToSend = 0;
            if (exitReason != MCAST_EXIT_NONE) {
                /* 线程停止/fallback 等待退出场景：报数放行 base 后直接退出等待 */
                break;
            }
            /* 正常 NBLOCK：报数放行 base 推进下一批，本 task 继续 await 下批广播跟进 */
            continue;
        }

        if (mcastNotifyFlag >= MCAST_NOTIFY_TYPE_NBLOCK) {
            // MCAST_NOTIFY_TYPE_ALLDONE
            struct timespec mcastSendEndTs;
            ClockGetTime(CLOCK_MONOTONIC, &mcastSendEndTs);
            uint32_t mcastTimePeriod = GetTimeDiffMs(&mcastSendEndTs, &mcastSendStartTs);
            mtpTransferTask->mcastTime += mcastTimePeriod;
            mtpTransferTask->dFileTrans->mcastPeriodTime += mcastTimePeriod;
            uint64_t mcastDataPeriod = mtpTransferTask->bytesTransferredMcast - mcastLastRound;
            mcastLastRound = mtpTransferTask->bytesTransferredMcast;
            double mcastRate = 0;
            if (mcastTimePeriod) {
                mcastRate = 1.0 * mcastDataPeriod / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND / mcastTimePeriod;
            }
            // 单播线程组播速率打印
            DFILE_LOGI(TAG, "MCAST uniThread send rate: sid %u totalData %llu data %llu mcast_time %llu time_diff %u "
                "rate %.2f MB/s", sessionId, mtpTransferTask->bytesTransferredMcast, mcastDataPeriod,
                mtpTransferTask->mcastTime, mcastTimePeriod, mcastRate);
            // 等待获取bitmap信息打印一次
            int ret = CheckSessionAndSendNotifyDone(mtpTransferTask, mcastNotifyFlag, 0,
                (uint32_t)mtpTransferTask->StartGlobalBlockIndex, (uint32_t)mtpTransferTask->EndGlobalBlockIndex);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: CheckSessionAndSendNotifyDone ret=%d, sid=%u", ret, sessionId);
                usedToSend = 0;
                MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
                McastRemoveTransferTask(mtpTransferTask);
                return NSTACKX_EFAILED;
            }
            if (!isBaseTask && isCurDone) {
                McastRemoveTransferTask(mtpTransferTask);
                DFILE_LOGI(TAG, "MCAST not base task, remove MCAST task, sid %u trasnId %u",
                    sessionId, mtpTransferTask->transId);
            }

            int recvRet = MtpClientRecvPacketFrame(mtpTransferTask,
                (uint32_t)mtpTransferTask->StartGlobalBlockIndex, (uint32_t)mtpTransferTask->EndGlobalBlockIndex);
            if (recvRet != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed MtpClientRecvPacketFrame: ret %d, errno %d, sid %u, skip retransmit",
                    recvRet, errno, sessionId);
                /* 接收 bitmap 失败，跳过本次重传，等待下次通知 */
                usedToSend = 0;
                MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
                McastRemoveTransferTask(mtpTransferTask);
                return NSTACKX_EFAILED;
            }

            struct timespec mcastEndTs;
            ClockGetTime(CLOCK_MONOTONIC, &mcastEndTs);
            uint64_t mcastWaitAckTime = GetTimeDiffMs(&mcastEndTs, &mcastSendEndTs);
            mtpTransferTask->mcastWaitAckTime += mcastWaitAckTime;

            uint32_t losscnt = 0;
            uint32_t all_cnt = 0;
            uint64_t retransBytes = 0;
            for (int32_t i = mtpTransferTask->StartGlobalBlockIndex;
                (int32_t)i <= mtpTransferTask->EndGlobalBlockIndex; i++) {
                uint16_t tmpGlobalBlockIndex = (uint16_t)i % MCAST_N_BLOCK;
                uint64_t fileBlockIndex = mtpTransferTask->blockIndex[tmpGlobalBlockIndex];
                uint16_t fileId = mtpTransferTask->fileId[tmpGlobalBlockIndex];
                MtpFileCtx *mtpFileCtx = &mtpTransferTask->mtpFileCtxArray[fileId - 1];
                uint64_t offsetLen = 0;
                uint64_t payloadlen = 0;
                for (uint32_t j = 0; j < mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]; j++) {
                    all_cnt++;
                    if (IsMtpMcastPacketMarked(mtpTransferTask, tmpGlobalBlockIndex, j)) {
                        continue;
                    }
                    losscnt++;
                    offsetLen = (uint64_t)fileBlockIndex * FILE_BLOCK_SIZE + (uint64_t)j * MSG_SIZE_MCAST;
                    payloadlen = GetMinFrameSize(mtpFileCtx->fileListEntry.fileSize - offsetLen, MSG_SIZE_MCAST);
                    payloadlen = GetMinFrameSize(payloadlen, FILE_BLOCK_SIZE - (uint64_t)j * MSG_SIZE_MCAST);
                    retransBytes += payloadlen;
                }
            }
            uint64_t mcastValidBytes = mcastDataPeriod - retransBytes;
            mtpTransferTask->bytesTransferredValidMcast += mcastValidBytes;
            // 再刷一次进度上报
            MtpRefreshBytesTransferredMcast(mtpTransferTask, mtpTransferTask->bytesTransferred,
                mtpTransferTask->bytesTransferredValidMcast, NSTACKX_FALSE);
            // 组播有效速率打印，有效数据 = 总的组播数据-重传数据
            double mcastValidRate = 0;
            if (mcastTimePeriod) {
                mcastValidRate = 1.0 * mcastValidBytes / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND / mcastTimePeriod;
            }
            DFILE_LOGI(TAG,
                "MCAST avg valid rate: sid %u totalByte %llu bytes %llu totalTime %llu time %llu "
                "rate %.2f MB/s", sessionId, mtpTransferTask->bytesTransferredValidMcast,
                mcastValidBytes, mtpTransferTask->mcastTime, mcastTimePeriod, mcastValidRate);
            // 组播发送丢包率
            DFILE_LOGI(TAG, "MCAST refresh progress loss: sid=%u retrans start=%d end=%d losscnt=%u all_cnt=%u "
                "loss_rate=%.2f%% mcastNotifyFlag=%u",
                sessionId, mtpTransferTask->StartGlobalBlockIndex, mtpTransferTask->EndGlobalBlockIndex, losscnt,
                all_cnt, (all_cnt > 0) ? ((float)losscnt * DECIMAL_TO_PERCENT / all_cnt) : 0.0f, mcastNotifyFlag);
            uint8_t isFinal = NSTACKX_FALSE;
            for (int32_t i = mtpTransferTask->StartGlobalBlockIndex;
                (int32_t)i <= mtpTransferTask->EndGlobalBlockIndex; i++) {
                uint16_t tmpGlobalBlockIndex = i % MCAST_N_BLOCK;
                for (uint32_t j = 0; j < mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex]; j++) {
                    uint16_t fileId = mtpTransferTask->fileId[tmpGlobalBlockIndex];
                    if (IsMtpMcastPacketMarked(mtpTransferTask, tmpGlobalBlockIndex, j)) {
                        continue;
                    }
                    if ((mtpTransferTask->mtpFileCtxArray[fileId - 1].fileListEntry.fileSize -
                            (uint64_t)mtpTransferTask->blockIndex[tmpGlobalBlockIndex] * FILE_BLOCK_SIZE -
                            (uint64_t)j * MSG_SIZE_MCAST) < (uint64_t)MSG_SIZE_MCAST) {
                        isFinal = true;
                    }
                    DFILE_LOGD(TAG, "MtpSendRtxFileLargeDataFrame Start ! i = %d j = %d", i, j);
                    if (MtpSendRtxFileLargeDataFrame(mtpTransferTask, j, i, 0) != NSTACKX_EOK) {
                        DFILE_LOGE(TAG, "MCAST failed: MtpSendRtxFileLargeDataFrame Failed ! i = %d j = %d", i, j);
                        usedToSend = 0;
                        MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
                        DFILE_LOGE(TAG, "MCAST failed: MtpSendRtxFileLargeDataFrame i = %d j = %d sid %u "
                            "bytesTransBeforeCurFile %llu total %llu transferred %llu alldone? %d isCurDone? %u",
                            i, j, sessionId, bytesTransBeforeCurFile,
                            mtpTransferTask->totalBytes, mtpTransferTask->bytesTransferred,
                            mcastSendProgress->mcastNotifyFlag == MCAST_NOTIFY_TYPE_ALLDONE, isCurDone);
                        return NSTACKX_EFAILED;
                    }
                    if (isFinal) {
                        DFILE_LOGD(TAG, "MtpSendRtxFileLargeDataFrame retrans final "
                            "flag! i = %d j = %d len = %u blockindex %u filesize %llu",
                            i, j, mtpTransferTask->packetBitmapLen[tmpGlobalBlockIndex],
                            mtpTransferTask->blockIndex[tmpGlobalBlockIndex],
                            mtpTransferTask->mtpFileCtxArray[fileId - 1].fileListEntry.fileSize);
                        isFinal = NSTACKX_FALSE;
                        break;
                    }
                }
            }
            // 单播重传速率，这里的时间包含发送notifyDone，对端等待组播接收完成，返回Bitmap
            struct timespec retransEndTs;
            ClockGetTime(CLOCK_MONOTONIC, &retransEndTs);
            uint64_t retransTimeMs = GetTimeDiffMs(&retransEndTs, &mcastEndTs);
            double retransRate = 0;
            if (retransTimeMs) {
                retransRate = 1.0 * retransBytes / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND / retransTimeMs;
            }
            mtpTransferTask->bytesTransferredRetransMcast += retransBytes;
            mtpTransferTask->mcastRetransTime += retransTimeMs;
            DFILE_LOGI(TAG,
                "MCAST retrans avg rate: sid %u totalBytes %llu bytes %llu totalTime %llu time %llu rate %.2f MB/s",
                sessionId, mtpTransferTask->bytesTransferredRetransMcast, retransBytes,
                mtpTransferTask->mcastRetransTime, retransTimeMs, retransRate);

            // losscnt==0 时接收端不会回 Ack，跳过等待直接推进。
            if (losscnt == 0) {
                mtpTransferTask->StartGlobalBlockIndex = (int32_t)curProcessIndex;
                mtpTransferTask->EndGlobalBlockIndex = (int32_t)curProcessIndex;
                initSend = mcastSendProgress->initialSend + mcastSendProgress->curSend;
                bytesTransBeforeCurFile = mtpTransferTask->bytesTransferred;
            } else {
                while (!MtpSessionCheckCloseFlag(mtpSession)) {
                    if (MtpClientRecvRetransAckFrame(mtpTransferTask) == NSTACKX_EOK) {
                        mtpTransferTask->StartGlobalBlockIndex = (int32_t)curProcessIndex;
                        mtpTransferTask->EndGlobalBlockIndex = (int32_t)curProcessIndex;
                        initSend = mcastSendProgress->initialSend + mcastSendProgress->curSend;
                        bytesTransBeforeCurFile = mtpTransferTask->bytesTransferred;
                        break;
                    } else {
                        DFILE_LOGE(TAG, "MCAST failed MtpClientRecvRetransAckFrame");
                        usedToSend = 0;
                        MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
                        McastRemoveTransferTask(mtpTransferTask);
                        return NSTACKX_EFAILED;
                    }
                }
            }
            usedToSend = 0;
            // 重传后刷新组播开始时间
            ClockGetTime(CLOCK_MONOTONIC, &mcastSendStartTs);
            uint64_t retransWaitAckTime = GetTimeDiffMs(&mcastSendStartTs, &mcastEndTs);
            mtpTransferTask->mcastRetransWaitAckTime += retransWaitAckTime;
            DFILE_LOGI(TAG, "MCAST round wait time: sid %u mcastWaitAckTime %llu retransWaitAckTime %llu", sessionId,
                mcastWaitAckTime, retransWaitAckTime);

            // 5、RtxdoneCnt++ 并通知等待线程
            pthread_mutex_lock(&mcastSendProgress->rtxDoneLock);
            // 如果是基准任务
            bool isBaseDone;
            isBaseDone = mcastSendProgress->curSend + mcastSendProgress->initialSend >= mtpTransferTask->totalBytes;
            if (!rtxDoneReported) {
                rtxDoneReported = 1;
                mcastSendProgress->RtxdoneCnt++;
                DFILE_LOGI(TAG,
                    "MCAST base progress info before lock: session %u curMcastSessionId %u isBaseTask %d isBaseDone %d "
                    "isCurDone %d RtxdoneCnt %u mcastSendTaskQueueSize %u",
                    mtpTransferTask->mtpSession->dFileSession->sessionId, mcastSendProgress->curSessionId, isBaseTask,
                    isBaseDone, isCurDone, mcastSendProgress->RtxdoneCnt, g_multicastGroup.mcastSendTaskQueueSize);
                /* 通知等待的发送线程 */
                pthread_cond_signal(&mcastSendProgress->rtxDoneCond);
            }
            pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
            DFILE_LOGI(TAG,
                "MCAST base progress info after lock: session %u curMcastSessionId %u RtxdoneCnt %u "
                "mcastSendTaskQueueSize %u mcastNotifyFlag %d bytesTransBeforeCurFile %llu total %llu transferred %llu",
                mtpTransferTask->mtpSession->dFileSession->sessionId, mcastSendProgress->curSessionId,
                mcastSendProgress->RtxdoneCnt, g_multicastGroup.mcastSendTaskQueueSize, mcastNotifyFlag,
                bytesTransBeforeCurFile, mtpTransferTask->totalBytes, mtpTransferTask->bytesTransferred);
            /* 已完成的session独立退出，不等待其他session */
            if (mcastNotifyFlag == MCAST_NOTIFY_TYPE_ALLDONE || exitReason != MCAST_EXIT_NONE) {
                // 退出statemachinMachine，退出时qsize打印，mcastNotifyType
                DFILE_LOGI(TAG,
                    "MCAST statemachinMachine exit, sid %u isCurDone %d exitReason %s, qsize %u, exit mcast "
                    "independently, bytesTransferred %llu totalBytes %llu", sessionId, mcastNotifyFlag ==
                    MCAST_NOTIFY_TYPE_ALLDONE, McastExitReasonStr(exitReason), g_multicastGroup.mcastSendTaskQueueSize,
                    mtpTransferTask->bytesTransferred, mtpTransferTask->totalBytes);
                break;
            }
        }
    }
    if (usedToSend) {
        DFILE_LOGI(TAG, "MCAST statemachinMachine exit and notify RXDONE sid %u", sessionId);
        MtpReportRtxDoneOnce(mtpTransferTask, &rtxDoneReported);
    }
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "sid %u, MtpWaitRetransmitStateMachine exit for session close", sessionId);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

/* ==================== 组播任务队列管理实现 ==================== */

/*
 * 计算文件列表的哈希值
 * 基于文件的 inode 号计算简单哈希
 */
static uint16_t McastCalculateFileHash(MtpTransferTask *task)
{
    uint16_t hash = 0;
    if (task == NULL || task->mtpFileCtxArray == NULL) {
        return hash;
    }

    for (uint32_t i = 0; i < task->fileNum; i++) {
        MtpFileCtx *mtpFileCtx = &task->mtpFileCtxArray[i];
        DFILE_LOGD(TAG, "ino %llu", mtpFileCtx->ino);
        uint64_t ino = mtpFileCtx->ino;
        hash = hash * (MCAST_HASH - 1) + (uint16_t)(ino & 0xFFFF);
        hash = hash * (MCAST_HASH - 1) + (uint16_t)((ino >> MCAST_HASH) & 0xFFFF);
        hash = hash * (MCAST_HASH - 1) + (uint16_t)((ino >> (MCAST_HASH + MCAST_HASH)) & 0xFFFF);
        hash = hash * (MCAST_HASH - 1) + (uint16_t)((ino >> (MCAST_HASH + MCAST_HASH + MCAST_HASH)) & 0xFFFF);
    }
    return hash;
}
/*
 * 从 PendingList 中补充任务到 ActiveList
 * 找到第一个任务的fileHash，将所有相同fileHash的任务移入ActiveList
 */
static void McastFillActiveFromPending(struct DFileMultiCastGroup *mcastGroup)
{
    if (mcastGroup == NULL || !ListIsEmpty(&mcastGroup->mcastActiveTaskList)) {
        return;  /* ActiveList不为空，无需补充 */
    }

    if (ListIsEmpty(&mcastGroup->mcastPendingTaskList)) {
        return;  /* PendingList为空，无任务可补充 */
    }

    /* 获取PendingList第一个任务的fileHash作为新当前Hash */
    McastSendTaskNode *firstNode = (McastSendTaskNode *)ListGetFront(&mcastGroup->mcastPendingTaskList);
    uint32_t newHash = firstNode->fileHash;
    mcastGroup->currentFileHash = (uint16_t)newHash;
    mcastGroup->hasCurrentHash = 1;

    DFILE_LOGI(TAG, "McastFillActiveFromPending: new hash=%u", newHash);

    /* 将PendingList中所有相同fileHash的任务移至ActiveList */
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastPendingTaskList) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->fileHash == newHash) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastPendingTaskListSize--;

            ListInsertTail(&mcastGroup->mcastActiveTaskList, &node->list);
            mcastGroup->mcastActiveTaskListSize++;

            DFILE_LOGI(TAG, "Move task transId=%u to ActiveList", node->task->dFileTrans->transId);
        }
    }
}

/*
 * 提交新任务到组播队列
 * 根据fileHash决定加入ActiveList还是PendingList
 */
int32_t McastSubmitTask(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task)
{
    if (mcastGroup == NULL || task == NULL) {
        return NSTACKX_EINVAL;
    }

    McastSendTaskNode *node = calloc(1, sizeof(McastSendTaskNode));
    if (node == NULL) {
        DFILE_LOGE(TAG, "McastSubmitTask: calloc failed");
        return NSTACKX_ENOMEM;
    }

    /* 组播线程持有引用 */
    NSTACKX_ATOM_FETCH_INC(&task->refCnt);
    task->mcastDone = 0;
    task->mcasting = 0;
    node->task = task;
    node->session = task->mtpSession->dFileSession;
    node->fileHash = McastCalculateFileHash(task);
    task->fileHash = node->fileHash;  /* 保存到 task，接收端用于过滤 */

    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "McastSubmitTask: lock failed");
        free(node);
        return NSTACKX_EFAILED;
    }

    /* 根据fileHash决定加入哪个链表 */
    if (!mcastGroup->hasCurrentHash || ListIsEmpty(&mcastGroup->mcastActiveTaskList)) {
        /* ActiveList为空，加入ActiveList并设置当前Hash */
        ListInsertTail(&mcastGroup->mcastActiveTaskList, &node->list);
        mcastGroup->mcastActiveTaskListSize++;
        mcastGroup->currentFileHash = node->fileHash;
        mcastGroup->hasCurrentHash = 1;
        DFILE_LOGI(TAG, "McastSubmitTask: task transId=%u hash=%u -> ActiveList (empty)",
            task->dFileTrans->transId, node->fileHash);
    } else if (node->fileHash == mcastGroup->currentFileHash) {
        /* fileHash匹配当前Hash，加入ActiveList */
        ListInsertTail(&mcastGroup->mcastActiveTaskList, &node->list);
        mcastGroup->mcastActiveTaskListSize++;
        DFILE_LOGI(TAG, "McastSubmitTask: task transId=%u hash=%u -> ActiveList (match)",
            task->dFileTrans->transId, node->fileHash);
    } else {
        /* fileHash不匹配，加入PendingList */
        ListInsertTail(&mcastGroup->mcastPendingTaskList, &node->list);
        mcastGroup->mcastPendingTaskListSize++;
        DFILE_LOGI(TAG, "McastSubmitTask: task transId=%u hash=%u -> PendingList (curHash=%u)",
            task->dFileTrans->transId, node->fileHash, mcastGroup->currentFileHash);
    }

    /* 同时维护旧的mcastSendTaskQueue用于兼容 */
    ListInsertTail(&mcastGroup->mcastSendTaskQueue, &node->list);
    mcastGroup->mcastSendTaskQueueSize++;

    if (pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "McastSubmitTask: unlock failed");
        return NSTACKX_EFAILED;
    }

    /* 唤醒发送线程 */
    pthread_cond_signal(&mcastGroup->mcastSendTaskQueueCond);

    return NSTACKX_EOK;
}

/*
 * 任务完成移除
 * 从ActiveList移除任务，如果ActiveList变空则从PendingList补充
 */
void McastTaskComplete(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task)
{
    if (mcastGroup == NULL || task == NULL) {
        return;
    }

    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "McastTaskComplete: lock failed");
        return;
    }

    /* 从ActiveList中查找并移除该任务 */
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastActiveTaskList) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->task == task) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastActiveTaskListSize--;
            DFILE_LOGI(TAG, "McastTaskComplete: task transId=%u removed from ActiveList",
                       task->dFileTrans->transId);
            break;
        }
    }

    /* 同时从mcastSendTaskQueue移除（兼容） */
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastSendTaskQueue) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->task == task) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastSendTaskQueueSize--;
            break;
        }
    }

    /* 如果ActiveList为空，从PendingList补充 */
    if (ListIsEmpty(&mcastGroup->mcastActiveTaskList)) {
        McastFillActiveFromPending(mcastGroup);
    }

    pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
}

/*
 * 从ActiveList获取下一个任务
 */
MtpTransferTask *McastGetNextActiveTask(struct DFileMultiCastGroup *mcastGroup)
{
    if (mcastGroup == NULL) {
        return NULL;
    }

    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "McastGetNextActiveTask: lock failed");
        return NULL;
    }

    MtpTransferTask *task = NULL;
    if (!ListIsEmpty(&mcastGroup->mcastActiveTaskList)) {
        McastSendTaskNode *node = (McastSendTaskNode *)ListPopFront(&mcastGroup->mcastActiveTaskList);
        mcastGroup->mcastActiveTaskListSize--;
        task = node->task;
        /* 注意：node不释放，仍保留在mcastSendTaskQueue中 */
    }

    pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
    return task;
}

/*
 * Session销毁时清理相关任务
 * 遍历ActiveList和PendingList，移除匹配session的任务
 */
void McastRemoveSessionTasks(struct DFileMultiCastGroup *mcastGroup, DFileSession *session)
{
    if (mcastGroup == NULL || session == NULL) {
        return;
    }

    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "McastRemoveSessionTasks: lock failed");
        return;
    }

    List *pos = NULL;
    List *tmp = NULL;

    /* 从ActiveList移除匹配的任务 */
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastActiveTaskList) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->session == session) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastActiveTaskListSize--;
            DFILE_LOGI(TAG, "McastRemoveSessionTasks: task transId=%u removed from ActiveList",
                node->task->dFileTrans->transId);
            DestroyMtpTransferTask(node->task);
            free(node);
        }
    }

    /* 从PendingList移除匹配的任务 */
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastPendingTaskList) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->session == session) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastPendingTaskListSize--;
            DFILE_LOGI(TAG, "McastRemoveSessionTasks: task transId=%u removed from PendingList",
                node->task->dFileTrans->transId);
            DestroyMtpTransferTask(node->task);
            free(node);
        }
    }

    /* 从mcastSendTaskQueue移除匹配的任务（兼容） */
    LIST_FOR_EACH_SAFE(pos, tmp, &mcastGroup->mcastSendTaskQueue) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->session == session) {
            ListRemoveNode(&node->list);
            mcastGroup->mcastSendTaskQueueSize--;
            /* task已经在上面释放了，这里只释放node */
        }
    }

    /* 如果ActiveList变空，从PendingList补充，或重置hasCurrentHash */
    if (ListIsEmpty(&mcastGroup->mcastActiveTaskList)) {
        McastFillActiveFromPending(mcastGroup);
        if (mcastGroup->mcastActiveTaskListSize > 0) {
            pthread_cond_signal(&mcastGroup->mcastSendTaskQueueCond);
        } else {
            mcastGroup->hasCurrentHash = 0;
        }
    }

    pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
}

/* ==================== 组播发送线程实现 ==================== */
#define MCAST_SEND_THREAD_NAME "dfile_mcast_send"

/* 初始化任务的 packet bitmap，返回 NSTACKX_EOK 成功 */
static int32_t McastInitTaskPacketBitmaps(MtpTransferTask *task)
{
    for (int i = 0; i < MCAST_N_BLOCK; i++) {
        task->packetBitmap[i] = (uint8_t *)calloc(MCAST_PACKET_BITMAP_SIZE, sizeof(uint8_t));
        if (task->packetBitmap[i] == NULL) {
            DFILE_LOGE(TAG, "packetBitmap calloc failed");
            DestroyAllPacketBitmaps(task);
            return NSTACKX_EFAILED;
        }
        (void)memset_s(task->packetBitmap[i], MCAST_PACKET_BITMAP_SIZE, 0, MCAST_PACKET_BITMAP_SIZE);
    }
    return NSTACKX_EOK;
}

static int32_t McastPushSendTask(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task)
{
    if (mcastGroup == NULL || task == NULL) {
        return NSTACKX_EINVAL;
    }
    if (task->totalBytes == 0) {
        DFILE_LOGI(TAG, "MCAST totalBytes is 0, no need to call mcast");
        return NSTACKX_EOK;
    }
    if (NSTACKX_ATOM_FETCH(&mcastGroup->mcastSendThreadRunning) == 0) {
        DFILE_LOGE(TAG, "MCAST failed: send thread not running");
        return NSTACKX_EINVAL;
    }
    McastSendTaskNode *node = calloc(1, sizeof(McastSendTaskNode));
    if (node == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: send task node malloc failed");
        return NSTACKX_ENOMEM;
    }
    task->mcastDone = 0;
    task->mcasting = 0;
    task->isMcastBaseTask = 0;
    node->task = task;
    node->session = task->mtpSession->dFileSession;
    task->fileHash = McastCalculateFileHash(task);
    task->StartGlobalBlockIndex = -1;
    task->EndGlobalBlockIndex = -1;

    /* 初始化 packet bitmap */
    if (McastInitTaskPacketBitmaps(task) != NSTACKX_EOK) {
        free(node);
        return NSTACKX_EFAILED;
    }
    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST send task queue lock failed");
        free(node);
        return NSTACKX_EFAILED;
    }
    /* 组播线程持有引用 */
    NSTACKX_ATOM_FETCH_INC(&task->refCnt);
    ListInsertTail(&mcastGroup->mcastSendTaskQueue, &node->list);
    mcastGroup->mcastSendTaskQueueSize++;
    // 组播任务入队出队 - 入队部分
    DFILE_LOGI(TAG, "MCAST enqueue task: sid=%u transId=%u refCnt=%d qsize=%d hash=%u",
        node->session->sessionId, task->dFileTrans->transId, task->refCnt,
        g_multicastGroup.mcastSendTaskQueueSize, task->fileHash);
    if (mcastGroup->mcastSendTaskQueueSize == 1) {
        g_multicastGroup.currentFileHash = task->fileHash;
    }
    DFILE_LOGI(TAG, "McastPushSendTask: sid=%u transId=%u refCnt=%d qsize=%d hash=%u",
        node->session->sessionId, task->dFileTrans->transId, task->refCnt,
        g_multicastGroup.mcastSendTaskQueueSize, task->fileHash);
    if (pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST send task queue unlock failed");
        return NSTACKX_EFAILED;  /* node已入队列，由队列清理时释放 */
    }

    (void)pthread_cond_signal(&mcastGroup->mcastSendTaskQueueCond);
    DFILE_LOGD(TAG, "MCAST push send task, transId=%u", task->dFileTrans->transId);
    return NSTACKX_EOK;
}

/* 等待任务队列有可用任务 */
static int McastWaitForTask(struct DFileMultiCastGroup *mcastGroup)
{
    if (pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: send task queue lock failed in proc");
        return NSTACKX_EFAILED;
    }

    while (NSTACKX_ATOM_FETCH(&mcastGroup->mcastSendThreadRunning) != 0 &&
           (ListIsEmpty(&mcastGroup->mcastSendTaskQueue) ||
           mcastGroup->mcastSendTaskQueueSize < 2 ||
           !McastShouldUseMulticast(mcastGroup))) {
        DFILE_LOGI(TAG, "MCAST start to wait mcastSendTaskQueueCond, qsize=%llu",
            mcastGroup->mcastSendTaskQueueSize);
        pthread_cond_wait(&mcastGroup->mcastSendTaskQueueCond, &mcastGroup->mcastSendTaskQueueLock);
        DFILE_LOGI(TAG, "MCAST wait mcastSendTaskQueueCond done, qsize=%llu",
            mcastGroup->mcastSendTaskQueueSize);
    }

    if (NSTACKX_ATOM_FETCH(&mcastGroup->mcastSendThreadRunning) == 0) {
        (void)pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
        DFILE_LOGE(TAG, "MCAST failed: send thread not running, exit McastWaitForTask");
        return NSTACKX_EFAILED;
    }

    if (pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: send task queue unlock failed in proc");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

/* 等待任务进入组播状态 */
static int McastWaitTaskMcasting(MtpTransferTask *task)
{
    while (!task->mcasting) {
        /* 检查任务是否已完成 */
        if (task->bytesTransferred >= task->totalBytes) {
            DFILE_LOGI(TAG, "mcast send thread processing task, already done sent sid %u, no need to mcast",
                task->mtpSession->dFileSession->sessionId);
            return NSTACKX_EFAILED;
        }

        if (NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning) == 0) {
            DFILE_LOGE(TAG, "MCAST failed: send thread stopped, sid=%u", task->mtpSession->dFileSession->sessionId);
            return NSTACKX_EFAILED;
        }
        if (MtpSessionCheckCloseFlag(task->mtpSession)) {
            DFILE_LOGE(TAG, "MCAST failed: baseTask session closed, sid=%u", task->mtpSession->dFileSession->sessionId);
            return NSTACKX_EFAILED;
        }
        usleep(MCAST_WAIT_FOR_MCASTING);
    }
    return NSTACKX_EOK;
}

/* 执行组播发送 */
static int32_t McastExecuteSend(MtpTransferTask *task)
{
    struct DFileMcastSendProgress *mcastSendProgress = &g_multicastGroup.mcastSendProgress;
    uint16_t sessionId = task->mtpSession->dFileSession->sessionId;
    int ret = NSTACKX_EOK;
    while ((int64_t)mcastSendProgress->curProcessIndex - 1 > task->EndGlobalBlockIndex) {
        if (task->bytesTransferred >= task->totalBytes) {
            DFILE_LOGI(TAG, "mcast send thread processing task, already done sent sid %u, no need to mcast",
                task->mtpSession->dFileSession->sessionId);
            return NSTACKX_EOK;
        }
        if (MtpSessionCheckCloseFlag(task->mtpSession)) {
            DFILE_LOGE(TAG, "sid %u session closed when wait for statemachine refresh, break", sessionId);
            return NSTACKX_EFAILED;
        }
        pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
        pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
        DFILE_LOGI(TAG, "MCAST sid %u wait for statemachine refresh, MCAST curProcessIndex %u EndGlobalBlockIndex %d",
            sessionId, mcastSendProgress->curProcessIndex, task->EndGlobalBlockIndex);
        usleep(MCAST_WAIT_RECV_SLEEP);
    }
    mcastSendProgress->initialSend = task->bytesTransferred;
    mcastSendProgress->curSend = 0;
    DFILE_LOGI(TAG, "sid %u success wait for statemachine refresh, mcast curProcessIndex %u EndGlobalBlockIndex %d",
        sessionId, mcastSendProgress->curProcessIndex, task->EndGlobalBlockIndex);
    int32_t mcastRet = MtpSendFileListAsMcastCluster(task);
    if (mcastRet != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MCAST failed: MtpSendFileListAsMcastCluster ret=%d, sid=%u transId=%u, fallback to unicast",
            mcastRet, sessionId, task->transId);
        task->mcastFallback = 1;
        pthread_mutex_lock(&mcastSendProgress->mcastNotifyLock);
        pthread_cond_broadcast(&mcastSendProgress->mcastNotifyCond);
        pthread_mutex_unlock(&mcastSendProgress->mcastNotifyLock);
        return NSTACKX_EFAILED;
    }
    if (mcastSendProgress->mcastNotifyFlag == MCAST_NOTIFY_TYPE_NBLOCK) {
        pthread_mutex_lock(&mcastSendProgress->rtxDoneLock);
        DFILE_LOGI(TAG, "MCAST rewait UNI... : MTP RtxdoneCnt %u queueSize %u sessionNum %u "
            "McastingTaskNum %u",
            mcastSendProgress->RtxdoneCnt,
            g_multicastGroup.mcastSendTaskQueueSize, g_multicastGroup.sessionNum,
            mcastSendProgress->tmpMcastingTaskNum);
        while (mcastSendProgress->RtxdoneCnt < mcastSendProgress->tmpMcastingTaskNum) {
            if (MtpSessionCheckCloseFlag(task->mtpSession)) {
                DFILE_LOGE(TAG, "sid %u session closed during mcast wait for RTXDONE1, break", sessionId);
                pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
                ret = NSTACKX_EFAILED;
                break;
            }
            DFILE_LOGI(TAG,
                "MCAST rewait UNI updated: sid %u MTP RtxdoneCnt %u queueSize %u sessionNum %u "
                "McastingTaskNum %u", sessionId,
                mcastSendProgress->RtxdoneCnt,
                g_multicastGroup.mcastSendTaskQueueSize, g_multicastGroup.sessionNum,
                mcastSendProgress->tmpMcastingTaskNum);
            pthread_cond_wait(&mcastSendProgress->rtxDoneCond, &mcastSendProgress->rtxDoneLock);
        }
        mcastSendProgress->RtxdoneCnt = 0;
        mcastSendProgress->tmpMcastingTaskNum = 0;
        pthread_mutex_unlock(&mcastSendProgress->rtxDoneLock);
        /* 新一轮开始：累加 initialSend，重置 curSend */
        mcastSendProgress->initialSend += mcastSendProgress->curSend;
        mcastSendProgress->curSend = 0;
        mcastSendProgress->StartGlobalBlockIndex = mcastSendProgress->curProcessIndex;
        DFILE_LOGI(TAG, "MCAST base task done, initialSend %llu curSend reset to 0 mcastNotifyFlag %u",
            mcastSendProgress->initialSend, mcastSendProgress->mcastNotifyFlag);
    }
    return ret;
}

/* 清理组播任务 */
static void McastCleanupTask(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task)
{
    // 组播任务transferTask销毁，有refCnt控制
    DFILE_LOGI(TAG, "MCAST transferTask destruction: sid=%u transId=%u refCnt=%d currentFileHash=%u",
        task->mtpSession->dFileSession->sessionId, task->transId, task->refCnt, mcastGroup->currentFileHash);
    DestroyMtpTransferTask(task);
    mcastGroup->mcastSendProgress.curSessionId = 0;
    g_multicastGroup.mcastSendProgress.initialSend = 0;
    pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastBatchLock);
    pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.mcastBatchDone);
    pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastBatchLock);
}

/* 重置组播进度管理模块的值 */
static void McastResetGroupProcessValues(void)
{
    g_multicastGroup.mcastBytesTransferredLastRecord = 0;
    g_multicastGroup.mcastBytesTransferred = 0;
    g_multicastGroup.mcastDurationTimeLastRecord = 0;
    g_multicastGroup.mcastDurationTime = 0;
}

// 遍历mcasttaskqueue上的task，找出StartGlobalBlockIndex最小，且文件列表hash相同的。0不计算在内
static MtpTransferTask *SearchNextMcastTaskNode(MtpTransferTask **taskToDestroy)
{
    List *pos = NULL;
    List *tmp = NULL;
    uint16_t curFileHash;
    McastSendTaskNode *node = NULL;
    MtpTransferTask *task = NULL;
    McastSendTaskNode *targetNode = NULL;
    bool found = false;
    int32_t startIndex = 0;
    uint16_t mcastTaskNum = 0;
    targetNode = (McastSendTaskNode *)ListGetFront(&g_multicastGroup.mcastSendTaskQueue);
    curFileHash = targetNode->task->fileHash;
    LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastSendTaskQueue) {
        node = (McastSendTaskNode *)pos;
        task = node->task;
        if (curFileHash != task->fileHash) {
            DFILE_LOGI(TAG, "MCAST task hash change %u, current hash %u mcastnum %u",
                task->fileHash, curFileHash, mcastTaskNum);
            break;
        }
        mcastTaskNum++;
        if (task->StartGlobalBlockIndex >= 0) {
            if (!found || task->StartGlobalBlockIndex < startIndex) {
                found = true;
                startIndex = task->StartGlobalBlockIndex;
                targetNode = node;
            }
        }
    }
    ListRemoveNode(&targetNode->list);
    g_multicastGroup.mcastSendTaskQueueSize--;
    DFILE_LOGI(TAG, "MCAST dequeue task: sid=%u transId=%u qsize=%llu",
        ((McastSendTaskNode*)targetNode)->session->sessionId, ((McastSendTaskNode*)targetNode)->task->transId,
        g_multicastGroup.mcastSendTaskQueueSize);
    if (mcastTaskNum <= 1) { /* 后续没有节点与首个节点文件hash相同，将首个节点删除 */
        *taskToDestroy = targetNode->task;
        targetNode->task->mcastFallback = 1;
        free(targetNode);
        DFILE_LOGI(TAG, "task fallback for hash not matched");
        return NULL;
    }
    task = targetNode->task;
    free(targetNode);
    return task;
}

static void *McastSendThreadProc(void *arg)
{
    SetThreadName(MCAST_SEND_THREAD_NAME);
    uint8_t IsSameFileHash = 0;
    uint16_t lastFileHash = 0;
    uint16_t round = 0;
    struct DFileMultiCastGroup *mcastGroup = (struct DFileMultiCastGroup *)arg;

    if (mcastGroup == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: mcastGroup is NULL");
        return NULL;
    }

    DFILE_LOGI(TAG, "MCAST send thread start");
    NSTACKX_ATOM_SET(&mcastGroup->mcastSendThreadRunning, 1);

    while (NSTACKX_ATOM_FETCH(&mcastGroup->mcastSendThreadRunning) != 0) {
        MtpTransferTask *task = NULL;
        MtpTransferTask *taskToDestroy = NULL;
        /* 等待任务队列有可用任务 */
        if (McastWaitForTask(mcastGroup) != NSTACKX_EOK) {
            break;
        }
        pthread_mutex_lock(&mcastGroup->mcastSendTaskQueueLock);
        if (ListIsEmpty(&g_multicastGroup.mcastSendTaskQueue)) {
            pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
            break;
        }
        task = SearchNextMcastTaskNode(&taskToDestroy);
        if (task == NULL) {
            pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);
            DestroyMtpTransferTask(taskToDestroy);
            continue;
        }
        mcastGroup->mcastSendProgress.curSessionId = task->mtpSession->dFileSession->sessionId;
        /* pop后立刻设置curSessionId，让其他session能看到McastRunning=true从而加入组播 */
        mcastGroup->currentFileHash = task->fileHash;
        pthread_mutex_unlock(&mcastGroup->mcastSendTaskQueueLock);

        task->isMcastBaseTask = 1;
        IsSameFileHash = (lastFileHash == task->fileHash);
        round++;
        /* 初始化进度（filehash变化时） */
        if (!IsSameFileHash) {
            mcastGroup->mcastSendProgress.StartGlobalBlockIndex = 0;
            mcastGroup->mcastSendProgress.EndGlobalBlockIndex = 0;
            if (InitMcastProgress(mcastGroup, task) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "MCAST failed: InitMcastProgress failed");
                task->mcastFallback = 1;
                McastCleanupTask(mcastGroup, task);
                continue;
            }
        }

        /* 设置任务进度 */
        lastFileHash = task->fileHash;

        /* 打印选取的基准任务和轮次信息 */
        DFILE_LOGI(TAG, "MCAST select base task: round=%u sid=%u transId=%u fileHash=%u IsSameFileHash %u "
            "StartGlobalBlockIndex %d EndGlobalBlockIndex %d",
            round, task->mtpSession->dFileSession->sessionId, task->transId, task->fileHash,
            IsSameFileHash, task->StartGlobalBlockIndex, task->EndGlobalBlockIndex);

        /* 等待任务进入组播状态 */
        if (McastWaitTaskMcasting(task) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "McastWaitTaskMcasting failed");
            McastCleanupTask(mcastGroup, task);
            continue;
        }

        DFILE_LOGI(TAG, "MCAST send thread processing task, initialSend %llu currentFileHash %u",
            g_multicastGroup.mcastSendProgress.initialSend, mcastGroup->currentFileHash);

        /* 执行组播发送 */
        McastExecuteSend(task);
        /* 清理任务 */
        McastCleanupTask(mcastGroup, task);
    }

    // 整体组播速率打印
    if (g_multicastGroup.mcastDurationTime > 0) {
        uint32_t mcastTotalRate = g_multicastGroup.mcastBytesTransferred / BYTES_PER_MEBIBYTE * MILLIS_PER_SECOND /
        g_multicastGroup.mcastDurationTime;
        DFILE_LOGI(TAG, "MCAST mcastThread total send rate: byte %llu time %llu rate %u MB/s",
            g_multicastGroup.mcastBytesTransferred, g_multicastGroup.mcastDurationTime, mcastTotalRate);
        McastResetGroupProcessValues();
    }

    DFILE_LOGI(TAG, "MCAST send thread exit");
    return NULL;
}

static void McastSendThreadDestroy(void)
{
    DFILE_LOGI(TAG, "start to destroyed MCAST send thread");
    if (NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastSendThreadRunning) != 0) {
        NSTACKX_ATOM_SET(&g_multicastGroup.mcastSendThreadRunning, 0);
        /* 唤醒可能在pthread_cond_wait中阻塞的发送线程 */
        (void)pthread_mutex_lock(&g_multicastGroup.mcastSendTaskQueueLock);
        (void)pthread_cond_signal(&g_multicastGroup.mcastSendTaskQueueCond);
        (void)pthread_mutex_unlock(&g_multicastGroup.mcastSendTaskQueueLock);
        (void)pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        (void)pthread_cond_signal(&g_multicastGroup.mcastSendProgress.rtxDoneCond);
        (void)pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
        if (g_multicastGroup.mcastSendThreadId != INVALID_TID) {
            PthreadJoin(g_multicastGroup.mcastSendThreadId, NULL);
            g_multicastGroup.mcastSendThreadId = INVALID_TID;
            DFILE_LOGI(TAG, "MCAST send thread joined");
        }
    }
    if (!g_multicastGroup.sendThreadInited) {
        DFILE_LOGI(TAG, "MCAST send thread not init, no need to clean");
        return;
    }

    DFILE_LOGI(TAG, "lock mcastSendTaskQueueLock");
    if (PthreadMutexLock(&g_multicastGroup.mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "mcast send task queue lock failed in destroy");
        return;
    }

    List *pos = NULL;
    List *tmp = NULL;

    /* 清理ActiveTaskList */
    DFILE_LOGI(TAG, "start to free ActiveTaskList");
    if (g_multicastGroup.mcastActiveTaskListSize > 0) {
        LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastActiveTaskList) {
            McastSendTaskNode *node = (McastSendTaskNode *)pos;
            ListRemoveNode(&node->list);
            DestroyMtpTransferTask(node->task);
            free(node);
            g_multicastGroup.mcastActiveTaskListSize--;
        }
    }

    /* 清理PendingTaskList */
    DFILE_LOGI(TAG, "start to free PendingTaskList");
    if (g_multicastGroup.mcastPendingTaskListSize > 0) {
        LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastPendingTaskList) {
            McastSendTaskNode *node = (McastSendTaskNode *)pos;
            ListRemoveNode(&node->list);
            DestroyMtpTransferTask(node->task);
            free(node);
            g_multicastGroup.mcastPendingTaskListSize--;
        }
    }

    /* 清理mcastSendTaskQueue（兼容） */
    DFILE_LOGI(TAG, "start to free mcastSendTaskQueueSize");
    if (g_multicastGroup.mcastSendTaskQueueSize > 0) {
        LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastSendTaskQueue) {
            McastSendTaskNode *node = (McastSendTaskNode *)pos;
            ListRemoveNode(&node->list);
            /* task可能已经在上面的链表中释放了，跳过 */
            free(node);
            g_multicastGroup.mcastSendTaskQueueSize--;
        }
    }

    g_multicastGroup.mcastActiveTaskListSize = 0;
    g_multicastGroup.mcastPendingTaskListSize = 0;
    g_multicastGroup.mcastSendTaskQueueSize = 0;
    g_multicastGroup.hasCurrentHash = 0;
    g_multicastGroup.currentFileHash = 0;

    DFILE_LOGI(TAG, "unlock mcastSendTaskQueueLock");
    if (PthreadMutexUnlock(&g_multicastGroup.mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST send task queue unlock failed in destroy");
    }

    DFILE_LOGI(TAG, "destroy lock and cond");
    (void)PthreadMutexDestroy(&g_multicastGroup.mcastSendTaskQueueLock);
    (void)pthread_cond_destroy(&g_multicastGroup.mcastSendTaskQueueCond);
    (void)PthreadMutexDestroy(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
    (void)pthread_cond_destroy(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
    g_multicastGroup.sendThreadInited = NSTACKX_FALSE;
    DFILE_LOGI(TAG, "MCAST send thread destroyed");
}

static void McastRecvThreadDestroy(void)
{
    DFILE_LOGI(TAG, "start to destroyed MCAST recv thread");
    if (NSTACKX_ATOM_FETCH(&g_multicastGroup.mcastRecvThreadRunning) != 0) {
        NSTACKX_ATOM_SET(&g_multicastGroup.mcastRecvThreadRunning, 0);
        if (g_multicastGroup.mcastRecvThreadId != INVALID_TID) {
            PthreadJoin(g_multicastGroup.mcastRecvThreadId, NULL);
            g_multicastGroup.mcastRecvThreadId = INVALID_TID;
            DFILE_LOGI(TAG, "MCAST recv thread joined");
        }
    }
    if (!g_multicastGroup.recvThreadInited) {
        DFILE_LOGI(TAG, "MCAST recv thread not init, no need to clean");
        return;
    }

    DFILE_LOGI(TAG, "lock mcastRecvTaskQueueLock");
    if (PthreadMutexLock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "mcast recv task queue lock failed in destroy");
        return;
    }

    DFILE_LOGI(TAG, "free mcastRecvTaskQueue");
    if (g_multicastGroup.mcastRecvTaskQueueSize > 0) {
        List *pos = NULL;
        List *tmp = NULL;
        LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastRecvTaskQueue) {
            MtpTransferTask *mtpRecvTask = (MtpTransferTask *)pos;
            ListRemoveNode(&mtpRecvTask->list);
            /* 释放task引用 */
            DestroyMtpTransferTask(mtpRecvTask);
            g_multicastGroup.mcastRecvTaskQueueSize--;
        }
        g_multicastGroup.mcastRecvTaskQueueSize = 0;
    }

    DFILE_LOGI(TAG, "unlock mcastRecvTaskQueueLock");
    if (PthreadMutexUnlock(&g_multicastGroup.mcastRecvTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST recv task queue unlock failed in destroy");
    }

    DFILE_LOGI(TAG, "destroy lock");
    (void)PthreadMutexDestroy(&g_multicastGroup.mcastRecvTaskQueueLock);
    (void)SemDestroy(&g_multicastGroup.mcastRecvTaskQueueWait);
    g_multicastGroup.recvThreadInited = NSTACKX_FALSE;
    DFILE_LOGI(TAG, "MCAST recv thread resource destroyed");
}

static void McastGroupDestroy(void)
{
    DFILE_LOGI(TAG, "MCAST start to destroy MCAST group and variables");
    if (PthreadMutexLock(&g_multicastGroupCreateLock) != 0) {
        DFILE_LOGE(TAG, "mcastCreate mutex lock failed");
        return;
    }
    /* 假如此处又有新的session加入组播组，需要重新判断sessionchain是否为空 */
    if (PthreadMutexLock(&g_multicastGroupSessionChainLock) != 0) {
        DFILE_LOGE(TAG, "sessionChain mutex lock failed");
        (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
        return;
    }
    if (!ListIsEmpty(&g_multicastGroup.sessionChain)) {
        DFILE_LOGI(TAG, "Mcast group session chain is not empty");
        (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
        (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
        return;
    }
    (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
    McastSendThreadDestroy();
    McastRecvThreadDestroy();
    DeInitMcastCryptPara();
    CloseMtpSocket((MtpSocket*)g_multicastGroup.mtpMcastSocket);
    g_multicastGroup.mtpMcastSocket = NULL;
    g_multicastGroup.grabFlag = 0;
    (void)PthreadMutexUnlock(&g_multicastGroupCreateLock);
    DFILE_LOGI(TAG, "MCAST group destroyed");
}

void McastRemoveTransferTask(MtpTransferTask *task)
{
    if (PthreadMutexLock(&g_multicastGroup.mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST failed: task queue lock failed in remove session tasks");
        return;
    }

    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastSendTaskQueue) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->task == task) {
            ListRemoveNode(&node->list);
            g_multicastGroup.mcastSendTaskQueueSize--;
            DFILE_LOGI(TAG, "MCAST remove mcast task for session %u", node->session->sessionId);
            DestroyMtpTransferTask(task);
            free(node);
        }
    }
    (void)PthreadMutexUnlock(&g_multicastGroup.mcastSendTaskQueueLock);
}

#define MCAST_SESSION_WAIT_TIMEOUT_SEC 5  /* 5秒超时 */
void McastRemoveSession(DFileSession *session)
{
    if (session == NULL) {
        DFILE_LOGI(TAG, "session is NULL");
        return;
    }
    if (PthreadMutexLock(&g_multicastGroupSessionChainLock) != 0) {
        DFILE_LOGE(TAG, "MCAST sessionChainLock failed");
        return;
    }
    if (session->isJoinMultiGroup == 0) {
        DFILE_LOGE(TAG, "sid %u already leave multigroup", session->sessionId);
        (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
        return;
    }
    g_multicastGroup.sessionNum--;
    ListRemoveNode(&session->list);
    // 加入组播组、退出组播组 - 退出部分
    session->isJoinMultiGroup = 0;
    DFILE_LOGI(TAG, "remove session from multicastgroup, sessionId:%u, sessionType:%hu, groupId:%u, session cnt:%d",
        session->sessionId, session->sessionType, session->multicastGroupId, g_multicastGroup.sessionNum);

    /* 当sessionNum减少时，唤醒组播发送线程检查是否需要退出组播模式 */
    if (g_multicastGroup.sendThreadInited) {
        (void)pthread_mutex_lock(&g_multicastGroup.mcastSendTaskQueueLock);
        (void)pthread_cond_signal(&g_multicastGroup.mcastSendTaskQueueCond);
        (void)pthread_mutex_unlock(&g_multicastGroup.mcastSendTaskQueueLock);
        DFILE_LOGI(TAG, "signal MCAST send thread to check conditions");
    }

    /* 同时唤醒等待重传状态机中的线程 */
    (void)pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);
    (void)pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.mcastNotifyCond);
    (void)pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.mcastNotifyLock);

    /* 同时唤醒组播线程重传等待状态，使得组播线程感知基准session退出 */
    (void)pthread_mutex_lock(&g_multicastGroup.mcastSendProgress.rtxDoneLock);
    (void)pthread_cond_broadcast(&g_multicastGroup.mcastSendProgress.rtxDoneCond);
    (void)pthread_mutex_unlock(&g_multicastGroup.mcastSendProgress.rtxDoneLock);

    if (ListIsEmpty(&g_multicastGroup.sessionChain)) {
        DFILE_LOGI(TAG, "session chain is empty, start destory MCAST group");
        /* 先解锁再销毁，避免销毁后访问锁 */
        (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
        if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
            RemoveServerFromMulcastClient(session);
        }
        McastGroupDestroy();
        return;
    }
    // 对于client来讲，remove一个session，可能还有别的session
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        RemoveServerFromMulcastClient(session);
    }
    (void)PthreadMutexUnlock(&g_multicastGroupSessionChainLock);
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        return;
    }

    /* 等待当前组播任务结束，添加超时机制 */
    struct timespec waitStartTime;
    clock_gettime(CLOCK_MONOTONIC, &waitStartTime);
    DFILE_LOGI(TAG, "enter wait for mcast sid %u end timeout", session->sessionId);
    while (g_multicastGroup.mcastSendProgress.curSessionId == session->sessionId) {
        /* 检查超时 */
        struct timespec currentTime;
        clock_gettime(CLOCK_MONOTONIC, &currentTime);
        if (currentTime.tv_sec - waitStartTime.tv_sec >= MCAST_SESSION_WAIT_TIMEOUT_SEC) {
            DFILE_LOGE(TAG, "leave wait for mcast sid %u end timeout", session->sessionId);
            break;
        }
        usleep(MCAST_WAIT_FOR_END);
        DFILE_LOGW(TAG, "waiting till MCAST sid %u end", session->sessionId);
    }
    if (PthreadMutexLock(&g_multicastGroup.mcastSendTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "MCAST send task queue lock failed in remove session tasks");
        return;
    }

    if (g_multicastGroup.mcastSendTaskQueueSize == 0) {
        DFILE_LOGI(TAG, "MCAST send task queue is empty, no need to clean");
        (void)PthreadMutexUnlock(&g_multicastGroup.mcastSendTaskQueueLock);
        return;
    }
    DFILE_LOGI(TAG, "MCAST send task queue size:%u", g_multicastGroup.mcastSendTaskQueueSize);
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &g_multicastGroup.mcastSendTaskQueue) {
        McastSendTaskNode *node = (McastSendTaskNode *)pos;
        if (node->session == session) {
            ListRemoveNode(&node->list);
            g_multicastGroup.mcastSendTaskQueueSize--;
            DFILE_LOGI(TAG, "remove MCAST task for session %u", session->sessionId);
            free(node);
        }
    }
    (void)PthreadMutexUnlock(&g_multicastGroup.mcastSendTaskQueueLock);
}

#endif  /* DFILE_ADAPT_MTP */
