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

#ifdef FILLP_SUPPORT_BW_DET
#include "fillp_bw_det.h"
#include "fillp_common.h"

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
#include "spunge_assist_msg_box.h"
#endif

#ifdef FILLP_SUPPORT_MP
#include "mp_adapter.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_PACKET_INTERVAL_MAX ((1 << 15) + (1 << 14))
/* the variance is the square of us */
#define FILLP_VAR_US_TO_MS(var) ((var) / 1000 / 1000)

static void FillpBwDetReleaseResource(FtSockBwDet *bwDet)
{
    if (bwDet->pktIntvl != FILLP_NULL_PTR) {
        SpungeFree(bwDet->pktIntvl, SPUNGE_ALLOC_TYPE_CALLOC);
        bwDet->pktIntvl = FILLP_NULL_PTR;
    }

    if (bwDet->rate != FILLP_NULL_PTR) {
        SpungeFree(bwDet->rate, SPUNGE_ALLOC_TYPE_CALLOC);
        bwDet->rate = FILLP_NULL_PTR;
    }

    if (bwDet->pcb != FILLP_NULL_PTR) {
        FillpDisableBwDetTimer(bwDet->pcb);
    }
}

void FillpBwDetDisable(FtSockBwDet *bwDet)
{
    if (bwDet != FILLP_NULL_PTR) {
        FillpBwDetReleaseResource(bwDet);

        SpungeFree(bwDet, SPUNGE_ALLOC_TYPE_CALLOC);
    }
}

static FtSockBwDet *FillpBwDetAlloc(FtSockBwDet *bwDet)
{
    if (bwDet != FILLP_NULL_PTR) {
        FillpBwDetDisable(bwDet);
    }

    bwDet = (FtSockBwDet *)SpungeAlloc(1, sizeof(FtSockBwDet), SPUNGE_ALLOC_TYPE_MALLOC);
    if (bwDet == FILLP_NULL_PTR) {
        FILLP_LOGERR("fail to alloc memory.");
        return FILLP_NULL_PTR;
    }

    (void)memset_s(bwDet, sizeof(FtSockBwDet), 0, sizeof(FtSockBwDet));

    return bwDet;
}

static FILLP_INT FillpBwDetAlgoDefaultInit(FtSockBwDet *bwDet)
{
    FtBwDetParams bwPara;
    (void)memset_s(&bwPara, sizeof(bwPara), 0, sizeof(bwPara));
    bwPara.type = FT_BW_DET_ALG_PKT_INTVL;
    bwPara.p.algo1.bwDetWindow = FILLP_BW_DET_PKT_SAMPLE_WIN_LEN;
    bwPara.p.algo1.bwDetMinPktIntvlNum = FILLP_BW_DET_PKT_INTVL_MIN_NUM;
    bwPara.p.algo1.bwDetRateWindow = FILLP_BW_DET_RATE_SAMPLE_WIN_LEN;
    bwPara.p.algo1.bwDetMean[0] = FILLP_BW_DET_PKT_MEAN_THRESHOLD_DEFAULT;
    bwPara.p.algo1.num = FILLP_BW_DET_PKT_VAR_THRESHOLD_COUNT;
    bwPara.p.algo1.param[0] = FILLP_BW_DET_PKT_VAR_THRESHOLD_DEFAULT;
    bwPara.p.algo1.evtHoldTime = FT_BW_DET_EVT_MIN_HOLD_TIME;
    bwPara.p.algo1.maxJitterHoldTime = FT_BW_DET_JITTER_MIN_HOLD_TIME;
    bwPara.p.algo1.jitterThreshold = FT_BW_DET_JITTER_MIN_THRESHOLD;

    return FillpBwDetAlgoInit(bwDet, &bwPara);
}

FtSockBwDet *FillpBwDetRxEnable(FtSockBwDet *bwDet)
{
    FILLP_INT ret;
    FtSockBwDet *newBwDet = FILLP_NULL_PTR;

    newBwDet = FillpBwDetAlloc(bwDet);
    if (newBwDet == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }

    newBwDet->type = FILLP_BW_DET_RX_ENABLE;
    ret = FillpBwDetAlgoDefaultInit(newBwDet);
    if (ret != ERR_OK) {
        SpungeFree(newBwDet, SPUNGE_ALLOC_TYPE_MALLOC);
        return FILLP_NULL_PTR;
    }

    return newBwDet;
}

