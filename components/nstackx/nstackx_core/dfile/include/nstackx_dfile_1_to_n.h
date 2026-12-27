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

#ifndef NSTACKX_DFILE_1_TO_N_H
#define NSTACKX_DFILE_1_TO_N_H

#include "stdint.h"
#include "stdbool.h"

#ifdef DFILE_ADAPT_MTP
#include "nstackx_dfile_mtp_file.h"
#ifdef __cplusplus
extern "C" {
#endif

#define FILE_BLOCK_SIZE (1024 * 1024 * 4)  // 4 MB
#define MCAST_MAX_MSG_SIZE 1300
#define MCAST_FILE_BLOCK_SIZE (MCAST_MAX_MSG_SIZE - GCM_ADDED_LEN)
#define MSG_SIZE_MCAST (MCAST_FILE_BLOCK_SIZE - sizeof(McastFileDataFrame))
#define MCAST_BLOCK_COUNT ((FILE_BLOCK_SIZE + MSG_SIZE_MCAST - 1) / MSG_SIZE_MCAST)
#define MCAST_PACKET_BITMAP_SIZE ((MCAST_BLOCK_COUNT + 7) / 8)
#define UINT8_BITWIDTH_SHIFT 3
#define UINT8_BITWIDTH_MASK 0x07
#define UINT8_BITWIDTH_MAX_INDEX 7
typedef struct {
    MtpFileCtx **searchTable;
    int ctxTotal;
    int ctxCount;
    MtpFileCtx *cacheCtx;
} FileUnorderTransInfo;

bool Get1vNOptimiState(void);
uint32_t GetMaxParallelSendingNum(void);
bool CanParallelTx(DFileSession *session);
void FileTransCloseNotify(uint16_t sessionId);

void MarkMtpFileBlock(MtpFileCtx *dFileCtx, uint32_t blockIndex);
bool IsMtpFileBlockMarked(MtpFileCtx *dFileCtx, uint32_t blockIndex);
void AddFileCtxToUnorderTransInfo(FileUnorderTransInfo *info, MtpFileCtx *fileCtx);
int32_t InitFileUnorderTransInfo(FileUnorderTransInfo *info, int ctxTotal);
void SortFileUnorderTransInfo(FileUnorderTransInfo *info);
MtpFileCtx *GetUnorderTransInfoByIno(FileUnorderTransInfo *info, uint64_t ino);

static inline void DestroyFileUnorderTransInfoContent(FileUnorderTransInfo *info)
{
    free(info->searchTable);
    info->searchTable = NULL;
}
static inline bool IsMtpFileAllMarked(MtpFileCtx *dFileCtx)
{
    return dFileCtx->latestUnmarkBlock >= dFileCtx->totalBlock;
}

#define BITS_PER_UINT32    32
#define BIT_INDEX_MASK     0x1F    // i & 0x1F → 0~31
#define BIT_INDEX_SHIFT    5       // i >> 5  → i / 32
#endif /* DFILE_ADAPT_MTP */

int32_t DFileSet1vNOptimi(const void *value, uint32_t valLen);
int32_t DFileGet1vNOptimiState(void *value, uint32_t valLen);
int32_t DFileSetMaxParallelSendingNum(const void *value, uint32_t valLen);
int32_t DFileGetMaxParallelSendingNum(void *value, uint32_t valLen);

#ifdef __cplusplus
}
#endif

#endif /* NSTACKX_DFILE_1_TO_N_H */

