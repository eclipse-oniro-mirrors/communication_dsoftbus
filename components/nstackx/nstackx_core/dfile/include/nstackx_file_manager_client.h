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

#ifndef NSTACKX_FILE_MANAGER_CLIENT_H
#define NSTACKX_FILE_MANAGER_CLIENT_H

#include "nstackx_file_manager.h"
#include "nstackx_list.h"

#define BITS_PER_UINT8           8U
#define BITS_PER_DWORD           32U

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t size;
    uint16_t count;
    uint8_t mem[0];
} BitMap;

static inline size_t BitMapBytes(uint32_t count)
{
    uint32_t n = count / BITS_PER_UINT8;
    if (count % BITS_PER_UINT8) {
        n++;
    }

    return sizeof(BitMap) + sizeof(uint8_t) * n;
}

static inline void *BitMapBase(BitMap *bm)
{
    return (uint8_t *)bm - bm->size * bm->count;
}

static inline void BitMapSet(BitMap *bm, uint16_t i)
{
    bm->mem[i / BITS_PER_UINT8] |= ((uint8_t)1 << (i % BITS_PER_UINT8));
}

static inline uint8_t BitMapAllSet(BitMap *bm)
{
    uint32_t num = bm->count / BITS_PER_UINT8;
    if (bm->count % BITS_PER_UINT8) {
        num++;
    }

    for (uint32_t i = 0; i < num; i++) {
        if (bm->mem[i] != 0xFF) {
            return NSTACKX_FALSE;
        }
    }
    return NSTACKX_TRUE;
}

int32_t ConvertErrCode(int32_t error);

void SendTaskProcess(FileManager *fileManager, FileListTask *fileList);

void ClearSendFileList(FileManager *fileManager, FileListTask *fileList);

int32_t InitSendBlockLists(FileManager *fileManager);

uint32_t GetMaxSendListSize(ConnectType connType, const DFileSession *session);

uint16_t GetSendListNum(ConnectType connType, const DFileSession *session);

void ClearSendFrameList(FileManager *fileManager);

int32_t FileInfoReadInit(DFileSession *session, FileInfo *fileInfo);

char *DFileRealPath(const DFileSession *session, const char *path, char *relPathRes);

#ifdef __cplusplus
}
#endif

#endif