FtSockBwDet *FillpBwDetTxEnable(FtSockBwDet *bwDet)
{
    FILLP_INT ret;
    FtSockBwDet *newBwDet = FILLP_NULL_PTR;

    newBwDet = FillpBwDetAlloc(bwDet);
    if (newBwDet == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }

    newBwDet->type = FILLP_BW_DET_TX_ENABLE;
    ret = FillpBwDetAlgoDefaultInit(newBwDet);
    if (ret != ERR_OK) {
        SpungeFree(newBwDet, SPUNGE_ALLOC_TYPE_MALLOC);
        return FILLP_NULL_PTR;
    }

    return newBwDet;
}

FILLP_INT FillpBwDetEnable(struct FtSocket *sock, FILLP_INT type)
{
    FtSockBwDet *bwDet = NULL;
    if (type == FILLP_BW_DET_TX_ENABLE) {
        bwDet = FillpBwDetTxEnable(sock->skBwDet);
    } else if (type == FILLP_BW_DET_RX_ENABLE) {
        bwDet = FillpBwDetRxEnable(sock->skBwDet);
    } else {
        FILLP_LOGERR("invalid type %d", type);
        return ERR_PARAM;
    }

    if (bwDet == FILLP_NULL_PTR) {
        FILLP_LOGERR("enable bw det failed");
        return ERR_NORES;
    }

    sock->skBwDet = bwDet;
    bwDet->pcb = &sock->netconn->pcb->fpcb;
    FILLP_LOGINF("enable skBwDet %s.", (type == FILLP_BW_DET_TX_ENABLE) ? "transmit" : "recv");
    return ERR_OK;
}

static FILLP_INT FillpBwDetAlgoPktIntvlInit(FtSockBwDet *bwDet, FtBwDetParams *para)
{
    FILLP_UINT8 type;
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    /* keep the type and pcb before memset */
    type = bwDet->type;
    pcb = bwDet->pcb;
    (void)memset_s(bwDet, sizeof(FtSockBwDet), 0, sizeof(FtSockBwDet));

    bwDet->type = type;
    bwDet->pcb = pcb;
    if (type == FILLP_BW_DET_TX_ENABLE) {
        bwDet->rateCnt = (FILLP_UINT16)para->p.algo1.bwDetRateWindow;
        bwDet->rate = (FtSockBwDetRate *)SpungeAlloc(bwDet->rateCnt, sizeof(FtSockBwDetRate), SPUNGE_ALLOC_TYPE_CALLOC);
        if (bwDet->rate == FILLP_NULL_PTR) {
            FILLP_LOGERR("fail to alloc memory.");
            return ERR_NOBUFS;
        }
        bwDet->para = *para;
        return ERR_OK;
    }

    bwDet->pktIntvlCnt = (FILLP_UINT16)para->p.algo1.bwDetWindow;
    bwDet->pktIntvl = (FtSockBwDetPkt *)SpungeAlloc(bwDet->pktIntvlCnt,
                                                    sizeof(FtSockBwDetPkt), SPUNGE_ALLOC_TYPE_CALLOC);
    if (bwDet->pktIntvl == FILLP_NULL_PTR) {
        FILLP_LOGERR("fail to alloc memory.");
        return ERR_NOBUFS;
    }

    bwDet->para = *para;
    return ERR_OK;
}

FILLP_INT FillpBwDetAlgoInit(FtSockBwDet *bwDet, FtBwDetParams *para)
{
    if ((bwDet == FILLP_NULL_PTR) || (para == FILLP_NULL_PTR)) {
        return ERR_NULLPTR;
    }

    if (para->type == FT_BW_DET_ALG_PKT_INTVL) {
        return FillpBwDetAlgoPktIntvlInit(bwDet, para);
    }

    return ERR_PARAM;
}

static void FillpBwDetAlgoPktIntvlDeinit(FtSockBwDet *bwDet)
{
    FILLP_UINT8 type;
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    type = bwDet->type; /* keep the bandwidth detection type: RX or TX */
    pcb = bwDet->pcb;

    FillpBwDetReleaseResource(bwDet);

    (void)memset_s(bwDet, sizeof(FtSockBwDet), 0, sizeof(FtSockBwDet));
    bwDet->type = type;
    bwDet->pcb = pcb;
}

