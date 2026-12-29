/*
 * Copyright (c) 2015~2026 Huawei Device Co., Ltd.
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

#include "fillp_flow_control_alg2.h"
#include "res.h"
#include "fillp_algorithm.h"
#include "fillp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_ALG2_ACTUAL_SEND_BYTES_FACTOR 10
#define FILLP_ALG2_EXPECTED_SEND_BYTES_FACTOR 8

static inline void FillpFcAlg2DrainRate(struct FillpFlowControlAlg2 *alg)
{
    alg->flowControl->sendRate = (alg->maxRecvRate * FILLP_FC_DRAIN_DIVISOR) / FILLP_FC_DRAIN_BASE;
    if (alg->drainTimes > 0) {
        alg->drainTimes--;
    }
}

static inline void FillpFcResetInitState(struct FillpFlowControlAlg2 *alg)
{
    alg->recvRateSumLastRtt = FILLP_DEFAULT_MIN_RATE << 1; /* kbps */
    alg->recvRateAvgLastRtt = FILLP_DEFAULT_MIN_RATE << 1; /* kbps */
    alg->recvRateNumLastRtt = 1;
    alg->sendRateBaseLastSendRtt = FILLP_DEFAULT_MIN_RATE; /* kbps */
    alg->sendRateBaseLastRecvRtt = FILLP_DEFAULT_MIN_RATE; /* kbps */
    alg->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1;
    alg->sendRateIncreaseGainIndex = 0;
    alg->sendRateSlowIncreaseNum = 0;
    alg->fcState = FILLP_FC_STATE_INIT;
}

void FillpAlg2HdlPackFlag(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPktPack *pack = (struct FillpPktPack *)argPack;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)pcb->send.flowControl.fcAlg;

    if (pack->flag & FILLP_PACK_FLAG_PKT_NUM_SEG) {
        alg->appLimited = FillpAppLimitedStatus(pcb, pack->bgnPktNum, pack->endPktNum);
    } else {
        /* for downward compatibility, peer side is old version which pack not containt  PKT_NUM_SEG */
        alg->appLimited = FILLP_FALSE;
    }
}

void FillpAlg2CalSendInterval(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;

    flowControl->sendRate /= FILLP_FC_PROBE_COMP_BASE;
    flowControl->sendRate *= alg->sendRateComDevisor; // Update the rate based on the loss rate in send logic

    if (flowControl->sendRate < FILLP_DEFAULT_MIN_RATE) {
        flowControl->sendRate = FILLP_DEFAULT_MIN_RATE;
    } else if (flowControl->sendRate > alg->maxRateAllowed) {
        flowControl->sendRate = alg->maxRateAllowed;
    }

    FillpCalSendInterval(pcb);
}

static inline void FillpAlg2UpdateMaxRecvRate(struct FillpFlowControlAlg2 *alg2, FILLP_UINT32 recvRate)
{
    FillpUpdateRecvRateSample(&alg2->historyMaxRecvRate, recvRate, alg2->historyMaxRecvRateIndex);
    alg2->historyMaxRecvRateIndex = alg2->historyMaxRecvRateIndex + 1;
    alg2->historyMaxRecvRateIndex %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM;
}

static void FillpAlg2FcUpdateRecvRateOfRtt(struct FillpFlowControlAlg2 *alg, FILLP_UINT32 rate)
{
    if ((alg->recvRateSumLastRtt + rate) > alg->recvRateSumLastRtt) {
        alg->recvRateSumLastRtt += rate;
        alg->recvRateNumLastRtt++;
    } else if (alg->recvRateNumLastRtt > 0) { // Handle overflow case
        alg->recvRateSumLastRtt /= alg->recvRateNumLastRtt;
        alg->recvRateSumLastRtt += rate;
        /* Now num is 2, because when do divid, it is one, then do sum with rate, it is two */
        alg->recvRateNumLastRtt = 2;
    } else {
        FILLP_LOGDTL("the recv rate %u was not correct", rate);
    }
}

static void FillpAlg2FcStartupLossOutRange(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    ++alg->lossTooMuchCount;

    if (alg->lossTooMuchCount < FILLP_FC_STARTUP_LOSS_THRESH) {
        FillpAlg2FcUpdateRecvRateOfRtt(alg, pack->rate);
        return;
    }

    alg->lossTooMuchCount = 0;
    if (alg->maxRecvRate < FILLP_DEFAULT_MIN_RATE) {
        FILLP_LOGDBG("fillp_sock_id:%d fcstate:%u,loss:%d over %d times,maxRecvRate:%u less %u, reset to init",
            sock->index, alg->fcState, FILLP_FC_MAX_PKT_LOSS_STRESH, FILLP_FC_STARTUP_LOSS_THRESH, alg->maxRecvRate,
            FILLP_DEFAULT_MIN_RATE);

        FillpFcResetInitState(alg);
        flowControl->sendRate = FILLP_DEFAULT_MIN_RATE;
        FillpAlg2CalSendInterval(pcb);
    } else {
        FILLP_LOGDTL("fillp_sock_id:%d fcstate:%u,loss:%d over %d times,maxRecvRate bigger %u,change to DRAIN state",
            sock->index, alg->fcState, FILLP_FC_MAX_PKT_LOSS_STRESH, FILLP_FC_STARTUP_LOSS_THRESH, FILLP_INITIAL_RATE);

        FillpFcAlg2DrainRate(alg);
        FillpAlg2CalSendInterval(pcb);
        alg->fcState = FILLP_FC_STATE_DRAIN;

        FillpAlg2UpdateMaxRecvRate(alg, pack->rate);
        alg->historyMaxRecvRateArr[alg->historyMaxRecvRateIndex] = alg->maxRecvRate;
    }
}

