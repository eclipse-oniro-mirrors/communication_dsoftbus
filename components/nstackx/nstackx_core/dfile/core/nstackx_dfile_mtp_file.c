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
#include "nstackx_dfile_mtp_file.h"
#include "nstackx_dfile_mtp_util.h"
#include "securec.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "nstackx_file_list.h"
#include "nstackx_dfile_session.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_mtp_dpa.h"

#define TAG "nStackXDFileMTPFile"
#define DFILE_MTP_FILE_THREAD_NAME "dfile_mtp_file"

static void WaitMtpFileTask(const MtpFileTask *mtpFileTask, MtpSession *session)
{
    if (mtpFileTask == NULL && session->mtpFileTaskQueueSize == 0) {
        SemWait(&session->mtpFileTaskQueueWait);
    }
}

static int32_t PopFrontMtpFileTaskQueue(MtpSession *session, MtpFileTask **curMtpFileTask)
{
    if (PthreadMutexLock(&session->mtpFileTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        return NSTACKX_EFAILED;
    }
    if (session->mtpFileTaskQueueSize > 0) {
        *curMtpFileTask = (MtpFileTask *)ListPopFront(&session->mtpFileTaskQueue);
        session->mtpFileTaskQueueSize--;
    }
    if (PthreadMutexUnlock(&session->mtpFileTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t WriteMtpFileCtxToPipe(MtpSession *mtpSession, MtpFileCtx *curMtpFileCtx)
{
    int32_t ret;
    uint8_t *fileOffset = (uint8_t *)curMtpFileCtx;
    int length = sizeof(MtpFileCtx);
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        ret = write(mtpSession->mtpFileFdPipe[PIPE_IN], fileOffset, (size_t)length);
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "write mtp file ctx failed, ret:%d errno:%d", ret, errno);
            return ret;
        }
        if (ret != length) {
            fileOffset = fileOffset + ret;
            length = length - ret;
            continue;
        }
        return NSTACKX_EOK;
    }
    return NSTACKX_EFAILED;
}

static int32_t RecordUnclearedMtpFileCtx(MtpFileCtx *ctx, List *unclearedList)
{
    MtpFileCtx *recordCtx = (MtpFileCtx *)calloc(1, sizeof(MtpFileCtx));
    if (recordCtx == NULL) {
        DFILE_LOGE(TAG, "malloc record mtp file ctx failed");
        goto L_ERR_RECORD_MTP_FILE_CTX;
    }

    recordCtx->fd = ctx->fd;
    recordCtx->specState = ctx->specState;
    recordCtx->status = ctx->status;
    recordCtx->realFileName = strdup(ctx->realFileName);
    recordCtx->mtpFileId = ctx->mtpFileId;
    recordCtx->dFileTrans = ctx->dFileTrans;
    recordCtx->toDelIfExist = ctx->toDelIfExist;
    (void)memcpy_s(&recordCtx->fileListEntry, sizeof(FileListEntry), &ctx->fileListEntry, sizeof(FileListEntry));
    if (recordCtx->realFileName == NULL) {
        DFILE_LOGE(TAG, "strdup real file name failed");
        free(recordCtx);
        goto L_ERR_RECORD_MTP_FILE_CTX;
    }
    ListInsertTail(unclearedList, &recordCtx->node);
    NSTACKX_ATOM_FETCH_INC(&recordCtx->dFileTrans->refCnt);
    return NSTACKX_EOK;

L_ERR_RECORD_MTP_FILE_CTX:
    if (ctx->specState == DFILE_SPEC_STATE_ISDIR) {
        DFileClearReceivedDir(ctx->realFileName, ctx->status);
    } else {
        (void)DFileCloseFd(ctx->dFileTrans->session, ctx->fd);
        ctx->fd = NSTACKX_INVALID_FD;
    }
    return NSTACKX_ENOMEM;
}

static int32_t ProcessMtpFileTaskCreateDir(MtpFileTask *mtpFileTask, MtpFileCtx *curMtpFileCtx)
{
    if (mtpFileTask->mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        int32_t ret = DFileCreateReceivedDir(curMtpFileCtx->realFileName, &curMtpFileCtx->status);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "write mintp file ctx failed!");
            return ret;
        }
        FileListSetFileReceiveSuccess(curMtpFileCtx->dFileTrans->fileList, curMtpFileCtx->fileListEntry.fileId);
    } else {
        curMtpFileCtx->status = DFILE_CREATE_DIR_DO_NOTHING;
    }
    return NSTACKX_EOK;
}