void FillpBwDetAlgoDeinit(FtSockBwDet *bwDet)
{
    if (bwDet == FILLP_NULL_PTR) {
        return;
    }

    if (bwDet->para.type == FT_BW_DET_ALG_PKT_INTVL) {
        FillpBwDetAlgoPktIntvlDeinit(bwDet);
    }
}

static void FillpBwDetStorePktInfo(FtSockBwDet *bwDet, FILLP_LLONG rxTs, FILLP_LLONG kernRxTs)
{
    if (bwDet->kernTimeUsing == FILLP_TRUE) {
        bwDet->pktIntvl[bwDet->pktIntvlCursor].intvl = (FILLP_UINT16)(kernRxTs - bwDet->pktKernRecvTimestamp);
    } else {
        bwDet->pktIntvl[bwDet->pktIntvlCursor].intvl = (FILLP_UINT16)(rxTs - bwDet->pktRecvTimestamp);
    }

    bwDet->pktIntvl[bwDet->pktIntvlCursor].timestamp = rxTs;
    if (bwDet->pktIntvlCursor > bwDet->pktIntvlStage) {
        bwDet->pktIntvlStage = bwDet->pktIntvlCursor;
        if (bwDet->pktIntvlStage == (bwDet->pktIntvlCnt - 1)) {
            FillpEnableBwDetTimer(bwDet->pcb);
        }
    }

    if (bwDet->pktIntvlCursor == 0) {
        FILLP_LOGINF("ringbuffer timestamp");
    }

    bwDet->pktIntvlCursor = (FILLP_UINT16)((bwDet->pktIntvlCursor + 1) % (FILLP_INT)bwDet->pktIntvlCnt);
    bwDet->pktKernRecvTimestamp = kernRxTs;
    bwDet->pktRecvTimestamp = rxTs;
}

static void FillpBwDetUpdateFrameJitterInfo(FtSockBwDet *bwDet, FILLP_LLONG rxTs, FILLP_LLONG kernRxTs,
    FILLP_LLONG txTs, FILLP_BOOL firstPktFlag)
{
    int jitterUpdate = FILLP_FALSE;

    if ((firstPktFlag != FILLP_TRUE) || (txTs == 0)) {
        return;
    }

    if ((bwDet->kernTimeUsing == FILLP_FALSE) &&
        ((rxTs - bwDet->jitter.rxTimestamp) > (txTs - bwDet->jitter.txTimestamp))) {
        jitterUpdate = FILLP_TRUE;
        bwDet->jitter.curJitter = (FILLP_UINT32)((rxTs - bwDet->jitter.rxTimestamp) -
            (txTs - bwDet->jitter.txTimestamp));
    } else if ((bwDet->kernTimeUsing == FILLP_TRUE) &&
        ((kernRxTs - bwDet->jitter.kernRxTimestamp) > (txTs - bwDet->jitter.txTimestamp))) {
        jitterUpdate = FILLP_TRUE;
        bwDet->jitter.curJitter = (FILLP_UINT32)((kernRxTs - bwDet->jitter.kernRxTimestamp) -
            (txTs - bwDet->jitter.txTimestamp));
    }

    if (jitterUpdate == FILLP_TRUE) {
        FILLP_LOGINF("update the jitter : %d", bwDet->jitter.curJitter);
        if (bwDet->jitter.curJitter >= bwDet->jitter.winJitter) {
            bwDet->jitter.winJitter = bwDet->jitter.curJitter;
            bwDet->jitter.winJitterTimestamp = rxTs;
        }
    }

    bwDet->jitter.kernRxTimestamp = kernRxTs;
    bwDet->jitter.rxTimestamp = rxTs;
    bwDet->jitter.txTimestamp = txTs;
}