static void FillpAlg2FcHandleStartup(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;

    if (pack->rate > alg->maxRecvRate) {
        alg->maxRecvRate = pack->rate;
    }

    if (pack->pktLoss > FILLP_FC_MAX_PKT_LOSS_STRESH) {
        FillpAlg2FcStartupLossOutRange(pcb, pack);
        return;
    }

    alg->lossTooMuchCount = 0; // Reset the loss count
    FillpAlg2FcUpdateRecvRateOfRtt(alg, pack->rate);
}

static void FillpAlg2FcHandleDrain(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;

    FillpAlg2UpdateMaxRecvRate(alg, pack->rate);
    alg->historyMaxRecvRateArr[alg->historyMaxRecvRateIndex] = pack->rate;

    FillpFcAlg2DrainRate(alg);
    FillpAlg2CalSendInterval(pcb);

    if (alg->drainTimes == 0) {
        alg->drainTimes = FILLP_FC_DRAIN_NUM; // drain  times
        alg->fcState = FILLP_FC_STATE_BW_PROBE;
    }
}

static void FillpAlg2SetGainBackoffLevel(struct FillpFlowControlAlg2 *alg, FILLP_UINT8 backoffLevel)
{
    alg->rateGainBackoffLevel = backoffLevel;

    switch (backoffLevel) {
        case BACKOFF_LEVEL_1:
            alg->sendRateComDevisor = FILLP_FC_PROBE_COMP_DIVISOR_1;
            break;
        case BACKOFF_LEVEL_2:
            alg->sendRateComDevisor = FILLP_FC_PROBE_COMP_DIVISOR_2;
            break;
        case BACKOFF_LEVEL_3:
            alg->sendRateComDevisor = FILLP_FC_PROBE_COMP_DIVISOR_3;
            break;
        default:
            break;
    }
}

static void FillpAlg2GainRateSet(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    struct FillpRateSample *m = alg->historyMaxRecvRate.rateSample;
    FILLP_UINT8 gain;

    if (alg->rateGainBackoffLevel >= FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM ||
        alg->maxRecvRateGainIndex >= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN) {
        FILLP_LOGERR("fillp_sock_id:%d alg2: rateGainBackoffLevelArray may out of bind"
            "alg->rateGainBackoffLevel:%u, alg->maxRecvRateGainIndex: %u", FILLP_GET_SOCKET(pcb)->index,
            alg->rateGainBackoffLevel, alg->maxRecvRateGainIndex);
        return;
    }

    gain = alg->rateGainBackoff[alg->rateGainBackoffLevel][alg->maxRecvRateGainIndex];
    alg->baseSendRate = m[alg->rateGainBackoffLevel].v;

    FillpAlg2SetGainBackoffLevel(alg, alg->rateGainBackoffLevel);

    flowControl->sendRate = alg->baseSendRate / FILLP_FC_PROBE_BASE;
    flowControl->sendRate *= gain; /* Get the send rate based on the gain */
#if defined(PDT_MIRACAST)
    if (flowControl->sendRate < alg->baseSendRate) {
        flowControl->sendRate = alg->baseSendRate;
    }
#endif
    FillpAlg2CalSendInterval(pcb);

    FILLP_LOGDBG("fillp_sock_id:%d sendRate:%u,base:%u,gain:%u,devisor:%u,backoffLevel:%u,max:%u,2nd:%u,3th:%u",
        FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate, alg->baseSendRate, gain, alg->sendRateComDevisor,
        alg->rateGainBackoffLevel, m[BACKOFF_LEVEL_1].v, m[BACKOFF_LEVEL_2].v, m[BACKOFF_LEVEL_3].v);

    alg->maxRecvRateGainIndex++;
    alg->maxRecvRateGainIndex %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;

    if (alg->maxRecvRateGainIndex == 0) {
        FILLP_LOGDBG("fillp_sock_id:%d maxLossCnt:%u,maxLossCntLevel:%u", FILLP_GET_SOCKET(pcb)->index,
            alg->maxLossCount, alg->maxLossCountLevel2);

        if (alg->maxLossCount < FILLP_FC_PROBE_LOSS_LEVEL) {
            alg->rateGainBackoffLevel = BACKOFF_LEVEL_1;
        } else {
            alg->rateGainBackoffLevel = BACKOFF_LEVEL_2;
        }

        if (alg->maxLossCountLevel2 >= FILLP_FC_PROBE_LOSS_LEVEL) {
            alg->rateGainBackoffLevel = BACKOFF_LEVEL_3;
        }
        alg->maxLossCount = 0;       /* Reset */
        alg->maxLossCountLevel2 = 0; /* Reset */
    }
}

