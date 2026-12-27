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

#include "nstackx_file_manager_client.h"

#include "nstackx_dev.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_session.h"
#include "nstackx_error.h"
#include "nstackx_event.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_retransmission.h"
#ifdef MBEDTLS_INCLUDED
#include "nstackx_mbedtls.h"
#else
#include "nstackx_openssl.h"
#endif
#ifndef BUILD_FOR_WINDOWS
#include <unistd.h>
#include <sys/uio.h>
#endif
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXDFile"

static void CheckSendListFullAndWait(SendBlockFrameListPara *para)
{
    int32_t semValue;
    sem_t *sem = &para->semBlockListNotFull;
    SemGetValue(sem, &semValue);
    if (semValue == 0) {
        para->sendListFullTimes++;
    }
    SemWait(sem);
}

int32_t FileInfoReadInit(DFileSession *session, FileInfo *fileInfo)
{
    if (fileInfo->fd == NSTACKX_INVALID_FD) {
#ifdef BUILD_FOR_WINDOWS
        (void)session;
        wchar_t *wPath = UTF8ToUnicode(fileInfo->fileName);
        if (wPath == NULL) {
            DFILE_LOGE(TAG, "UTF8ToUnicode failed errno: %d", GetErrno());
            return NSTACKX_EFAILED;
        }
        fileInfo->fd = CreateFileW(wPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                   FILE_FLAG_SEQUENTIAL_SCAN, 0);
        if (fileInfo->fd == INVALID_HANDLE_VALUE) {
            DFILE_LOGE(TAG, "CreateFile failed errno: %d", GetErrno());
            free(wPath);
            return NSTACKX_EFAILED;
        }
        free(wPath);
#else
        fileInfo->fd = DFileOpenFd(session, fileInfo->fileName, O_RDONLY, 0, 1);
        if (fileInfo->fd == NSTACKX_INVALID_FD) {
            fileInfo->errCode = ConvertErrCode(errno);
            DFILE_LOGE(TAG, "file open failed, errno %d", errno);
            return NSTACKX_EFAILED;
        }
#endif
        fileInfo->fileOffset = 0;
        return NSTACKX_EOK;
    }
    return NSTACKX_EOK;
}

