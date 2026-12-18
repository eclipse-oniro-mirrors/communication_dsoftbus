/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#include "securec.h"
#include "nstackx_error.h"
#include "nstackx_util.h"
#include "nstackx_log.h"
#include "nstackx_epoll.h"
#include "nstackx_dfile_mtp_event.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_frame.h"
#include "nstackx_dfile_mtp_dpa.h"

#define TAG "nStackXDFileDPA"
#define DFILE_MTP_DPA_THREAD_NAME "dfile_mtp_dpa"

#ifndef MSG_SENDPAGE_NOPOLICY
#define MSG_SENDPAGE_NOPOLICY 0x10000
#endif /* MSG_SENDPAGE_NOPOLICY */

int AddDpaSocketToEpoll(EpollDesc epollFd, DpaSocket *sock, mtpEpollTaskType type, __poll_t events)
{
    if (sock->socket == NULL) {
        DFILE_LOGE(TAG, "invalid sock");
        return NSTACKX_EFAILED;
    }

    if (sock->socket->sockfd == INVALID_SOCKET) {
        DFILE_LOGE(TAG, "socket fd is invalid");
        return NSTACKX_EFAILED;
    }

    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed");
        return NSTACKX_EFAILED;
    }
    sock->sockTask = mtpSockTask;
    struct epoll_event ev;
    mtpSockTask->type = type;
    mtpSockTask->sockId = sock->sockId;
    ev.data.ptr = (void *)mtpSockTask;
    ev.events = events;
    DFILE_LOGI(TAG, "epoll type is %d, epollFd: %d, sockfd: %d",
        mtpSockTask->type, epollFd, sock->socket->sockfd);

    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, sock->socket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Failed to add socket to epoll, fd: %d, errno: %d", sock->socket->sockfd, errno);
        free(mtpSockTask);
        return NSTACKX_EFAILED; /* mtpSockTask will free when close fd, no need free here */
    }

    DFILE_LOGI(TAG, "dpa Socket added to epoll successfully, fd: %d", sock->socket->sockfd);
    return NSTACKX_EOK;
}

static void WriteFileCtxToDpa(MtpFileCtx *curMtpFileCtx, UdxFileCtx *curToDpaCtx)
{
    curToDpaCtx->fd = curMtpFileCtx->fd;
    curToDpaCtx->fileSize = (int64_t)curMtpFileCtx->fileListEntry.fileSize;
    curToDpaCtx->fileId = curMtpFileCtx->fileListEntry.fileId;
}

static int32_t GetMtpFileCtxFromPipe(MtpSession *mtpSession, MtpFileCtx **ctx)
{
    PthreadMutexLock(&mtpSession->dpaCtx->lock);
    if (mtpSession->dpaCtx->transInfo.curTransferTask->hasSentFileNum ==
        mtpSession->dpaCtx->transInfo.curTransferTask->fileNum) {
        mtpSession->dpaCtx->state = DPA_TRANS_SEND_SCHEDULE_FINISH;
        PthreadMutexUnlock(&mtpSession->dpaCtx->lock);
        return NSTACKX_EOK;
    }
    MtpFileCtx tmpFileCtx;
    (void)memset_s(&tmpFileCtx, sizeof(MtpFileCtx), 0, sizeof(MtpFileCtx));
    if (ReadMtpFileCtxFromPipe(mtpSession, &tmpFileCtx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "client read mintp file ctx failed!");
        PthreadMutexUnlock(&mtpSession->dpaCtx->lock);
        return NSTACKX_EFAILED;
    }
    if (CheckInvalidFd(mtpSession, &tmpFileCtx)) {
        DFILE_LOGE(TAG, "client pipe get file fd is wrong");
        PthreadMutexUnlock(&mtpSession->dpaCtx->lock);
        return NSTACKX_EFAILED;
    }
    uint32_t fileId = tmpFileCtx.fileListEntry.fileId;
    if (fileId < 1 || fileId > mtpSession->dpaCtx->transInfo.curTransferTask->fileNum) {
        DFILE_LOGE(TAG, "invalid fileId %u, filenum is %u",
            fileId, mtpSession->dpaCtx->transInfo.curTransferTask->fileNum);
        PthreadMutexUnlock(&mtpSession->dpaCtx->lock);
        return NSTACKX_EFAILED;
    }
    MtpFileCtx *curMtpFileCtx = &mtpSession->dpaCtx->transInfo.fileCtxArr->mtpFileCtxArray[fileId - 1];
    (void)memcpy_s(curMtpFileCtx, sizeof(MtpFileCtx), &tmpFileCtx, sizeof(MtpFileCtx));
    mtpSession->dpaCtx->transInfo.curTransferTask->fdList[fileId - 1] = curMtpFileCtx->fd;
    mtpSession->dpaCtx->transInfo.curTransferTask->mtpFileIdList[fileId - 1] = curMtpFileCtx->mtpFileId;
    mtpSession->dpaCtx->transInfo.curTransferTask->hasSentFileNum++;
    InitMtpMpSendFileCtx(curMtpFileCtx, mtpSession->dpaCtx->transInfo.curTransferTask);
    PthreadMutexUnlock(&mtpSession->dpaCtx->lock);
    if (curMtpFileCtx->fileListEntry.fileSize == 0) {
        return NSTACKX_EAGAIN;
    }
    *ctx = curMtpFileCtx;
    return NSTACKX_EOK;
}

static int32_t MtpDpaScheduleFiles(MtpSession *mtpSession, UdxFileCtxList *dpaList, bool localDpa)
{
    if (mtpSession->dpaCtx->state == DPA_TRANS_SEND_EAGAIN) {
        DFILE_LOGD(TAG, "file ctx retry, no need schedule new file ctx");
        return NSTACKX_EOK;
    }
    DFILE_LOGI(TAG, "mtp dpa schedule files");
    uint32_t cnt = 0;
    uint64_t totalSize = 0;
    uint8_t *buffer = mtpSession->dpaCtx->frameBuff;
    (void)memset_s(buffer, mtpSession->maxFrameSize, 0, mtpSession->maxFrameSize);
    MtpDpaFileListFrame *frame = (MtpDpaFileListFrame *)buffer;
    size_t leftLen = mtpSession->maxFrameSize - (sizeof(uint16_t) + DFILE_FRAME_HEADER_LEN);
    uint32_t maxFileNum = (uint32_t)(leftLen / sizeof(uint16_t));
    uint16_t payloadLength;
    int32_t ret = NSTACKX_EAGAIN;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        MtpFileCtx *curMtpFileCtx = NULL;
        do {
            // this loop only execute for empty file
            ret = GetMtpFileCtxFromPipe(mtpSession, &curMtpFileCtx);
        } while (ret == NSTACKX_EAGAIN);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get file ctx failed");
            return ret;
        } else if (ret == NSTACKX_EOK && curMtpFileCtx == NULL) {
            DFILE_LOGI(TAG, "no more mtp file ctx");
            break; // all file has sent
        }
        frame->fileIdList[cnt] = htons(curMtpFileCtx->fileListEntry.fileId);
        if (localDpa) {
            if (ioctl(curMtpFileCtx->fd, HMFS_IOC_CDFS_BEFORE_SEND) != 0) {
                DFILE_LOGW(TAG, "not support this file, fd is %d", curMtpFileCtx->fd);
                ListInsertTail(&mtpSession->dpaCtx->retranFileList, &curMtpFileCtx->node);
                continue;
            }
            UdxFileCtx *curToDpaCtx = &dpaList->fileList[cnt++];
            dpaList->num++;
            WriteFileCtxToDpa(curMtpFileCtx, curToDpaCtx);
            ListInsertTail(&mtpSession->dpaCtx->unAckFileList, &curMtpFileCtx->node);
        } else {
            ListInsertTail(&mtpSession->dpaCtx->unSentFileList, &curMtpFileCtx->node);
            mtpSession->dpaCtx->unSentFileNum++;
            cnt++;
        }
        totalSize += curMtpFileCtx->fileListEntry.fileSize;
        // if only wifi link, post all file to dpa, else need schedule part of files
        if ((IsMultipathRunning(mtpSession) &&
            (totalSize >= mtpSession->dpaCtx->transInfo.curTransferTask->totalBytes / SCHEDULE_FILE_DIV_NUM)) ||
            cnt >= NSTACKX_MIN(maxFileNum, (uint32_t)MAX_SCHEDULE_FILE_NUM_PER_ROUND)) {
            break;
        }
    }
    if (cnt == 0) {
        return NSTACKX_EOK;
    }
    payloadLength = (uint16_t)(cnt * sizeof(uint16_t)) + sizeof(uint16_t);
    frame->header.type = NSTACKX_DFILE_MTP_DPA_FILE_LIST;
    frame->header.flag = 0;
    frame->header.length = htons(payloadLength);
    frame->fileNum = htons((uint16_t)cnt);
    int32_t sendRet = MtpSocketSend(mtpSession, mtpSession->dpaCtx->mtpDpaCtlSocket->sockfd, (uint8_t *)frame,
        (payloadLength + DFILE_FRAME_HEADER_LEN), mtpSession->msgSize);
    if (sendRet != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dpa send file list failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t DFileDpaHandleSendDataWithLocalDpa(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "DFileDpaHandleSendDataWithLocalDpa");
    pid_t pid = getpid();
    if (pid < 0) {
        DFILE_LOGE(TAG, "dfile use dpa get pid fail");
        return NSTACKX_EFAILED;
    }
    UdxFileCtxList *dpaList = (UdxFileCtxList *)calloc(1, sizeof(UdxFileCtxList));
    if (dpaList == NULL) {
        DFILE_LOGE(TAG, "calloc to dpa list failed");
        return NSTACKX_EFAILED;
    }
    dpaList->pid = pid;
    dpaList->transId = mtpSession->dpaCtx->transInfo.curTransferTask->transId;
    if (MtpDpaScheduleFiles(mtpSession, dpaList, true) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Fill dpa list failed");
        free(dpaList);
        return NSTACKX_EFAILED;
    }
    if (dpaList->num > 0) {
        DFILE_LOGI(TAG, "UdxDssSendFiles, pid %d trans id %d file num %d",
            dpaList->pid, dpaList->transId, dpaList->num);
        int32_t ret = UdxDssSendFiles(mtpSession->dFileSession->sessionId, dpaList, sizeof(UdxFileCtxList));
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "UdxDssSendFiles failed");
            free(dpaList);
            return NSTACKX_EFAILED;
        }
        mtpSession->dpaCtx->transInfo.hasScheduleCnt++;
        DFILE_LOGI(TAG, "UdxDssSendFiles succ, has schedule time is %d", mtpSession->dpaCtx->transInfo.hasScheduleCnt);
        if (mtpSession->dpaCtx->transInfo.hasScheduleCnt == MAX_CUR_HAS_SCHEDULE_CNT) {
            mtpSession->dpaCtx->state = DPA_TRANS_SEND_SCHEDULE_STOP;
        }
    }
    free(dpaList);
    return NSTACKX_EOK;
}