static void FillpAlg2FcHandleProbe(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    FILLP_ULLONG increaseNum = 0;
    FILLP_UINT32 tempMaxRecvRate = 0;
    FILLP_ULLONG tempAverageRecvRate = 0;
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    FILLP_INT i;
#if defined(PDT_MIRACAST)
    FILLP_BOOL appLimited = alg->appLimited;
#else
    FILLP_BOOL appLimited = (alg->appDataMeetPackPeriodStatus == FILLP_TRUE) ? FILLP_FALSE : FILLP_TRUE;
#endif

    if ((appLimited == FILLP_TRUE) || (pack->rate < FILLP_DEFAULT_MIN_RATE)) {
        FILLP_LOGDBG("fillp_sock_id:%d no enoughData or packRate %u less initRate %u",
            FILLP_GET_SOCKET(pcb)->index, pack->rate, FILLP_DEFAULT_MIN_RATE);
        return;
    }

    if (pack->pktLoss >= PKT_LOSS_LOW_LEVEL_ALLOW) { /* Update the loss count */
        alg->maxLossCount++;
    }
    if (pack->pktLoss >= PKT_LOSS_HIGH_LEVEL_ALLOW) { /* Update the loss count */
        alg->maxLossCountLevel2++;
    }

    alg->historyMaxRecvRateArr[alg->historyMaxRecvRateIndex] = pack->rate; // Will use List later
    FillpAlg2UpdateMaxRecvRate(alg, pack->rate);

    for (i = 0; i < FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM; i++) {
        if (alg->historyMaxRecvRateArr[i] > tempMaxRecvRate) {
            tempMaxRecvRate = alg->historyMaxRecvRateArr[i];
        }

        if (alg->historyMaxRecvRateArr[i] > 0) {
            tempAverageRecvRate += (FILLP_ULLONG)alg->historyMaxRecvRateArr[i];
            increaseNum++;
        }
    }

    if ((alg->maxRecvRateSmothMark == FILLP_FC_PROBE_MAX_SMOTH_ENABLE) &&
        (pack->pktLoss > g_resource.flowControl.pktLossAllow) &&
        (increaseNum == FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM)) {
        FILLP_LOGDBG("fillp_sock_id:%d totalRate:%llu,increaseNum:%llu,max:%u", FILLP_GET_SOCKET(pcb)->index,
            tempAverageRecvRate, increaseNum, tempMaxRecvRate);

        tempAverageRecvRate /= (FILLP_ULLONG)increaseNum;

        alg->maxRecvRate = (FILLP_UINT32)(((tempAverageRecvRate * FILLP_FC_PROBE_HISTORY_WEIGHT) +
            ((FILLP_ULLONG)tempMaxRecvRate * FILLP_FC_PROBE_CURRENT_WEIGHT)) /
            FILLP_FC_PROBE_HISTORY_WEIGHT_BASE);

        FILLP_LOGDBG("fillp_sock_id:%d Smoth max recv rate:%u", FILLP_GET_SOCKET(pcb)->index, alg->maxRecvRate);
    } else {
        alg->maxRecvRate = tempMaxRecvRate;
        FILLP_LOGDBG("fillp_sock_id:%d max recv rate(Not Smoth):%u", FILLP_GET_SOCKET(pcb)->index, alg->maxRecvRate);
    }

    FillpAlg2GainRateSet(pcb);
}

static void FillpAlg2PackStateProcess(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    FILLP_UINT32 maxRateAllowed;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    if ((pack->pktLoss >= FILLP_MAX_LOSS_PERCENTAGE) || (pack->rate == FILLP_NULL)) { // Update pktloss rate
        FILLP_LOGDBG("fillp_sock_id:%d Invalid loss/recvRate,NoEngoughData.loss:%u,Recvrate:%u", sock->index,
            pack->pktLoss, pack->rate);
        return;
    }

    /* Update the allowed max rate */
    maxRateAllowed = FILLP_GET_SOCKET(pcb)->resConf.flowControl.maxRate / FILLP_FC_MAX_RATE_BASE;
    maxRateAllowed *= FILLP_FC_MAX_RATE_DIVISOR;

    if (pack->oppositeSetRate && (pack->flag & FILLP_PACK_FLAG_WITH_RATE_LIMIT) &&
        (pack->oppositeSetRate < maxRateAllowed)) {
        alg->maxRateAllowed = pack->oppositeSetRate;
    } else {
        alg->maxRateAllowed = maxRateAllowed;
    }

    switch (alg->fcState) {
        case FILLP_FC_STATE_INIT:
        case FILLP_FC_STATE_STARTUP:
            FillpAlg2FcHandleStartup(pcb, pack);
            break;
        case FILLP_FC_STATE_DRAIN:
            FillpAlg2FcHandleDrain(pcb, pack);
            break;
        /* PROBE status begin
            Keep the send rate and Outbound bandwidth
            rate_gain[]: {1.25,0.75,1,...1,0.25};
            sendRate: rate_gain[i]*MAX_RCV_RATE
            PROBE status end */
        case FILLP_FC_STATE_BW_PROBE:
            FillpAlg2FcHandleProbe(pcb, pack);
            break;
        default:
            FILLP_LOGDTL("fillp_sock_id:%d fcState:%u wrong", sock->index, alg->fcState);
            break;
    }
}