void FillpBwDetUpdatePktInfo(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item)
{
    FtSockBwDet *bwDet = FILLP_GET_SOCKET(pcb)->skBwDet;
    FILLP_LLONG rxTs = item->rxTimeStamp;
    FILLP_LLONG kernRxTs = pcb->rxTimestamp;
    FILLP_LLONG txTs = pcb->dataOptTxTimestamp;
    FILLP_BOOL firstPktFlag = UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_FIRST_PKT);

    if ((bwDet == FILLP_NULL_PTR) || (bwDet->pktIntvlCnt == 0) ||
        (bwDet->pktIntvl == FILLP_NULL_PTR) || (bwDet->type != FILLP_BW_DET_RX_ENABLE)) {
        return;
    }

    if ((kernRxTs != 0) && (bwDet->kernTimeUsing == FILLP_FALSE)) {
        FillpBwDetPktAlgoRestart(bwDet);
        FillpDisableBwDetTimer(bwDet->pcb);
        bwDet->kernTimeUsing = FILLP_TRUE;
    } else if ((kernRxTs == 0) && (bwDet->kernTimeUsing == FILLP_TRUE)) {
        FillpBwDetPktAlgoRestart(bwDet);
        FillpDisableBwDetTimer(bwDet->pcb);
        bwDet->kernTimeUsing = FILLP_FALSE;
    } else {
        /* do nothing */
    }

    if (bwDet->followingPkt == FILLP_FALSE) {
        /* start to work only when the first pkt of the frame arrived. */
        if (firstPktFlag == FILLP_TRUE) {
            bwDet->followingPkt = FILLP_TRUE;
            bwDet->jitter.kernRxTimestamp = kernRxTs;
            bwDet->jitter.rxTimestamp = rxTs;
            bwDet->jitter.txTimestamp = txTs;
        }

        bwDet->pktKernRecvTimestamp = kernRxTs;
        bwDet->pktRecvTimestamp = rxTs;
        return;
    }

    if ((firstPktFlag == FILLP_TRUE) ||
        ((bwDet->kernTimeUsing == FILLP_FALSE) &&
        ((FILLP_ULLONG)(rxTs - bwDet->pktRecvTimestamp) > FILLP_PACKET_INTERVAL_MAX)) ||
        ((bwDet->kernTimeUsing == FILLP_TRUE) &&
        ((FILLP_ULLONG)(kernRxTs - bwDet->pktKernRecvTimestamp) > FILLP_PACKET_INTERVAL_MAX))) {
        FillpBwDetUpdateFrameJitterInfo(bwDet, rxTs, kernRxTs, txTs, firstPktFlag);
        bwDet->pktKernRecvTimestamp = kernRxTs;
        bwDet->pktRecvTimestamp = rxTs;
        return;
    }

    FillpBwDetStorePktInfo(bwDet, rxTs, kernRxTs);
}

void FillpBwDetUpdateRateInfo(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT32 rate)
{
    struct FtSocket *sk = FILLP_NULL_PTR;
    FtSockBwDet *bwDet = FILLP_NULL_PTR;
    if (pcb == FILLP_NULL_PTR) {
        return;
    }

    sk = FILLP_GET_SOCKET(pcb);
    bwDet = sk->skBwDet;
    if ((bwDet == FILLP_NULL_PTR) || (bwDet->rateCnt == 0) ||
        (bwDet->rate == FILLP_NULL_PTR) || (bwDet->type != FILLP_BW_DET_TX_ENABLE)) {
        return;
    }

    bwDet->rateRecvTimestamp = pcb->pcbInst->curTime;
    bwDet->rate[bwDet->rateCursor].rate = rate;
    bwDet->rate[bwDet->rateCursor].timestamp = bwDet->rateRecvTimestamp;
    if (bwDet->rateCursor > bwDet->rateStage) {
        bwDet->rateStage = bwDet->rateCursor;
        if (bwDet->rateStage == (bwDet->rateCnt - 1)) {
            FillpEnableBwDetTimer(bwDet->pcb);
        }
    }

    bwDet->rateCursor = (FILLP_UINT16)((bwDet->rateCursor + 1) % (FILLP_INT)bwDet->rateCnt);
}

