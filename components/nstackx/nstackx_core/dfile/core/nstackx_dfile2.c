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

#include "nstackx_dfile.h"
#include "nstackx_dfile_config.h"
#include "nstackx_dfile_control.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_private.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_event.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_util.h"
#include "nstackx_dfile_inner.h"
#include "securec.h"
#include "nstackx_dfile_mtp_recv.h"
#ifdef MBEDTLS_INCLUDED
#include "nstackx_mbedtls.h"
#else
#include "nstackx_openssl.h"
#endif
#ifdef DFILE_ENABLE_HIDUMP
#include "nstackx_getopt.h"
#endif
#include "nstackx_dfile_1_to_n.h"

#define TAG "nStackXDFile"

#define SET_CLEAR_POLICY_SEMWAIT_TIMEOUT 2 // 2s
#define NOT_PARALLEL_TRANSFER 0x01
#define PARALLEL_TRANSFER 0x00

typedef struct {
    DFileSession *session;
    OnDFileRenameFile onRenameFile;
} DFileSetRenameHookCtx;

typedef struct {
    DFileSession *session;
    FileListInfo *fileListInfo;
} DFileSendFileCtx;

static int32_t CheckSessionIdValid(int32_t sessionId)
{
    if (sessionId < 0 || sessionId > UINT16_MAX) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static int32_t CheckFileNum(uint32_t fileNum)
{
    if (fileNum == 0 || fileNum > NSTACKX_DFILE_MAX_FILE_NUM) {
        DFILE_LOGE(TAG, "invalid fileNum %u, MAX file num %u", fileNum, NSTACKX_DFILE_MAX_FILE_NUM);
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static uint8_t IsValidStringArray(const char *str[], uint32_t fileNum, size_t maxLen)
{
    if (str == NULL || fileNum == 0) {
        DFILE_LOGE(TAG, "invalid input, str = null or fileNum = 0");
        return NSTACKX_FALSE;
    }
    for (uint32_t i = 0; i < fileNum; i++) {
        if (str[i] == NULL) {
            DFILE_LOGE(TAG, "invalid input, str[%u] = null", i);
            return NSTACKX_FALSE;
        }
        size_t len = strnlen(str[i], maxLen + 1);
        if (len == 0 || len > maxLen) {
            DFILE_LOGE(TAG, "invalid input, str[%u] length = %u, maxLen %u", i, len, maxLen);
            return NSTACKX_FALSE;
        }
    }
    return NSTACKX_TRUE;
}

static inline void AddFileList(DFileSession *session, FileListInfo *fileListInfo)
{
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    if (fileListInfo->smallFlag == NSTACKX_TRUE) {
        ListInsertTail(&session->smallFileLists, &fileListInfo->list);
        session->smallListPendingCnt++;
    } else {
        ListInsertTail(&session->pendingFileLists, &fileListInfo->list);
        session->fileListPendingCnt++;
    }
#else
    ListInsertTail(&session->pendingFileLists, &fileListInfo->list);
    session->fileListPendingCnt++;
#endif
}

static void DFileSendFileInner(void *arg)
{
    DFileSendFileCtx *ctx = arg;
    DFileSession *session = ctx->session;
    DFileMsg data;

    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    if (session == NULL) {
        data.errorCode = NSTACKX_EINVAL;
        DFILE_LOGE(TAG, "session is NULL");
        goto L_END;
    }

    if (session->closeFlag) {
        DFILE_LOGE(TAG, "session close, not need to run event");
        DestroyFileListInfo(ctx->fileListInfo);
        free(ctx);
        return;
    }
    DFileSendFileBeginEvent();

#ifdef NSTACKX_SMALL_FILE_SUPPORT
    uint32_t totalCnt = session->fileListProcessingCnt + session->fileListPendingCnt + session->smallListProcessingCnt +
        session->smallListPendingCnt;
#else
    uint32_t totalCnt = session->fileListProcessingCnt + session->fileListPendingCnt;
#endif
    DFILE_LOGI(TAG, "recv filelist fileNum %u tarFlag %hhu, total %u", ctx->fileListInfo->fileNum,
        ctx->fileListInfo->tarFlag, totalCnt + 1);

    /* DFX */
    for (uint32_t i = 0; i < ctx->fileListInfo->fileNum; i++) {
        SetFileType(ctx->fileListInfo->files[i], session->sessionId);
    }

    CalculateSessionTransferRatePrepare(session);
    if (session->fileListProcessingCnt + session->smallListProcessingCnt >= NSTACKX_FILE_MANAGER_THREAD_NUM) {
        AddFileList(session, ctx->fileListInfo);
    } else {
        int32_t ret = DFileStartTrans(session, ctx->fileListInfo);
        if (ret != NSTACKX_EOK) {
            data.errorCode = ret;
            DFILE_LOGE(TAG, "DFileStartTrans fail, error: %d", ret);
            goto L_END;
        }
        FreeTransFileListInfo(ctx->fileListInfo);
    }

    free(ctx);
    return;

L_END:
    data.fileList.files = (const char **)ctx->fileListInfo->files;
    data.fileList.fileNum = ctx->fileListInfo->fileNum;
    data.fileList.userData = ctx->fileListInfo->userData;
    NotifyMsgRecver(session, DFILE_ON_FILE_SEND_FAIL, &data);
    DestroyFileListInfo(ctx->fileListInfo);
    free(ctx);
}
#ifdef BUILD_FOR_WINDOWS
static int32_t CheckIsEmptyDir(DFileSession *session, const char *path, uint8_t *specState)
{
    (void)session;
    (void)path;
    *specState = DFILE_SPEC_STATE_NONE;
    return NSTACKX_EOK;
}
#else
static int32_t CheckIsEmptyDir(DFileSession *session, const char *path, uint8_t *specState)
{
    char *tmpPath = DFileRealPath(session, path, NULL);
    if (tmpPath == NULL) {
        DFILE_LOGE(TAG, "realpath failed, errno:%d", errno);
        return NSTACKX_ENOENT;
    }

    struct stat buf;
    if (DFileStat(tmpPath, &buf) != 0) {
        DFILE_LOGE(TAG, "get stat fail error: %d", errno);
        free(tmpPath);
        return NSTACKX_EFAILED;
    }

    // if the path isn't a dir, no further checking
    if (!S_ISDIR(buf.st_mode)) {
        *specState = DFILE_SPEC_STATE_NONE;
        free(tmpPath);
        return NSTACKX_EOK;
    }

    int32_t ret = NSTACKX_EFAILED;
    DIR *dir = DFileOpenDir(tmpPath);
    if (dir == NULL) {
        DFILE_LOGE(TAG, "open dir fail, errno:%d", errno);
        free(tmpPath);
        return NSTACKX_EFAILED;
    }

    struct dirent *ptr = NULL;
    while ((ptr = DFileReadDir(dir)) != NULL) {
        if (strcmp(".", ptr->d_name) != 0 && strcmp("..", ptr->d_name) != 0) {
            break;
        }
    }
    if (ptr == NULL && CapsEmptyDir(session)) {
        *specState = DFILE_SPEC_STATE_ISDIR;
        ret = NSTACKX_EOK;
    } else {
        *specState = DFILE_SPEC_STATE_NONE;
        ret = NSTACKX_NOTSUPPORT;
    }
    free(tmpPath);
    DFileCloseDir(dir);
    return ret;
}
#endif

static int32_t AllFileCheckIsEmptyDir(DFileSession *session, const char *files[], uint32_t fileNum, uint8_t *specState)
{
    if (!CapsEmptyDir(session)) {
        DFILE_LOGI(TAG, "not support send empty dir");
        return NSTACKX_EOK;
    }
#ifndef BUILD_FOR_WINDOWS
    if (DirCallbackLock() != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (!CheckDFileDirCallbackSwitch()) {
        if (DirCallbackUnlock() != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return NSTACKX_EOK;
    }
    if (DirCallbackUnlock() != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    int ret;
    for (uint32_t i = 0; i < fileNum; i++) {
        ret = CheckIsEmptyDir(session, files[i], &(specState[i]));
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "CheckIsEmptyDir failed ret: %d, index: %u", ret, i);
            break;
        }
    }
    session->hasRealPathCheck = true;
    return ret;
}

static void SetVtransInfo(DFileSendFileCtx *ctx, DFileRebuildFileList *rFilelist, uint16_t index)
{
    if (rFilelist->realTransId > 0) {
        ctx->fileListInfo->vtransFlag = NSTACKX_TRUE;
        ctx->fileListInfo->vtransTotalNum = rFilelist->transNum;
        ctx->fileListInfo->vtransRealTransId = rFilelist->realTransId;
        ctx->fileListInfo->vtransRealFileId = rFilelist->realFileId[index];
        ctx->fileListInfo->vtransTotalFileNum = rFilelist->totalFileNum;
        ctx->fileListInfo->vtransTotalFileSize = rFilelist->totalFileSize;
    }
}

static int32_t SendFilesInnerPrepareFiles(const char *files[], const char *remotePath[], uint32_t fileNum,
    DFileSession *session, DFileRebuildFileList *rebuildList)
{
    int32_t ret = AllFileCheckIsEmptyDir(session, files, fileNum, rebuildList->specState);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "AllFileCheckIsEmptyDir failed ret: %d", ret);
        return ret;
    }

    ret = RebuildFilelist(files, remotePath, fileNum, session, rebuildList);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "RebuildFilelist failed ret: %u", ret);
        return ret;
    }
    return NSTACKX_EOK;
}

