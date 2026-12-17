/*
 * Copyright (c) 2019~2026 Huawei Device Co., Ltd.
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

#ifdef FILLP_LINUX
#include <ifaddrs.h>
#endif

#include "fillp_flow_control_alg3.h"
#include "res.h"
#include "fillp_algorithm.h"
#include "fillp_common.h"
#include "fillp_output.h"

#ifdef FILLP_SUPPORT_GSO
#include "check_gso_support.h"
#endif
#ifdef FILLP_SUPPORT_QDISC
#include "nstackx_dev.h"
#include "nstackx_qdisc.h"
#ifdef FILLP_ASSIST_THREAD
#include "spunge_assist_thread.h"
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FC_ALG3_DRAIN_RATE(_alg)                                                                          \
    do {                                                                                                        \
        (_alg)->flowControl->sendRate = ((_alg)->maxRecvRate * FILLP_FC3_DRAIN_DIVISOR) / FILLP_FC3_DRAIN_BASE; \
        if ((_alg)->drainTimes > 0) {                                                                           \
            (_alg)->drainTimes--;                                                                               \
        }                                                                                                       \
    } while (0)

/* 7/8 * srtt + 1/8 * rtt */
#define FILLP_FC_ALG3_UPDATE_SRTT(_pre, _cur) ((((_pre) * 7) + (_cur)) / 8)

#ifdef FILLP_SUPPORT_QDISC
static void FillpAlg3GetInfCapFromQdisc(struct FillpPcb *pcb);
#endif

void FillpAlg3CalSendInterval(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
#ifdef PDT_MIRACAST
    FILLP_UINT32 minRate = FILLP_DEFAULT_FC3_MIN_RATE;
#else
    FILLP_UINT32 minRate = FILLP_DEFAULT_MIN_RATE;
#endif

    if (flowControl->sendRate < minRate) {
        flowControl->sendRate = minRate;
    } else if (flowControl->sendRate > alg->maxRateAllowed) {
        flowControl->sendRate = alg->maxRateAllowed;
    }

    FillpCalSendInterval(pcb);
}

static void FillpAlg3UpdateMaxRecvRate(struct FillpFlowControlAlg3 *alg, FILLP_UINT32 recvRate)
{
    FillpUpdateRecvRateSample(&alg->historyMaxRecvRate, recvRate, alg->historyMaxRecvRateIndex);
    alg->historyMaxRecvRateIndex = alg->historyMaxRecvRateIndex + 1;
    alg->historyMaxRecvRateIndex %= FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_NUM;
}

static void FillpAlg3FcInitRateGain(struct FillpFlowControlAlg3 *alg)
{
    FILLP_UINT32 i;
    FILLP_UINT32 randIndex1;
    FILLP_UINT32 randIndex2;
    FILLP_UINT32 randNumber;

    /* Init the base gain */
    for (i = 0; i < FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX; i++) {
        alg->rateGainBackoffLevelArray[i] = FILLP_FC3_PROBE_BASE;
    }

    randNumber = FILLP_FC3_PROBE_GAIN_INDEX_OFFSET +
        FILLP_CRYPTO_RAND() % (FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX - FILLP_FC3_PROBE_GAIN_INDEX_OFFSET);
    randIndex1 = (randNumber + FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX - 1) %
        FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX;
    randIndex2 = (randNumber + FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX - FILLP_FC3_PROBE_GAIN_INDEX_OFFSET) %
        FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX;
    alg->rateGainBackoffLevelArray[randNumber] = FILLP_FC3_PROBE_DRAIN;
    alg->rateGainBackoffLevelArray[randIndex1] = FILLP_FC3_PROBE_GAIN;
    alg->rateGainBackoffLevelArray[randIndex2] = FILLP_FC3_PROBE_GAIN;

    for (i = 0; i < FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX; i++) {
        FILLP_LOGDBG("Gain[%d]=%d", i, alg->rateGainBackoffLevelArray[i]);
    }
}

static void FillpAlg3GetInfCap(struct FillpPcb *pcb)
{
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT32 rate;
    FILLP_ULLONG cwnd;
    FILLP_ULLONG packIntervalCwnd;
    FILLP_ULLONG infCapTargetTmp;
#ifdef PDT_MIRACAST
    FILLP_UINT32 minRate = FILLP_DEFAULT_FC3_MIN_RATE;
#else
    FILLP_UINT32 minRate = FILLP_DEFAULT_MIN_RATE;
#endif

    rate = UTILS_MAX(alg->historyMaxRecvRate.rateSample[0].v, minRate);
    if (alg->fcState < FILLP_FC3_STATE_DRAIN) {
        rate = UTILS_MAX(rate, pcb->statistics.pack.periodAckByPackRate * FILLP_FC3_STARTUP_CAP_GAIN);
    }

    packIntervalCwnd = (FILLP_ULLONG)rate * alg->maxPackDeltaUs;
#ifdef PDT_MIRACAST
    cwnd = (FILLP_ULLONG)rate * (FILLP_ULLONG)alg->minRtt;
#else
    cwnd = (FILLP_ULLONG)rate * (FILLP_ULLONG)alg->periodMinRtt;
#endif

    /* alg->inf_cap_taget: 1 * BDP */
    infCapTargetTmp = cwnd + packIntervalCwnd;
    infCapTargetTmp /= (FILLP_ULLONG)FILLP_FC_IN_KBPS; /* Bytes */
    alg->infCapTarget = (FILLP_UINT32)infCapTargetTmp;

    /* alg->infCap: infCapGain * periodMinRtt * BW + T_pack * BW + ack_aggregation_cwnd */
    cwnd *= alg->infCapGain;
    cwnd += packIntervalCwnd;
    cwnd /= (FILLP_ULLONG)FILLP_FC_IN_KBPS; /* Bytes */
    alg->infCap = (FILLP_UINT32)cwnd;
}