void FillpAlg2AnalysePack(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_CONST struct FillpPktPack *pack = (FILLP_CONST struct FillpPktPack *)argPack;
    struct FillpFlowControl *flowControl = FILLP_NULL;
    struct FillpFlowControlAlg2 *alg = FILLP_NULL_PTR;
    struct FtSocket *sock = FILLP_NULL;
    FILLP_LLONG detaUs = 0;
    FILLP_UINT32 periodSendRate = 0; /* Kbps */

    if ((pcb == FILLP_NULL_PTR) || (pack == FILLP_NULL_PTR)) {
        FILLP_LOGERR("the pointer of pcb or pack is NULL");
        return;
    }

    sock = FILLP_GET_SOCKET(pcb);
    flowControl = &pcb->send.flowControl;
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("The sock or flowControl pointer  is null");
        return;
    }

    alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    detaUs = pcb->pcbInst->curTime - pcb->statistics.debugPcb.packRecvedTimeInterval;
    if (detaUs == FILLP_NULL) {
        FILLP_LOGDBG("fillp_sock_id:%d detaUs is null", sock->index);
        periodSendRate = 0;
    } else {
        double rate = (double)pcb->statistics.debugPcb.packIntervalSendBytes * FILLP_FC_IN_BIT;
        rate *= FILLP_BPS_TO_KBPS;
        rate /= detaUs;
        periodSendRate = (FILLP_UINT32)rate;
    }

    pcb->statistics.debugPcb.curPackDeltaUs = detaUs;
    pcb->statistics.pack.periodAckByPackRate = pack->rate;
    pcb->statistics.pack.periodSendRate = periodSendRate;

    FillpCalRedunRate(pcb, alg->baseSendRate, pack->pktLoss, (FILLP_LLONG)pcb->rtt);
    if (pack->rate > 0) {
        /* Log the current status  Retransmission */
        FILLP_LOGDTL("fillp_sock_id:%d fcState:%u,rateExpected:%u,periodRate:%u,detaUs:%lld,"
            "maxRecvRate:%u,Loss:%u,recvRate:%u, app_data_meet:%u, appLimited:%u, unSendList:%u,"
            "unackList:%u,unrecvList:%u, itemWaitTokenLists:%u, redunList:%u, curItemCount:%u, "
            "pkt_max_send_count:%u, totalSendFailed:%u, ",
            sock->index, alg->fcState, flowControl->sendRate, periodSendRate, detaUs,
            alg->historyMaxRecvRate.rateSample[0].v, pack->pktLoss, pack->rate, alg->appDataMeetPackPeriodStatus,
            alg->appLimited, pcb->send.unSendList.size, pcb->send.unackList.count, pcb->send.unrecvList.nodeNum,
            pcb->send.itemWaitTokenLists.nodeNum, pcb->send.redunList.nodeNum, pcb->send.curItemCount,
            pcb->statistics.debugPcb.onePktMaxSendCount, pcb->statistics.traffic.totalSendFailed);
    }

    pcb->statistics.debugPcb.packRecvedTimeInterval = pcb->pcbInst->curTime;
    pcb->statistics.debugPcb.packIntervalSendBytes = FILLP_NULL;
    pcb->statistics.debugPcb.packIntervalSendPkt = FILLP_NULL;

    FillpAlg2PackStateProcess(pcb, pack);
}

void FillpAlg2CalPackInterval(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_UINT32 packInterval = FillpGetSockPackInterval(pcb);

    /* to back support old version of miracast */
#ifdef PDT_MIRACAST
    FILLP_GET_SOCKET(pcb)->resConf.flowControl.packInterval = FILLP_FC2_DEFAULT_APP_PACK_INTERVAL;
    packInterval = FILLP_FC2_DEFAULT_APP_PACK_INTERVAL;
#endif
    if ((pcb->rtt / FILLP_FC_RTT_PACK_RATIO) < packInterval) {
        // The min rtt that supported
        pcb->statistics.pack.packInterval = packInterval;
    } else {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_FC_RTT_PACK_RATIO);
    }
    pcb->send.packMoveToUnrecvThreshold = FILLP_FC_RTT_PACK_RATIO - 1;
}

void FillpAlg2PackTimer(void *argPcb)
{
    (void)argPcb;
}

static void FillpAlg2FcDbgPrintGains(FILLP_CONST struct FillpFlowControlAlg2 *alg2)
{
    FILLP_UINT32 i, j;

    for (i = 0; i < FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM; i++) {
        for (j = 0; j < FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN; j++) {
            FILLP_LOGDBG("Gain[%u][%u]=%u", i, j, alg2->rateGainBackoff[i][j]);
        }
    }
}