static void FillpBwDetComputeBwStat(FILLP_CONST FtSockBwDet *bwDet, FtEventCbkInfo *info)
{
    FILLP_UINT16 mean = bwDet->pktIntvlMean;
    FILLP_UINT32 var = bwDet->pktIntvlVar;

    if ((var >= bwDet->para.p.algo1.param[0]) && (mean >= bwDet->para.p.algo1.bwDetMean[0])) {
        info->info.bwInfo.bwStat = FT_BW_STAT_DECREASE;
    } else if ((var < bwDet->para.p.algo1.param[0]) && (mean < bwDet->para.p.algo1.bwDetMean[0])) {
        info->info.bwInfo.bwStat = FT_BW_STAT_INCREASE;
    } else {
        info->info.bwInfo.bwStat = FT_BW_STAT_REMAIN;
    }

    if (bwDet->jitter.maxJitter > bwDet->para.p.algo1.jitterThreshold) {
        FILLP_LOGINF("maxJitter too high %u", bwDet->jitter.maxJitter);
        info->info.bwInfo.bwStat = FT_BW_STAT_DECREASE;
    }
}

static void FillpBwDetPktIntvlEvent(FILLP_CONST struct FillpPcb *pcb)
{
    struct FtSocket *sock = FILLP_NULL_PTR;
    FtSockBwDet *bwDet = FILLP_NULL_PTR;
    FtEventCbkInfo info;
    FILLP_UINT32 rate;
    FILLP_LLONG rxTimeStamp = SYS_ARCH_GET_CUR_TIME_LONGLONG();

    if (pcb == FILLP_NULL_PTR) {
        return;
    }

    sock = FILLP_GET_SOCKET(pcb);
    if ((sock == FILLP_NULL_PTR) || (sock->skBwDet == FILLP_NULL_PTR)) {
        return;
    }

    bwDet = sock->skBwDet;
    if (bwDet->meanRate == 0) {
        return;
    }

    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    info.evt = FT_EVT_BW_DET;
    rate = info.info.bwInfo.rate;
    info.info.bwInfo.rate = bwDet->meanRate;

    FillpBwDetComputeBwStat(bwDet, &info);
    FILLP_LOGINF("evt update info bwstat %d  rate %u", info.info.bwInfo.bwStat, info.info.bwInfo.rate);
    if (info.info.bwInfo.bwStat == FT_BW_STAT_REMAIN) {
        bwDet->info = info.info.bwInfo;
        return;
    }

    if (bwDet->info.bwStat == info.info.bwInfo.bwStat) {
        if ((FILLP_UINT32)(rxTimeStamp - bwDet->pktEvtTimestamp) < bwDet->para.p.algo1.evtHoldTime) {
            return;
        } else {
            /* Average rate of the last two rates */
            info.info.bwInfo.rate = (info.info.bwInfo.rate + rate) / 2;
        }
    }

    bwDet->info = info.info.bwInfo;
    bwDet->pktEvtTimestamp = rxTimeStamp;
    FILLP_LOGINF("evt info bwstat %d  rate %u", info.info.bwInfo.bwStat, info.info.bwInfo.rate);

    SockEventSend(sock, &info);
#ifdef FILLP_SUPPORT_MP
    if (info.info.bwInfo.bwStat == FT_BW_STAT_DECREASE) {
        FillpMpNotifyBwDecrease(pcb);
    }
#endif
}

void FillpBwDetPktAlgoRestart(FtSockBwDet *bwDet)
{
    if ((bwDet == FILLP_NULL_PTR) || (bwDet->pktIntvl == FILLP_NULL_PTR)) {
        return;
    }

    FILLP_SIZE_T len = bwDet->pktIntvlCnt * sizeof(FtSockBwDetPkt);
    (void)memset_s(bwDet->pktIntvl, len, 0, len);
    (void)memset_s(&bwDet->jitter, sizeof(FtBwDetFrameJitter), 0, sizeof(FtBwDetFrameJitter));
    bwDet->followingPkt = FILLP_FALSE;
    bwDet->pktIntvlVarReady = FILLP_FALSE;
    bwDet->pktIntvlCursor = 0;
    bwDet->pktIntvlStage = 0;

    bwDet->pktIntvlMean = 0;
    bwDet->pktIntvlAccumMean = 0;
    bwDet->pktIntvlGradient = 0;
    bwDet->pktIntvlVar = 0;
    bwDet->pktIntvlAccumVar = 0;
    FILLP_LOGINF("packet algorithm restart.");
}

void FillpBwDetRateAlgoRestart(FtSockBwDet *bwDet)
{
    if ((bwDet == FILLP_NULL_PTR) || (bwDet->rate == FILLP_NULL_PTR)) {
        return;
    }

    FILLP_SIZE_T len = bwDet->rateCnt * sizeof(FtSockBwDetRate);
    (void)memset_s(bwDet->rate, len, 0, len);
    bwDet->meanRate = 0;
    bwDet->rateCursor = 0;
    bwDet->rateStage = 0;
    FILLP_LOGINF("bwDet rate restart.");
}

