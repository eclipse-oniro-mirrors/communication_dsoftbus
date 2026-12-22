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

#include "nstackx_file_manager.h"
#include "nstackx_dev.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_netlink.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_event.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_dfile_log.h"
#ifdef MBEDTLS_INCLUDED
#include "nstackx_mbedtls.h"
#else
#include "nstackx_openssl.h"
#endif
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXDFile"
#define DEFAULT_NEW_PATH_AUTHORITY 0775

static FileRecvState FileGetRecvStatus(FileInfo *fileInfo);

typedef struct {
    FileManagerMsgReceiver msgReceiver;
    FileManagerMsgType msgType;
    int32_t errCode;
    void *context;
} FileManagerMsgCtx;

typedef struct {
    FileListMsgReceiver msgReceiver;
    FileManagerMsgType msgType;
    uint16_t fileId;
    FileManagerMsg msg;
    void *context;
    uint16_t transId;
} FileListMsgCtx;

static void NotifyFileManagerMsgInner(void *arg)
{
    FileManagerMsgCtx *ctx = arg;
    ctx->msgReceiver(ctx->msgType, ctx->errCode, ctx->context);
    free(ctx);
    return;
}

static void NotifyFileListMsgInner(void *arg)
{
    FileListMsgCtx *ctx = arg;
    ctx->msgReceiver(ctx->fileId, ctx->msgType, &ctx->msg, ctx->context, ctx->transId);
    free(ctx);
    return;
}

void NotifyFileManagerMsg(const FileManager *fileManager, FileManagerMsgType msgType)
{
    FileManagerMsgCtx *ctx = NULL;
    if (fileManager->msgReceiver == NULL || !IsEpollDescValid(fileManager->epollfd)) {
        return;
    }
    ctx = (FileManagerMsgCtx *)calloc(1, sizeof(FileManagerMsgCtx));
    if (ctx == NULL) {
        return;
    }
    ctx->msgReceiver = fileManager->msgReceiver;
    ctx->msgType = msgType;
    ctx->context = fileManager->context;
    ctx->errCode = fileManager->errCode;
    if (PostEvent(fileManager->eventNodeChain, fileManager->epollfd, NotifyFileManagerMsgInner, ctx) != NSTACKX_EOK) {
        free(ctx);
        return;
    }
}

void NotifyFileListMsg(const FileListTask *fileList, FileManagerMsgType msgType)
{
    FileListMsgCtx *ctx = NULL;
    uint64_t bytesTransferred;
    if (fileList == NULL) {
        DFILE_LOGE(TAG, "NotifyFileListMsg fileList error");
        return;
    }

    if (fileList->msgReceiver == NULL || !IsEpollDescValid(fileList->epollfd)) {
        return;
    }
    ctx = (FileListMsgCtx *)calloc(1, sizeof(FileListMsgCtx));
    if (ctx == NULL) {
        return;
    }
    if (msgType == FILE_MANAGER_TRANS_IN_PROGRESS) {
        if (fileList->bytesTransferredLastRecord >= fileList->totalBytes) {
            free(ctx);
            return;
        }
        bytesTransferred = fileList->bytesTransferredLastRecord;
        ctx->msg.transferUpdate.bytesTransferred = bytesTransferred;
        ctx->msg.transferUpdate.totalBytes = fileList->totalBytes;
        ctx->msg.transferUpdate.transId = fileList->transId;
    }

    ctx->msgReceiver = fileList->msgReceiver;
    ctx->fileId = NSTACKX_RESERVED_FILE_ID;
    ctx->msgType = msgType;
    ctx->msg.errorCode = fileList->errCode;
    ctx->context = fileList->context;
    ctx->transId = fileList->transId;
    if (PostEvent(fileList->eventNodeChain, fileList->epollfd, NotifyFileListMsgInner, ctx) != NSTACKX_EOK) {
        free(ctx);
        return;
    }
}

void NotifyFileMsg(const FileListTask *fileList, uint16_t fileId, FileManagerMsgType msgType)
{
    FileListMsgCtx *ctx = NULL;
    if (fileList->msgReceiver == NULL || !IsEpollDescValid(fileList->epollfd) || fileId == 0 ||
        fileId > fileList->fileNum) {
        return;
    }
    ctx = (FileListMsgCtx *)calloc(1, sizeof(FileListMsgCtx));
    if (ctx == NULL) {
        return;
    }
    ctx->msgReceiver = fileList->msgReceiver;
    ctx->fileId = fileId;
    ctx->msgType = msgType;
    ctx->msg.errorCode = fileList->fileInfo[fileId - 1].errCode;
    ctx->context = fileList->context;
    ctx->transId = fileList->transId;
    if (PostEvent(fileList->eventNodeChain, fileList->epollfd, NotifyFileListMsgInner, ctx) != NSTACKX_EOK) {
        free(ctx);
        return;
    }
}

static FileListTask *PrepareOneTaskByStatus(FileManager *fileManager, uint32_t runStatus, uint8_t *isErrorOccurred)
{
    List *pos = NULL;
    List *tmp = NULL;
    FileListTask *fileListTask = NULL;
    uint8_t isFound = NSTACKX_FALSE;
    *isErrorOccurred = NSTACKX_FALSE;

    if (fileManager == NULL) {
        return NULL;
    }
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        *isErrorOccurred = NSTACKX_TRUE;
        return NULL;
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &fileManager->taskList.head) {
        fileListTask = (FileListTask *)pos;
        if (fileListTask->runStatus == runStatus) {
            if (fileListTask->isOccupied == NSTACKX_TRUE) {
                continue;
            }
            if (runStatus == FILE_LIST_STATUS_IDLE) {
                fileListTask->runStatus = FILE_LIST_STATUS_RUN;
                fileListTask->isOccupied = NSTACKX_TRUE;
            } else if (runStatus == FILE_LIST_STATUS_STOP) {
                ListRemoveNode(&fileListTask->list);
                fileManager->taskList.size--;
            }
            isFound = NSTACKX_TRUE;
            break;
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        *isErrorOccurred = NSTACKX_TRUE;
        if (runStatus != FILE_LIST_STATUS_STOP) {
            return NULL;
        }
    }

    if (isFound) {
        return fileListTask;
    }
    return NULL;
}

int32_t SetFileOffset(FileInfo *fileInfo, uint64_t fileOffset)
{
    if (fileInfo->fileOffset == fileOffset) {
        return NSTACKX_EOK;
    }
#ifdef BUILD_FOR_WINDOWS
    LARGE_INTEGER offset = { 0 };
    offset.QuadPart = fileOffset;
    if (SetFilePointerEx(fileInfo->fd, offset, &offset, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        DFILE_LOGE(TAG, "SetFilePointerEx error");
        return NSTACKX_EFAILED;
    }
#else
#endif
    fileInfo->fileOffset = fileOffset;
    return NSTACKX_EOK;
}

void CloseFile(DFileSession *session, FileInfo *fileInfo)
{
    if (fileInfo == NULL) {
        return;
    }
    if (fileInfo->fd != NSTACKX_INVALID_FD) {
#ifdef BUILD_FOR_WINDOWS
        (void)session;
        if (CloseHandle(fileInfo->fd) == 0) {
            DFILE_LOGE(TAG, "close handle error");
        }
#else
        if (DFileCloseFd(session, fileInfo->fd) != 0) {
            DFILE_LOGE(TAG, "close error");
        }
#endif
        fileInfo->fileOffset = 0;
        fileInfo->fd = NSTACKX_INVALID_FD;
    }
}

static uint64_t FileGetBytesTransferred(const FileInfo *fileInfo, uint8_t isSender)
{
    uint64_t lastBlockSize;
    uint64_t ret;
    if (fileInfo == NULL || fileInfo->fileSize == 0) {
        return 0;
    }
    if (isSender) {
        if (fileInfo->maxSequenceSend < 0) {
            return 0;
        }
        if (fileInfo->maxSequenceSend + 1 == fileInfo->totalBlockNum) {
            ret = fileInfo->fileSize;
        } else {
            ret = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)fileInfo->maxSequenceSend + 1);
        }
    } else {
        if (!fileInfo->isEndBlockReceived) {
            ret = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)fileInfo->receivedBlockNum);
        } else {
            lastBlockSize = fileInfo->fileSize % ((uint64_t)fileInfo->standardBlockSize);
            ret = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)fileInfo->receivedBlockNum - 1) + lastBlockSize;
        }
    }

    if (ret > fileInfo->fileSize) {
        ret = fileInfo->fileSize;
    }
    return ret;
}

uint64_t FileListGetBytesTransferred(const FileListTask *fileList, uint8_t isSender)
{
    uint32_t i;
    uint64_t ret = 0;
    if ((fileList->tarFlag == NSTACKX_TRUE) && (isSender == NSTACKX_TRUE)) {
        if (fileList->tarFileInfo.maxSequenceSend < 0) {
            return 0;
        }
        if ((fileList->tarFileInfo.maxSequenceSend + 1) == (int32_t)fileList->tarFileInfo.totalBlockNum) {
            ret = fileList->tarFileInfo.fileSize;
        } else {
            ret = ((uint64_t)fileList->tarFileInfo.standardBlockSize) *
                  ((uint64_t)fileList->tarFileInfo.maxSequenceSend + 1);
        }
        return ret;
    }

    for (i = 0; i < fileList->fileNum; i++) {
        ret += FileGetBytesTransferred(&fileList->fileInfo[i], isSender);
    }
    return ret;
}

