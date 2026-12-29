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

#include "nstackx_dev.h"
#include "nstackx_dfile_control.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_private.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_error.h"
#include "nstackx_event.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_file_manager.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "nstackx_dfile_mtp_dpa.h"
#include "securec.h"
#include "nstackx_dfile_mtp_transfer.h"

#define TAG "nStackXDFile"

#define DEFAULT_NEW_PATH_AUTHORITY 0775
#define MAX_RECVBUF_COUNT                  130000
#define MAX_NOMEM_PRINT                    10000
#define ONRENAMEFILE_MAX_CALL_TIME         500

int32_t ConvertErrCode(int32_t error)
{
    switch (error) {
        case ENOSPC:
#ifndef BUILD_FOR_WINDOWS
        case EDQUOT:
#endif
            return FILE_MANAGER_FILE_ENOSPC;
        case ENOMEM:
            return FILE_MANAGER_FILE_ENOMEM;
        case ENFILE:
            return FILE_MANAGER_FILE_ENFILE;
        case EACCES:
            return FILE_MANAGER_FILE_EACCES;
        case ENAMETOOLONG:
            return FILE_MANAGER_FILE_ENAMETOOLONG;
        case ETXTBSY:
            return FILE_MANAGER_FILE_ETXTBSY;
        default:
            return FILE_MANAGER_FILE_EOTHER;
    }
}

static char *RelativePathMalloc(const char *relPath, char *relPathRes)
{
    char *buf = relPathRes;

    if (buf == NULL) {
        buf = malloc(sizeof(char) * PATH_MAX);
        if (buf == NULL) {
            return NULL;
        }
    }

    if (strcpy_s(buf, sizeof(char) * PATH_MAX, relPath) != NSTACKX_EOK) {
        DFILE_LOGI(TAG, "relative path copy failed");
        if (relPathRes == NULL) {
            free(buf);
        }
        return NULL;
    }

    return buf;
}

char *DFileRealPath(const DFileSession *session, const char *relPath, char *relPathRes)
{
    if (CheckOpenAndCloseFdFunc(session)) {
        return RelativePathMalloc(relPath, relPathRes);
    } else {
        return realpath(relPath, relPathRes);
    }
}

bool DFileHasRealPathCheck(const DFileSession *session)
{
    return session->hasRealPathCheck;
}

char *GetFullFilePath(const char *path, const char *fileName)
{
    int32_t ret;
    char *fullPath = NULL;
    uint32_t fullPathLength;
    if (path == NULL || fileName == NULL) {
        return NULL;
    }

    if (strstr(fileName, PATH_SEPARATOR_STR".."PATH_SEPARATOR_STR) != NULL) {
        DFILE_LOGE(TAG, "file name is not canonical form");
        return NULL;
    }

    if ((CheckPathSeprator(path) == NSTACKX_TRUE) || (CheckFilenameSeprator(fileName) == NSTACKX_TRUE)) {
        fullPathLength = (uint32_t)(strlen(path) + strlen(fileName) + sizeof('\0'));
    } else {
        fullPathLength = (uint32_t)(strlen(path) + sizeof(PATH_SEPARATOR) + strlen(fileName) + sizeof('\0'));
    }

    if (fullPathLength == 0) {
        return NULL;
    }
    fullPath = (char *)calloc(fullPathLength, sizeof(char));
    if (fullPath == NULL) {
        DFILE_LOGE(TAG, "full path calloc error");
        return NULL;
    }

    if ((CheckPathSeprator(path) == NSTACKX_TRUE) || (CheckFilenameSeprator(fileName) == NSTACKX_TRUE)) {
        ret = sprintf_s(fullPath, fullPathLength, "%s%s", path, fileName);
    } else {
        ret = sprintf_s(fullPath, fullPathLength, "%s%c%s", path, PATH_SEPARATOR, fileName);
    }

    if (ret == -1) {
        DFILE_LOGE(TAG, "splice path and file name error");
        free(fullPath);
        return NULL;
    }
    return fullPath;
}

int32_t MutexListInit(MutexList *mutexList, uint32_t maxSize)
{
    if (mutexList == NULL || maxSize == 0) {
        DFILE_LOGE(TAG, "list with lock dosn't exist of maxSize if zero");
        return NSTACKX_EINVAL;
    }
    (void)memset_s(mutexList, sizeof(MutexList), 0, sizeof(MutexList));
    if (PthreadMutexInit(&mutexList->lock, NULL) != 0) {
        DFILE_LOGE(TAG, "PthreadMutexInit error");
        return NSTACKX_EFAILED;
    }
    ListInitHead(&mutexList->head);
    mutexList->maxSize = maxSize;
    return NSTACKX_EOK;
}

void MutexListDestory(MutexList *mutexList)
{
    PthreadMutexDestroy(&mutexList->lock);
}