static void FillpAlg3FlowControlInit(struct FillpPcb *pcb, struct FillpFlowControlAlg3 *alg)
{
    FILLP_UINT32 i;
    alg->flowControl = &pcb->send.flowControl;
    alg->appLimited = FILLP_FALSE;
    alg->fcState = FILLP_FC3_STATE_INIT;

    alg->historyMaxRecvRate.maxCnt = FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_NUM;
    alg->historyMaxRecvRateIndex = 0;

    for (i = 0; i < FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_NUM; i++) {
        alg->historyMaxRecvRate.rateSample[i].i = (FILLP_UINT8)i;
        alg->historyMaxRecvRate.rateSample[i].v = 0;
    }

    alg->drainStatus = FILLP_FALSE;
    alg->drainTimes = FILLP_FC3_DRAIN_NUM; /* drain  times */
    alg->maxRecvRate = 0;
    alg->maxRateAllowed = FILLP_GET_SOCKET(pcb)->resConf.flowControl.maxRate;

    alg->sendRateIncreaseGainIndex = 0;

    alg->lastPackRcvRate = 0;
    alg->rcvRateMeetBwCount = 0;
    alg->gainIndexFull = 0;
    for (i = 0; i < FILLP_FC3_PROBE_RTT_MAX_SAMPLE_NUM; i++) {
        alg->historyRttSample[i].t = 0;
        alg->historyRttSample[i].v = 0;
    }
    alg->historyRttSample[0].t = pcb->pcbInst->curTime;
    alg->historyRttSample[0].v = (FILLP_LLONG)pcb->rtt;
    alg->periodMinRtt = (FILLP_LLONG)pcb->rtt;
    alg->minRtt = (FILLP_LLONG)pcb->rtt;
    alg->srtt = (FILLP_LLONG)pcb->rtt;
    alg->infCapGain = FILLP_FC3_STARTUP_CAP_GAIN;
    alg->infBytes = 0;
    alg->drainBytes = 0;
    alg->peerRcvlistBytes = 0;
    alg->peerRcvlistAckSeq = pcb->send.maxAckNumFromReceiver;
    alg->drainTs = 0;

    alg->maxPackDeltaUs = FILLP_DEFAULT_APP_PACK_INTERVAL;
    alg->packDeltaUsArrayIndex = 0;
    for (i = 0; i < FILLP_FC3_PACK_RECV_INTERVAL_SAMPLE_NUM; i++) {
        alg->packDeltaUsArray[i] = 0;
    }
#ifdef PDT_MIRACAST
    alg->historyMaxRecvRate.rateSample[0].v = FILLP_DEFAULT_FC3_INITIAL_RATE;
#else
    alg->historyMaxRecvRate.rateSample[0].v = FILLP_DEFAULT_INITIAL_RATE;
#endif
}

FILLP_INT FillpAlg3FcInit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = FILLP_NULL_PTR;

    if (SockUpdatePktDataOpt(FILLP_GET_SOCKET(pcb), FILLP_OPT_FLAG_TIMESTAMP, 0) != ERR_OK) {
        return -1;
    }

    alg = SpungeAlloc(1, sizeof(struct FillpFlowControlAlg3), SPUNGE_ALLOC_TYPE_CALLOC);
    if (alg == FILLP_NULL_PTR) {
        return -1;
    }

    alg->historyMaxRecvRate.rateSample = SpungeAlloc(FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_NUM,
        sizeof(struct FillpRateSample), SPUNGE_ALLOC_TYPE_MALLOC);
    if (alg->historyMaxRecvRate.rateSample == FILLP_NULL_PTR) {
        SpungeFree(alg, SPUNGE_ALLOC_TYPE_CALLOC);
        FILLP_LOGERR("fillp to alloc historyMaxRecvRate.rateSample");
        return -1;
    }

    FillpAlg3FlowControlInit(pcb, alg);
    pcb->send.flowControl.fcAlg = alg;
    pcb->lastCalcTime = 0;

    /* in INIT state, tail protect judge threshold should be large than one RTT */
    pcb->send.tailProtect.judgeThreshold = FILLP_ONE_FIFTH_OF_RTT;
    pcb->send.retransmitRto = (FILLP_ULLONG)pcb->rtt;
    pcb->send.flowControl.sendRate = FILLP_DEFAULT_INITIAL_RATE;

    FillpAlg3GetInfCap(pcb);
    FillpAlg3FcInitRateGain(alg);
    FillpAlg3CalSendInterval(pcb);
#ifdef FILLP_SUPPORT_GSO
    CheckGSOSupport();
#endif

    return 0;
}

void FillpAlg3FcDeinit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;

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

void FillpAlg3CalPackInterval(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_UINT32 packInterval = FillpGetSockPackInterval(pcb);
#ifdef PDT_MIRACAST
    pcb->statistics.pack.packInterval = packInterval;
#else
    if ((pcb->rtt / FILLP_FC_RTT_PACK_RATIO) < packInterval) {
        // The min rtt that supported
        pcb->statistics.pack.packInterval = packInterval;
    } else {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_FC_RTT_PACK_RATIO);
    }
#endif

    pcb->send.packMoveToUnrecvThreshold = FILLP_FC_RTT_PACK_RATIO - 1;
}

void FillpAlg3PackTimer(void *argPcb)
{
    (void)argPcb;
}