static void ClearRecvFileList(FileListTask *fileList)
{
    BlockFrame *blockFrame = NULL;
    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        CloseFile((DFileSession *)fileList->context, &fileList->fileInfo[i]);
        free(fileList->fileInfo[i].fileName);
        fileList->fileInfo[i].fileName = NULL;
    }
    SemDestroy(&fileList->semStop);
    if (PthreadMutexLock(&fileList->mainloopBlockList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
    }
    while (fileList->mainloopBlockList.size > 0) {
        blockFrame = (BlockFrame *)ListPopFront(&fileList->mainloopBlockList.head);
        fileList->mainloopBlockList.size--;
        if (blockFrame != NULL) {
            free(blockFrame->fileDataFrame);
            free(blockFrame);
            blockFrame = NULL;
        }
    }
    if (PthreadMutexUnlock(&fileList->mainloopBlockList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
    }
    MutexListDestory(&fileList->mainloopBlockList);
    while (!ListIsEmpty(&fileList->ioBlockList)) {
        blockFrame = (BlockFrame *)ListPopFront(&fileList->ioBlockList);
        if (blockFrame == NULL) {
            continue;
        }
        free(blockFrame->fileDataFrame);
        free(blockFrame);
        blockFrame = NULL;
    }
    ClearCryptCtx(fileList->cryptPara.ctx);
    (void)memset_s(fileList, sizeof(FileListTask), 0, sizeof(FileListTask));
    free(fileList);
}

static void ClearAllUnclearedRecvFiles(const char *path, FileListTask *fileList)
{
    char *fullPath = NULL;
    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        if (fileList->fileInfo[i].specState == DFILE_SPEC_STATE_ISDIR) {
            fullPath = GetFullFilePath(path, fileList->fileInfo[i].fileName);
            if (fullPath != NULL) {
                DFileClearReceivedDir(fullPath, fileList->fileInfo[i].createDirStatus);
                free(fullPath);
            }
            continue;
        }
        CloseFile((DFileSession *)fileList->context, &fileList->fileInfo[i]);
        fullPath = GetFullFilePath(path, fileList->fileInfo[i].fileName);
        if (fullPath != NULL && fileList->fileInfo[i].toDelIfExist) {
            DFILE_LOGE(TAG, "going to remove incomplete file");
            if (DFileRemove((DFileSession *)fileList->context, fullPath) != 0) {
                DFILE_LOGE(TAG, "remove file failed. errno %d", errno);
            }
        }
        free(fullPath);
    }
}

static void ClearIncompleteRecvFiles(const char *path, FileListTask *fileList)
{
    char *fullPath = NULL;
    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        if (fileList->fileInfo[i].errCode == FILE_MANAGER_EOK &&
            fileList->fileInfo[i].receivedBlockNum == fileList->fileInfo[i].totalBlockNum) {
            continue;
        }
        if (fileList->fileInfo[i].specState == DFILE_SPEC_STATE_ISDIR) {
            fullPath = GetFullFilePath(path, fileList->fileInfo[i].fileName);
            if (fullPath != NULL) {
                DFileClearReceivedDir(fullPath, fileList->fileInfo[i].createDirStatus);
                free(fullPath);
            }
            continue;
        }
        CloseFile((DFileSession *)fileList->context, &fileList->fileInfo[i]);
        fullPath = GetFullFilePath(path, fileList->fileInfo[i].fileName);
        if (fullPath != NULL) {
            DFILE_LOGE(TAG, "going to remove incomplete file");
            if (DFileRemove((DFileSession *)fileList->context, fullPath) != 0) {
                DFILE_LOGE(TAG, "remove file failed. errno %d", errno);
            }
            free(fullPath);
        }
    }
}

static void FileInfoWriteInit(DFileSession *session, FileInfo *fileInfo, const char *path)
{
    char *fullPath = GetFullFilePath(path, fileInfo->fileName);
    if (fullPath == NULL) {
        DFILE_LOGE(TAG, "Can't get full path");
        fileInfo->errCode = FILE_MANAGER_ENOMEM;
        return;
    }
    if (TestAndCreateDirectory(session, fullPath) != NSTACKX_EOK) {
        free(fullPath);
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        DFILE_LOGE(TAG, "create directory failed");
        return;
    }
#ifdef BUILD_FOR_WINDOWS
    (void)session;
    wchar_t *wPath = UTF8ToUnicode(fullPath);
    fileInfo->fd = CreateFileW(wPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, 0);
    if (fileInfo->fd == INVALID_HANDLE_VALUE) {
        DFILE_LOGE(TAG, "CreateFile failed errno: %d", GetErrno());
        free(wPath);
        free(fullPath);
        return;
    }
    free(wPath);
#else
    uint8_t isTruncate = session->isMultiPath ? NSTACKX_FALSE : NSTACKX_TRUE;
    if (isTruncate) {
        fileInfo->fd = DFileOpenFd(session, fullPath, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR, 0);
    } else {
        fileInfo->fd = DFileOpenFd(session, fullPath, O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR, 0);
    }
#endif
    free(fullPath);
    if (fileInfo->fd == NSTACKX_INVALID_FD) {
        fileInfo->errCode = ConvertErrCode(errno);
        DFILE_LOGE(TAG, "can't open file, error(%d)", errno);
        return;
    }
    fileInfo->fileOffset = 0;
}

static int32_t DoWrite(FileInfo *fileInfo, uint8_t *payload, uint16_t length, uint64_t fileOffset)
{
    int32_t ret = 0;
    uint64_t theFileOffset = fileOffset;
    while (ret < length) {
#ifdef BUILD_FOR_WINDOWS
        DWORD written;
        OVERLAPPED ov;
        (void)memset_s(&ov, sizeof(ov), 0, sizeof(ov));
        ov.Offset = (DWORD)(theFileOffset & 0xFFFFFFFF);
        ov.OffsetHigh = (DWORD)(theFileOffset >> BITS_PER_DWORD);
        if (!WriteFile(fileInfo->fd, payload + ret, length - ret, &written, &ov)) {
#else
        ssize_t written = pwrite64(fileInfo->fd, payload + ret, length - ret, (off_t)theFileOffset);
        if (written < 0 && GetErrno() != EAGAIN) {
#endif
            break;
        }
        ret += written;
        theFileOffset += (uint64_t)written;
    }
    return ret;
}

static int32_t HandleRenameFile(DFileSession *session, FileInfo *fileInfo, FileListTask *fileListTask)
{
    bool isFileNeedRename;
    DFileRenamePara renamePara;
    (void)memset_s(&renamePara, sizeof(DFileRenamePara), 0, sizeof(DFileRenamePara));
    int32_t ret = RenameOneFileIfExisting(session, fileInfo->fileName, &isFileNeedRename, fileListTask, &renamePara);
    if (isFileNeedRename && ret == NSTACKX_EOK) {
        free(fileInfo->fileName);
        fileInfo->fileName = strdup(renamePara.newFileName);
        if (fileInfo->fileName == NULL) {
            DFILE_LOGE(TAG, "fileName strdup error");
            return NSTACKX_EFAILED;
        }
    }
    if (ret != NSTACKX_EOK) {
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        DFileTransErrorCode errorCode = (ret == NSTACKX_EEXIST) ? DFILE_TRANS_FILE_EXIST : DFILE_TRANS_FILE_RENAME_FAIL;
        DFILE_LOGE(TAG, "RenameOneFileIfExisting failed, fileId %d errCod %d", fileInfo->fileId, errorCode);
        RenameOneFileNotifyError(session, fileListTask->transId, DFILE_TRANS_MSG_FILE_RECEIVE_FAIL, errorCode);
        return ret;
    }

    return NSTACKX_EOK;
}

static int32_t WriteToFile(FileInfo *fileInfo, uint32_t blockSequence, uint16_t length, uint8_t *payload,
    FileListTask *fileListTask)
{
    uint64_t fileOffset;
    int32_t ret = 0;
    DFileSession *session = fileListTask->context;

    if (CapsNoRW(session)) {
        goto END;
    }

    if (fileInfo->fd == NSTACKX_INVALID_FD) {
        ret = HandleRenameFile(session, fileInfo, fileListTask);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        FileInfoWriteInit(session, fileInfo, fileListTask->storagePath);
        if (fileInfo->fd == NSTACKX_INVALID_FD) {
            return NSTACKX_EFAILED;
        }
        fileInfo->toDelIfExist = true;
    }
    if (fileInfo->fileSize == 0 || payload == NULL || length == 0) {
        return NSTACKX_EOK;
    }
    fileOffset = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)blockSequence);
    fileOffset += fileInfo->startOffset;
    if (SetFileOffset(fileInfo, fileOffset) != NSTACKX_EOK) {
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        DFILE_LOGE(TAG, "set file offset failed");
        return NSTACKX_EFAILED;
    }
    ret = DoWrite(fileInfo, payload, length, fileOffset);
    if (ret < length) {
        fileInfo->errCode = ConvertErrCode(GetErrno());
        DFILE_LOGE(TAG, "write error %d write %d target %hu", GetErrno(), ret, length);
        return NSTACKX_EFAILED;
    }
    fileInfo->fileOffset += (uint64_t)ret;
END:
    if (++fileInfo->receivedBlockNum == fileInfo->totalBlockNum) {
        fileInfo->isEndBlockReceived = NSTACKX_TRUE;
    }
    return NSTACKX_EOK;
}

static bool IsLengthLegal(FileListTask *fileList, uint16_t length)
{
    if (length > fileList->maxFrameLength) {
        DFILE_LOGE(TAG, "illegal length: (%hu), maxFrameLength: (%hu)", length, fileList->maxFrameLength);
        return false;
    }
    if (CapsLinkSeq(fileList->context)) {
        return length > sizeof(FileDataFrameZS) - sizeof(DFileFrameHeader);
    }
    return length > sizeof(FileDataFrame) - sizeof(DFileFrameHeader);
}

static int32_t GetFrameHearderInfo(FileListTask *fileListTask, BlockFrame *blockFrame, uint16_t *fileId,
    uint32_t *blockSequence, uint16_t *payloadLength)
{
    uint16_t transId, length;

    transId = ntohs(blockFrame->fileDataFrame->header.transId);
    *fileId = ntohs(blockFrame->fileDataFrame->fileId);
    *blockSequence = ntohl(blockFrame->fileDataFrame->blockSequence);
    length = ntohs(blockFrame->fileDataFrame->header.length);
    if (transId != fileListTask->transId || *fileId > fileListTask->fileNum || *fileId == 0) {
        DFILE_LOGE(TAG, "illegal transId (%hu) or fileId (%hu)", transId, *fileId);
        return NSTACKX_EFAILED;
    } else {
        FileInfo *info = &fileListTask->fileInfo[*fileId - 1];
        if (info->receivedBlockNum == info->totalBlockNum) {
            DFILE_LOGI(TAG, "fileId (%hu) has already finished written totalBlockNum %u", *fileId, info->totalBlockNum);
            *payloadLength = 0;
            return NSTACKX_EOK;
        }
    }

    if (*blockSequence >= fileListTask->fileInfo[*fileId - 1].totalBlockNum || !IsLengthLegal(fileListTask, length)) {
        DFILE_LOGE(TAG, "block sequence or length is illegal");
        fileListTask->errCode = FILE_MANAGER_LIST_EBLOCK;
        return NSTACKX_EFAILED;
    }

    if (CapsLinkSeq(fileListTask->context)) {
        *payloadLength = length + sizeof(DFileFrameHeader) - sizeof(FileDataFrameZS);
    } else {
        *payloadLength = length + sizeof(DFileFrameHeader) - sizeof(FileDataFrame);
    }
    return NSTACKX_EOK;
}

