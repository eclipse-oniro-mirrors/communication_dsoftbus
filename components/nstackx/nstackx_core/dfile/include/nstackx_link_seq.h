/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#pragma once

#ifndef NSTACKX_LINK_SEQ_H
#define NSTACKX_LINK_SEQ_H

#include "nstackx_dfile_frame.h"
#include "nstackx_util.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LINK_SEQ_ERROR_MUTEX                    (-1)
#define LINK_SEQ_ERROR_TOO_LARGE                (-2)
#define LINK_SEQ_ERROR_NOT_EXIST                (-3)
#define LINK_SEQ_ERROR_BEYOND_RANGE             (-4)
#define LINK_SEQ_ERROR_DUPLICATE                (-5)
#define LINK_SEQ_ERROR_NO_MEMORY                (-6)

typedef struct LinkStructBase {
    pthread_mutex_t mutex;
    void (*destructor)(struct LinkStructBase *);
} LinkStructBase;

LinkStructBase *LinkMapInit(int32_t type);
void LinkMapClean(LinkStructBase *p);

/* receiver */
typedef DataRetryUnitZS LinkSeqInterval;

int32_t LinkReceiveFrame(LinkStructBase *p, uint32_t seq);
uint32_t LinkGetIntervals(LinkStructBase *p, LinkSeqInterval **parr, uint32_t *pnr, uint32_t *plast);
uint32_t LinkNumIntervals(LinkStructBase *p);
bool LinkHaveInterval(LinkStructBase *p);

/* sender */
uint32_t LinkAddSeqOne(LinkStructBase *p, uint16_t tid, uint16_t fid, uint32_t bseq);
uint32_t LinkQueryLast(LinkStructBase *p, uint16_t *tid, uint16_t *fid, uint32_t *bseq);
int32_t LinkQuerySeq(LinkStructBase *p, uint32_t seq, uint16_t *tid, uint16_t *fid, uint32_t *bseq);
bool LinkBeyondRange(LinkStructBase *p, uint32_t seq);
void LinkEraseSeqUntil(LinkStructBase *p, uint32_t seq);
void DeleteSeqInRbtree(LinkStructBase *p, uint32_t seq);


#ifdef __cplusplus
}
#endif

#endif