static void FillpAlg2FcInitRateGainArray2(FILLP_UINT8 *levelArray, FILLP_UINT32 randNumber)
{
    FILLP_UINT32 randIndex1;
    FILLP_UINT32 randIndex2;

    randIndex1 = randNumber + FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - 1;
    randIndex1 %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;

    randIndex2 = randNumber + FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN + 1;
    randIndex2 %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;

    if ((levelArray[randNumber] == FILLP_FC_PROBE_GAIN) || (levelArray[randNumber] == FILLP_FC_PROBE_DRAIN) ||
        (levelArray[randIndex1] == FILLP_FC_PROBE_DRAIN) || (levelArray[randIndex2] == FILLP_FC_PROBE_GAIN) ||
        (levelArray[randIndex2] == FILLP_FC_PROBE_DRAIN) ||
        (randNumber == (FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - 1))) {
        randIndex1 = randNumber + (FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN >> 1);
        randIndex1 %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;

        randIndex2 = (randIndex1 + 1) % FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
        if ((randIndex1 == 0) || (randIndex2 == 0)) { /* In case begining */
            randIndex2 = (randIndex1 + FILLP_FC_PROBE_GAIN_INDEX_OFFSET) % FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
            levelArray[randIndex2] = FILLP_FC_PROBE_BACKOFF;

            randIndex2 = (randIndex1 + FILLP_FC_PROBE_GAIN_INDEX_OFFSET + 1) %
                FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
            levelArray[randIndex2] = FILLP_FC_PROBE_BACKOFF;
        } else {
            randIndex2 = (randIndex1 + 1) % FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;

            levelArray[randIndex1] = FILLP_FC_PROBE_BACKOFF;
            levelArray[randIndex2] = FILLP_FC_PROBE_BACKOFF;
        }
    } else {
        randIndex1 = (randNumber + 1) % FILLP_FC_PROBE_BACKOFF;

        levelArray[randNumber] = FILLP_FC_PROBE_BACKOFF;
        levelArray[randIndex1] = FILLP_FC_PROBE_BACKOFF;
    }
}

static void FillpAlg2FcInitRateGain(struct FillpPcb *pcb)
{
    FILLP_UINT32 i;
    FILLP_UINT32 j;
    FILLP_UINT32 randIndex1;
    FILLP_UINT32 randIndex2;
    FILLP_UINT32 randNumber;
    struct FillpFlowControlAlg2 *alg2 = (struct FillpFlowControlAlg2 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT8 *levelArray = FILLP_NULL_PTR;

    /* Init the base gain */
    for (i = 0; i < FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM; i++) {
        for (j = 0; j < FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN; j++) {
            alg2->rateGainBackoff[i][j] = FILLP_FC_PROBE_BASE;
        }
    }

    randNumber = FILLP_FC_PROBE_GAIN_INDEX_OFFSET +
        FILLP_CRYPTO_RAND() % (FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - FILLP_FC_PROBE_GAIN_INDEX_OFFSET);
    randIndex1 = (randNumber + FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - 1) %
        FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
    randIndex2 = (randNumber + FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - FILLP_FC_PROBE_GAIN_INDEX_OFFSET) %
        FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
    for (i = 0; i < FILLP_FC_PROBE_GAIN_BACKOFF_LEVEL_NUM; i++) {
        alg2->rateGainBackoff[i][randNumber] = FILLP_FC_PROBE_DRAIN;
        alg2->rateGainBackoff[i][randIndex1] = FILLP_FC_PROBE_GAIN;
        alg2->rateGainBackoff[i][randIndex2] = FILLP_FC_PROBE_GAIN;
    }

    levelArray = alg2->rateGainBackoff[1];
    randNumber = FILLP_CRYPTO_RAND() % (FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - 1) + 1;
    randIndex1 = (randNumber + FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN - 1) %
        FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
    if ((levelArray[randNumber] == FILLP_FC_PROBE_GAIN) || (levelArray[randNumber] == FILLP_FC_PROBE_DRAIN) ||
        (levelArray[randIndex1] == FILLP_FC_PROBE_DRAIN)) {
        randIndex2 = randNumber + (FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN >> 1);
        randIndex2 %= FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_GAIN;
        if (randIndex2 == 0) {
            levelArray[1] = FILLP_FC_PROBE_BACKOFF;
        } else {
            levelArray[randIndex2] = FILLP_FC_PROBE_BACKOFF;
        }
    } else {
        levelArray[randNumber] = FILLP_FC_PROBE_BACKOFF;
    }

    FillpAlg2FcInitRateGainArray2(alg2->rateGainBackoff[BACKOFF_LEVEL_3], randNumber);
    FILLP_LOGDBG("fillp_sock_id:%d print gains", FILLP_GET_SOCKET(pcb)->index);
    FillpAlg2FcDbgPrintGains(alg2);
}

static FILLP_INT FillpAlg2FcHisRateInit(struct FillpFlowControlAlg2 *alg)
{
    FILLP_INT i;
    for (i = 0; i < FILLP_FC_PROBE_HISTORY_PACK_MAX_RATE_NUM; i++) {
        alg->historyMaxRecvRateArr[i] = 0;
    }

    alg->historyMaxRecvRate.maxCnt = FILLP_FC_PROBE_MAX_SAMPLE_NUM;
    alg->historyMaxRecvRate.rateSample =
        SpungeAlloc(FILLP_FC_PROBE_MAX_SAMPLE_NUM, sizeof(struct FillpRateSample), SPUNGE_ALLOC_TYPE_MALLOC);
    if (alg->historyMaxRecvRate.rateSample == FILLP_NULL_PTR) {
        FILLP_LOGERR("fillp to alloc historyMaxRecvRate.rateSample");
        return -1;
    }

    for (i = 0; i < FILLP_FC_PROBE_MAX_SAMPLE_NUM; i++) {
        alg->historyMaxRecvRate.rateSample[i].i = 0xFF;
        alg->historyMaxRecvRate.rateSample[i].v = 0;
    }
    return 0;
}

FILLP_INT FillpAlg2FcInit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg2 *alg;

    alg = SpungeAlloc(1, sizeof(struct FillpFlowControlAlg2), SPUNGE_ALLOC_TYPE_CALLOC);
    if (alg == FILLP_NULL_PTR) {
        return -1;
    }

    pcb->send.flowControl.fcAlg = alg;
    alg->flowControl = &pcb->send.flowControl;
    pcb->send.flowControl.sendRate = FILLP_DEFAULT_INITIAL_RATE;
    FILLP_LOGDBG("fillp_sock_id:%d init_rate:%u", FILLP_GET_SOCKET(pcb)->index, FILLP_DEFAULT_INITIAL_RATE);

    FillpAlg2FcInitRateGain(pcb);

    alg->appDataMeetPackPeriodStatus = FILLP_TRUE;
    alg->appLimited = FILLP_FALSE;
    alg->fcState = FILLP_FC_STATE_INIT;
    if (FillpAlg2FcHisRateInit(alg) != 0) {
        SpungeFree(alg, SPUNGE_ALLOC_TYPE_CALLOC);
        pcb->send.flowControl.fcAlg = FILLP_NULL_PTR;
        return -1;
    }

    alg->drainTimes = FILLP_FC_DRAIN_NUM; /* drain  times */
    alg->maxRateAllowed = FILLP_GET_SOCKET(pcb)->resConf.flowControl.maxRate;
    alg->maxRecvRate = 0;
    alg->maxRecvRateSmothMark = FILLP_FC_PROBE_MAX_SMOTH;
    alg->maxRecvRateGainIndex = 0;
    alg->historyMaxRecvRateIndex = 0;

    FillpAlg2SetGainBackoffLevel(alg, BACKOFF_LEVEL_1);
    alg->maxLossCountLevel2 = 0;

    alg->baseSendRate = 0;
    alg->maxLossCount = 0;
    alg->recvRateSumLastRtt = FILLP_DEFAULT_INITIAL_RATE << 1; /* kbps */
    alg->recvRateAvgLastRtt = FILLP_DEFAULT_INITIAL_RATE << 1; /* kbps */
    alg->recvRateNumLastRtt = 1;
    alg->sendRateBaseLastSendRtt = FILLP_DEFAULT_INITIAL_RATE; /* kbps */
    alg->sendRateBaseLastRecvRtt = FILLP_DEFAULT_INITIAL_RATE; /* kbps */
    alg->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1;
    alg->sendRateIncreaseGainIndex = 0;
    alg->sendRateSlowIncreaseNum = 0;
    alg->maxLossCountLevel2 = 0;
    alg->lossTooMuchCount = 0;
    FillpAlg2CalSendInterval(pcb);

    return 0;
}