static char* CopyRealFileName(const char *relPath, char *relPathRes)
{
    char *buf = relPathRes;

    if (buf == NULL) {
        buf = malloc(sizeof(char) * PATH_MAX);
        if (buf == NULL) {
            return NULL;
        }
    }

    if (strcpy_s(buf, sizeof(char) * PATH_MAX, relPath) != EOK) {
        DFILE_LOGI(TAG, "relative path copy failed");
        if (relPathRes == NULL) {
            free(buf);
        }
        return NULL;
    }
    return buf;
}

static char *GetRealFileName(MtpSession *mtpSession, DFileTrans *dFileTrans, uint32_t i)
{
    char *realFileName = NULL;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        realFileName = CopyRealFileName(dFileTrans->fileList->list[i].fullFileName, NULL);
        if (realFileName == NULL) {
            DFILE_LOGE(TAG, "can't get canonicalized absolute pathname, error(%d)", errno);
            return NULL;
        }
    } else {
        char *path = GetStoragePathByType(dFileTrans->fileManager, dFileTrans->fileList->pathType);
        if (path == NULL) {
            DFILE_LOGE(TAG, "get storage path by type error");
            return NULL;
        }
        realFileName = GetFullFilePath(path, dFileTrans->fileList->list[i].fileName);
        if (realFileName == NULL) {
            DFILE_LOGE(TAG, "get full file path failed");
            return NULL;
        }
        if (TestAndCreateDirectory(mtpSession->dFileSession, realFileName) != NSTACKX_EOK) {
            free(realFileName);
            DFILE_LOGE(TAG, "create directory failed");
            return NULL;
        }
    }
    return realFileName;
}