static void FillpAlg3CalMaxPackRcvInterval(struct FillpPcb *pcb, FILLP_LLONG detaUs, FILLP_UINT32 packRate,
    FILLP_UINT32 periodSendRate)
{
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT32 index;
    FILLP_UINT32 maxDeltaUs = 0;

    pcb->statistics.debugPcb.curPackDeltaUs = detaUs;
    pcb->statistics.pack.periodAckByPackRate = packRate;
    pcb->statistics.pack.periodSendRate = periodSendRate;

    alg->packDeltaUsArrayIndex++;
    alg->packDeltaUsArrayIndex %= FILLP_FC3_PACK_RECV_INTERVAL_SAMPLE_NUM;
    alg->packDeltaUsArray[alg->packDeltaUsArrayIndex] = (FILLP_UINT32)((FILLP_ULONG)detaUs);

    /* find max value in  packDeltaUsArray */
    for (index = 0; index < FILLP_FC3_PACK_RECV_INTERVAL_SAMPLE_NUM; index++) {
        if (maxDeltaUs < alg->packDeltaUsArray[index]) {
            maxDeltaUs = alg->packDeltaUsArray[index];
        }
    }

    alg->maxPackDeltaUs = UTILS_MAX(maxDeltaUs, pcb->statistics.pack.packIntervalBackup);
}

#ifdef FILLP_SUPPORT_QDISC
static void FillpAlg3GetInfCapFromQdisc(struct FillpPcb *pcb)
{
    FILLP_LLONG calcInterval = pcb->pcbInst->curTime - pcb->lastCalcTime;
    if (calcInterval > FILLP_DEFAULT_APP_PACK_INTERVAL) {
        pcb->lastCalcTime = pcb->pcbInst->curTime;
        struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
        alg->infCap = QDISC_DEFAULT_LENGTH * FILLP_FRAME_MTU;
#ifdef FILLP_LINUX
        FILLP_UINT32 qDiscLeft;
        struct SpungePcb *spcb = (struct SpungePcb *)pcb->spcb;
        if (spcb->devName[0] == 0) {
            FILLP_INT32 ret = GetInterfaceNameByIP(((struct sockaddr_in *)&spcb->localAddr)->sin_addr.s_addr,
                spcb->devName, IFNAMESIZE);
            if (ret != FILLP_OK) {
                FILLP_LOGERR("get dev name failed");
                return;
            }
            spcb->ifIndex = (FILLP_INT)if_nametoindex(spcb->devName);
            FILLP_LOGDTL("dev name :%s", spcb->devName);
        }
#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
        if (SpungeQdiscInfoUpdate(spcb, pcb->pcbInst, &qDiscLeft) == FILLP_TRUE) {
            alg->infCap = qDiscLeft * FILLP_FRAME_MTU;
        }
#else
        if (GetQdiscLeftLength(spcb->devName, -1, &qDiscLeft) == FILLP_OK) {
            alg->infCap = qDiscLeft * FILLP_FRAME_MTU;
        }
#endif
#endif
    }
}
#endif

static void FillpAlg3CalDrainPktNum(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_UINT32 preDrainBytes = alg->drainBytes;

    if ((pack->flag & FILLP_PACK_FLAG_RCV_LIST_BYTES) && (pcb->send.inSendBytes > (FILLP_ULLONG)pack->rcvListBytes)) {
        alg->infBytes = (FILLP_UINT32)(pcb->send.inSendBytes - (FILLP_ULLONG)pack->rcvListBytes);
    } else {
        alg->infBytes = 0;
    }

    if (alg->infBytes > alg->infCap) {
        alg->drainBytes = alg->infBytes - alg->infCap;
        if ((alg->drainStatus == FILLP_TRUE) && (preDrainBytes < alg->drainBytes)) {
            alg->drainBytes = preDrainBytes;
        } else {
            alg->drainTs = pcb->pcbInst->curTime;
            alg->drainStatus = FILLP_TRUE;
        }
    } else {
        alg->drainBytes = 0;
        alg->drainStatus = FILLP_FALSE;
    }
}

static void FillpAlg3FcHandleInit(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_UINT32 baseSendRate;

    alg->drainStatus = FILLP_FALSE;
    /* fc state keeps in INIT state until socket start send data */
    if (pcb->statistics.traffic.totalSend == 0) {
        return;
    }

    /* in INIT state, tail protect judge threshold should be large than one RTT */
    pcb->send.tailProtect.judgeThreshold = FILLP_ONE_FIFTH_OF_RTT;
    alg->sendRateIncreaseGainIndex++;
    if ((alg->sendRateIncreaseGainIndex < FILLP_FC_RTT_PACK_RATIO) && (pack->rate == 0)) {
        /* In send rate increase period and recv rate getting nothing currently */
        return;
    }

    alg->lastPackRcvRate = pack->rate;
    alg->maxRecvRate = pack->rate;
    alg->historyMaxRecvRate.rateSample[0].v = pack->rate;
    alg->historyMaxRecvRate.rateSample[0].i = 0;

    baseSendRate = UTILS_MAX(alg->maxRecvRate, FILLP_INITIAL_RATE);
    flowControl->sendRate = baseSendRate * FILLP_FC3_INIT_STARTUP_GAIN;
    FillpAlg3CalSendInterval(pcb);

    pcb->send.tailProtect.judgeThreshold = pcb->send.tailProtect.minJudgeThreshold;
#if FILLP_DEFAULT_FC3_STARTUP_DRAIN_EN
    alg->fcState = FILLP_FC3_STATE_STARTUP;
    alg->rcvRateMeetBwCount = 0;
    FILLP_LOGDTL("fillp_sock_id:%d, fcState INIT -> STARTUP, maxRate:%u, sendRateIncreaseGainIndex:%hhu",
        FILLP_GET_SOCKET(pcb)->index, alg->maxRecvRate, alg->sendRateIncreaseGainIndex);
#else
    alg->fcState = FILLP_FC3_STATE_BW_PROBE;
    alg->probeBwStm = pcb->pcbInst->curTime;
    FILLP_LOGDTL("fillp_sock_id:%d, fcState INIT -> BW_PROBE, maxRate:%u, sendRateIncreaseGainIndex:%hhu",
        FILLP_GET_SOCKET(pcb)->index, alg->maxRecvRate, alg->sendRateIncreaseGainIndex);
#endif
}