void FillpAlg2FcDeinit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)pcb->send.flowControl.fcAlg;

    if (pcb->send.flowControl.fcAlg == FILLP_NULL_PTR) {
        return;
    }
    if (alg->historyMaxRecvRate.rateSample != FILLP_NULL_PTR) {
        SpungeFree(alg->historyMaxRecvRate.rateSample, SPUNGE_ALLOC_TYPE_CALLOC);
        alg->historyMaxRecvRate.rateSample = FILLP_NULL_PTR;
    }
    SpungeFree(alg, SPUNGE_ALLOC_TYPE_CALLOC);
    pcb->send.flowControl.fcAlg = FILLP_NULL_PTR;
}

static void FillpAlg2FcPackCalRateGain(struct FillpFlowControlAlg2 *alg2)
{
    FILLP_ULLONG tmpGain;
    FILLP_ULLONG cmpGain;

    if (alg2->recvRateNumLastRtt == 0) {
        alg2->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_2;
        alg2->sendRateSlowIncreaseNum++;
        return;
    }

    alg2->recvRateAvgLastRtt = alg2->recvRateSumLastRtt / alg2->recvRateNumLastRtt;
    tmpGain = (FILLP_ULLONG)alg2->recvRateAvgLastRtt * FILLP_FC_STARTUP_RECV_SEND_INCREASE_BASE;

    if (FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_2 == alg2->sendRateIncreaseGain) {
        cmpGain = (FILLP_ULLONG)alg2->sendRateBaseLastRecvRtt * FILLP_FC_STARTUP_RECV_SEND_INCREASE_LEVEL_2;
    } else {
        cmpGain = (FILLP_ULLONG)alg2->sendRateBaseLastRecvRtt * FILLP_FC_STARTUP_RECV_SEND_INCREASE_LEVEL_1;
    }

    if (tmpGain < cmpGain) { // threshold  < 0.5
        alg2->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_2;
        alg2->sendRateSlowIncreaseNum++;
    } else {
        alg2->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1;
    }
}

