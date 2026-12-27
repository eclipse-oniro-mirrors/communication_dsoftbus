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

#include "nstackx_dfile_frame.h"
#include "nstackx_dev.h"
#include "nstackx_dfile.h"
#include "nstackx_dfile_config.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_netlink.h"
#include "nstackx_error.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXDFile"

#ifdef ABM_SWITCH
void AddAbmCapability(SettingFrame *settingFrame, uint32_t abmSwitchStatus, uint16_t localMtu)
{
    settingFrame->abmCapability = htonl(abmSwitchStatus);
    DFILE_LOGI(TAG, "ABM_SWITCH, set localAbmCapability: %u, show localMtu:%u",
        ntohl(settingFrame->abmCapability), localMtu);
}
#endif

const char *GetFrameName(DFileFrameType frameType)
{
    uint32_t i;

    static const char *frameNameList[] = {
        [NSTACKX_DFILE_FILE_HEADER_FRAME] = "FILE_HEADER_FRAME",
        [NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME] = "FILE_HEADER_CONFIRM_FRAME",
        [NSTACKX_DFILE_FILE_TRANSFER_REQ_FRAME] = "FILE_TRANSFER_REQ_FRAME",
        [NSTACKX_DFILE_FILE_DATA_FRAME] = "FILE_DATA_FRAME",
        [NSTACKX_DFILE_FILE_DATA_ACK_FRAME] = "FILE_DATA_ACK_FRAME",
        [NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME] = "FILE_TRANSFER_DONE_FRAME",
        [NSTACKX_DFILE_FILE_TRANSFER_DONE_ACK_FRAME] = "FILE_TRANSFER_DONE_ACK_FRAME",
        [NSTACKX_DFILE_SETTING_FRAME] = "SETTING_FRAME",
        [NSTACKX_DFILE_RST_FRAME] = "RST_FRAME",
        [NSTACKX_DFILE_CONGESTION_CONTROL_FRAME] = "CONGESTION_CONTROL_FRAME",
        [NSTACKX_DFILE_FLOW_CONTROL_FRAME] = "FLOW_CONTROL_FRAME",
        [NSTACKX_DFILE_PEER_DOWN_FRAME] = "PEER_DOWN_FRAME",
        [NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME] = "BACK_PRESSURE_FRAME",
        [NSTACKX_DFILE_FILEID_SUCC_FRAME] = "FILEID_SUCC_FRAME",
        [NSTACKX_DFILE_SESSION_MP_REQUEST] = "MP_REQUEST_FRAME",
        [NSTACKX_DFILE_SESSION_MP_RESPONSE] = "MP_RESPONSE_FRAME",
    };

    for (i = 0; i < sizeof(frameNameList) / sizeof(frameNameList[0]); i++) {
        if (i == frameType) {
            return frameNameList[i];
        }
    }

    return "UNKNOWN_FRAME";
}

static void DFilePrintSettingFrame(const DFileFrame *commonFrame)
{
    SettingFrame* frame = (SettingFrame*)commonFrame;
    DFILE_LOGI(TAG, "mtu:%hu connType:%hu dFileVersion:%u abmCapability:%u capability:%u dataFrameSize:%u capsCheck:%u",
        ntohs(frame->mtu), ntohs(frame->connType), ntohl(frame->dFileVersion),
        ntohl(frame->abmCapability), ntohl(frame->capability),
        ntohl(frame->dataFrameSize), ntohl(frame->capsCheck));
}

static void DFilePrintFileHeaderFrame(const DFileFrame *commonFrame)
{
    FileHeaderFrame* frame = (FileHeaderFrame*)commonFrame;
    DFILE_LOGI(TAG, "nodeNumber:%hu", ntohs(frame->nodeNumber));
}

static void DFilePrintFileHeaderConfirmFrame(const DFileFrame *commonFrame)
{
    FileHeaderConfirmFrame* frame = (FileHeaderConfirmFrame*)commonFrame;
    uint16_t length = ntohs(frame->header.length);
    DFILE_LOGI(TAG, "confirm file num:%hu", length / sizeof(uint16_t));
}

static void DFilePrintAckFrame(const DFileFrame *commonFrame)
{
    FileDataAckFrame* frame = (FileDataAckFrame*)commonFrame;
    DFILE_LOGI(TAG, "recvFrameRate:%hu curRetryCount:%u",
        ntohs(frame->feedback.recvFrameRate), ntohl(frame->feedback.curRetryCount));
}

static void DFilePrintBackPressureFrame(const DFileFrame *commonFrame)
{
    BackPressureFrame* frame = (BackPressureFrame*)commonFrame;
    DFILE_LOGI(TAG, "recvListOverIo:%hhu recvBufThreshold:%hhu stopSendPeriod:%u",
        frame->backPressure.recvListOverIo, frame->backPressure.recvBufThreshold,
        ntohl(frame->backPressure.stopSendPeriod));
}

static void DFilePrintTransferDoneFrame(const DFileFrame *commonFrame)
{
    FileTransferDoneFrame* frame = (FileTransferDoneFrame*)commonFrame;
    uint16_t length = ntohs(frame->header.length);
    DFILE_LOGI(TAG, "file num:%hu", length / sizeof(uint16_t));
}

static void DFilePrintFrameHeader(const DFileFrame *dFileFrame, uint8_t isSend)
{
    DFILE_LOGI(TAG, "Trans %hu %s Frame:%s Length:%hu",
        ntohs(dFileFrame->header.transId), isSend ? "send" : "recv",
        GetFrameName(dFileFrame->header.type), ntohs(dFileFrame->header.length));
}

static void DFilePrintFrameDetail(const DFileFrame *dFileFrame)
{
    if (dFileFrame->header.type == NSTACKX_DFILE_SETTING_FRAME) {
        DFilePrintSettingFrame(dFileFrame);
    } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_HEADER_FRAME) {
        DFilePrintFileHeaderFrame(dFileFrame);
    } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME) {
        DFilePrintFileHeaderConfirmFrame(dFileFrame);
    } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_DATA_ACK_FRAME) {
        DFilePrintAckFrame(dFileFrame);
    } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME) {
        DFilePrintBackPressureFrame(dFileFrame);
    } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME) {
        DFilePrintTransferDoneFrame(dFileFrame);
    }
}

void DFilePrintControlFrame(const DFileFrame *dFileFrame, uint8_t isSend)
{
    if (!GetDfileDumpFrameSwitch()) {
        return;
    }
    if (dFileFrame->header.type == NSTACKX_DFILE_FILE_DATA_FRAME) {
        return;
    }
    DFilePrintFrameHeader(dFileFrame, isSend);
    DFilePrintFrameDetail(dFileFrame);
}

uint64_t GetTarTotalBlockLength(FileList *fileList)
{
    char pathSeparator = PATH_SEPARATOR;
    uint64_t tarFilesTotalLen = 0;
    uint64_t blockCnt;
    uint32_t i;
    int32_t ret;
    struct stat statInfo;
    char *path = NULL;

    for (i = 0; i < fileList->num; i++) {
        tarFilesTotalLen += BLOCK_LEN;

        path = fileList->list[i].fullFileName;
        if (strlen(path) > MAX_NAME_LEN) {
            // +1 because of the string end '\0'
            tarFilesTotalLen += (uint64_t)(BLOCK_LEN +
                (((strlen(path) + 1 - (long long)(path[0] == pathSeparator) + BLOCK_LEN - 1) / BLOCK_LEN) * BLOCK_LEN));
        }

        ret = DFileStat(path, &statInfo);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get stat error: %d", ret);
            return 0;
        }

        // file body length
        blockCnt = (uint64_t)((statInfo.st_size + BLOCK_LEN - 1) / BLOCK_LEN);
        tarFilesTotalLen += (blockCnt * BLOCK_LEN);
    }

    // file tail paddings length
    tarFilesTotalLen += BLOCK_LEN;

    return tarFilesTotalLen;
}

void CalFileInfo(
    FileList *fileList, uint16_t fileId, const char **fileName, uint16_t *fileNameLen, uint64_t *filesTotalLen)
{
    if (fileId == 0) {
        if (fileList->packedUserData != NULL) {
            *fileName = (char *)fileList->packedUserData;
            *fileNameLen = fileList->packedUserDataLen;
        } else {
            *fileName = fileList->userData;
            *fileNameLen = (uint16_t)strlen(*fileName);
        }
        *filesTotalLen = 0;
        return;
    }

    *fileName = FileListGetRemotePath(fileList, fileId);
    if (*fileName == NULL) {
        *fileName = FileListGetFileName(fileList, fileId);
    }
    *fileNameLen = (uint16_t)strlen(*fileName);
    if (fileList->tarFlag == NSTACKX_FALSE) {
        *filesTotalLen = FileListGetFileSize(fileList, fileId);
    } else if (FileListGetSpecState(fileList, fileId) != DFILE_SPEC_STATE_NONE) {
        *filesTotalLen = 0;
    } else {
        *filesTotalLen = GetTarTotalBlockLength(fileList);
    }
}