static void FillpAlg3FcHandleStartup(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_UINT32 baseSendRate;
    FILLP_BOOL startUpFast = FILLP_DEFAULT_FC3_STARTUP_FAST;

    if ((alg->appLimited == FILLP_TRUE) || (pack->rate < FILLP_DEFAULT_MIN_RATE)) {
        FILLP_LOGDTL("fillp_sock_id:%d no enoughData or packRate %u less minRate %u", FILLP_GET_SOCKET(pcb)->index,
            pack->rate, FILLP_DEFAULT_MIN_RATE);
        alg->lastPackRcvRate = pack->rate;
        return;
    }

    if (pack->rate > alg->maxRecvRate) {
        alg->maxRecvRate = pack->rate;
        alg->historyMaxRecvRate.rateSample[0].v = pack->rate;
        alg->historyMaxRecvRate.rateSample[0].i = 0;
    }

    baseSendRate = UTILS_MAX(alg->maxRecvRate, FILLP_DEFAULT_MIN_RATE);
    flowControl->sendRate = baseSendRate * FILLP_FC3_INIT_STARTUP_GAIN;
    FillpAlg3CalSendInterval(pcb);

    if ((pack->rate * FILLP_FC3_STARTUP_INCREASE_BASE) > (alg->lastPackRcvRate * FILLP_FC3_STARTUP_INCREASE_LEVEL)) {
        FILLP_LOGDBG("fillp_sock_id:%d, rcv_rate:%u, srcv_rate:%u, rcvRateMeetBwCount:%u",
            FILLP_GET_SOCKET(pcb)->index, pack->rate, alg->lastPackRcvRate, alg->rcvRateMeetBwCount);
        alg->rcvRateMeetBwCount = 0;
        alg->drainStatus = FILLP_FALSE;
    } else {
        alg->rcvRateMeetBwCount++;
    }
    alg->lastPackRcvRate = pack->rate;

    if ((alg->rcvRateMeetBwCount < FILLP_FC3_STARTUP_MEET_BW_THRESH) &&
        ((startUpFast == FILLP_TRUE) || (pcb->statistics.debugPcb.nackRcv == 0)) &&
        (alg->srtt <= (FILLP_LLONG)pcb->rtt * FILLP_FC3_STARTUP_SRTT_OVER_RTT_THRESH)) {
        return;
    }

    alg->drainTimes = FILLP_FC3_DRAIN_NUM;
    FILLP_FC_ALG3_DRAIN_RATE(alg);
    FillpAlg3CalSendInterval(pcb);
    alg->infCapGain = FILLP_FC3_PROBE_CAP_GAIN;
    alg->fcState = FILLP_FC3_STATE_DRAIN;
    alg->historyMaxRecvRate.rateSample[0].v = alg->maxRecvRate;
    alg->historyMaxRecvRate.rateSample[0].i = 0;
    alg->historyMaxRecvRateIndex = 1;
    FILLP_LOGDTL("fillp_sock_id:%d, fcState STARTUP -> DRAIN, maxRate:%u, rcvRateMeetBwCount:%u,"
        "startup_nack_recv:%u, srtt:%lld, rtt:%llu",
        FILLP_GET_SOCKET(pcb)->index, alg->maxRecvRate, alg->rcvRateMeetBwCount,
        pcb->statistics.debugPcb.nackRcv, alg->srtt, pcb->rtt);
}

static void FillpAlg3FcHandleDrain(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_UINT32 baseSendRate;

    alg->drainStatus = FILLP_FALSE;
    if (pack->rate > alg->historyMaxRecvRate.rateSample[0].v) {
        FillpAlg3UpdateMaxRecvRate(alg, pack->rate);
    }

    if ((alg->drainTimes > 0) && (alg->infBytes > alg->infCapTarget)) {
        FILLP_FC_ALG3_DRAIN_RATE(alg);
        FillpAlg3CalSendInterval(pcb);
        return;
    }

    baseSendRate = alg->historyMaxRecvRate.rateSample[0].v;
    flowControl->sendRate = baseSendRate / FILLP_FC3_PROBE_BASE;
    flowControl->sendRate *= alg->rateGainBackoffLevelArray[alg->maxRecvRateGainIndex];
    if (FILLP_FC3_PROBE_GAIN == alg->rateGainBackoffLevelArray[alg->maxRecvRateGainIndex]) {
        alg->maxRateAllowed = alg->maxRateAllowed * FILLP_FC3_PROBE_GAIN / FILLP_FC3_PROBE_BASE;
    }
    FillpAlg3CalSendInterval(pcb);
    FILLP_LOGDTL("fillp_sock_id:%d, fcState DRAIN -> PROBE_BW, drainTimes:%hhu, infBytes:%u, infCap:%u",
        FILLP_GET_SOCKET(pcb)->index, alg->drainTimes, alg->infBytes, alg->infCap);
    alg->probeBwStm = pcb->pcbInst->curTime;
    alg->fcState = FILLP_FC3_STATE_BW_PROBE;
}

static FILLP_UINT32 FillpAlg3FcSendRateGet(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    struct FillpRateSample *historyMaxRecvRate)
{
    FILLP_UINT32 baseSendRate;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;

    /* if queueing delay or pktloss is out of STRESH,then enter backoff */
    if ((pack->queueingDelay > FILLP_FC3_PROBE_RTT_INCREASE_RATIO_THRESHOLD * alg->periodMinRtt) ||
        (pack->pktLoss >= FILLP_FC3_PROBE_PKT_LOSS_STRESH)) {
        if (historyMaxRecvRate[0].v > FILLP_FC3_PROBE_RECV_RATE_THRESHOLD *
            historyMaxRecvRate[FILLP_FC3_PROBE_HISTORY_PACK_MID_SAMPLE_NUM].v) {
            baseSendRate = FILLP_FC3_PROBE_RTT_BASE_SEND_RATE_RATIO * historyMaxRecvRate[0].v;
            baseSendRate /= FILLP_FC3_PROBE_RTT_BASE_SEND_RATE_DIVISOR;
        } else {
            baseSendRate = historyMaxRecvRate[FILLP_FC3_PROBE_HISTORY_PACK_MID_SAMPLE_NUM].v;
        }
        FILLP_LOGDBG("fillp_sock_id:%d, baseSendRate:%u, max:%u, middle:%u, srtt:%lld,"
            "periodMinRtt:%lld, pktLoss:%u",
            sock->index, baseSendRate, historyMaxRecvRate[0].v,
            historyMaxRecvRate[FILLP_FC3_PROBE_HISTORY_PACK_MID_SAMPLE_NUM].v, alg->srtt, alg->periodMinRtt,
            pack->pktLoss);
    } else {
        baseSendRate = historyMaxRecvRate[0].v;
    }
    return baseSendRate;
}