static void FillpAlg2FcStateInit2startup(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    alg->sendRateIncreaseGainIndex = 0;
    FillpAlg2FcPackCalRateGain(alg);

    if (alg->recvRateAvgLastRtt > FILLP_FC_STARTUP_RECV_RATE_LAST_RTT_GAIN * FILLP_DEFAULT_INITIAL_RATE) {
        FILLP_LOGDTL("fillp_sock_id:%d fcState:%u,V_m:%u,S_((m-2)*4):%u,increase:%u,gain:%u,SlowIncrease:%u,"
            "sPkt:%u,sBytes:%u,"
            "sendRate:%u,rateExpected:%u,sendInterval:%lld",
            sock->index, alg->fcState, alg->recvRateAvgLastRtt, alg->sendRateBaseLastRecvRtt,
            alg->recvRateAvgLastRtt * FILLP_PERSENT_NUM / alg->sendRateBaseLastRecvRtt,
            alg->sendRateIncreaseGain, alg->sendRateSlowIncreaseNum,
            pcb->statistics.debugPcb.packIntervalSendPkt, pcb->statistics.debugPcb.packIntervalSendBytes,
            pcb->statistics.pack.periodSendRate, flowControl->sendRate, flowControl->sendInterval);
    }

    alg->sendRateBaseLastRecvRtt = alg->sendRateBaseLastSendRtt;
    alg->sendRateBaseLastSendRtt = flowControl->sendRate;

    alg->recvRateNumLastRtt = 0;
    alg->recvRateSumLastRtt = 0;

    alg->fcState = FILLP_FC_STATE_STARTUP; // Change to startup status
}

/* Inner function: only called by FillpAlg2PackTimer */
static void FillpAlg2FcPackTimerHandleInit(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;

    flowControl->sendRate *= (FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_BASE + alg->sendRateIncreaseGain);
    flowControl->sendRate /= FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_BASE;

    FillpAlg2CalSendInterval(pcb);

    alg->sendRateIncreaseGainIndex++;
    if (alg->sendRateIncreaseGainIndex < FILLP_FC_RTT_PACK_RATIO) {
        /* In send rate increase period and recv rate getting nothing currently */
        return;
    }

    FillpAlg2FcStateInit2startup(pcb);
}

static void FillpAlg2FcStartup2drain(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    alg->sendRateIncreaseGainIndex = 0;
    FillpAlg2FcPackCalRateGain(alg);

    if (alg->recvRateAvgLastRtt > FILLP_FC_STARTUP_RECV_RATE_LAST_RTT_GAIN * FILLP_DEFAULT_INITIAL_RATE) {
        FILLP_LOGDTL("fillp_sock_id:%d, fcState:%u,V_m:%u,S_((m-2)*4):%u,"
            "Increase:%u,gain:%u,SlowIncrease:%u,sendRate:%u,rateExpected:%u,maxRate:%u",
            sock->index, alg->fcState, alg->recvRateAvgLastRtt, alg->sendRateBaseLastRecvRtt,
            alg->recvRateAvgLastRtt * FILLP_PERSENT_NUM / alg->sendRateBaseLastRecvRtt,
            alg->sendRateIncreaseGain, alg->sendRateSlowIncreaseNum, pcb->statistics.pack.periodSendRate,
            flowControl->sendRate, alg->maxRecvRate);
    }

    if (alg->sendRateSlowIncreaseNum >= FILLP_FC_STARTUP_SLOW_INCREASE_MAX_NUM) {
        if (alg->maxRecvRate < FILLP_DEFAULT_MIN_RATE) { // Restart startup
            FILLP_LOGDBG("fillp_sock_id:%d fcstate:%u,slowIncrease:%u is max, MaxRecvRate less than init,reset to init",
                sock->index, alg->fcState, alg->sendRateSlowIncreaseNum);

            FillpFcResetInitState(alg);
            flowControl->sendRate = FILLP_DEFAULT_MIN_RATE;
            FillpAlg2CalSendInterval(pcb);
        } else {
            FILLP_LOGDBG("fillp_sock_id:%d fcState:%u,The slow increase num %u reach the max num,"
                "change to drain status",
                sock->index, alg->fcState, alg->sendRateSlowIncreaseNum);

            FillpFcAlg2DrainRate(alg);
            FillpAlg2CalSendInterval(pcb);
            alg->fcState = FILLP_FC_STATE_DRAIN;

            alg->historyMaxRecvRateArr[alg->historyMaxRecvRateIndex] = alg->maxRecvRate;
            FillpAlg2UpdateMaxRecvRate(alg, alg->maxRecvRate);
        }
        return;
    }

    if (alg->sendRateIncreaseGain == FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1) {
        alg->sendRateSlowIncreaseNum = 0;
    }

    alg->sendRateBaseLastRecvRtt = alg->sendRateBaseLastSendRtt;
    alg->sendRateBaseLastSendRtt = flowControl->sendRate;

    if ((alg->recvRateNumLastRtt != 0) || (alg->recvRateSumLastRtt != 0)) {
        alg->recvRateNumLastRtt = 0;
        alg->recvRateSumLastRtt = 0;
    }
}