static int32_t EncodeFileInfoV2(FileList *fileList, uint16_t fileId, uint8_t *buffer, size_t length,
    size_t *fileInfoSize)
{
    FileInfoUnitV2 *fileInfoUnitV2 = (FileInfoUnitV2 *)buffer;
    const char *fileName = NULL;
    uint16_t fileNameLen;
    size_t remainLength;
    uint64_t filesTotalLen;

    CalFileInfo(fileList, fileId, &fileName, &fileNameLen, &filesTotalLen);

    if (length <= offsetof(FileInfoUnitV2, fileName)) {
        /* Running out of buffer */
        return NSTACKX_EAGAIN;
    }
    remainLength = length - offsetof(FileInfoUnitV2, fileName);
    if (memcpy_s(fileInfoUnitV2->fileName, remainLength, fileName, fileNameLen) != EOK) {
        /* Running out of buffer */
        DFILE_LOGE(TAG, "memcpy_s fileName error. remain length %zu, fileNameLen %hu", remainLength, fileNameLen);
        return NSTACKX_EAGAIN;
    }
    fileInfoUnitV2->fileId = htons(fileId);
    fileInfoUnitV2->specState = (fileId == 0) ? 0 : FileListGetSpecState(fileList, fileId);
    fileInfoUnitV2->fileSize = htobe64(filesTotalLen);
    fileInfoUnitV2->fileNameLength = htons(fileNameLen);
    *fileInfoSize = offsetof(FileInfoUnitV2, fileName) + fileNameLen;
    return NSTACKX_EOK;
}

static int32_t EncodeFileInfo(FileList *fileList, uint16_t fileId, uint8_t *buffer, size_t length,
    size_t *fileInfoSize)
{
    FileInfoUnit *fileInfoUnit = (FileInfoUnit *)buffer;
    const char *fileName = NULL;
    uint16_t fileNameLen;
    size_t remainLength;
    uint64_t filesTotalLen;

    CalFileInfo(fileList, fileId, &fileName, &fileNameLen, &filesTotalLen);

    if (length <= offsetof(FileInfoUnit, fileName)) {
        /* Running out of buffer */
        DFILE_LOGE(TAG, "buffer length %zu is not enough", length);
        return NSTACKX_EAGAIN;
    }
    remainLength = length - offsetof(FileInfoUnit, fileName);
    if (memcpy_s(fileInfoUnit->fileName, remainLength, fileName, fileNameLen) != EOK) {
        /* Running out of buffer */
        DFILE_LOGE(TAG, "memcpy_s fileName error. remain length %zu, fileNameLen %hu", remainLength, fileNameLen);
        return NSTACKX_EAGAIN;
    }
    fileInfoUnit->fileId = htons(fileId);
    fileInfoUnit->fileSize = htobe64(filesTotalLen);
    fileInfoUnit->fileNameLength = htons(fileNameLen);
    *fileInfoSize = offsetof(FileInfoUnit, fileName) + fileNameLen;
    return NSTACKX_EOK;
}

static int32_t EncodeFileInfoMp(FileList *fileList, uint16_t fileId, uint8_t *buffer, size_t length,
    size_t *fileInfoSize)
{
    FileInfoUnitMp *fileInfoUnit = (FileInfoUnitMp *)buffer;
    const char *fileName = NULL;
    uint16_t fileNameLen;
    size_t remainLength;
    uint64_t filesTotalLen;

    if (fileId == 0) {
        if (fileList->packedUserData != NULL) {
            fileName = (char *)fileList->packedUserData;
            fileNameLen = fileList->packedUserDataLen;
        } else {
            fileName = fileList->userData;
            fileNameLen = (uint16_t)strlen(fileName);
        }
        filesTotalLen = 0;
    } else {
        fileName = FileListGetRemotePath(fileList, fileId);
        if (fileName == NULL) {
            fileName = FileListGetFileName(fileList, fileId);
        }
        fileNameLen = (uint16_t)strlen(fileName);
        if (fileList->tarFlag == NSTACKX_FALSE) {
            filesTotalLen = FileListGetFileSize(fileList, fileId);
        } else {
            filesTotalLen = GetTarTotalBlockLength(fileList);
        }
    }

    if (length <= offsetof(FileInfoUnitMp, fileName)) {
        /* Running out of buffer */
        DFILE_LOGE(TAG, "buffer length %u is not enough", length);
        return NSTACKX_EAGAIN;
    }
    remainLength = length - offsetof(FileInfoUnitMp, fileName);
    if (memcpy_s(fileInfoUnit->fileName, remainLength, fileName, fileNameLen) != EOK) {
        /* Running out of buffer */
        DFILE_LOGE(TAG, "memcpy_s fileName error. remain length %u, fileNameLen %u", remainLength, fileNameLen);
        return NSTACKX_EAGAIN;
    }
    fileInfoUnit->fileId = htons(fileId);
    fileInfoUnit->fileSize = htobe64(filesTotalLen);
    fileInfoUnit->fileNameLength = htons(fileNameLen);
    if (fileId > 0) {
        fileInfoUnit->startOffset = htobe64((fileList)->list[(fileId) - 1].startOffset);
    }
    *fileInfoSize = offsetof(FileInfoUnitMp, fileName) + fileNameLen;
    return NSTACKX_EOK;
}

static void EncodeVtransInfo(const FileList *fileList, FileHeaderFrameMp *headerFrame)
{
    if (fileList->vtransFlag) {
        SetDfileFrameVtransFlag(&headerFrame->header);
    }
    headerFrame->info.vtransRealTransId = htons(fileList->vtransRealTransId);
    headerFrame->info.vtransTotalNum = htons(fileList->vtransTotalNum);
    headerFrame->info.vtransRealFileId = htons(fileList->vtransRealFileId);
    headerFrame->info.vtransTotalFileNum = htons(fileList->vtransTotalFileNum);
    headerFrame->info.vtransTotalFileSize = htobe64(fileList->vtransTotalFileSize);
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileHeaderFrameSp(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length,
    size_t *frameLength)
{
    FileHeaderFrame *headerFrame = (FileHeaderFrame *)buffer;
    size_t offset = 0;
    size_t fileInfoSize = 0;
    size_t bufferLength = length;
    int32_t nextFileId;
    int32_t lastAddedFileId = *fileId;
    uint32_t fileNum;

    /* Remaining buffer length for fileInfoUnit */
    bufferLength -= (sizeof(uint16_t) + DFILE_FRAME_HEADER_LEN);

    if (fileList->tarFlag == NSTACKX_TRUE) {
        fileNum = 1;
    } else {
        fileNum = FileListGetNum(fileList);
    }

    do {
        if (lastAddedFileId == (int32_t)fileNum || bufferLength <= offset) {
            break;
        }

        nextFileId = lastAddedFileId + 1;
        if (FileListGetFileNameAcked(fileList, (uint16_t)nextFileId) ||
            (nextFileId == 0 && fileList->userData == NULL && fileList->packedUserData == NULL)) {
            DFILE_LOGI(TAG, "SKIP FILE ID %d", nextFileId);
            lastAddedFileId = nextFileId;
            continue;
        }

        if (EncodeFileInfo(fileList, (uint16_t)nextFileId, &headerFrame->fileInfoUnit[offset],
            bufferLength - offset, &fileInfoSize) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "EncodeFileInfo fileId %d failed", nextFileId);
            break;
        }

        offset += fileInfoSize;
        lastAddedFileId = nextFileId;
    } while (NSTACKX_TRUE);

    headerFrame->header.type = NSTACKX_DFILE_FILE_HEADER_FRAME;

    if (fileList->userData != NULL) {
        SetDfileFrameUserDataFlag(&headerFrame->header);
    }

    if (fileList->pathType > 0) {
        SetDfileFramePathTypeFlag(&headerFrame->header);
    }
    /* set no sync flag */
    if (fileList->noSyncFlag) {
        SetDfileFrameNoSyncFlag(&headerFrame->header);
    }
    /* Add "node number" */
    offset += sizeof(uint16_t);
    headerFrame->header.length = htons((uint16_t)offset);
    headerFrame->nodeNumber = htons((uint16_t)fileNum);
    /* Update internal buffer length */
    *frameLength = DFILE_FRAME_HEADER_LEN + offset;
    *fileId = lastAddedFileId;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileHeaderFrameMp(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length,
    size_t *frameLength)
{
    FileHeaderFrameMp *headerFrame = (FileHeaderFrameMp *)buffer;
    size_t offset = 0;
    size_t fileInfoSize = 0;
    size_t bufferLength = length;
    int32_t nextFileId;
    int32_t lastAddedFileId = *fileId;
    uint32_t fileNum;

    /* Remaining buffer length for fileInfoUnit */
    bufferLength -= (sizeof(FileHeaderInfoMp) + DFILE_FRAME_HEADER_LEN);

    if (fileList->tarFlag == NSTACKX_TRUE) {
        fileNum = 1;
    } else {
        fileNum = FileListGetNum(fileList);
    }

    do {
        if (lastAddedFileId == (int32_t)fileNum || bufferLength <= offset) {
            break;
        }

        nextFileId = lastAddedFileId + 1;
        if (FileListGetFileNameAcked(fileList, (uint16_t)nextFileId) ||
            (nextFileId == 0 && fileList->userData == NULL && fileList->packedUserData == NULL)) {
            DFILE_LOGI(TAG, "SKIP FILE ID %d", nextFileId);
            lastAddedFileId = nextFileId;
            continue;
        }

        if (EncodeFileInfoMp(fileList, (uint16_t)nextFileId, &headerFrame->fileInfoUnit[offset],
            bufferLength - offset, &fileInfoSize) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "EncodeFileInfo fileId %d failed", nextFileId);
            break;
        }

        offset += fileInfoSize;
        lastAddedFileId = nextFileId;
    } while (NSTACKX_TRUE);

    headerFrame->header.type = NSTACKX_DFILE_FILE_HEADER_FRAME;
    if (fileList->userData != NULL) {
        SetDfileFrameUserDataFlag(&headerFrame->header);
    }

    if (fileList->pathType > 0) {
        SetDfileFramePathTypeFlag(&headerFrame->header);
    }
    /* set no sync flag */
    if (fileList->noSyncFlag) {
        SetDfileFrameNoSyncFlag(&headerFrame->header);
    }
    EncodeVtransInfo(fileList, headerFrame);

    /* Add "node number" */
    headerFrame->info.nodeNumber = htons((uint16_t)fileNum);

    offset += sizeof(FileHeaderInfoMp);
    headerFrame->header.length = htons((uint16_t)offset);
    /* Update internal buffer length */
    *frameLength = DFILE_FRAME_HEADER_LEN + offset;
    *fileId = lastAddedFileId;
}