static int32_t ProduceNewFileName(MtpFileTask *mtpFileTask, MtpFileCtx *curMtpFileCtx, uint32_t fileIndex)
{
    free(curMtpFileCtx->realFileName);
    curMtpFileCtx->realFileName =
        GetRealFileName(mtpFileTask->mtpSession, curMtpFileCtx->dFileTrans, fileIndex);
    if (curMtpFileCtx->realFileName == NULL) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpRenameOneFileIfExisting(
    DFileTrans *dFileTrans, bool *isFileNeedRename, uint32_t fileIndex, DFileRenamePara *renamePara)
{
    FileListTask fileListTask;
    fileListTask.pathType = dFileTrans->fileList->pathType;
    fileListTask.transId = dFileTrans->transId;
    fileListTask.vtransFlag = NSTACKX_FALSE;
    fileListTask.onRenameFile = dFileTrans->onRenameFile;
    return RenameOneFileIfExisting(dFileTrans->session, dFileTrans->fileList->list[fileIndex].fileName,
        isFileNeedRename, &fileListTask, renamePara);
}

static int32_t ProcessMtpFileTaskOpenFile(MtpFileTask *mtpFileTask, MtpFileCtx *curMtpFileCtx, uint32_t fileIndex)
{
    int32_t ret = NSTACKX_EOK;
    DFileSession *session = curMtpFileCtx->dFileTrans->session;
    if (curMtpFileCtx->fd != NSTACKX_INVALID_FD) {
        goto CHECK_FD;
    }
    if (mtpFileTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        curMtpFileCtx->fd = DFileOpenFd(session, curMtpFileCtx->realFileName, O_RDONLY, 0, 1);
        goto CHECK_FD;
    }
    bool isFileNeedRename;
    DFileTrans *dFileTrans = curMtpFileCtx->dFileTrans;
    int32_t flags = O_RDWR | O_CREAT | (curMtpFileCtx->dFileTrans->fileList->vtransFlag ? 0 : O_TRUNC);
    DFileRenamePara renamePara;
    (void)memset_s(&renamePara, sizeof(DFileRenamePara), 0, sizeof(DFileRenamePara));
    ret = MtpRenameOneFileIfExisting(dFileTrans, &isFileNeedRename, fileIndex, &renamePara);
    if (ret != NSTACKX_EOK) {
        DFileTransErrorCode errorCode = (ret == NSTACKX_EEXIST) ? DFILE_TRANS_FILE_EXIST : DFILE_TRANS_FILE_RENAME_FAIL;
        mtpFileTask->mtpSession->receiverStatus = MTP_RECEIVER_STATUS_FAILED;
        RenameOneFileNotifyError(session, dFileTrans->transId, DFILE_TRANS_MSG_FILE_RECEIVE_FAIL, errorCode);
        return ret;
    }
    if (isFileNeedRename &&
        (FileListRenameFile(dFileTrans->fileList, fileIndex + 1, renamePara.newFileName) != NSTACKX_EOK ||
            ProduceNewFileName(mtpFileTask, curMtpFileCtx, fileIndex) != NSTACKX_EOK)) {
        DFILE_LOGE(TAG, "transId %u FileListRenameFile failed", dFileTrans->transId);
        return NSTACKX_EFAILED;
    }
    curMtpFileCtx->fd = DFileOpenFd(session, curMtpFileCtx->realFileName, flags, S_IRUSR | S_IWUSR, 0);
    curMtpFileCtx->toDelIfExist = curMtpFileCtx->fd >= 0;
CHECK_FD:
    if (curMtpFileCtx->fd < 0) {
        if (CheckOpenAndCloseFdFunc(session)) {
            DFILE_LOGE(TAG, "open file failed, errno:%d", errno);
            return NSTACKX_EFAILED;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        DFILE_LOGE(TAG, "open file failed, ret:%d errno:%d", ret, errno);
        return ret;
    }
    return ret;
}

static int32_t ProcessMtpFileTaskOpenInner(MtpFileTask *mtpFileTask, MtpFileCtx *curMtpFileCtx, uint32_t fileIndex)
{
    int32_t ret;
    if (curMtpFileCtx->specState == DFILE_SPEC_STATE_ISDIR) {
        ret = ProcessMtpFileTaskCreateDir(mtpFileTask, curMtpFileCtx);
    } else {
        ret = ProcessMtpFileTaskOpenFile(mtpFileTask, curMtpFileCtx, fileIndex);
    }
    return ret;
}

bool MatchFileSuffixStrict(const char *filepath, const char *suffix)
{
    if (!filepath || !suffix || suffix[0] != '.') {
        return NSTACKX_FALSE;
    }
    size_t pathLen = strlen(filepath);
    size_t suffixLen = strlen(suffix);
    if (pathLen < suffixLen) {
        return NSTACKX_FALSE;
    }
    return strcmp(filepath + pathLen - suffixLen, suffix) == 0;
}

static bool CheckFileNotUseUring(const char *filepath)
{
    if (MatchFileSuffixStrict(filepath, ".hap") ||
        MatchFileSuffixStrict(filepath, ".hsp") ||
        MatchFileSuffixStrict(filepath, ".so") ||
        MatchFileSuffixStrict(filepath, ".abc")) {
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

static int32_t ProcessMtpFileTaskOpen(MtpFileTask *mtpFileTask, List *unclearedList)
{
    uint32_t fileNum = mtpFileTask->num;
    MtpFileCtx *curMtpFileCtx = NULL;
    int32_t ret = NSTACKX_EFAILED;
    if (mtpFileTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT && mtpFileTask->emptyFileNum == fileNum) {
        DFILE_LOGI(TAG, "all empty file, jump, filenum %d", fileNum);
        return NSTACKX_EOK;
    }
    DFILE_LOGI(TAG, "open fd start");
    for (uint32_t i = 0; i < fileNum; i++) {
        if (MtpSessionCheckCloseFlag(mtpFileTask->mtpSession)) {
            return NSTACKX_EFAILED;
        }
        curMtpFileCtx = &mtpFileTask->mtpFileCtxArray[i];
        if (curMtpFileCtx->fileListEntry.flags & NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL) {
            goto WRITE_TO_PIPE;
        }
        curMtpFileCtx->transId = curMtpFileCtx->dFileTrans->transId;
        ret = ProcessMtpFileTaskOpenInner(mtpFileTask, curMtpFileCtx, i);
        if (ret != NSTACKX_EOK) {
            return ret;
        }

        ret = RecordUnclearedMtpFileCtx(curMtpFileCtx, unclearedList);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "record uncleared mtp file ctx failed");
            return ret;
        }
        if ((i <= OPENFD_PRINT_MAX && i % OPENFD_INTERVAL == 0) || (i == fileNum - 1)) {
            DFILE_LOGI(TAG, "open index: %d, fd: %d", i, curMtpFileCtx->fd);
        }
WRITE_TO_PIPE:
        if (!mtpFileTask->mtpSession->dFileSession->notUseIoUring &&
            mtpFileTask->mtpSession->dFileSession->isMultiPathMtp &&
            (CheckFileNotUseUring(curMtpFileCtx->realFileName) ||
            curMtpFileCtx->fileListEntry.fileSize >= NO_USE_IO_URING_FILESIZE)) {
            curMtpFileCtx->notUseIoUring = NSTACKX_TRUE;
        }
        ret = WriteMtpFileCtxToPipe(mtpFileTask->mtpSession, curMtpFileCtx);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "write mintp file ctx failed!");
            return ret;
        }
    }
    return NSTACKX_EOK;
}