static void UpdateFileListRecvStatus(FileManager *fileManager, FileListTask *fileList, FileInfo *fileInfo, int32_t ret)
{
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "WriteToFile error:transId %u, fileId %u erroCode %d",
            fileList->transId, fileInfo->fileId, fileInfo->errCode);
        CloseFile((DFileSession *)fileList->context, fileInfo);
        fileList->recvFileProcessed++;
        NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_RECEIVE_FAIL);
        return;
    }
    if (fileInfo->receivedBlockNum < fileInfo->totalBlockNum) {
        if (fileInfo->receivedBlockNum > 0 && fileInfo->hasSetProcess == NSTACKX_FALSE) {
            NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_RECEIVE_PROCESSING);
            fileInfo->hasSetProcess = NSTACKX_TRUE;
        }
        return;
    }
    fileList->recvFileProcessed++;
    if (fileList->recvFileProcessed == fileList->fileNum) {
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_IN_PROGRESS);
    }
    NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_RECEIVE_SUCCESS);
    if (!CapsNoRW(fileManager->context) && fileList->noSyncFlag == NSTACKX_FALSE && fileInfo->isEndBlockReceived) {
        FileSync(fileInfo);
    }
    CloseFile((DFileSession *)fileList->context, fileInfo);
}

static int32_t PayLoadDecrypt(uint8_t **payLoad, uint16_t *payloadLength, FileListTask *fileList,
                              FileInfo *fileInfo, uint8_t **buffer)
{
#if DFILE_SUPPORT_ENCRYPT
    uint32_t dataLen;
    if (fileList->cryptPara.keylen > 0 && (*payloadLength) > 0) {
        *buffer = (uint8_t *)calloc(*payloadLength, 1);
        if (*buffer == NULL) {
            fileList->errCode = FILE_MANAGER_ENOMEM;
            return NSTACKX_ENOMEM;
        }
        dataLen = AesGcmDecrypt((*payLoad), *payloadLength, &fileList->cryptPara, *buffer, *payloadLength);
        if (dataLen == 0) {
            fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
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

static int32_t CalculateCrcValue(FileListTask *fileList, BlockFrame *blockFrame,
    uint8_t *payLoad, uint16_t payloadLength, uint32_t originalCrc)
{
    DFileSession *session = (DFileSession *)fileList->context;
    uint32_t crcValue;
    if ((session != NULL) && (CapsCrcCheck(session)) && (fileList->cryptPara.keylen > 0)) {
        crcValue = DFileCheckSum32(payLoad, payloadLength);
        if (crcValue != originalCrc) {
            LOGI(TAG, "new crc is not equal original crc");
            if (CapsLinkSeq(session)) {
                NotifyTransAddRetryNodeZS(session, (DFileFrame *)blockFrame->fileDataFrame, blockFrame->socketIndex);
            } else {
                NotifyTransAddRetryNode(session, (DFileFrame *)blockFrame->fileDataFrame, 1);
            }
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static uint32_t GetOriginalCrcValue(DFileSession *session, FileListTask *fileList, uint8_t *payLoad,
    uint16_t payloadLength)
{
    uint32_t originalCrc = 0;

    if ((session != NULL) && (CapsCrcCheck(session)) && (fileList->cryptPara.keylen > 0)) {
        originalCrc = *((uint32_t *)(payLoad + payloadLength));
    }

    return originalCrc;
}

static inline uint8_t* CalculatePayloadAddr(const FileManager *fileManager, const BlockFrame *blockFrame)
{
    if (CapsLinkSeq(fileManager->context)) {
        return ((FileDataFrameZS *)(void *)blockFrame->fileDataFrame)->blockPayload;
    } else {
        return blockFrame->fileDataFrame->blockPayload;
    }
}

static int32_t CheckHeaderEnc(BlockFrame* blockFrame, const uint8_t* payload, uint16_t fileId, uint32_t blockSequence)
{
    uint16_t transId = ntohs(blockFrame->fileDataFrame->header.transId);
    uint16_t decryptFileId, decryptTransId;
    uint32_t decryptBlockSequence;
    size_t offset = 0;
    int32_t ret = NSTACKX_EOK;

    if (payload == NULL) {
        DFILE_LOGI(TAG, "payload is null. transId/%hu fileId/%hu blockSequence/%u", transId, fileId, blockSequence);
        return NSTACKX_EOK;
    }

    decryptFileId = ntohs(*(uint16_t*)(payload + offset));
    offset += sizeof(decryptFileId);
    decryptBlockSequence = ntohl(*(uint32_t*)(payload + offset));
    offset += sizeof(decryptBlockSequence);
    decryptTransId = ntohs(*(uint16_t*)(payload + offset));
    if (fileId != decryptFileId || blockSequence != decryptBlockSequence || transId != decryptTransId) {
        blockFrame->fileDataFrame->header.transId = htons(decryptTransId);
        blockFrame->fileDataFrame->fileId = htons(decryptFileId);
        blockFrame->fileDataFrame->blockSequence = htonl(decryptBlockSequence);
        DFILE_LOGE(TAG, "check header enc failed. fileId %u/%u blockSequence %u/%u transId %u/%u", fileId,
            decryptFileId, blockSequence, decryptBlockSequence, transId, decryptTransId);
        ret = NSTACKX_EFAILED;
    }
    return ret;
}

static void CheckNotifyKeyNotSame(DFileSession* session, FileListTask* fileList, FileInfo* fileInfo)
{
    session->decContinuousError++;
    if (!session->decSuccess && (session->decContinuousError > DEC_ERROR_MAX)) {
        NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_RECEIVE_FAIL);
    }
}

static int32_t WriteSingleBlockFrame(FileManager *fileManager, FileListTask *fileListTask, BlockFrame *blockFrame)
{
    FileInfo *fileInfo = NULL;
    uint16_t fileId, payloadLength = 0;
    uint32_t blockSequence, originalCrc;
    uint8_t *payLoad = NULL, *buffer = NULL;
    int32_t ret = NSTACKX_EFAILED;
    DFileSession *session = fileManager->context;
    uint16_t headerEncLen = UseHeaderEnc(session) ? GetHeaderEncLen() : 0;

    if (GetFrameHearderInfo(fileListTask, blockFrame, &fileId, &blockSequence, &payloadLength) != NSTACKX_EOK) {
        fileListTask->errCode = FILE_MANAGER_LIST_EBLOCK;
        return NSTACKX_EFAILED;
    }
    if (payloadLength == 0) {
        return NSTACKX_EOK;
    }

    if ((session != NULL) && (CapsCrcCheck(session)) && (fileListTask->cryptPara.keylen > 0)) {
        payloadLength = payloadLength - DFILE_CHECKSUM_LENGTH;
    }

    fileInfo = &fileListTask->fileInfo[fileId - 1];
    if (fileInfo->errCode != FILE_MANAGER_EOK) {
        return NSTACKX_EOK;
    }

    payLoad = CalculatePayloadAddr(fileManager, blockFrame);

    originalCrc = GetOriginalCrcValue(session, fileListTask, payLoad, payloadLength);
    if (PayLoadDecrypt(&payLoad, &payloadLength, fileListTask, fileInfo, &buffer) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "decrypt failed");
        CheckNotifyKeyNotSame(session, fileListTask, fileInfo);
        return NSTACKX_EFAILED;
    }

    if (headerEncLen > 0) {
        if (payloadLength < headerEncLen || CheckHeaderEnc(blockFrame, payLoad, fileId, blockSequence) != NSTACKX_EOK) {
            free(buffer);
            DFILE_LOGE(TAG, "frame check failed, drop it");
            return NSTACKX_EFAILED;
        }
    }

    if (!session->decSuccess) {
        session->decSuccess = NSTACKX_TRUE;
    }

    if (CalculateCrcValue(fileListTask, blockFrame, payLoad, payloadLength, originalCrc) != NSTACKX_EOK) {
        free(buffer);
        return NSTACKX_EOK;
    }

    if (payLoad != NULL) {
        payloadLength -= headerEncLen;
        ret = WriteToFile(fileInfo, blockSequence, payloadLength, payLoad + headerEncLen, fileListTask);
        if (ret == NSTACKX_EOK) {
            fileManager->iowBytes += (uint64_t)payloadLength;
        }
    }
    UpdateFileListRecvStatus(fileManager, fileListTask, fileInfo, ret);
    free(buffer);
    return ret;
}

static int32_t WriteBlockFrame(FileManager *fileManager, FileListTask *fileListTask)
{
    BlockFrame *blockFrame = NULL;
    while (!ListIsEmpty(&fileListTask->ioBlockList)) {
        if (CheckManager(fileManager) != NSTACKX_EOK || CheckFilelist(fileListTask) != NSTACKX_EOK) {
            break;
        }
        blockFrame = (BlockFrame *)ListPopFront(&fileListTask->ioBlockList);
        if (blockFrame == NULL) {
            DFILE_LOGE(TAG, "get a null block");
            continue;
        }
        if (WriteSingleBlockFrame(fileManager, fileListTask, blockFrame) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "write block frame failed");
            if (fileListTask->errCode != NSTACKX_EOK) {
                goto L_ERR_FILE_MANAGER;
            }
        }

        free(blockFrame->fileDataFrame);
        free(blockFrame);
        blockFrame = NULL;

        if (fileListTask->ioBlockListSize > 0) {
            fileListTask->ioBlockListSize--;
        }
    }
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    free(blockFrame->fileDataFrame);
    free(blockFrame);
    return NSTACKX_EFAILED;
}

static int32_t SwapRecvBlockListHead(MutexList *mutexList, uint8_t *isEmpty, List *newHead, uint32_t *size)
{
    List *front = NULL;
    List *back = NULL;
    *isEmpty = NSTACKX_FALSE;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == 0) {
        *isEmpty = NSTACKX_TRUE;
    } else {
        front = mutexList->head.next;
        back = mutexList->head.prev;
        newHead->next = front;
        newHead->prev = back;
        front->prev = newHead;
        back->next = newHead;
        ListInitHead(&mutexList->head);
        *size = mutexList->size;
        mutexList->size = 0;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static uint32_t SupSharePath(char *tmp, uint32_t tmpLen, const char *path, uint32_t pathLen)
{
    static const char SHARE_SEPARATOR = '\\';
    static const uint8_t SHARE_SEPARATOR_NUM = 2;
    if (pathLen < SHARE_SEPARATOR_NUM || path[0] != SHARE_SEPARATOR || path[1] != SHARE_SEPARATOR) {
        return 0;
    }

    char* pos = strchr(path + SHARE_SEPARATOR_NUM, SHARE_SEPARATOR);
    if (pos == NULL) {
        LOGW(TAG, "unknown share path");
        return 0;
    }
    uint32_t n = (uint32_t)(pos - path) + 1;
    if (strncpy_s(tmp, tmpLen, path, n) != EOK) {
        (void)memset_s(tmp, tmpLen, 0, tmpLen);
        LOGE(TAG, "strcpy failed. errno %d", errno);
        return 0;
    }
    return n;
}

int32_t TestAndCreateDirectory(const DFileSession *session, const char *path)
{
    uint32_t len, i;
    char *tmp = NULL;
    int32_t ret;

    if (path == NULL || strlen(path) == 0) {
        return NSTACKX_EINVAL;
    }
    if (CheckOpenAndCloseFdFunc(session)) {
        return NSTACKX_EOK;
    }
    len = (uint32_t)strlen(path);

    tmp = (char *)calloc(len + 1, sizeof(char));
    if (tmp == NULL) {
        LOGE(TAG, "tmp calloc error");
        return NSTACKX_EFAILED;
    }

    for (i = SupSharePath(tmp, len + 1, path, len); i < len; i++) {
        tmp[i] = path[i];
        if (tmp[i] != PATH_SEPARATOR) {
            continue;
        }

        if (DFileAccess(tmp, 0) == -1) {
            ret = DFileMkdir(tmp, DEFAULT_NEW_PATH_AUTHORITY);
            if (ret == -1 && errno != EEXIST) {
                LOGI(TAG, "mkdir failed(%d)", errno);
                free(tmp);
                return NSTACKX_EFAILED;
            }
        }
    }
    free(tmp);
    return NSTACKX_EOK;
}

static int32_t GenerateEmptyDir(FileListTask *fileList, FileInfo *fileInfo)
{
    char *dir = GetFullFilePath(fileList->storagePath, fileInfo->fileName);
    if (dir == NULL) {
        DFILE_LOGE(TAG, "Can't get full path");
        return NSTACKX_EFAILED;
    }

    if (TestAndCreateDirectory((DFileSession *)fileList->context, dir) != NSTACKX_EOK) {
        free(dir);
        DFILE_LOGE(TAG, "create directory failed");
        return NSTACKX_EFAILED;
    }

    int32_t ret = DFileCreateReceivedDir(dir, &(fileInfo->createDirStatus));
    free(dir);
    return ret;
}

static void GenerateAllEmptyFiles(FileListTask *fileList)
{
    FileInfo *fileInfo = NULL;
    int32_t ret;
    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        if (fileList->fileInfo[i].fileSize > 0) {
            continue;
        }
        fileInfo = &fileList->fileInfo[i];
        if (fileInfo->specState == DFILE_SPEC_STATE_OPEN_FAIL) {
            continue;
        }
        if (fileInfo->specState == DFILE_SPEC_STATE_ISDIR) {
            ret = GenerateEmptyDir(fileList, fileInfo);
        } else {
            ret = WriteToFile(fileInfo, 0, 0, NULL, fileList);
            CloseFile((DFileSession *)fileList->context, fileInfo);
        }
        fileList->recvFileProcessed++;

        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Create empty file error: transId %u, fileId %u", fileList->transId, fileInfo->fileId);
            NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_RECEIVE_FAIL);
            fileList->errCode = FILE_MANAGER_FILE_EOTHER;
            return;
        } else {
            DFILE_LOGI(TAG, "Create empty file success: transId %u, fileId %u", fileList->transId, fileInfo->fileId);
            NotifyFileMsg(fileList, fileList->fileInfo[i].fileId, FILE_MANAGER_RECEIVE_SUCCESS);
        }
    }
}

static void FileListRefreshFileRecvStatus(FileListTask *fileList)
{
    if (fileList->recvFileProcessed >= fileList->fileNum) {
        return;
    }

    for (uint16_t i = 0; i < fileList->fileNum; i++) {
        if (FileGetRecvStatus(&fileList->fileInfo[i]) == STATE_RECEIVE_ONGOING) {
            fileList->fileInfo[i].errCode = FILE_MANAGER_FILE_EOTHER;
            DFILE_LOGE(TAG, "file list will be stopped and set incompleted file %u to fail",
                       fileList->fileInfo[i].fileId);
            NotifyFileMsg(fileList, fileList->fileInfo[i].fileId, FILE_MANAGER_RECEIVE_FAIL);
        }
    }
    fileList->recvFileProcessed = fileList->fileNum;
}

static void RecvTaskProcess(FileManager *fileManager, FileListTask *fileListTask)
{
    uint8_t isEmpty = NSTACKX_FALSE;

    while (NSTACKX_TRUE) {
        if (CheckManager(fileManager) != NSTACKX_EOK || CheckFilelist(fileListTask) != NSTACKX_EOK ||
            fileListTask->recvFileProcessed >= fileListTask->fileNum) {
            break;
        }

        if (!fileListTask->isRecvEmptyFilesCreated) {
            GenerateAllEmptyFiles(fileListTask);
            fileListTask->isRecvEmptyFilesCreated = NSTACKX_TRUE;
            continue;
        }

        SemWait(&fileListTask->semStop);
        if (CheckManager(fileManager) != NSTACKX_EOK || CheckFilelist(fileListTask) != NSTACKX_EOK) {
            break;
        }
        if (SwapRecvBlockListHead(&fileListTask->mainloopBlockList, &isEmpty, &fileListTask->ioBlockList,
            &(fileListTask->ioBlockListSize)) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Swap receive block list head error:transId %u", fileListTask->transId);
            fileListTask->errCode = FILE_MANAGER_EMUTEX;
            break;
        }
        if (isEmpty) {
            if (fileListTask->allFileDataReceived) {
                fileListTask->dataWriteTimeoutCnt++;
            }
            if (fileListTask->dataWriteTimeoutCnt > NSTACKX_MAX_DATA_FWRITE_TIMEOUT_COUNT) {
                fileListTask->errCode = FILE_MANAGER_FILE_EOTHER;
                DFILE_LOGE(TAG, "some frames may lost or illegal and stop this file list");
                break;
            }
            continue;
        } else {
            fileListTask->dataWriteTimeoutCnt = 0;
        }
        if (WriteBlockFrame(fileManager, fileListTask) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "WriteBlockFrame error");
            continue;
        }
    }
    FileListRefreshFileRecvStatus(fileListTask);
    if (fileListTask->errCode != FILE_MANAGER_EOK) {
        NotifyFileListMsg(fileListTask, FILE_MANAGER_RECEIVE_FAIL);
        DFILE_LOGE(TAG, "recv task process failed");
    }
}