void EncodeFileHeaderFrame(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length,
    size_t *frameLength)
{
    if (fileList->vtransFlag) {
        EncodeFileHeaderFrameMp(fileList, fileId, buffer, length, frameLength);
        return;
    }
    EncodeFileHeaderFrameSp(fileList, fileId, buffer, length, frameLength);
}

void EncodeFileHeaderFrameV2(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length,
    size_t *frameLength)
{
    FileHeaderFrameV2 *headerFrame = (FileHeaderFrameV2 *)buffer;
    size_t offset = 0;
    size_t fileInfoSize = 0;
    size_t bufferLength = length;
    int32_t nextFileId;
    int32_t lastAddedFileId = *fileId;
    uint32_t fileNum;

    /* Remaining buffer length for fileInfoUnit */
    bufferLength -= (sizeof(uint16_t) + DFILE_FRAME_HEADER_LEN);

    if (fileList->tarFlag == NSTACKX_TRUE) {
        fileNum = 1;
    } else {
        fileNum = FileListGetNum(fileList);
    }

    do {
        if (lastAddedFileId == (int32_t)fileNum || bufferLength <= offset) {
            break;
        }

        nextFileId = lastAddedFileId + 1;
        if (FileListGetFileNameAcked(fileList, (uint16_t)nextFileId) ||
            (nextFileId == 0 && fileList->userData == NULL && fileList->packedUserData == NULL)) {
            DFILE_LOGI(TAG, "SKIP FILE ID %d", nextFileId);
            lastAddedFileId = nextFileId;
            continue;
        }

        if (EncodeFileInfoV2(fileList, (uint16_t)nextFileId, &headerFrame->fileInfoUnit[offset],
            bufferLength - offset, &fileInfoSize) != NSTACKX_EOK) {
            break;
        }

        offset += fileInfoSize;
        lastAddedFileId = nextFileId;
    } while (NSTACKX_TRUE);

    headerFrame->header.type = NSTACKX_DFILE_FILE_HEADER_FRAME_V2;
    if (fileList->userData != NULL) {
        SetDfileFrameUserDataFlag(&headerFrame->header);
    }

    if (fileList->pathType > 0) {
        SetDfileFramePathTypeFlag(&headerFrame->header);
    }
    /* set no sync flag */
    if (fileList->noSyncFlag) {
        SetDfileFrameNoSyncFlag(&headerFrame->header);
    }
    /* Add "node number" */
    offset += sizeof(uint16_t);
    headerFrame->header.length = htons((uint16_t)offset);
    headerFrame->nodeNumber = htons((uint16_t)fileNum);
    /* Update internal buffer length */
    *frameLength = DFILE_FRAME_HEADER_LEN + offset;
    *fileId = lastAddedFileId;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileHeaderConfirmFrame(FileList *fileList, uint16_t *fileId, uint8_t *buffer, size_t length,
    size_t *frameLength)
{
    FileHeaderConfirmFrame *confirmFrame = (FileHeaderConfirmFrame *)buffer;
    size_t bufferLength = length;
    uint16_t payloadLength;
    uint16_t nextFileId;
    uint16_t lastAckedFileId = *fileId;
    uint16_t i = 0;

    /* Remaining buffer length for payload */
    bufferLength -= DFILE_FRAME_HEADER_LEN;

    if ((fileList->userDataFlag & NSTACKX_DFILE_HEADER_FRAME_USER_DATA_FLAG) &&
        (fileList->userDataFlag & NSTACKX_FLAGS_FILE_NAME_RECEIVED)) {
        confirmFrame->fileId[i] = 0;
        i++;
    }

    do {
        if (lastAckedFileId == FileListGetNum(fileList)) {
            break;
        }

        nextFileId = lastAckedFileId + 1;
        if (!FileListGetFileNameReceived(fileList, nextFileId)) {
            lastAckedFileId = nextFileId;
            DFILE_LOGE(TAG, "fileId %u is not acked yet", nextFileId);
            continue;
        }
        if (i >= (bufferLength >> 1)) {
            break;
        }
        confirmFrame->fileId[i++] = htons(nextFileId);
        lastAckedFileId = nextFileId;
    } while (NSTACKX_TRUE);

    payloadLength = (uint16_t)(i * sizeof(uint16_t)); /* length should be within MTU to avoid overflow */
    confirmFrame->header.type = NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME;
    /* Don't have to set flag for ACK frame */
    confirmFrame->header.flag = 0;
    confirmFrame->header.length = htons(payloadLength);

    /* Update internal buffer length */
    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    *fileId = lastAckedFileId;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileDataAckFrame(uint8_t *buffer, size_t length, uint8_t flag, uint32_t remoteDFileVersion)
{
    if (remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION) {
        FileDataAckFrame *dataAckFrame = (FileDataAckFrame *)buffer;

        dataAckFrame->header.type = NSTACKX_DFILE_FILE_DATA_ACK_FRAME;
        dataAckFrame->header.flag |= flag;
        dataAckFrame->header.length = htons((uint16_t)length);
    } else {
        FileDataAckFrameV2 *dataAckFrame = (FileDataAckFrameV2 *)buffer;
        dataAckFrame->header.type = NSTACKX_DFILE_FILE_DATA_ACK_FRAME;
        dataAckFrame->header.flag |= flag;
        dataAckFrame->header.length = htons((uint16_t)length);
    }
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileTransferDoneFrame(uint8_t *buffer, size_t length, uint16_t fileIdList[], uint32_t fileIdNum,
                                 size_t *frameLength)
{
    uint32_t i;
    uint32_t maxIdNum;
    uint16_t payloadLength;
    FileTransferDoneFrame *transferDoneFrame = (FileTransferDoneFrame *)buffer;

    maxIdNum = (uint32_t)((length - DFILE_FRAME_HEADER_LEN) / sizeof(uint16_t));
    if (maxIdNum > fileIdNum) {
        maxIdNum = fileIdNum;
    }

    for (i = 0; i < maxIdNum; i++) {
        transferDoneFrame->fileId[i] = htons(fileIdList[i]);
    }

    transferDoneFrame->header.type = NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME;

    payloadLength = (uint16_t)(maxIdNum * sizeof(uint16_t));
    transferDoneFrame->header.length = htons(payloadLength);

    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeSettingFrame(uint8_t *buffer, size_t length, size_t *frameLength, const SettingFrame *settingFramePara)
{
    SettingFrame *settingFrame = (SettingFrame *)buffer;

    *frameLength = sizeof(SettingFrame);
    if (*frameLength > length) {
        return;
    }
    settingFrame->header.type = NSTACKX_DFILE_SETTING_FRAME;
    settingFrame->header.flag = 0;
    settingFrame->header.sessionId = 0;
    settingFrame->header.transId = 0;
    settingFrame->mtu = htons(settingFramePara->mtu);
    settingFrame->connType = htons(settingFramePara->connType);
    settingFrame->dFileVersion = htonl(NSTACKX_DFILE_VERSION);
    settingFrame->header.length = htons((uint16_t)(*frameLength - DFILE_FRAME_HEADER_LEN));
    settingFrame->capability = htonl(settingFramePara->capability);
    settingFrame->dataFrameSize = htonl(settingFramePara->dataFrameSize);
    settingFrame->capsCheck = htonl(settingFramePara->capsCheck);
#ifdef DFILE_ADAPT_MTP
    settingFrame->isSupportMtp = settingFramePara->isSupportMtp;
    settingFrame->mtpPort = settingFramePara->mtpPort;
    settingFrame->mtpCapability = htonl(settingFramePara->mtpCapability);
    settingFrame->dpaPort = htons(settingFramePara->dpaPort);
    settingFrame->hasDpa = settingFramePara->hasDpa;
#endif
    settingFrame->headerEnc = settingFramePara->headerEnc;
    settingFrame->cipherCapability = htonl(settingFramePara->cipherCapability);

    /* DFX */
    char *productVersion = GetLocalDeviceVersion();
    (void)strncpy_s(settingFrame->productVersion, VERSION_STR_LEN, productVersion,
        strnlen(productVersion, VERSION_STR_LEN));
    settingFrame->isSupport160M = GetLocalSupport160MStatus();
    LOGD(TAG, "DFX, EncodeSettingFrame, isSupport160M:%d", settingFrame->isSupport160M);
}

void EncodeMpSettingFrame(uint8_t *buffer, size_t length, size_t *frameLength, const SettingFrame *settingFramePara,
    uint8_t type)
{
    *frameLength = sizeof(SettingFrame);
    if (*frameLength > length) {
        LOGE(TAG, "frameLength > length");
        return;
    }
    SettingFrame *settingFrame = (SettingFrame *)buffer;
    settingFrame->header.type = type;
    settingFrame->header.flag = 0;
    settingFrame->header.sessionId = 0;
    settingFrame->header.transId = 0;
    settingFrame->mtu = htons(settingFramePara->mtu);
    settingFrame->connType = htons(settingFramePara->connType);
    settingFrame->dFileVersion = htonl(NSTACKX_DFILE_VERSION);
    settingFrame->header.length = htons((uint16_t)(*frameLength - DFILE_FRAME_HEADER_LEN));
    settingFrame->capability = htonl(settingFramePara->capability);
    settingFrame->dataFrameSize = htonl(settingFramePara->dataFrameSize);
    settingFrame->capsCheck = htonl(settingFramePara->capsCheck);
#ifdef DFILE_ADAPT_MTP
    settingFrame->isSupportMtp = settingFramePara->isSupportMtp;
    settingFrame->mtpPort = settingFramePara->mtpPort;
    settingFrame->mtpCapability = htonl(settingFramePara->mtpCapability);
    settingFrame->dpaPort = htons(settingFramePara->dpaPort);
#endif
    settingFrame->headerEnc = settingFramePara->headerEnc;
    settingFrame->cipherCapability = htonl(settingFramePara->cipherCapability);

    /* DFX */
    char *productVersion = GetLocalDeviceVersion();
    (void)strncpy_s(settingFrame->productVersion, VERSION_STR_LEN, productVersion,
        strnlen(productVersion, VERSION_STR_LEN));
    settingFrame->isSupport160M = GetLocalSupport160MStatus();
    LOGI(TAG, "DFX, mtpport: %u, type: %u", settingFrame->mtpPort, type);
}

void EncodeRstFrame(uint8_t *buffer, size_t length, size_t *frameLength, RstFramePara *rstFramePara)
{
    *frameLength = sizeof(RstFrame);
    if (*frameLength > length) {
        LOGE(TAG, "frameLength > length");
        return;
    }
    RstFrame *rstFrame = (RstFrame *)buffer;
    rstFrame->header.type = NSTACKX_DFILE_RST_FRAME;
    rstFrame->header.flag = 0;
    rstFrame->header.sessionId = 0;
    rstFrame->header.transId = htons(rstFramePara->transId);
    rstFrame->header.length = htons(*frameLength - DFILE_FRAME_HEADER_LEN);
    // following para wiil be set to notify peer the reset info
    rstFrame->totalSend = htobe64(rstFramePara->totalSend);
    rstFrame->errorType = htonl((uint32_t)rstFramePara->errorType);
    rstFrame->fileId = htons(rstFramePara->fileId);
    rstFrame->type = rstFramePara->type;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodePeerDownFrame(uint8_t *buffer, size_t length, size_t *frameLength, uint8_t socketIndex)
{
    PeerDownFrame *frame = (PeerDownFrame *)buffer;
    uint16_t payloadLength = sizeof(uint8_t);

    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    if (*frameLength > length) {
        return;
    }
    frame->header.type = NSTACKX_DFILE_PEER_DOWN_FRAME;
    frame->header.flag = 0;
    frame->header.sessionId = 0;
    frame->socketIndex = socketIndex;
    frame->header.length = htons(payloadLength);
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeCongestionControlFrame(uint8_t *buffer, size_t length, size_t *frameLength,
    const WifiStationInfo *wifiStationInfo, MemoryInfo *localMemoryInfo)
{
    CongestionControlFrame *congestionControlFrame = (CongestionControlFrame *)buffer;
    uint16_t payloadLength;

    payloadLength = sizeof(WifiStationInfo) + sizeof(RamInfo);
    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    if (*frameLength > length) {
        return;
    }
    congestionControlFrame->header.type = NSTACKX_DFILE_CONGESTION_CONTROL_FRAME;
    congestionControlFrame->header.flag = 0;
    congestionControlFrame->header.sessionId = 0;
    congestionControlFrame->header.transId = 0;
    congestionControlFrame->wifiStationInfo.txRate = htonl(wifiStationInfo->txRate);
    congestionControlFrame->wifiStationInfo.rxRate = htonl(wifiStationInfo->rxRate);

    /* DFX */
    congestionControlFrame->wifiStationInfo.signal = (int32_t)htonl((uint32_t)wifiStationInfo->signal);
    congestionControlFrame->ramInfo.availableRam = htonl(localMemoryInfo->availableRam);
    congestionControlFrame->ramInfo.totalRam = htonl(localMemoryInfo->totalRam);
    congestionControlFrame->header.length = htons(payloadLength);
}

static uint16_t GetValueLen(const DFileOpt *opt)
{
    if (opt->optType == OPT_TYPE_CLEAR_POLICY) {
        return sizeof(uint8_t);
    }
    return opt->valLen;
}

void EncodeSessionOptFrame(uint8_t *buffer, size_t length, size_t *frameLength, const DFileOpt *opt)
{
    SessionOptFrame *frame = (SessionOptFrame *)buffer;
    uint16_t payloadLength;
    uint16_t valLen = GetValueLen(opt);
    payloadLength = sizeof(uint16_t) + valLen;
    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    if (*frameLength > length) {
        return;
    }
    frame->header.type = NSTACKX_DFILE_SESSION_OPT_FRAME;
    frame->header.flag = 0;
    frame->header.sessionId = 0;
    frame->header.transId = 0;
    frame->type = htons(opt->optType);
    if (opt->optType == OPT_TYPE_CLEAR_POLICY) {
        frame->data[0] = (uint8_t)opt->value;
    }
    frame->header.length = htons(payloadLength);
}

void EncodeBackPressFrame(uint8_t *buffer, size_t length, size_t *frameLength, uint8_t recvListOverIo)
{
    BackPressureFrame *backPressFrame = (BackPressureFrame *)buffer;
    uint16_t payloadLength;

    payloadLength = sizeof(DataBackPressure);
    *frameLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    if (*frameLength > length) {
        return;
    }

    backPressFrame->header.type = NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME;
    backPressFrame->header.flag = 0;
    backPressFrame->header.sessionId = 0;
    backPressFrame->header.transId = 0;
    backPressFrame->header.length = htons(payloadLength);
    backPressFrame->backPressure.recvListOverIo = recvListOverIo;
    backPressFrame->backPressure.recvBufThreshold = 0;
    backPressFrame->backPressure.stopSendPeriod = htonl(0);
}

void EncodeFileIdSuccFrame(uint8_t *buffer, size_t *bufferLength, uint16_t fileId)
{
    FileIdSuccFrame *frame = (FileIdSuccFrame *)buffer;
    uint16_t payloadLength;
    uint16_t *fileIdPtr;

    payloadLength = ntohs(frame->header.length);
    fileIdPtr = (uint16_t *)(buffer + DFILE_FRAME_HEADER_LEN + payloadLength);
    *fileIdPtr = htons(fileId);
    payloadLength += sizeof(fileId);
    frame->header.length = htons(payloadLength);
    *bufferLength = DFILE_FRAME_HEADER_LEN + payloadLength;
    frame->header.type = NSTACKX_DFILE_FILEID_SUCC_FRAME;
}

/* Caller should make sure that "length" can cover the minimum header length */
void EncodeFileTransferDoneAckFrame(uint8_t *buffer, size_t length, uint16_t transId, size_t *frameLength)
{
    FileTransferDoneAckFrame *transferDoneAckFrame = (FileTransferDoneAckFrame *)buffer;

    *frameLength = DFILE_FRAME_HEADER_LEN;
    if (*frameLength > length) {
        return;
    }
    transferDoneAckFrame->header.type = NSTACKX_DFILE_FILE_TRANSFER_DONE_ACK_FRAME;
    transferDoneAckFrame->header.transId = htons(transId);
}

int32_t DecodeDFileFrame(const uint8_t *buffer, size_t bufferLength, DFileFrame **frame)
{
    DFileFrame *dFileFrame = (DFileFrame *)buffer;
    uint16_t payloadLength;

    if (bufferLength < DFILE_FRAME_HEADER_LEN) {
        DFILE_LOGE(TAG, "bufferLength %zu too small", bufferLength);
        return NSTACKX_EFAILED;
    }

    payloadLength = ntohs(dFileFrame->header.length);
    if (bufferLength - DFILE_FRAME_HEADER_LEN != payloadLength) {
        return NSTACKX_EFAILED;
    }

    *frame = dFileFrame;
    return NSTACKX_EOK;
}

static inline void SetDfileHeaderFrameUserDataFlag(FileList *fileList)
{
    fileList->userDataFlag = fileList->userDataFlag | NSTACKX_DFILE_HEADER_FRAME_USER_DATA_FLAG;
}

static inline uint8_t CheckDfileHeaderFrameUserDataFlag(uint8_t flag)
{
    return flag & NSTACKX_DFILE_HEADER_FRAME_USER_DATA_FLAG;
}

static uint8_t CheckDfileFileSpecState(uint64_t fileSize, uint8_t specState){
    return (fileSize == 0) && (specState != DFILE_SPEC_STATE_OPEN_FAIL);
}

static inline uint8_t CheckDfileHeaderFramePathTypeFlag(uint8_t flag)
{
    return flag & NSTACKX_DFILE_HEADER_FRAME_PATH_TYPE_FLAG;
}

static inline uint8_t CheckDfileHeaderFrameNoSyncFlag(uint8_t flag)
{
    return flag & NSTACKX_DFILE_HEADER_FRAME_NO_SYNC_FLAG;
}

static inline uint8_t CheckDfileHeaderFrameVtransFlag(uint8_t flag)
{
    return flag & NSTACKX_DFILE_HEADER_FRAME_VTRANS_FLAG;
}

static int32_t DecodeVtrans(FileList *fileList, FileHeaderFrameMp *headerFrame)
{
    if (CheckDfileHeaderFrameVtransFlag(headerFrame->header.flag) != 0) {
        fileList->vtransFlag = NSTACKX_TRUE;
        fileList->vtransRealTransId = ntohs(headerFrame->info.vtransRealTransId);
        fileList->vtransTotalNum = ntohs(headerFrame->info.vtransTotalNum);
        fileList->vtransRealFileId = ntohs(headerFrame->info.vtransRealFileId);
        fileList->vtransTotalFileNum = ntohs(headerFrame->info.vtransTotalFileNum);
        fileList->vtransTotalFileSize = be64toh(headerFrame->info.vtransTotalFileSize);
        if (fileList->vtransTotalFileNum == 0 || fileList->vtransTotalFileNum > NSTACKX_DFILE_MAX_FILE_NUM ||
            fileList->vtransRealFileId >= fileList->vtransTotalFileNum) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t DecodeFileHeaderFrameSp(DFileTrans *trans, FileList *fileList, FileHeaderFrame *headerFrame)
{
    FileInfoUnit *fileInfoUnit = NULL;
    size_t offset = 0;
    if (ntohs(headerFrame->header.length) <= sizeof(uint16_t)) {
        return NSTACKX_EFAILED;
    }
    uint8_t *buffer = (uint8_t *)headerFrame->fileInfoUnit;
    uint16_t length = ntohs(headerFrame->header.length) - sizeof(uint16_t);
    uint16_t nodeNumber = ntohs(headerFrame->nodeNumber);
    int32_t ret;
    if (FileListSetNum(fileList, nodeNumber) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag) != 0 ||
        (CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag) != 0)) {
        SetDfileHeaderFrameUserDataFlag(fileList);
    }
    if (CheckDfileHeaderFrameNoSyncFlag(headerFrame->header.flag) != 0) {
        fileList->noSyncFlag = NSTACKX_TRUE;
    }
    uint16_t fileId = 0;
    while (offset < length) {
        fileInfoUnit = (FileInfoUnit *)&buffer[offset];
        if (length - offset <= offsetof(FileInfoUnit, fileName)) {
            DFILE_LOGE(TAG, "length %u is too small", length);
            return NSTACKX_EFAILED;
        }
        size_t fileNameLength = ntohs(fileInfoUnit->fileNameLength);
        fileId = ntohs(fileInfoUnit->fileId);
        if ((fileId == 0) && !(CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag)) &&
            !(CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag))) {
            /* Invalid file id, discard the whole frame. */
            return NSTACKX_EFAILED;
        }
        if (fileId <= fileList->lastMaxFileId) {
            DFILE_LOGE(TAG, "fileId %u <= fileList->lastMaxFileId: %u", fileId, fileList->lastMaxFileId);
            break;
        }
        /*
         * fileNameLength validation:
         * 1) Minimum value:
         *    For normal file name (file id != 0), it should be > 0;
         *    For user data (file id = 0), 0 is allowed.
         * 2) Maximum value: should be <= remaining buffer - offsetof(FileInfoUnit, fileName)
         */
        if ((fileId != 0 && fileNameLength == 0) ||
            (fileNameLength > (length - offset - offsetof(FileInfoUnit, fileName)))) {
            return NSTACKX_EFAILED;
        }
        if (fileId == 0) {
            ret = FileListAddUserData(fileList, fileInfoUnit->fileName, fileNameLength, headerFrame->header.flag);
        } else {
            uint64_t fileSize = be64toh(fileInfoUnit->fileSize);
            if (fileSize == 0) {
                trans->emptyFileNum++;
            }
            ret = FileListAddFile(fileList, fileId, fileInfoUnit->fileName, fileNameLength, fileSize);
        }
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        offset += (offsetof(FileInfoUnit, fileName) + fileNameLength);
    }
    if (fileId > fileList->lastMaxFileId) {
        fileList->lastMaxFileId = fileId;
    }
    return NSTACKX_EOK;
}

static void FileListGetFlag(FileList *fileList, const FileHeaderFrameMp *headerFrame)
{
    if (CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag) != 0 ||
        (CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag) != 0)) {
        SetDfileHeaderFrameUserDataFlag(fileList);
    }
    if (CheckDfileHeaderFrameNoSyncFlag(headerFrame->header.flag) != 0) {
        fileList->noSyncFlag = NSTACKX_TRUE;
    }
}

int32_t DecodeFileHeaderFrameMp(FileList *fileList, FileHeaderFrameMp *headerFrame)
{
    FileInfoUnitMp *fileInfoUnit = NULL;
    size_t offset = 0;
    if (ntohs(headerFrame->header.length) <= sizeof(FileHeaderInfoMp)) {
        return NSTACKX_EFAILED;
    }
    uint8_t *buffer = (uint8_t *)headerFrame->fileInfoUnit;
    uint16_t length = ntohs(headerFrame->header.length) - sizeof(FileHeaderInfoMp);
    uint16_t nodeNumber = ntohs(headerFrame->info.nodeNumber);
    int32_t ret;
    if (FileListSetNum(fileList, nodeNumber) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    FileListGetFlag(fileList, headerFrame);
    if (DecodeVtrans(fileList, headerFrame) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    while (offset < length) {
        fileInfoUnit = (FileInfoUnitMp *)&buffer[offset];
        if (length - offset <= offsetof(FileInfoUnitMp, fileName)) {
            return NSTACKX_EFAILED;
        }
        size_t fileNameLength = ntohs(fileInfoUnit->fileNameLength);
        uint16_t fileId = ntohs(fileInfoUnit->fileId);
        if ((fileId == 0) && !(CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag)) &&
            !(CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag))) {
            /* Invalid file id, discard the whole frame. */
            return NSTACKX_EFAILED;
        }
        /*
         * fileNameLength validation:
         * 1) Minimum value:
         *    For normal file name (file id != 0), it should be > 0;
         *    For user data (file id = 0), 0 is allowed.
         * 2) Maximum value: should be <= remaining buffer - offsetof(FileInfoUnit, fileName)
         */
        if ((fileId != 0 && fileNameLength == 0) ||
            (fileNameLength > (length - offset - offsetof(FileInfoUnitMp, fileName)))) {
            return NSTACKX_EFAILED;
        }
        if (fileId == 0) {
            ret = FileListAddUserData(fileList, fileInfoUnit->fileName, fileNameLength, headerFrame->header.flag);
        } else {
            uint64_t fileSize = be64toh(fileInfoUnit->fileSize);
            ret = FileListAddFile(fileList, fileId, fileInfoUnit->fileName, fileNameLength, fileSize);
            if (ret == NSTACKX_EOK) {
                fileList->list[fileId - 1].startOffset = be64toh(fileInfoUnit->startOffset);
            }
        }
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        offset += (offsetof(FileInfoUnitMp, fileName) + fileNameLength);
    }

    return NSTACKX_EOK;
}

int32_t DecodeFileHeaderFrameV2(DFileTrans *trans, FileList *fileList, FileHeaderFrame *headerFrame)
{
    FileInfoUnitV2 *fileInfoUnit = NULL;
    size_t offset = 0;
    if (ntohs(headerFrame->header.length) <= sizeof(uint16_t)) {
        return NSTACKX_EFAILED;
    }
    uint8_t *buffer = (uint8_t *)headerFrame->fileInfoUnit;
    uint16_t length = ntohs(headerFrame->header.length) - sizeof(uint16_t);
    uint16_t nodeNumber = ntohs(headerFrame->nodeNumber);
    int32_t ret;
    if (FileListSetNum(fileList, nodeNumber) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag) != 0 ||
        (CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag) != 0)) {
        SetDfileHeaderFrameUserDataFlag(fileList);
    }
    if (CheckDfileHeaderFrameNoSyncFlag(headerFrame->header.flag) != 0) {
        fileList->noSyncFlag = NSTACKX_TRUE;
    }
    uint16_t fileId = 0;
    while (offset < length) {
        fileInfoUnit = (FileInfoUnitV2 *)&buffer[offset];
        if (length - offset <= offsetof(FileInfoUnitV2, fileName)) {
            DFILE_LOGE(TAG, "length %u is too small", length);
            return NSTACKX_EFAILED;
        }
        size_t fileNameLength = ntohs(fileInfoUnit->fileNameLength);
        fileId = ntohs(fileInfoUnit->fileId);
        if ((fileId == 0) && !(CheckDfileHeaderFrameUserDataFlag(headerFrame->header.flag)) &&
            !(CheckDfileHeaderFramePathTypeFlag(headerFrame->header.flag))) {
            /* Invalid file id, discard the whole frame. */
            return NSTACKX_EFAILED;
        }
        if (fileId <= fileList->lastMaxFileId) {
            DFILE_LOGE(TAG, "fileId %u <= fileList->lastMaxFileId: %u", fileId, fileList->lastMaxFileId);
            break;
        }
        /*
         * fileNameLength validation:
         * 1) Minimum value:
         *    For normal file name (file id != 0), it should be > 0;
         *    For user data (file id = 0), 0 is allowed.
         * 2) Maximum value: should be <= remaining buffer - offsetof(FileInfoUnitV2, fileName)
         */
        if ((fileId != 0 && fileNameLength == 0) ||
            (fileNameLength > (length - offset - offsetof(FileInfoUnitV2, fileName)))) {
            return NSTACKX_EFAILED;
        }
        if (fileId == 0) {
            ret = FileListAddUserData(fileList, fileInfoUnit->fileName, fileNameLength, headerFrame->header.flag);
        } else {
            uint64_t fileSize = be64toh(fileInfoUnit->fileSize);
            uint8_t specState = fileInfoUnit->specState;
            trans->emptyFileNum += CheckDfileFileSpecState(fileSize, specState);
            if (!trans->session->isMultiPathMtp) {
                DFILE_LOGI(TAG, "emptynum %u size %u, specstate %u", trans->emptyFileNum, fileSize, specState);
            }
            ret = FileListAddFileV2(fileList, fileId, fileInfoUnit->fileName, fileNameLength, fileSize, specState);
        }
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        offset += (offsetof(FileInfoUnitV2, fileName) + fileNameLength);
    }
    if (fileId > fileList->lastMaxFileId) {
        fileList->lastMaxFileId = fileId;
    }
    return NSTACKX_EOK;
}