int32_t MutexListAddNode(MutexList *mutexList, List *element, uint8_t isFront)
{
    int32_t ret;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == mutexList->maxSize) {
        DFILE_LOGE(TAG, "list is full");
        ret = NSTACKX_EFAILED;
    } else {
        if (isFront) {
            ListInsertHead(&mutexList->head, element);
        } else {
            ListInsertTail(&mutexList->head, element);
        }
        ret = NSTACKX_EOK;
        mutexList->size++;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t MutexListPopFront(MutexList *mutexList, List **curFront, uint8_t *isPoped)
{
    int32_t ret;
    *isPoped = NSTACKX_FALSE;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == 0) {
        ret = NSTACKX_EFAILED;
    } else {
        *curFront = ListPopFront(&mutexList->head);
        mutexList->size--;
        *isPoped = NSTACKX_TRUE;
        ret = NSTACKX_EOK;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t DFileCreateReceivedDir(const char *dir, DFileCreateDirStatus *status)
{
    if (DFileAccess(dir, F_OK) == 0) {
        *status = DFILE_CREATE_DIR_EXISTS;
        return NSTACKX_EOK;
    } else {
        int32_t ret = DFileMkdir(dir, DEFAULT_NEW_PATH_AUTHORITY);
        if (ret == -1 && errno != EEXIST) {
            ret = ErrnoToNstackxErrorCode(errno);
            DFILE_LOGE(TAG, "mkdir failed ret:%d errno:%d", ret, errno);
            *status = DFILE_CREATE_DIR_FAILED;
            return ret;
        } else if (ret == -1 && errno == EEXIST) {
            *status = DFILE_CREATE_DIR_EXISTS;
            return NSTACKX_EOK;
        }
    }
    *status = DFILE_CREATE_DIR_SUCCESS;
    return NSTACKX_EOK;
}

void DFileClearReceivedDir(const char *dir, DFileCreateDirStatus status)
{
    if (status == DFILE_CREATE_DIR_SUCCESS) {
        if (DFileRmdir(dir) == 0) {
            DFILE_LOGI(TAG, "rm dir success");
        } else {
            DFILE_LOGW(TAG, "rm dir wrong, errno:%d", errno);
        }
    }
    return;
}

static void GetSPFileListStateInner(DFileSession *session, DFileFileInfo *fileInfo,
    uint32_t *restNum, int32_t *errorCode, DFileTrans *trans)
{
    DFileFileStat state;
    char *realFileName = NULL;
    bool hasSetError = false;
    *errorCode = NSTACKX_EOK;
    for (uint32_t i = 0; i < trans->fileList->num; i++) {
        state = GetFileState(trans->fileList, i + 1);
        int32_t curFileError = trans->fileList->list[i].fileError;
        if (curFileError != NSTACKX_EOK && !hasSetError) {
            *errorCode = curFileError;
            hasSetError = true;
        }
        if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
            char *path = GetStoragePathByType(trans->fileManager, trans->fileList->pathType);
            if (path == NULL) {
                DFILE_LOGE(TAG, "get storage path by type error");
                continue;
            }
            realFileName = GetFullFilePath(path, trans->fileList->list[i].fileName);
            if (realFileName == NULL) {
                DFILE_LOGE(TAG, "get full file path failed");
                continue;
            }
            fileInfo[(*restNum)].file = realFileName;
        } else {
            fileInfo[(*restNum)].file = trans->fileList->list[i].fullFileName;
        }
        fileInfo[(*restNum)++].stat = state;
    }
}

static void GetSPFileListState(DFileSession *session, DFileFileInfo *fileInfo, uint32_t *restNum, int32_t *errorCode)
{
    List *list = NULL;
    DFileTrans *trans = NULL;
    LIST_FOR_EACH(list, &session->dFileTransChain) {
        trans = (DFileTrans *)list;
        GetSPFileListStateInner(session, fileInfo, restNum, errorCode, trans);
    }
}

static void NotifyFileStateList(const DFileSession *session, DFileFileInfo *fileInfo,
    uint32_t restNum, int32_t errorCode, DFileMsgType msgType, const DFileMsg *msg)
{
    if (session == NULL) {
        return;
    }
    DFileMsg data;
    (void)memcpy_s(&data, sizeof(DFileMsg), msg, sizeof(DFileMsg));
    data.clearPolicyFileList.fileInfo = (const DFileFileInfo *)fileInfo;
    data.clearPolicyFileList.fileNum = restNum;
    if (msgType == DFILE_ON_CLEAR_POLICY_FILE_LIST) {
        data.errorCode = NSTACKX_EOK;
    } else {
        if (msg->errorCode == NSTACKX_EOK) {
            data.errorCode = errorCode;
        } else {
            data.errorCode = msg->errorCode;
        }
    }
    if (session->msgReceiver != NULL) {
        session->msgReceiver(session->sessionId, msgType, &data);
    }
}

void NotifyRecvFilesState(const DFileSession *arg, DFileMsgType msgType, const DFileMsg *msg)
{
    uint32_t restNum = 0;
    DFileSession *session = (DFileSession *)arg;

    List *list = NULL;
    DFileTrans *trans = NULL;
    uint32_t allFileNums = 0;

    LIST_FOR_EACH(list, &session->dFileTransChain) {
        trans = (DFileTrans *)list;
        allFileNums += trans->fileList->num;
    }

    if (!allFileNums) {
        DFILE_LOGD(TAG, "There are no remaining file %u to be recv in session %u", allFileNums, session->sessionId);
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    DFileFileInfo *fileInfo = calloc(1, sizeof(DFileFileInfo) * allFileNums);
    if (fileInfo == NULL) {
        DFILE_LOGE(TAG, "malloc fail");
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    int32_t errorCode = NSTACKX_EOK;
    GetSPFileListState(session, fileInfo, &restNum, &errorCode);
    // realpath will malloc to storage absolute path, after need caller to free
    NotifyFileStateList(session, fileInfo, restNum, errorCode, msgType, msg);
    for (uint32_t i = 0; i < restNum; i++) {
        free(fileInfo[i].file);
    }
    free(fileInfo);
    return;
}

static uint32_t GetAllFileNumsInSession(const DFileSession *session)
{
    List *list = NULL;
    DFileTrans *trans = NULL;
    uint32_t fileNums = 0;
    FileListInfo *fileListInfo = NULL;

    LIST_FOR_EACH(list, &session->dFileTransChain) {
        trans = (DFileTrans *)list;
        fileNums += trans->fileList->num;
    }
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    LIST_FOR_EACH(list, &session->smallFileLists) {
        fileListInfo = (FileListInfo *)list;
        fileNums += fileListInfo->fileNum;
    }
#endif
    LIST_FOR_EACH(list, &session->pendingFileLists) {
        fileListInfo = (FileListInfo *)list;
        fileNums += fileListInfo->fileNum;
    }

    return fileNums;
}

static void GetPendingFileListFileState(const DFileSession *session,
    List *pendingList, DFileFileInfo *fileInfo, uint32_t *restNum)
{
    List *list = NULL;

    LIST_FOR_EACH(list, pendingList) {
        FileListInfo *fileListInfo = (FileListInfo *)list;
        for (uint32_t i = 0; i < fileListInfo->fileNum; i++) {
            if (fileListInfo->startOffset[i] != 0) {
                continue;
            }
            fileInfo[*restNum].file = DFileRealPath(session, fileListInfo->files[i], NULL);
            if (fileInfo[*restNum].file == NULL) {
                DFILE_LOGE(TAG, "can't get canonicalized absolute pathname, error(%d)", errno);
                break;
            }
            fileInfo[(*restNum)++].stat = FILE_STAT_NOT_START;
        }
    }
}

void NotifySendFilesState(const DFileSession *arg, DFileMsgType msgType, const DFileMsg *msg)
{
    uint32_t restNum = 0;
    DFileSession *session = (DFileSession *)arg;

    uint32_t allFileNums = GetAllFileNumsInSession(session);
    if (!allFileNums) {
        DFILE_LOGD(TAG, "There are no remaining file %u to be sent in session %u", allFileNums, session->sessionId);
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    DFileFileInfo *fileInfo = calloc(1, sizeof(DFileFileInfo) * allFileNums);
    if (fileInfo == NULL) {
        DFILE_LOGE(TAG, "malloc fail");
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    int32_t errorCode = NSTACKX_EOK;
    GetSPFileListState(session, fileInfo, &restNum, &errorCode);
    // realpath will malloc to storage absolute path, after need caller to free
    uint32_t needFreeBeginNums = restNum;
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    GetPendingFileListFileState(session, &session->smallFileLists, fileInfo, &restNum);
#endif
    GetPendingFileListFileState(session, &session->pendingFileLists, fileInfo, &restNum);

    NotifyFileStateList(session, fileInfo, restNum, errorCode, msgType, msg);
    for (uint32_t i = needFreeBeginNums; i < restNum; i++) {
        free(fileInfo[i].file);
    }
    free(fileInfo);
    return;
}

static void GetMPRestFileList(DFileSession *session, char **restFiles, uint32_t *restNum)
{
    static uint16_t lastTransId = 0;
    static uint16_t lastFileId = 0;
    DFileTrans *vtrans = NULL;
    List *list = NULL;

    LIST_FOR_EACH(list, &session->dFileTransChain) {
        vtrans = (DFileTrans *)list;
        if (lastTransId == vtrans->fileList->vtransRealTransId &&
            lastFileId == vtrans->fileList->vtransRealFileId) {
            continue;
        }

        restFiles[(*restNum)++] = vtrans->fileList->list[0].fullFileName;
        lastTransId = vtrans->fileList->vtransRealTransId;
        lastFileId = vtrans->fileList->vtransRealFileId;
    }
}

static void GetSPRestFileList(DFileSession *session, char **restFiles, uint32_t *restNum)
{
    List *list = NULL;
    DFileTrans *trans = NULL;
    uint32_t i;

    LIST_FOR_EACH(list, &session->dFileTransChain) {
        trans = (DFileTrans *)list;
        uint16_t *fileIdPtr = (uint16_t *)trans->fileList->fileIdSuccFrame;
        size_t fileNums = trans->fileList->fileIdSuccFrameLen / sizeof(uint16_t);
        uint16_t fileId;
        for (i = 0; i < fileNums; i++, fileIdPtr++) {
            fileId = ntohs(*fileIdPtr);
            if (fileId == 0 || fileId > FileListGetNum(trans->fileList)) {
                continue;
            }
            FileListSetFileSendSuccess(trans->fileList, fileId);
        }
        for (i = 0; i < trans->fileList->num; i++) {
            if (trans->fileList->list[i].flags & NSTACKX_FLAGS_FILE_SEND_SUCCESS) {
                continue;
            }
            restFiles[(*restNum)++] = trans->fileList->list[i].fullFileName;
        }
    }
}

static void GetRestPendingFileList(const DFileSession *session, List *pendingList, char **restFiles, uint32_t *restNum)
{
    List *list = NULL;

    LIST_FOR_EACH(list, pendingList) {
        FileListInfo *fileListInfo = (FileListInfo *)list;
        for (uint32_t i = 0; i < fileListInfo->fileNum; i++) {
            if (fileListInfo->startOffset[i] != 0) {
                continue;
            }
            restFiles[*restNum] = DFileRealPath(session, fileListInfo->files[i], NULL);
            if (restFiles[*restNum] == NULL) {
                DFILE_LOGE(TAG, "can't get canonicalized absolute pathname, error(%d)", errno);
                break;
            }
            (*restNum)++;
        }
    }
}

static void NotifyFileRestListMsg(const DFileSession *session, char **restFiles, uint32_t restNum,
    DFileMsgType msgType, const DFileMsg *msg)
{
    DFileMsg data;

    if (session == NULL || restFiles == NULL || restNum == 0) {
        return;
    }
    (void)memset_s(&data, sizeof(DFileMsg), 0, sizeof(DFileMsg));
    data.fileList.files = (const char **)restFiles;
    data.fileList.fileNum = restNum;
    data.errorCode = msg->errorCode;
    if (session->msgReceiver != NULL) {
        session->msgReceiver(session->sessionId, msgType, &data);
    }
}

void NotifyIncompleteRecvFiles(const DFileSession *arg, DFileMsgType msgType, const DFileMsg *msg)
{
    uint32_t restNum = 0;
    DFileSession *session = (DFileSession *)arg;

    if (session->sessionType == DFILE_SESSION_TYPE_SERVER || session->notifyResumed == NSTACKX_TRUE) {
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    uint32_t allFileNums = GetAllFileNumsInSession(session);
    if (!allFileNums) {
        DFILE_LOGD(TAG, "There are no remaining file %u to be sent in session %u", allFileNums, session->sessionId);
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    char **restFiles = calloc(1, sizeof(char *) * allFileNums);
    if (restFiles == NULL) {
        DFILE_LOGE(TAG, "malloc fail");
        session->msgReceiver(session->sessionId, msgType, msg);
        return;
    }

    if (session->isMultiPath) {
        GetMPRestFileList(session, restFiles, &restNum);
    } else {
        GetSPRestFileList(session, restFiles, &restNum);
    }

    // realpath will malloc to storage absolute path, after need caller to free
    uint32_t transRestNums = restNum;
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    GetRestPendingFileList(session, &session->smallFileLists, restFiles, &restNum);
#endif
    GetRestPendingFileList(session, &session->pendingFileLists, restFiles, &restNum);

    NotifyFileRestListMsg(session, restFiles, restNum, msgType, msg);
    session->notifyResumed = NSTACKX_TRUE;
    for (uint32_t i = transRestNums; i < restNum; i++) {
        free(restFiles[i]);
    }
    free(restFiles);
    return;
}

static uint32_t GetRemainingTime(uint32_t maxTime, const struct timespec *now, const struct timespec *ts)
{
    uint32_t elapseTime = GetTimeDiffMs(now, ts);
    if (elapseTime >= maxTime) {
        return 0;
    } else {
        return maxTime - elapseTime;
    }
}

static int64_t SenderGetTimeout(DFileTrans *dFileTrans)
{
    struct timespec now;

    if (dFileTrans->sendState != STATE_WAIT_FOR_FILE_HEADER_CONFIRM &&
        dFileTrans->sendState != STATE_SEND_FILE_DATA_ONGOING &&
        dFileTrans->sendState != STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME) {
        return NSTACKX_EFAILED;
    }

    ClockGetTime(CLOCK_MONOTONIC, &now);
    uint32_t remainTime = GetRemainingTime(dFileTrans->timeout, &now, &dFileTrans->ts);

    return (int64_t)remainTime;
}

static int64_t ReceiverGetTimeout(DFileTrans *dFileTrans)
{
    struct timespec now;
    if (dFileTrans->recvState != STATE_RECEIVE_FILE_HEADER_ONGOING &&
        dFileTrans->recvState != STATE_RECEIVE_FILE_DATA_ONGOING &&
        dFileTrans->recvState != STATE_SEND_FILE_TRANSFER_DONE &&
        dFileTrans->recvState != STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK) {
        return NSTACKX_EFAILED;
    }

    ClockGetTime(CLOCK_MONOTONIC, &now);
    uint32_t remainTime = GetRemainingTime(dFileTrans->timeout, &now, &dFileTrans->ts);
    if (dFileTrans->recvState == STATE_RECEIVE_FILE_DATA_ONGOING) {
        uint32_t remainTimeHeartBeat = GetRemainingTime(dFileTrans->ackInterval, &now, &dFileTrans->heartBeatTs);
        if (remainTime > remainTimeHeartBeat) {
            remainTime = remainTimeHeartBeat;
        }
    }

    return (int64_t)remainTime;
}

int64_t DFileTransGetTimeout(DFileTrans *dFileTrans)
{
    if (dFileTrans->isSender) {
        return SenderGetTimeout(dFileTrans);
    } else {
        return ReceiverGetTimeout(dFileTrans);
    }
}

static bool DFileCheckDuplicateCase(DFileTrans *dFileTrans)
{
    uint64_t bytesTransferred = dFileTrans->transMsg.transferUpdate.bytesTransferred;
    uint64_t totalBytes = dFileTrans->transMsg.transferUpdate.totalBytes;
    uint32_t completeFileNum = dFileTrans->fileList->completeFileNum;
    uint32_t num = dFileTrans->fileList->num;
    DFileOptValueClearPolicy policy = dFileTrans->session->clearPolicy;
    bool ret = (totalBytes == 0 && num == 0) ||
               (policy == CLEAR_POLICY_ALL && CapsResumableTrans(dFileTrans->session) &&
                bytesTransferred == totalBytes && completeFileNum != num);
    if (ret) {
        DFILE_LOGW(TAG, "DuplicateCase, Resumable %d bytesTransferred %lu totalBytes %lu completeFileNum %u num %u",
            CapsResumableTrans(dFileTrans->session), bytesTransferred, totalBytes, completeFileNum, num);
    }
    return ret;
}

static int8_t DFileNotifyControl(DFileTrans *dFileTrans)
{
    if (!dFileTrans->isTotalBytesUpdated || dFileTrans->transferDone || DFileCheckDuplicateCase(dFileTrans)) {
        if (dFileTrans->session->isMultiPathMtp && dFileTrans->startProcess) {
#ifdef ENABLE_IOURING
            PrintMtpErrorLog(dFileTrans->session->mtpSession);
#endif
#ifdef DFILE_ADAPT_MTP
            dFileTrans->session->mtpSession->canPrintLog[0] = NSTACKX_TRUE;
            dFileTrans->session->mtpSession->canPrintLog[1] = NSTACKX_TRUE;
#endif
        } else {
            DFILE_LOGW(TAG, "Skip notify this time, for isTotalBytesUpdated %d or transferDone %d",
                dFileTrans->isTotalBytesUpdated, dFileTrans->transferDone);
        }

        return NSTACKX_TRUE;
    }

    uint64_t bytesTransferred = dFileTrans->transMsg.transferUpdate.bytesTransferred;
    uint64_t totalBytes = dFileTrans->transMsg.transferUpdate.totalBytes;
    if (bytesTransferred == totalBytes) {
        dFileTrans->transferDone = NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

void DFileNotifyTransProgressHandle(void *arg)
{
    DFileTrans *dFileTrans = arg;
    if (DFileNotifyControl(dFileTrans) == NSTACKX_TRUE) {
        return;
    }

    char *files[NSTACKX_DFILE_MAX_FILE_NUM] = {0};

    dFileTrans->transMsg.fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
    dFileTrans->transMsg.fileList.userData = dFileTrans->fileList->userData;
    dFileTrans->transMsg.fileList.transId = dFileTrans->transId;
    dFileTrans->transMsg.fileList.completeFileNum = dFileTrans->fileList->completeFileNum;
    FileListGetNames(dFileTrans->fileList, files, &dFileTrans->transMsg.fileList.fileNum, NOTICE_FILE_NAME_TYPE);
    dFileTrans->transMsg.fileList.files = (const char **)files;
    struct timespec endTs;
    ClockGetTime(CLOCK_MONOTONIC, &endTs);
    uint32_t spendTime = GetTimeDiffMs(&endTs, &dFileTrans->lastRecordTime);
    if (dFileTrans->mcastPeriodTime) {
        dFileTrans->transMsg.mcastRate = 1.0 * dFileTrans->transMsg.transferUpdate.mcastBytesTransferred /
            DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / dFileTrans->mcastPeriodTime;
    }
    if (spendTime != 0 && (dFileTrans->transMsg.transferUpdate.bytesTransferred > dFileTrans->lastBytesTransferred)) {
        uint64_t bytes = dFileTrans->transMsg.transferUpdate.bytesTransferred - dFileTrans->lastBytesTransferred;
        dFileTrans->lastBytesTransferred = dFileTrans->transMsg.transferUpdate.bytesTransferred;
        dFileTrans->lastRecordTime = endTs;
        dFileTrans->transMsg.rate = 1.0 * bytes / DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / spendTime;
        if (dFileTrans->transMsg.rate > dFileTrans->transMsg.maxRate && spendTime >= MAX_RATE_UPDATE_INTERVAL) {
            dFileTrans->transMsg.maxRate = dFileTrans->transMsg.rate;
        }
        if (dFileTrans->transMsg.maxRate > dFileTrans->session->maxRate) {
            dFileTrans->session->maxRate = dFileTrans->transMsg.maxRate;
        }
    } else {
        if (dFileTrans->session->isMultiPathMtp) {
#ifdef ENABLE_IOURING
            PrintMtpErrorLog(dFileTrans->session->mtpSession);
#endif
#ifdef DFILE_ADAPT_MTP
            dFileTrans->session->mtpSession->canPrintLog[0] = NSTACKX_TRUE;
            dFileTrans->session->mtpSession->canPrintLog[1] = NSTACKX_TRUE;
#endif
        } else {
            DFILE_LOGI(TAG, "sid %u spendTime is zero or bytesTransferred < lastBytesTransferred, bytesTransferred \
                %llu lastBytesTransferred %llu bytesTransferredmcast %llu spendTime %u rate %u",
                dFileTrans->session->sessionId, dFileTrans->transMsg.transferUpdate.bytesTransferred,
                dFileTrans->lastBytesTransferred, dFileTrans->transMsg.transferUpdate.mcastBytesTransferred,
                spendTime, dFileTrans->transMsg.rate);
        }
    }
    NotifyMsgRecver(dFileTrans->session, DFILE_ON_TRANS_IN_PROGRESS, &dFileTrans->transMsg);
}

#ifdef DFILE_ADAPT_MTP
static void DFileResetDpaSpeedLimit(DFileSession *session, DFileChangeType changeType, DFileLinkType linkType)
{
    if (session->speedLimit > DFILE_MAX_POSSIBLE_RATE_MB) {
        return;
    }

    if (session->sessionType == DFILE_SESSION_TYPE_SERVER || !session->useMtpFlag ||
        !session->mtpSession->isDpaEnable || !session->mtpSession->localUseDpa) {
        return;
    }

    if (changeType == MP_DOUBLE_TO_SINGLE && linkType == DFILE_LINK_WIRED) {
        DFILE_LOGI(TAG, "multi path to single path, reset dpa speed limit");
        if (UdxDssSetSpeedLimit(session->sessionId, session->speedLimit) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "sid %d UdxDssSetSpeedLimit %u failed", session->sessionId, session->speedLimit);
        } else {
            DFILE_LOGI(TAG, "UdxDssSetSpeedLimit %u succ", session->speedLimit);
        }
        return;
    }
    if (changeType == MP_SINGLE_TO_DOUBLE) {
        DFILE_LOGI(TAG, "single path to multi path, reset dpa speed limit");
        uint32_t dpaSpeedLimit = session->speedLimit * DFILE_DPA_SPEED_LIMIT_PROPORTION;
        if (UdxDssSetSpeedLimit(session->sessionId, dpaSpeedLimit) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "sid %d UdxDssSetSpeedLimit %u failed", session->sessionId, dpaSpeedLimit);
        } else {
            DFILE_LOGI(TAG, "UdxDssSetSpeedLimit %u succ", dpaSpeedLimit);
        }
    }
}
#endif

void DFileNotifyPathNumberChange(DFileSession *session, DFileChangeType changeType, DFileLinkType linkType)
{
    // changeType单升双还是双升单
    // linkType由有线还是无线引起
    // 0表示变成单径传输（双切单） 1表示变成双径传输（单升双）
    // 0表示有线变化 1表示无线变化
    if (session == NULL || session->closeFlag) {
        return;
    }
#ifdef DFILE_ADAPT_MTP
    DFileResetDpaSpeedLimit(session, changeType, linkType);
#endif
    DFileMsg msg;
    (void)memset_s(&msg, sizeof(DFileMsg), 0, sizeof(DFileMsg));
    msg.pathNumChange.changeType = changeType;
    msg.pathNumChange.linkType = linkType;
    DFILE_LOGI(TAG, "changeType: %d", changeType);
    NotifyMsgRecver(session, DFILE_ON_MP_PATHNUM_CHANGE, &msg);
}

static int32_t CheckOneFileIsExisting(DFileSession *session, FileListTask *fileListTask, char *fileName)
{
    char *path = GetStoragePathByType(session->fileManager, fileListTask->pathType);
    if (path == NULL) {
        DFILE_LOGE(TAG, "get storage path by type error");
        return NSTACKX_EFAILED;
    }
    char *fullFileName = GetFullFilePath(path, fileName);
    if (fullFileName == NULL) {
        DFILE_LOGE(TAG, "get full file path failed");
        return NSTACKX_EFAILED;
    }
    if (strlen(fullFileName) == 0 || strlen(fullFileName) + 1 > NSTACKX_MAX_REMOTE_PATH_LEN) {
        DFILE_LOGE(TAG, "transId %u check file failed remotePath too long len:%u",
            fileListTask->transId, strlen(fullFileName));
        free(fullFileName);
        return NSTACKX_EFAILED;
    }
    if (GetFileNameLen(fullFileName) > NSTACKX_MAX_FILE_NAME_LEN) {
        DFILE_LOGE(TAG, "transId %u check file failed fullFileName too long len: %u",
            fileListTask->transId, GetFileNameLen(fullFileName));
        free(fullFileName);
        return NSTACKX_EFAILED;
    }
    if (DFileAccess(fullFileName, F_OK) == 0) {
        free(fullFileName);
        return NSTACKX_EEXIST;
    }
    free(fullFileName);
    return NSTACKX_EOK;
}

void CallRenameFile(FileListTask *fileListTask, DFileRenamePara *renamePara)
{
    struct timespec startTime, endTime;
    ClockGetTime(CLOCK_MONOTONIC, &startTime);
    fileListTask->onRenameFile(renamePara);
    ClockGetTime(CLOCK_MONOTONIC, &endTime);
    uint32_t spendTime = GetTimeDiffMs(&endTime, &startTime);
    if (spendTime >= ONRENAMEFILE_MAX_CALL_TIME) {
        DFILE_LOGW(TAG, "onRenameFile calls %u exceeds %u", spendTime, ONRENAMEFILE_MAX_CALL_TIME);
    }
}

int32_t RenameOneFileIfExisting(DFileSession *session, char *fileName, bool *isFileNeedRename,
    FileListTask *fileListTask, DFileRenamePara *renamePara)
{
    int32_t isFileExisting = CheckOneFileIsExisting(session, fileListTask, fileName);
    if (isFileExisting != NSTACKX_EEXIST && isFileExisting != NSTACKX_EOK) {
        DFILE_LOGI(TAG, "CheckOneFileIsExisting failed ret %d", isFileExisting);
        return isFileExisting;
    }
    renamePara->rootPathType = fileListTask->pathType;
    renamePara->initFileName = fileName;
    renamePara->sessionId = session->sessionId;
    if (fileListTask->vtransFlag) {
        int32_t ret = VtransRenameFileIfExisting(session, renamePara,
            fileListTask->onRenameFile == NULL ? NSTACKX_EOK : isFileExisting, fileListTask);
        if (ret != NSTACKX_EOK) {
            return ret;
        }
    }
    // !isFirstVtransOfFile must rename.
    // for !isFirstVtransOfFile, isFileExisting is no longer believable.
    *isFileNeedRename = !(!(fileListTask->vtransFlag && !fileListTask->isFirstVtransOfFile) &&
        (fileListTask->onRenameFile == NULL || isFileExisting == NSTACKX_EOK));
    if (!(*isFileNeedRename)) {
        return isFileExisting;
    }
    if (!fileListTask->vtransFlag) {
        CallRenameFile(fileListTask, renamePara);
    }
    if (strlen(renamePara->newFileName) == 0 || strlen(renamePara->newFileName) + 1 > NSTACKX_MAX_REMOTE_PATH_LEN) {
        DFILE_LOGE(TAG, "transId %u rename file failed remotePath too long, len %d max %d",
            fileListTask->transId, strlen(renamePara->newFileName), NSTACKX_MAX_REMOTE_PATH_LEN);
        return NSTACKX_EFAILED;
    }
    if (GetFileNameLen(renamePara->newFileName) > NSTACKX_MAX_FILE_NAME_LEN) {
        DFILE_LOGE(TAG, "transId %u rename file failed newFileName too long, GetFileNameLen %d max %d",
            fileListTask->transId, GetFileNameLen(renamePara->newFileName),
            NSTACKX_MAX_FILE_NAME_LEN);
        return NSTACKX_EFAILED;
    }
    if (strcmp(renamePara->initFileName, renamePara->newFileName) == 0) {
        DFILE_LOGI(TAG, "transId %u, the new fileName is the same as the original fileName", fileListTask->transId);
    }

    return NSTACKX_EOK;
}

typedef struct {
    DFileSession *dFileSession;
    uint16_t transId;
    DFileTransMsgType msgType;
    DFileTransErrorCode errorCode;
} RenameOneFileErrorCtx;

static void RenameOneFileNotifyErrorProgress(void *arg)
{
    RenameOneFileErrorCtx *ctx = arg;
    DFileSession *dFileSession = ctx->dFileSession;

    DFileTrans *dFileTrans = SearchDFileTransNode(&(dFileSession->dFileTransChain),
        ctx->transId);
    if (dFileTrans == NULL) {
        DFILE_LOGW(TAG, "trans is closed, no notify required");
        free(ctx);
        return;
    }
    dFileTrans->errorCode = ctx->errorCode;
    NotifyTransMsg(dFileTrans, ctx->msgType);

    free(ctx);
}

void RenameOneFileNotifyError(DFileSession *dFileSession, uint16_t transId, DFileTransMsgType msgType,
    DFileTransErrorCode errorCode)
{
    RenameOneFileErrorCtx *ctx = (RenameOneFileErrorCtx *)calloc(1, sizeof(RenameOneFileErrorCtx));
    if (ctx == NULL) {
        DFILE_LOGD(TAG, "calloc ctx failed");
        return;
    }
    ctx->dFileSession = dFileSession;
    ctx->transId = transId;
    ctx->msgType = msgType;
    ctx->errorCode = errorCode;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd, RenameOneFileNotifyErrorProgress, ctx) !=
        NSTACKX_EOK) {
        DFILE_LOGD(TAG, "post rename one file notice session progress event failed");
        free(ctx);
        return;
    }
}

static QueueNode *CreateQueueNode(const DFileSession *session, const uint8_t *frame, size_t length,
    const struct sockaddr_in *peerAddr, uint8_t socketIndex)
{
    QueueNode *queueNode = NULL;

    if (frame == NULL || length == 0 || length > session->maxFrameSize) {
        return NULL;
    }

    queueNode = calloc(1, sizeof(QueueNode));
    if (queueNode == NULL) {
        return NULL;
    }

    queueNode->frame = malloc(length);
    if (queueNode->frame == NULL) {
        free(queueNode);
        return NULL;
    }
    queueNode->length = length;
    queueNode->sendLen = 0;

    if (memcpy_s(queueNode->frame, length, frame, length) != EOK) {
        free(queueNode->frame);
        free(queueNode);
        return NULL;
    }
    if (peerAddr != NULL) {
        socklen_t addrLen = peerAddr->sin_family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);
        if (memcpy_s(&queueNode->peerAddr, addrLen, peerAddr, addrLen) != EOK) {
            free(queueNode->frame);
            free(queueNode);
            return NULL;
        }
    }
    queueNode->socketIndex = socketIndex;

    return queueNode;
}

void DestroyQueueNode(QueueNode *queueNode)
{
    if (queueNode != NULL) {
        free(queueNode->frame);
        free(queueNode);
    }
}

int32_t DFileWriteHandle(const uint8_t *frame, size_t len, void *context)
{
    PeerInfo *peerInfo = context;
    DFileSession *session = peerInfo->session;
    QueueNode *queueNode = NULL;
    uint8_t socketIndex = peerInfo->socketIndex;

    queueNode = CreateQueueNode(session, frame, len, &peerInfo->dstAddr, peerInfo->socketIndex);
    if (queueNode == NULL) {
        return NSTACKX_ENOMEM;
    }

    if (PthreadMutexLock(&session->outboundQueueLock[socketIndex]) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock failed");
        free(queueNode->frame);
        free(queueNode);
        return NSTACKX_EFAILED;
    }
    ListInsertTail(&session->outboundQueue[socketIndex], &queueNode->list);
    session->outboundQueueSize[socketIndex]++;
    if (PthreadMutexUnlock(&session->outboundQueueLock[socketIndex]) != 0) {
        /* Don't need to free node, as it's mount to outboundQueue */
        DFILE_LOGE(TAG, "pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    SemPost(&session->outboundQueueWait[peerInfo->socketIndex]);
    return (int32_t)len;
}

static int32_t DFileAddInboundQueue(DFileSession *session, const uint8_t *frame, size_t frameLength,
                                    struct sockaddr_in *peerAddr, uint8_t socketIndex)
{
    if (session->inboundQueueSize > MAX_RECVBUF_COUNT) {
        if (session->inboundQueueSize % MAX_NOMEM_PRINT == 0) {
            DFILE_LOGI(TAG, "no mem inboundQueueSize:%llu", session->inboundQueueSize);
        }
        if (CapsTcp(session)) {
            NotifyTransAddRetryNode(session, (DFileFrame *)frame, 0);
        }
        return NSTACKX_ENOMEM;
    }
    QueueNode *queueNode = CreateQueueNode(session, frame, frameLength, peerAddr, socketIndex);
    if (queueNode == NULL) {
        if (CapsTcp(session)) {
            NotifyTransAddRetryNode(session, (DFileFrame *)frame, 0);
        }
        return NSTACKX_ENOMEM;
    }

    if (PthreadMutexLock(&session->inboundQueueLock) != 0) {
        DestroyQueueNode(queueNode);
        return NSTACKX_EFAILED;
    }
    ListInsertTail(&session->inboundQueue, &queueNode->list);
    session->inboundQueueSize++;
    session->recvBlockNumDirect++;

    if (PthreadMutexUnlock(&session->inboundQueueLock) != 0) {
        /* queue node is pushed to list, don't need to destroy here. */
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t DFileSessionHandleReadBuffer(DFileSession *session, const uint8_t *buf, size_t bufLen,
                                     struct sockaddr_in *peerAddr, uint8_t socketIndex)
{
    DFileFrame *dFileFrame = NULL;
    if (DecodeDFileFrame(buf, bufLen, &dFileFrame) != NSTACKX_EOK) {
        /* discard packet with non-zero trans id during cancel stage */
        DFILE_LOGE(TAG, "drop malformed frame");
        return NSTACKX_EOK;
    }

    int32_t ret = DFileAddInboundQueue(session, buf, bufLen, peerAddr, socketIndex);
    if (ret == NSTACKX_ENOMEM) {
        return NSTACKX_EOK;
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "frame add in bound queue failed :%d", ret);
        return NSTACKX_EFAILED;
    }
    PostReadEventToMainLoop(session);
    DFileRecvCalculateRate(session, dFileFrame, peerAddr);
    return NSTACKX_EOK;
}

int32_t DFileSessionBufferEnqueue(DFileSession *session, const uint8_t *buf,
                                  size_t bufLen, struct sockaddr_in *peerAddr,
                                  DFileFrame **dFileFrame)
{
    if (DecodeDFileFrame(buf, bufLen, dFileFrame) != NSTACKX_EOK) {
        /* discard packet with non-zero trans id during cancel stage */
        if (!session->isMultiPathMtp) {
            DFILE_LOGE(TAG, "drop malformed frame");
        }
        *dFileFrame = NULL;
        return NSTACKX_EOK;
    }

    int32_t ret = DFileAddInboundQueue(session, buf, bufLen, peerAddr, 0);
    if (ret == NSTACKX_ENOMEM) {
        *dFileFrame = NULL; /* enqueue fail, discard */
        return NSTACKX_EOK;
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "frame add in bound queue failed :%d", ret);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

typedef struct {
    DFileSession *session;
    int32_t detailErrorCode;
} DFileSessionFatalEventCtx;

static void TerminateMainThreadFatalInner(void *arg)
{
    DFILE_LOGI(TAG, "TerminateMainThreadFatalInner start");
    DFileSessionFatalEventCtx *ctx = (DFileSessionFatalEventCtx *)arg;
    ctx->session->detailErrorCode = ctx->detailErrorCode;
    DFileSessionSetFatalFlag(ctx->session);
    free(ctx);
    DFILE_LOGI(TAG, "TerminateMainThreadFatalInner end");
}

void PostFatalEvent(DFileSession *session, int32_t errorCode)
{
    DFileSessionFatalEventCtx *ctx = (DFileSessionFatalEventCtx *)malloc(sizeof(DFileSessionFatalEventCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "malloc ctx failed");
        session->detailErrorCode = errorCode;
        DFileSessionSetFatalFlag(session);
        return;
    }

    ctx->session = session;
    ctx->detailErrorCode = errorCode;
    if (PostEvent(&session->eventNodeChain, session->epollfd, TerminateMainThreadFatalInner, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent TerminateMainThreadFatalInner failed");
        session->detailErrorCode = errorCode;
        DFileSessionSetFatalFlag(session);
        free(ctx);
        return;
    }
}

static void FileManagerMsgHandle(FileManagerMsgType msgType, int32_t errCode, void *context)
{
    DFileSession *session = context;
    if (msgType == FILE_MANAGER_INNER_ERROR) {
        DFILE_LOGE(TAG, "Session (%u) fatal error -- File Manager error: %d", session->sessionId, errCode);
        PostFatalEvent(session, NSTACKX_EFAILED);
    }

    if (msgType == FILE_MANAGER_IN_PROGRESS) {
        NotifySessionProgress(session);
    }
}

int32_t CreateFileManager(DFileSession *session, const uint8_t *key, uint32_t keyLen, uint8_t isSender,
    ConnectType connType)
{
    FileManagerMsgPara msgPara;
    if (session == NULL) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_EINVAL;
    }
    if (keyLen == 0) {
        DFILE_LOGI(TAG, "sock 0 use noencrypt");
    } else {
        DFILE_LOGI(TAG, "sock 0 use encrypt");
    }
    if (isSender && (connType != CONNECT_TYPE_P2P && connType != CONNECT_TYPE_WLAN)) {
        DFILE_LOGE(TAG, "connType for sender is illagal");
        return NSTACKX_EINVAL;
    }
    if (keyLen > 0) {
#if DFILE_SUPPORT_ENCRYPT
        if ((keyLen != AES_128_KEY_LENGTH && keyLen != CHACHA20_KEY_LENGTH) || key == NULL) {
            DFILE_LOGE(TAG, "error key or key len %d", keyLen);
            return NSTACKX_EFAILED;
        }
        if (!IsCryptoIncluded()) {
            DFILE_LOGE(TAG, "crypto is not opened");
            return NSTACKX_EFAILED;
        }
#else
        (void)key;
        DFILE_LOGE(TAG, "crypto is not supported");
        return NSTACKX_EFAILED;
#endif
    }
    msgPara.epollfd = session->epollfd;
    msgPara.eventNodeChain = &session->eventNodeChain;
    msgPara.msgReceiver = FileManagerMsgHandle;
    msgPara.context = session;
    session->fileManager = FileManagerCreate(isSender, &msgPara, key, keyLen, connType);
    if (session->fileManager == NULL) {
        DFILE_LOGE(TAG, "create filemanager failed");
        return NSTACKX_EFAILED;
    }
    if (keyLen > 0 && !session->isMultiPath) {
        session->internalCaps |= NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG;
    }
    return NSTACKX_EOK;
}

static void *DFileControlHandle(void *arg)
{
    SetThreadName(DFFILE_CONTROL_THREAD_NAME);
    DFileSession *session = arg;
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        DFileSenderControlHandle(session);
    } else {
        DFileReceiverControlHandle(session);
    }
    return NULL;
}

void TerminateMainThreadInner(void *arg)
{
    DFileSession *session = (DFileSession *)arg;
    DFileSessionSetTerminateFlag(session);
}

int32_t StartDFileThreadsInner(DFileSession *session)
{
    int ret = PthreadCreate(&(session->tid), NULL, DFileMainLoop, session);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create mainloop thread failed, ret %d", ret);
        goto L_ERR_MAIN_LOOP_THREAD;
    }

    if (CreateSenderThread(session) != NSTACKX_EOK) {
        goto L_ERR_SENDER_THREAD;
    }

    ret = PthreadCreate(&(session->receiverTid), NULL, DFileReceiverHandle, session);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create receiver thread failed, ret %d", ret);
        goto L_ERR_RECEIVER_THREAD;
    }

    ret = PthreadCreate(&(session->controlTid), NULL, DFileControlHandle, session);
    if (ret != 0) {
        DFILE_LOGE(TAG, "Create control thread failed, ret %d", ret);
        goto L_ERR_CONTROL_THREAD;
    }
    return NSTACKX_EOK;
L_ERR_CONTROL_THREAD:
    DFileSessionSetTerminateFlag(session);
    PthreadJoin(session->receiverTid, NULL);
    session->receiverTid = INVALID_TID;
L_ERR_RECEIVER_THREAD:
    DFileSessionSetTerminateFlag(session);
    PthreadJoin(session->senderTid[0], NULL);
    session->senderTid[0] = INVALID_TID;
    if (session->isMultiPath) {
        PthreadJoin(session->senderTid[1], NULL);
        session->senderTid[1] = INVALID_TID;
    }
    PostOutboundQueueWait(session);
L_ERR_SENDER_THREAD:
    DFileSessionSetTerminateFlag(session);
    if (PostEvent(&session->eventNodeChain, session->epollfd, TerminateMainThreadInner, session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post terminate thread failed");
    }
    PthreadJoin(session->tid, NULL);
    session->tid = INVALID_TID;
L_ERR_MAIN_LOOP_THREAD:
    return NSTACKX_EFAILED;
}

void FreeTransFileListInfo(FileListInfo *fileListInfo)
{
    free(fileListInfo->files);
    fileListInfo->files = NULL;
    if (fileListInfo->remotePath != NULL) {
        free(fileListInfo->remotePath);
        fileListInfo->remotePath = NULL;
    }
    free(fileListInfo);
    fileListInfo = NULL;
}

static int32_t RealPathFileName(const DFileSession *session, FileListInfo *fileListInfo)
{
    uint32_t i;
    int32_t ret = NSTACKX_EOK;
    for (i = 0; i < fileListInfo->fileNum; i++) {
        char *tmpFileName = fileListInfo->files[i];
        char *tmpFileNameRes = DFileRealPath(session, tmpFileName, NULL);
        if (tmpFileNameRes == NULL) {
            ret = NSTACKX_EFAILED;
            break;
        }
        fileListInfo->files[i] = tmpFileNameRes;
        free(tmpFileName);
    }
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "realpath failed");
    }
    return ret;
}

static void DFileSetTransFileList(DFileTrans *trans, FileListInfo *fileListInfo)
{
    trans->fileList->tarFlag = fileListInfo->tarFlag;
    trans->fileList->smallFlag = fileListInfo->smallFlag;
    trans->fileList->tarFile = fileListInfo->tarFile;
    trans->fileList->noSyncFlag = fileListInfo->noSyncFlag;
    trans->emptyFileNum = fileListInfo->emptyFileNum;
    if (trans->fileList->num == trans->emptyFileNum) {
        trans->allFileEmpty = true;
        DFILE_LOGI(TAG, "trans id %d all file empty", trans->transId);
    }
}

static int32_t DFileStartTransInner(DFileSession *session, FileListInfo *fileListInfo)
{
    uint16_t transId = session->lastDFileTransId + 1;
    if (transId == 0) { /* overflow */
        transId = 1;
    }

    PeerInfo *peerInfo = TransSelectPeerInfo(transId, session);
    DFileTrans *trans = CreateTrans(transId, session, peerInfo, NSTACKX_TRUE);
    if (trans == NULL) {
        DFILE_LOGE(TAG, "CreateTrans error");
        return NSTACKX_ENOMEM;
    }

    if (DFileTransSetMtu(trans, peerInfo->mtuInuse) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "set trans mtu failed");
    }
    if (RealPathFileName(session, fileListInfo) != NSTACKX_EOK) {
        DFileTransDestroy(trans, NSTACKX_TRUE);
        return NSTACKX_EFAILED;
    }
    int32_t ret = DFileTransSendFiles(trans, fileListInfo);
    if (ret != NSTACKX_EOK) {
        DFileTransDestroy(trans, NSTACKX_TRUE);
        DFILE_LOGE(TAG, "DFileTransSendFiles fail, error: %d", ret);
        return ret;
    }
    ret = DFileTransAddExtraInfo(trans, fileListInfo->pathType, fileListInfo->noticeFileNameType,
                                 fileListInfo->userData);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "DFileTransAddExtraInfo fail");
        DFileTransDestroy(trans, NSTACKX_TRUE);
        return NSTACKX_EFAILED;
    }
    DFileSetTransFileList(trans, fileListInfo);
    if (InitVtrans(trans, fileListInfo) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "InitVtrans fail");
        DFileTransDestroy(trans, NSTACKX_TRUE);
        return NSTACKX_ENOMEM;
    }

    fileListInfo->userData = NULL;
    ListInsertTail(&(session->dFileTransChain), &(trans->list));
    session->lastDFileTransId = transId;
    if (fileListInfo->smallFlag == NSTACKX_TRUE) {
        session->smallListProcessingCnt++;
    } else {
        session->fileListProcessingCnt++;
    }

    return NSTACKX_EOK;
}