static uint64_t DpaGetMinFrameSize(uint64_t a, uint64_t b)
{
    return a < b ? a : b;
}

static int32_t DpaPrepareAndSendData(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx,
    uint16_t workSockId, uint64_t wantRead)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    Buffer *buffer = NULL;
    PthreadMutexLock(&mtpSession->dpaCtx->bufferQueueLock);
    LfQueueGetRear(&mtpSession->freeQueueBuffers[workSockId], &buffer);

    if (buffer == NULL) {
        DFILE_LOGD(TAG, "buffer null");
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        return NSTACKX_EAGAIN; 
    }

    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    int32_t readRet = pread64(mtpFileCtx->fd, fileLargeDataFrame->blockPayload, wantRead, mtpFileCtx->totalSend);
    int32_t ret = CheckReadValid(mtpTransferTask, mtpFileCtx, readRet);
    if (ret != NSTACKX_EOK) {
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        return ret;
    }
    EncodeFileLargeDataFrame(mtpTransferTask, fileLargeDataFrame, mtpFileCtx,
        mtpFileCtx->fileListEntry.fileId, readRet);
    buffer->size = readRet + offsetof(FileLargeDataFrame, blockPayload);
    buffer->isDpaSocketData = true;
    LfQueueUpdateRear(&mtpSession->freeQueueBuffers[workSockId]);
    ret = MtpMpWriteDataPipe(mtpSession, workSockId, (uint8_t)buffer->bufferId);
    if (ret != NSTACKX_EOK) {
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        return NSTACKX_EFAILED;
    }
    PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
    return NSTACKX_EOK;
}

#define DSS_MAX_SEND_LEN (1024 * 172 + 22)
static int32_t DpaProcessFileList(MtpSession *mtpSession)
{
    uint32_t unSentFile = mtpSession->dpaCtx->unSentFileNum;
    uint32_t fileNum = mtpSession->dpaCtx->retryCtx.isFileCtxRetry ? (unSentFile + 1) : unSentFile;
    if (fileNum == 0) {
        return NSTACKX_EOK;
    }
    for (uint32_t i = 0; i < fileNum; i++) {
        MtpFileCtx *curMtpFileCtx = NULL;
        if (mtpSession->dpaCtx->retryCtx.isFileCtxRetry) {
            curMtpFileCtx = mtpSession->dpaCtx->retryCtx.lastFileCtx;
            mtpSession->dpaCtx->retryCtx.isFileCtxRetry = false;
            mtpSession->dpaCtx->state = DPA_TRANS_SEND_SCHEDULE;
        } else {
            curMtpFileCtx = (MtpFileCtx *)ListPopFront(&mtpSession->dpaCtx->unSentFileList);
            mtpSession->dpaCtx->unSentFileNum--;
            ListInsertTail(&mtpSession->dpaCtx->unAckFileList, &curMtpFileCtx->node);
        }
        bool hasSetProcess = false;
        int32_t ret = NSTACKX_EFAILED;
        uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
        uint16_t sockId = mtpSession->dpaCtx->dpaSock.sockId;
        MtpTransferTask *mtpTransferTask = mtpSession->dpaCtx->transInfo.curTransferTask;
        do {
            uint64_t wantRead = DpaGetMinFrameSize(DSS_MAX_SEND_LEN - frameOffset, curMtpFileCtx->fileSendSize);
            if (wantRead == 0) {
                break;
            }
            ret = DpaPrepareAndSendData(mtpTransferTask, curMtpFileCtx, sockId, wantRead);
            if (ret != NSTACKX_EOK) {
                if (ret == NSTACKX_EAGAIN) {
                    mtpSession->dpaCtx->retryCtx.isFileCtxRetry = true;
                    mtpSession->dpaCtx->retryCtx.lastFileCtx = curMtpFileCtx;
                    mtpSession->dpaCtx->state = DPA_TRANS_SEND_EAGAIN;
                }
                return ret;
            }
            uint32_t blocksize = (DSS_MAX_SEND_LEN - frameOffset);
            uint64_t fileOffset = (uint64_t)curMtpFileCtx->blockIndex * blocksize;
            DFILE_LOGD(TAG, "SEND sockId: %d, fileid: %u, fd: %d, seq: %u, playloadlen: %llu,"
                "fileOffset: %llu, filesize: %llu",
                sockId, curMtpFileCtx->fileListEntry.fileId, curMtpFileCtx->fd, curMtpFileCtx->blockIndex, wantRead,
                fileOffset, curMtpFileCtx->fileListEntry.fileSize);

            curMtpFileCtx->totalSend += (uint64_t)wantRead;
            curMtpFileCtx->fileSendSize -= (uint64_t)wantRead;
            curMtpFileCtx->blockIndex++;
            if (!hasSetProcess && curMtpFileCtx->totalSend > 0) {
                FileListSetFileSendProcessing(curMtpFileCtx->dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
                hasSetProcess = true;
            }
            if (PthreadMutexLock(&mtpTransferTask->lock) != 0) {
                DFILE_LOGE(TAG, "lock failed");
                return NSTACKX_EFAILED;
            }
            mtpTransferTask->bytesTransferred += (uint64_t)wantRead;
            mtpTransferTask->intervalSendCount++;
            MtpRefreshBytesTransferred(mtpTransferTask,
                mtpTransferTask->bytesTransferred, (uint64_t)wantRead, (int16_t)sockId);
            PthreadMutexUnlock(&mtpTransferTask->lock);
        } while (!MtpSessionCheckCloseFlag(mtpSession) &&
            (uint64_t)curMtpFileCtx->totalSend < curMtpFileCtx->fileListEntry.fileSize);
    }
    return NSTACKX_EOK;
}

static int32_t DFileDpaHandleSendDataWithoutLocalDpa(MtpSession *mtpSession)
{
    if (MtpDpaScheduleFiles(mtpSession, NULL, false) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "schedule files without dpa failed");
        return NSTACKX_EFAILED;
    }
    return DpaProcessFileList(mtpSession);
}

static int32_t DFileDpaHandleSendData(MtpSession *mtpSession)
{
    DpaTransState state = mtpSession->dpaCtx->state;
    if (state == DPA_TRANS_SEND_DONE || state == DPA_TRANS_SEND_SCHEDULE_FINISH ||
        state == DPA_TRANS_SEND_SCHEDULE_STOP || state == DPA_TRANS_ERROR ||
        state == DPA_TRANS_DESTROY) {
        return NSTACKX_EOK;
    }
    if (mtpSession->dpaCtx->transInfo.curTransferTask == NULL) {
        return NSTACKX_EOK;
    }
    if (mtpSession->localUseDpa) {
        return DFileDpaHandleSendDataWithLocalDpa(mtpSession);
    } else {
        return DFileDpaHandleSendDataWithoutLocalDpa(mtpSession);
    }
}

static int32_t MtpDpaJudgeSendState(MtpSession *mtpSession, int32_t *timeout, bool *exit)
{
    switch (mtpSession->dpaCtx->state) {
        case DPA_TRANS_SEND_SCHEDULE_FINISH:
            if (ListIsEmpty(&mtpSession->dpaCtx->unAckFileList) &&
                mtpSession->dpaCtx->transInfo.hasScheduleCnt == 0) {
                mtpSession->dpaCtx->state = DPA_TRANS_SEND_DONE;
                return NSTACKX_EOK;
            }
            *timeout = -1;
            break;
        case DPA_TRANS_SEND_SCHEDULE_STOP:
            *timeout = -1;
            break;
        case DPA_TRANS_SEND_SCHEDULE:
        case DPA_TRANS_SEND_EAGAIN:
            *timeout = 0;
            break;
        case DPA_TRANS_SEND_DONE:
            // DPA finish send all files
            return NSTACKX_EOK;
        case DPA_TRANS_ERROR:
            return NSTACKX_EFAILED;
        case DPA_TRANS_DESTROY:
            *exit = true;
            return NSTACKX_EOK;
        default:
            break;
    }
    return NSTACKX_EAGAIN;
}

