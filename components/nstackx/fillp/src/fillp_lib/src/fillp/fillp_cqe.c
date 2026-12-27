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

#ifdef FILLP_SUPPORT_CQE

#include "fillp_cqe.h"
#include "fillp_common.h"

#define FILLP_FRAME_INTERVAL_MAX  (1 << 15)
#define FILLP_FRAME_EVT_DEC_LAST_TIME  (3 * 1000 * 1000)
#define FILLP_MAX_TX_FRAME_INTERVAL 66 /* ms, the frame interval indicating the stillness of the source,
                                        * same as the value in the codec */
#define FILLP_CONTINOUS_LARGER_TX_FRAME_INTVL_CNT 3 /* the max the coutinous count of tx frame interval > 66ms to
                                                     * reset the record of the frame interval */

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
#include "spunge_assist_msg_box.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

static inline FILLP_UINT16 FillpFrameGetTxInterval(FILLP_CONST FtSockCqe *cqe,
    FILLP_CONST struct FillpFrameInfo *info)
{
    if (info->txTimestamp == 0 || cqe->lastFrameTxTimestamp == 0 || info->txTimestamp < cqe->lastFrameTxTimestamp) {
        return 0;
    }

    return (FILLP_UINT16)FILLP_UTILS_US2MS(info->txTimestamp - cqe->lastFrameTxTimestamp);
}

static void FillpCqeStroeFrameIntvl(FtSockCqe *cqe, FILLP_CONST struct FillpFrameInfo *info,
    FILLP_UINT16 recvFrameIntvl)
{
    cqe->frameIntvl[cqe->frameIntvlCursor] = recvFrameIntvl;
    if (cqe->frameIntvl[cqe->frameIntvlCursor] == 0) {
        FILLP_LOGDBG("frameIntvl zero: %lld:%lld", info->lastPktRxTime, cqe->frameRecvTimestamp);
    }
    FILLP_LOGINF("frameIntvl : %u:%u pkt:%u", cqe->frameIntvlCursor, cqe->frameIntvl[cqe->frameIntvlCursor],
                                              info->seqNum);

    cqe->frameIntvlCursor = (FILLP_UINT16)((cqe->frameIntvlCursor + 1) % (FILLP_INT)cqe->frameIntvlCnt);
    if (cqe->frameIntvlCursor > cqe->frameIntvlStage) {
        /* At the beginning of the algofithm, the data should be collected.
           only when the data is ready, trigger the timer to handle the data. */
        cqe->frameIntvlStage = cqe->frameIntvlCursor;
        if (cqe->frameIntvlStage == (cqe->frameIntvlCnt - 1)) {
            FillpEnableJitterDetTimer(cqe->pcb);
        }
    }
}

void FillpFrameRxhandle(void *cbArg, FILLP_CONST struct FillpFrameInfo *info)
{
    FtSockCqe *cqe = (FtSockCqe *)cbArg;
    if ((cqe == FILLP_NULL_PTR) || (info == FILLP_NULL_PTR) ||
        (cqe->frameIntvlCnt == 0) || (cqe->frameIntvl == FILLP_NULL_PTR)) {
        return;
    }

    if (cqe->followingFrame == FILLP_FALSE) {
        cqe->frameRecvTimestamp = info->lastPktRxTime;
        cqe->followingFrame = FILLP_TRUE;
        cqe->lastFrameTxTimestamp = info->txTimestamp;
        return;
    }

    FILLP_UINT16 sendFrameIntvl = FillpFrameGetTxInterval(cqe, info);
    if (sendFrameIntvl < FILLP_MAX_TX_FRAME_INTERVAL) {
        cqe->frameLargerTxIntvlCnt = 0;
        FILLP_UINT16 recvFrameIntvl = (FILLP_UINT16)FILLP_UTILS_US2MS(info->lastPktRxTime - cqe->frameRecvTimestamp);
        if (recvFrameIntvl < FILLP_FRAME_INTERVAL_MAX) {
            FillpCqeStroeFrameIntvl(cqe, info, recvFrameIntvl);
        }
    } else {
        cqe->frameLargerTxIntvlCnt++;
        FILLP_LOGDTL("the tx frame interval is too big, continous cnt: %u, last time: %u, cur seq: %u, cur time: %u",
            cqe->frameLargerTxIntvlCnt, cqe->lastFrameTxTimestamp, info->seqNum, info->txTimestamp);
        if (cqe->frameLargerTxIntvlCnt >= FILLP_CONTINOUS_LARGER_TX_FRAME_INTVL_CNT) {
            FILLP_LOGDTL("reset the recorded frame interval when %u tx frame interval are larger than %ums",
                cqe->frameLargerTxIntvlCnt, FILLP_MAX_TX_FRAME_INTERVAL);
            FillpDisableJitterDetTimer(cqe->pcb);
            FillpCqeAlgoRestart(cqe);
        }
    }

    cqe->frameRecvTimestamp = info->lastPktRxTime;
    cqe->lastFrameTxTimestamp = info->txTimestamp;
}