static bool CheckAllFilesDone(FileListTask *fileListTask)
{
    bool allFilesDone = true;
    for (uint32_t i = 0; i < fileListTask->fileNum; i++) {
        if (fileListTask->fileInfo[i].errCode == FILE_MANAGER_EOK &&
            fileListTask->fileInfo[i].receivedBlockNum == fileListTask->fileInfo[i].totalBlockNum) {
            continue;
        }
        allFilesDone = false;
        break;
    }
    return allFilesDone;
}

static void ClearFileList(FileManager *fileManager, FileListTask *fileListTask)
{
    if (fileManager->isSender) {
        ClearSendFileList(fileManager, fileListTask);
    } else {
        if (!CheckAllFilesDone(fileListTask)) {
            DFileSession *session = (DFileSession *)fileManager->context;
            if (session->clearPolicy == CLEAR_POLICY_ALL) {
                ClearAllUnclearedRecvFiles(fileListTask->storagePath, fileListTask);
            } else if (session->clearPolicy == CLEAR_POLICY_NOT_COMPLETE) {
                ClearIncompleteRecvFiles(fileListTask->storagePath, fileListTask);
            }
        }
        ClearRecvFileList(fileListTask);
    }
}

static void BindFileManagerThreadToTargetCpu(FileManager *fileManager, uint32_t idx)
{
    int32_t cpu;
    int32_t cpus = GetCpuNum();
    if (cpus >= FIRST_CPU_NUM_LEVEL) {
        return;
    } else if (cpus >= SECOND_CPU_NUM_LEVEL) {
        if (fileManager->isSender) {
            cpu = CPU_IDX_0;
        } else {
            cpu = CPU_IDX_2 + (int32_t)idx % FILE_MANAGER_THREADS_BINDED_CPU_NUM;
        }
    } else if (cpus >= THIRD_CPU_NUM_LEVEL) {
        if (fileManager->isSender) {
            cpu = CPU_IDX_0;
        } else {
            cpu = CPU_IDX_1;
        }
    } else {
        return;
    }
    StartThreadBindCore(cpu);
}

typedef struct {
    FileManager *fileManager;
    uint32_t threadIdx;
} FileManagerThreadCtx;

static void SetIOThreadName(uint32_t threadIdx)
{
    char name[MAX_THREAD_NAME_LEN] = {0};
    if (sprintf_s(name, sizeof(name), "%s%u", DFFILE_IO_THREAD_NAME_PREFIX, threadIdx) < 0) {
        DFILE_LOGE(TAG, "sprintf io thead name failed");
    }
    SetThreadName(name);
    DFILE_LOGI(TAG, "IO thread %u start", threadIdx);
}

static void DoTaskProcess(FileManager *fileManager, FileListTask *fileList)
{
    ClockGetTime(CLOCK_MONOTONIC, &fileList->lastRecordTime);
    if (fileManager->isSender) {
        SendTaskProcess(fileManager, fileList);
    } else {
        RecvTaskProcess(fileManager, fileList);
    }
}

static void FileManagerPre(FileManager *fileManager, uint32_t threadIdx)
{
    SetIOThreadName(threadIdx);
    SetMaximumPriorityForThread();
    SetTidToBindInfo(fileManager->context, threadIdx);
}

static void AfterTaskProcess(FileManager *fileManager, FileListTask *fileList)
{
    fileList->isOccupied = NSTACKX_FALSE;
    SemPost(&fileManager->semTaskListNotEmpty);
}

