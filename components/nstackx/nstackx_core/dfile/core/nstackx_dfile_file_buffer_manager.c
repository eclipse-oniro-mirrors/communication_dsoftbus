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

#ifdef DFILE_ADAPT_MTP

#include "nstackx_error.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_mtp.h"

#define TAG "nStackxFileBufManager"
#define MAX_SHARE_BUF_SESSION_NUM 8

static FileBufferManager g_fileBufManager;
static pthread_mutex_t g_fileBufManagerMutex = PTHREAD_MUTEX_INITIALIZER;

void InitBufferManager(void)
{
    ListInitHead(&g_fileBufManager.buffers);
    g_fileBufManager.sessionCount = 0;
    g_fileBufManager.bufCount = 0;
}

static FileBufItem *CreateBufItem(void)
{
    FileBufItem *bufItem = calloc(1, sizeof(FileBufItem));
    if (bufItem == NULL) {
        DFILE_LOGE(TAG, "malloc bufItem failed");
        return NULL;
    }
    uint8_t *buf = calloc(FILE_BLOCK_SIZE, sizeof(uint8_t));
    if (buf == NULL) {
        DFILE_LOGE(TAG, "malloc buf in bufItem failed");
        goto L_ERR_BUF_MALLOC_FAILED;
    }
    bufItem->bufLen = FILE_BLOCK_SIZE;
    bufItem->buf = buf;
    if (PthreadMutexInit(&bufItem->fileReadMutex, NULL) != 0) {
        DFILE_LOGE(TAG, "bufItem fileReadMutex init failed");
        goto L_ERR_MUTEX_INIT_FAILED;
    }
    if (pthread_cond_init(&bufItem->fileReadCondition, NULL) != 0) {
        DFILE_LOGE(TAG, "bufItem fileReadCondition init failed");
        goto L_ERR_CONF_INTI_FAILED;
    }
    NSTACKX_ATOM_SET(&(bufItem->available), 0);
    return bufItem;

L_ERR_CONF_INTI_FAILED:
    PthreadMutexDestroy(&bufItem->fileReadMutex);
L_ERR_MUTEX_INIT_FAILED:
    free(bufItem->buf);
L_ERR_BUF_MALLOC_FAILED:
    free(bufItem);
    return NULL;
}

static void DestroyBufItem(FileBufItem *bufItem)
{
    free(bufItem->buf);
    PthreadMutexDestroy(&bufItem->fileReadMutex);
    (void)pthread_cond_destroy(&bufItem->fileReadCondition);
    bufItem->buf = NULL;
    free(bufItem);
}

void CreateBuffItemIfNeeded(MtpSession *mtpSession)
{
    uint32_t maxbufNum = MAX_SHARE_BUF_SESSION_NUM > GetMaxParallelSendingNum() ? GetMaxParallelSendingNum() : 0;
    if (mtpSession->sessionType != MTP_SESSION_TYPE_CLIENT || mtpSession->unorderTransSupport == 0 || maxbufNum == 0) {
        mtpSession->unorderTransBackoff = 1;
        mtpSession->useFileBufManager = 0;
        return;
    }

    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock mutex failed");
        mtpSession->unorderTransBackoff = 1;
        return;
    }

    if (g_fileBufManager.bufCount < maxbufNum) {
        FileBufItem *bufItem = CreateBufItem();
        if (bufItem == NULL) {
            mtpSession->unorderTransBackoff = 1;
            (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
            return;
        }
        ListInsertTail(&g_fileBufManager.buffers, &bufItem->node);
        g_fileBufManager.bufCount++;
        DFILE_LOGI(TAG, "created a bufitem, now has %d items in total", g_fileBufManager.bufCount);
    }

    mtpSession->useFileBufManager = 1;
    g_fileBufManager.sessionCount++;
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
}