void PostDFileTransDestroy(void *arg)
{
    DFileTrans *dFileTrans = (DFileTrans *)arg;
    DFileTransDestroy(dFileTrans, NSTACKX_FALSE);
}

static void DestroyRecordedMtpFileCtx(MtpFileCtx *ctx)
{
    if (ctx->specState != DFILE_SPEC_STATE_ISDIR) {
        (void)DFileCloseFd(ctx->dFileTrans->session, ctx->fd);
        ctx->fd = NSTACKX_INVALID_FD;
    }
    DFileSession *session = ctx->dFileTrans->session;
    if (NSTACKX_ATOM_FETCH_DEC(&ctx->dFileTrans->refCnt) <= 1) {
        if (PostEvent(&session->eventNodeChain, session->epollfd, PostDFileTransDestroy, ctx->dFileTrans)
                != NSTACKX_EOK) {
            DFileTransDestroy(ctx->dFileTrans, NSTACKX_FALSE);
        }
    }
    free(ctx->realFileName);
    ctx->realFileName = NULL;
    free(ctx);
}

static void RemoveAllFiles(MtpFileCtx *ctx)
{
    if (ctx->specState == DFILE_SPEC_STATE_ISDIR) {
        DFileClearReceivedDir(ctx->realFileName, ctx->status);
    } else {
        if (ctx->toDelIfExist && DFileRemove((DFileSession *)ctx->dFileTrans->session, ctx->realFileName) != 0) {
            DFILE_LOGW(TAG, "remove existing file failed, error(%d)", errno);
        }
    }
}

static void RemoveNotStartFiles(MtpFileCtx *ctx, DFileFileStat state)
{
    if (ctx->specState == DFILE_SPEC_STATE_ISDIR) {
        return;
    }
    if (state == FILE_STAT_NOT_START && ctx->toDelIfExist &&
        DFileRemove((DFileSession *)ctx->dFileTrans->session, ctx->realFileName) != 0) {
        DFILE_LOGW(TAG, "remove not complete file failed, error(%d)", errno);
    }
}

static void RemoveIncompleteFiles(MtpFileCtx *ctx, DFileFileStat state)
{
    if (ctx->specState == DFILE_SPEC_STATE_ISDIR) {
        return;
    }
    if (state != FILE_STAT_COMPLETE && ctx->toDelIfExist &&
        DFileRemove((DFileSession *)ctx->dFileTrans->session, ctx->realFileName) != 0) {
        DFILE_LOGW(TAG, "remove not complete file failed, error(%d)", errno);
    }
}

static void CleanUnclearedListInner(DFileOptValueClearPolicy policy, MtpFileCtx *ctx)
{
    DFileFileStat state = GetFileState(ctx->dFileTrans->fileList, ctx->fileListEntry.fileId);
    if (policy == CLEAR_POLICY_NOTHING) {
        RemoveNotStartFiles(ctx, state);
    } else if (policy == CLEAR_POLICY_ALL) {
        RemoveAllFiles(ctx);
    } else {
        RemoveIncompleteFiles(ctx, state);
    }
}

static void CleanUnclearedList(MtpSessionType sessionType, DFileOptValueClearPolicy policy, List *unclearedList)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, unclearedList) {
        MtpFileCtx *ctx = (MtpFileCtx *)pos;
        if (sessionType == MTP_SESSION_TYPE_SERVER) {
            CleanUnclearedListInner(policy, ctx);
        }
        ListRemoveNode(&ctx->node);
        DestroyRecordedMtpFileCtx(ctx);
    }
}