typedef struct {
    MtpSession *mtpSession;
    int32_t errCode;
} FileSizeChangeCtx;

static void NotifyTransferFileSizeChangeErr(void *arg)
{
    DFILE_LOGI(TAG, "NotifyTransferFileSizeChangeErr");
    FileSizeChangeCtx *ctx = (FileSizeChangeCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    mtpSession->dpaCtx->dpaSendDone = true;
    mtpSession->dpaCtx->isDpaError = true;
    mtpSession->dpaCtx->errCode = ctx->errCode;
    free(ctx);
}

static void UpdateUnackList(MtpSession *mtpSession, MtpDpaFileAckFrame *ackFrame)
{
    // fileId are increasing, all files with fileid less than ack fileid has been received
    uint16_t fileId = ntohs(ackFrame->fileId);
    DFILE_LOGI(TAG, "UpdateUnackList, file Id is %u", fileId);
    bool error = ackFrame->type == MTP_DPA_FILE_ERROR ? true : false;
    bool fileSizeChange = false;
    int32_t errCode = 0;
    MtpFileCtx *ctx = NULL;
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mtpSession->dpaCtx->unAckFileList) {
        ctx = (MtpFileCtx *)pos;
        if (ctx->fileListEntry.fileId > fileId || (ctx->fileListEntry.fileId == fileId && error)) {
            break;
        }
        ListRemoveNode(&ctx->node);
        if (mtpSession->localUseDpa && (ioctl(ctx->fd, HMFS_IOC_CDFS_AFTER_SEND) != 0)) {
            DFILE_LOGW(TAG, "file id %d has been modified when transfer", ctx->fileListEntry.fileId);
        }
        int32_t ret = IsFileSizeChange(mtpSession->dpaCtx->transInfo.curTransferTask,
            ctx, ctx->fileListEntry.fileSize, true);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
            FileListSetFileSendFail(ctx->dFileTrans->fileList, ctx->fileListEntry.fileId);
            fileSizeChange = true;
            errCode = NSTACKX_FILE_SIZE_ERROR;
        }
    }
    if (fileSizeChange) {
        FileSizeChangeCtx *changeCtx = calloc(1, sizeof(FileSizeChangeCtx));
        if (changeCtx == NULL) {
            DFILE_LOGE(TAG, "calloc fileSizeChangeCtx failed");
            return;
        }
        changeCtx->errCode = errCode;
        changeCtx->mtpSession = mtpSession;
        if (MtpPostEvent(mtpSession->node, NotifyTransferFileSizeChangeErr, (void *)changeCtx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "notify transfer file size change failed");
            free(changeCtx);
        }
        mtpSession->dpaCtx->hasNotifyErr = true;
        DFILE_LOGI(TAG, "file size changed, set dpa state error");
        mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
        return;
    }
    if (error) {
        MtpFileCtx *errCtx = (MtpFileCtx *)ListPopFront(&mtpSession->dpaCtx->unAckFileList);
        if  (errCtx == NULL || errCtx->fileListEntry.fileId != fileId) {
            DFILE_LOGE(TAG, "invalid error file id %d", fileId);
            return;
        }
        ListInsertTail(&mtpSession->dpaCtx->retranFileList, &errCtx->node);
    }
    if (mtpSession->dpaCtx->state == DPA_TRANS_SEND_SCHEDULE_FINISH &&
        ListIsEmpty(&mtpSession->dpaCtx->unAckFileList) && mtpSession->dpaCtx->transInfo.hasScheduleCnt == 0) {
        mtpSession->dpaCtx->state = DPA_TRANS_SEND_DONE;
    }
}

static void NotifyTransferDpaFatalError(void *arg)
{
    DFILE_LOGI(TAG, "NotifyTransferDpaFatalError");
    MtpSession *mtpSession = (MtpSession *)arg;
    mtpSession->dpaCtx->dpaSendDone = true;
    mtpSession->dpaCtx->isDpaError = true;
    mtpSession->dpaCtx->errCode = NSTACKX_EFAILED;
}

static void HandleSenderMtpDpaFatalError(MtpSession *mtpSession)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mtpSession->dpaCtx->unAckFileList) {
        MtpFileCtx *ctx = (MtpFileCtx *)pos;
        ListRemoveNode(&ctx->node);
        ListInsertTail(&mtpSession->dpaCtx->retranFileList, &ctx->node);
    }
    mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
    if (MtpPostEvent(mtpSession->node, NotifyTransferDpaFatalError, mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "notify transfer dpa fatal error failed");
    }
}

typedef struct {
    MtpSession *mtpSession;
    uint32_t recvDoneFileNum;
} DpaRecvDoneCtx;

static void NotifyTransferDpaRecvError(void *arg)
{
    DFILE_LOGI(TAG, "NotifyTransferDpaRecvError");
    DpaRecvDoneCtx *ctx = (DpaRecvDoneCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    if (mtpSession->closeFlag) {
        free(ctx);
        return;
    }
    mtpSession->dpaCtx->transInfo.recvFileCtx->fileRecvNum += ctx->recvDoneFileNum;
    mtpSession->isDpaEnable = false;
    free(ctx);
}

static void ClearUnrecvFileList(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "HandleReceiveMtpDpaFatalError");
    MtpFileCtx *fileCtx = NULL;
    List *pos = NULL, *temp = NULL;
    LIST_FOR_EACH_SAFE(pos, temp, &mtpSession->dpaCtx->unRecvFileList) {
        fileCtx = (MtpFileCtx *)pos;
        (void)ioctl(fileCtx->fd, HMFS_IOC_CDFS_AFTER_RECV);
        ListRemoveNode(&fileCtx->node);
    }
    DFILE_LOGI(TAG, "ClearUnrecvFileList done");
}

static void HandleReceiveMtpDpaFatalError(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "HandleReceiveMtpDpaFatalError");
    ClearUnrecvFileList(mtpSession);
    DpaRecvDoneCtx *ctx = calloc(1, sizeof(DpaRecvDoneCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "calloc DpaRecvDoneCtx failed");
        return;
    }
    ctx->mtpSession = mtpSession;
    ctx->recvDoneFileNum = mtpSession->dpaCtx->transInfo.hasRecvFileNumByDpa;
    mtpSession->dpaCtx->transInfo.hasRecvFileNumByDpa = 0;
    if (MtpPostEvent(mtpSession->node, NotifyTransferDpaRecvError, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "notify transfer dpa recv done failed");
        free(ctx);
    }
    mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
}


static void HandleMtpDpaFatalError(MtpSession *mtpSession)
{
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        HandleSenderMtpDpaFatalError(mtpSession);
    } else {
        HandleReceiveMtpDpaFatalError(mtpSession);
    }
}

static void HandleMtpDpaFileAckFrame(MtpSession *mtpSession, DFileFrame *frame)
{
    MtpDpaFileAckFrame *ackFrame = (MtpDpaFileAckFrame *)frame;
    switch (ackFrame->type) {
        case MTP_DPA_FILE_ACK:
        case MTP_DPA_FILE_ERROR:
            UpdateUnackList(mtpSession, ackFrame);
            break;
        case MTP_DPA_FATAL_ERROR:
            DFILE_LOGI(TAG, "recv FatalError frame");
            HandleMtpDpaFatalError(mtpSession);
            break;
        default:
            DFILE_LOGE(TAG, "invalid type %u", ackFrame->type);
            break;
    }
}

static int32_t HandleMtpDpaSenderCtlMsg(MtpSession *mtpSession)
{
    uint8_t *buffer = mtpSession->dpaCtx->frameBuff;
    (void)memset_s(buffer, mtpSession->maxFrameSize, 0, mtpSession->maxFrameSize);
    int32_t ret = (int32_t)recv(mtpSession->dpaCtx->mtpDpaCtlSocket->sockfd, buffer, mtpSession->maxFrameSize, 0);
    if (ret < 0) {
        if (errno == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "dpa ctrl msg mtp recv frame failed ret:%d, fd:%d, errno:%d",
            ret, mtpSession->dpaCtx->mtpDpaCtlSocket->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    } else if (ret == 0) {
        DFILE_LOGI(TAG, "dpa mtp recv frame ret = 0, errno:%d, eagain", errno);
        return NSTACKX_EAGAIN;
    }
    if ((uint32_t)ret < DFILE_FRAME_HEADER_LEN) {
        DFILE_LOGE(TAG, "recv frame ret %d < DFILE_FRAME_HEADER_LEN", ret);
        return NSTACKX_EAGAIN;
    }
    DFileFrame *frame = (DFileFrame *)buffer;
    switch (frame->header.type) {
        case NSTACKX_DFILE_MTP_DPA_ACK_FRAME:
            HandleMtpDpaFileAckFrame(mtpSession, frame);
            break;
        default:
            DFILE_LOGE(TAG, "invalid frame type %d", frame->header.type);
            break;
    }
    return NSTACKX_EOK;
}

static int32_t DFileMtpDpaHandleClientInner(MtpSession *mtpSession, bool *exit)
{
    struct epoll_event events[MAX_EPOLL_SIZE];
    int ret = NSTACKX_EOK;
    int32_t timeout = 0;
    mtpSession->dpaCtx->state = DPA_TRANS_SEND_SCHEDULE;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        int nfds = epoll_wait(mtpSession->dpaCtx->epollFd, events, MAX_EPOLL_SIZE, timeout);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            ret = NSTACKX_EFAILED;
            return ret;
        }
        for (int32_t i = 0; i < nfds; i++) {
            mtpEpollTask *task = (mtpEpollTask *)events[i].data.ptr;
            if (task->type == TASK_TYPE_EVENT) {
                HandleMtpEvent(events[i], task);
                continue;
            } else if (task->type == TASK_TYPE_DPA_CTRL_SOCKET) {
                ret = HandleMtpDpaSenderCtlMsg(mtpSession);
                if (ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK) {
                    DFILE_LOGE(TAG, "dpa ctrl socket recv failed");
                    return ret;
                }
            }
        }

        ret = DFileDpaHandleSendData(mtpSession);
        if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
            return ret;
        }
        ret = MtpDpaJudgeSendState(mtpSession, &timeout, exit);
        if (ret != NSTACKX_EAGAIN) {
            return ret;
        }
    }
    return NSTACKX_EOK;
}