void FillpSockCqeDisable(FtSockCqe *cqe)
{
    if (cqe != FILLP_NULL_PTR) {
        if (cqe->frameIntvl != FILLP_NULL_PTR) {
            SpungeFree(cqe->frameIntvl, SPUNGE_ALLOC_TYPE_CALLOC);
            cqe->frameIntvl = FILLP_NULL_PTR;
        }

        if (cqe->pcb != FILLP_NULL_PTR) {
            FillpDisableJitterDetTimer(cqe->pcb);
        }
        SpungeFree(cqe, SPUNGE_ALLOC_TYPE_MALLOC);
    }
}

FtSockCqe *FillpSockCqeEnable(FtSockCqe *cqe)
{
    FILLP_INT ret;
    FtCqeParams para;

    if (cqe != FILLP_NULL_PTR) {
        FillpSockCqeDisable(cqe);
    }

    cqe = (FtSockCqe *)SpungeAlloc(1, sizeof(FtSockCqe), SPUNGE_ALLOC_TYPE_MALLOC);
    if (cqe == FILLP_NULL_PTR) {
        FILLP_LOGERR("fail to alloc memory.");
        return FILLP_NULL_PTR;
    }

    (void)memset_s(cqe, sizeof(FtSockCqe), 0, sizeof(FtSockCqe));
    (void)memset_s(&para, sizeof(FtCqeParams), 0, sizeof(FtCqeParams));
    para.type = FT_CQE_ALG_FRAME_INTVL;
    para.p.algo1.sampleWinLen = FILLP_CQE_SAMPLE_WIN_LEN;
    para.p.algo1.evtHoldTime = FT_FRAME_EVT_MIN_HOLD_TIME;
    para.p.algo1.num = FILLP_CQE_THRESHOLD_COUNT;
    para.p.algo1.param[0] = FILLP_CQE_THRESHOLD_DEFAULT_LOW;
    para.p.algo1.param[1] = FILLP_CQE_THRESHOLD_DEFAULT_HIGH;

    ret = FillpCqeAlgoInit(cqe, &para);
    if (ret != ERR_OK) {
        SpungeFree(cqe, SPUNGE_ALLOC_TYPE_MALLOC);
        FILLP_LOGERR("fail to init the cqe algorithm.");
        return FILLP_NULL_PTR;
    }

    return cqe;
}

static void FillpCqeEvent(struct FtSocket *sock, FtEventCbkInfo *info)
{
    FtSockCqe *cqe = sock->skCqe;
    FILLP_UINT8 sendEvt = FILLP_FALSE;

    if (info->info.jitterInfo.jitterLevel > cqe->info.jitterLevel) {
        sendEvt = FILLP_TRUE;
        cqe->info = info->info.jitterInfo;
    } else if (info->info.jitterInfo.jitterLevel < cqe->info.jitterLevel) {
        if ((FILLP_UINT32)(cqe->frameRecvTimestamp - cqe->eventTimestamp) >= cqe->para.p.algo1.evtHoldTime) {
            sendEvt = FILLP_TRUE;
            if (cqe->info.jitterLevel > 0) {
                cqe->info.jitterLevel--;
            }

            info->info.jitterInfo.jitterLevel = cqe->info.jitterLevel;
        }
    } else {
        cqe->eventTimestamp = cqe->frameRecvTimestamp;
    }

    if ((cqe->evtStartupSent == FILLP_FALSE) && (sendEvt == FILLP_FALSE)) {
        sendEvt = FILLP_TRUE;
        cqe->info = info->info.jitterInfo;
    }

    if (sendEvt == FILLP_FALSE) {
        return;
    }
    FILLP_LOGINF("evt jitter change:%u", cqe->info.jitterLevel);
    cqe->eventTimestamp = cqe->frameRecvTimestamp;
    cqe->evtStartupSent = FILLP_TRUE;
    SockEventSend(sock, info);
}