static void *FileManagerThread(void *arg)
{
    FileManagerThreadCtx *ctx = (FileManagerThreadCtx *)arg;
    FileManager *fileManager = ctx->fileManager;
    uint32_t threadIdx = ctx->threadIdx;
    free(ctx);
    uint8_t isErrorOccurred = NSTACKX_FALSE;
    FileListTask *fileListTask = NULL;
    uint8_t isBind = NSTACKX_FALSE;
    FileManagerPre(fileManager, threadIdx);
    while (fileManager->runStatus == FILE_MANAGE_RUN) {
        SemWait(&fileManager->semTaskListNotEmpty);
        if (fileManager->runStatus != FILE_MANAGE_RUN) {
            break;
        }
        uint8_t isStopTaskDetached = NSTACKX_FALSE;
        fileListTask = PrepareOneTaskByStatus(fileManager, FILE_LIST_STATUS_STOP, &isErrorOccurred);
        if (isErrorOccurred) {
            fileManager->errCode = FILE_MANAGER_EMUTEX;
            NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
            DFILE_LOGE(TAG, "error occuerd when get stop file list");
        }
        if (fileListTask != NULL) {
            isStopTaskDetached = NSTACKX_TRUE;
            DFILE_LOGI(TAG, "Thread %u is clearing fileListTask %u", threadIdx, fileListTask->transId);
            ClearFileList(fileManager, fileListTask);
        }
        if (isErrorOccurred || isStopTaskDetached) {
            continue;
        }

        fileListTask = PrepareOneTaskByStatus(fileManager, FILE_LIST_STATUS_IDLE, &isErrorOccurred);
        if (isErrorOccurred) {
            fileManager->errCode = FILE_MANAGER_EMUTEX;
            NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
            DFILE_LOGE(TAG, "error occuerd when get idle file list");
            continue;
        }
        if (fileListTask == NULL || fileListTask->errCode != FILE_MANAGER_EOK) {
            continue;
        }
        DFILE_LOGI(TAG, "Thread %u is processing for fileListTask %u", threadIdx, fileListTask->transId);
        if (isBind == NSTACKX_FALSE && fileManager->transFlag == NSTACKX_TRUE) {
            BindFileManagerThreadToTargetCpu(fileManager, threadIdx);
            isBind = NSTACKX_TRUE;
        }
        DoTaskProcess(fileManager, fileListTask);
        AfterTaskProcess(fileManager, fileListTask);
    }
    return NULL;
}

static void WakeAllThread(FileManager *fileManager)
{
    uint32_t i;
    List *list = NULL;
    FileListTask *fileList = NULL;
    SendBlockFrameListPara *para = NULL;
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        SemPost(&fileList->semStop);
        if (!CapsLinkSeq(fileManager->context)) {
            para = &fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx];
            SemPost(&para->semBlockListNotFull);
        }
    }
    if (CapsLinkSeq(fileManager->context)) {
        for (uint16_t j = 0; j < fileManager->sendFrameListNum; j++) {
            para = &fileManager->sendBlockFrameListPara[j];
            SemPost(&para->semBlockListNotFull);
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return;
    }
    for (i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        SemPost(&fileManager->semTaskListNotEmpty);
    }
}

void StopFileManagerThreads(FileManager *fileManager)
{
    uint32_t i;
    uint32_t tryNum;

    if (fileManager == NULL || fileManager->runStatus == FILE_MANAGE_DESTROY) {
        return;
    }

    fileManager->runStatus = FILE_MANAGE_DESTROY;
    for (tryNum = 0; tryNum < THREAD_QUIT_TRY_TIMES; tryNum++) {
        WakeAllThread(fileManager);
    }

    for (i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        PthreadJoin(fileManager->fileManagerTid[i], NULL);
        DFILE_LOGI(TAG, "Total thread %u: %u quit", NSTACKX_FILE_MANAGER_THREAD_NUM, i + 1);
        fileManager->fileManagerTid[i] = INVALID_TID;
    }
}

static int32_t CreateFMThread(FileManager *fileManager)
{
    uint32_t i;
    FileManagerThreadCtx *ctx = NULL;

    for (i = 0; i < NSTACKX_FILE_MANAGER_THREAD_NUM; i++) {
        ctx = (FileManagerThreadCtx *)calloc(1, sizeof(FileManagerThreadCtx));
        if (ctx == NULL) {
            DFILE_LOGE(TAG, "the %u ctx create failed", i + 1);
            goto L_ERR_FILEMANAGER;
        }
        ctx->fileManager = fileManager;
        ctx->threadIdx = i;
        int ret = PthreadCreate(&fileManager->fileManagerTid[i], NULL, FileManagerThread, ctx);
        if (ret != 0) {
            DFILE_LOGE(TAG, "the %u thread create failed, ret %d", i + 1, ret);
            free(ctx);
            goto L_ERR_FILEMANAGER;
        }
    }
    return NSTACKX_EOK;

L_ERR_FILEMANAGER:
    fileManager->runStatus = FILE_MANAGE_DESTROY;
    for (int32_t j = 0; j < NSTACKX_FILE_MANAGER_THREAD_NUM; j++) {
        SemPost(&fileManager->semTaskListNotEmpty);
    }
    while (i > 0) {
        PthreadJoin(fileManager->fileManagerTid[i - 1], NULL);
        i--;
    }
    return NSTACKX_EFAILED;
}

uint16_t GetStandardBlockSize(const FileManager *fileManager)
{
    uint32_t standardBlockSize;
    DFileSession *session = fileManager->context;

    if (fileManager->maxFrameLength <= offsetof(FileDataFrame, blockPayload)) {
        return 0;
    }
    if (CapsLinkSeq(fileManager->context)) {
        standardBlockSize = fileManager->maxFrameLength - offsetof(FileDataFrameZS, blockPayload);
    } else {
        standardBlockSize = fileManager->maxFrameLength - offsetof(FileDataFrame, blockPayload);
    }
    if (fileManager->keyLen > 0) {
        if (standardBlockSize <= GCM_ADDED_LEN + DFILE_CHECKSUM_LENGTH) {
            return 0;
        }
        standardBlockSize -= GCM_ADDED_LEN;
        if ((session != NULL) && CapsCrcCheck(session)) {
            standardBlockSize -= DFILE_CHECKSUM_LENGTH;
        }
    }
    if (UseHeaderEnc(session)) {
        uint16_t headerEncLen = GetHeaderEncLen();
        if (standardBlockSize < headerEncLen) {
            DFILE_LOGE(TAG, "standardBlockSize/%u less than headerEncLen/%u", standardBlockSize, headerEncLen);
            return 0;
        }
        standardBlockSize -= headerEncLen;
    }
    if (standardBlockSize == 0) {
        DFILE_LOGE(TAG, "standardBlockSize is 0!");
    }
    return (uint16_t)standardBlockSize;
}

#if DFILE_SUPPORT_ENCRYPT
int32_t SetCryptPara(FileListTask *fileList, const uint8_t key[], uint32_t keyLen)
{
    uint32_t keyLenNew = keyLen;
    if (CapsChaCha(fileList->context)) {
        fileList->cryptPara.cipherType = CIPHER_CHACHA;
    } else {
        fileList->cryptPara.cipherType = CIPHER_AES_GCM;
        keyLenNew = AES_128_KEY_LENGTH;
    }

    if (memcpy_s(fileList->cryptPara.key, sizeof(fileList->cryptPara.key), key, keyLenNew) != EOK) {
        DFILE_LOGE(TAG, "memcpy key failed");
        return NSTACKX_EFAILED;
    }
    fileList->cryptPara.keylen = keyLenNew;

    uint32_t aadLen = sizeof(fileList->cryptPara.aad);
    if (memset_s(fileList->cryptPara.aad, aadLen, GCM_AAD_CHAR, aadLen) != EOK) {
        LOGE(TAG, "memset aad failed");
        return NSTACKX_EFAILED;
    }
    fileList->cryptPara.aadLen = aadLen;
    fileList->cryptPara.ctx = CreateCryptCtx();
    if (fileList->cryptPara.ctx == NULL) {
        DFILE_LOGE(TAG, "failed to create crypt ctx");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "set encrypt/decrypt type is %d", fileList->cryptPara.cipherType);
    return NSTACKX_EOK;
}
#endif

/*
 * Note that this interface is only called by dfile main thread now. If other thread wants to call it, must be very
 * careful about thread-safety.
 */
FileListTask *GetFileListById(MutexList *taskList, uint16_t transId, uint8_t *isErrorOccurred)
{
    List *list = NULL;
    FileListTask *fileList = NULL;
    uint8_t isFound = NSTACKX_FALSE;
    if (isErrorOccurred != NULL) {
        *isErrorOccurred = NSTACKX_FALSE;
    }
    if (taskList == NULL) {
        return NULL;
    }
    if (PthreadMutexLock(&taskList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &taskList->head) {
        fileList = (FileListTask *)list;
        /* If the target filelist has been stopped, it will not be accessible by other thread. */
        if (fileList->transId == transId && fileList->runStatus != FILE_LIST_STATUS_STOP) {
            isFound = NSTACKX_TRUE;
            break;
        }
    }
    if (PthreadMutexUnlock(&taskList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }
    if (isFound) {
        return fileList;
    }
    return NULL;
L_ERR_FILE_MANAGER:
    if (isErrorOccurred != NULL) {
        *isErrorOccurred = NSTACKX_TRUE;
    }
    return NULL;
}

int32_t GetFileBlockListSize(MutexList *taskList, uint32_t *mainloopListSize, uint32_t *ioListSize)
{
    List *list = NULL;
    FileListTask *fileList = NULL;
    uint32_t mainloopSum = 0;
    uint32_t ioSum = 0;

    if (taskList == NULL) {
        *mainloopListSize = 0;
        *ioListSize = 0;
        return NSTACKX_EOK;
    }
    if (PthreadMutexLock(&taskList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &taskList->head) {
        fileList = (FileListTask *)list;
        /* If the target filelist has been stopped, it will not be accessible by other thread. */
        if (fileList->runStatus != FILE_LIST_STATUS_STOP) {
            mainloopSum += fileList->mainloopBlockList.size;
            ioSum += fileList->ioBlockListSize;
        }
    }
    if (PthreadMutexUnlock(&taskList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }
    *mainloopListSize = mainloopSum;
    *ioListSize = ioSum;
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    return NSTACKX_EFAILED;
}

void RefreshBytesTransFerred(FileManager *fileManager, BlockFrame *block)
{
    uint32_t len = 0;
    DFileFrameHeader *header = NULL;

    while (block) {
        header = (DFileFrameHeader *)(void *)block->fileDataFrame;
        len += ntohs(header->length) + sizeof(DFileFrameHeader);
        if (CapsLinkSeq(fileManager->context)) {
            len -= sizeof(FileDataFrameZS);
        } else {
            len -= sizeof(FileDataFrame);
        }
        block = (BlockFrame *)(void *)(block->list.next);
    }
    if (len == 0) {
        return;
    }
    if (NSTACKX_ATOM_ADD_RETURN(&fileManager->bytesTransferredInCurPeriod, (int32_t)len) >=
        (NSTACKX_MEGA_BYTES * MEGA_BYTES_TRANSFER_NOTICE_THRESHOLD)) {
        NSTACKX_ATOM_SET(&(fileManager->bytesTransferredInCurPeriod), 0);
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_IN_PROGRESS);
    }
}

int32_t FileManagerStopTask(FileManager *fileManager, uint16_t transId, TaskStopType stopType)
{
    FileListTask *fileList = NULL;
    List *list = NULL;
    uint8_t isFound = NSTACKX_FALSE;
    if (fileManager == NULL) {
        return NSTACKX_EINVAL;
    }
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (fileList != NULL && fileList->transId == transId) {
            isFound = NSTACKX_TRUE;
            break;
        }
    }
    if (isFound) {
        if (stopType == FILE_LIST_TRANSFER_FINISH) {
            fileManager->stoppedTasksBytesTransferred += fileList->totalBytes;
        } else {
            fileManager->stoppedTasksBytesTransferred += FileListGetBytesTransferred(fileList, fileManager->isSender);
        }
        if (!CapsLinkSeq(fileManager->context) && fileManager->isSender &&
            fileList->bindedSendBlockListIdx < NSTACKX_MAX_CLIENT_SEND_THREAD_NUM) {
            if (fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx].bandingTransNum > 0) {
                fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx].bandingTransNum--;
            }
        }
        fileList->stopType = stopType;
        fileList->runStatus = FILE_LIST_STATUS_STOP;
        SemPost(&fileList->semStop);
        SemPost(&fileManager->semTaskListNotEmpty);
    }

    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }

    if (isFound) {
        return NSTACKX_EOK;
    }
    DFILE_LOGE(TAG, "can't find target trans %u to stop", transId);
    return NSTACKX_EFAILED;