static void ResetMtpDpaCtx(MtpDpaCtx *ctx)
{
    ctx->state = DPA_TRANS_START;
    ctx->transInfo.hasRecvFileNumByDpa = 0;
    ctx->transInfo.hasScheduleCnt = 0;
    ctx->transInfo.curTransferTask = NULL;
    ctx->transInfo.fileCtxArr = NULL;
    (void)memset_s(&ctx->transInfo.recordCtx, sizeof(DpaRecordCtx), 0, sizeof(DpaRecordCtx));
}

static void NotifyTransferDpaSendDone(void *arg)
{
    DFILE_LOGI(TAG, "NotifyTransferDpaSendDone");
    MtpSession *mtpSession = (MtpSession *)arg;
    mtpSession->dpaCtx->dpaSendDone = true;
}

static int32_t MtpDpaSendCtrlFrame(MtpSession *mtpSession, uint16_t fileId, MtpDpaAckFrameType type)
{
    uint8_t *buffer = calloc(1, mtpSession->maxFrameSize);
    if (buffer == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NSTACKX_ENOMEM;
    }
    MtpDpaFileAckFrame *frame = (MtpDpaFileAckFrame *)buffer;
    frame->header.type = NSTACKX_DFILE_MTP_DPA_ACK_FRAME;
    frame->header.flag = 0;
    frame->header.length = htons(sizeof(uint16_t) + sizeof(uint8_t));
    frame->type = type;
    frame->fileId = htons(fileId);

    MtpSocket *socket = mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT ?
        mtpSession->dpaCtx->mtpDpaCtlSocket : mtpSession->dpaCtx->mtpDpaCtlAcceptSocket;
    int32_t sendRet = MtpSocketSend(mtpSession, socket->sockfd, (uint8_t *)frame,
        (sizeof(MtpDpaFileAckFrame)), mtpSession->msgSize);
    if (sendRet != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dpa send file list failed");
        free(buffer);
        return NSTACKX_EFAILED;
    }
    free(buffer);
    return NSTACKX_EOK;
}

static void HandleDpaFatalErrAndNotifyRemote(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "HandleDpaFatalErrAndNotifyRemote");
    if (!mtpSession->dpaCtx->hasConn) {
        DFILE_LOGI(TAG, "ctrl conn not exist");
        return;
    }
    HandleMtpDpaFatalError(mtpSession);
    if (MtpDpaSendCtrlFrame(mtpSession, 0, MTP_DPA_FATAL_ERROR) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "MtpDpaSend FatalErr CtrlFrame failed");
    }
}

typedef struct {
    DFileTrans *task;
    bool hasTrans;
} NotifyMainLoopCtx;

static void NotifyMainLoopDpaSendDone(void *arg)
{
    NotifyMainLoopCtx *ctx = (NotifyMainLoopCtx *)arg;
    if (!ctx->hasTrans) {
        free(ctx);
        return;
    }
    DFILE_LOGI(TAG, "NotifyMainLoopDpaSendDone trans id %d", ctx->task->transId);
    ctx->task->dpaNotifyMainLoopDone = true;
    free(ctx);
}


static void DFileMtpDpaHandleClient(MtpSession *mtpSession)
{
    bool exit = false;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        // dpa client thread work after has transfertask
        DFILE_LOGI(TAG, "wait sem");
        SemWait(&mtpSession->dpaCtx->transSem);
        DFILE_LOGI(TAG, "wait sem done");
        if (DFileMtpDpaHandleClientInner(mtpSession, &exit) != NSTACKX_EOK) {
            DFILE_LOGI(TAG, "DFileMtpDpaHandleClientInner failed, disable dpa");
            if (!mtpSession->dpaCtx->hasNotifyErr) {
                HandleDpaFatalErrAndNotifyRemote(mtpSession);
            }
            goto EXIT;
        }
        if (exit) {
            DFILE_LOGI(TAG, "stop dpa thread");
            goto EXIT;
        }
        NotifyMainLoopCtx *ctx = calloc(1, sizeof(NotifyMainLoopCtx));
        if (ctx == NULL) {
            DFILE_LOGE(TAG, "DFileMtpDpaHandleClient:calloc NotifyMainLoopCtx failed");
            PostFatalEvent(mtpSession->dFileSession, NSTACKX_EFAILED);
            return;
        }
        if (mtpSession->dpaCtx->transInfo.curTransferTask != NULL) {
            ctx->task = mtpSession->dpaCtx->transInfo.curTransferTask->dFileTrans;
            ctx->hasTrans = true;
        }
        DestroyMtpTransferTask(mtpSession->dpaCtx->transInfo.curTransferTask);
        FreeMtpFileCtxArray(mtpSession->dpaCtx->transInfo.fileCtxArr);
        ResetMtpDpaCtx(mtpSession->dpaCtx);
        if (MtpPostEvent(mtpSession->node, NotifyTransferDpaSendDone, mtpSession) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "notify transfer dpa send done failed");
            PostFatalEvent(mtpSession->dFileSession, NSTACKX_EFAILED);
            free(ctx);
            return;
        }
        if (PostEvent(&mtpSession->dFileSession->eventNodeChain,
            mtpSession->dFileSession->epollfd, NotifyMainLoopDpaSendDone, ctx) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "notify mainloop dpa send done failed");
            free(ctx);
            PostFatalEvent(mtpSession->dFileSession, NSTACKX_EFAILED);
            return;
        }
    }
    return;
EXIT:
    DestroyMtpTransferTask(mtpSession->dpaCtx->transInfo.curTransferTask);
    FreeMtpFileCtxArray(mtpSession->dpaCtx->transInfo.fileCtxArr);
}