static int32_t SendFilesInnerPostEvent(const char *remotePath[], uint32_t fileNum, const char *userData,
    DFileSession *session, DFileRebuildFileList *rFilelist)
{
    for (uint16_t i = 0; i < rFilelist->transNum; i++) {
        DFileSendFileCtx *ctx = malloc(sizeof(DFileSendFileCtx));
        if (ctx == NULL) {
            DFILE_LOGE(TAG, "malloc ctx error: NULL");
            return NSTACKX_ENOMEM;
        }
        ctx->session = session;
        FileListPara para = NEW_FILE_LIST_PARA(&(rFilelist->files[i]),
            (remotePath ? &(rFilelist->remotePath[i]) : NULL),
            (rFilelist->realTransId ? 1 : fileNum), userData,
            NSTACKX_FALSE, &(rFilelist->startOffset[i]), &(rFilelist->fileSize[i]), &(rFilelist->specState[i]));
        ctx->fileListInfo = CreateFileListInfo(session, &para);
        if (ctx->fileListInfo == NULL) {
            DFILE_LOGE(TAG, "ctx->fileListInfo error: NULL");
            free(ctx);
            return NSTACKX_ENOENT;
        }
        SetVtransInfo(ctx, rFilelist, i);
        ctx->fileListInfo->noticeFileNameType = remotePath ? NOTICE_FULL_FILE_NAME_TYPE : NOTICE_FILE_NAME_TYPE;
        ctx->fileListInfo->pathType = NSTACKX_RESERVED_PATH_TYPE;
        ctx->fileListInfo->tarFlag = NSTACKX_FALSE;
        ctx->fileListInfo->smallFlag = NSTACKX_FALSE;
        int32_t ret = PostEvent(&session->eventNodeChain, session->epollfd, DFileSendFileInner, ctx);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "PostEvent failed ret: %d", ret);
            DestroyFileListInfo(ctx->fileListInfo);
            free(ctx);
            return ret;
        }
    }
    return NSTACKX_EOK;
}

int32_t SendFilesInner(int32_t sessionId, const char *files[], const char *remotePath[],
    uint32_t fileNum, const char *userData)
{
    DFileRebuildFileList *rFilelist = calloc(1, sizeof(DFileRebuildFileList));
    if (rFilelist == NULL) {
        DFILE_LOGE(TAG, "calloc rFilelist failed");
        return NSTACKX_ENOMEM;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        free(rFilelist);
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    int32_t ret = CheckDFileSessionNodeValid(node);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        goto FAIL;
    }
    ret = SendFilesInnerPrepareFiles(files, remotePath, fileNum, node->session, rFilelist);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "SendFilesInnerPrepareFiles failed ret: %d", ret);
        goto FAIL;
    }

    ret = SendFilesInnerPostEvent(remotePath, fileNum, userData, node->session, rFilelist);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "SendFilesInnerPostEvent failed ret: %d", ret);
        goto FAIL;
    }
    node->session->allTaskCount++;
    (void)SessionMtxUnlock();
    free(rFilelist);
    return NSTACKX_EOK;

FAIL:
    (void)SessionMtxUnlock();
    free(rFilelist);
    return ret;
}

static void SetFileListInfoFlags(DFileSendFileCtx *ctx, NSTACKX_FilesInfo *filesInfo)
{
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    ctx->fileListInfo->smallFlag = filesInfo->smallFlag;
#else
    ctx->fileListInfo->smallFlag = NSTACKX_FALSE;
#endif
    ctx->fileListInfo->noSyncFlag = NSTACKX_TRUE;
    ctx->fileListInfo->noticeFileNameType = NOTICE_FULL_FILE_NAME_TYPE;
    ctx->fileListInfo->pathType = filesInfo->pathType;
    return;
}