void FillpCqeFrameIntvlEvent(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT32 jitter)
{
    FILLP_UINT8 i;
    FtEventCbkInfo info;
    FtSockCqe *cqe = FILLP_NULL_PTR;
    struct FtSocket *sock = FILLP_NULL_PTR;

    if (pcb == FILLP_NULL_PTR) {
        return;
    }

    sock = FILLP_GET_SOCKET(pcb);
    if (sock == FILLP_NULL_PTR) {
        return;
    }

    cqe = sock->skCqe;
    if (cqe == FILLP_NULL_PTR) {
        return;
    }

    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    info.evt = FT_EVT_JITTER_DET;

    for (i = 0; i < cqe->para.p.algo1.num; i++) {
        if (jitter < cqe->para.p.algo1.param[i]) {
            info.info.jitterInfo.jitterLevel = i;
            break;
        }
    }

    if (i == cqe->para.p.algo1.num) {
        info.info.jitterInfo.jitterLevel = (FILLP_UINT8)cqe->para.p.algo1.num;
    }

    FillpCqeEvent(sock, &info);
}

static FILLP_INT FillpCqeAlgoFrameIntvlInit(FtSockCqe *cqe, FtCqeParams *para)
{
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    /* keep the pcb before memset */
    pcb = cqe->pcb;

    (void)memset_s(cqe, sizeof(FtSockCqe), 0, sizeof(FtSockCqe));

    cqe->pcb = pcb;
    cqe->frameIntvlCnt = para->p.algo1.sampleWinLen;
    cqe->frameIntvl = (FILLP_UINT16 *)SpungeAlloc(cqe->frameIntvlCnt, sizeof(FILLP_UINT16), SPUNGE_ALLOC_TYPE_CALLOC);
    if (cqe->frameIntvl == FILLP_NULL_PTR) {
        FILLP_LOGERR("fail to alloc memory.");
        return ERR_NOBUFS;
    }

    cqe->para = *para;
    return ERR_OK;
}

FILLP_INT FillpCqeAlgoInit(FtSockCqe *cqe, FtCqeParams *para)
{
    if ((cqe == FILLP_NULL_PTR) || (para == FILLP_NULL_PTR)) {
        return ERR_NULLPTR;
    }

    if (para->type == FT_CQE_ALG_FRAME_INTVL) {
        return FillpCqeAlgoFrameIntvlInit(cqe, para);
    }

    return ERR_PARAM;
}

static void FillpCqeAlgoFrameIntvlDeinit(FtSockCqe *cqe)
{
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    /* keep the pcb before memset */
    pcb = cqe->pcb;

    if (cqe->frameIntvl != FILLP_NULL_PTR) {
        SpungeFree(cqe->frameIntvl, SPUNGE_ALLOC_TYPE_CALLOC);
    }

    if (cqe->pcb != FILLP_NULL_PTR) {
        FillpDisableJitterDetTimer(cqe->pcb);
    }

    (void)memset_s(cqe, sizeof(FtSockCqe), 0, sizeof(FtSockCqe));
    cqe->pcb = pcb;
}

void FillpCqeAlgoDeinit(FtSockCqe *cqe)
{
    if (cqe == FILLP_NULL_PTR) {
        return;
    }

    if (cqe->para.type == FT_CQE_ALG_FRAME_INTVL) {
        FillpCqeAlgoFrameIntvlDeinit(cqe);
    }
}

void FillpCqeAlgoRestart(FtSockCqe *cqe)
{
    if (cqe == FILLP_NULL_PTR) {
        return;
    }

    FILLP_SIZE_T len = cqe->frameIntvlCnt * sizeof(FILLP_UINT16);
    (void)memset_s(cqe->frameIntvl, len, 0, len);
    cqe->followingFrame = FILLP_FALSE;
    cqe->frameIntvlCursor = 0;
    cqe->frameIntvlStage = 0;
    FILLP_LOGINF("restart the algo.");
}

#ifdef __cplusplus
}
#endif

#endif /* FILLP_SUPPORT_CQE */