L_ERR_FILE_MANAGER:
    fileManager->errCode = FILE_MANAGER_EMUTEX;
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    return NSTACKX_EFAILED;
}

int32_t FileManagerSetMaxFrameLength(const DFileSession *session, FileManager *fileManager, uint16_t maxFrameLength)
{
    uint32_t standardDataLength;
    if (CheckManager(fileManager) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }
    if (maxFrameLength <= offsetof(FileDataFrame, blockPayload) || maxFrameLength > session->maxFrameSize) {
        DFILE_LOGE(TAG, "max frame length is illegal");
        return NSTACKX_EINVAL;
    }
    if (fileManager->keyLen > 0) {
        standardDataLength = maxFrameLength - offsetof(FileDataFrame, blockPayload);
        if (standardDataLength <= GCM_ADDED_LEN) {
            DFILE_LOGE(TAG, "max frame length is too small");
            return NSTACKX_EINVAL;
        }
    }

    /* different peerInfo->dataFrameSize in two connection, choose a small one for fileManager */
    if (fileManager->maxFrameLength == 0) {
        fileManager->maxFrameLength = maxFrameLength;
        DFILE_LOGE(TAG, "set fileManager->maxFrameLength %u", maxFrameLength);
        return NSTACKX_EOK;
    }

    if (fileManager->maxFrameLength > maxFrameLength) {
        fileManager->maxFrameLength = maxFrameLength;
    }

    return NSTACKX_EOK;
}

int32_t FileManagerSetRecvParaWithConnType(FileManager *fileManager, uint16_t connectType)
{
    int32_t ret = NSTACKX_EOK;
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }
    if (connectType == CONNECT_TYPE_WLAN) {
        fileManager->maxRecvBlockListSize = NSTACKX_WLAN_RECV_BLOCK_QUEUE_MAX_LEN * NSTACKX_FILE_MANAGER_THREAD_NUM;
    } else if (connectType == CONNECT_TYPE_P2P) {
        fileManager->maxRecvBlockListSize = NSTACKX_P2P_RECV_BLOCK_QUEUE_MAX_LEN * NSTACKX_FILE_MANAGER_THREAD_NUM;
    } else {
        DFILE_LOGE(TAG, "Invalid connect type");
        ret = NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "connect type is %u and max recv list size is %u", connectType, fileManager->maxRecvBlockListSize);
    return ret;
}

int32_t FileManagerSetWritePath(FileManager *fileManager, const char *storagePath)
{
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK || storagePath == NULL) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }

    if (fileManager->typedPathNum > 0 || fileManager->commonStoragePath != NULL) {
        DFILE_LOGE(TAG, "typed storage paths has been set and can't set the common storage path");
        return NSTACKX_EINVAL;
    }

    fileManager->commonStoragePath = DFileRealPath((DFileSession *)fileManager->context, storagePath, NULL);
    if (fileManager->commonStoragePath == NULL) {
        DFILE_LOGE(TAG, "can't get canonicalized absolute pathname, error(%d)", errno);
        return NSTACKX_EFAILED;
    }

    if (!IsAccessiblePath((DFileSession *)fileManager->context, storagePath, W_OK, S_IFDIR)) {
        DFILE_LOGE(TAG, "storage path is not a valid writable folder");
        free(fileManager->commonStoragePath);
        fileManager->commonStoragePath = NULL;
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t FileManagerSetWritePathList(FileManager *fileManager, char *path[], uint16_t *pathType, uint16_t pathNum)
{
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK || path == NULL || pathType == NULL || pathNum == 0 ||
        pathNum > NSTACKX_MAX_STORAGE_PATH_NUM) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }

    if (fileManager->commonStoragePath != NULL || fileManager->typedPathNum > 0) {
        DFILE_LOGE(TAG, "common storage paths has been set and can't set the typed storage path");
        return NSTACKX_EFAILED;
    }

    for (uint16_t i = 0; i < pathNum; i++) {
        fileManager->pathList[i].storagePath = path[i];
        fileManager->pathList[i].pathType = pathType[i];
        DFILE_LOGI(TAG, "the %uth path, type %u", i, fileManager->pathList[i].pathType);
    }
    fileManager->typedPathNum = pathNum;
    return NSTACKX_EOK;
}

static int32_t AtomicParameterInit(FileManager *fileManager)
{
    uint32_t i = 0;
    SendBlockFrameListPara *para = NULL;

    if (SemInit(&fileManager->semTaskListNotEmpty, 0, 0) != 0) {
        DFILE_LOGE(TAG, "semTaskListNotEmpty SemInit error");
        return NSTACKX_EFAILED;
    }

    if (fileManager->isSender) {
        for (i = 0; i < fileManager->sendFrameListNum; i++) {
            para = &fileManager->sendBlockFrameListPara[i];
            if (SemInit(&para->semBlockListNotFull, 0, para->sendBlockFrameList.maxSize) != 0) {
                DFILE_LOGE(TAG, "semTaskListNotEmpty SemInit error");
                goto L_ERR_FILE_MANAGER;
            }
        }
    }
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    SemDestroy(&fileManager->semTaskListNotEmpty);
    while (i > 0) {
        para = &fileManager->sendBlockFrameListPara[i - 1];
        SemDestroy(&para->semBlockListNotFull);
        i--;
    }
    return NSTACKX_EFAILED;
}

static void AtomicParameterDestory(FileManager *fileManager)
{
    SemDestroy(&fileManager->semTaskListNotEmpty);
    if (fileManager->isSender) {
        for (uint32_t i = 0; i < fileManager->sendFrameListNum; i++) {
            SemDestroy(&fileManager->sendBlockFrameListPara[i].semBlockListNotFull);
        }
    }
}