int32_t DecodeFileHeaderFrame(DFileTrans *trans, FileList *fileList, FileHeaderFrame *headerFrame)
{
    if (headerFrame->header.type == NSTACKX_DFILE_FILE_HEADER_FRAME_V2) {
        if (CheckDfileHeaderFrameVtransFlag(headerFrame->header.flag) != 0) {
            DFILE_LOGE(TAG, "DFile header frame v2 not support mp");
            return NSTACKX_EFAILED;
        }
        return DecodeFileHeaderFrameV2(trans, fileList, (FileHeaderFrameV2 *)headerFrame);
    }

    if (CheckDfileHeaderFrameVtransFlag(headerFrame->header.flag) == 0) {
        return DecodeFileHeaderFrameSp(trans, fileList, headerFrame);
    }
    return DecodeFileHeaderFrameMp(fileList, (FileHeaderFrameMp *)headerFrame);
}

int32_t DecodeFileHeaderConfirmFrame(FileList *fileList, FileHeaderConfirmFrame *confirmFrame)
{
    uint16_t fileId;
    uint16_t i;
    size_t length = ntohs(confirmFrame->header.length);
    DFILE_LOGI(TAG, "header confirm frame length %u", length);
    /* Make sure payload buffer should contain valid number of file ID. */
    if (length == 0 || length % sizeof(uint16_t) != 0) {
        return NSTACKX_EFAILED;
    }
    uint16_t *fileIdList = confirmFrame->fileId;
    uint16_t fileIdCount = (uint16_t)(length >> 1);

    for (i = 0; i < fileIdCount; i++) {
        fileId = ntohs(fileIdList[i]);
        if (fileId > FileListGetNum(fileList)) {
            DFILE_LOGE(TAG, "Invalid file ID %u", fileId);
            continue;
        }
        FileListSetFileNameAcked(fileList, fileId);
    }

    return NSTACKX_EOK;
}