static void FillpAlg3FcHandleBwProbe(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    struct FillpRateSample *historyMaxRecvRate = alg->historyMaxRecvRate.rateSample;
    FILLP_UINT32 baseSendRate;
    FILLP_UINT32 recvRate = pack->rate;

    alg->lastPackRcvRate = pack->rate;

#ifdef PDT_MIRACAST
    recvRate = UTILS_MAX(recvRate, FILLP_DEFAULT_FC3_MIN_RATE);
#else
    recvRate = UTILS_MAX(recvRate, FILLP_DEFAULT_MIN_RATE);
#endif
    if (((recvRate * FILLP_FC3_PROBE_BASE) > (historyMaxRecvRate[0].v * FILLP_FC3_PROBE_GAIN)) &&
        (alg->gainIndexFull == 1)) {
        /* Update the recvRate to 1.125*rate in case rate was more huge */
        recvRate = historyMaxRecvRate[0].v * FILLP_FC3_PROBE_GAIN / FILLP_FC3_PROBE_BASE;
        FILLP_LOGDBG("fillp_sock_id:%d, The pack recv rate:%u larger than 1.125*maxRecvRate:%u,"
            "the update max recv rate:%u",
            sock->index, pack->rate, historyMaxRecvRate[0].v, recvRate);
    }

    FillpAlg3UpdateMaxRecvRate(alg, recvRate);
    baseSendRate = FillpAlg3FcSendRateGet(pcb, pack, historyMaxRecvRate);

    /* drain to target */
    if (alg->maxRecvRateGainIndex >= FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX) {
        FILLP_LOGERR("fillp_sock_id:%d, alg3:rateGainBackoffLevelArray may out of bound:"
            "alg->maxRecvRateGainIndex:%u", sock->index, alg->maxRecvRateGainIndex);
        return;
    }
    if (alg->rateGainBackoffLevelArray[alg->maxRecvRateGainIndex] == FILLP_FC3_PROBE_GAIN) {
        flowControl->sendRate = (baseSendRate * FILLP_FC3_PROBE_GAIN) / FILLP_FC3_PROBE_BASE;
        alg->maxRateAllowed = (alg->maxRateAllowed * FILLP_FC3_PROBE_GAIN) / FILLP_FC3_PROBE_BASE;
#if FILLP_DEFAULT_FC3_BW_PROBE_DRAIN2TARGET_EN
    } else if (alg->infBytes > alg->infCapTarget) { /* inflight > 1bdp */
        flowControl->sendRate = (baseSendRate * FILLP_FC3_PROBE_DRAIN) / FILLP_FC3_PROBE_BASE;
#endif
    } else { /* inflight <= 1bdp */
        flowControl->sendRate = baseSendRate;
    }

    FillpAlg3CalSendInterval(pcb);
    FILLP_LOGDBG("fillp_sock_id:%d, sendRate:%u, baseSendRate:%u, gain:%u, max:%u, maxRateAllowed:%u", sock->index,
        flowControl->sendRate, baseSendRate, alg->rateGainBackoffLevelArray[alg->maxRecvRateGainIndex],
        historyMaxRecvRate[0].v, alg->maxRateAllowed);

    alg->maxRecvRateGainIndex++;
    alg->maxRecvRateGainIndex %= FILLP_FC3_PROBE_HISTORY_PACK_MAX_RATE_GAIN_INDEX;
    if (alg->maxRecvRateGainIndex == 0) {
        alg->gainIndexFull = 1;
    }
}

static void FillpAlg3FcHandleRttProbe(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;

    FILLP_UNUSED_PARA(pack);
    flowControl->sendRate = FILLP_DEFAULT_MIN_RATE;
    FillpAlg3CalSendInterval(pcb);
}

static inline void FillpUdpateSrtt(struct FillpPcb *pcb, FILLP_LLONG rtt)
{
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;

    if (rtt > 0) {
        alg->srtt = FILLP_FC_ALG3_UPDATE_SRTT(alg->srtt, rtt);
    }
}