/* Inner function: only called by FillpAlg2PackTimer */
static void FillpAlg2FcPackTimerStartup(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
#if defined(PDT_MIRACAST)
    FILLP_BOOL appLimited = alg->appLimited;
#else
    FILLP_BOOL appLimited = (alg->appDataMeetPackPeriodStatus == FILLP_TRUE) ? FILLP_FALSE : FILLP_TRUE;
#endif

    if (appLimited == FILLP_TRUE) {
        /* in case of not enough data to send,Reset the status,this will used to restart startup status once data is
         * enough. reset with current rate,and continue the startup once data is enough */
        alg->sendRateIncreaseGainIndex = 0;
        alg->sendRateSlowIncreaseNum = 0;
        alg->sendRateBaseLastRecvRtt = flowControl->sendRate;
        alg->sendRateBaseLastSendRtt = flowControl->sendRate;
        alg->recvRateSumLastRtt = FILLP_FC_STARTUP_RECV_RATE_LAST_RTT_GAIN * flowControl->sendRate; /* kbps */
        alg->recvRateAvgLastRtt = FILLP_FC_STARTUP_RECV_RATE_LAST_RTT_GAIN * flowControl->sendRate; /* kbps */
        alg->recvRateNumLastRtt = 1;
        alg->sendRateIncreaseGain = FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_LEVEL_1;
        return;
    }

    flowControl->sendRate *= (FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_BASE + alg->sendRateIncreaseGain);
    flowControl->sendRate /= FILLP_FC_STARTUP_SEND_RATE_INCREASE_GAIN_BASE;
    FillpAlg2CalSendInterval(pcb);

    alg->sendRateIncreaseGainIndex++;
    if (alg->sendRateIncreaseGainIndex < FILLP_FC_RTT_PACK_RATIO) {
        /* In send rate increase period and recv rate getting nothing currently */
        return;
    }

    FillpAlg2FcStartup2drain(pcb);
}

static void FillpFcCheckAppLimitStatus(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg2 *alg = (struct FillpFlowControlAlg2 *)flowControl->fcAlg;
    struct FtSocket *sock;
    FILLP_ULLONG actSendBytes;
    FILLP_ULLONG expSendBytes;
    FILLP_UINT32 totalSendingPacket;
    FILLP_UINT32 itemPoolSize;

    sock = FILLP_GET_SOCKET(pcb);
    /* actSendBytes compare to 8/10 of expSendBytes */
    actSendBytes = (FILLP_ULLONG)pcb->statistics.traffic.packSendBytes * FILLP_ALG2_ACTUAL_SEND_BYTES_FACTOR;
    expSendBytes = (FILLP_ULLONG)pcb->statistics.traffic.packExpSendBytes * FILLP_ALG2_EXPECTED_SEND_BYTES_FACTOR;

    totalSendingPacket = pcb->send.unSendList.size + pcb->send.redunList.nodeNum + pcb->send.unrecvList.nodeNum +
        pcb->send.unackList.count + pcb->send.itemWaitTokenLists.nodeNum;
    totalSendingPacket <<= 1;
    itemPoolSize = pcb->send.curItemCount;

    if ((actSendBytes < expSendBytes) && (totalSendingPacket < itemPoolSize)) {
        if (alg->appDataMeetPackPeriodStatus == FILLP_TRUE) {
            FILLP_LOGDTL("fillp_sock_id:%d fdState:%u,pending:%u less expected:%u", sock->index, alg->fcState,
                pcb->statistics.traffic.packSendBytes, pcb->statistics.traffic.packExpSendBytes);
        }
        alg->appDataMeetPackPeriodStatus = FILLP_FALSE;
    } else {
        if (alg->appDataMeetPackPeriodStatus == FILLP_FALSE) {
            FILLP_LOGDTL("fillp_sock_id:%d fdState:%u,pending:%u More than:%u", sock->index, alg->fcState,
                pcb->statistics.traffic.packSendBytes, pcb->statistics.traffic.packExpSendBytes);
        }
        alg->appDataMeetPackPeriodStatus = FILLP_TRUE;
    }
    pcb->statistics.traffic.packSendBytes = 0;
    pcb->statistics.traffic.packExpSendBytes = 0;
}

void FillpAlg2FcTimer(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg2 *alg = FILLP_NULL_PTR;

    if (pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("the pointer of pcb or pack is NULL");
        return;
    }

    FillpFcCheckAppLimitStatus(pcb);

    alg = (struct FillpFlowControlAlg2 *)pcb->send.flowControl.fcAlg;
    switch (alg->fcState) {
        case FILLP_FC_STATE_INIT:
            FillpAlg2FcPackTimerHandleInit(pcb);
            break;
        case FILLP_FC_STATE_STARTUP:
            FillpAlg2FcPackTimerStartup(pcb);
            break;
        default: /* No need to handle in case of the status without Init and startup status as per current flow control
                    rule */
            /* Did not disable outside STARTUP state,this could used to check the app limited status */
            break;
    }
}

#ifdef __cplusplus
}
#endif
