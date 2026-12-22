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

#ifndef NSTACKX_DFILE_MTP_FILE_H
#define NSTACKX_DFILE_MTP_FILE_H

#ifdef DFILE_ADAPT_MTP
#include <stdint.h>
#include <stdbool.h>
#include "nstackx_dfile.h"
#include "nstackx_list.h"
#include "nstackx_util.h"
#include "nstackx_file_list.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_mtp_util.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MTP_FILE_STATUS_INIT = 0,
    MTP_FILE_STATUS_OPEN,
    MTP_FILE_STATUS_CLOSE,
} MtpFileStatus;

typedef enum {
    MTP_FILE_TASK_TYPE_OPEN = 1,
    MTP_FILE_TASK_TYPE_CLOSE,
} MtpFileTaskType;

typedef struct MtpFileCtx_ {
    List node;
    FileListEntry fileListEntry;
    char *realFileName; /* used only in open task */
    int32_t fd;
    uint8_t specState;
    DFileCreateDirStatus status;
    uint32_t mtpFileId;
    uint64_t ino;
    uint32_t totalBlock;
    uint32_t latestUnmarkBlock;
    uint32_t blockBitmapSize;
    uint8_t *blockBitmap;
    DFileTrans *dFileTrans;
    bool toDelIfExist;
    uint64_t totalSend;
    uint32_t blockIndex; // 初始化块序号
    uint64_t fileSendSize;
    uint64_t totalWrite;
    atomic_t refCnt;
    uint64_t totalRead;
    uint16_t transId;
    uint8_t breakFlag;
    bool notUseIoUring;
} MtpFileCtx;

typedef struct {
    MtpFileCtx *mtpFileCtxArray;
    atomic_t refCnt;
} MtpFileCtxArr;

typedef struct MtpFileTask_ {
    List list;
    MtpSession *mtpSession;
    MtpFileCtx *mtpFileCtxArray;
    uint32_t num;
    MtpFileTaskType taskType;
    uint32_t emptyFileNum;
} MtpFileTask;

void *DFileMtpFileHandle(void *arg);
MtpFileTask *CreateMtpFileOpenTask(MtpSession *mtpSession, DFileTrans *dFileTrans);
MtpFileTask *CreateMtpFileCloseTask(MtpSession *mtpSession, const int32_t *fdList,
    const uint32_t *mtpFileIdList, uint32_t fileNum);
int32_t PushMtpFileTask(MtpSession *mtpSession, MtpFileTask *mtpFileTask);
void DestroyMtpFileTask(MtpFileTask *mtpFileTask);
void PostDFileTransDestroy(void *arg);
void FreeMtpFileCtxArray(MtpFileCtxArr *fileCtxArr);
#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_FILE_H */