static void FillpUdpateMinRtt(struct FillpPcb *pcb, FILLP_LLONG rtt, FILLP_LLONG curTime)
{
    FILLP_LLONG expiredTime = FILLP_FC3_HISTORY_RTT_EXPIRE_TIME;
    FILLP_LLONG oldTime = curTime;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT16 i;
    FILLP_LLONG minRtt = 0x7FFFFFFFFFFFFFFF;
    struct FillpRttSample *oldRttSample =
        &alg->historyRttSample[((FILLP_UINT16)FILLP_FC3_PROBE_RTT_MAX_SAMPLE_NUM) - 1];

    if (alg->minRtt > rtt) {
        alg->minRtt = rtt;
    }

    /* Reset all expired rtt and insert the new rtt */
    for (i = 0; i < FILLP_FC3_PROBE_RTT_MAX_SAMPLE_NUM; i++) {
        /* Reset expired rtt */
        if ((alg->historyRttSample[i].t != 0) && (curTime > (alg->historyRttSample[i].t + expiredTime))) {
            alg->historyRttSample[i].t = 0;
            alg->historyRttSample[i].v = 0;
            FILLP_LOGDBG("rtt %lld, expired: %lld", alg->historyRttSample[i].v, expiredTime);
        }

        if ((alg->historyRttSample[i].t != 0) && (oldTime > alg->historyRttSample[i].t)) {
            oldTime = alg->historyRttSample[i].t;
            oldRttSample = (struct FillpRttSample *)&alg->historyRttSample[i];
        }

        /* insert the new rtt */
        if ((alg->historyRttSample[i].t == 0) && (rtt > 0)) {
            alg->historyRttSample[i].t = curTime;
            alg->historyRttSample[i].v = rtt;
            rtt = 0;
            FILLP_LOGDBG("insert rtt %lld", alg->historyRttSample[i].v);
        }

        if ((alg->historyRttSample[i].v != 0) && (minRtt > alg->historyRttSample[i].v)) {
            minRtt = alg->historyRttSample[i].v;
        }
    }

    /* historyRttSample is full, and all rtt sample was not time out */
    if (rtt != 0) {
        oldRttSample->t = curTime;
        oldRttSample->v = rtt;
        if (rtt < minRtt) {
            minRtt = rtt;
        }
        FILLP_LOGDBG("[ALG3 WARING historyRttSample is full, all rtt sample was not time out");
    }

    if ((minRtt != 0x7FFFFFFFFFFFFFFF) && (alg->periodMinRtt != minRtt)) {
        alg->periodMinRtt = minRtt;
        FillpAjustTlpParameterByRtt(pcb, alg->periodMinRtt);
    }
}

void FillpAlg3HdlPackFlag(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPktPack *pack = (struct FillpPktPack *)argPack;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

    if (pack->flag & FILLP_PACK_FLAG_PKT_NUM_SEG) {
        alg->appLimited = FillpAppLimitedStatus(pcb, pack->bgnPktNum, pack->endPktNum);
    } else {
        alg->appLimited = FILLP_FALSE;
    }

    if (pack->flag & FILLP_PACK_FLAG_OWD) {
        FILLP_LLONG owdRtt = (FILLP_LLONG)((((FILLP_ULLONG)curTime & 0xFFFFFFFF) - pack->owdPktSendTs) -
            pack->owdPackDelay);
        if (owdRtt > 0) {
#ifdef FILLP_SUPPORT_MP
            FillpMpUpdateRtt(pcb, (FILLP_UINT32)owdRtt, pack->owdPktSendTs);
#endif
            FillpUdpateMinRtt(pcb, owdRtt, curTime);
            FillpUdpateSrtt(pcb, owdRtt);
            pcb->send.retransmitRto = (FILLP_ULLONG)alg->srtt + pcb->statistics.pack.packIntervalBackup;
        } else {
            FILLP_LOGERR("error owdRtt:%lld, curTime:%lld, owdPktSendTs:%u, owdPackDelay:%u", owdRtt, curTime,
                pack->owdPktSendTs, pack->owdPackDelay);
        }
    }

    if (pack->flag & FILLP_PACK_FLAG_RCV_LIST_BYTES) {
        struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;
        alg->peerRcvlistBytes = pack->rcvListBytes;
        alg->peerRcvlistAckSeq = pktHdr->seqNum;
    }
}

static void FillpAlg3CalcInfCap(struct FillpPcb *pcb, struct FillpPktPack *pack, struct FillpFlowControlAlg3 *alg)
{
#ifdef FILLP_SUPPORT_QDISC
    if ((pack->queueingDelay > FILLP_FC3_PROBE_RTT_INCREASE_RATIO_THRESHOLD * alg->periodMinRtt) ||
        (pack->pktLoss >= FILLP_FC3_PROBE_PKT_LOSS_STRESH)) {
        FillpAlg3GetInfCap(pcb);
        FILLP_LOGDTL("old alg3");
    } else {
        FillpAlg3GetInfCapFromQdisc(pcb);
        FILLP_LOGDTL("new alg3");
    }
#else
    FillpAlg3GetInfCap(pcb);
#endif
    FILLP_LOGDBG("probe current network: queue_delay: %u, loss %u, infCap :%u, last calctime: %lld",
        pack->queueingDelay, pack->pktLoss, alg->infCap, pcb->lastCalcTime);
}

static void FillpAlg3PackStateProcess(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_UINT32 maxRateAllowed;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    if (((pack->pktLoss >= FILLP_MAX_LOSS_PERCENTAGE) || (pack->rate == FILLP_NULL)) &&
        (alg->appLimited == FILLP_TRUE) && (alg->fcState != FILLP_FC3_STATE_INIT)) { // Update pktloss rate
        FILLP_LOGDBG("fillp_sock_id:%d Invalid loss/recvRate,NoEngoughData.loss:%u,Recvrate:%u", sock->index,
            pack->pktLoss, pack->rate);
        return;
    }

    /* Update the allowed max rate */
    maxRateAllowed = FILLP_GET_SOCKET(pcb)->resConf.flowControl.maxRate;
    if (pack->oppositeSetRate && (pack->flag & FILLP_PACK_FLAG_WITH_RATE_LIMIT) &&
        (pack->oppositeSetRate < maxRateAllowed)) {
        alg->maxRateAllowed = pack->oppositeSetRate;
    } else {
        alg->maxRateAllowed = maxRateAllowed;
    }

#ifdef PDT_MIRACAST
    sock->resConf.flowControl.constRateEnbale = FILLP_TRUE;
    sock->resConf.flowControl.maxRate = FILLP_DEFAULT_FC3_MAX_RATE;
#endif

    switch (alg->fcState) {
        case FILLP_FC3_STATE_INIT:
            FillpAlg3FcHandleInit(pcb, pack);
            break;
        case FILLP_FC3_STATE_STARTUP:
            FillpAlg3FcHandleStartup(pcb, pack);
            break;
        case FILLP_FC3_STATE_DRAIN:
            FillpAlg3FcHandleDrain(pcb, pack);
            break;
        case FILLP_FC3_STATE_BW_PROBE:
            FillpAlg3FcHandleBwProbe(pcb, pack);
            break;
        case FILLP_FC3_STATE_RTT_PROBE:
            FillpAlg3FcHandleRttProbe(pcb, pack);
            break;
        default:
            FILLP_LOGDTL("fillp_sock_id:%d fcState:%u wrong", sock->index, alg->fcState);
            break;
    }
}