static void CleanRecordedMtpFileCtx(MtpSession *mtpSession, MtpFileCtx *curMtpFileCtx, List *unclearedList)
{
    List *tmp = NULL;
    List *pos = NULL;
    DFileOptValueClearPolicy policy = mtpSession->dFileSession->clearPolicy;
    MtpSessionType sessionType = mtpSession->sessionType;
    LIST_FOR_EACH_SAFE(pos, tmp, unclearedList) {
        MtpFileCtx *ctx = (MtpFileCtx *)pos;
        if (curMtpFileCtx->mtpFileId != ctx->mtpFileId) {
            continue;
        }
        if (curMtpFileCtx->fd != ctx->fd) {
            DFILE_LOGW(TAG, "the file fd not match mtp file id");
        }
        if (sessionType == MTP_SESSION_TYPE_SERVER && policy != CLEAR_POLICY_ALL) {
            CleanUnclearedListInner(policy, ctx);
        }
        ListRemoveNode(&ctx->node);
        DestroyRecordedMtpFileCtx(ctx);
        break;
    }
}

static int32_t ProcessMtpFileTaskClose(MtpFileTask *mtpFileTask, List *unclearedList)
{
    uint32_t fileNum = mtpFileTask->num;
    MtpFileCtx *curMtpFileCtx = NULL;
    DFILE_LOGI(TAG, "close task start fileNum: %u", fileNum);
    for (uint32_t i = 0; i < fileNum; i++) {
        curMtpFileCtx = &mtpFileTask->mtpFileCtxArray[i];
        CleanRecordedMtpFileCtx(mtpFileTask->mtpSession, curMtpFileCtx, unclearedList);
    }
    DFILE_LOGI(TAG, "close task end");

    return NSTACKX_EOK;
}

static int32_t ProcessMtpFileTask(MtpFileTask *mtpFileTask, List *unclearedList)
{
    if (mtpFileTask->taskType == MTP_FILE_TASK_TYPE_OPEN) {
        return ProcessMtpFileTaskOpen(mtpFileTask, unclearedList);
    } else {
        return ProcessMtpFileTaskClose(mtpFileTask, unclearedList);
    }
}

void *DFileMtpFileHandle(void *arg)
{
    SetThreadName(DFILE_MTP_FILE_THREAD_NAME);
    MtpFileTask *mtpFileTask = NULL;
    MtpSession *mtpSession = arg;
    MtpThreadSetSigusr2();
    int32_t ret = NSTACKX_EAGAIN;
    List unclearedList;
    ListInitHead(&unclearedList);
    while (!mtpSession->closeFlag) {
        WaitMtpFileTask(mtpFileTask, mtpSession);
        if (mtpSession->closeFlag) {
            break;
        }

        if (mtpFileTask == NULL) {
            ret = PopFrontMtpFileTaskQueue(mtpSession, &mtpFileTask);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "pop front mtp file task failed");
                break;
            }
        }
        if (mtpFileTask == NULL) {
            DFILE_LOGD(TAG, "no task now");
            continue;
        }

        ret = ProcessMtpFileTask(mtpFileTask, &unclearedList);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "process mtp file task failed");
            DestroyMtpFileTask(mtpFileTask);
            break;
        }

        DestroyMtpFileTask(mtpFileTask);
        mtpFileTask = NULL;
    }
    if (ret < 0 && ret != NSTACKX_EAGAIN) {
        PostFatalEvent(mtpSession->dFileSession, ret);
    }
    SemWait(&mtpSession->mtpFileThreadExitWait);
    CleanUnclearedList(mtpSession->sessionType, mtpSession->dFileSession->clearPolicy, &unclearedList);
    return NULL;
}

void DestroyMtpFileTask(MtpFileTask *mtpFileTask)
{
    if (mtpFileTask == NULL) {
        return;
    }
    if (mtpFileTask->mtpFileCtxArray == NULL) {
        free(mtpFileTask);
        return;
    }
    if (mtpFileTask->taskType == MTP_FILE_TASK_TYPE_OPEN) {
        for (uint32_t i = 0; i < mtpFileTask->num; i++) {
            free(mtpFileTask->mtpFileCtxArray[i].realFileName);
            mtpFileTask->mtpFileCtxArray[i].realFileName = NULL;
            free(mtpFileTask->mtpFileCtxArray[i].blockBitmap);
            mtpFileTask->mtpFileCtxArray[i].blockBitmap = NULL;
        }
    }
    free(mtpFileTask->mtpFileCtxArray);
    mtpFileTask->mtpFileCtxArray = NULL;
    free(mtpFileTask);
}