static int32_t InitAllCacheList(FileManager *fileManager)
{
    if (MutexListInit(&fileManager->taskList, NSTACKX_MAX_PROCESSING_TASK_NUM) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "taskList InitList error");
        return NSTACKX_EFAILED;
    }

    if (fileManager->isSender) {
        if (InitSendBlockLists(fileManager) != NSTACKX_EOK) {
            MutexListDestory(&fileManager->taskList);
            DFILE_LOGE(TAG, "sendBlockFrameList InitList error");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t FileManagerInit(FileManager *fileManager, FileManagerMsgPara *msgPara, const uint8_t *key,
                               uint32_t keyLen, ConnectType connType)
{
    DFileSession *session = (DFileSession *)msgPara->context;

    fileManager->runStatus = FILE_MANAGE_RUN;
    fileManager->errCode = FILE_MANAGER_EOK;
    fileManager->transFlag = NSTACKX_FALSE;
    if (fileManager->isSender) {
        fileManager->sendFrameListNum = GetSendListNum(connType, session);
        if (fileManager->sendFrameListNum == 0) {
            DFILE_LOGE(TAG, "can't get valid send frame list num or size");
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "connect type is %d and send frame list number is %u",
                   connType, fileManager->sendFrameListNum);
    }
    if (IsEpollDescValid(msgPara->epollfd) && msgPara->msgReceiver != NULL) {
        fileManager->msgReceiver = msgPara->msgReceiver;
        fileManager->context = msgPara->context;
        fileManager->epollfd = msgPara->epollfd;
        fileManager->eventNodeChain = msgPara->eventNodeChain;
    }

    if (keyLen > 0) {
#if DFILE_SUPPORT_ENCRYPT
        if ((keyLen != AES_128_KEY_LENGTH && keyLen != CHACHA20_KEY_LENGTH) || key == NULL ||
            memcpy_s(fileManager->key, sizeof(fileManager->key), key, keyLen) != EOK) {
            DFILE_LOGE(TAG, "can't get valid key info.");
            return NSTACKX_EFAILED;
        }
        fileManager->keyLen = keyLen;
        if (CapsZeroCopy(session)) {
            DFILE_LOGE(TAG, "Encryption is not currently supported for zerocopy.");
            return NSTACKX_EFAILED;
        }
#else
        DFILE_LOGE(TAG, "DFile not support encrypt!");
        (void)key;
        return NSTACKX_EFAILED;
#endif
    }
    return NSTACKX_EOK;
}

FileManager *FileManagerCreate(uint8_t isSender, FileManagerMsgPara *msgPara, const uint8_t *key,
                               uint32_t keyLen, ConnectType connType)
{
    FileManager *fileManager = NULL;
    if (isSender && (connType != CONNECT_TYPE_P2P && connType != CONNECT_TYPE_WLAN)) {
        DFILE_LOGE(TAG, "connType for sender is illagal");
        return NULL;
    }
    fileManager = (FileManager *)calloc(1, sizeof(FileManager));
    if (fileManager == NULL) {
        DFILE_LOGE(TAG, "fileManager calloc error");
        return NULL;
    }
    fileManager->isSender = isSender;
    if (FileManagerInit(fileManager, msgPara, key, keyLen, connType) != NSTACKX_EOK) {
        (void)memset_s(fileManager, sizeof(FileManager), 0, sizeof(FileManager));
        free(fileManager);
        return NULL;
    }

    if (InitAllCacheList(fileManager) != NSTACKX_EOK) {
        (void)memset_s(fileManager, sizeof(FileManager), 0, sizeof(FileManager));
        free(fileManager);
        return NULL;
    }

    if (AtomicParameterInit(fileManager) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    if (CreateFMThread(fileManager) != NSTACKX_EOK) {
        AtomicParameterDestory(fileManager);
        goto L_ERR_FILE_MANAGER;
    }

    return fileManager;

L_ERR_FILE_MANAGER:
    MutexListDestory(&fileManager->taskList);
    if (fileManager->isSender) {
        for (uint32_t i = 0; i < fileManager->sendFrameListNum; i++) {
            MutexListDestory(&fileManager->sendBlockFrameListPara[i].sendBlockFrameList);
            fileManager->sendBlockFrameListPara[i].sendRetranListTail = NULL;
        }
    }
    (void)memset_s(fileManager, sizeof(FileManager), 0, sizeof(FileManager));
    free(fileManager);
    return NULL;
}

static int32_t AddRecvFileInfo(FileBaseInfo *fileBasicInfo, FileListTask *fmFileList, uint16_t standardBlockSize)
{
    int32_t i;
    char *fileName = NULL;
    FileInfo *fileInfo = NULL;
    for (i = 0; i < fmFileList->fileNum; i++) {
        if (fileBasicInfo[i].fileName == NULL || !IsFileNameLegal(fileBasicInfo[i].fileName)) {
            DFILE_LOGE(TAG, "the %uth input fileName is NULL or illegal", i);
            i--;
            goto L_ERR_FILE_MANAGER;
        }
        fileName = fileBasicInfo[i].fileName;
        fileInfo = &fmFileList->fileInfo[i];
        fileInfo->fileName = (char *)calloc(strlen(fileName) + 1, sizeof(char));
        if (fileInfo->fileName == NULL) {
            DFILE_LOGE(TAG, "fileName calloc error");
            i--;
            goto L_ERR_FILE_MANAGER;
        }

        if (strcpy_s(fileInfo->fileName, PATH_MAX, fileName) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "%uth fileName copy failed", i);
            goto L_ERR_FILE_MANAGER;
        }

        fileInfo->fileSize = fileBasicInfo[i].fileSize;
        fileInfo->startOffset = fileBasicInfo[i].startOffset;
        fileInfo->fileId = fileBasicInfo[i].fileId;
        fileInfo->specState = fileBasicInfo[i].specState;
        fileInfo->toDelIfExist = false;
        fileInfo->standardBlockSize = standardBlockSize;
        fileInfo->totalBlockNum = (uint32_t)(fileInfo->fileSize / standardBlockSize);
        if (fileInfo->fileSize % standardBlockSize != 0) {
            fileInfo->totalBlockNum++;
        }
        fmFileList->totalBytes += fileInfo->fileSize;
        fileInfo->receivedBlockNum = 0;
        fileInfo->fd = NSTACKX_INVALID_FD;
        fileInfo->errCode = FILE_MANAGER_EOK;
        fileInfo->fileOffset = 0;
    }
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    while (i >= 0) {
        free(fmFileList->fileInfo[i].fileName);
        fmFileList->fileInfo[i].fileName = NULL;
        i--;
    }
    return NSTACKX_EFAILED;
}

static FileListTask *CreateRecvFileList(RecvFileListInfo *fileListInfo, const char *storagePath,
    uint16_t standardBlockSize, FileListMsgPara *msgPara, uint32_t maxRecvBlockListSize)
{
    FileListTask *fmFileList = NULL;
    fmFileList = (FileListTask *)calloc(1, sizeof(FileListTask));
    if (fmFileList == NULL) {
        DFILE_LOGE(TAG, "file list calloc error");
        return NULL;
    }
    fmFileList->transId = fileListInfo->transId;
    fmFileList->fileNum = fileListInfo->fileNum;
    fmFileList->storagePath = storagePath;
    fmFileList->noSyncFlag = fileListInfo->noSyncFlag;
    fmFileList->pathType = fileListInfo->pathType;

    if (SemInit(&fmFileList->semStop, 0, 0) != 0) {
        DFILE_LOGE(TAG, "SemInit error");
        free(fmFileList);
        return NULL;
    }
    fmFileList->runStatus = FILE_LIST_STATUS_IDLE;
    fmFileList->stopType = FILE_LIST_TRANSFER_FINISH;
    fmFileList->isOccupied = NSTACKX_FALSE;
    fmFileList->errCode = FILE_MANAGER_EOK;
    ListInitHead(&fmFileList->ioBlockList);
    if (MutexListInit(&fmFileList->mainloopBlockList, maxRecvBlockListSize) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "receive block list init error");
        goto L_ERR_FILE_MANAGER;
    }
    fmFileList->recvFileProcessed = 0;
    fmFileList->isRecvEmptyFilesCreated = NSTACKX_FALSE;
    if (AddRecvFileInfo(fileListInfo->fileBasicInfo, fmFileList, standardBlockSize) != NSTACKX_EOK) {
        MutexListDestory(&fmFileList->mainloopBlockList);
        goto L_ERR_FILE_MANAGER;
    }
    if (msgPara != NULL) {
        fmFileList->msgReceiver = msgPara->msgReceiver;
        fmFileList->context = msgPara->context;
    }
    return fmFileList;
L_ERR_FILE_MANAGER:
    SemDestroy(&fmFileList->semStop);
    (void)memset_s(fmFileList, sizeof(FileListTask), 0, sizeof(FileListTask));
    free(fmFileList);
    return NULL;
}

char *GetStoragePathByType(FileManager *fileManager, uint16_t pathType)
{
    if (pathType == 0) {
        return fileManager->commonStoragePath;
    }
    for (uint16_t i = 0; i < fileManager->typedPathNum; i++) {
        if (fileManager->pathList[i].pathType == pathType) {
            return fileManager->pathList[i].storagePath;
        }
    }
    return NULL;
}

static void SetMpPara(FileListTask *fmFileList, FileListMsgPara *msgPara)
{
    fmFileList->vtransFlag = msgPara->vtransFlag;
    fmFileList->onRenameFile = msgPara->onRenameFile;
    fmFileList->vtransRealFileId = msgPara->vtransRealFileId;
    fmFileList->vtransRealTransId = msgPara->vtransRealTransId;
    fmFileList->isFirstVtransOfFile = NSTACKX_FALSE;
}

int32_t FileManagerRecvFileTask(FileManager *fileManager, RecvFileListInfo *fileListInfo, FileListMsgPara *msgPara)
{
    FileListTask *fmFileList = NULL;
    uint16_t standardBlockSize;
    const char *storagePath = NULL;
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK || fileManager->maxRecvBlockListSize == 0) {
        return NSTACKX_EINVAL;
    }

    if (fileManager->taskList.size == fileManager->taskList.maxSize) {
        DFILE_LOGE(TAG, "task list is full");
        return NSTACKX_EFAILED;
    }

    storagePath = GetStoragePathByType(fileManager, fileListInfo->pathType);
    if (storagePath == NULL) {
        DFILE_LOGE(TAG, "can't get storage path for pathType %u", fileListInfo->pathType);
        return NSTACKX_EFAILED;
    }

    standardBlockSize = GetStandardBlockSize(fileManager);
    if (standardBlockSize == 0) {
        DFILE_LOGE(TAG, "max frame length is too small");
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "standard block size is %hu", standardBlockSize);
    fmFileList = CreateRecvFileList(fileListInfo, storagePath, standardBlockSize, msgPara,
                                    fileManager->maxRecvBlockListSize);
    if (fmFileList == NULL) {
        DFILE_LOGE(TAG, "Creat file list error");
        return NSTACKX_EFAILED;
    }
    fmFileList->epollfd = fileManager->epollfd;
    fmFileList->eventNodeChain = fileManager->eventNodeChain;
    fmFileList->maxFrameLength = fileManager->maxFrameLength;
    SetMpPara(fmFileList, msgPara);
#if DFILE_SUPPORT_ENCRYPT
    if (fileManager->keyLen > 0 && SetCryptPara(fmFileList, fileManager->key, fileManager->keyLen) != NSTACKX_EOK) {
        ClearRecvFileList(fmFileList);
        DFILE_LOGE(TAG, "fail to set crypto para");
        return NSTACKX_EFAILED;
    }
#endif

    if (MutexListAddNode(&fileManager->taskList, &fmFileList->list, NSTACKX_FALSE) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Add task to list error");
        ClearRecvFileList(fmFileList);
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_EFAILED;
    }
    fileManager->totalBytes += fmFileList->totalBytes;
    SemPost(&fileManager->semTaskListNotEmpty);
    return NSTACKX_EOK;
}

static int32_t PushRecvBlockFrame(FileListTask *fileList, FileDataFrame *frame, uint8_t socketIndex)
{
    BlockFrame *blockFrame = NULL;
    int32_t ret;
    uint8_t isRetran;

    blockFrame = (BlockFrame *)calloc(1, sizeof(BlockFrame));
    if (blockFrame == NULL) {
        DFILE_LOGE(TAG, "memory calloc failed");
        return FILE_MANAGER_ENOMEM;
    }
    blockFrame->socketIndex = socketIndex;
    blockFrame->fileDataFrame = frame;
    isRetran = frame->header.flag & NSTACKX_DFILE_DATA_FRAME_RETRAN_FLAG;
    if (isRetran) {
        ret = MutexListAddNode(&fileList->mainloopBlockList, &blockFrame->list, NSTACKX_TRUE);
    } else {
        ret = MutexListAddNode(&fileList->mainloopBlockList, &blockFrame->list, NSTACKX_FALSE);
    }
    if (ret != NSTACKX_EOK) {
        free(blockFrame);
        DFILE_LOGE(TAG, "add node to recv block list failed");
        return FILE_MANAGER_EMUTEX;
    }
    SemPost(&fileList->semStop);
    return FILE_MANAGER_EOK;
}

static int32_t CheckFileBlockListOverflow(FileManager *fileManager, int32_t *errCode)
{
    uint32_t mainloopListSize;
    uint32_t ioListSize;

    *errCode = NSTACKX_EOK;
    if (GetFileBlockListSize(&fileManager->taskList, &mainloopListSize, &ioListSize) != NSTACKX_EOK) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        DFILE_LOGE(TAG, "failed to get GetFileBlockListSize");
        *errCode = NSTACKX_EFAILED;
        return NSTACKX_EFAILED;
    }