void FreeBuffItemIfNeeded(MtpSession *mtpSession)
{
    if (mtpSession->useFileBufManager == 0) {
        return;
    }
    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock mutex failed");
        return;
    }
    g_fileBufManager.sessionCount--;
    if (g_fileBufManager.bufCount <= g_fileBufManager.sessionCount) {
        (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
        return;
    }

    List *pos = NULL, *temp = NULL;
    FileBufItem *bufItem = NULL;
    bool releaseBufItem = false;
    LIST_FOR_EACH_SAFE(pos, temp, &g_fileBufManager.buffers) {
        bufItem = (FileBufItem *)pos;
        if (bufItem->occupyCount == 0) {
            g_fileBufManager.bufCount--;
            ListRemoveNode(&bufItem->node);
            DestroyBufItem(bufItem);
            releaseBufItem = true;
            DFILE_LOGI(TAG, "bufItem free a bufitem remain %d", g_fileBufManager.bufCount);
            if (g_fileBufManager.bufCount <= g_fileBufManager.sessionCount) {
                break;
            }
        }
    }
    if (!releaseBufItem) {
        DFILE_LOGE(TAG, "no available bufitem to free");
    }
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
}

void ReturnBufItem(FileBufItem *bufItem)
{
    if (bufItem == NULL) {
        return;
    }
    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock FileBufManager mutex failed");
        bufItem->occupyCount--;
        return;
    }
    bufItem->occupyCount--;
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
}

static bool ReturnBufItemIfReadFileFailed(FileBufItem *bufItem)
{
    bool ret = false;
    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock FileBufManager mutex failed");
        bufItem->occupyCount--;
        return true;
    }
    if (bufItem->fileReadFailed) {
        bufItem->occupyCount--;
        ret = true;
    }
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
    return ret;
}

static inline void ResetBufItemResult(BufItemResult *bufItemResult)
{
    bufItemResult->bufItem = NULL;
    bufItemResult->targetFileCtx = NULL;
}

static void WaitBufItemAvailable(FileBufItem *targetItemNeedWait, MtpFileCtx *targetCtx, BufItemResult *bufItemResult)
{
    if (PthreadMutexLock(&targetItemNeedWait->fileReadMutex) != 0) {
        DFILE_LOGE(TAG, "lock targetItemNeedWait mutex failed");
        return;
    }

    bufItemResult->bufItem = targetItemNeedWait;
    bufItemResult->targetFileCtx = targetCtx;
    if (NSTACKX_ATOM_FETCH(&(targetItemNeedWait->available))) {
        (void)PthreadMutexUnlock(&targetItemNeedWait->fileReadMutex);
        return;
    }

    // wait for file data ready
    int waitRet = pthread_cond_wait(&targetItemNeedWait->fileReadCondition, &targetItemNeedWait->fileReadMutex);
    if (waitRet != 0) {
        ResetBufItemResult(bufItemResult);
        ReturnBufItem(targetItemNeedWait);
        (void)PthreadMutexUnlock(&targetItemNeedWait->fileReadMutex);
        return;
    }
    if (ReturnBufItemIfReadFileFailed(targetItemNeedWait)) {
        ResetBufItemResult(bufItemResult);
    }
    (void)PthreadMutexUnlock(&targetItemNeedWait->fileReadMutex);
    return;
}

static void SearchPotentialBufItem(MtpTransferTask *mtpTransTask, FileBufItem **targetItem,
                                   FileBufItem **targetItemNeedWait, FileBufItem **freeItem, MtpFileCtx **targetCtx)
{
    FileBufItem *bufItem = NULL;
    List *pos = NULL;
    LIST_FOR_EACH(pos, &g_fileBufManager.buffers) {
        bufItem = (FileBufItem *)pos;
        if (bufItem->occupyCount == 0) {
            *freeItem = bufItem;
        }
        MtpFileCtx *ctx = GetUnorderTransInfoByIno(&mtpTransTask->unorderTransInfo, bufItem->fileIno);
        if (ctx == NULL) {
            continue;
        }
        if (IsMtpFileBlockMarked(ctx, bufItem->blockIndex)) {
            continue;
        }
        if (bufItem->fileReadFailed) {
            DFILE_LOGE(TAG, "A File cannot read detected  %u", bufItem->blockIndex);
            *freeItem = NULL;
            *targetItemNeedWait = NULL;
            return;
        }
        *targetCtx = ctx;
        if (NSTACKX_ATOM_FETCH(&(bufItem->available))) {
            *targetItem = bufItem;
            break;
        }
        *targetItemNeedWait = bufItem;
    }
}