void FillpBwDetUpdateMaxJitterInfo(FtSockBwDet *bwDet)
{
    FtBwDetFrameJitter *jitter = FILLP_NULL_PTR;
    if (bwDet == FILLP_NULL_PTR) {
        return;
    }

    jitter = &bwDet->jitter;
    if ((jitter->winJitter >= jitter->maxJitter) ||
        ((jitter->winJitterTimestamp > jitter->maxJitterTimestamp) &&
         (jitter->winJitterTimestamp - jitter->maxJitterTimestamp > bwDet->para.p.algo1.maxJitterHoldTime))) {
        jitter->maxJitter = jitter->winJitter;
        jitter->maxJitterTimestamp = jitter->winJitterTimestamp;
    }

    jitter->winJitter = jitter->curJitter;
    jitter->winJitterTimestamp = jitter->rxTimestamp;
}

FILLP_UINT16 FillpBwDetBuildPackOptPktIvar(struct FillpPcb *pcb, char *buf, FILLP_UINT16 bufLen)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FtSockBwDet *bwDet = sock->skBwDet;
    FillpPackOption *opt = (FillpPackOption *)buf;
    FillpPackOptionPktIvarData *data = FILLP_NULL_PTR;

    if (bufLen < (sizeof(FillpPackOptionPktIvarData) + FILLP_PACK_OPT_HLEN)) {
        return 0;
    }

    if ((bwDet == FILLP_NULL_PTR) || (bwDet->pktIntvl == FILLP_NULL_PTR) || (bwDet->pktIntvlVarReady != FILLP_TRUE)) {
        return 0;
    }

    data = (FillpPackOptionPktIvarData *)&opt->value[0];
    (void)memset_s(data, sizeof(FillpPackOptionPktIvarData), 0, sizeof(FillpPackOptionPktIvarData));

    opt->type = FILLP_PACK_OPT_PKT_IVAR;
    opt->len = FILLP_HTONS((FILLP_UINT16)(sizeof(FillpPackOptionPktIvarData)));
    data->seq = FILLP_HTONS(bwDet->pktIntvlVarSeq);
    data->windowVar = FILLP_HTONL(bwDet->pktIntvlVar);
    data->windowMean = FILLP_HTONS(bwDet->pktIntvlMean);
    data->jitter = FILLP_HTONL(bwDet->jitter.maxJitter);

    return sizeof(FillpPackOptionPktIvarData) + FILLP_PACK_OPT_HLEN;
}

FILLP_INT FillpBwDetHandlePackOptPktIvar(struct FillpPcb *pcb, FILLP_CONST FILLP_UINT8 *buf, FILLP_UINT16 len)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FtSockBwDet *bwDet = sock->skBwDet;
    FILLP_CONST FillpPackOptionPktIvarData *data = (FILLP_CONST FillpPackOptionPktIvarData *)buf;

    if (len < (FILLP_UINT16)sizeof(FillpPackOptionPktIvarData)) {
        FILLP_LOGERR("fillp_sock_id:%d, pack packet interval option with wrong len %u", sock->index, len);
        return FILLP_EINVAL;
    }

    if (bwDet == FILLP_NULL_PTR) {
        return ERR_OK;
    }

    if (bwDet->pktIntvlRecvSeq != data->seq) {
        bwDet->pktIntvlRecvSeq = data->seq;
        bwDet->pktIntvlAccumMean = FILLP_NTOHS(data->totalMean);
        bwDet->pktIntvlMean = FILLP_NTOHS(data->windowMean);
        bwDet->pktIntvlVar = FILLP_NTOHL(data->windowVar);
        bwDet->jitter.maxJitter = FILLP_NTOHL(data->jitter);
        FILLP_LOGINF("pktIntvlVar %u  pktIntvlMean %u", bwDet->pktIntvlVar, bwDet->pktIntvlMean);
        FillpBwDetPktIntvlEvent(pcb);
    }

    return ERR_OK;
}

#ifdef __cplusplus
}
#endif

#endif /* FILLP_SUPPORT_BW_DET */