#ifdef ABM_SWITCH
    SetWarningBufferWrite(mainloopListSize /
        (fileManager->maxRecvBlockListSize / PERCENT_TIMES));
    if (GetWarningBufferWrite() >= WARNING_BUFFER_WRITE_THRESHOLD) {
        DFILE_LOGD(TAG, "current write buffer: %d", GetWarningBufferWrite());
    }
#endif
    if (ioListSize == 0) {
        *errCode = NSTACKX_EAGAIN;
    }

    if (mainloopListSize >= fileManager->maxRecvBlockListSize) {
        DFILE_LOGE(TAG, "mainloop block frame list is too big");
        *errCode = NSTACKX_OVERFLOW;
        return NSTACKX_EFAILED;
    }

#if defined(NSTACKX_DEVICE_L1) || defined(NSTACKX_DEVICE_L2)
    uint32_t recvListMem = (ioListSize + mainloopListSize) * GetBlockFrameSize(fileManager);
    if (recvListMem > FILE_RECV_LIST_MAX_MEM) {
        fileManager->frameListBigCount++;
#ifndef NSTACKX_WITH_LITEOS
        DFILE_LOGE(TAG, "total block frame list is too big");
#endif
        *errCode = NSTACKX_OVERFLOW;
        return NSTACKX_EFAILED;
    }
#endif

    return NSTACKX_EOK;
}

int32_t FileManagerFileWrite(FileManager *fileManager, FileDataFrame *frame, uint8_t socketIndex)
{
    uint16_t transId;
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred = NSTACKX_FALSE;
    int32_t errcode = NSTACKX_EOK;
    BlockFrame block = {
        .list = {NULL, NULL},
        .fileDataFrame = frame,
    };
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_EINVAL;
    }
    transId = ntohs(frame->header.transId);
    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred || fileList == NULL) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        DFILE_LOGE(TAG, "failed to get target fileList %u", transId);
        return NSTACKX_EFAILED;
    }
    if (CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "target file list %u is not available", transId);
        return NSTACKX_EFAILED;
    }

    if (CheckFileBlockListOverflow(fileManager, &errcode) != NSTACKX_EOK) {
        NotifyTransAddRetryNode(fileManager->context, (DFileFrame *)frame, 0);
        free(frame);
        return NSTACKX_EOK;
    }
    RefreshBytesTransFerred(fileManager, &block);
    fileList->errCode = PushRecvBlockFrame(fileList, frame, socketIndex);
    if (fileList->errCode != FILE_MANAGER_EOK) {
        DFILE_LOGE(TAG, "add frame to recv block list failed");
        NotifyFileListMsg(fileList, FILE_MANAGER_RECEIVE_FAIL);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void ClearTask(FileManager *fileManager)
{
    FileListTask *fileList = NULL;

    while (fileManager->taskList.size > 0) {
        if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex lock error");
            return;
        }
        fileList = (FileListTask *)ListPopFront(&fileManager->taskList.head);
        fileManager->taskList.size--;
        if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex unlock error");
        }
        if (fileList == NULL) {
            continue;
        }
        ClearFileList(fileManager, fileList);
        fileList = NULL;
    }
    MutexListDestory(&fileManager->taskList);
}

void FileManagerDestroy(FileManager *fileManager)
{
    if (fileManager == NULL) {
        return;
    }
    if (fileManager->isSender) {
        ClearSendFrameList(fileManager);
    }
    ClearTask(fileManager);
    AtomicParameterDestory(fileManager);
    free(fileManager->commonStoragePath);
    fileManager->commonStoragePath = NULL;
    for (uint16_t i = 0; i < fileManager->typedPathNum; i++) {
        free(fileManager->pathList[i].storagePath);
        fileManager->pathList[i].storagePath = NULL;
    }
    (void)memset_s(fileManager, sizeof(FileManager), 0, sizeof(FileManager));
    free(fileManager);
    fileManager = NULL;
    DFILE_LOGI(TAG, "Destroy successfully!");
}

uint8_t FileManagerIsRecvBlockWritable(FileManager *fileManager, uint16_t transId, int32_t *errCode)
{
    if (fileManager == NULL || fileManager->isSender || transId == 0) {
        DFILE_LOGE(TAG, "fileManager is not writable");
        return NSTACKX_FALSE;
    }

    if (CheckFileBlockListOverflow(fileManager, errCode) != NSTACKX_EOK) {
        return NSTACKX_FALSE;
    }

    return NSTACKX_TRUE;
}

int32_t FileManagerGetTotalBytes(FileManager *fileManager, uint64_t *totalBytes)
{
    if (fileManager == NULL) {
        return NSTACKX_EFAILED;
    }
    *totalBytes = fileManager->totalBytes;
    return NSTACKX_EOK;
}

int32_t FileManagerGetBytesTransferred(FileManager *fileManager, uint64_t *bytesTransferred)
{
    FileListTask *fileList = NULL;
    uint64_t runningTaskBytesTransferred = 0;
    uint64_t ret;
    List *list = NULL;
    if (fileManager == NULL || bytesTransferred == NULL) {
        return 0;
    }
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (fileList == NULL || fileList->runStatus == FILE_LIST_STATUS_STOP) {
            continue;
        }
        runningTaskBytesTransferred += FileListGetBytesTransferred(fileList, fileManager->isSender);
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }

    ret = runningTaskBytesTransferred + fileManager->stoppedTasksBytesTransferred;
    if (ret > fileManager->totalBytes) {
        DFILE_LOGE(TAG, "result is too large");
        return NSTACKX_EFAILED;
    }
    /* for sender, can't return all bytes before there is unstopped task. */
    if (ret == fileManager->totalBytes && fileManager->isSender && runningTaskBytesTransferred > 0) {
        if (ret > NSTACKX_DEFAULT_FRAME_SIZE_V6) {
            ret -= NSTACKX_DEFAULT_FRAME_SIZE_V6;
        } else {
            ret = 0;
        }
    }
    if (ret <= fileManager->bytesTransferredLastRecord) {
        ret = fileManager->bytesTransferredLastRecord;
    } else {
        fileManager->bytesTransferredLastRecord = ret;
    }
    *bytesTransferred = ret;
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    fileManager->errCode = FILE_MANAGER_EMUTEX;
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    return NSTACKX_EFAILED;
}

int32_t FileManagerGetTransUpdateInfo(FileManager *fileManager, uint16_t transId, uint64_t *totalBytes,
    uint64_t *bytesTransferred)
{
    FileListTask *fileList = NULL;
    uint8_t isFound = NSTACKX_FALSE;
    List *list = NULL;
    uint64_t totalBytesPtr = 0;
    uint64_t bytesTransPtr = 0;
    if (fileManager == NULL || totalBytes == NULL || bytesTransferred == NULL) {
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (fileList != NULL && fileList->transId == transId) {
            bytesTransPtr = FileListGetBytesTransferred(fileList, fileManager->isSender);
            totalBytesPtr = fileList->totalBytes;
            isFound = NSTACKX_TRUE;
            break;
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }

    if (!isFound || bytesTransPtr > totalBytesPtr) {
        DFILE_LOGE(TAG, "can't find target trans %u or the result is illegal", transId);
        return NSTACKX_EFAILED;
    }
    *totalBytes = totalBytesPtr;
    *bytesTransferred = bytesTransPtr;
    return NSTACKX_EOK;

L_ERR_FILE_MANAGER:
    fileManager->errCode = FILE_MANAGER_EMUTEX;
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    return NSTACKX_EFAILED;
}

static FileRecvState FileGetRecvStatus(FileInfo *fileInfo)
{
    if (fileInfo->errCode != FILE_MANAGER_EOK ||
        fileInfo->specState == DFILE_SPEC_STATE_OPEN_FAIL) {
        return STATE_RECEIVE_DONE_FAIL;
    } else {
        if (fileInfo->fileSize == 0 || fileInfo->receivedBlockNum == fileInfo->totalBlockNum) {
            return STATE_RECEIVE_DONE_SUCCESSFULLY;
        } else {
            return STATE_RECEIVE_ONGOING;
        }
    }
}

static int32_t TaskGetReceivedFiles(FileListTask *fileList, uint16_t fileIdList[],
                                    uint8_t fileIdSuccessFlag[], uint32_t *fileNum)
{
    uint32_t count = 0;
    FileRecvState state;

    if (fileNum == NULL || *fileNum == 0) {
        return NSTACKX_EFAILED;
    }

    if (fileList == NULL) {
        *fileNum = 0;
        return NSTACKX_EFAILED;
    }

    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        state = FileGetRecvStatus(&fileList->fileInfo[i]);
        if (state == STATE_RECEIVE_ONGOING) {
            continue;
        }
        fileIdList[count] = fileList->fileInfo[i].fileId;
        if (state == STATE_RECEIVE_DONE_SUCCESSFULLY) {
            fileIdSuccessFlag[count] = NSTACKX_TRUE;
        } else {
            fileIdSuccessFlag[count] = NSTACKX_FALSE;
        }
        count++;
        if (count >= *fileNum) {
            return NSTACKX_EOK;
        }
    }
    *fileNum = count;
    return NSTACKX_EOK;
}

int32_t FileManagerGetReceivedFiles(FileManager *fileManager, uint16_t transId, uint16_t fileIdList[],
                                    uint8_t fileIdSuccessFlag[], uint32_t *fileNum)
{
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred;

    if (fileNum == NULL || *fileNum == 0) {
        return NSTACKX_EFAILED;
    }

    if (fileManager == NULL || fileManager->isSender) {
        *fileNum = 0;
        return NSTACKX_EFAILED;
    }

    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        *fileNum = 0;
        return NSTACKX_EFAILED;
    }
    if (fileList == NULL) {
        *fileNum = 0;
        return NSTACKX_EFAILED;
    }
    return TaskGetReceivedFiles(fileList, fileIdList, fileIdSuccessFlag, fileNum);
}

int32_t FileManagerSetAllDataReceived(FileManager *fileManager, uint16_t transId)
{
    FileListTask *fileList = NULL;
    int32_t ret = NSTACKX_EFAILED;
    List *list = NULL;
    if (CheckReceiverManager(fileManager) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_EINVAL;
    }
    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (fileList->transId == transId) {
            fileList->allFileDataReceived = NSTACKX_TRUE;
            SemPost(&fileList->semStop);
            ret = NSTACKX_EOK;
            break;
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }
    return ret;
L_ERR_FILE_MANAGER:
    fileManager->errCode = FILE_MANAGER_EMUTEX;
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    return NSTACKX_EFAILED;
}