static uint32_t HandleMtpDpaAcceptCtrlConnInner(MtpSession *mtpSession, int sockId)
{
    mtpSession->dpaCtx->mtpDpaCtlAcceptSocket = AcceptMtpSocket(mtpSession, sockId);
    if (mtpSession->dpaCtx->mtpDpaCtlAcceptSocket == NULL) {
        DFILE_LOGI(TAG, "mtp accept socket failed");
        return NSTACKX_EFAILED;
    }
    mtpEpollTask *mtpSockTask = calloc(1, sizeof(mtpEpollTask));
    if (mtpSockTask == NULL) {
        DFILE_LOGE(TAG, "MTP socket create sock task failed");
        return NSTACKX_EFAILED;
    }
    mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockTask = mtpSockTask;
    struct epoll_event ev;
    mtpSockTask->type = TASK_TYPE_DPA_CTRL_SOCKET;
    mtpSockTask->sockId = (uint32_t)sockId;
    ev.data.ptr = (void *)mtpSockTask;
    ev.events = EPOLLIN;
    if (epoll_ctl(mtpSession->dpaCtx->epollFd, EPOLL_CTL_ADD,
        mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, &ev) < 0) {
        DFILE_LOGE(TAG, "Add socket to epoll failed, path: %d, fd: %d, errno: %d", sockId,
            mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, errno);
        free(mtpSockTask);
        return NSTACKX_EFAILED;
    }

    mtpSession->activePathFlags |= (1u << sockId);

    DFILE_LOGI(TAG, "mtp accept socket success");
    SetMtpKeepAlive(mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd);
    DFileSetSockTosMtp(mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, mtpSession->dFileSession->tos);
    mtpSession->dpaCtx->hasConn = true;
    DFILE_LOGI(TAG, "mtp dpa ctrl conn accept socket fd: %u, sockid: %d",
        mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, sockId);
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaAcceptCtrlConn(MtpSession *mtpSession, int sockId, uint32_t eventFlags)
{
    if ((eventFlags & (EPOLLHUP | EPOLLERR))) {
        DFILE_LOGE(TAG, "dpa ctrl conn listen socket eventFlags: %u, error: %d", eventFlags, errno);
        return NSTACKX_EFAILED;
    }
    if (eventFlags & EPOLLIN) {
        if (mtpSession->dpaCtx->hasConn == false) {
            return (int32_t)HandleMtpDpaAcceptCtrlConnInner(mtpSession, sockId);
        }
        DFILE_LOGE(TAG, "dpa ctrl conn has been connected");
    }
    return NSTACKX_EAGAIN;
}

static int32_t RecordDpaFileList(MtpSession *mtpSession, MtpDpaFileListFrame *frame, uint16_t fileNum)
{
    MtpTransferTask *transferTask = mtpSession->dpaCtx->transInfo.curTransferTask;
    DpaRecordCtx *ctx = &mtpSession->dpaCtx->transInfo.recordCtx;
    for (uint16_t i = 0; i < fileNum; i++) {
        uint16_t fileId = ntohs(frame->fileIdList[i]);
        if (fileId == 0 || fileId > transferTask->fileNum) {
            DFILE_LOGE(TAG, "invalid file num %d, filelist num %d",
                fileId, transferTask->fileNum);
            return NSTACKX_EAGAIN;
        }
        ctx->recordFileId[ctx->recordFileNum++] = fileId;
    }
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaFileListFrameWithDpa(MtpSession *mtpSession, MtpDpaFileListFrame *frame, uint16_t fileNum)
{
    MtpTransferTask *transferTask = mtpSession->dpaCtx->transInfo.curTransferTask;
    MtpFileCtx *mtpFileCtxArray = mtpSession->dpaCtx->transInfo.fileCtxArr->mtpFileCtxArray;
    uint16_t maxFileId = ntohs(frame->fileIdList[fileNum - 1]);
    if (maxFileId == 0 || maxFileId > transferTask->fileNum) {
        DFILE_LOGE(TAG, "invalid file id %d, filelist num %d",
            maxFileId, transferTask->fileNum);
        return NSTACKX_EAGAIN;
    }
    // read files from pipe
    if (transferTask->dFileTrans->emptyFileNum == 0 &&
        GetNextFileCtx(transferTask, mtpFileCtxArray, maxFileId,
        mtpSession->dpaCtx->transInfo.recvFileCtx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get next file ctx failed");
        return NSTACKX_EFAILED;
    }

    if (mtpSession->dpaCtx->transInfo.hasScheduleCnt == MAX_CUR_HAS_SCHEDULE_CNT) {
        return RecordDpaFileList(mtpSession, frame, fileNum);
    }
    DFILE_LOGI(TAG, "HandleMtpDpaFileListFrameWithDpa");
    pid_t pid = getpid();
    if (pid < 0) {
        DFILE_LOGE(TAG, "dfile use dpa get pid fail");
        return NSTACKX_EFAILED;
    }
    UdxFileCtxList *dpaList = (UdxFileCtxList *)calloc(1, sizeof(UdxFileCtxList));
    if (dpaList == NULL) {
        DFILE_LOGE(TAG, "calloc to dpa list failed");
        return NSTACKX_ENOMEM;
    }
    dpaList->pid = pid;
    dpaList->transId = mtpSession->dpaCtx->transInfo.curTransferTask->transId;

    UdxFileCtx *curToDpaCtx = NULL;
    MtpFileCtx *curMtpFileCtx = NULL;
    for (uint16_t i = 0; i < fileNum; i++) {
        curToDpaCtx = &dpaList->fileList[i];
        uint16_t fileId = ntohs(frame->fileIdList[i]);
        if (fileId == 0 || fileId > transferTask->fileNum) {
            DFILE_LOGE(TAG, "invalid file id %u, filelist num %u",
                (uint32_t)fileId, transferTask->fileNum);
            free(dpaList);
            return NSTACKX_EAGAIN;
        }
        curMtpFileCtx = &mtpFileCtxArray[fileId - 1];
        ListInsertTail(&mtpSession->dpaCtx->unRecvFileList, &curMtpFileCtx->node);
        WriteFileCtxToDpa(curMtpFileCtx, curToDpaCtx);
    }
    dpaList->num = (int)fileNum;
    DFILE_LOGI(TAG, "UdxDssRecvFiles, pid %d trans id %d file num %d", dpaList->pid, dpaList->transId, dpaList->num);
    int32_t ret = UdxDssRecvFiles(mtpSession->dFileSession->sessionId, dpaList, (int)sizeof(UdxFileCtxList));
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "UdxDssRecvFiles failed");
        free(dpaList);
        return NSTACKX_EFAILED;
    }
    mtpSession->dpaCtx->transInfo.hasScheduleCnt++;
    DFILE_LOGI(TAG, "UdxDssRecvFiles succ, has schedule time is %d", mtpSession->dpaCtx->transInfo.hasScheduleCnt);
    free(dpaList);
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaFileListFrameWithoutDpa(MtpSession *mtpSession, MtpDpaFileListFrame *frame, uint16_t fileNum)
{
    DFILE_LOGI(TAG, "HandleMtpDpaFileListFrameWithoutDpa");
    MtpTransferTask *transferTask = mtpSession->dpaCtx->transInfo.curTransferTask;
    MtpFileCtx *mtpFileCtxArray = mtpSession->dpaCtx->transInfo.fileCtxArr->mtpFileCtxArray;
    MtpFileCtx *curMtpFileCtx = NULL;
    for (uint16_t i = 0; i < fileNum; i++) {
        uint16_t fileId = ntohs(frame->fileIdList[i]);
        if (fileId == 0 || fileId > transferTask->fileNum) {
            DFILE_LOGE(TAG, "invalid file num %d, filelist num %d",
                fileId, transferTask->fileNum);
            return NSTACKX_EAGAIN;
        }
        curMtpFileCtx = &mtpFileCtxArray[fileId - 1];
        ListInsertTail(&mtpSession->dpaCtx->unRecvFileList, &curMtpFileCtx->node);
    }
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaFileListFrame(MtpSession *mtpSession, DFileFrame *inFrame)
{
    MtpDpaFileListFrame *frame = (MtpDpaFileListFrame *)inFrame;
    uint16_t payLoadLen = ntohs(frame->header.length);
    uint16_t fileNum = ntohs(frame->fileNum);
    if (fileNum == 0 || fileNum > NSTACKX_DFILE_MAX_FILE_NUM ||
        payLoadLen != fileNum * sizeof(uint16_t) + sizeof(uint16_t)) {
        DFILE_LOGE(TAG, "invalid file list frame, payloadlen is %u, filenum is %u", payLoadLen, fileNum);
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->localUseDpa) {
        return HandleMtpDpaFileListFrameWithDpa(mtpSession, frame, fileNum);
    } else {
        return HandleMtpDpaFileListFrameWithoutDpa(mtpSession, frame, fileNum);
    }
}

static int32_t HandleMtpDpaRecverCtrlMsg(MtpSession *mtpSession)
{
    uint8_t *buffer = mtpSession->dpaCtx->frameBuff;
    (void)memset_s(buffer, mtpSession->maxFrameSize, 0, mtpSession->maxFrameSize);
    int32_t ret = (int32_t)recv(mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, buffer, mtpSession->maxFrameSize, 0);
    if (ret < 0) {
        if (errno == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "dpa ctrl msg mtp recv frame failed ret:%d, fd:%d, errno:%d",
            ret, mtpSession->dpaCtx->mtpDpaCtlAcceptSocket->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    } else if (ret == 0) {
        DFILE_LOGI(TAG, "dpa mtp recv frame ret = 0, errno:%d, eagain", errno);
        return NSTACKX_EAGAIN;
    }
    DFileFrame *frame = (DFileFrame *)buffer;
    switch (frame->header.type) {
        case NSTACKX_DFILE_MTP_DPA_FILE_LIST:
            ret = HandleMtpDpaFileListFrame(mtpSession, frame);
            if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
                return ret;
            }
            break;
        case NSTACKX_DFILE_MTP_DPA_ACK_FRAME:
            HandleMtpDpaFileAckFrame(mtpSession, frame);
            break;
        default:
            DFILE_LOGE(TAG, "invalid frame type %d", frame->header.type);
            break;
    }
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaAcceptDataConnInner(MtpSession *mtpSession, int sockId)
{
    if (mtpSession->dpaCtx->dpaAcceptFlag) {
        DFILE_LOGE(TAG, "dpa data conn has accepted");
        return NSTACKX_EOK;
    }
    mtpSession->dpaCtx->dpaAcceptSock.socket = AcceptSocket(mtpSession->dpaCtx->dpaSock.socket);
    if (mtpSession->dpaCtx->dpaAcceptSock.socket == NULL) {
        DFILE_LOGI(TAG, "accept socket failed");
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "accept socket success");
    mtpSession->dpaCtx->dpaAcceptFlag = true;
    mtpSession->dpaCtx->dpaAcceptSock.sockId = (uint8_t)sockId;
    SetTcpKeepAlive(mtpSession->dpaCtx->dpaAcceptSock.socket->sockfd);
    DFileSetSockTos(mtpSession->dpaCtx->dpaAcceptSock.socket->sockfd, mtpSession->dFileSession->tos);

    if (AddDpaSocketToEpoll(mtpSession->onlyRecvInfo[sockId].epollFd,
        &mtpSession->dpaCtx->dpaAcceptSock, TASK_TYPE_DPA_DATA_SOCKET, EPOLLIN) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "add dpa data socket to epoll failed");
        return NSTACKX_EFAILED; // socket 放到其他地方close 通过判断flag
    }
    return NSTACKX_EOK;
}

static int32_t HandleMtpDpaAcceptDataConn(MtpSession *mtpSession, int sockId, uint32_t eventFlags)
{
    if ((eventFlags & (EPOLLHUP | EPOLLERR))) {
        DFILE_LOGE(TAG, "dpa ctrl conn listen socket eventFlags: %u, error: %d", eventFlags, errno);
        return NSTACKX_EFAILED;
    }
    if (eventFlags & EPOLLIN) {
        if (!mtpSession->dpaCtx->dpaAcceptFlag) {
            return HandleMtpDpaAcceptDataConnInner(mtpSession, sockId);
        }
        DFILE_LOGE(TAG, "dpa ctrl conn has been connected");
    }
    return NSTACKX_EAGAIN;
}

static int32_t DFileMtpDpaHandleServerInner(MtpSession *mtpSession, bool *exit)
{
    struct epoll_event events[MAX_EPOLL_SIZE];
    // trans完成退出此循环
    int32_t ret;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        int nfds = epoll_wait(mtpSession->dpaCtx->epollFd, events, MAX_EPOLL_SIZE, -1);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            return NSTACKX_EFAILED;
        }
        for (int i = 0; i < nfds; i++) {
            mtpEpollTask *task = (mtpEpollTask *)events[i].data.ptr;
            switch (task->type) {
                case TASK_TYPE_EVENT:
                    HandleMtpEvent(events[i], task);
                    break;
                case TASK_TYPE_DPA_CTRL_LISTEN_SOCKET:
                    ret = HandleMtpDpaAcceptCtrlConn(mtpSession, (int)task->sockId, events[i].events);
                    if (ret != NSTACKX_EAGAIN) {
                        DFILE_LOGI(TAG, "handle mtp dpa accept ctrl conn ret %d", ret);
                        return ret;
                    }
                    break;
                case TASK_TYPE_DPA_CTRL_SOCKET:
                    ret = HandleMtpDpaRecverCtrlMsg(mtpSession);
                    if (ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK) {
                        DFILE_LOGE(TAG, "dpa ctrl socket recv failed");
                        return ret;
                    }
                    break;
                case TASK_TYPE_DPA_DATA_LISTEN_SOCKET:
                    ret = HandleMtpDpaAcceptDataConn(mtpSession, (int)task->sockId, events[i].events);
                    if (ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK) {
                        return ret;
                    }
                    break;
                default:
                    break;
            }
        }

        if (mtpSession->dpaCtx->state == DPA_TRANS_DESTROY) {
            *exit = true;
            return NSTACKX_EOK;
        }
        if (mtpSession->dpaCtx->state == DPA_TRANS_RECV_DONE) {
            return NSTACKX_EOK;
        }
        if (mtpSession->dpaCtx->state == DPA_TRANS_ERROR) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static void DFileMtpDpaHandleServer(MtpSession *mtpSession)
{
    bool exit = false;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        // dpa server thread need listen socket
        if (mtpSession->dpaCtx->hasConn) {
            DFILE_LOGI(TAG, "wait transsem");
            SemWait(&mtpSession->dpaCtx->transSem);
            DFILE_LOGI(TAG, "wait transsem done");
        }
        int32_t ret = DFileMtpDpaHandleServerInner(mtpSession, &exit);
        if ((ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK)) {
            DFILE_LOGE(TAG, "DFileMtpDpaHandleServerInner failed ret is %d", ret);
            HandleDpaFatalErrAndNotifyRemote(mtpSession);
            goto EXIT;
        }
        if (exit) {
            DFILE_LOGI(TAG, "stop mtp dpa thread");
            ClearUnrecvFileList(mtpSession);
            goto EXIT;
        }
        DestroyMtpTransferTask(mtpSession->dpaCtx->transInfo.curTransferTask);
        FreeMtpFileCtxArray(mtpSession->dpaCtx->transInfo.fileCtxArr);
        ResetMtpDpaCtx(mtpSession->dpaCtx);
    }
    return;
EXIT:
    DestroyMtpTransferTask(mtpSession->dpaCtx->transInfo.curTransferTask);
    FreeMtpFileCtxArray(mtpSession->dpaCtx->transInfo.fileCtxArr);
}

static void *DFileMtpDpaHandle(void *arg)
{
    SetThreadName(DFILE_MTP_DPA_THREAD_NAME);
    MtpSession *mtpSession = arg;
    MtpThreadSetSigusr2();
    DFILE_LOGI(TAG, "start mtp dpa thread");
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        DFileMtpDpaHandleClient(mtpSession);
    } else {
        DFileMtpDpaHandleServer(mtpSession);
    }
    DFILE_LOGI(TAG, "mtp dpa thread exit");
    return NULL;
}

static MtpSession *MtpDpaGetMtpSessionById(int32_t sessionId)
{
    if (sessionId < 0 || sessionId > UINT16_MAX) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NULL;
    }
    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (node == NULL || node->session == NULL || node->session->mtpSession == NULL) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NULL;
    }
    return node->session->mtpSession;
}