static int32_t CreateAndInitFileListInfoV2(DFileSendFileCtx *ctx, NSTACKX_FilesInfo *filesInfo, uint8_t *specState)
{
    char tarName[PATH_MAX + 1] = {0};
    FileListPara fileListPara = NEW_FILE_LIST_PARA(filesInfo->files, filesInfo->remotePath, filesInfo->fileNum,
        filesInfo->userData, filesInfo->tarFlag, NULL, NULL, specState);
    ctx->fileListInfo = CreateFileListInfo(ctx->session, &fileListPara);
    if (ctx->fileListInfo == NULL) {
        DFILE_LOGE(TAG, "CreateFileListInfo error: NULL");
        return NSTACKX_EFAILED;
    }
    SetFileListInfoFlags(ctx, filesInfo);
    ctx->fileListInfo->tarFile = strdup(tarName);
    if (ctx->fileListInfo->tarFile == NULL) {
        DFILE_LOGE(TAG, "strdup failed errno %d", errno);
        DestroyFileListInfo(ctx->fileListInfo);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t CheckSendFilesWithRemotePathAndType(int32_t sessionId, NSTACKX_FilesInfo *filesInfo)
{
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        return NSTACKX_EINVAL;
    }
    if (filesInfo == NULL || CheckFileNum(filesInfo->fileNum) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "filesInfo = null or fileNum to send is 0 or too large");
        return NSTACKX_EINVAL;
    }
    if (filesInfo->pathType == NSTACKX_RESERVED_PATH_TYPE) {
        DFILE_LOGE(TAG, "pathType is invalid");
        return NSTACKX_EINVAL;
    }
    if (!IsValidStringArray(filesInfo->files, filesInfo->fileNum, NSTACKX_MAX_PATH_LEN)) {
        return NSTACKX_EINVAL;
    }
    if (filesInfo->tarFlag == NSTACKX_TRUE) {
        /* when tarFlag is set, only remotePath[0] will be accessed */
        if (!IsValidStringArray(filesInfo->remotePath, 1, NSTACKX_MAX_REMOTE_PATH_LEN)) {
            return NSTACKX_EINVAL;
        }
    } else {
        if (!IsValidStringArray(filesInfo->remotePath, filesInfo->fileNum, NSTACKX_MAX_REMOTE_PATH_LEN)) {
            return NSTACKX_EINVAL;
        }
    }
    if (filesInfo->userData != NULL &&
        strnlen(filesInfo->userData, NSTACKX_MAX_USER_DATA_SIZE + 1) > NSTACKX_MAX_USER_DATA_SIZE) {
        DFILE_LOGE(TAG, "send file with too long user data len");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static int32_t InitFileListInfo(DFileSendFileCtx *ctx, const char *firstFileName, size_t maxLen)
{
    ctx->fileListInfo = calloc(1, sizeof(FileListInfo));
    if (ctx->fileListInfo == NULL) {
        DFILE_LOGE(TAG, "fileListInfo calloc failed");
        return NSTACKX_EFAILED;
    }
    ctx->fileListInfo->files = calloc(1, sizeof(char *));
    if (ctx->fileListInfo->files == NULL) {
        DFILE_LOGE(TAG, "files calloc failed");
        return NSTACKX_EFAILED;
    }

    if (strnlen(firstFileName, maxLen + 1) > maxLen) {
        DFILE_LOGE(TAG, "firstFileName is too long, bigger than %zu", maxLen);
        return NSTACKX_EFAILED;
    }

    ctx->fileListInfo->files[0] = calloc(1, strlen(firstFileName) + 1);
    if (ctx->fileListInfo->files[0] == NULL) {
        DFILE_LOGE(TAG, "files[0] calloc failed");
        return NSTACKX_EFAILED;
    }
    ctx->fileListInfo->fileNum = 1;
    if (memcpy_s(ctx->fileListInfo->files[0], strlen(firstFileName) + 1,
        firstFileName, strlen(firstFileName)) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "memcpy_s failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void DFileSendFileFail(void *arg)
{
    DFileSendFileCtx *ctx = arg;
    DFileSession *session = ctx->session;
    DFileMsg data;

    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    data.errorCode = NSTACKX_EINVAL;
    data.fileList.files = (const char **)ctx->fileListInfo->files;
    data.fileList.fileNum = ctx->fileListInfo->fileNum;
    data.fileList.userData = ctx->fileListInfo->userData;
    NotifyMsgRecver(session, DFILE_ON_FILE_SEND_FAIL, &data);
    DestroyFileListInfo(ctx->fileListInfo);
    free(ctx);
}

static void PostSendFailAsync(int32_t sessionId, const NSTACKX_FilesInfo *filesInfo)
{
    const char *firstFileName = NULL;
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK || filesInfo == NULL) {
        return;
    }

    size_t maxLen;
    if (filesInfo->tarFlag == NSTACKX_TRUE) {
        firstFileName = filesInfo->remotePath[0];
        maxLen = NSTACKX_MAX_REMOTE_PATH_LEN;
    } else {
        firstFileName = filesInfo->files[0];
        maxLen = NSTACKX_MAX_PATH_LEN;
    }
    if (firstFileName == NULL) {
        DFILE_LOGE(TAG, "sessionId %d, firstFileName is NULL", sessionId);
        return;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return;
    }
    DFileSendFileCtx *ctx = calloc(1, sizeof(DFileSendFileCtx));
    if (ctx == NULL) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "calloc failed");
        return;
    }
    ctx->session = node->session;
    if (InitFileListInfo(ctx, firstFileName, maxLen) != NSTACKX_EOK) {
        goto L_ERR;
    }
    if (PostEvent(&node->session->eventNodeChain, node->session->epollfd, DFileSendFileFail, ctx) == NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        return;
    }

L_ERR:
    (void)SessionMtxUnlock();
    DestroyFileListInfo(ctx->fileListInfo);
    free(ctx);
}

int32_t NSTACKX_DFileSendFilesWithRemotePathAndType(int32_t sessionId, NSTACKX_FilesInfo *filesInfo)
{
    if (CheckSendFilesWithRemotePathAndType(sessionId, filesInfo) != NSTACKX_EOK) {
        PostSendFailAsync(sessionId, filesInfo);
        DFILE_LOGE(TAG, "CheckSendFilesWithRemotePathAndType failed, sessionId: %d", sessionId);
        return NSTACKX_EINVAL;
    }

    if (filesInfo->tarFlag == NSTACKX_TRUE) {
        DFILE_LOGE(TAG, "ERROR: tarflag is not supported now");
        return NSTACKX_NOTSUPPORT;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EINVAL;
    }

    DFileSendFileCtx *ctx = malloc(sizeof(DFileSendFileCtx));
    if (ctx == NULL) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_ENOMEM;
    }
    ctx->session = node->session;
    uint8_t specState[NSTACKX_DFILE_MAX_FILE_NUM];
    if (AllFileCheckIsEmptyDir(node->session, filesInfo->files, filesInfo->fileNum, specState) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        free(ctx);
        DFILE_LOGE(TAG, "AllFileCheckIsEmptyDir failed, sessionId: %d", sessionId);
        return NSTACKX_NOTSUPPORT;
    }

    if (CreateAndInitFileListInfoV2(ctx, filesInfo, (uint8_t *)&specState) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        free(ctx);
        PostSendFailAsync(sessionId, filesInfo);
        DFILE_LOGE(TAG, "CreateAndInitFileListInfoV2 failed, sessionId: %d", sessionId);
        return NSTACKX_ENOMEM;
    }

    int32_t ret = PostEvent(&node->session->eventNodeChain, node->session->epollfd, DFileSendFileInner, ctx);
    if (ret != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DestroyFileListInfo(ctx->fileListInfo);
        free(ctx);
        DFILE_LOGE(TAG, "PostEvent failed, sessionId: %d", sessionId);
        return ret;
    }
    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
}

static void DFileSetRenameHookInner(void *arg)
{
    DFileSetRenameHookCtx *ctx = arg;
    if (ctx->session == NULL) {
        free(ctx);
        return;
    }
    ctx->session->onRenameFile = ctx->onRenameFile;
    free(ctx);
}

int32_t NSTACKX_DFileSetRenameHook(int32_t sessionId, OnDFileRenameFile onRenameFile)
{
    DFileSetRenameHookCtx *ctx = NULL;

    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK || onRenameFile == NULL) {
        DFILE_LOGE(TAG, "invalid arg input");
        return NSTACKX_EINVAL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        return NSTACKX_EINVAL;
    }

    ctx = malloc(sizeof(DFileSetRenameHookCtx));
    if (ctx == NULL) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "malolc ctx failed");
        return NSTACKX_ENOMEM;
    }
    ctx->session = node->session;
    ctx->onRenameFile = onRenameFile;

    if (PostEvent(&node->session->eventNodeChain, node->session->epollfd, DFileSetRenameHookInner, ctx) !=
        NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        free(ctx);
        return NSTACKX_EFAILED;
    }

    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileRegisterLogCallback(DFileLogCallback userLogCallback)
{
#ifdef ENABLE_USER_LOG
    if (userLogCallback == NULL) {
        DFILE_LOGE(TAG, "logImpl null");
        return NSTACKX_EFAILED;
    }
    int32_t ret = SetLogCallback(userLogCallback);
    return ret;
#else
    (void)userLogCallback;
    DFILE_LOGE(TAG, "disabled user log");
    return NSTACKX_EFAILED;
#endif
}

void NSTACKX_DFileRegisterDefaultLog(void)
{
#ifdef ENABLE_USER_LOG
    SetDefaultLogCallback();
    return;
#else
    DFILE_LOGE(TAG, "disabled user log");
    return;
#endif
}

void NSTACKX_DFileSetEventFunc(void *softObj, DFileEventFunc func)
{
    DFileSetEvent(softObj, func);
}

int32_t NSTACKX_DFileSetOpenFdCallback(OpenFdCallback cb)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#endif
    if (cb == NULL) {
        DFILE_LOGE(TAG, "Set OpenFdCallBack NULL Value");
        return NSTACKX_EFAILED;
    } else {
        DFILE_LOGI(TAG, "Set OpenFdCallBack completed");
    }
    if (CountLock() != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    DFileSetOpenFdCallback(cb);
    OpenCloseFdSwtich(cb != NULL);
    (void)CountUnlock();
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileSetCloseFdCallback(CloseFdCallback cb)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#endif
    if (cb == NULL) {
        DFILE_LOGE(TAG, "Set CloseFdCallBack NULL Value");
        return NSTACKX_EFAILED;
    } else {
        DFILE_LOGI(TAG, "Set CloseFdCallBack completed");
    }
    if (CountLock() != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (DfileCheckOpenFdCallback() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "OpenFdCallBack is NULL");
        (void)CountUnlock();
        return NSTACKX_EFAILED;
    }
    DFileSetCloseFdCallback(cb);
    OpenCloseFdSwtich(cb != NULL);
    (void)CountUnlock();
    return NSTACKX_EOK;
}