int32_t DFileStartTrans(DFileSession *session, FileListInfo *fileListInfo)
{
    if (PthreadMutexLock(&session->transIdLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    int32_t ret = DFileStartTransInner(session, fileListInfo);
    if (PthreadMutexUnlock(&session->transIdLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t CheckDFileSessionNodeValid(const DFileSessionNode *node)
{
    if (node == NULL || node->session == NULL) {
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

void DestroyReceiverPipe(DFileSession *session)
{
    if (session->receiverPipe[PIPE_OUT] != INVALID_PIPE_DESC) {
        CloseDesc(session->receiverPipe[PIPE_OUT]);
        session->receiverPipe[PIPE_OUT] = INVALID_PIPE_DESC;
    }
    if (session->receiverPipe[PIPE_IN] != INVALID_PIPE_DESC) {
        CloseDesc(session->receiverPipe[PIPE_IN]);
        session->receiverPipe[PIPE_IN] = INVALID_PIPE_DESC;
    }
}

#define DFILE_POSE_EVENT_MAX_BLOCK_SECONDS 2
#define DFILE_POSE_EVENT_MAX_TIMEOUT_CNT 30

static int32_t BlockEvtWaitFinish(DFileSession *session)
{
    struct timespec expire;
    expire.tv_sec = DFILE_POSE_EVENT_MAX_BLOCK_SECONDS;
    expire.tv_nsec = 0;

    int ret;
    int cnt = 0;
    while (!session->closeFlag && cnt < DFILE_POSE_EVENT_MAX_TIMEOUT_CNT) {
        ret = SemTimedWait(&session->blockEvtSem, expire);
        if (ret == NSTACKX_EAGAIN) {
            if (GetErrno() == EINTR) {
                DFILE_LOGE(TAG, "SemTimeWait interrupt, try again");
                continue;
            } else if (GetErrno() == ETIMEDOUT) {
                DFILE_LOGE(TAG, "SemTimeWait timeout cnt:%d, DFileMainLoop epoll loop may abort", cnt++);
                continue;
            }
        }
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "SemTimeWait failed, errno %d", GetErrno());
        }
        break;
    }
    return ret;
}

void BlockEvtBreak(DFileSession *session)
{
    SemPost(&session->blockEvtSem);
}

bool IsNotNeedToRunBlockEvt(const DFileSession *session)
{
    if (session->closeFlag) {
        DFILE_LOGE(TAG, "session close, not need to run block event");
        return true;
    }
    return false;
}

int32_t PostEventBlock(DFileSession *session, EventHandle handle, void *arg)
{
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)calloc(1U, sizeof(struct PostEvtBlockArg));
    if (blockEvtArg == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        return NSTACKX_EFAILED;
    }
    blockEvtArg->arg = arg;
    blockEvtArg->session = session;
    if (PostEvent(&session->eventNodeChain, session->epollfd, handle, blockEvtArg) != NSTACKX_EOK) {
        free(blockEvtArg);
        DFILE_LOGE(TAG, "PostEvent failed");
        return NSTACKX_EFAILED;
    }

    return BlockEvtWaitFinish(session);
}

int32_t GetSessionClearPolicy(DFileSession *session)
{
    return (int32_t)session->clearPolicy;
}

uint8_t GetSessionIsMultiPathMtp(DFileSession *session)
{
    return session->isMultiPathMtp;
}

#ifdef BUILD_FOR_WINDOWS
wchar_t *UTF8ToUnicode(const char *str)
{
    if (str == NULL || strlen(str) == 0) {
        DFILE_LOGE(TAG, "invalid input");
        return NULL;
    }
    int len;
    len = MultiByteToWideChar(CP_UTF8, 0, str, -1, NULL, 0);
    wchar_t *result = (wchar_t *)calloc(1, len * sizeof(wchar_t));

    if (result != NULL) {
        MultiByteToWideChar(CP_UTF8, 0, str, -1, result, len);
    }

    return result;
}

uint8_t IsAccessiblePath(const DFileSession *session, const char *pathName, int32_t mode, uint32_t fileType)
{
    (void)session;
    (void)fileType;
    if (pathName == NULL) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_FALSE;
    }

    if (DFileAccess(pathName, F_OK) != 0) {
        DFILE_LOGE(TAG, "path does not exist");
        return NSTACKX_FALSE;
    }

    if (DFileAccess(pathName, mode) != 0) {
        DFILE_LOGE(TAG, "authority of mode %d is not permitted", mode);
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

int32_t CheckAccessibleAndGetFileSize(DFileSession *session, const char *dir, uint64_t *size, int32_t mode)
{
    (void)session;
    if (dir == NULL || size == NULL) {
        DFILE_LOGE(TAG, "Invalid dir or size");
        return NSTACKX_EINVAL;
    }
    wchar_t *wPath = UTF8ToUnicode(dir);

    if (wPath == NULL) {
        return NSTACKX_EINVAL;
    }
    HANDLE fileHandle = CreateFileW(wPath, FILE_READ_ATTRIBUTES, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, 0);
    if (fileHandle == INVALID_HANDLE_VALUE) {
        DFILE_LOGE(TAG, "CreateFile failed errno: %d", GetErrno());
        free(wPath);
        return NSTACKX_EFAILED;
    }
    LARGE_INTEGER fSize;
    if (GetFileSizeEx(fileHandle, &fSize) == 0) {
        DFILE_LOGE(TAG, "GetFileSize failed");
        CloseHandle(fileHandle);
        free(wPath);
        return NSTACKX_EFAILED;
    }
    CloseHandle(fileHandle);
    free(wPath);
    if (CheckOpenAndCloseFdFunc(session)) {
        *size = (uint64_t)fSize.QuadPart;
        return NSTACKX_EOK;
    }

    if (DFileAccess(dir, F_OK) != 0) {
        DFILE_LOGE(TAG, "path does not exist");
        return NSTACKX_EFAILED;
    }

    if (DFileAccess(dir, mode) != 0) {
        DFILE_LOGE(TAG, "authority of mode %d is not permitted", mode);
        return NSTACKX_EFAILED;
    }
    *size = (uint64_t)fSize.QuadPart;
    return NSTACKX_EOK;
}

int32_t GetTargetFileSize(const DFileSession *session, const char *dir, uint64_t *size)
{
    (void)session;
    if (dir == NULL || size == NULL) {
        DFILE_LOGE(TAG, "Invalid dir or size");
        return NSTACKX_EINVAL;
    }
    wchar_t *wPath = UTF8ToUnicode(dir);

    if (wPath == NULL) {
        return NSTACKX_EINVAL;
    }
    HANDLE fileHandle = CreateFileW(wPath, FILE_READ_ATTRIBUTES, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, 0);
    if (fileHandle == INVALID_HANDLE_VALUE) {
        DFILE_LOGE(TAG, "CreateFile failed errno: %d", GetErrno());
        free(wPath);
        return NSTACKX_EFAILED;
    }
    LARGE_INTEGER fSize;
    if (GetFileSizeEx(fileHandle, &fSize) == 0) {
        DFILE_LOGE(TAG, "GetFileSize failed");
        CloseHandle(fileHandle);
        free(wPath);
        return NSTACKX_EFAILED;
    }
    CloseHandle(fileHandle);
    free(wPath);
    *size = (uint64_t)fSize.QuadPart;
    return NSTACKX_EOK;
}

#else
int32_t CheckAccessibleAndGetFileSize(DFileSession *session, const char *dir, uint64_t *size, int32_t mode)
{
    struct stat statbuf;
    int fd = NSTACKX_INVALID_FD;
    int ret;
    int closeret;

    if (dir == NULL || size == NULL) {
        DFILE_LOGE(TAG, "Invalid dir or size");
        return NSTACKX_EINVAL;
    }
    if (CheckOpenAndCloseFdFunc(session)) {
        fd = DFileOpenFd(session, dir, O_RDONLY, 0, 1);
        if (fd == NSTACKX_INVALID_FD) {
            DFILE_LOGE(TAG, "openfd error: %d", GetErrno());
            return NSTACKX_EFAILED;
        }
        ret = fstat(fd, &statbuf);
        closeret = DFileCloseFd(session, fd);
        if (ret == -1 || closeret != 0) {
            DFILE_LOGE(TAG, "get fd:%d stat error: %d", fd, GetErrno());
            return NSTACKX_EFAILED;
        }
    } else if (DFileStat(dir, &statbuf) != 0 || statbuf.st_size < 0) {
        DFILE_LOGE(TAG, "stat error: %d", GetErrno());
        return NSTACKX_EFAILED;
    }

    *size = (uint64_t)statbuf.st_size;
    return NSTACKX_EOK;
}

int32_t GetTargetFileSize(DFileSession *session, const char *dir, uint64_t *size)
{
    struct stat statbuf;
    int fd = NSTACKX_INVALID_FD;
    int ret;
    int closeret;

    if (dir == NULL || size == NULL) {
        DFILE_LOGE(TAG, "Invalid dir or size");
        return NSTACKX_EINVAL;
    }
    if (CheckOpenAndCloseFdFunc(session)) {
        fd = DFileOpenFd(session, dir, O_RDONLY, 0, 1);
        if (fd == NSTACKX_INVALID_FD) {
            DFILE_LOGE(TAG, "openfd error: %d", GetErrno());
            return NSTACKX_EFAILED;
        }
        if (!session->isMultiPathMtp) {
            DFILE_LOGI(TAG, "open fd:%d", fd);
        }
        ret = fstat(fd, &statbuf);
        closeret = DFileCloseFd(session, fd);
        if (ret == -1 || closeret != 0) {
            DFILE_LOGE(TAG, "get fd:%d stat error: %d", fd, GetErrno());
            return NSTACKX_EFAILED;
        }
    } else if (DFileStat(dir, &statbuf) != 0 || statbuf.st_size < 0) {
        DFILE_LOGE(TAG, "stat error: %d", GetErrno());
        return NSTACKX_EFAILED;
    }

    *size = (uint64_t)statbuf.st_size;
    return NSTACKX_EOK;
}

uint8_t IsAccessiblePath(DFileSession *session, const char *pathName, int32_t mode, uint32_t fileType)
{
    struct stat statbuf;
    int fd = NSTACKX_INVALID_FD;
    int ret;
    int closeret;

    if (pathName == NULL) {
        DFILE_LOGE(TAG, "invalid input");
        return NSTACKX_FALSE;
    }
    if (CheckOpenAndCloseFdFunc(session)) {
        fd = DFileOpenFd(session, pathName, O_RDONLY, 0, 1);
        if (fd == NSTACKX_INVALID_FD) {
            DFILE_LOGE(TAG, "openfd error: %d", GetErrno());
            return NSTACKX_FALSE;
        }
        if (!session->isMultiPathMtp) {
            DFILE_LOGI(TAG, "open fd:%d", fd);
        }
        ret = fstat(fd, &statbuf);
        closeret = DFileCloseFd(session, fd);
        if (ret == -1 || closeret != 0) {
            DFILE_LOGE(TAG, "get fd:%d stat error: %d", fd, GetErrno());
            return NSTACKX_FALSE;
        }
    } else if (DFileStat(pathName, &statbuf) != 0) {
        DFILE_LOGE(TAG, "can't get file stat.error: %d", GetErrno());
        return NSTACKX_FALSE;
    }
    if (((statbuf.st_mode) & S_IFMT) != fileType) {
        DFILE_LOGE(TAG, "this path name type is %u, not target file type", ((statbuf.st_mode) & S_IFMT));
        return NSTACKX_FALSE;
    }
    if (CheckOpenAndCloseFdFunc(session)) {
        return NSTACKX_TRUE;
    }

    if (DFileAccess(pathName, F_OK) != 0) {
        DFILE_LOGE(TAG, "path does not exist");
        return NSTACKX_FALSE;
    }

    if (DFileAccess(pathName, mode) != 0) {
        DFILE_LOGE(TAG, "authority of mode %d is not permitted", mode);
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}
#endif