void FillpAlg3AnalysePack(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPktPack *pack = (struct FillpPktPack *)argPack;
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FILLP_LLONG detaUs;

    FILLP_UINT32 periodSendRate; /* Kbps */
    double retryRatio;

    detaUs = pcb->pcbInst->curTime - pcb->statistics.debugPcb.packRecvedTimeInterval;
    if (detaUs == 0) {
        FILLP_LOGDBG("fillp_sock_id:%d detaUs is null", sock->index);
        periodSendRate = 0;
    } else {
        double rate = (double)pcb->statistics.debugPcb.packIntervalSendBytes * FILLP_FC_IN_BIT;
        rate *= FILLP_BPS_TO_KBPS;
        rate /= detaUs;
        periodSendRate = (FILLP_UINT32)rate;
    }

    FillpAlg3CalMaxPackRcvInterval(pcb, detaUs, pack->rate, periodSendRate);
    FillpAlg3CalcInfCap(pcb, pack, alg);
    FillpAlg3CalDrainPktNum(pcb, pack);
    FillpCalRedunRate(pcb, alg->historyMaxRecvRate.rateSample[0].v, pack->pktLoss, alg->periodMinRtt);

    retryRatio = (double)pcb->statistics.traffic.totalSend - (double)pcb->statistics.traffic.totalSendFailed;
    retryRatio = (retryRatio <= 0) ? 0 : (double)pcb->statistics.traffic.totalRetryed * 100 / retryRatio;
    /* Log the current status  Retransmission */
    FILLP_LOGDTL("fillp_sock_id:%d, fcState:%u,rateExpected:%u,periodRate:%u,detaUs:%lld, "
        "maxRecvRate:%u,Loss:%u,recvRate:%u, packIntervalSendBytes:%u, recv_n:%u, "
        "appLimited:%u, unSendList:%u,unackList:%u,unrecvList:%u, itemWaitTokenLists:%u, "
        "redunList:%u, curItemCount:%u, pkt_max_send_count:%u, totalSendFailed:%u, retry:%u, "
        "totalSend:%u, retryRatio:%.2f, ",
        sock->index, alg->fcState, flowControl->sendRate, periodSendRate, detaUs,
        alg->historyMaxRecvRate.rateSample[0].v, pack->pktLoss, pack->rate,
        pcb->statistics.debugPcb.packIntervalSendBytes, pack->rcvListBytes, alg->appLimited, pcb->send.unSendList.size,
        pcb->send.unackList.count, pcb->send.unrecvList.nodeNum, pcb->send.itemWaitTokenLists.nodeNum,
        pcb->send.redunList.nodeNum, pcb->send.curItemCount, pcb->statistics.debugPcb.onePktMaxSendCount,
        pcb->statistics.traffic.totalSendFailed, pcb->statistics.traffic.totalRetryed,
        pcb->statistics.traffic.totalSend, retryRatio);

    FILLP_LOGDTL("fillp_sock_id:%d, minRtt:%lld, current periodMinRtt:%lld, s_rtt:%lld, queueingDelay:%u,"
        "infBytes:%u, infCap:%u, infCapGain:%u, drainBytes:<%u, %u>"
        "infCapTarget:%u,  unrecvRedunListBytes:%llu, in_send:%llu",
        sock->index, alg->minRtt, alg->periodMinRtt, alg->srtt, pack->queueingDelay, alg->infBytes, alg->infCap,
        alg->infCapGain, alg->drainStatus, alg->drainBytes, alg->infCapTarget, pcb->send.unrecvRedunListBytes,
        pcb->send.inSendBytes);

    pcb->statistics.debugPcb.packRecvedTimeInterval = pcb->pcbInst->curTime;
    pcb->statistics.debugPcb.packIntervalSendBytes = FILLP_NULL;
    pcb->statistics.debugPcb.packIntervalSendPkt = FILLP_NULL;

    FillpAlg3PackStateProcess(pcb, pack);
}

#ifdef PDT_MIRACAST
void FillpAlg3UpdateExpectSendBytes(void *argPcb, FILLP_UINT32 *expectBytes)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT32 bytesExpected;
    FILLP_UINT32 infBytes;

    if (pcb->pktSize == 0) {
        FILLP_LOGERR("pcb->pktSize is zero!");
        return;
    }

    if ((alg->peerRcvlistBytes != 0) && FillpNumIsbigger(pcb->send.maxAckNumFromReceiver, alg->peerRcvlistAckSeq)) {
        FILLP_UINT32 ackBytes = pcb->send.maxAckNumFromReceiver - alg->peerRcvlistAckSeq;
        if (alg->peerRcvlistBytes > ackBytes) {
            alg->peerRcvlistBytes -= ackBytes;
        } else {
            alg->peerRcvlistBytes = 0;
        }
        alg->peerRcvlistAckSeq = pcb->send.maxAckNumFromReceiver;
    }

    if (pcb->send.inSendBytes > alg->peerRcvlistBytes) {
        infBytes = (FILLP_UINT32)(pcb->send.inSendBytes - alg->peerRcvlistBytes);
    } else {
        infBytes = 0;
    }

    if (alg->infCap > infBytes) {
        bytesExpected = alg->infCap - infBytes; // cwn left
    } else if (pcb->send.unrecvRedunListBytes != 0) {
        bytesExpected = (FILLP_UINT32)pcb->send.unrecvRedunListBytes;
    } else {
        bytesExpected = 0;
    }

    if (bytesExpected > *expectBytes) {
        bytesExpected = *expectBytes;
    }

    if (bytesExpected) {
        FILLP_UINT32 sendBytes = FillpSendOne(pcb, bytesExpected, FILLP_SEND_ONE_ACK_NUM);
        if ((sendBytes > 0) && (bytesExpected >= (FILLP_UINT32)sendBytes)) {
            pcb->send.flowControl.remainBytes = (bytesExpected - (FILLP_UINT32)sendBytes);
        } else {
            pcb->send.flowControl.remainBytes = 0;
        }
    }

    if (pcb->send.flowControl.remainBytes >= (FILLP_UINT32)pcb->pktSize) {
        pcb->send.flowControl.remainBytes %= (FILLP_UINT32)pcb->pktSize;
    }

    *expectBytes = pcb->send.flowControl.remainBytes;
}