void NSTACKX_DFileClearOpenFdCallback(void)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "callback clear doesn't adapt to Windows platform");
    return;
#endif
    if (CountLock() != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    if (CheckAndWaitDFileOpenFdZero() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Clear open Fd callback failed");
        (void)CountUnlock();
        return;
    }
    DFileSetOpenFdCallback(NULL);
    OpenCloseFdSwtich(0);
    (void)CountUnlock();
    DFILE_LOGI(TAG, "Clear open Fd callback completed");
}

void NSTACKX_DFileClearCloseFdCallback(void)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "callback clear doesn't adapt to Windows platform");
    return;
#endif
    if (CountLock() != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    if (CheckAndWaitDFileOpenFdZero() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Clear close Fd callback failed");
        (void)CountUnlock();
        return;
    }
    DFileSetCloseFdCallback(NULL);
    OpenCloseFdSwtich(0);
    (void)CountUnlock();
    DFILE_LOGI(TAG, "Clear close Fd callback completed");
}

/* DFX */
void NSTACKX_DFileSetSupport160MStatus(uint8_t status)
{
    SetLocalSupport160MStatus(status);
}

typedef int (*DFileConfigSetFunc)(const void *value, uint32_t valLen);
typedef int (*DFileConfigGetFunc)(void *value, uint32_t valLen);
typedef struct {
    DFileConfigSetFunc set;
    DFileConfigGetFunc get;
} DFileConfigCtx;

DFileConfigCtx g_dfileConfigTable[] = {
    [DFILE_CONF_1_TO_N_OPTIMIZATION] = { DFileSet1vNOptimi, DFileGet1vNOptimiState },
    [DFILE_CONF_MAX_PARALLEL_SENDING_NUM] = { DFileSetMaxParallelSendingNum, DFileGetMaxParallelSendingNum },
    [DFILE_CONF_DIR_CALLBACK] = { DFileSetDFileDirCallback, DFileGetDFileDirCallback },
    [DFILE_CONF_FILE_CALLBACK] = { DFileSetDFileFileCallback, DFileGetDFileFileCallback },
};

int32_t NSTACKX_DFileConfigSet(uint32_t cfgType, const void *value, uint32_t valLen)
{
    if (cfgType >= (sizeof(g_dfileConfigTable) / sizeof(DFileConfigCtx))) {
        DFILE_LOGE(TAG, "inval cfgType:%u", cfgType);
        return NSTACKX_EINVAL;
    }
    DFILE_LOGI(TAG, "call NSTACKX_DFileConfigSet, cfgType = %u", cfgType);
    return g_dfileConfigTable[cfgType].set(value, valLen);
}

int32_t NSTACKX_DFileConfigGet(uint32_t cfgType, void *value, uint32_t valLen)
{
    if (cfgType >= (sizeof(g_dfileConfigTable) / sizeof(DFileConfigCtx))) {
        DFILE_LOGE(TAG, "inval cfgType:%u", cfgType);
        return NSTACKX_EINVAL;
    }
    DFILE_LOGI(TAG, "call NSTACKX_DFileConfigGet, cfgType = %u", cfgType);
    return g_dfileConfigTable[cfgType].get(value, valLen);
}

static void DFileSetSockOptTosInner(void *arg)
{
    DFileSession *session = (DFileSession *)arg;

    for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        if (session->socket[i] != NULL) {
            DFileSetSockTos(session->socket[i]->sockfd, session->tos);
        }
        if (session->acceptSocket[i] != NULL) {
            DFileSetSockTos(session->acceptSocket[i]->sockfd, session->tos);
        }
    }
#ifdef DFILE_ADAPT_MTP
    if (session->useMtpFlag != NSTACKX_TRUE) {
        return;
    }
    MtpSession *mtpSession = session->mtpSession;
    if (mtpSession != NULL) {
        for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            MtpSocket *mtpSocket = session->mtpSocket[i];
            if (mtpSocket != NULL) {
                DFileSetSockTosMtp(mtpSocket->sockfd, session->tos);
            }
            mtpSocket = mtpSession->mtpAcceptSocket[i];
            if (mtpSocket != NULL) {
                DFileSetSockTosMtp(mtpSocket->sockfd, session->tos);
            }
        }
    }
#endif  /* DFILE_ADAPT_MTP */
}