int16_t GetFileIdFromFileDataFrame(const FileList *fileList, const FileDataFrame *dataFrame)
{
    uint16_t fileId;

    fileId = ntohs(dataFrame->fileId);
    if (fileId == NSTACKX_RESERVED_FILE_ID || fileId > FileListGetNum(fileList)) {
        return 0;
    }

    return (int16_t)fileId;
}

#ifdef ABM_SWITCH
static void DecodeBufferLevel(DataRetryFeedbackV2 *dDataRetryFeedback, const FileDataAckFrameV2 *dataAckFrame)
{
    dDataRetryFeedback->rmemBufferLevel = (uint32_t)(ntohs((uint16_t)dataAckFrame->feedback.rmemBufferLevel));
    dDataRetryFeedback->writeBufferLevel = ntohs(dataAckFrame->feedback.writeBufferLevel);
    SetServerFeedbackBufferRmem((int)dDataRetryFeedback->rmemBufferLevel);
    SetServerFeedbackBufferWrite((int)dDataRetryFeedback->writeBufferLevel);
}
#endif

static bool IsAckFramePacketLengthValid(bool isIp6, uint16_t packetLen)
{
    if (packetLen > (isIp6 ? NSTACKX_DEFAULT_FRAME_SIZE_V6 : NSTACKX_DEFAULT_FRAME_SIZE)) {
        DFILE_LOGE(TAG, "packetLen %u is too big", packetLen);
        return false;
    }
    if (packetLen < sizeof(DataRetryFeedback) ||
        (packetLen - sizeof(DataRetryFeedback)) % sizeof(DataRetryUnit) != 0) {
        return false;
    }
    return true;
}