#else
void FillpAlg3UpdateExpectSendBytes(void *argPcb, FILLP_UINT32 *expectBytes)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    FILLP_UINT32 expect = *expectBytes;
    FILLP_UINT32 unsendListBytesExpect;
    FILLP_UINT32 detlaDrain = 0;
    FILLP_ULLONG detlaTime;

    if (alg->drainStatus == FILLP_FALSE) {
        return;
    }

    /* drainBytes just only drain unSendList, unRecvList(loss packet) should be send once send enable even drainBytes
     * is not 0 */
    if (pcb->send.unrecvRedunListBytes >= expect) {
        alg->drainBytes = 0;
        alg->drainStatus = FILLP_FALSE;
        return;
    }

    if (alg->drainTs != 0) {
        detlaTime = pcb->pcbInst->curTime - alg->drainTs;
        detlaDrain =
            (FILLP_UINT32)(((FILLP_ULLONG)detlaTime * alg->historyMaxRecvRate.rateSample[0].v) / FILLP_FC_IN_KBPS);
        alg->drainTs = 0;
    }

    if (detlaDrain >= alg->drainBytes) {
        alg->drainBytes = 0;
        alg->drainStatus = FILLP_FALSE;
        return;
    }
    alg->drainBytes -= detlaDrain;

    unsendListBytesExpect = expect - pcb->send.unrecvRedunListBytes;
    if (alg->drainBytes > unsendListBytesExpect) {
        alg->drainBytes -= unsendListBytesExpect;
        expect = pcb->send.unrecvRedunListBytes;
    } else {
        expect = expect - alg->drainBytes;
        alg->drainBytes = 0;
    }

    if (alg->drainBytes == 0) {
        alg->drainStatus = FILLP_FALSE;
    }

    *expectBytes = expect;
}
#endif

static void FillpAlg3FcTimerHandleInit(struct FillpPcb *pcb)
{
    FILLP_UNUSED_PARA(pcb);
}

static void FillpAlg3FcTimerHandleStartup(struct FillpPcb *pcb)
{
    FILLP_UNUSED_PARA(pcb);
}

static void FillpAlg3FcTimerHandleBwProbe(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_LLONG detaTime;
    FILLP_LLONG period = FILLP_FC3_PROBE_BW_PERIOD;

    detaTime = pcb->pcbInst->curTime - alg->probeBwStm;
    if (detaTime > period) {
        alg->probeRttStm = pcb->pcbInst->curTime;
        alg->fcState = FILLP_FC3_STATE_RTT_PROBE;
        flowControl->sendRate = FILLP_DEFAULT_MIN_RATE;
        FillpAlg3CalSendInterval(pcb);
        FILLP_LOGDTL("fillp_sock_id:%d, PROBE_BW->PROBE_RTT, send rate:%u, detaTime:%lld, period:%lld",
            FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate, detaTime, period);
    }
}

static void FillpAlg3FcTimerHandleRttProbe(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)flowControl->fcAlg;
    FILLP_LLONG detaTime;
    FILLP_UINT32 baseSendRate;
    FILLP_LLONG backoffPeriod = UTILS_MAX(alg->srtt, FILLP_FC3_BACKOFF_PERIOD); /* probe rtt period */

    detaTime = pcb->pcbInst->curTime - alg->probeRttStm;
    if (detaTime > backoffPeriod) {
        alg->probeBwStm = pcb->pcbInst->curTime;
        alg->fcState = FILLP_FC3_STATE_BW_PROBE;
        baseSendRate = alg->historyMaxRecvRate.rateSample[0].v;
        flowControl->sendRate = baseSendRate;
        FillpAlg3CalSendInterval(pcb);
        FILLP_LOGDTL("fillp_sock_id:%d, ROBE_RTT->PROBE_BW, send rate:%u, detaTime:%lld, period:%lld",
            FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate, detaTime, backoffPeriod);
    }
}

void FillpAlg3FcTimer(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;

    switch (alg->fcState) {
        case FILLP_FC3_STATE_INIT:
            FillpAlg3FcTimerHandleInit(pcb);
            break;
        case FILLP_FC3_STATE_STARTUP:
            FillpAlg3FcTimerHandleStartup(pcb);
            break;
        case FILLP_FC3_STATE_BW_PROBE:
            FillpAlg3FcTimerHandleBwProbe(pcb);
            break;
        case FILLP_FC3_STATE_RTT_PROBE:
            FillpAlg3FcTimerHandleRttProbe(pcb);
            break;
        default:
            break;
    }
}

FILLP_UINT32 FIllpAlg3FcGetSrtt(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg3 *alg = (struct FillpFlowControlAlg3 *)pcb->send.flowControl.fcAlg;
    return (FILLP_UINT32)alg->srtt;
}

#ifdef __cplusplus
}
#endif
