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

#include "fillp_semi_reliable.h"
#include "fillp_common.h"
#include "fillp_dfx.h"

#define FILLP_SEMI_RELI_DEFAULT_GOP 300
#define FILLP_SEMI_RELI_DEFAULT_FPS 60
/* deviation of the i frame interval, the unit is ms */
#define FILLP_SEMI_RELI_I_FRAME_DEVIATION 1000
/* get i frame interval by gop and fps. the unit is ms */
#define FILLP_SEMI_RELI_I_FRAME_INTERVAL(_gop, _fps) ((((_gop) * 1000U) / (_fps)) + FILLP_SEMI_RELI_I_FRAME_DEVIATION)

#ifdef __cplusplus
extern "C" {
#endif

void FillpSemiReliKpDrop(struct FillpFrameHandle *h, FILLP_CONST struct FillpFrameItem *frame,
    FILLP_CONST struct FillpSemiReli *semi)
{
    FILLP_UINT32 dropCnt;
    FILLP_UINT32 dropBeginSeq;

    if (frame == FILLP_NULL_PTR) {
        // the buffer is full, just drop all the p frame.
        dropCnt = FillpFrameDropAllPFrame(h, semi->lastKeyFrameSeqNum);
        FILLP_LOGINF("drop %u p frame!", dropCnt);
        return;
    }

    FILLP_LOGDBG("unsent frame cnt: %u, drop until %u", h->frameList.size, frame->info.seqNum);

    if ((frame->info.frameType == VIDEO_I) && (h->dropFramesUntilNewIFrame == FILLP_TRUE)) {
        dropBeginSeq = semi->lastIframeSeqNum;
    } else {
        dropBeginSeq = semi->lastKeyFrameSeqNum + frame->frameKeepCnt;
    }

    dropCnt = FillpFrameDropUnsentFrame(h, dropBeginSeq, (FILLP_UINT32)frame->info.seqNum);
    if (dropCnt > 0) {
        FILLP_LOGINF("drop %u frame!", dropCnt);
        FillpDfxPktNotify(FILLP_GET_SOCKET((struct FillpPcb *)frame->firstItem->fpcb)->index,
            FILLP_DFX_PKT_SEMI_RELIABLE_DROP, dropCnt);
    }
}

static void FillpSemiReliDrop(struct FillpFrameHandle *h, FILLP_CONST struct FillpFrameItem *frame,
    FILLP_CONST struct FillpSemiReli *semi, FILLP_BOOL dropAllUntilNextIFrame)
{
    FILLP_UINT32 dropCnt;
    FILLP_UINT32 dropUntilSeq;

    if (h->keyFrameMode == FT_KEY_FRAME_MODE_P_FRAME) {
        FillpSemiReliKpDrop(h, frame, semi);
        return;
    }

    if (h->keyFrameMode != FT_KEY_FRAME_MODE_NORMAL) {
        return;
    }

    if (frame == FILLP_NULL_PTR) {
        dropUntilSeq = semi->lastIframeSeqNum;
    } else {
        dropUntilSeq = (FILLP_UINT32)frame->info.seqNum;
    }

    if (dropAllUntilNextIFrame) {
        dropUntilSeq += semi->gop;
    }

    FILLP_LOGDBG("unsent frame cnt: %u, drop until %u, drop until next key frame: %u",
        h->frameList.size, dropUntilSeq, dropAllUntilNextIFrame);

    dropCnt = FillpFrameDropUnsentFrame(h, semi->lastIframeSeqNum, dropUntilSeq);
    if (dropCnt > 0) {
        FILLP_LOGINF("drop %u frame!", dropCnt);
        h->dropAllUntilNextIFrame = dropAllUntilNextIFrame;
        if (frame != FILLP_NULL_PTR) {
            FillpDfxPktNotify(FILLP_GET_SOCKET((struct FillpPcb *)frame->firstItem->fpcb)->index,
                FILLP_DFX_PKT_SEMI_RELIABLE_DROP, dropCnt);
        }
    }
}

void FillpSemiReliDropTimeout(FILLP_CONST struct FillpSemiReli *semi, struct FillpFrameHandle *h)
{
    if (!FillpSemiReliEnabled(semi)) {
        return;
    }

    FillpSemiReliDrop(h, FILLP_NULL_PTR, semi, FILLP_TRUE);
}

void FillpSemiReliable(struct FillpSemiReli *semi, struct FillpFrameHandle *h,
    FILLP_CONST struct FillpPcbItem *item, FILLP_INT frameType)
{
    if (!FillpSemiReliEnabled(semi) || (item->frame == FILLP_NULL_PTR) ||
        !FILLP_FRAME_IS_VIDEO(item->frame->info.frameType)) {
        return;
    }

    // handle the quality layer frame
    if ((semi->lastLevelFrameExist == FILLP_TRUE) &&
        (semi->lastLevelFrameSeqNum != (FILLP_UINT32)item->frame->info.seqNum) &&
        (item->frame->info.level == 0)) {
        (void)FillpFrameDropLastHighLevelFrame(h, semi->lastLevelFrameSeqNum, semi->lastFrameLevel);
        semi->lastLevelFrameExist = FILLP_FALSE;
    }

    if ((item->frame->info.level != 0) && ((semi->lastLevelFrameSeqNum != (FILLP_UINT32)item->frame->info.seqNum) ||
        ((semi->lastLevelFrameSeqNum == (FILLP_UINT32)item->frame->info.seqNum) &&
         (item->frame->info.level != semi->lastFrameLevel)))) {
        semi->lastLevelFrameSeqNum = (FILLP_UINT32)item->frame->info.seqNum;
        semi->lastFrameLevel = item->frame->info.level;
        semi->lastLevelFrameExist = FILLP_TRUE;
    }

    if ((frameType == VIDEO_P) || (item->frame->info.level != 0)) {
        return;
    }

    if (frameType == VIDEO_P_KEY) {
        if (semi->lastKeyFrameSeqNum == (FILLP_UINT32)item->frame->info.seqNum) {
            return;
        }
        FillpDisableFrameTimer((struct FillpPcb *)item->fpcb);
        FillpEnableFrameTimer((struct FillpPcb *)item->fpcb);
        FillpSemiReliDrop(h, item->frame, semi, FILLP_FALSE);
        semi->lastKeyFrameSeqNum = (FILLP_UINT32)item->frame->info.seqNum;
        return;
    }

    if ((frameType != VIDEO_I) || (semi->lastIframeSeqNum == (FILLP_UINT32)item->frame->info.seqNum)) {
        return;
    }

    FillpDisableFrameTimer((struct FillpPcb *)item->fpcb);
    FillpEnableFrameTimer((struct FillpPcb *)item->fpcb);

    FillpSemiReliDrop(h, item->frame, semi, FILLP_FALSE);
    semi->lastIframeSeqNum = (FILLP_UINT32)item->frame->info.seqNum;
    semi->lastKeyFrameSeqNum = semi->lastIframeSeqNum;
}

static void FillpSemiReliInitIframeInterval(struct FillpSemiReli *semi,
    FILLP_CONST FtMiracastVideoParams *viParams)
{
    if (viParams->fps != 0 && viParams->gop != 0) {
        semi->iFrameInterval = FILLP_SEMI_RELI_I_FRAME_INTERVAL(viParams->gop, viParams->fps);
        semi->gop = viParams->gop;
        FILLP_LOGDTL("set i frame interval to %u ms, fps: %hu, gop: %u",
            semi->iFrameInterval, viParams->fps, semi->gop);
    } else {
        semi->iFrameInterval = FILLP_SEMI_RELI_I_FRAME_INTERVAL(
            FILLP_SEMI_RELI_DEFAULT_GOP, FILLP_SEMI_RELI_DEFAULT_FPS);
        semi->gop = FILLP_SEMI_RELI_DEFAULT_GOP;
        FILLP_LOGDTL("set defualt i frame interval to %u ms, fps: %u, gop: %u",
            semi->iFrameInterval, FILLP_SEMI_RELI_DEFAULT_FPS, semi->gop);
    }
}

void FillpSemiReliInit(struct FillpSemiReli *semi, FILLP_CONST FtMiracastVideoParams *viParams)
{
    if (FillpSemiReliEnabled(semi)) {
        FillpSemiReliInitIframeInterval(semi, viParams);
    }
}

#ifdef __cplusplus
}
#endif