static bool IsAckFramePacketLengthValidV2(bool isIp6, FileDataAckFrameV2 *dataAckFrame, uint16_t packetLen,
    DataRetryFeedbackV2 *dDataRetryFeedback)
{
    if (packetLen > (isIp6 ? NSTACKX_DEFAULT_FRAME_SIZE_V6 : NSTACKX_DEFAULT_FRAME_SIZE)) {
        DFILE_LOGE(TAG, "packetLen %u is too big", packetLen);
        return false;
    }
    if (packetLen < sizeof(DataRetryFeedbackV2) ||
        (packetLen - sizeof(DataRetryFeedbackV2)) % sizeof(DataRetryUnit) != 0) {
        return false;
    }
#ifdef ABM_SWITCH
    DecodeBufferLevel(dDataRetryFeedback, dataAckFrame);
#endif
    return true;
}

/* Will change the content in dataAckFrame */
int32_t DecodeFileDataAckFrame(FileDataAckFrame *dataAckFrame, DataRetryUnit **retryUnitList, uint32_t *retryListCount,
                               DataRetryFeedback *dDataRetryFeedback, bool isIp6)
{
    DataRetryUnit *dataRetryUnit = NULL;
    uint16_t packetLen = ntohs(dataAckFrame->header.length);
    if (IsAckFramePacketLengthValid(isIp6, packetLen)) {
        dDataRetryFeedback->recvFrameRate = ntohs(dataAckFrame->feedback.recvFrameRate);
        dDataRetryFeedback->curRetryCount = ntohl(dataAckFrame->feedback.curRetryCount);

        uint32_t retryCount = (ntohs(dataAckFrame->header.length) - sizeof(DataRetryFeedback)) /
            sizeof(DataRetryUnit);
        for (uint32_t i = 0; i < retryCount; i++) {
            dataRetryUnit = &dataAckFrame->retryUnit[i];
            dataRetryUnit->blockSequence = ntohl(dataRetryUnit->blockSequence);
            dataRetryUnit->fileId = ntohs(dataRetryUnit->fileId);
        }
        if (retryCount) {
            *retryUnitList = dataAckFrame->retryUnit;
        }
        *retryListCount = retryCount;
    } else {
        DFILE_LOGE(TAG, "payload len %u is illegal. DataRetryFeedback size %u, DataRetryUnit size %u",
                   packetLen, sizeof(DataRetryFeedback), sizeof(DataRetryUnit));
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t DecodeFileDataAckFrameV2(FileDataAckFrameV2 *dataAckFrame, DataRetryUnit **retryUnitList,
    uint32_t *retryListCount, DataRetryFeedbackV2 *dDataRetryFeedback, bool isIp6)
{
    DataRetryUnit *dataRetryUnit = NULL;
    uint16_t packetLen = ntohs(dataAckFrame->header.length);
    if (IsAckFramePacketLengthValidV2(isIp6, dataAckFrame, packetLen, dDataRetryFeedback)) {
        dDataRetryFeedback->recvFrameRate = ntohs(dataAckFrame->feedback.recvFrameRate);
        dDataRetryFeedback->curRetryCount = ntohl(dataAckFrame->feedback.curRetryCount);

        uint32_t retryCount = (ntohs(dataAckFrame->header.length) - sizeof(DataRetryFeedbackV2)) /
            sizeof(DataRetryUnit);
        for (uint32_t i = 0; i < retryCount; i++) {
            dataRetryUnit = &dataAckFrame->retryUnit[i];
            dataRetryUnit->blockSequence = ntohl(dataRetryUnit->blockSequence);
            dataRetryUnit->fileId = ntohs(dataRetryUnit->fileId);
        }
        if (retryCount) {
            *retryUnitList = dataAckFrame->retryUnit;
        }
        *retryListCount = retryCount;
    } else {
        DFILE_LOGE(TAG, "payload len %u is illegal. DataRetryFeedback size %u, DataRetryUnit size %u",
                   packetLen, sizeof(DataRetryFeedbackV2), sizeof(DataRetryUnit));
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t DecodeFileDataAckFrameZS(PeerInfo *peerInfo, FileDataAckFrameZS *ackFrame, DataRetryUnitZS **pinterval,
                                 uint32_t *pcount, DataRetryFeedbackZS *feedback)
{
    uint32_t count;
    uint32_t i;
    uint16_t packetLen = ntohs(ackFrame->header.length);
    DataRetryUnitZS *interval = NULL;
    uint16_t packetLenMax = DFileGetFrameLen(&peerInfo->dstAddr);
    if (packetLen > packetLenMax) {
        DFILE_LOGE(TAG, "packetLen %u is too big", packetLen);
        return NSTACKX_EFAILED;
    }

    if (packetLen < sizeof(DataRetryFeedbackZS) ||
        (packetLen - sizeof(DataRetryFeedbackZS)) % sizeof(DataRetryUnitZS) != 0) {
        DFILE_LOGE(TAG, "payload len %hu is illegal", packetLen);
        return NSTACKX_EFAILED;
    }
    feedback->recvFrameRate = ntohs(ackFrame->feedback.recvFrameRate);
    feedback->curRetryCount = ntohl(ackFrame->feedback.curRetryCount);
    feedback->maxSequence = ntohl(ackFrame->feedback.maxSequence);

    count = (ntohs(ackFrame->header.length) - sizeof(DataRetryFeedbackZS)) / sizeof(DataRetryUnitZS);
    interval = ackFrame->linkSequence;

    for (i = 0; i < count; i++) {
        interval[i].start = ntohl(interval[i].start);
        interval[i].count = ntohl(interval[i].count);
    }
    if (pinterval && count) {
        *pinterval = interval;
    }
    if (pcount) {
        *pcount = count;
    }
    DFILE_LOGI(TAG, "socketIndex %hhu decode ACK recvFrameRate %hu curRetryCount %u maxSequence %u count %u",
               peerInfo->socketIndex, feedback->recvFrameRate, feedback->curRetryCount, feedback->maxSequence, count);
    return NSTACKX_EOK;
}

int32_t DecodeFileTransferDoneFrame(const DFileTrans *dFileTrans, FileList *fileList,
    FileTransferDoneFrame *transferDoneFrame)
{
    uint32_t i;
    uint32_t fileIdNum;
    uint16_t fileId;

    uint16_t length = ntohs(transferDoneFrame->header.length);
    if (length == 0 || length % sizeof(uint16_t) != 0) {
        return NSTACKX_EFAILED;
    }
    fileIdNum = length / sizeof(uint16_t);

    DFILE_LOGI(TAG, "transId %u, FileTransferDone:fileIdNum %u, file number %u length %u",
               ntohs(transferDoneFrame->header.transId), fileIdNum, FileListGetNum(fileList), length);
    if (dFileTrans->session->isMultiPathMtpV2) {
        for (i = 1; i <= FileListGetNum(fileList); i++) {
            FileListSetFileSendSuccess(fileList, (uint16_t)i);
        }
    } else {
        for (i = 0; i < fileIdNum; i++) {
            fileId = ntohs(transferDoneFrame->fileId[i]);
            if (fileId == 0 || fileId > FileListGetNum(fileList)) {
                continue;
            }
            FileListSetFileSendSuccess(fileList, fileId);
        }
    }
    return NSTACKX_EOK;
}

static uint8_t IsSettingFrameLengthValid(const SettingFrame *hostSettingFrame, uint16_t payloadLength)
{
    /*
     * From dfile with historical version NSTACKX_DFILE_VERSION_0, whose setting frame is composed of header,
     * mtu and connType.
     */
    size_t hostFrameLength = 0;

    hostFrameLength += sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->dFileVersion);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->abmCapability);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->capability);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->dataFrameSize);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->capsCheck);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->productVersion);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->isSupport160M);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->isSupportMtp) + sizeof(hostSettingFrame->mtpPort);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->headerEnc);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->mtpCapability);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->cipherCapability);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->dpaPort);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }

    hostFrameLength += sizeof(hostSettingFrame->hasDpa);
    if (payloadLength == hostFrameLength) {
        return NSTACKX_TRUE;
    }
    /*
     * From dfile with the same version with local dfile.
     */
    if (payloadLength >= sizeof(SettingFrame) - DFILE_FRAME_HEADER_LEN) {
        return NSTACKX_TRUE;
    }

    return NSTACKX_FALSE;
}