typedef struct {
    MtpSession *mtpSession;
    UdxDssMsg msg;
} DpaCallBackPara;

static int32_t MtpDpaPostSendFileIdSuccFrame(MtpSession *mtpSession, DFileTrans *dFileTrans,
                                             DpaSuccFileIdRecord *record)
{
    // used in two threads, need calloc a new ctx
    DpaSuccFileIdCtx *ctx = (DpaSuccFileIdCtx *)calloc(1, sizeof(DpaSuccFileIdCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "calloc tmp DpaSuccFileIdCtx failed");
        return NSTACKX_EFAILED;
    }
    ctx->dFileTrans = dFileTrans;
    (void)memcpy_s(&ctx->record, sizeof(DpaSuccFileIdRecord), record, sizeof(DpaSuccFileIdRecord));
    DFileSession *dFileSession = mtpSession->dFileSession;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd,
        DpaSendFileIdSuccFrameHandle, ctx) != NSTACKX_EOK) {
        free(ctx);
        DFILE_LOGE(TAG, "post mtp process dfile frame handle failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void UpdateRecvFileList(MtpSession *mtpSession, uint16_t fileId, bool error, bool inProgress)
{
    bool needSendAck = false;
    uint16_t recvedFileId = 0;
    MtpFileCtx *ctx = NULL;
    List *pos = NULL, *temp = NULL;
    if (mtpSession->localUseDpa) {
        (void)memset_s(&mtpSession->dpaCtx->fileIdrecord, sizeof(DpaSuccFileIdRecord), 0, sizeof(DpaSuccFileIdRecord));
    }
    LIST_FOR_EACH_SAFE(pos, temp, &mtpSession->dpaCtx->unRecvFileList) {
        ctx = (MtpFileCtx *)pos;
        if (ctx->fileListEntry.fileId > fileId) {
            break;
        }
        if (ctx->fileListEntry.fileId == fileId) {
            if (inProgress) {
                FileListSetFileReceiveProcessing(mtpSession->dpaCtx->transInfo.curTransferTask->dFileTrans->fileList,
                    ctx->fileListEntry.fileId);
                break;
            } else if (error) {
                (void)ioctl(ctx->fd, HMFS_IOC_CDFS_AFTER_RECV);
                ListRemoveNode(&ctx->node);
                needSendAck = true;
                break;
            }
        }
        needSendAck = true;
        (void)ioctl(ctx->fd, HMFS_IOC_CDFS_AFTER_RECV);
        ListRemoveNode(&ctx->node);
        if (mtpSession->localUseDpa) {
            mtpSession->dpaCtx->transInfo.hasRecvFileNumByDpa++;
            FileList *fileList = mtpSession->dpaCtx->transInfo.curTransferTask->dFileTrans->fileList;
            FileListSetFileReceiveSuccess(fileList, ctx->fileListEntry.fileId);
            recvedFileId = ctx->fileListEntry.fileId;
            mtpSession->dpaCtx->fileIdrecord.fileId[mtpSession->dpaCtx->fileIdrecord.fileNum] = recvedFileId;
            mtpSession->dpaCtx->fileIdrecord.fileNum++;
        }
    }
    if (mtpSession->localUseDpa && recvedFileId != 0 &&
        MtpDpaPostSendFileIdSuccFrame(mtpSession, mtpSession->dpaCtx->transInfo.curTransferTask->dFileTrans,
                                    &mtpSession->dpaCtx->fileIdrecord) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send file id succ frame failed");
    }
    MtpDpaAckFrameType type = error ? MTP_DPA_FILE_ERROR : MTP_DPA_FILE_ACK;
    if (needSendAck && MtpDpaSendCtrlFrame(mtpSession, fileId, type) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send error file id frame failed");
    }
}

void NotifyDpaThreadUpdateRecvFileList(void *arg)
{
    UpdateRecvFileListCtx *ctx = (UpdateRecvFileListCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    UpdateRecvFileList(mtpSession, ctx->fileId, false, false);
    free(ctx);
}

static void MoveErrorFileFromUnackToRetran(MtpSession *mtpSession, uint16_t fileId)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mtpSession->dpaCtx->unAckFileList) {
        MtpFileCtx *ctx = (MtpFileCtx *)pos;
        if (fileId != ctx->fileListEntry.fileId) {
            continue;
        }
        ListRemoveNode(&ctx->node);
        ListInsertTail(&mtpSession->dpaCtx->retranFileList, &ctx->node);
    }
}

static void UpdataSendFileStat(MtpSession *mtpSession, uint16_t fileId)
{
    MtpFileCtx *ctx = NULL;
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mtpSession->dpaCtx->unAckFileList) {
        ctx = (MtpFileCtx *)pos;
        if (ctx->fileListEntry.fileId > fileId) {
            return;
        }
        FileList *fileList = mtpSession->dpaCtx->transInfo.curTransferTask->dFileTrans->fileList;
        FileListSetFileSendProcessing(fileList, ctx->fileListEntry.fileId);
    }
}