static int32_t ReadFromFile(FileManager *fileManager, FileInfo *fileInfo, uint64_t offset, uint8_t *buffer,
    uint32_t bufferLength)
{
    uint32_t readLength = 0;
    DFileSession *session = fileManager->context;

    if (CapsNoRW(session)) {
        return NSTACKX_EOK;
    }

    offset += fileInfo->startOffset;
    if (fileInfo->tarData != NULL) {
        if (offset + bufferLength > fileInfo->writeOffset ||
            memcpy_s(buffer, bufferLength, fileInfo->tarData + offset, bufferLength) != EOK) {
            DFILE_LOGE(TAG, "memcpy_s failed");
            return NSTACKX_EFAILED;
        }
        fileInfo->fileOffset = offset + bufferLength;
        return NSTACKX_EOK;
    }
    if (FileInfoReadInit(session, fileInfo) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (CapsZeroCopy(fileManager->context)) {
        return NSTACKX_EOK;
    }

#ifdef BUILD_FOR_WINDOWS
    OVERLAPPED ov;
    (void)memset_s(&ov, sizeof(ov), 0, sizeof(ov));
    ov.Offset = (DWORD)(offset & 0xFFFFFFFF);
    ov.OffsetHigh = (DWORD)(offset >> BITS_PER_DWORD);
    if (!ReadFile(fileInfo->fd, buffer, bufferLength, &readLength, &ov)) {
        DFILE_LOGE(TAG, "readfile error %d ", GetErrno());
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        return NSTACKX_EFAILED;
    }
#else
    /* use pread because fseek have multi-thread issue in case of multi-path handle same file scenario */
    readLength = (uint32_t)pread64(fileInfo->fd, buffer, bufferLength, (int64_t)offset);
#endif
    if (readLength != bufferLength) {
        DFILE_LOGE(TAG, "fread error %d read %u target %u", GetErrno(), readLength, bufferLength);
        fileInfo->errCode = FILE_MANAGER_FILE_SIZE_ERROR;
        return NSTACKX_FILE_SIZE_ERROR;
    }

    return NSTACKX_EOK;
}

static int32_t WriteHeaderEnc(
    uint8_t* buffer, uint16_t bufferLen, uint16_t fileId, uint32_t blockSequence, uint16_t transId)
{
    size_t offset = 0, valSize = 0;

    fileId = htons(fileId);
    blockSequence = htonl(blockSequence);
    transId = htons(transId);

    if (buffer == NULL) {
        DFILE_LOGE(TAG, "buffer is null. bufferLen/%hu transId/%hu fileId/%hu blockSequence/%u", bufferLen, transId,
            fileId, blockSequence);
        return NSTACKX_EFAILED;
    }

    valSize = sizeof(fileId);
    if (memcpy_s(buffer + offset, bufferLen - offset, &fileId, valSize) != EOK) {
        DFILE_LOGE(TAG, "write fileId failed. bufferLen/%hu transId/%hu fileId/%hu blockSequence/%u", bufferLen,
            transId, fileId, blockSequence);
        return NSTACKX_EFAILED;
    }
    offset += valSize;

    valSize = sizeof(blockSequence);
    if (memcpy_s(buffer + offset, bufferLen - offset, &blockSequence, valSize) != EOK) {
        DFILE_LOGE(TAG, "write blockSequence failed. bufferLen/%hu transId/%hu fileId/%hu blockSequence/%u", bufferLen,
            transId, fileId, blockSequence);
        return NSTACKX_EFAILED;
    }
    offset += valSize;

    valSize = sizeof(transId);
    if (memcpy_s(buffer + offset, bufferLen - offset, &transId, valSize) != EOK) {
        DFILE_LOGE(TAG, "write transId failed. bufferLen/%hu transId/%hu fileId/%hu blockSequence/%u", bufferLen,
            transId, fileId, blockSequence);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

#if DFILE_SUPPORT_ENCRYPT
static uint16_t GetReadTargetLen(uint32_t targetSequence, FileInfo *fileInfo, uint64_t fileOffset)
{
    uint16_t targetLenth;
    if (targetSequence == fileInfo->totalBlockNum - 1) {
        targetLenth = (uint16_t)(fileInfo->fileSize - fileOffset);
    } else {
        targetLenth = fileInfo->standardBlockSize;
    }
    if (targetLenth == 0) {
        DFILE_LOGE(TAG, "target length is zero");
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
    }
    return targetLenth;
}

static void FrameInsertCrc(DFileSession *session, FileDataFrame *fileDataFrame, uint16_t targetLenth,
    uint16_t frameOffset, uint32_t payLoadLen, uint8_t *buffer)
{
    uint32_t crcValue;
    uint16_t crcLen;

    /* calculate crc */
    if ((session != NULL) && CapsCrcCheck(session)) {
        crcLen = DFILE_CHECKSUM_LENGTH;
        crcValue = DFileCheckSum32(buffer, targetLenth);
        if (memcpy_s((uint8_t *)fileDataFrame + frameOffset + (payLoadLen - crcLen), DFILE_CHECKSUM_LENGTH,
            (&crcValue), DFILE_CHECKSUM_LENGTH) != EOK) {
            LOGE(TAG, "memcpy crc value failed");
        }
    }
}

static uint8_t* PrepareFrameData(FileManager* fileManager, FileInfo* fileInfo, uint16_t targetLenth,
    uint16_t headerEncLen, uint64_t fileOffset, uint32_t targetSequence, uint16_t transId)
{
    uint8_t* buffer = NULL;

    if (targetLenth == 0) {
        return NULL;
    }
    buffer = (uint8_t*)calloc(headerEncLen + targetLenth, 1);
    if (buffer == NULL) {
        fileInfo->errCode = FILE_MANAGER_ENOMEM;
        return NULL;
    }
    if (headerEncLen > 0) {
        if (WriteHeaderEnc(buffer, headerEncLen, fileInfo->fileId, targetSequence, transId) != NSTACKX_EOK) {
            free(buffer);
            return NULL;
        }
    }
    if (ReadFromFile(fileManager, fileInfo, fileOffset, buffer + headerEncLen, targetLenth) != NSTACKX_EOK) {
        free(buffer);
        return NULL;
    }
    return buffer;
}

static FileDataFrame *GetEncryptedDataFrame(FileManager *fileManager, CryptPara *cryptPara, FileInfo *fileInfo,
                                            uint32_t targetSequence, uint16_t transId)
{
    uint8_t *buffer = NULL;
    uint16_t frameOffset, targetLenth, crcLen = 0;
    uint32_t payLoadLen;
    FileDataFrame *fileDataFrame = NULL;
    uint64_t fileOffset;
    DFileSession *session = fileManager->context;
    uint16_t headerEncLen = UseHeaderEnc(session) ? GetHeaderEncLen() : 0;

    if ((session != NULL) && CapsCrcCheck(session)) {
        crcLen = DFILE_CHECKSUM_LENGTH;
    }
    fileOffset = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)targetSequence);
    targetLenth = GetReadTargetLen(targetSequence, fileInfo, fileOffset);
    buffer = PrepareFrameData(fileManager, fileInfo, targetLenth, headerEncLen, fileOffset, targetSequence, transId);
    if (buffer == NULL) {
        return NULL;
    }
    fileManager->iorBytes += (uint64_t)targetLenth;
    targetLenth += headerEncLen;
    payLoadLen = targetLenth + GCM_ADDED_LEN + crcLen;

    if (CapsLinkSeq(fileManager->context)) {
        frameOffset = offsetof(FileDataFrameZS, blockPayload);
    } else {
        frameOffset = offsetof(FileDataFrame, blockPayload);
    }
    fileDataFrame = (FileDataFrame *)calloc(1, frameOffset + payLoadLen);
    if (fileDataFrame == NULL) {
        fileInfo->errCode = FILE_MANAGER_ENOMEM;
        goto L_END;
    }
    fileDataFrame->header.length = htons(frameOffset + payLoadLen - sizeof(DFileFrameHeader));
    fileDataFrame->fileId = htons(fileInfo->fileId);
    fileDataFrame->blockSequence = htonl(targetSequence);
    if (AesGcmEncrypt(buffer, targetLenth, cryptPara, (uint8_t *)fileDataFrame + frameOffset, payLoadLen - crcLen) ==
        0) {
        fileInfo->errCode = FILE_MANAGER_FILE_EOTHER;
        free(fileDataFrame);
        fileDataFrame = NULL;
        DFILE_LOGE(TAG, "data encrypt failed");
        goto L_END;
    }

    FrameInsertCrc(session, fileDataFrame, targetLenth, frameOffset, payLoadLen, buffer);

L_END:
    free(buffer);
    return fileDataFrame;
}
#endif /* DFILE_SUPPORT_ENCRYPT */

static FileDataFrame *GetNoEncryptedDataFrame(FileManager *fileManager, FileInfo *fileInfo, uint32_t targetSequence)
{
    uint16_t frameOffset, targetLenth, totalLength;
    FileDataFrame *fileDataFrame = NULL;
    uint64_t fileOffset;
    uint8_t *buffer = NULL;

    fileOffset = ((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)targetSequence);
    if (targetSequence == fileInfo->totalBlockNum - 1) {
        targetLenth = (uint16_t)(fileInfo->fileSize - fileOffset);
    } else {
        targetLenth = fileInfo->standardBlockSize;
    }
    if (CapsLinkSeq(fileManager->context)) {
        frameOffset = offsetof(FileDataFrameZS, blockPayload);
    } else {
        frameOffset = offsetof(FileDataFrame, blockPayload);
    }

    totalLength = CapsZeroCopy(fileManager->context) ? frameOffset : (frameOffset + targetLenth);
    fileDataFrame = (FileDataFrame *)calloc(1, totalLength);
    if (fileDataFrame == NULL) {
        fileInfo->errCode = FILE_MANAGER_ENOMEM;
        DFILE_LOGE(TAG, "fileDataFrame calloc failed");
        return NULL;
    }
    buffer = (uint8_t *)fileDataFrame + frameOffset;
    if (ReadFromFile(fileManager, fileInfo, fileOffset, buffer, targetLenth) != NSTACKX_EOK) {
        free(fileDataFrame);
        DFILE_LOGE(TAG, "read file failed");
        return NULL;
    }
    fileManager->iorBytes += (uint64_t)targetLenth;
    fileDataFrame->header.length = htons(frameOffset + targetLenth - sizeof(DFileFrameHeader));
    fileDataFrame->fileId = htons(fileInfo->fileId);
    fileDataFrame->blockSequence = htonl(targetSequence);
    return fileDataFrame;
}

#if DFILE_SUPPORT_ENCRYPT
int32_t GetEncryptedDataTarFrame(CryptPara *cryptPara, uint16_t fileId, FileListTask *fileList, uint16_t targetLenth)
{
    uint16_t frameOffset;
    FileDataFrame *fileDataFrame = NULL;
    uint32_t payLoadLen;
    int32_t errCode = FILE_MANAGER_EOK;

    uint32_t targetSequence = (uint32_t)(fileList->tarFileInfo.maxSequenceSend);
    FileDataFrame *buffer = fileList->tarFrame;

    if (CapsLinkSeq(fileList->context)) {
        frameOffset = offsetof(FileDataFrameZS, blockPayload);
    } else {
        frameOffset = offsetof(FileDataFrame, blockPayload);
    }
    payLoadLen = targetLenth + GCM_ADDED_LEN;
    fileDataFrame = (FileDataFrame *)calloc(1, frameOffset + payLoadLen);
    if (fileDataFrame == NULL) {
        errCode = FILE_MANAGER_ENOMEM;
        return errCode;
    }
    fileDataFrame->header.length = htons(frameOffset + payLoadLen - sizeof(DFileFrameHeader));
    fileDataFrame->fileId = htons(fileId);
    fileDataFrame->blockSequence = htonl(targetSequence);
    if (AesGcmEncrypt(buffer->blockPayload, targetLenth, cryptPara, fileDataFrame->blockPayload, payLoadLen) == 0) {
        errCode = FILE_MANAGER_FILE_EOTHER;
    }

    if (memcpy_s(buffer, fileList->maxFrameLength, fileDataFrame, frameOffset + payLoadLen) != EOK) {
        errCode = FILE_MANAGER_FILE_EOTHER;
    }
    free(fileDataFrame);

    return errCode;
}
#endif

int32_t GetNoEncryptedDataTarFrame(uint16_t fileId, FileListTask *fileList, uint16_t targetLenth)
{
    FileDataFrame *fileDataFrame = fileList->tarFrame;
    if (fileDataFrame == NULL) {
        return FILE_MANAGER_ENOMEM;
    }

    if (CapsLinkSeq(fileList->context)) {
        fileDataFrame->header.length = htons(targetLenth + sizeof(FileDataFrameZS) - sizeof(DFileFrameHeader));
    } else {
        fileDataFrame->header.length = htons(targetLenth + sizeof(FileDataFrame) - sizeof(DFileFrameHeader));
    }
    fileDataFrame->fileId = htons(fileId);
    fileDataFrame->blockSequence = htonl((uint32_t)fileList->tarFileInfo.maxSequenceSend);
    return FILE_MANAGER_EOK;
}

static int32_t GetRetranBlockInfo(FileListTask *fileList, uint8_t *socketIndex, uint16_t *fileId,
                                  uint32_t *blockSeq, uint32_t *linkSeq)
{
    List *curFront = NULL;
    uint8_t isPoped;
    SendRetranRequestNode *retranNode = NULL;
    if (MutexListPopFront(&fileList->sendRetranList, &curFront, &isPoped) != NSTACKX_EOK) {
        if (isPoped) {
            retranNode = (SendRetranRequestNode *)curFront;
            free(retranNode);
        }
        DFILE_LOGE(TAG, "Pop sendRetranList's head error");
        fileList->errCode = FILE_MANAGER_EMUTEX;
        return NSTACKX_EFAILED;
    }
    if (fileList->sendRetranList.size == 0) {
        fileList->rtxPending = NSTACKX_FALSE;
    }
    retranNode = (SendRetranRequestNode *)curFront;
    *socketIndex = retranNode->socketIndex;
    *fileId = retranNode->fileId;
    *blockSeq = retranNode->blockSequence;
    *linkSeq = retranNode->linkSequence;
    free(retranNode);
    if (*fileId == 0 || *fileId > fileList->fileNum) {
        DFILE_LOGE(TAG, "The file ID %u is illegal: totalBlockNum %u", *fileId, fileList->fileNum);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t FileInfoCheck(const FileInfo *fileInfo, uint32_t blockSequence, const FileListTask *fileList)
{
    if (blockSequence >= fileInfo->totalBlockNum) {
        DFILE_LOGE(TAG, "The retryBlock %u is larger than totalBlockNum %u", blockSequence, fileInfo->totalBlockNum);
        return NSTACKX_EFAILED;
    }
    if (fileInfo->errCode != FILE_MANAGER_EOK) {
        DFILE_LOGE(TAG, "The processing file is error transId: %u fileId: %u", fileList->transId, fileInfo->fileId);
        return NSTACKX_EFAILED;
    }
#if (DFILE_SUPPORT_ENCRYPT == 0)
    if (fileList->cryptPara.keylen > 0) {
        DFILE_LOGE(TAG, "dfile do not support encrypt");
        return NSTACKX_EFAILED;
    }
#endif
    return NSTACKX_EOK;
}

FileDataFrame *CreateRetranBlockFrame(FileManager *fileManager, FileListTask *fileList)
{
    FileInfo *fileInfo = NULL;
    uint8_t socketIndex;
    uint16_t fileId;
    uint32_t blockSequence, linkSequence;
    FileDataFrame *fileDataFrame = NULL;

    if (GetRetranBlockInfo(fileList, &socketIndex, &fileId, &blockSequence, &linkSequence) != NSTACKX_EOK) {
        return NULL;
    }

    if (fileList->tarFlag != NSTACKX_TRUE) {
        fileInfo = &fileList->fileInfo[fileId - 1];
    } else {
        fileInfo = &fileList->tarFileInfo;
    }
    if (FileInfoCheck(fileInfo, blockSequence, fileList) != NSTACKX_EOK) {
        return NULL;
    }
#if DFILE_SUPPORT_ENCRYPT
    if (fileList->cryptPara.keylen > 0) {
        fileDataFrame =
            GetEncryptedDataFrame(fileManager, &fileList->cryptPara, fileInfo, blockSequence, fileList->transId);
    }
#endif
    if (fileList->cryptPara.keylen == 0) {
        fileDataFrame = GetNoEncryptedDataFrame(fileManager, fileInfo, blockSequence);
    }

    if (fileDataFrame == NULL) {
        CloseFile((DFileSession *)fileList->context, fileInfo);
        NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_SEND_FAIL);
        return NULL;
    }
    fileList->hasUnInsetFrame = NSTACKX_TRUE;
    fileDataFrame->header.flag |= NSTACKX_DFILE_DATA_FRAME_RETRAN_FLAG;
    if (blockSequence == fileInfo->totalBlockNum - 1) {
        fileDataFrame->header.flag |= NSTACKX_DFILE_DATA_FRAME_END_FLAG;
    }
    fileDataFrame->header.transId = htons(fileList->transId);
    fileDataFrame->header.type = NSTACKX_DFILE_FILE_DATA_FRAME;
    if (CapsLinkSeq(fileManager->context)) {
        ((FileDataFrameZS *)(void *)fileDataFrame)->linkSequence = htonl(linkSequence);
        ((FileDataFrameZS *)(void *)fileDataFrame)->socketIndex = socketIndex;
    }

    /* The files with smaller file id should be closed to match the limit of the number. */
    if (MAX_SEND_FILE_OPENED_PER_LIST <= 1 ||
        (!fileList->tarFlag && fileList->sendFileProcessed >= MAX_SEND_FILE_OPENED_PER_LIST + fileInfo->fileId - 1)) {
        CloseFile((DFileSession *)fileList->context, fileInfo);
    }
    return fileDataFrame;
}

static FileInfo *GetTarFileInfo(FileListTask *fileList)
{
    (void)fileList;
    return NULL;
}

static FileInfo *GetFileInfo(FileListTask *fileList)
{
    uint16_t fileId;
    uint32_t blockSequence;
    FileInfo *fileInfo = NULL;
    if (fileList->tarFlag == NSTACKX_TRUE) {
        return GetTarFileInfo(fileList);
    }
    if (fileList->newReadOutSet.fileId > 0) {
        if (PthreadMutexLock(&fileList->newReadOutSet.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex lock error");
            fileList->errCode = FILE_MANAGER_EMUTEX;
            return NULL;
        }
        fileId = fileList->newReadOutSet.fileId;
        blockSequence = fileList->newReadOutSet.blockSequence;
        fileList->newReadOutSet.fileId = 0;
        fileList->newReadOutSet.blockSequence = 0;
        if (PthreadMutexUnlock(&fileList->newReadOutSet.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex unlock error");
            fileList->errCode = FILE_MANAGER_EMUTEX;
            return NULL;
        }
        if (fileId > 0 && fileId <= fileList->fileNum && blockSequence < fileList->fileInfo[fileId - 1].totalBlockNum) {
            fileList->sendFileProcessed = (uint16_t)(fileId - 1);
            fileList->fileInfo[fileId - 1].maxSequenceSend = (int64_t)blockSequence - 1;
            for (uint16_t i = fileId + 1; i <= fileList->fileNum; i++) {
                fileList->fileInfo[i - 1].maxSequenceSend = -1;
                /* Close all files with larger fileId than new outset. */
                CloseFile((DFileSession *)fileList->context, &fileList->fileInfo[i - 1]);
            }
            /* new outset has been set and bytesTransferred of fileList should be reset */
            fileList->bytesTransferred = FileListGetBytesTransferred(fileList, NSTACKX_TRUE);
            fileList->bytesTransferredLastRecord = fileList->bytesTransferred;
        }
    }
    if (fileList->sendFileProcessed >= fileList->fileNum) {
        return NULL;
    }

    fileInfo = &fileList->fileInfo[fileList->sendFileProcessed];

    // filesize = 0 and sizeerror return file info; filesize = 0 and correct file return NULL
    
    if (fileInfo->specState == DFILE_SPEC_STATE_OPEN_FAIL ||
        fileInfo->errCode == FILE_MANAGER_FILE_SIZE_ERROR) {
        return fileInfo;
    }
    // other errorfile return null.
    if (fileInfo->errCode != FILE_MANAGER_EOK || fileInfo->fileSize == 0) {
        fileList->sendFileProcessed++;
        /* error ouccred and bytesTransferred of fileList should be reset */
        fileList->bytesTransferred = FileListGetBytesTransferred(fileList, NSTACKX_TRUE);
        return NULL;
    }
    return fileInfo;
}

static int32_t UpdateFileListsendstatus(FileListTask *fileList, FileInfo *fileInfo, uint8_t *isEnd)
{
    fileList->bytesTransferredLastRecord = fileList->bytesTransferred;
    if (GetElapseTime(&fileList->lastRecordTime) >= NOTIFY_PROGRESS_TIME_MS) {
        NotifyFileListMsg(fileList, FILE_MANAGER_TRANS_IN_PROGRESS);
        ClockGetTime(CLOCK_MONOTONIC, &fileList->lastRecordTime);
    }

    if (fileInfo->maxSequenceSend == (int32_t)(fileInfo->totalBlockNum - 1)) {
        DFileSession *session = (DFileSession *)fileList->context;
        if (session->isMultiPath == NSTACKX_FALSE) {
            struct stat statbuf;
            int32_t ret = fstat(fileInfo->fd, &statbuf);
            if (ret == -1) {
                DFILE_LOGE(TAG, "get fd:%d stat error: %d", fileInfo->fd, GetErrno());
                return NSTACKX_EFAILED;
            }
            if ((uint64_t)statbuf.st_size != fileInfo->fileSize) {
                DFILE_LOGE(TAG, "file size error, first fstat: %llu, second fstat: %llu",
                    fileInfo->fileSize, (uint64_t)statbuf.st_size);
                fileInfo->errCode = FILE_MANAGER_FILE_SIZE_ERROR;
                return NSTACKX_FILE_SIZE_ERROR;
            }
        }
        /* The files with smaller file id should be closed to match the limit of the number of opened files */
        if (fileInfo->fileId >= MAX_SEND_FILE_OPENED_PER_LIST) {
            CloseFile(session, &fileList->fileInfo[fileInfo->fileId - MAX_SEND_FILE_OPENED_PER_LIST]);
            if (!fileList->tarFlag) {
                /* error ouccred and bytesTransferred of fileList should be reset */
                fileList->bytesTransferred = FileListGetBytesTransferred(fileList, NSTACKX_TRUE);
            }
        }

        fileList->sendFileProcessed++;
        if (isEnd) {
            *isEnd = NSTACKX_TRUE;
        }
    }
    return NSTACKX_EOK;
}

void UpdateTarFileListSendStatus(FileListTask *fileList)
{
    uint64_t bytesTransFerred;
    bytesTransFerred = FileListGetBytesTransferred(fileList, NSTACKX_TRUE);

    fileList->bytesTransferredLastRecord = bytesTransFerred;
    NotifyFileListMsg(fileList, FILE_MANAGER_TRANS_IN_PROGRESS);

    if (fileList->tarFileInfo.maxSequenceSend == (int32_t)(fileList->tarFileInfo.totalBlockNum - 1)) {
        fileList->sendFileProcessed = fileList->fileNum;
        if (MAX_SEND_FILE_OPENED_PER_LIST <= 1) { // Macro maybe changed
            FileInfo *fileInfo = GetFileInfo(fileList);
            if (fileInfo != NULL) {
                CloseFile((DFileSession *)fileList->context, fileInfo);
            }
        }
    }
}

static void NotifyFileSendProcessing(FileListTask *fileList, FileInfo *fileInfo)
{
    if (fileInfo->hasSetProcess == NSTACKX_FALSE) {
        NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_SEND_PROCESSING);
        fileInfo->hasSetProcess = NSTACKX_TRUE;
    }
}

static FileDataFrame *CreateSendBlockFrame(FileManager *fileManager, FileListTask *fileList)
{
    FileInfo *fileInfo = NULL;
    uint8_t isStartFrame = NSTACKX_FALSE;
    uint8_t isEndFrame = NSTACKX_FALSE;
    FileDataFrame *fileDataFrame = NULL;
    fileInfo = GetFileInfo(fileList);
    if (fileInfo == NULL) {
        return NULL;
    }

    if (fileInfo->specState == DFILE_SPEC_STATE_OPEN_FAIL ||
        fileInfo->errCode == FILE_MANAGER_FILE_SIZE_ERROR) {
        fileList->sendFileProcessed++;
        goto L_ERROR;
    }

    if (fileInfo->maxSequenceSend == -1) {
        isStartFrame = NSTACKX_TRUE;
    }
    if (fileList->cryptPara.keylen > 0) {
#if DFILE_SUPPORT_ENCRYPT
        fileDataFrame = GetEncryptedDataFrame(fileManager, &fileList->cryptPara, fileInfo,
                                              (uint32_t)(fileInfo->maxSequenceSend + 1), fileList->transId);
#else
        DFILE_LOGE(TAG, "dfile do not support encrypt");
        return NULL;
#endif
    } else {
        fileDataFrame = GetNoEncryptedDataFrame(fileManager, fileInfo, (uint32_t)(fileInfo->maxSequenceSend + 1));
    }
    if (fileDataFrame == NULL) {
        DFILE_LOGE(TAG, "Can't get data from file");
        fileList->sendFileProcessed++;
        goto L_ERROR;
    }
    NotifyFileSendProcessing(fileList, fileInfo);
    fileList->hasUnInsetFrame = NSTACKX_TRUE;
    fileInfo->maxSequenceSend++;
    if (fileList->tarFlag != NSTACKX_TRUE) {
        if (fileInfo->maxSequenceSend == fileInfo->totalBlockNum - 1) {
            fileList->bytesTransferred += (uint64_t)(fileInfo->fileSize -
                (((uint64_t)fileInfo->standardBlockSize) * ((uint64_t)fileInfo->maxSequenceSend)));
        } else {
            fileList->bytesTransferred += fileInfo->standardBlockSize;
        }
        if (UpdateFileListsendstatus(fileList, fileInfo, &isEndFrame) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "UpdateFileListsendstatus fail!");
            free(fileDataFrame);
            goto L_ERROR;
        }
    } else {
        UpdateTarFileListSendStatus(fileList);
    }
    fileDataFrame->header.transId = htons(fileList->transId);
    fileDataFrame->header.type = NSTACKX_DFILE_FILE_DATA_FRAME;
    if (isEndFrame) {
        fileDataFrame->header.flag |= NSTACKX_DFILE_DATA_FRAME_END_FLAG;
    } else if (isStartFrame) {
        fileDataFrame->header.flag |= NSTACKX_DFILE_DATA_FRAME_START_FLAG;
    } else {
        fileDataFrame->header.flag |= NSTACKX_DFILE_DATA_FRAME_CONTINUE_FLAG;
    }
    return fileDataFrame;
L_ERROR:
    CloseFile((DFileSession *)fileList->context, fileInfo);
    NotifyFileMsg(fileList, fileInfo->fileId, FILE_MANAGER_SEND_FAIL);
    return NULL;
}

static void DefaultBlockFrameDtor(void *ptr)
{
    BlockFrame *block = (BlockFrame *)ptr;

    free(block->fileDataFrame);
    free(block);
}

static inline SendBlockFrameListPara *GetParaFromSocketIndex(FileManager *fm, BlockFrame *block)
{
    DFileSession *session = fm->context;
    uint8_t socketIndex = 0;
    FileDataFrameZS *frame = (FileDataFrameZS *)(void *)block->fileDataFrame;

    socketIndex = frame->socketIndex;
    block->socketIndex = socketIndex;
    if (session->mpSingleMode != MP_SINGLE_MODE_OFF) {
        return &fm->sendBlockFrameListPara[session->mpSingleMode];
    }
    return &fm->sendBlockFrameListPara[socketIndex];
}

static BlockFrame *AllocBlockFrame(const FileListTask *fileList, FileDataFrame *fileDataFrame)
{
    BlockFrame *ptr = NULL;

    ptr = (BlockFrame *)calloc(1, sizeof(*ptr));
    if (ptr == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NULL;
    }
    ptr->sendLen = 0;
    ptr->fileDataFrame = fileDataFrame;
    ptr->socketIndex = fileList->socketIndex;
    ptr->dtor = DefaultBlockFrameDtor;
    return ptr;
}

static int32_t PushFileBlockFrame(FileManager *fileManager, const FileListTask *fileList,
                                  FileDataFrame *fileDataFrame,
                                  uint8_t isRetran, uint8_t *isAdded)
{
    BlockFrame *blockFrame = NULL;
    SendBlockFrameListPara *para = &fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx];
    *isAdded = NSTACKX_FALSE;

    blockFrame = AllocBlockFrame(fileList, fileDataFrame);
    if (blockFrame == NULL) {
        fileManager->errCode = FILE_MANAGER_ENOMEM;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_EFAILED;
    }

    if ((fileDataFrame->header.flag & NSTACKX_DFILE_DATA_FRAME_RETRAN_FLAG) && CapsMpLinkSeq(fileManager->context)) {
        para = GetParaFromSocketIndex(fileManager, blockFrame);
    }

    if (PthreadMutexLock(&para->sendBlockFrameList.lock) != 0) {
        free(blockFrame);
        DFILE_LOGE(TAG, "pthread mutex lock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        goto L_ERR_FILE_MANAGER;
    }

    if (para->dropOnePacket && (para->blockSequence != ntohl(fileDataFrame->blockSequence))) {
        para->dropOnePacket = 0;
        free(blockFrame);
        DFILE_LOGI(TAG, "discard fileId %u seq %u because of retrans file", ntohs(fileDataFrame->fileId),
                   ntohl(fileDataFrame->blockSequence));
        goto L_ERR_FILE_UNLOCK;
    }

    if (isRetran) {
        ListInsertHead(para->sendRetranListTail, &blockFrame->list);
        para->sendRetranListTail = &blockFrame->list;
    } else {
        ListInsertTail(&para->sendBlockFrameList.head, &blockFrame->list);
    }
    *isAdded = NSTACKX_TRUE;
    para->sendBlockFrameList.size++;
L_ERR_FILE_UNLOCK:
    if (PthreadMutexUnlock(&para->sendBlockFrameList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        goto L_ERR_FILE_MANAGER;
    }
    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    SemPost(&para->semBlockListNotFull);
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    return NSTACKX_EFAILED;
}

void ClearSendFileList(FileManager *fileManager, FileListTask *fileList)
{
    SendRetranRequestNode *retranNode = NULL;
    for (uint32_t i = 0; i < fileList->fileNum; i++) {
        CloseFile((DFileSession *)fileList->context, &fileList->fileInfo[i]);
        free(fileList->fileInfo[i].fileName);
        fileList->fileInfo[i].fileName = NULL;
    }
    if (fileList->tarFlag) {
        CloseFile((DFileSession *)fileList->context, &fileList->tarFileInfo);
    }
    free(fileList->tarFileInfo.fileName);
    fileList->tarFileInfo.fileName = NULL;
    if (fileList->tarFileInfo.tarData != NULL) {
        free(fileList->tarFileInfo.tarData);
        fileList->tarFileInfo.tarData = NULL;
        NSTACKX_ATOM_FETCH_SUB(&fileManager->totalPackInMemory, fileList->tarFileInfo.fileSize);
    }
    SemDestroy(&fileList->semStop);
    if (PthreadMutexLock(&fileList->sendRetranList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
    }
    while (fileList->sendRetranList.size > 0) {
        retranNode = (SendRetranRequestNode *)ListPopFront(&fileList->sendRetranList.head);
        fileList->sendRetranList.size--;
        free(retranNode);
        retranNode = NULL;
    }
    if (PthreadMutexUnlock(&fileList->sendRetranList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
    }
    MutexListDestory(&fileList->sendRetranList);
    ClearCryptCtx(fileList->cryptPara.ctx);
    PthreadMutexDestroy(&fileList->newReadOutSet.lock);
    (void)memset_s(fileList, sizeof(FileListTask), 0, sizeof(FileListTask));
    free(fileList);
}

uint8_t PushRetranBlockFrame(FileManager *fileManager, const FileListTask *fileList, FileDataFrame *fileDataFrame)
{
    uint8_t ret = NSTACKX_FALSE;
    DFileSession *session = fileManager->context;
    SendBlockFrameListPara *para = NULL;
    if (fileDataFrame == NULL) {
        DFILE_LOGE(TAG, "frame is NULL");
        return ret;
    }

    if (CapsMpLinkSeq(session)) {
        uint8_t socketIndex = ((FileDataFrameZS *)(void *)fileDataFrame)->socketIndex;
        if (session->mpSingleMode == MP_SINGLE_MODE_OFF) {
            para = &fileManager->sendBlockFrameListPara[socketIndex];
        } else {
            para = &fileManager->sendBlockFrameListPara[session->mpSingleMode];
        }
    } else {
        para = &fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx];
    }
    CheckSendListFullAndWait(para);
    if (CheckManager(fileManager) != NSTACKX_EOK) {
        return ret;
    }
    if (PushFileBlockFrame(fileManager, fileList, fileDataFrame, NSTACKX_TRUE, &ret) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "push retran block error");
    }
    return ret;
}

uint8_t PushSendBlockFrame(FileManager *fileManager, const FileListTask *fileList, FileDataFrame *fileDataFrame)
{
    uint8_t isAdded = NSTACKX_FALSE;
    SendBlockFrameListPara *para = &fileManager->sendBlockFrameListPara[fileList->bindedSendBlockListIdx];

    if (fileDataFrame == NULL) {
        return NSTACKX_FALSE;
    }

    CheckSendListFullAndWait(para);
    if (CheckManager(fileManager) != NSTACKX_EOK) {
        return NSTACKX_FALSE;
    }
    if (PushFileBlockFrame(fileManager, fileList, fileDataFrame, NSTACKX_FALSE, &isAdded) != NSTACKX_EOK) {
        return NSTACKX_FALSE;
    }

    return isAdded;
}

static uint8_t CreateSendBlockTarFrames(FileManager *fileManager, FileListTask *fileList)
{
    (void)fileManager;
    (void)fileList;
    return NSTACKX_FALSE;
}

static void BitMapInit(uint8_t *base, uint32_t count, uint16_t size)
{
    BitMap *bm = (BitMap *)(base + count * size);
    uint32_t num;
    uint8_t v = 0xFF;

    bm->size = size;
    bm->count = (uint16_t)count;
    num = count / BITS_PER_UINT8;
    if (count % BITS_PER_UINT8) {
        num++;
        for (uint32_t i = 0; i < count % BITS_PER_UINT8; i++) {
            v &= ~((uint8_t)1 << i);
        }
        bm->mem[num - 1] = v;
    }
}

static uint32_t GetMaxCount(FileManager *fm, FileInfo *info, uint32_t *index)
{
    uint32_t count = RW_IOV_MAX;
    uint32_t remainder = info->totalBlockNum - (uint32_t)(info->maxSequenceSend + 1);
    uint32_t size = 0;
    uint32_t curSize, maxSize, usedSize;
    SendBlockFrameListPara *para = NULL;

    for (uint16_t i = 0; i < fm->sendFrameListNum; i++) {
        para = &fm->sendBlockFrameListPara[i];
        maxSize = para->sendBlockFrameList.maxSize;
        usedSize = NSTACKX_ATOM_FETCH(&para->sendBlockFrameList.size);
        if (usedSize >= maxSize) {
            NSTACKX_ATOM_FETCH_INC(&para->sendListFullTimes);
            continue;
        }
        curSize = maxSize - usedSize;
        if (curSize > size) {
            size = curSize;
            *index = i;
        }
    }

    return MIN3(count, size, remainder);
}

static uint32_t GetMaxCountInternal(FileManager *fm, FileListTask *task, FileInfo *info, uint32_t *index)
{
    uint32_t count;

    do {
        count = GetMaxCount(fm, info, index);
        if (count > 0) {
            break;
        } else {
            if (task->sendRetranList.size > 0) {
                break;
            }
            if (usleep(USEC_TICKS_PER_MSEC) != 0) {
                DFILE_LOGE(TAG, "usleep(1000) failed");
            }
        }
    } while (1);

    return count;
}

static inline FileDataFrameZS *FrameAt(uint8_t *base, uint32_t index, uint32_t size)
{
    return (FileDataFrameZS *)(base + index * (size + sizeof(FileDataFrameZS)));
}

static inline uint32_t GetFramePayloadLength(const FileListTask *task, const FileInfo *info, uint16_t hdrEncLen)
{
    uint32_t len = info->standardBlockSize;
    len += hdrEncLen;
    DFileSession *session = task->context;
    uint32_t crcLen = 0;

    if ((session != NULL) && ((task->cryptPara.keylen > 0)) && (CapsCrcCheck(session))) {
        crcLen = DFILE_CHECKSUM_LENGTH;
    }

    return task->cryptPara.keylen > 0 ? (len + GCM_ADDED_LEN + crcLen) : len;
}

static struct iovec *AllocateIov(uint32_t count, uint8_t *base, uint32_t payloadLen,
    FileInfo *info, uint16_t hdrEncLen)
{
    struct iovec *iov = NULL;

    iov = calloc(count, sizeof(struct iovec));
    if (iov) {
        for (uint32_t i = 0; i < count; i++) {
            iov[i].iov_base = FrameAt(base, i, payloadLen)->blockPayload + hdrEncLen;
            iov[i].iov_len = info->standardBlockSize;
        }
    }

    return iov;
}

static void SetHeaderFlag(FileDataFrameZS *frame, const FileInfo *info)
{
    frame->header.type = NSTACKX_DFILE_FILE_DATA_FRAME;
    if (info->maxSequenceSend == 0) {
        frame->header.flag |= NSTACKX_DFILE_DATA_FRAME_START_FLAG;
    } else if (info->maxSequenceSend == info->totalBlockNum - 1) {
        frame->header.flag |= NSTACKX_DFILE_DATA_FRAME_END_FLAG;
    } else {
        frame->header.flag |= NSTACKX_DFILE_DATA_FRAME_CONTINUE_FLAG;
    }
}

static void LinkSeqInsertCrc(DFileSession *session, FileDataFrameZS *frame, uint16_t *length, uint32_t crcValue,
    uint32_t crcLen)
{
    if ((session != NULL) && (CapsCrcCheck(session))) {
        if (memcpy_s(frame->blockPayload + *length, DFILE_CHECKSUM_LENGTH, &crcValue, DFILE_CHECKSUM_LENGTH) !=
            EOK) {
            DFILE_LOGE(TAG, "memcpy_s crc value failed");
        }
        *length += crcLen;
    }
}

static int32_t ConstructFrames(uint8_t *base, uint32_t count, FileInfo *info, FileListTask *task,
    uint32_t read, uint16_t hdrEncLen)
{
    uint32_t crcValue, crcLen = 0, payloadLen = GetFramePayloadLength(task, info, hdrEncLen);
    uint16_t length = 0;
    uint8_t *buf = NULL;
    DFileSession *session = task->context;

    if (task->cryptPara.keylen > 0) {
        buf = calloc(1, payloadLen);
        if (buf == NULL) {
            return NSTACKX_EFAILED;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        FileDataFrameZS *frame = FrameAt(base, i, payloadLen);
        if (read >= info->standardBlockSize) {
            read -= info->standardBlockSize;
            length = info->standardBlockSize;
        } else {
            length = (uint16_t)read;
            read = 0;
        }
        info->maxSequenceSend++;
        if (hdrEncLen > 0) {
            if (WriteHeaderEnc(frame->blockPayload, hdrEncLen, info->fileId,
                (uint32_t)info->maxSequenceSend, task->transId) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "write header enc data failed");
                info->maxSequenceSend--;
                free(buf);
                return NSTACKX_EFAILED;
            }
            length += hdrEncLen;
        }
        if (task->cryptPara.keylen > 0) {
            /* calculate crc */
            if ((session != NULL) && (CapsCrcCheck(session))) {
                crcValue = DFileCheckSum32(frame->blockPayload, length);
                crcLen = DFILE_CHECKSUM_LENGTH;
            }

            if (AesGcmEncrypt(frame->blockPayload, length, &task->cryptPara, buf, payloadLen - crcLen) == 0) {
                DFILE_LOGE(TAG, "AesGcmEncrypt failed %u/%u length %hu payloadLen %u", i, count, length, payloadLen);
                info->maxSequenceSend--;
                free(buf);
                return NSTACKX_EFAILED;
            }
            length += GCM_ADDED_LEN;
            if (memcpy_s(frame->blockPayload, payloadLen, buf, payloadLen) != EOK) {
                info->maxSequenceSend--;
                free(buf);
                return NSTACKX_EFAILED;
            }

            LinkSeqInsertCrc(session, frame, &length, crcValue, crcLen);
        }
        length += sizeof(FileDataFrameZS) - sizeof(DFileFrameHeader);
        frame->header.transId = htons(task->transId);
        frame->header.length = htons(length);
        frame->fileId = htons(info->fileId);
        frame->blockSequence = htonl((uint32_t)info->maxSequenceSend);
        SetHeaderFlag(frame, info);
    }
    if (task->cryptPara.keylen > 0) {
        free(buf);
    }
    return NSTACKX_EOK;
}

static void CreateFailure(void *base, const FileListTask *task, FileInfo *info)
{
    free(base);
    info->errCode = FILE_MANAGER_FILE_EOTHER;
    CloseFile((DFileSession *)task->context, info);
    NotifyFileMsg(task, info->fileId, FILE_MANAGER_SEND_FAIL);
}

static void *CreateMultiFrames(FileManager *fm, FileListTask *task, uint32_t *ptr, uint32_t *index)
{
    FileInfo *info = GetFileInfo(task);
    void *base = NULL;
    uint32_t count = 0, payloadLen = 0;
    ssize_t expected, read;
    size_t bytes = 0;
    struct iovec *iov = NULL;

    if (info == NULL || FileInfoReadInit((DFileSession *)fm->context, info) != NSTACKX_EOK) {
        return NULL;
    }
    uint16_t hdrEncLen = UseHeaderEnc((DFileSession *)fm->context) ? GetHeaderEncLen() : 0;
    payloadLen = GetFramePayloadLength(task, info, hdrEncLen);
    count = GetMaxCountInternal(fm, task, info, index);
    if (count == 0) {
        return NULL;
    }
    expected = count * info->standardBlockSize;
    if ((uint64_t)expected > info->fileSize - info->fileOffset) {
        expected = (ssize_t)(info->fileSize - info->fileOffset);
    }

    bytes = count * (payloadLen + sizeof(FileDataFrameZS)) + BitMapBytes(count);
    base = calloc(1, bytes);
    if (base == NULL) {
        return NULL;
    }

    BitMapInit(base, count, payloadLen + sizeof(FileDataFrameZS));
    iov = AllocateIov(count, base, payloadLen, info, hdrEncLen);
    if (iov == NULL) {
        free(base);
        return NULL;
    }

    read = CapsNoRW(fm->context) ? expected : preadv(info->fd, iov, count, (off_t)info->fileOffset);
    free(iov);

    if (expected != read) {
        DFILE_LOGE(TAG, "preadv returned %zd expected %zd", read, expected);
        CreateFailure(base, task, info);
        return NULL;
    }

    if (ConstructFrames(base, count, info, task, (uint32_t)read, hdrEncLen) != NSTACKX_EOK) {
        CreateFailure(base, task, info);
        return NULL;
    }
    info->fileOffset += (uint64_t)read;
    fm->iorBytes += (uint64_t)read;
    task->hasUnInsetFrame = NSTACKX_TRUE;
    task->bytesTransferred += (uint64_t)read;
    *ptr = count;
    UpdateFileListsendstatus(task, info, NULL);
    return base;
}

static void LinkSeqDtor(void *ptr)
{
    BlockFrame *block = (BlockFrame *)ptr;
    uint32_t offset = block->offset;
    FileDataFrameZS *frame = (FileDataFrameZS *)block->fileDataFrame;
    uint16_t index = block->blockIndex;
    BitMap *bm = (BitMap *)((uint8_t *)frame + offset);
    void *base = BitMapBase(bm);

    BitMapSet(bm, block->blockIndex);
    if (BitMapAllSet(bm)) {
        free(base);

        base = (uint8_t *)block - sizeof(BlockFrame) * index;
        free(base);
    }
}

static void CheckSemValue(SendBlockFrameListPara *para)
{
    int32_t semValue;
    sem_t *sem = &para->semBlockListNotFull;
    SemGetValue(sem, &semValue);
    if (semValue == 0) {
        para->sendListFullTimes++;
    }
    (void)PthreadMutexUnlock(&para->sendBlockFrameList.lock);
    SemWait(sem);
    (void)PthreadMutexLock(&para->sendBlockFrameList.lock);
}

static uint8_t PushMultiFrames(FileManager *fm, FileListTask *task, void *base,
    uint32_t count, uint32_t index)
{
    SendBlockFrameListPara *para = NULL;
    BlockFrame *block = NULL;
    uint32_t standardBlockSize = GetStandardBlockSize(fm);
    void *bm = NULL;
    DFileSession *session = fm->context;
    uint32_t payloadLen = standardBlockSize;
    uint32_t crcLen = 0;

    if ((session != NULL) && (CapsCrcCheck(session))) {
        crcLen = DFILE_CHECKSUM_LENGTH;
    }
    payloadLen += UseHeaderEnc((DFileSession *)fm->context) ? GetHeaderEncLen() : 0;
    if (!base) {
        return NSTACKX_FALSE;
    }

    block = calloc(count, sizeof(*block));
    if (block == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NSTACKX_FALSE;
    }

    if (task->cryptPara.keylen > 0) {
        payloadLen += (GCM_ADDED_LEN + crcLen);
    }
    bm = FrameAt(base, count, payloadLen);
    para = &fm->sendBlockFrameListPara[index];
    (void)PthreadMutexLock(&para->sendBlockFrameList.lock);
    for (uint32_t i = 0; i < count; i++) {
        block[i].fileDataFrame = (FileDataFrame *)FrameAt(base, i, payloadLen);
        if (CapsTcp(session)) {
            block[i].sendLen = 0;
        }
        block[i].offset = (uint32_t)((uintptr_t)bm - (uintptr_t)block[i].fileDataFrame);
        block[i].dtor = LinkSeqDtor;
        block[i].socketIndex = index;
        block[i].blockIndex = (uint16_t)i;
        ListInsertTail(&para->sendBlockFrameList.head, &block[i].list);
        para->sendBlockFrameList.size++;
        CheckSemValue(para);
    }

    (void)PthreadMutexUnlock(&para->sendBlockFrameList.lock);

    SemPost(&session->outboundQueueWait[index]);

    return NSTACKX_TRUE;
}

void SendTaskProcess(FileManager *fileManager, FileListTask *fileList)
{
    FileDataFrame *fileDataFrame = NULL;
    uint8_t isAdded, isEmpty;
    while (NSTACKX_TRUE) {
        if (CheckFilelist(fileList) != NSTACKX_EOK || CheckManager(fileManager) != NSTACKX_EOK) {
            break;
        }
        isEmpty = NSTACKX_FALSE;
        if (fileList->sendRetranList.size == 0) {
            isEmpty = NSTACKX_TRUE;
        }
        if (isEmpty != NSTACKX_TRUE) {
            fileDataFrame = CreateRetranBlockFrame(fileManager, fileList);
            isAdded = PushRetranBlockFrame(fileManager, fileList, fileDataFrame);
        } else if (fileList->sendFileProcessed >= fileList->fileNum && fileList->newReadOutSet.fileId == 0) {
            SemWait(&fileList->semStop);
            continue;
        } else {
            if (CapsMpLinkSeq(fileManager->context)) {
                uint32_t count = 0, index = 0;
                fileDataFrame = CreateMultiFrames(fileManager, fileList, &count, &index);
                isAdded = PushMultiFrames(fileManager, fileList, fileDataFrame, count, index);
            } else if ((fileList->tarFlag == NSTACKX_TRUE) && (fileList->tarFinished != NSTACKX_TRUE)) {
                isAdded = CreateSendBlockTarFrames(fileManager, fileList);
            } else {
                fileDataFrame = CreateSendBlockFrame(fileManager, fileList);
                isAdded = PushSendBlockFrame(fileManager, fileList, fileDataFrame);
            }
        }
        if (fileDataFrame != NULL) {
            if (isAdded != NSTACKX_TRUE) {
                free(fileDataFrame);
            }
            fileList->hasUnInsetFrame = NSTACKX_FALSE;
        }
    }

    if (fileList->errCode != FILE_MANAGER_EOK) {
        DFILE_LOGE(TAG, "send task process failed %d", fileList->errCode);
        NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
    }
}

uint64_t PackGetTarBlockLen(const FileListTask *fmFileList)
{
    char pathSeparator = '/';
    uint64_t tarFilesTotalLen = 0;
    uint64_t blockCnt;
    uint32_t i;
    char *path = NULL;

    for (i = 0; i < fmFileList->fileNum; i++) {
        tarFilesTotalLen += BLOCK_LEN;

        path = fmFileList->fileInfo[i].fileName;
        if (strlen(path) > MAX_NAME_LEN) {
            // +1 because of the string end '\0'
            tarFilesTotalLen += BLOCK_LEN +
                (((strlen(path) + 1 - (long long)(path[0] == pathSeparator) + BLOCK_LEN - 1) / BLOCK_LEN) * BLOCK_LEN);
        }

        // file body length
        blockCnt = (fmFileList->fileInfo[i].fileSize + BLOCK_LEN - 1) / BLOCK_LEN;
        tarFilesTotalLen += (blockCnt * BLOCK_LEN);
    }

    // file tail paddings length
    tarFilesTotalLen += BLOCK_LEN;

    return tarFilesTotalLen;
}

static int32_t AddTarFileInfo(const char *tarFileName, FileListTask *fmFileList, uint16_t standardBlockSize)
{
    uint64_t tarFilesTotalLen;
    tarFilesTotalLen = PackGetTarBlockLen(fmFileList);
    fmFileList->blockOffset = 0;
    fmFileList->tarFrame = NULL;
    fmFileList->tarFileInfo.fd = NSTACKX_INVALID_FD;
    fmFileList->tarFileInfo.fileSize = tarFilesTotalLen;
    fmFileList->tarFileInfo.standardBlockSize = standardBlockSize;
    fmFileList->tarFileInfo.totalBlockNum = (uint32_t)((tarFilesTotalLen + standardBlockSize - 1) / standardBlockSize);
    fmFileList->tarFileInfo.fileId = 1;
    fmFileList->tarFileInfo.maxSequenceSend = -1;
    fmFileList->tarFileInfo.tarData = NULL;
    fmFileList->tarFileInfo.writeOffset = 0;
    DFILE_LOGI(TAG, "tarLen: %llu, blockNum: %u, endLen: %llu", tarFilesTotalLen,
               fmFileList->tarFileInfo.totalBlockNum, tarFilesTotalLen % standardBlockSize);
    fmFileList->tarFileInfo.fileName = DFileRealPath((DFileSession *)fmFileList->context, tarFileName, NULL);
    if ((fmFileList->tarFileInfo.fileName == NULL) ||
        (!IsAccessiblePath((DFileSession *)fmFileList->context, fmFileList->tarFileInfo.fileName, R_OK, S_IFREG))) {
        free(fmFileList->tarFileInfo.fileName);
        fmFileList->tarFileInfo.fileName = NULL;
        return NSTACKX_EFAILED;
    }
    fmFileList->tarFd = NULL;
    fmFileList->totalBytes = fmFileList->tarFileInfo.fileSize;
    return NSTACKX_EOK;
}

static int32_t AddSendFileInfo(const SendFileListInfo *fileListInfo,
                               FileListTask *fmFileList, uint16_t standardBlockSize)
{
    uint16_t i;
    FileInfo *fileInfo = NULL;
    for (i = 0; i < fmFileList->fileNum; i++) {
        if (fileListInfo->fileList[i] == NULL) {
            goto L_ERR_FILE_MANAGER;
        }
        fileInfo = &fmFileList->fileInfo[i];
        fileInfo->fileName = DFileRealPath((DFileSession *)fmFileList->context, fileListInfo->fileList[i], NULL);
        if (fileInfo->fileName == NULL) {
            DFILE_LOGE(TAG, "can't get canonicalized absolute pathname, error(%d)", errno);
            goto L_ERR_FILE_MANAGER;
        }
        fileInfo->fileSize = fileListInfo->fileSize[i];
        fileInfo->standardBlockSize = standardBlockSize;
        fileInfo->totalBlockNum = (uint32_t)(fileInfo->fileSize / standardBlockSize);
        if (fileInfo->fileSize % standardBlockSize != 0) {
            fileInfo->totalBlockNum++;
        }
        fmFileList->totalBytes += fileInfo->fileSize;
        fileInfo->fileId = i + 1;
        fileInfo->startOffset = fileListInfo->startOffset[i];
        fileInfo->maxSequenceSend = -1;
        fileInfo->fd = NSTACKX_INVALID_FD;
        if (!IsAccessiblePath((DFileSession *)fmFileList->context, fileInfo->fileName, R_OK,
            (fileListInfo->specState[i] == DFILE_SPEC_STATE_ISDIR) ? S_IFDIR : S_IFREG)) {
            fileInfo->errCode = FILE_MANAGER_FILE_EACCES;
            fileInfo->specState = DFILE_SPEC_STATE_OPEN_FAIL;
        } else {
            fileInfo->errCode = FILE_MANAGER_EOK;
            fileInfo->specState = fileListInfo->specState[i];
        }
        fileInfo->fileOffset = 0;
        fileInfo->tarData = NULL;
        fileInfo->writeOffset = 0;
        fileInfo->toDelIfExist = false;
    }

    if (fmFileList->tarFlag &&
        AddTarFileInfo(fileListInfo->fileList[fmFileList->fileNum], fmFileList, standardBlockSize) != NSTACKX_EOK) {
        goto L_ERR_FILE_MANAGER;
    }

    return NSTACKX_EOK;
L_ERR_FILE_MANAGER:
    for (i = 0; i < fmFileList->fileNum; i++) {
        free(fmFileList->fileInfo[i].fileName);
        fmFileList->fileInfo[i].fileName = NULL;
    }
    return NSTACKX_EFAILED;
}

static int32_t InitSendFilesOutSet(FileListTask *fmFileList)
{
    if (PthreadMutexInit(&fmFileList->newReadOutSet.lock, NULL) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexInit error");
        return NSTACKX_EFAILED;
    }
    fmFileList->newReadOutSet.fileId = 0;
    fmFileList->newReadOutSet.blockSequence = 0;
#ifdef ABM_SWITCH
    fmFileList->newReadOutSet.counter = 0;
#endif
    return NSTACKX_EOK;
}

static FileListTask *CreateSendFileList(const SendFileListInfo *fileListInfo,
                                        uint16_t standardBlockSize, const FileListMsgPara *msgPara)
{
    FileListTask *fmFileList = NULL;
    fmFileList = (FileListTask *)calloc(1, sizeof(FileListTask));
    if (fmFileList == NULL) {
        DFILE_LOGE(TAG, "file list calloc error");
        return NULL;
    }
    fmFileList->transId = fileListInfo->transId;
    fmFileList->fileNum = fileListInfo->fileNum;
    fmFileList->tarFlag = fileListInfo->tarFlag;
    fmFileList->smallFlag = fileListInfo->smallFlag;
    if (SemInit(&fmFileList->semStop, 0, 0) != 0) {
        DFILE_LOGE(TAG, "SemInit error");
        goto L_ERR_FILE_MANAGER;
    }
    fmFileList->runStatus = FILE_LIST_STATUS_IDLE;
    fmFileList->stopType = FILE_LIST_TRANSFER_FINISH;
    fmFileList->isOccupied = NSTACKX_FALSE;
    fmFileList->errCode = FILE_MANAGER_EOK;
    fmFileList->sendFileProcessed = 0;
    if (msgPara != NULL) {
        fmFileList->msgReceiver = msgPara->msgReceiver;
        fmFileList->context = msgPara->context;
    }

    if (MutexListInit(&fmFileList->sendRetranList, NSTACKX_MAX_RETRAN_BLOCK_NUM) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "sendRetranList init error");
        SemDestroy(&fmFileList->semStop);
        goto L_ERR_FILE_MANAGER;
    }

    if (InitSendFilesOutSet(fmFileList) != NSTACKX_EOK) {
        SemDestroy(&fmFileList->semStop);
        MutexListDestory(&fmFileList->sendRetranList);
        DFILE_LOGE(TAG, "InitRetranFilesInfo error");
        goto L_ERR_FILE_MANAGER;
    }

    if (AddSendFileInfo(fileListInfo, fmFileList, standardBlockSize) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AddSendFileInfo init error");
        SemDestroy(&fmFileList->semStop);
        MutexListDestory(&fmFileList->sendRetranList);
        PthreadMutexDestroy(&fmFileList->newReadOutSet.lock);
        goto L_ERR_FILE_MANAGER;
    }
    return fmFileList;
L_ERR_FILE_MANAGER:
    (void)memset_s(fmFileList, sizeof(FileListTask), 0, sizeof(FileListTask));
    free(fmFileList);
    return NULL;
}

uint32_t GetTargetSendBlockListIdx(const FileManager *fileManager, uint8_t socketIndex)
{
    uint32_t ret = 0;
    uint32_t bindingNum = NSTACKX_MAX_PROCESSING_TASK_NUM;
    DFileSession *session = (DFileSession*)fileManager->context;

    if (session->isMultiPath) {
        return socketIndex;
    }

    for (uint32_t i = 0; i < fileManager->sendFrameListNum; i++) {
        if (fileManager->sendBlockFrameListPara[i].bandingTransNum < bindingNum) {
            bindingNum = fileManager->sendBlockFrameListPara[i].bandingTransNum;
            ret = i;
        }
    }
    return ret;
}

int32_t FileManagerSendFileTask(FileManager *fileManager, const SendFileListInfo *fileListInfo,
                                const FileListMsgPara *msgPara)
{
    FileListTask *fmFileList = NULL;
    uint16_t standardBlockSize;
    if (CheckSenderManager(fileManager) != NSTACKX_EOK || fileListInfo == NULL ||
        fileListInfo->fileNum == 0 || fileListInfo->fileNum > NSTACKX_DFILE_MAX_FILE_NUM) {
        return NSTACKX_EINVAL;
    }
    if (fileManager->taskList.size >= fileManager->taskList.maxSize) {
        DFILE_LOGE(TAG, "task list is full");
        return NSTACKX_EFAILED;
    }
    standardBlockSize = GetStandardBlockSize(fileManager);
    if (standardBlockSize == 0) {
        return NSTACKX_EFAILED;
    }

    fmFileList = CreateSendFileList(fileListInfo, standardBlockSize, msgPara);
    if (fmFileList == NULL) {
        return NSTACKX_EFAILED;
    }
    fmFileList->maxFrameLength = fileManager->maxFrameLength;
    fmFileList->epollfd = fileManager->epollfd;
    fmFileList->eventNodeChain = fileManager->eventNodeChain;
#if DFILE_SUPPORT_ENCRYPT
    if (fileManager->keyLen > 0 && SetCryptPara(fmFileList, fileManager->key, fileManager->keyLen) != NSTACKX_EOK) {
        ClearSendFileList(fileManager, fmFileList);
        return NSTACKX_EFAILED;
    }
#endif
    PeerInfo *peerinfo = ClientGetPeerInfoByTransId(fileListInfo->transId, (DFileSession *)fileManager->context);
    if (!peerinfo) {
        ClearSendFileList(fileManager, fmFileList);
        return NSTACKX_EFAILED;
    }
    fmFileList->socketIndex = peerinfo->socketIndex;
    if (!CapsMpLinkSeq(fileManager->context)) {
        fmFileList->bindedSendBlockListIdx = GetTargetSendBlockListIdx(fileManager, peerinfo->socketIndex);
    }
    if (MutexListAddNode(&fileManager->taskList, &fmFileList->list, NSTACKX_FALSE) != NSTACKX_EOK) {
        ClearSendFileList(fileManager, fmFileList);
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_EFAILED;
    }
    fileManager->totalBytes += fmFileList->totalBytes;
    if (!CapsMpLinkSeq(fileManager->context)) {
        fileManager->sendBlockFrameListPara[fmFileList->bindedSendBlockListIdx].bandingTransNum++;
    }
    SemPost(&fileManager->semTaskListNotEmpty);
    return NSTACKX_EOK;
}

static SendRetranRequestNode *CreateRetranRequestNode(const DataRetryUnit *unit)
{
    SendRetranRequestNode *retranNode = NULL;
    retranNode = (SendRetranRequestNode *)calloc(1, sizeof(SendRetranRequestNode));
    if (retranNode == NULL) {
        DFILE_LOGE(TAG, "calloc error");
        return NULL;
    }
    retranNode->fileId = unit->fileId;
    retranNode->blockSequence = unit->blockSequence;
    return retranNode;
}

static SendRetranRequestNode *CreateRetranRequestNodeZS(const LinkRetryUnit *unit)
{
    SendRetranRequestNode *retranNode = NULL;
    retranNode = (SendRetranRequestNode *)calloc(1, sizeof(SendRetranRequestNode));
    if (retranNode == NULL) {
        DFILE_LOGE(TAG, "calloc error");
        return NULL;
    }
    retranNode->socketIndex = unit->socketIndex;
    retranNode->fileId = unit->fileId;
    retranNode->blockSequence = unit->blockSequence;
    retranNode->linkSequence = unit->linkSequence;
    return retranNode;
}

static int32_t PushSendRetranBlockNode(FileListTask *fileList, const DataRetryUnit *retryUnit, uint32_t retranNum)
{
    SendRetranRequestNode *retranNode = NULL;
    uint32_t addedNum = 0;
    int32_t ret = FILE_MANAGER_EOK;
    if (PthreadMutexLock(&fileList->sendRetranList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return FILE_MANAGER_EMUTEX;
    }
    while (fileList->sendRetranList.size < fileList->sendRetranList.maxSize && addedNum < retranNum) {
        retranNode = CreateRetranRequestNode(&retryUnit[addedNum]);
        if (retranNode == NULL) {
            ret = FILE_MANAGER_ENOMEM;
            break;
        }
        ListInsertTail(&fileList->sendRetranList.head, &retranNode->list);
        fileList->sendRetranList.size++;
        addedNum++;
    }
    DFILE_LOGI(TAG, "transId %u block retran number %u retranList size %u",
        fileList->transId, retranNum, fileList->sendRetranList.size);
    if (PthreadMutexUnlock(&fileList->sendRetranList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        ret = FILE_MANAGER_EMUTEX;
    }
    return ret;
}

int32_t FileManagerSendRetranList(FileManager *fileManager, const DataRetryUnit *retryUnit, uint32_t retranNum,
    uint16_t transId)
{
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred;
    if (CheckSenderManager(fileManager) != NSTACKX_EOK ||
        fileManager->maxFrameLength <= offsetof(FileDataFrame, blockPayload) || retryUnit == NULL || retranNum == 0) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }
    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred) {
        DFILE_LOGE(TAG, "get target file list error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_EFAILED;
    }
    if (CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
        DFILE_LOGI(TAG, "target file list is not available");
        return NSTACKX_EFAILED;
    }
    fileList->errCode = PushSendRetranBlockNode(fileList, retryUnit, retranNum);
    if (fileList->errCode != FILE_MANAGER_EOK) {
        NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
        return NSTACKX_EFAILED;
    }
    SemPost(&fileList->semStop);
    return NSTACKX_EOK;
}

static int32_t CheckFileListError(uint16_t transId, FileManager *fileManager, FileListTask *fileList,
    uint8_t isErrorOccurred)
{
    if (isErrorOccurred) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_EFAILED;
    }
    if (CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
        DFILE_LOGI(TAG, "target file list is not available transId %hu", transId);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void AddToArray(FileListTask **array, FileListTask *fileList, uint32_t *pnum)
{
    uint32_t num = *pnum;
    bool exist = false;

    if (num >= NSTACKX_FILE_MANAGER_THREAD_NUM) {
        return;
    }
    for (uint32_t j = 0; j < num; j++) {
        if (array[j] == fileList) {
            exist = true;
            break;
        }
    }
    if (!exist) {
        array[num++] = fileList;
    }
    *pnum = num;
}

static void WakeUpArray(FileListTask **array, uint32_t num)
{
    for (uint32_t i = 0; i < num; i++) {
        SemPost(&array[i]->semStop);
        array[i]->rtxPending = NSTACKX_TRUE;
    }
}

int32_t FileManagerSendRetranListZS(FileManager *fileManager, const LinkRetryUnit *retryUnit, uint32_t retranNum)
{
    FileListTask *fileList = NULL;
    FileListTask *array[NSTACKX_FILE_MANAGER_THREAD_NUM] = { NULL };
    uint32_t num = 0, k = 0;
    uint8_t isErrorOccurred;
    int32_t err = NSTACKX_EOK;
    if (CheckSenderManager(fileManager) != NSTACKX_EOK ||
        fileManager->maxFrameLength <= offsetof(FileDataFrame, blockPayload) || retryUnit == NULL || retranNum == 0) {
        return NSTACKX_EINVAL;
    }
    for (uint32_t i = 0; i < retranNum; i++) {
        uint16_t transId = retryUnit[i].transId;
        fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
        if (CheckFileListError(transId, fileManager, fileList, isErrorOccurred) != NSTACKX_EOK) {
            break;
        }
        if (fileList->sendRetranList.size >= fileList->sendRetranList.maxSize) {
            DFILE_LOGI(TAG, "fileList exceeds limit %u", fileList->sendRetranList.size);
            continue;
        }
        AddToArray(array, fileList, &num);
        SendRetranRequestNode *retranNode = CreateRetranRequestNodeZS(&retryUnit[i]);
        if (retranNode == NULL) {
            NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
            err = NSTACKX_EFAILED;
            break;
        }
        if (PthreadMutexLock(&fileList->sendRetranList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex lock error");
            free(retranNode);
            NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
            err = NSTACKX_EFAILED;
            break;
        }
        ListInsertTail(&fileList->sendRetranList.head, &retranNode->list);
        fileList->sendRetranList.size++;
        k++;

        if (PthreadMutexUnlock(&fileList->sendRetranList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex unlock error");
            NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
            err = NSTACKX_EFAILED;
            break;
        }
    }
    DFILE_LOGI(TAG, "pushed %u/%u block retrans num", k, retranNum);
    WakeUpArray(array, num);
    return err;
}

static int32_t GetRetranFileLostBlocks(const FileListTask *fileList, uint16_t fileId, uint32_t blockSequence)
{
    uint32_t ret = 0;

    if (fileList->tarFlag && fileList->tarFinished) {
        return (int32_t)(fileList->tarFileInfo.totalBlockNum - blockSequence);
    }

    for (uint16_t i = fileId; i <= fileList->sendFileProcessed + 1 && i <= fileList->fileNum; i++) {
        ret += (uint32_t)(fileList->fileInfo[i - 1].maxSequenceSend + 1);
    }

    if (ret >= blockSequence) {
        ret -= blockSequence;
    } else {
        ret = 0;
    }

    if (ret > INT32_MAX) {
        ret = INT32_MAX;
    }
    return (int32_t)ret;
}

static uint8_t IsValidOutSet(const FileListTask *fileList, uint16_t fileId, uint32_t blockSequence)
{
    uint32_t totalBlockNum;
    uint16_t fileNum;
    fileNum = (fileList->tarFlag == NSTACKX_TRUE) ? 1 : fileList->fileNum;
    if (fileId == 0 || fileId > fileNum) {
        DFILE_LOGE(TAG, "new outset fileId is illegal");
        return NSTACKX_FALSE;
    }

    totalBlockNum = (fileList->tarFlag == NSTACKX_TRUE) ?
                     fileList->tarFileInfo.totalBlockNum : fileList->fileInfo[fileId - 1].totalBlockNum;
    if (blockSequence >= totalBlockNum) {
        DFILE_LOGE(TAG, "new outset blockSequence is illegal");
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

#ifdef ABM_SWITCH
static bool SetRetransCounter(FileListTask *fileList)
{
    fileList->newReadOutSet.counter++;
    if (fileList->newReadOutSet.counter >= RETRANS_COUNTER_INTERVAL) {
        fileList->newReadOutSet.counter = 0;
        DFILE_LOGI(TAG, "ABM_SWITCH newReadOutSet.counter >= %d, retrans dropped block", RETRANS_COUNTER_INTERVAL);
    } else {
        DFILE_LOGI(TAG, "ABM_SWITCH newReadOutSet.counter %d", fileList->newReadOutSet.counter);
        return false;
    }
    return true;
}
#endif

#ifdef ABM_SWITCH
int32_t FileManagerResetSendOutSet(FileManager *fileManager, uint16_t fileId, uint32_t blockSequence,
    uint16_t transId, uint32_t abmSwitchStatus)
#else
int32_t FileManagerResetSendOutSet(FileManager *fileManager, uint16_t fileId, uint32_t blockSequence, uint16_t transId)
#endif
{
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred;
    int32_t ret;

    if (CheckSenderManager(fileManager) != NSTACKX_EOK ||
        fileManager->maxFrameLength <= offsetof(FileDataFrame, blockPayload)) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }
    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred) {
        DFILE_LOGE(TAG, "get target file list error");
        goto L_ERR_FILE_MANAGER;
    }

    if (CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "target file list is not available");
        return NSTACKX_EFAILED;
    }

    if (!IsValidOutSet(fileList, fileId, blockSequence)) {
        return NSTACKX_EFAILED;
    }

    ret = GetRetranFileLostBlocks(fileList, fileId, blockSequence);
    if (fileList->tarFlag && fileList->tarFinished != NSTACKX_TRUE) {
        return ret;
    }

#ifdef ABM_SWITCH
    if (abmSwitchStatus == ABM_SWITCH_ON && !SetRetransCounter(fileList)) {
        return ret;
    }
#endif

    if (PthreadMutexLock(&fileList->newReadOutSet.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        goto L_ERR_FILE_MANAGER;
    }
    fileList->newReadOutSet.blockSequence = blockSequence;
    fileList->newReadOutSet.fileId = fileId;

    if (PthreadMutexUnlock(&fileList->newReadOutSet.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        goto L_ERR_FILE_MANAGER;
    }
    SemPost(&fileList->semStop);
    return ret;

L_ERR_FILE_MANAGER:
    NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    if (fileList != NULL) {
        NotifyFileListMsg(fileList, FILE_MANAGER_SEND_FAIL);
    }
    return NSTACKX_EFAILED;
}

#define SLOW_ROUNDS 9
#define TOTAL_ROUNDS 10
static SendBlockFrameListPara *MpSingleModeGetFrame(FileManager *fileManager, const uint8_t socketIndex)
{
    SendBlockFrameListPara *para = NULL;
    DFileSession *session = (DFileSession*)fileManager->context;
    uint8_t workingSocketIndex = session->mpSingleMode;
    uint8_t firstIndex;
    static uint8_t round = 0;

    /* if not the working peer. dont get frame */
    if (socketIndex != workingSocketIndex) {
        return NULL;
    }
    /* working peer. 90% time get frame from the slow peer first. 10% time from fast peer first. */
    if (round % TOTAL_ROUNDS < SLOW_ROUNDS) {
        firstIndex = GetOtherSocketIndex(workingSocketIndex);
    } else {
        firstIndex = workingSocketIndex;
    }
    ++round;

    para = &fileManager->sendBlockFrameListPara[firstIndex];
    if (!ListIsEmpty(&para->sendBlockFrameList.head)) {
        return para;
    }
    para = &fileManager->sendBlockFrameListPara[GetOtherSocketIndex(firstIndex)];
    if (!ListIsEmpty(&para->sendBlockFrameList.head)) {
        return para;
    }
    return NULL;
}

static SendBlockFrameListPara *GetSendBlockFrameListPara(FileManager *fileManager, uint32_t tid, uint8_t socketIndex)
{
    SendBlockFrameListPara *para = NULL;
    DFileSession *session = (DFileSession*)fileManager->context;

    if (session->isMultiPath) {
        if (session->mpSingleMode != MP_SINGLE_MODE_OFF) {
            return MpSingleModeGetFrame(fileManager, socketIndex);
        } else {
            para = &fileManager->sendBlockFrameListPara[socketIndex];
            if (!ListIsEmpty(&para->sendBlockFrameList.head)) {
                return para;
            }
            return NULL;
        }
    }

    if (tid < fileManager->sendFrameListNum) {
        para = &fileManager->sendBlockFrameListPara[tid];
        if (!ListIsEmpty(&para->sendBlockFrameList.head)) {
            return para;
        }
    }

    for (uint32_t i = 0; i < fileManager->sendFrameListNum; i++) {
        para = &fileManager->sendBlockFrameListPara[i];
        if (!ListIsEmpty(&para->sendBlockFrameList.head)) {
            return para;
        }
    }
    return NULL;
}

static int32_t GetMultipleBlockFrame(SendBlockFrameListPara *para, BlockFrame **block, int32_t nr)
{
    BlockFrame *frame = NULL;
    List *cur = NULL;
    int32_t cnt;

    for (cnt = 0; cnt < nr; ++cnt) {
        cur = ListPopFront(&para->sendBlockFrameList.head);
        if (cur == NULL) {
            break;
        }
        para->sendBlockFrameList.size--;
        SemPost(&para->semBlockListNotFull);
        if (para->sendRetranListTail == cur) {
            para->sendRetranListTail = &para->sendBlockFrameList.head;
        }
        if (frame != NULL) {
            frame->list.next = cur;
            frame = (BlockFrame *)(void *)cur;
        } else {
            frame = (BlockFrame *)(void *)cur;
            *block = frame;
        }
    }
    return cnt;
}

static int32_t GetDataFrameFromSendList(SendBlockFrameListPara *para, BlockFrame **block, int32_t nr)
{
    int32_t ret;

    if (PthreadMutexLock(&para->sendBlockFrameList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return FILE_MANAGER_EMUTEX;
    }

    ret = GetMultipleBlockFrame(para, block, nr);

    if (PthreadMutexUnlock(&para->sendBlockFrameList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
    }
    return ret;
}

int32_t FileManagerFileRead(FileManager *fileManager, uint32_t tid, uint8_t socketIdx, BlockFrame **block, int32_t nr)
{
    int32_t ret;
    SendBlockFrameListPara *para = NULL;
    *block = NULL;

    if (CheckSenderManager(fileManager) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Invalid input");
        return NSTACKX_EINVAL;
    }

    para = GetSendBlockFrameListPara(fileManager, tid, socketIdx);
    if (para == NULL || ListIsEmpty(&para->sendBlockFrameList.head)) {
        return 0;
    }
    ret = GetDataFrameFromSendList(para, block, nr);
    if (ret < 0) {
        fileManager->errCode = ret;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        DFILE_LOGE(TAG, "GetDataFrameFromSendList failed");
        return ret;
    }
    if (*block != NULL) {
        RefreshBytesTransFerred(fileManager, *block);
    }

    return ret;
}

static int32_t GetSizeAndSpeed(DFileSession *session, uint32_t index, uint32_t *size, uint32_t *speed)
{
    uint32_t linkSpeed;
    uint32_t maxSize;
    PeerInfo *peerInfo = GetPeerInfoBySocketIndex(index, session);
    if (peerInfo == NULL) {
        DFILE_LOGI(TAG, "cannot get PeerInfo by socketIndex %u", index);
        return NSTACKX_EFAILED;
    }

    maxSize = GetMaxSendListSize(peerInfo->connType, session);
    if (GetInterfaceLinkSpeed(peerInfo->localInterfaceName, &linkSpeed) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "GetInterfaceLinkSpeed failed");
        linkSpeed = 1;
    }
    DFILE_LOGI(TAG, "socketIndex %hhu connType %d linkSpeed %u maxSize %u",
               peerInfo->socketIndex, peerInfo->connType, linkSpeed, maxSize);
    *size = maxSize;
    *speed = linkSpeed;
    return NSTACKX_EOK;
}

int32_t InitSendBlockLists(FileManager *fileManager)
{
    uint32_t i;
    SendBlockFrameListPara *para = NULL;
    uint32_t maxSize = 1;
    uint32_t linkSpeed = 1;

    for (i = 0; i < fileManager->sendFrameListNum; i++) {
        para = &fileManager->sendBlockFrameListPara[i];
        if (GetSizeAndSpeed(fileManager->context, i, &maxSize, &linkSpeed) != NSTACKX_EOK) {
            DFILE_LOGI(TAG, "GetSizeAndSpeed failed use last value %u", maxSize);
        }
        if (MutexListInit(&para->sendBlockFrameList, maxSize) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "sendBlockFrameList InitList error");
            goto L_ERR_FILE_MANAGER;
        }
        para->sendRetranListTail = &para->sendBlockFrameList.head;
    }
    return NSTACKX_EOK;

L_ERR_FILE_MANAGER:
    while (i > 0) {
        para = &fileManager->sendBlockFrameListPara[i - 1];
        MutexListDestory(&para->sendBlockFrameList);
        para->sendRetranListTail = NULL;
        i--;
    }
    return NSTACKX_EFAILED;
}

uint32_t GetMaxSendListSize(ConnectType connType, const DFileSession *session)
{
    uint32_t dataFrameSize;
    uint32_t sendListSize = 0;
    uint16_t defaultFrameSize = DFileGetFrameLen(&session->socket[0]->srcAddr);
    if (CapsTcp(session)) {
        dataFrameSize = NSTACKX_TCP_MAX_FRAME_SIZE;
    } else {
#if defined(BUILD_FOR_WINDOWS)
        dataFrameSize = defaultFrameSize * NSTACKX_SIZE_TRIPLE;
#else
        dataFrameSize = defaultFrameSize;
#endif
    }

    if (connType == CONNECT_TYPE_WLAN) {
        sendListSize = NSTACKX_WLAN_SEND_BLOCK_QUEUE_MAX_LEN;
    } else if (connType == CONNECT_TYPE_P2P) {
        sendListSize = NSTACKX_P2P_SEND_BLOCK_QUEUE_MAX_LEN;
    } else {
        DFILE_LOGE(TAG, "invalid connect type");
        return 0;
    }
    if (CapsMpLinkSeq(session)) {
        sendListSize >>= 1;
    }

    sendListSize = (sendListSize * defaultFrameSize) / dataFrameSize;

#if defined(NSTACKX_WITH_LITEOS)
    if (connType == CONNECT_TYPE_WLAN && CapsMpLinkSeq(session)) {
        sendListSize = 1;
    }
#endif
    return sendListSize;
}

uint16_t GetSendListNum(ConnectType connType, const DFileSession *session)
{
    if (session->isMultiPath) {
        return NSTACKX_WLAN_CLIENT_SEND_THREAD_NUM_MP;
    }

    if (CapsTcp(session)) {
        return 1;
    }

    if (connType == CONNECT_TYPE_WLAN) {
        return NSTACKX_WLAN_CLIENT_SEND_THREAD_NUM;
    } else if (connType == CONNECT_TYPE_P2P) {
        if (session->abmSwitchStatus == ABM_SWITCH_ON) {
            return CapsGSO(session) ? NSTACKX_P2P_CLIENT_SEND_THREAD_NUM_GSO :
                                      NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO_ABM;
        } else {
            return CapsGSO(session) ? NSTACKX_P2P_CLIENT_SEND_THREAD_NUM_GSO :
                                      NSTACKX_P2P_CLINET_SEND_THREAD_NUM_NON_GSO;
        }
    } else {
        DFILE_LOGE(TAG, "invalid connect type");
        return 0;
    }
}

void ClearSendFrameList(FileManager *fileManager)
{
    BlockFrame *blockFrame = NULL;
    uint32_t i;
    SendBlockFrameListPara *para = NULL;
    for (i = 0; i < fileManager->sendFrameListNum; i++) {
        para = &fileManager->sendBlockFrameListPara[i];
        if (PthreadMutexLock(&para->sendBlockFrameList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex lock error");
        }
        while (para->sendBlockFrameList.size > 0) {
            blockFrame = (BlockFrame *)ListPopFront(&para->sendBlockFrameList.head);
            para->sendBlockFrameList.size--;
            if (blockFrame && blockFrame->dtor) {
                blockFrame->dtor(blockFrame);
            }
        }
        para->sendRetranListTail = &para->sendBlockFrameList.head;
        if (PthreadMutexUnlock(&para->sendBlockFrameList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex unlock error");
        }
        MutexListDestory(&para->sendBlockFrameList);
    }
}

uint8_t FileManagerIsLastBlockRead(FileManager *fileManager, uint16_t transId)
{
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred;
    if (fileManager == NULL) {
        return NSTACKX_FALSE;
    }
    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_FALSE;
    }
    if (fileList == NULL) {
        return NSTACKX_FALSE;
    }
    if (fileList->newReadOutSet.fileId == 0 && fileList->sendFileProcessed == fileList->fileNum &&
        fileList->sendRetranList.size == 0 && !fileList->hasUnInsetFrame) {
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

uint8_t FmHasPendingDataMpInner(FileManager *fileManager, uint8_t socketIndex)
{
    List *list = NULL;
    FileListTask *fileList = NULL;
    uint8_t hasPendingData = NSTACKX_FALSE;

    if (fileManager == NULL || fileManager->isSender != NSTACKX_TRUE) {
        return NSTACKX_FALSE;
    }

    if (fileManager->sendBlockFrameListPara[socketIndex].sendBlockFrameList.size > 0) {
        return NSTACKX_TRUE;
    }

    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_FALSE;
    }

    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (fileList->socketIndex != socketIndex || CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
            continue;
        }

        if (fileList->newReadOutSet.fileId > 0) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }

        if (fileList->sendFileProcessed < fileList->fileNum) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }
        if (fileList->sendRetranList.size > 0) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }

        if (fileList->hasUnInsetFrame) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
    }

    return hasPendingData;
}

uint8_t FileManagerHasPendingDataMp(FileManager *fileManager, uint8_t socketIndex)
{
    DFileSession *session = (DFileSession*)fileManager->context;

    /* MP single mode */
    if (session->mpSingleMode != MP_SINGLE_MODE_OFF) {
        /* slow peer: return false */
        if (socketIndex != session->mpSingleMode) {
            return NSTACKX_FALSE;
        }

        /* fast peer: either peer has pending data should return true */
        for (uint8_t i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            if (FmHasPendingDataMpInner(fileManager, i)) {
                return NSTACKX_TRUE;
            }
        }
        return NSTACKX_FALSE;
    }

    /* MP default mode */
    return FmHasPendingDataMpInner(fileManager, socketIndex);
}

uint8_t FileManagerHasPendingDataInner(FileManager *fileManager)
{
    List *list = NULL;
    FileListTask *fileList = NULL;
    uint8_t hasPendingData = NSTACKX_FALSE;

    if (fileManager == NULL || fileManager->isSender != NSTACKX_TRUE) {
        return NSTACKX_FALSE;
    }

    if (PthreadMutexLock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_FALSE;
    }

    LIST_FOR_EACH(list, &fileManager->taskList.head) {
        fileList = (FileListTask *)list;
        if (CheckFilelistNotStop(fileList) != NSTACKX_EOK) {
            continue;
        }

        if (fileList->newReadOutSet.fileId > 0) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }

        if (fileList->sendFileProcessed < fileList->fileNum) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }
        if (fileList->sendRetranList.size > 0) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }

        if (fileList->hasUnInsetFrame) {
            hasPendingData = NSTACKX_TRUE;
            break;
        }
    }
    if (PthreadMutexUnlock(&fileManager->taskList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        return NSTACKX_FALSE;
    }
    for (uint32_t i = 0; i < fileManager->sendFrameListNum; i++) {
        if (fileManager->sendBlockFrameListPara[i].sendBlockFrameList.size > 0) {
            return NSTACKX_TRUE;
        }
    }

    return hasPendingData;
}

static uint8_t SeqHasPendingData(FileManager *fileManager, uint8_t socketIndex)
{
    DFileSession *session = fileManager->context;
    SendBlockFrameListPara *para = &fileManager->sendBlockFrameListPara[socketIndex];

    if (fileManager->isSender != NSTACKX_TRUE) {
        return NSTACKX_FALSE;
    }

    uint32_t size = NSTACKX_ATOM_FETCH(&para->sendBlockFrameList.size);

    if (session->mpSingleMode == socketIndex) {
        uint32_t otherIndex = GetOtherSocketIndex(socketIndex);
        SendBlockFrameListPara *otherPara = &fileManager->sendBlockFrameListPara[otherIndex];
        uint32_t otherSize = NSTACKX_ATOM_FETCH(&otherPara->sendBlockFrameList.size);
        return size > 0 || otherSize > 0;
    }

    return size > 0;
}

uint8_t FileManagerHasPendingData(FileManager *fileManager, uint8_t socketIndex)
{
    DFileSession *session = (DFileSession*)fileManager->context;

    if (session->isMultiPath && !CapsLinkSeq(session)) {
        return FileManagerHasPendingDataMp(fileManager, socketIndex);
    }

    if (CapsMpLinkSeq(session)) {
        return SeqHasPendingData(fileManager, socketIndex);
    }

    return FileManagerHasPendingDataInner(fileManager);
}

int32_t FileManagerGetLastSequence(FileManager *fileManager, uint16_t transId, uint16_t fileId, uint32_t *sequence)
{
    FileListTask *fileList = NULL;
    uint8_t isErrorOccurred;
    if (fileManager == NULL || transId == 0 || fileId == 0) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_EINVAL;
    }

    fileList = GetFileListById(&fileManager->taskList, transId, &isErrorOccurred);
    if (isErrorOccurred) {
        fileManager->errCode = FILE_MANAGER_EMUTEX;
        NotifyFileManagerMsg(fileManager, FILE_MANAGER_INNER_ERROR);
        DFILE_LOGE(TAG, "failed to get target fileList %hu", transId);
        return NSTACKX_EFAILED;
    }
    if (fileList == NULL || fileId > fileList->fileNum) {
        DFILE_LOGE(TAG, "failed to get target fileList %hu", transId);
        return NSTACKX_EFAILED;
    }

    if (fileList->fileInfo[fileId - 1].totalBlockNum == 0) {
        *sequence = 0;
    } else {
        *sequence = fileList->fileInfo[fileId - 1].totalBlockNum - 1;
    }
    return NSTACKX_EOK;
}