static uint8_t IsSettingFrameMtuAndTypeValid(const SettingFrame *netSettingFrame)
{
    if (ntohs(netSettingFrame->mtu) < NSTACKX_MIN_MTU_SIZE ||
        ntohs(netSettingFrame->connType) == CONNECT_TYPE_NONE ||
        ntohs(netSettingFrame->connType) >= CONNECT_TYPE_MAX) {
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

static void DecodeSettingFrameDfxPayload(uint16_t payloadLength, SettingFrame *netSettingFrame,
    SettingFrame *hostSettingFrame)
{
    if (payloadLength > (sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType) +
        sizeof(hostSettingFrame->dFileVersion) + sizeof(hostSettingFrame->abmCapability) +
        sizeof(hostSettingFrame->capability) + sizeof(hostSettingFrame->dataFrameSize) +
        sizeof(hostSettingFrame->capsCheck))) {
        if (strnlen(netSettingFrame->productVersion, VERSION_STR_LEN) == VERSION_STR_LEN) {
            (void)memset_s(hostSettingFrame->productVersion, VERSION_STR_LEN, 0, VERSION_STR_LEN);
            LOGD(TAG, "DFX, remote productVersion is wrong");
        } else {
            LOGD(TAG, "DFX, remote productVersion: %s", netSettingFrame->productVersion);
            if (strncpy_s(hostSettingFrame->productVersion, VERSION_STR_LEN,
                netSettingFrame->productVersion, strlen(netSettingFrame->productVersion)) != 0) {
                LOGW(TAG, "DFX, Decode strncpy ProductVersion fail");
            }
        }
    }

    if (payloadLength > (sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType) +
        sizeof(hostSettingFrame->dFileVersion) + sizeof(hostSettingFrame->abmCapability) +
        sizeof(hostSettingFrame->capability) + sizeof(hostSettingFrame->dataFrameSize) +
        sizeof(hostSettingFrame->capsCheck) + sizeof(hostSettingFrame->productVersion))) {
        hostSettingFrame->isSupport160M = netSettingFrame->isSupport160M;
        LOGD(TAG, "DFX, DecodeSettingFrame, isSupport160M:%d", hostSettingFrame->isSupport160M);
    }
}