static void HandleDpaCbMsgInProgress(MtpSession *mtpSession, UdxDssMsg *msg)
{
    if (msg->sendBytes == 0) {
        DFILE_LOGI(TAG, "sendbytes 0, skip update bytes");
        return;
    }
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        DFILE_LOGD(TAG, "file id %d", msg->fileId);
        UpdateRecvFileList(mtpSession, (uint16_t)msg->fileId, msg->errorCode != 0, true);
    } else {
        UpdataSendFileStat(mtpSession, (uint16_t)msg->fileId);
    }
    MtpTransferTask *mtpTransferTask = mtpSession->dpaCtx->transInfo.curTransferTask;
    PthreadMutexLock(&mtpTransferTask->lock);
    mtpTransferTask->bytesTransferred += msg->sendBytes;
    MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred,
        msg->sendBytes, mtpSession->dpaCtx->dpaAcceptSock.sockId);
    PthreadMutexUnlock(&mtpTransferTask->lock);
}

static void HandleDpaCbMsgSuccOrError(MtpSession *mtpSession, UdxDssMsg *msg)
{
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        UpdateRecvFileList(mtpSession, (uint16_t)msg->fileId, msg->errorCode != 0, false);
    } else {
        if (msg->errorCode != 0) {
            MoveErrorFileFromUnackToRetran(mtpSession, (uint16_t)msg->fileId);
        }
    }
}

static void NotifyTransferDpaRecvDone(void *arg)
{
    DpaRecvDoneCtx *ctx = (DpaRecvDoneCtx *)arg;
    MtpSession *mtpSession = ctx->mtpSession;
    if (mtpSession->closeFlag) {
        free(ctx);
        return;
    }
    mtpSession->dpaCtx->transInfo.recvFileCtx->fileRecvNum += ctx->recvDoneFileNum;
    DFILE_LOGI(TAG, "fileRecvNum %u, recvdonefileNum %u",
        mtpSession->dpaCtx->transInfo.recvFileCtx->fileRecvNum, ctx->recvDoneFileNum);
    free(ctx);
}

static int32_t HandleDpaRecordFileList(MtpSession *mtpSession)
{
    mtpSession->dpaCtx->transInfo.hasScheduleCnt--;
    DpaRecordCtx *ctx = &mtpSession->dpaCtx->transInfo.recordCtx;
    uint16_t remainFileNum = ctx->recordFileNum - ctx->scheduleFileNum;
    uint16_t scheduleFileNum = remainFileNum > DSS_MAX_FILE_CNT ? DSS_MAX_FILE_CNT : remainFileNum;
    if (scheduleFileNum > 0) {
        pid_t pid = getpid();
        if (pid < 0) {
            DFILE_LOGE(TAG, "dfile use dpa get pid fail");
            return NSTACKX_EFAILED;
        }
        UdxFileCtxList *dpaList = (UdxFileCtxList *)calloc(1, sizeof(UdxFileCtxList));
        if (dpaList == NULL) {
            DFILE_LOGE(TAG, "calloc to dpa list failed");
            return NSTACKX_ENOMEM;
        }
        dpaList->pid = pid;
        dpaList->transId = mtpSession->dpaCtx->transInfo.curTransferTask->transId;

        MtpFileCtx *mtpFileCtxArray = mtpSession->dpaCtx->transInfo.fileCtxArr->mtpFileCtxArray;
        UdxFileCtx *curToDpaCtx = NULL;
        MtpFileCtx *curMtpFileCtx = NULL;
        for (uint16_t i = 0; i < scheduleFileNum; i++) {
            curToDpaCtx = &dpaList->fileList[i];
            uint16_t fileId = ctx->recordFileId[ctx->scheduleFileNum++];
            curMtpFileCtx = &mtpFileCtxArray[fileId - 1];
            ListInsertTail(&mtpSession->dpaCtx->unRecvFileList, &curMtpFileCtx->node);
            WriteFileCtxToDpa(curMtpFileCtx, curToDpaCtx);
        }
        dpaList->num = scheduleFileNum;
        DFILE_LOGI(TAG, "UdxDssRecvFiles, pid %d trans id %d file num %d",
            dpaList->pid, dpaList->transId, dpaList->num);
        int32_t ret = UdxDssRecvFiles(mtpSession->dFileSession->sessionId, dpaList, sizeof(UdxFileCtxList));
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "UdxDssRecvFiles failed");
            free(dpaList);
            return NSTACKX_EFAILED;
        }
        mtpSession->dpaCtx->transInfo.hasScheduleCnt++;
        DFILE_LOGI(TAG, "UdxDssRecvFiles succ, has schedule time is %d", mtpSession->dpaCtx->transInfo.hasScheduleCnt);
        free(dpaList);
    }
    return NSTACKX_EOK;
}

static void HandleDpaCbMsgFileReceived(MtpSession *mtpSession, UdxDssMsg *msg)
{
    if (mtpSession->sessionType != MTP_SESSION_TYPE_SERVER) {
        DFILE_LOGW(TAG, "error msg type %d", msg->msgType);
        return;
    }
    DFILE_LOGI(TAG, "dpacallback inner %d, msg file id %d", msg->msgType, msg->fileId);
    HandleDpaCbMsgSuccOrError(mtpSession, msg);
    if (HandleDpaRecordFileList(mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "HandleDpaRecordFileList failed");
        mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
        return;
    }

    DpaRecvDoneCtx *ctx = calloc(1, sizeof(DpaRecvDoneCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "calloc DpaRecvDoneCtx failed");
        return;
    }
    ctx->mtpSession = mtpSession;
    ctx->recvDoneFileNum = mtpSession->dpaCtx->transInfo.hasRecvFileNumByDpa;
    mtpSession->dpaCtx->transInfo.hasRecvFileNumByDpa = 0;
    if (MtpPostEvent(mtpSession->node, NotifyTransferDpaRecvDone, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "notify transfer dpa recv done failed");
        free(ctx);
    }
}

static void HandleDpaCbMsgFileSendData(MtpSession *mtpSession, UdxDssMsg *msg)
{
    if (mtpSession->sessionType != MTP_SESSION_TYPE_CLIENT) {
        DFILE_LOGW(TAG, "error msg type %d", msg->msgType);
        return;
    }
    DFILE_LOGI(TAG, "HandleDpaCbMsgFileSendData, trans id %d", msg->transId);
    HandleDpaCbMsgSuccOrError(mtpSession, msg);
    mtpSession->dpaCtx->transInfo.hasScheduleCnt--;
    mtpSession->dpaCtx->state = DPA_TRANS_SEND_SCHEDULE;
}

static void HandleDpaCbMsgFileReceiveFail(MtpSession *mtpSession, UdxDssMsg *msg)
{
    DFILE_LOGI(TAG, "recv udx recv fail callback");
    if (mtpSession->sessionType != MTP_SESSION_TYPE_SERVER) {
        DFILE_LOGW(TAG, "error msg type %d", msg->msgType);
        return;
    }
    HandleDpaCbMsgSuccOrError(mtpSession, msg);
    mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
}

static void HandleDpaCbMsgFileSendFail(MtpSession *mtpSession, const UdxDssMsg *msg)
{
    DFILE_LOGI(TAG, "recv udx send fail callback");
    if (mtpSession->sessionType != MTP_SESSION_TYPE_CLIENT) {
        DFILE_LOGW(TAG, "error msg type %d", msg->msgType);
        return;
    }
    (void)msg;
    mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
}

static void DpaCallbackInner(void *arg)
{
    DpaCallBackPara *para = (DpaCallBackPara *)arg;
    UdxTransMsgType msgType = (UdxTransMsgType)para->msg.msgType;
    if (para->mtpSession->closeFlag) {
        DFILE_LOGE(TAG, "session is closing, no need exec callback");
        free(para);
        return;
    }
    if (msgType == UDX_TRANS_MSG_OFFLOAD_FAILED) {
        DFILE_LOGW(TAG, "offload failed, dpa error");
        para->mtpSession->dpaCtx->state = DPA_TRANS_ERROR;
        free(para);
        return;
    }
    if (para->mtpSession->dpaCtx->transInfo.curTransferTask == NULL) {
        DFILE_LOGE(TAG, "no need exec this %d type msg", msgType);
        free(para);
        return;
    }
    switch (msgType) {
        case UDX_TRANS_MSG_FILE_SENT:
            HandleDpaCbMsgFileSendData(para->mtpSession, &para->msg);
            break;
        case UDX_TRANS_MSG_FILE_RECEIVED:
            HandleDpaCbMsgFileReceived(para->mtpSession, &para->msg);
            break;
        case UDX_TRANS_MSG_IN_PROGRESS:
            HandleDpaCbMsgInProgress(para->mtpSession, &para->msg);
            break;
        case UDX_TRANS_MSG_DPA_FILE_ERROR:
            HandleDpaCbMsgSuccOrError(para->mtpSession, &para->msg);
            break;
        case UDX_TRANS_MSG_FILE_RECEIVE_FAIL:
            HandleDpaCbMsgFileReceiveFail(para->mtpSession, &para->msg);
            break;
        case UDX_TRANS_MSG_FILE_SEND_FAIL:
            HandleDpaCbMsgFileSendFail(para->mtpSession, &para->msg);
            break;
        default:
            break;
    }
    free(para);
}