static uint32_t ReadFileDataIntoBuffItem(FileBufItem *bufItem, MtpFileCtx *mtpFileCtx)
{
    int64_t toRead = 0;
    int64_t alreadyRead = 0;
    int64_t offset = ((int64_t)bufItem->blockIndex) * FILE_BLOCK_SIZE;
    if (bufItem->blockIndex == mtpFileCtx->totalBlock - 1) {
        toRead = mtpFileCtx->fileListEntry.fileSize - offset;
    } else {
        toRead = FILE_BLOCK_SIZE;
    }

    do {
        int readRet = pread64(mtpFileCtx->fd, &bufItem->buf[alreadyRead], (size_t)(toRead - alreadyRead),
                              (off_t)(offset + alreadyRead));
        if (readRet < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                continue;
            }
            DFILE_LOGE(TAG, "read file failed: ret %d errno %d", readRet, errno);
            return NSTACKX_EFAILED;
        } else if (readRet == 0) {
            DFILE_LOGE(TAG, "read file failed: ret %d", readRet);
            break;
        }
        alreadyRead += readRet;
        DFILE_LOGD(TAG, "read set fid%u already%u, total%u", mtpFileCtx->fileListEntry.fileId,  alreadyRead, toRead);
    } while (alreadyRead < toRead);

    bufItem->usedLen = alreadyRead;
    return NSTACKX_EOK;
}

static uint32_t PrepareBufItem(FileBufItem *bufItem, MtpFileCtx *mtpFileCtx)
{
    uint32_t ret = ReadFileDataIntoBuffItem(bufItem, mtpFileCtx);
    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock mutex failed");
    }
    if (ret != NSTACKX_EOK) {
        bufItem->fileReadFailed = 1;
        bufItem->occupyCount--;
    } else {
        NSTACKX_ATOM_SET(&(bufItem->available), 1);
    }
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
    if (PthreadMutexLock(&bufItem->fileReadMutex)) {
        DFILE_LOGE(TAG, "lock fileReadMutex failed");
        if (ret == NSTACKX_EOK) {
            ReturnBufItem(bufItem);
        }
        return NSTACKX_EFAILED;
    }

    (void)pthread_cond_broadcast(&bufItem->fileReadCondition);
    (void)PthreadMutexUnlock(&bufItem->fileReadMutex);
    return ret;
}

void GetBuffItem(MtpTransferTask *mtpTransTask, FileBufItem *toReturnBufItem, MtpFileCtx *nextCtx,
                 BufItemResult *bufItemResult)
{
    ResetBufItemResult(bufItemResult);

    if (PthreadMutexLock(&g_fileBufManagerMutex) != 0) {
        DFILE_LOGE(TAG, "lock mutex failed");
        mtpTransTask->mtpSession->unorderTransBackoff = 1;
        return;
    }

    FileBufItem *targetItemNeedWait = NULL;
    FileBufItem *freeItem = NULL, *targetItem = NULL;
    MtpFileCtx *targetCtx = NULL;

    if (toReturnBufItem != NULL) {
        toReturnBufItem->occupyCount--;
    }

    SearchPotentialBufItem(mtpTransTask, &targetItem, &targetItemNeedWait, &freeItem, &targetCtx);
    if (targetItem != NULL) {
        targetItem->occupyCount++;
        (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
        bufItemResult->bufItem = targetItem;
        bufItemResult->targetFileCtx = targetCtx;
        return;
    }
    if (targetItemNeedWait != NULL) {
        targetItemNeedWait->occupyCount++;
        (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
        WaitBufItemAvailable(targetItemNeedWait, targetCtx, bufItemResult);
        return;
    }
    if (freeItem != NULL) {
        if (nextCtx->latestUnmarkBlock < nextCtx->totalBlock) {
            freeItem->occupyCount++;
            NSTACKX_ATOM_SET(&(freeItem->available), 0);
            freeItem->fileReadFailed = 0;
            freeItem->fileIno = nextCtx->ino;
            freeItem->blockIndex = nextCtx->latestUnmarkBlock;
        } else {
            DFILE_LOGE(TAG, "no file to read while attempt to get a free bufItem");
            (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
            return;
        }
        (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
        bufItemResult->bufItem = freeItem;
        bufItemResult->targetFileCtx = nextCtx;
        if (PrepareBufItem(freeItem, nextCtx) != NSTACKX_EOK) {
            ResetBufItemResult(bufItemResult);
        }
        return;
    }
    DFILE_LOGE(TAG, "No Free Buff available");
    (void)PthreadMutexUnlock(&g_fileBufManagerMutex);
}

#endif /* DFILE_ADAPT_MTP */