static void DecodeSettingFrameInner(uint16_t payloadLength, SettingFrame *netSettingFrame,
    SettingFrame *hostSettingFrame)
{
    size_t hostFrameLength = 0;

    hostSettingFrame->dFileVersion = ntohl(netSettingFrame->dFileVersion);
    hostSettingFrame->abmCapability = ntohl(netSettingFrame->abmCapability);
    hostFrameLength += sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType) +
                       sizeof(hostSettingFrame->dFileVersion) + sizeof(hostSettingFrame->abmCapability);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->capability = ntohl(netSettingFrame->capability);
    }
    hostFrameLength += sizeof(hostSettingFrame->capability);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->dataFrameSize = ntohl(netSettingFrame->dataFrameSize);
    }
    hostFrameLength += sizeof(hostSettingFrame->dataFrameSize);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->capsCheck = ntohl(netSettingFrame->capsCheck);
    }

    /* DFX */
    DecodeSettingFrameDfxPayload(payloadLength, netSettingFrame, hostSettingFrame);
    hostFrameLength += sizeof(hostSettingFrame->capsCheck) + sizeof(hostSettingFrame->productVersion) +
                       sizeof(hostSettingFrame->isSupport160M);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->isSupportMtp = netSettingFrame->isSupportMtp;
        hostSettingFrame->mtpPort = netSettingFrame->mtpPort;
    }
    hostFrameLength += sizeof(hostSettingFrame->isSupportMtp) + sizeof(hostSettingFrame->mtpPort);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->headerEnc = netSettingFrame->headerEnc;
    }
    hostFrameLength += sizeof(hostSettingFrame->headerEnc);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->mtpCapability = ntohl(netSettingFrame->mtpCapability);
    }
    hostFrameLength += sizeof(hostSettingFrame->mtpCapability);

    if (payloadLength > hostFrameLength) {
        hostSettingFrame->cipherCapability = ntohl(netSettingFrame->cipherCapability);
    }
    hostFrameLength += sizeof(hostSettingFrame->cipherCapability);
    if (payloadLength > hostFrameLength) {
        hostSettingFrame->dpaPort = ntohs(netSettingFrame->dpaPort);
    }
    hostFrameLength += sizeof(hostSettingFrame->dpaPort);
    if (payloadLength > hostFrameLength) {
        hostSettingFrame->hasDpa = netSettingFrame->hasDpa;
    }
}

static int32_t DFileCheckSettingFrame(const SettingFrame *netSettingFrame, const SettingFrame *hostSettingFrame)
{
    if (netSettingFrame->header.sessionId != 0 || netSettingFrame->header.transId != 0) {
        DFILE_LOGE(TAG, "error transId for Setting Frame");
        return NSTACKX_EFAILED;
    }
    uint16_t payloadLength = ntohs(netSettingFrame->header.length);
    if (!IsSettingFrameLengthValid(hostSettingFrame, payloadLength)) {
        DFILE_LOGE(TAG, "illegal setting frame length %u", payloadLength);
        return NSTACKX_EFAILED;
    }
    if (!IsSettingFrameMtuAndTypeValid(netSettingFrame)) {
        DFILE_LOGE(TAG, "illegal setting frame mtu or type");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

/*
 * Note: netSettingFrame is a malloced buffer with length reading from network, so it is not reliable and its length
 * may be shorter than sizeof(SettingFrame).
 */
int32_t DecodeSettingFrame(SettingFrame *netSettingFrame, SettingFrame *hostSettingFrame)
{
    if (DFileCheckSettingFrame(netSettingFrame, hostSettingFrame) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    uint16_t payloadLength = ntohs(netSettingFrame->header.length);
    hostSettingFrame->header.sessionId = netSettingFrame->header.sessionId;
    hostSettingFrame->mtu = ntohs(netSettingFrame->mtu);
    hostSettingFrame->connType = ntohs(netSettingFrame->connType);

    if (payloadLength == sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType)) {
        /*
         * In this condition, this netSettingFrame is from an old version and doesn't have the member dFileVersion.
         * Then the dFileVersion will be set to zero by defulat.
         * Note that the usage of netSettingFrame->dFileVersion is illegal in this condition.
         */
        DFILE_LOGI(TAG, "this setting frame is old version whose setting frame doesn't have the member dFileVersion");
        hostSettingFrame->dFileVersion = 0;
    } else if (payloadLength == sizeof(hostSettingFrame->mtu) + sizeof(hostSettingFrame->connType) +
        sizeof(hostSettingFrame->dFileVersion)) {
        hostSettingFrame->dFileVersion = ntohl(netSettingFrame->dFileVersion);
        hostSettingFrame->abmCapability = ABM_SWITCH_OFF;
    } else {
        DecodeSettingFrameInner(payloadLength, netSettingFrame, hostSettingFrame);
    }

    DFILE_LOGI(TAG, "local version is %u, remote version is %u capability 0x%x dataFrameSize %u capsCheck 0x%x"
               "cipherCaps 0x%x",
               NSTACKX_DFILE_VERSION, hostSettingFrame->dFileVersion, hostSettingFrame->capability,
               hostSettingFrame->dataFrameSize, hostSettingFrame->capsCheck, hostSettingFrame->cipherCapability);
    return NSTACKX_EOK;
}

int32_t DecodePeerDownFrame(PeerDownFrame *frame, uint8_t *socketIndex)
{
    uint16_t payloadLen = ntohs(frame->header.length);
    if (payloadLen < sizeof(uint8_t)) {
        return NSTACKX_EFAILED;
    }
    *socketIndex = frame->socketIndex;
    return NSTACKX_EOK;
}

int32_t DecodeCongestionControlFrame(const CongestionControlFrame *congestCtrlFrame, WifiStationInfo *wifiStaInfo,
    MemoryInfo *memoryInfo)
{
    uint16_t payloadLen = ntohs(congestCtrlFrame->header.length);
    if (payloadLen < sizeof(WifiStationInfo)) {
        return NSTACKX_EFAILED;
    }
    if (payloadLen == sizeof(WifiStationInfo)) {
        wifiStaInfo->txRate = ntohl(congestCtrlFrame->wifiStationInfo.txRate);
        wifiStaInfo->rxRate = ntohl(congestCtrlFrame->wifiStationInfo.rxRate);
        wifiStaInfo->signal = (int32_t)ntohl((uint32_t)congestCtrlFrame->wifiStationInfo.signal);
        memoryInfo->availableRam = 0;
        memoryInfo->totalRam = 0;
        return NSTACKX_EOK;
    }
    if (payloadLen < sizeof(WifiStationInfo) + sizeof(MemoryInfo)) {
        return NSTACKX_EFAILED;
    }
    wifiStaInfo->txRate = ntohl(congestCtrlFrame->wifiStationInfo.txRate);
    wifiStaInfo->rxRate = ntohl(congestCtrlFrame->wifiStationInfo.rxRate);
    wifiStaInfo->signal = (int32_t)ntohl((uint32_t)congestCtrlFrame->wifiStationInfo.signal);
    memoryInfo->availableRam = ntohl(congestCtrlFrame->ramInfo.availableRam);
    memoryInfo->totalRam = ntohl(congestCtrlFrame->ramInfo.totalRam);
    return NSTACKX_EOK;
}

int32_t DecodeBackPressFrame(const BackPressureFrame *backPressFrame, DataBackPressure *backPressInfo)
{
    uint16_t payloadLen = ntohs(backPressFrame->header.length);
    if (payloadLen < sizeof(BackPressureFrame) - sizeof(DFileFrameHeader)) {
        return NSTACKX_EFAILED;
    }

    backPressInfo->recvListOverIo = backPressFrame->backPressure.recvListOverIo;
    backPressInfo->recvBufThreshold = backPressFrame->backPressure.recvBufThreshold;
    backPressInfo->stopSendPeriod = ntohl(backPressFrame->backPressure.stopSendPeriod);

    return NSTACKX_EOK;
}

int32_t DecodeSessionOptFrame(SessionOptFrame *frame)
{
    uint16_t payloadLen = ntohs(frame->header.length);
    if (payloadLen < sizeof(uint16_t)) {
        return NSTACKX_EFAILED;
    }
    frame->type = ntohs(frame->type);
    return NSTACKX_EOK;
}

int32_t DecodeRstFrame(RstFrame *frame)
{
    uint16_t payloadLen = ntohs(frame->header.length);
    if (payloadLen < sizeof(RstFrame) - sizeof(DFileFrameHeader)) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint32_t DFileCheckSum32(uint8_t *buf, uint32_t len)
{
    uint8_t *bp = buf;
    uint8_t *be = bp + len;
    uint32_t hval = DFILE_CHECKSUM_VECTOR;

    while (bp < be) {
        hval ^= (unsigned long)*bp++;
        hval += (hval << DFILE_CHECKSUM_SHIFT_1) +
                (hval << DFILE_CHECKSUM_SHIFT_4) +
                (hval << DFILE_CHECKSUM_SHIFT_5) +
                (hval << DFILE_CHECKSUM_SHIFT_7) +
                (hval << DFILE_CHECKSUM_SHIFT_8);
    }

    return hval;
}

uint32_t DFileGetFrameLen(const struct sockaddr_in *addr)
{
    bool isIp4 = true;
    if (addr->sin_family == AF_INET6) {
        isIp4 = false;
    }
    return isIp4 ? NSTACKX_DEFAULT_FRAME_SIZE : NSTACKX_DEFAULT_FRAME_SIZE_V6;
}