static int DpaCallBack(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    (void)len;
    DFILE_LOGI(TAG, "dpacallback msgtype is %d, transid %d", msg->msgType, msg->transId);
    MtpSession *mtpSession = MtpDpaGetMtpSessionById(sessionId);
    if (mtpSession == NULL) {
        DFILE_LOGE(TAG, "get mtp session %d failed", sessionId);
        return NSTACKX_EFAILED;
    }

    DpaCallBackPara *para = calloc(1, sizeof(DpaCallBackPara));
    if (para == NULL) {
        DFILE_LOGE(TAG, "calloc call back para failed");
        return NSTACKX_ENOMEM;
    }
    para->mtpSession = mtpSession;
    (void)memcpy_s(&para->msg, sizeof(UdxDssMsg), msg, sizeof(UdxDssMsg));
    if (MtpPostEvent(mtpSession->dpaCtx->node, DpaCallbackInner, para) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post event failed");
        free(para);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t RegisterDpaCallBack(const MtpSession *mtpSession)
{
    int sessionId = mtpSession->dFileSession->sessionId;
    UdxDssRecvListener onRecv = DpaCallBack;
    UdxDssSendListener onSend = DpaCallBack;
    int32_t ret = NSTACKX_EOK;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        ret = UdxDssRegisterRecvListener(sessionId, onRecv);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "register recv listener failed, ret = %d", ret);
        }
    } else {
        ret = UdxDssRegisterSendListener(sessionId, onSend);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "register send listener failed, ret = %d", ret);
        }
    }
    return ret;
}

int32_t CreateMtpDpaThread(MtpSession *mtpSession)
{
    MtpDpaCtx *ctx = (MtpDpaCtx *)calloc(1, sizeof(MtpDpaCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "calloc mtp dpa ctx failed");
        return NSTACKX_ENOMEM;
    }
    uint8_t *buffer = calloc(1, mtpSession->maxFrameSize);
    if (buffer == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        free(ctx);
        return NSTACKX_EFAILED;
    }
    ctx->frameBuff = buffer;
    mtpSession->dpaCtx = ctx;
    ctx->epollFd = CreateEpollDesc();
    if (!IsEpollDescValid(ctx->epollFd)) {
        DFILE_LOGE(TAG, "dfile mtp dpa epoll create failed");
        goto FREE_CTX;
    }
    if (mtpSession->localUseDpa && RegisterDpaCallBack(mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "register dpa call back failed");
        goto FREE_EPOLL;
    }
    mtpEventNode *node = CreateMtpEventNode(ctx->epollFd);
    DFILE_LOGI(TAG, "CreateMtpEventNode info.epollFd [%d]", ctx->epollFd);
    if (node == NULL) {
        DFILE_LOGE(TAG, "mtp create dpa event node failed");
        goto STOP_UDX;
    }
    ctx->node = node;
    
    if (PthreadMutexInit(&mtpSession->dpaCtx->lock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp dpa thread mutex init failed");
        goto FREE_EPOLL_NODE;
    }

    if (PthreadMutexInit(&mtpSession->dpaCtx->bufferQueueLock, NULL) != 0) {
        DFILE_LOGE(TAG, "mtp dpa thread bufferQueueLock init failed");
        goto DESTROY_MUTEX;
    }

    if (SemInit(&mtpSession->dpaCtx->transSem, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp dpa init transsem failed");
        goto DESTROY_BUFFER_QUEUE_MUTEX;
    }

    if (SemInit(&mtpSession->dpaCtx->transDoneSem, 0, 0) != 0) {
        DFILE_LOGE(TAG, "mtp dpa init transDoneSem failed");
        goto DESTROY_TRANS_SEM;
    }
    ListInitHead(&ctx->unSentFileList);
    ListInitHead(&ctx->unAckFileList);
    ListInitHead(&ctx->unRecvFileList);
    ListInitHead(&ctx->retranFileList);
    int ret = PthreadCreate(&(ctx->tid), NULL, DFileMtpDpaHandle, (void *)mtpSession);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create mtp dpa thread failed, ret %d", ret);
        goto DESTROY_TRANS_DONE_SEM;
    }
    DFILE_LOGI(TAG, "create mtp dpa thread succ");
    return NSTACKX_EOK;
DESTROY_TRANS_DONE_SEM:
    SemDestroy(&mtpSession->dpaCtx->transDoneSem);
DESTROY_TRANS_SEM:
    SemDestroy(&mtpSession->dpaCtx->transSem);
DESTROY_BUFFER_QUEUE_MUTEX:
    PthreadMutexDestroy(&mtpSession->dpaCtx->bufferQueueLock);
DESTROY_MUTEX:
    PthreadMutexDestroy(&mtpSession->dpaCtx->lock);
FREE_EPOLL_NODE:
    DestroyMtpEventNode(ctx->node);
    ctx->node = NULL;
STOP_UDX:
    if (mtpSession->localUseDpa) {
        if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
            DFILE_LOGI(TAG, "UdxDssStopServer, session id %d", mtpSession->dFileSession->sessionId);
            (void)UdxDssStopServer(mtpSession->dFileSession->sessionId);
        } else {
            DFILE_LOGI(TAG, "UdxDssStopClient, session id %d", mtpSession->dFileSession->sessionId);
            (void)UdxDssStopClient(mtpSession->dFileSession->sessionId);
        }
    }
FREE_EPOLL:
    CloseEpollDesc(ctx->epollFd);
    ctx->epollFd = INVALID_EPOLL_DESC;
FREE_CTX:
    free(ctx->frameBuff);
    free(ctx);
    mtpSession->dpaCtx = NULL;
    return NSTACKX_EFAILED;
}

static void DpaPostEventToWakeUpThead(void *arg)
{
    DFILE_LOGI(TAG, "only wake up dpa thread, do nothing");
    MtpSession *mtpSession = (MtpSession *)arg;
    mtpSession->dpaCtx->state = DPA_TRANS_DESTROY;
}

void StopMtpDpaThread(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "start stop mtp dpa thread");
    SemPost(&mtpSession->dpaCtx->transSem);
    SemPost(&mtpSession->dpaCtx->transDoneSem);
    (void)MtpPostEvent(mtpSession->dpaCtx->node, DpaPostEventToWakeUpThead, mtpSession);
    PthreadJoin(mtpSession->dpaCtx->tid, NULL);
    DFILE_LOGI(TAG, "stop mtp dpa thread succ");
}

static void DestroyDpaSocket(DpaSocket *dpaSock)
{
    if (dpaSock == NULL) {
        return;
    }
    if (dpaSock->sockTask != NULL) {
        MtpDelTaskFromList(dpaSock->sockTask);
        free(dpaSock->sockTask);
        dpaSock->sockTask = NULL;
    }
    if (dpaSock->socket != NULL) {
        CloseSocket(dpaSock->socket);
        dpaSock->socket = NULL;
    }
}

static void ClearMtpDpaSenderResource(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "UdxDssStopClient, session id %d", mtpSession->dFileSession->sessionId);
    (void)UdxDssStopClient(mtpSession->dFileSession->sessionId);
    if (!mtpSession->localUseDpa) {
        DestroyDpaSocket(&mtpSession->dpaCtx->dpaSock);
    }

    if (mtpSession->dpaCtx->mtpDpaCtlSocket != NULL) {
        DestroyMtpSocket(mtpSession->dpaCtx->mtpDpaCtlSocket);
        mtpSession->dpaCtx->mtpDpaCtlSocket = NULL;
    }
}

static void ClearMtpDpaRecvierResource(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "UdxDssStopServer, session id %d", mtpSession->dFileSession->sessionId);
    (void)UdxDssStopServer(mtpSession->dFileSession->sessionId);
    if (!mtpSession->localUseDpa) {
        DestroyDpaSocket(&mtpSession->dpaCtx->dpaSock);
        DestroyDpaSocket(&mtpSession->dpaCtx->dpaAcceptSock);
    }
    if (mtpSession->dpaCtx->mtpDpaCtlAcceptSocket != NULL) {
        DestroyMtpSocket(mtpSession->dpaCtx->mtpDpaCtlAcceptSocket);
        mtpSession->dpaCtx->mtpDpaCtlAcceptSocket = NULL;
    }
}

void ClearMtpDpaThreadResource(MtpSession *mtpSession, bool isIniting)
{
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        ClearMtpDpaSenderResource(mtpSession);
    } else {
        ClearMtpDpaRecvierResource(mtpSession);
    }
    if (!isIniting) {
        SetDpaNoUsing();
    }
    SemDestroy(&mtpSession->dpaCtx->transSem);
    SemDestroy(&mtpSession->dpaCtx->transDoneSem);
    PthreadMutexDestroy(&mtpSession->dpaCtx->lock);
    PthreadMutexDestroy(&mtpSession->dpaCtx->bufferQueueLock);
    DestroyMtpEventNode(mtpSession->dpaCtx->node);
    CloseEpollDesc(mtpSession->dpaCtx->epollFd);
    mtpSession->dpaCtx->epollFd = INVALID_EPOLL_DESC;
    free(mtpSession->dpaCtx->frameBuff);
    mtpSession->dpaCtx->frameBuff = NULL;
    free(mtpSession->dpaCtx);
    mtpSession->dpaCtx = NULL;
}

#endif