static int32_t GetFileIno(DFileSession *session, const char *path, uint64_t *ino)
{
    struct stat statbuf;
    int fd = NSTACKX_INVALID_FD;
    int ret;
    int closeret;

    if (path == NULL || ino == NULL) {
        DFILE_LOGE(TAG, "Invalid path or size");
        return NSTACKX_EINVAL;
    }

    fd = DFileOpenFd(session, path, O_RDONLY, 0, 1);
    if (fd == NSTACKX_INVALID_FD) {
        DFILE_LOGE(TAG, "openfd error: %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "open fd:%d", fd);
    ret = fstat(fd, &statbuf);
    if (ret == -1) {
        DFILE_LOGE(TAG, "get fd:%d stat error: %d", fd, GetErrno());
        (void)DFileCloseFd(session, fd);
        return NSTACKX_EFAILED;
    }
    closeret = DFileCloseFd(session, fd);
    if (closeret != 0) {
        DFILE_LOGE(TAG, "close fd:%d error: %d", fd, GetErrno());
        return NSTACKX_EFAILED;
    }

    *ino = (uint64_t)statbuf.st_ino;
    return NSTACKX_EOK;
}

static int32_t CheckSkipOpenFail(MtpSession *mtpSession, DFileTrans *dFileTrans, MtpFileCtx *curMtpFileCtx, uint32_t i)
{
    // only support skip error file on client singlepath, clear policy nothing or not complete
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER || (bool)mtpSession->dFileSession->isMultiPath ||
        (bool)mtpSession->dFileSession->isMultiPathMtp || mtpSession->dFileSession->clearPolicy == CLEAR_POLICY_ALL) {
        return NSTACKX_EFAILED;
    }
    curMtpFileCtx->fileListEntry.flags |= NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL;
    dFileTrans->fileList->list[i].flags |= NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL;
    curMtpFileCtx->fileListEntry.specState = DFILE_SPEC_STATE_OPEN_FAIL;
    dFileTrans->fileList->list[i].specState = DFILE_SPEC_STATE_OPEN_FAIL;
    DFILE_LOGE(TAG, "file %u get real filename failed", i + 1);
    return NSTACKX_EOK;
}

static MtpFileTask *CreateMtpFileBaseTask(MtpSession *mtpSession, DFileTrans *dFileTrans, MtpFileTaskType taskType)
{
    MtpFileTask *mtpFileTask = calloc(1, sizeof(MtpFileTask));
    if (mtpFileTask == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        goto L_ERR_CALLOC_MTP_FILE_TASK;
    }

    mtpFileTask->mtpSession = mtpSession;
    mtpFileTask->taskType = taskType;
    if (dFileTrans->fileList->num == 0) {
        DFILE_LOGE(TAG, "file num is 0");
        goto L_ERR_CREATE_MTP_FILE_TASK;
    }
    mtpFileTask->num = dFileTrans->fileList->num;
    mtpFileTask->emptyFileNum = dFileTrans->emptyFileNum;
    DFILE_LOGI(TAG, "emptyfile num is %d", mtpFileTask->emptyFileNum);
    mtpFileTask->mtpFileCtxArray = calloc(mtpFileTask->num, sizeof(MtpFileCtx));
    if (mtpFileTask->mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "mtp file ctx array calloc failed");
        goto L_ERR_CREATE_MTP_FILE_TASK;
    }
    MtpFileCtx *curMtpFileCtx = NULL;
    for (uint32_t i = 0; i < mtpFileTask->num; i++) {
        curMtpFileCtx = &mtpFileTask->mtpFileCtxArray[i];
        if (taskType == MTP_FILE_TASK_TYPE_OPEN) {
            (void)memcpy_s(&curMtpFileCtx->fileListEntry, sizeof(FileListEntry),
                &dFileTrans->fileList->list[i], sizeof(FileListEntry));
            curMtpFileCtx->realFileName = GetRealFileName(mtpSession, dFileTrans, i);
            if (curMtpFileCtx->realFileName == NULL) {
                if (CheckSkipOpenFail(mtpSession, dFileTrans, curMtpFileCtx, i) != NSTACKX_EOK) {
                    dFileTrans->errorCode = DFILE_TRANS_FILE_SEND_TASK_ERROR;
                    goto L_ERR_CREATE_MTP_FILE_TASK;
                }
            } else if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT && mtpSession->dFileSession != NULL &&
                mtpSession->dFileSession->toUseMcast) {
                (void)GetFileIno(mtpSession->dFileSession, curMtpFileCtx->realFileName, &curMtpFileCtx->ino);
            }
        }
        curMtpFileCtx->fd = NSTACKX_INVALID_FD;
        curMtpFileCtx->specState = dFileTrans->fileList->list[i].specState;
        curMtpFileCtx->toDelIfExist = false;
        mtpSession->mtpFileId == UINT32_MAX ? mtpSession->mtpFileId = 1 : mtpSession->mtpFileId++;
        curMtpFileCtx->mtpFileId = mtpSession->mtpFileId;
        curMtpFileCtx->dFileTrans = dFileTrans;
    }
    return mtpFileTask;