static int32_t DFileSetSockOptTos(DFileSession *session, const DFileOpt *opt)
{
    uint8_t *tos = (uint8_t *)(uintptr_t)opt->value;
    if (opt->valLen != sizeof(uint8_t)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }

    if (tos == NULL) {
        DFILE_LOGE(TAG, "invalid tos");
        return NSTACKX_EINVAL;
    }

    session->tos = *tos;
    if (PostEvent(&session->eventNodeChain, session->epollfd, DFileSetSockOptTosInner, session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent failed");
        return NSTACKX_EFAILED;
    }

    DFILE_LOGI(TAG, "session %hu type %d set tos %hhu", session->sessionId, session->sessionType, session->tos);
    return NSTACKX_EOK;
}

static inline bool IsValidClrPolicyPara(const DFileOpt *opt)
{
    if (opt->valLen != sizeof(DFileOptValueClearPolicy)) {
        DFILE_LOGE(TAG, "invalid value len %u", opt->valLen);
        return false;
    }
    if (opt->value >= CLEAR_POLICY_BUTT || opt->value < CLEAR_POLICY_ALL) {
        DFILE_LOGE(TAG, "invalid clear policy value %u", opt->value);
        return false;
    }
    return true;
}

static int32_t SendSessionOptToServer(DFileSession *session, const DFileOpt *opt)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;
    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        if (DFileSessionSendOption(peerInfo, opt) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "send option failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t CheckInputBeforeHandleSetClearPolicyOpt(DFileSession *session, const DFileOpt *opt)
{
    if (session->sessionType != DFILE_SESSION_TYPE_CLIENT || session->isMultiPath == NSTACKX_TRUE ||
        !CapsClearPolicy(session) || !IsValidClrPolicyPara(opt)) {
        DFILE_LOGE(TAG, "do not support set clr policy or opt value is invalid");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t ConvertSetClearPolicyError(DFileOptSetResType result)
{
    switch (result) {
        case DFILE_OPT_SET_OUT_OF_RANGE:
            return NSTACKX_NOTSUPPORT;
        case DFILE_OPT_SET_FAIL:
            return NSTACKX_EFAILED;
        default:
            return NSTACKX_EFAILED;
    }
}

static int32_t DFileHandleSetClearPolicyOpt(DFileSession *session, const DFileOpt *opt, bool *hasUnlock)
{
    if (CheckInputBeforeHandleSetClearPolicyOpt(session, opt) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (session->setClearPolicyState == DFILE_SET_CLEAR_POLICY_STATE_PROCESSING) {
        DFILE_LOGE(TAG, "set clear policy is processing");
        return NSTACKX_EFAILED;
    }

    if (session->setClearPolicyState == DFILE_SET_CLEAR_POLICY_STATE_DONE) {
        return session->clearPolicy == opt->value ? NSTACKX_EOK : NSTACKX_EFAILED;
    }

    if (opt->value == CLEAR_POLICY_ALL) {
        session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_DONE;
        return NSTACKX_EOK;
    }

    if (SemInit(&session->setClearPolicyWait, 0, 0) != 0) {
        DFILE_LOGE(TAG, "clear policy wait init failed");
        return NSTACKX_EFAILED;
    }
    session->setClearPolicyWaitInited = true;
    if (SendSessionOptToServer(session, opt) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send session opt to server failed");
        goto FAILED;
    }
    session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_PROCESSING;
    (void)SessionMtxUnlock();
    *hasUnlock = true;
    struct timespec expire;
    expire.tv_sec = SET_CLEAR_POLICY_SEMWAIT_TIMEOUT;
    expire.tv_nsec = 0;
    int ret = SemTimedWait(&session->setClearPolicyWait, expire);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "SemTimedWait fail ret %d", ret);
        goto FAILED;
    }

    SemDestroy(&session->setClearPolicyWait);
    session->setClearPolicyWaitInited = false;
    if (session->setClearPolicyRes != DFILE_OPT_SET_SUCC) {
        DFILE_LOGE(TAG, "set clear policy fail, result is %d", session->setClearPolicyRes);
        session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_NONE;
        return ConvertSetClearPolicyError(session->setClearPolicyRes);
    }
    session->clearPolicy = opt->value;
    session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_DONE;
    DFILE_LOGI(TAG, "set clear policy succ %d", session->clearPolicy);
    return NSTACKX_EOK;
FAILED:
    SemDestroy(&session->setClearPolicyWait);
    session->setClearPolicyWaitInited = false;
    return NSTACKX_EFAILED;
}

static void DFileUnsetSessionFileCallback(DFileSession *session)
{
    session->fileCallbacks.dfileOpen = NULL;
    session->fileCallbacks.dfileClose = NULL;
    session->fileCallbacks.dfileRemove = NULL;
    DFILE_LOGI(TAG, "Unset dfile session file callback success, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
}

static int32_t DFileSetSessionParallelCtrl(DFileSession *session, const DFileOpt *opt)
{
    if (!ListIsEmpty(&session->dFileTransChain)) {
        DFILE_LOGE(TAG, "Cannot set ParallelCtrl when session is running, sessionId:%hu, sessionType:%hu",
            session->sessionId, session->sessionType);
    }
    // opt->value shouble be 0 or 1, not ptr
    if (opt->valLen != sizeof(uint64_t)) {
        DFILE_LOGE(TAG, "invalid value Length %u, sessionId:%u, sessionType:%hu",
            opt->valLen, session->sessionId, session->sessionType);
    }
    uint64_t notParallelCtrl = opt->value;
    if (notParallelCtrl != PARALLEL_TRANSFER && notParallelCtrl != NOT_PARALLEL_TRANSFER) {
        DFILE_LOGE(TAG, "invalid value %llu, sessionId:%hu, sessionType:%hu",
            notParallelCtrl, session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }
    session->notParallelCtrl = !!notParallelCtrl;
    DFILE_LOGI(TAG, "set notParallelCtrl %hhu success, sessionId:%hu, sessionType:%hu",
        session->notParallelCtrl, session->sessionId, session->sessionType);
    return NSTACKX_EOK;
}

static int32_t DFileSetSessionFileCallback(DFileSession *session, const DFileOpt *opt)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
    return NSTACKX_EFAILED;
#endif
    DFileFileCallback *fileCallbacks = (DFileFileCallback *)opt->value;

    if (fileCallbacks == NULL) {
        DFileUnsetSessionFileCallback(session);
        return NSTACKX_EOK;
    }

    if (opt->valLen < sizeof(DFileFileCallback)) {
        DFILE_LOGE(TAG, "invalid len %u, sessionId:%u, sessionType:%hu", opt->valLen,
                   session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }

    if (fileCallbacks->dfileOpen != NULL && fileCallbacks->dfileClose != NULL) {
        session->fileCallbacks.dfileOpen = fileCallbacks->dfileOpen;
        session->fileCallbacks.dfileClose = fileCallbacks->dfileClose;
        DFILE_LOGI(TAG, "Set session open and close file callBack completed, sessionId:%u, sessionType:%hu",
                   session->sessionId, session->sessionType);
    } else if (fileCallbacks->dfileOpen == NULL && fileCallbacks->dfileClose == NULL) {
        if (NSTACKX_ATOM_FETCH(&session->sessionOpenFdCount) != 0) {
            DFILE_LOGE(TAG, "session has opened fd, sessionId:%u, sessionType:%hu, openfdcount:%llu",
                       session->sessionId, session->sessionType, NSTACKX_ATOM_FETCH(&session->sessionOpenFdCount));
            return NSTACKX_EFAILED;
        }
        session->fileCallbacks.dfileOpen = fileCallbacks->dfileOpen;
        session->fileCallbacks.dfileClose = fileCallbacks->dfileClose;
        DFILE_LOGI(TAG, "Set session open and close file callBack NULL value, sessionId:%u, sessionType:%hu",
                   session->sessionId, session->sessionType);
    } else {
        DFILE_LOGE(TAG, "Invalid open and close file callbacks, sessionId:%u, sessionType:%hu",
                   session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }
    if (fileCallbacks->dfileRemove != NULL) {
        session->fileCallbacks.dfileRemove = fileCallbacks->dfileRemove;
        DFILE_LOGI(TAG, "Set session file remove callback completed, sessionId:%u, sessionType:%hu",
                   session->sessionId, session->sessionType);
    } else {
        session->fileCallbacks.dfileRemove = fileCallbacks->dfileRemove;
        DFILE_LOGI(TAG, "Set session file remove callback NULL value, sessionId:%u, sessionType:%hu",
                   session->sessionId, session->sessionType);
    }
    return NSTACKX_EOK;
}

static int32_t DFileSetSessionMulticastGroupId(DFileSession *session, const DFileOpt *opt)
{
#ifdef BUILD_FOR_WINDOWS
    (void)opt;
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
    return NSTACKX_EFAILED;
#endif
#ifndef DFILE_ADAPT_MTP
    (void)opt;
    DFILE_LOGE(TAG, "Didn't adapt to no mtp platform, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
    return NSTACKX_EFAILED;
#else
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFILE_LOGE(TAG, "only client can set mcast groupId");
        return NSTACKX_EFAILED;
    }
    if (session->multicastGroupId) {
        DFILE_LOGW(TAG, "multicast groupId was set to: %u, can not set again", session->multicastGroupId);
        return NSTACKX_EFAILED;
    }
    if (opt->valLen != sizeof(uint8_t)) {
        DFILE_LOGE(TAG, "invalid value Length %u, sessionId:%u, sessionType:%hu",
            opt->valLen, session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }
    if ((uint8_t)opt->value <= 0) {
        DFILE_LOGE(TAG, "invalid value %u, sessionId:%u, sessionType:%hu",
            (uint8_t)opt->value, session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }
    session->multicastGroupId = (uint8_t)opt->value;
    DFILE_LOGI(TAG, "set multicast groupId success, sessionId:%u, sessionType:%hu, groupId:%u",
        session->sessionId, session->sessionType, session->multicastGroupId);
    return NSTACKX_EOK;
#endif
}

int32_t NSTACKX_DFileSetSessionOpt(int32_t sessionId, const DFileOpt *opt)
{
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }

    if (opt == NULL) {
        DFILE_LOGE(TAG, "sessionId %d NULL opt", sessionId);
        return NSTACKX_EINVAL;
    }
    DFILE_LOGI(TAG, "set optType: %u", opt->optType);

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found by id %d", sessionId);
        goto FAIL;
    }

    bool hasUnlock = false;
    int32_t ret;
    if (opt->optType == OPT_TYPE_SOCK_PRIO) {
        ret = DFileSetSockOptTos(node->session, opt);
    } else if (opt->optType == OPT_TYPE_CLEAR_POLICY) {
        ret = DFileHandleSetClearPolicyOpt(node->session, opt, &hasUnlock);
    } else if (opt->optType == OPT_TYPE_SPEED_LIMIT) {
        ret = DFileSetSpeedLimit(node->session, opt);
    } else if (opt->optType == OPT_TYPE_FILE_CALLBACK) {
        ret = DFileSetSessionFileCallback(node->session, opt);
    } else if (opt->optType == OPT_TYPE_PARALLEL_CTRL) {
        ret = DFileSetSessionParallelCtrl(node->session, opt);
    } else if (opt->optType == OPT_TYPE_MTP_MULTICAST) {
        ret = DFileSetSessionMulticastGroupId(node->session, opt);
    } else {
        DFILE_LOGE(TAG, "invalid opt type %d", opt->optType);
        ret = NSTACKX_EINVAL;
    }

    if (!hasUnlock) {
        (void)SessionMtxUnlock();
    }
    return ret;
FAIL:
    (void)SessionMtxUnlock();
    return NSTACKX_EFAILED;
}

static int32_t DFileGetSockOptTos(DFileSession *session, DFileOpt *opt)
{
    uint8_t *tos = (uint8_t *)(uintptr_t)opt->value;
    if (opt->valLen != sizeof(uint8_t)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }

    if (tos == NULL) {
        DFILE_LOGE(TAG, "invalid tos");
        return NSTACKX_EINVAL;
    }

    *tos = session->tos;
    return NSTACKX_EOK;
}

static int32_t DFileGetSockOptClearPolicy(DFileSession *session, DFileOpt *opt)
{
    if (opt->valLen != sizeof(DFileOptValueClearPolicy)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }
    opt->value = session->clearPolicy;
    return NSTACKX_EOK;
}

static int32_t DFileGetSessionParallelCtrl(DFileSession *session, DFileOpt *opt)
{
    if (opt->valLen != sizeof(uint64_t)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }
    opt->value = session->notParallelCtrl;
    DFILE_LOGI(TAG, "session %hu get notParallelCtrl %hhu", session->sessionId, session->notParallelCtrl);
    return NSTACKX_EOK;
}

static int32_t DFileGetSessionFileCallback(DFileSession *session, DFileOpt *opt)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#endif
    if ((void *)opt->value == NULL || opt->valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }

    if (opt->valLen < sizeof(DFileFileCallback)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }
    if (memcpy_s((void *)opt->value, opt->valLen, &session->fileCallbacks, sizeof(DFileFileCallback)) != EOK) {
        DFILE_LOGE(TAG, "memcpy dfile file callbacks failed errno:%d", errno);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t DFileGetSessionDpaCaps(DFileSession *session, DFileOpt *opt)
{
    if (opt->valLen != sizeof(DFileOptValueDpaCaps)) {
        DFILE_LOGE(TAG, "invalid len %u, expect %u", opt->valLen, sizeof(DFileOptValueDpaCaps));
        return NSTACKX_EINVAL;
    }
    DFileOptValueDpaCaps caps;
    caps.isUseDpa = session->isUseDpa;
    caps.localUseDpa = session->localUseDpa;
    caps.remoteUseDpa = session->remoteUseDpa;
    if (memcpy_s((void *)opt->value, opt->valLen, &caps, sizeof(DFileOptValueDpaCaps)) != EOK) {
        DFILE_LOGE(TAG, "memcpy_s dfile dpa cpas failed errno:%d", errno);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "session %hu get dpa cpas succ", session->sessionId);
    return NSTACKX_EOK;
}

static int32_t DFileGetSessionMulticastGroupId(DFileSession *session, DFileOpt *opt)
{
#ifdef BUILD_FOR_WINDOWS
    (void)opt;
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
    return NSTACKX_EFAILED;
#endif
#ifndef DFILE_ADAPT_MTP
    (void)opt;
    DFILE_LOGE(TAG, "Didn't adapt to no mtp platform, sessionId:%u, sessionType:%hu",
               session->sessionId, session->sessionType);
    return NSTACKX_EFAILED;
#else
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFILE_LOGE(TAG, "only client can get mcast groupId");
        return NSTACKX_EFAILED;
    }
    if (opt->valLen != sizeof(uint8_t)) {
        DFILE_LOGE(TAG, "invalid value Length %u, sessionId:%u, sessionType:%hu",
            opt->valLen, session->sessionId, session->sessionType);
        return NSTACKX_EINVAL;
    }
    opt->value = (uint64_t)session->multicastGroupId;
    DFILE_LOGI(TAG, "get multicast groupId success, sessionId:%u, sessionType:%hu, groupId:%u",
        session->sessionId, session->sessionType, session->multicastGroupId);
    return NSTACKX_EOK;
#endif
}

int32_t NSTACKX_DFileGetSessionOpt(int32_t sessionId, DFileOpt *opt)
{
    int32_t ret;
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }

    if (opt == NULL) {
        DFILE_LOGE(TAG, "sessionId %d NULL opt", sessionId);
        return NSTACKX_EINVAL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found by id %d", sessionId);
        goto FAIL;
    }

    if (opt->optType == OPT_TYPE_SOCK_PRIO) {
        ret = DFileGetSockOptTos(node->session, opt);
    } else if (opt->optType == OPT_TYPE_CLEAR_POLICY) {
        ret = DFileGetSockOptClearPolicy(node->session, opt);
    } else if (opt->optType == OPT_TYPE_SPEED_LIMIT) {
        ret = DFileGetSpeedLimit(node->session, opt);
    } else if (opt->optType == OPT_TYPE_FILE_CALLBACK) {
        ret = DFileGetSessionFileCallback(node->session, opt);
    } else if (opt->optType == OPT_TYPE_PARALLEL_CTRL) {
        ret = DFileGetSessionParallelCtrl(node->session, opt);
    } else if (opt->optType == OPT_TYPE_MTP_MULTICAST) {
        ret = DFileGetSessionMulticastGroupId(node->session, opt);
    } else if (opt->optType == OPT_TYPE_DPA_CAPS) {
        ret = DFileGetSessionDpaCaps(node->session, opt);
    } else {
        DFILE_LOGE(TAG, "invalid opt type %d", opt->optType);
        ret = NSTACKX_EINVAL;
    }
    (void)SessionMtxUnlock();
    return ret;
FAIL:
    (void)SessionMtxUnlock();
    return NSTACKX_EFAILED;
}

static void NotifyFilesStateEvt(void *arg)
{
    struct PostEvtBlockArg *blockArg = (struct PostEvtBlockArg *)arg;
    if (IsNotNeedToRunBlockEvt(blockArg->session)) {
        DFILE_LOGE(TAG, "not need to run NotifyFilesStateEvt");
        goto EXIT;
    }
    struct NotifyFileListStateArgs *evtArg = (struct NotifyFileListStateArgs *)blockArg->arg;
    NotifyFilesState(evtArg->session, evtArg->msgType, evtArg->msg);
EXIT:
    BlockEvtBreak(blockArg->session);
    free(blockArg);
}

int32_t NSTACKX_DFileSessionGetFileList(int32_t sessionId)
{
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid arg input");
        return NSTACKX_EINVAL;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found for id %d", sessionId);
        goto FAIL;
    }

    if (!CapsClearPolicy(node->session)) {
        DFILE_LOGE(TAG, "no clear policy caps");
        goto FAIL;
    }

    if (node->session->closeFlag || node->session->hasReportFilesState ||
        node->session->clearPolicy == CLEAR_POLICY_ALL) {
        DFILE_LOGI(TAG, "has report files state list or clear policy is all or has stop mainloop");
        (void)SessionMtxUnlock();
        return NSTACKX_EOK;
    }
    DFileMsg msg;
    (void)memset_s(&msg, sizeof(DFileMsg), 0, sizeof(DFileMsg));
    struct NotifyFileListStateArgs evtArg;
    evtArg.session = node->session;
    evtArg.msgType = DFILE_ON_CLEAR_POLICY_FILE_LIST;
    evtArg.msg = &msg;
    if (PostEventBlock(node->session, NotifyFilesStateEvt, &evtArg) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent failed");
        goto FAIL;
    }
    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
FAIL:
    (void)SessionMtxUnlock();
    return NSTACKX_EFAILED;
}
#ifdef DFILE_ADAPT_MTP
int32_t UpdateMtpKey(MtpSession *mtpSession, uint8_t socketIndex)
{
    (void)memset_s(&mtpSession->tlsKey[socketIndex], sizeof(mtpSession->tlsKey[socketIndex]),
        0, sizeof(mtpSession->tlsKey[socketIndex]));
    mtpSession->tlsKey[socketIndex].info.version = TLS_1_2_VERSION;
    mtpSession->tlsKey[socketIndex].info.cipher_type = TLS_CIPHER_AES_GCM_128;
    if (GetRandBytes(mtpSession->tlsKey[socketIndex].iv,
        sizeof(mtpSession->tlsKey[socketIndex].iv)) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "mtp get rand bytes failed");
        return NSTACKX_EFAILED;
    }

    if (socketIndex == 0) {
        if (memcpy_s(mtpSession->tlsKey[socketIndex].key, TLS_CIPHER_AES_GCM_128_KEY_SIZE,
            mtpSession->fileManager->key, TLS_CIPHER_AES_GCM_128_KEY_SIZE) != EOK) {
                DFILE_LOGE(TAG, "memcpy_s Encrypt key fail");
                return NSTACKX_EFAILED;
        }
    } else if (socketIndex == 1) {
        if (memcpy_s(mtpSession->tlsKey[socketIndex].key, TLS_CIPHER_AES_GCM_128_KEY_SIZE,
            mtpSession->fileManager->addPathKey, TLS_CIPHER_AES_GCM_128_KEY_SIZE) != EOK) {
                DFILE_LOGE(TAG, "memcpy_s Encrypt key fail");
                return NSTACKX_EFAILED;
        }
    }

    for (int i = 0; i < TLS_CIPHER_AES_GCM_128_SALT_SIZE; i++) {
        mtpSession->tlsKey[socketIndex].salt[i] = i;
    }
    for (int i = 0; i < TLS_CIPHER_AES_GCM_128_REC_SEQ_SIZE; i++) {
        mtpSession->tlsKey[socketIndex].rec_seq[i] = i + '0';
    }
    return NSTACKX_EOK;
}
#endif

#if defined NSTACKX_DFILE_SUPPORT_MP && defined DFILE_ADAPT_MTP
static uint8_t CanAddNewPath(DFileSession *session, NSTACKX_SessionParaMpV2 para[])
{
    if (!session->isMultiPathMtp) {
        DFILE_LOGE(TAG, "this session is not support mpv2");
        return NSTACKX_EFAILED;
    }

    if (session->mtpSessionCreateState != DFILE_MTP_CREATE_STATE_DONE) {
        DFILE_LOGE(TAG, "this client session is not in SETTING_NEGOTIATED");
        return NSTACKX_EAGAIN;
    }

    if (session->linkType[0] == para[0].linkType) {
        DFILE_LOGE(TAG, "two link type can not be same");
        return NSTACKX_EFAILED;
    }

    uint64_t expectVal = MTP_MP_PATH_NOT_INIT;
    if (!NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1], &expectVal, MTP_MP_PATH_WORKING)) {
        DFILE_LOGE(TAG, "socket %u was inited", 1);
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

typedef struct {
    PeerInfo *peerInfo;
    int32_t ret;
} SendMpRequestCtx;

static void DFileSessionSendMpRequestInner(void *arg)
{
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)arg;
    SendMpRequestCtx *ctx = (SendMpRequestCtx *)blockEvtArg->arg;
    if (IsNotNeedToRunBlockEvt(blockEvtArg->session)) {
        DFILE_LOGE(TAG, "not need to run DFileSessionSendMpRequestInner");
        goto FREE_EXIT;
    }
    if (DFileSessionSendMpRequest(ctx->peerInfo) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "DFileSessionSendMpRequest failed");
        ctx->ret = NSTACKX_EFAILED;
    }
FREE_EXIT:
    BlockEvtBreak(blockEvtArg->session);
    free(blockEvtArg);
}

uint8_t DFileSessionSendMpRequest(PeerInfo *peerInfo)
{
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = peerInfo->session->plaintBuff;
    uint8_t *sendBuff = peerInfo->session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen =
        CapsEncryptCtrlMsg(peerInfo->session) ? (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(peerInfo->session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;
    size_t frameLen = 0;
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    SettingFrame settingFramePara;
    (void)memset_s(&settingFramePara, sizeof(settingFramePara), 0, sizeof(settingFramePara));

    InitSettingFrame(peerInfo, &settingFramePara, 1);
    EncodeMpSettingFrame(encodeBuff, encodeLen, &frameLen, &settingFramePara, NSTACKX_DFILE_SESSION_MP_REQUEST);
    if (CapsEncryptCtrlMsg(peerInfo->session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, peerInfo->session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }

    PeerInfo *mainPeerInfo = SearchMpPeerInfoByIndex(peerInfo->session, 0);
    if (mainPeerInfo == NULL) {
        DFILE_LOGE(TAG, "there no find mainPeerInfo");
        return NSTACKX_EFAILED;
    }

    if (peerInfo->settingTimer == NULL) {
        EnableAddPathTimer(peerInfo, &data);
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, mainPeerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        data.errorCode = ret;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, &data);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void FillPeerInfo(DFileSession *session, const struct sockaddr_in *dstAddr,
    uint8_t socketIndex, PeerInfo *peerInfo, DFileLinkType linkType)
{
    bool isIp4 = session->socket[socketIndex]->srcAddr.sin_family == AF_INET;
    if (isIp4) {
        peerInfo->dstAddr = *dstAddr;
    } else {
        peerInfo->dstAddr6 = *(struct sockaddr_in6 *)dstAddr;
    }
    peerInfo->socketIndex = socketIndex;
    peerInfo->linkType = linkType;
}

static int32_t ClientAddMpPathInner(DFileSession *session, NSTACKX_SessionParaMpV2 para[])
{
    struct sockaddr_in6 sockAddr;
    InitSockaddr(para[0].addr, (struct sockaddr_in *)&sockAddr);
    ConnectType type = CONNECT_TYPE_NONE;

    int ret = DFileSenderInitWithTargetDev(session, (const struct sockaddr_in *)&sockAddr, &type,
        para[0].localInterfaceName, 1);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(session, 1);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "there no has invaild peerinfo");
        goto FREE_DFILE;
    }

    FillPeerInfo(session, (const struct sockaddr_in *)&sockAddr, 1, peerInfo, para[0].linkType);
    if (CheckIsSupportMtp(session, 1) != NSTACKX_TRUE) {
        DFILE_LOGE(TAG, "not support mtp, or calloc failed");
        goto FREE_DFILE;
    }
    SendMpRequestCtx *ctx = (SendMpRequestCtx *)malloc(sizeof(SendMpRequestCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "malloc ctx failed");
        goto FREE_MTP;
    }
    ctx->peerInfo = peerInfo;
    ctx->ret = NSTACKX_EOK;
    session->mtpSession->mtpSocket[1] = session->mtpSocket[1];
    if (PostEventBlock(session, DFileSessionSendMpRequestInner, ctx) != NSTACKX_EOK || ctx->ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEventBlock failed ctx->ret: %d", ctx->ret);
        goto FREE_CTX;
    }
    free(ctx);
    return NSTACKX_EOK;
FREE_CTX:
    free(ctx);
FREE_MTP:
    DestroyMtpSocket(session->mtpSession->mtpSocket[1]);
    session->mtpSession->mtpSocket[1] = NULL;
FREE_DFILE:
    CloseSocket(session->socket[1]);
    session->socket[1] = NULL;
    return NSTACKX_EFAILED;
}

static int32_t CheckEncryptKey(DFileSession *session, const uint8_t *key, uint32_t keyLen)
{
    if (keyLen == 0) {
        DFILE_LOGI(TAG, "sock 1 use noencrypt");
        return NSTACKX_EOK;
    } else {
        DFILE_LOGI(TAG, "sock 1 use encrypt");
    }

#if DFILE_SUPPORT_ENCRYPT
    if ((keyLen != AES_128_KEY_LENGTH && keyLen != CHACHA20_KEY_LENGTH) || key == NULL ||
        memcpy_s(session->fileManager->addPathKey, sizeof(session->fileManager->addPathKey), key, keyLen) != EOK) {
        DFILE_LOGE(TAG, "can't get valid key info.");
        return NSTACKX_EFAILED;
    }
    session->fileManager->addPathKeyLen = keyLen;
    if (CapsZeroCopy(session)) {
        DFILE_LOGE(TAG, "Encryption is not currently supported for zerocopy.");
        return NSTACKX_EFAILED;
    }
#else
    DFILE_LOGE(TAG, "DFile not support encrypt!");
    (void)key;
    return NSTACKX_EFAILED;
#endif

    DFILE_LOGI(TAG, "CheckEncryptKey success");
    return NSTACKX_EOK;
}

int32_t NSTACKX_DFileAddMpPath(int32_t sessionId, NSTACKX_SessionParaMpV2 para[], uint8_t paraNum, const uint8_t *key,
    uint32_t keyLen)
{
    DFILE_LOGI(TAG, "Begin to add mp path");
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }
    if (CheckSessionParaMpV2(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EINVAL;
    }
    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found by id %d", sessionId);
        goto UNLOCK;
    }
    if (CanAddNewPath(node->session, para) != NSTACKX_EOK) {
        goto UNLOCK;
    }
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (CheckEncryptKey(node->session, key, keyLen) != NSTACKX_EOK) {
        goto FAIL;
    }
    node->session->linkType[1] = para[0].linkType;
    if (node->session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        struct sockaddr_in6 sockAddr;
        if (NSTACKX_DFileAddrChkCov(para[0].addr, para[0].addrLen, &sockAddr) != NSTACKX_EOK) {
            goto FAIL;
        }
        if (DFileRecverInit(node->session, (struct sockaddr_in *)&sockAddr, 1) != NSTACKX_EOK) {
            goto FAIL;
        }
    } else if (ClientAddMpPathInner(node->session, para) != NSTACKX_EOK) {
        goto FAIL;
    }
    (void)SessionMtxUnlock();
    DFILE_LOGI(TAG, "add mp path success linktype: %u", para[0].linkType);
    return NSTACKX_EOK;

FAIL:
    NSTACKX_ATOM_CMPXHG_STRONG(&node->session->mtpMpPathStatus[1],
        &expectVal, MTP_MP_PATH_NOT_INIT);
UNLOCK:
    (void)SessionMtxUnlock();
    return NSTACKX_EFAILED;
}

static int32_t CanRemovePath(DFileSession *session, const NSTACKX_SessionParaMpV2 sessionPara[])
{
    if (session->linkType[1] != sessionPara[0].linkType) {
        DFILE_LOGE(TAG, "can't find linktype with linktype: %u", sessionPara[0].linkType);
        return NSTACKX_EFAILED;
    }
    if (session->mtpSessionCreateState != DFILE_MTP_CREATE_STATE_DONE) {
        DFILE_LOGE(TAG, "this session is not in SETTING_NEGOTIATED");
        return NSTACKX_EFAILED;
    }
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (!NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1], &expectVal, MTP_MP_PATH_DELETING)) {
        DFILE_LOGE(TAG, "socket %u is closing", 1);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void DFileRemoveMpPathMtpInner(void *arg)
{
    MtpSession *mtpSession = (MtpSession *)arg;
    uint64_t expectVal = MTP_MP_PATH_DELETING;

    DFILE_LOGI(TAG, "DFileRemoveMpPathMtpInner");
    if (CheckIfMtpSocketValid(mtpSession, 1)) {
        DestroyMtpOnlySendThread(mtpSession, 1);
        DestroyMtpOnlyRecvThread(mtpSession, 1);
        mtpSession->activePathFlags &= ~(1u << 1);
        mtpSession->dFileSession->hasReportMpAddPathConnSucc = NSTACKX_FALSE;
        mtpSession->socketCanSendData[1] = NSTACKX_FALSE;
        if (mtpSession->isTransferThreadWorking) {
            mtpSession->needToClearFlags |= (1u << 1);
        }
    }
    if (ClearPeerInfo(mtpSession->dFileSession, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "can't found peerInfo!");
    }
    RemoveMtpSocket(mtpSession->dFileSession, 1);
    mtpSession->onlySendInfo[1].canPostData = NSTACKX_FALSE;
    expectVal = MTP_MP_PATH_DELETING;
    NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[1],
        &expectVal, MTP_MP_PATH_NOT_INIT);
    DFileNotifyPathNumberChange(mtpSession->dFileSession, MP_DOUBLE_TO_SINGLE,
        mtpSession->dFileSession->linkType[1]);
}

static void DFileRemoveMpPathInner(void *arg)
{
    DFILE_LOGE(TAG, "start remove mp path");
    struct PostEvtBlockArg *blockEvtArg = (struct PostEvtBlockArg *)arg;
    if (IsNotNeedToRunBlockEvt(blockEvtArg->session)) {
        goto EXIT;
    }
    DFileSession *session = blockEvtArg->session;
    MtpSession *mtpSession = session->mtpSession;
    int32_t *ret = (int32_t *)blockEvtArg->arg;
    RemoveDFileSocket(session, 1);
    if (PthreadMutexLock(&mtpSession->transferThreadWorkingLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex lock failed");
        *ret = NSTACKX_EFAILED;
        goto EXIT;
    }
    if (mtpSession->isTransferThreadWorking) {
        if (MtpPostEvent(session->mtpSession->node, DFileRemoveMpPathMtpInner, session->mtpSession) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "PostEvent to mtpsession failed");
            uint64_t expectVal = MTP_MP_PATH_DELETING;
            NSTACKX_ATOM_CMPXHG_STRONG(&mtpSession->dFileSession->mtpMpPathStatus[1],
                &expectVal, MTP_MP_PATH_WORKING);
            *ret = NSTACKX_EFAILED;
        } else {
            *ret = NSTACKX_EOK;
        }
    } else {
        DFILE_LOGE(TAG, "DFileRemoveMpPathMtpInner direct");
        DFileRemoveMpPathMtpInner(session->mtpSession);
        *ret = NSTACKX_EOK;
    }
    (void)PthreadMutexUnlock(&mtpSession->transferThreadWorkingLock);

EXIT:
    BlockEvtBreak(blockEvtArg->session);
    free(blockEvtArg);
}

int32_t NSTACKX_RemoveMpPath(int32_t sessionId, NSTACKX_SessionParaMpV2 para[], uint8_t paraNum)
{
    int32_t ret = NSTACKX_EFAILED;
    DFILE_LOGI(TAG, "Begin to remove mp path");
    if (CheckSessionIdValid(sessionId) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "invalid sessionId %d", sessionId);
        return NSTACKX_EINVAL;
    }
    if (CheckSessionParaMpV2(para, paraNum) != NSTACKX_EOK) {
        return NSTACKX_EINVAL;
    }
    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }
    DFileSessionNode *node = GetDFileSessionNodeById((uint16_t)sessionId);
    if (CheckDFileSessionNodeValid(node) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "no session found by id %d", sessionId);
        goto EXIT;
    }
    ret = CanRemovePath(node->session, para);
    if (ret != NSTACKX_EOK) {
        goto EXIT;
    }
    DFILE_LOGI(TAG, "remove linktype: %u", para[0].linkType);

    if (PostEventBlock(node->session, DFileRemoveMpPathInner, (void *)&ret) != NSTACKX_EOK) {
        uint64_t expectVal = MTP_MP_PATH_DELETING;
        NSTACKX_ATOM_CMPXHG_STRONG(&node->session->mtpMpPathStatus[1],
            &expectVal, MTP_MP_PATH_WORKING);
        DFILE_LOGE(TAG, "PostEventBlock failed");
    }
EXIT:
    (void)SessionMtxUnlock();
    return ret;
}
#else
int32_t NSTACKX_DFileAddMpPath(int32_t sessionId, NSTACKX_SessionParaMpV2 para[], uint8_t paraNum, const uint8_t *key,
    uint32_t keyLen)
{
    (void)sessionId;
    (void)para;
    (void)paraNum;
    (void)key;
    (void)keyLen;
    DFILE_LOGE(TAG, "multipath not supported");
    return NSTACKX_EFAILED;
}

int32_t NSTACKX_RemoveMpPath(int32_t sessionId, NSTACKX_SessionParaMpV2 para[], uint8_t paraNum)
{
    (void)sessionId;
    (void)para;
    (void)paraNum;
    DFILE_LOGE(TAG, "multipath not supported");
    return NSTACKX_EFAILED;
}
#endif /* DFILE_ADAPT_MTP */
