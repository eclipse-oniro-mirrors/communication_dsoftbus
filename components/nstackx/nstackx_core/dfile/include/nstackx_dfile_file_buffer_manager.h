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

#ifndef NSTACKX_DFILE_FILE_BUFFER_MANAGER_H
#define NSTACKX_DFILE_FILE_BUFFER_MANAGER_H

#ifdef DFILE_ADAPT_MTP

#include <pthread.h>
#include "nstackx_dfile_mtp_file.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_mtp_util.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    List node;
    uint8_t *buf;
    uint32_t bufLen;
    uint32_t usedLen;
    uint64_t fileIno;
    uint16_t blockIndex;
    uint16_t occupyCount;
    atomic_t available;
    uint8_t fileReadFailed : 1;
    pthread_mutex_t fileReadMutex;
    pthread_cond_t fileReadCondition;
} FileBufItem;

typedef struct {
    List buffers;
    uint32_t bufCount;
    uint32_t sessionCount;
} FileBufferManager;

typedef struct {
    MtpFileCtx *targetFileCtx;
    FileBufItem *bufItem;
} BufItemResult;

void InitBufferManager(void);
void CreateBuffItemIfNeeded(MtpSession *mtpSession);
void FreeBuffItemIfNeeded(MtpSession *mtpSession);
void GetBuffItem(MtpTransferTask *mtpTransTask, FileBufItem *toReturnBufItem, MtpFileCtx *nextCtx,
                 BufItemResult *bufItemResult);
void ReturnBufItem(FileBufItem *bufItem);

#ifdef __cplusplus
}
#endif
#endif /* DFILE_ADAPT_MTP */
#endif /* #ifndef NSTACKX_DFILE_FILE_BUFFER_MANAGER_H */