L_ERR_CREATE_MTP_FILE_TASK:
    DestroyMtpFileTask(mtpFileTask);
L_ERR_CALLOC_MTP_FILE_TASK:
    return NULL;
}

MtpFileTask *CreateMtpFileOpenTask(MtpSession *mtpSession, DFileTrans *dFileTrans)
{
    MtpFileTask *mtpFileTask = CreateMtpFileBaseTask(mtpSession, dFileTrans, MTP_FILE_TASK_TYPE_OPEN);
    if (mtpFileTask == NULL) {
        DFILE_LOGE(TAG, "create mtp file base task failed");
        return NULL;
    }
    return mtpFileTask;
}

MtpFileTask *CreateMtpFileCloseTask(MtpSession *mtpSession, const int32_t *fdList,
    const uint32_t *mtpFileIdList, uint32_t fileNum)
{
    MtpFileTask *mtpFileTask = calloc(1, sizeof(MtpFileTask));
    if (mtpFileTask == NULL) {
        DFILE_LOGE(TAG, "calloc mtp file task failed");
        return NULL;
    }

    mtpFileTask->mtpSession = mtpSession;
    mtpFileTask->taskType = MTP_FILE_TASK_TYPE_CLOSE;
    mtpFileTask->num = fileNum;
    mtpFileTask->mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (mtpFileTask->mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "mtp file ctx array calloc failed");
        free(mtpFileTask);
        return NULL;
    }

    for (uint32_t i = 0; i < fileNum; i++) {
        mtpFileTask->mtpFileCtxArray[i].fd = fdList[i];
        mtpFileTask->mtpFileCtxArray[i].mtpFileId = mtpFileIdList[i];
    }
    return mtpFileTask;
}

int32_t PushMtpFileTask(MtpSession *mtpSession, MtpFileTask *mtpFileTask)
{
    if (PthreadMutexLock(&mtpSession->mtpFileTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock failed");
        DestroyMtpFileTask(mtpFileTask);
        return NSTACKX_EFAILED;
    }
    ListInsertTail(&mtpSession->mtpFileTaskQueue, &mtpFileTask->list);
    mtpSession->mtpFileTaskQueueSize++;
    if (PthreadMutexUnlock(&mtpSession->mtpFileTaskQueueLock) != 0) {
        /* Don't need to free node, as it's mount to mtpFileTaskQueue */
        DFILE_LOGE(TAG, "pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    SemPost(&mtpSession->mtpFileTaskQueueWait);
    return NSTACKX_EOK;
}

void FreeMtpFileCtxArray(MtpFileCtxArr *fileCtxArr)
{
    if (fileCtxArr == NULL) {
        return;
    }
    if (NSTACKX_ATOM_FETCH_DEC(&fileCtxArr->refCnt) > 1) {
        return;
    }
    free(fileCtxArr->mtpFileCtxArray);
    fileCtxArr->mtpFileCtxArray = NULL;
    free(fileCtxArr);
    fileCtxArr = NULL;
}
#endif  /* DFILE_ADAPT_MTP */