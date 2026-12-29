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

#ifndef FILLP_SEMI_RELIABLE_H
#define FILLP_SEMI_RELIABLE_H

#include "fillp_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

struct FillpSemiReli {
    FILLP_INT enable;
    FILLP_BOOL lastLevelFrameExist;
    FILLP_INT lastFrameLevel;
    FILLP_UINT32 lastLevelFrameSeqNum;
    FILLP_UINT32 lastKeyFrameSeqNum;
    FILLP_UINT32 lastIframeSeqNum;
    FILLP_UINT32 gop;
    FILLP_UINT32 iFrameInterval; /* ms */
};

static inline FILLP_BOOL FillpSemiReliEnabled(const struct FillpSemiReli *semi)
{
    return (semi == FILLP_NULL_PTR) ? FILLP_FALSE : (semi->enable != 0);
}

void FillpSemiReliable(struct FillpSemiReli *semi, struct FillpFrameHandle *h,
    FILLP_CONST struct FillpPcbItem *item, FILLP_INT frameType);
void FillpSemiReliInit(struct FillpSemiReli *semi, FILLP_CONST FtMiracastVideoParams *viParams);
void FillpSemiReliDropTimeout(FILLP_CONST struct FillpSemiReli *semi, struct FillpFrameHandle *h);
void FillpSemiReliKpDrop(struct FillpFrameHandle *h, FILLP_CONST struct FillpFrameItem *frame,
    FILLP_CONST struct FillpSemiReli *semi);

#ifdef __cplusplus
}
#endif

#endif
