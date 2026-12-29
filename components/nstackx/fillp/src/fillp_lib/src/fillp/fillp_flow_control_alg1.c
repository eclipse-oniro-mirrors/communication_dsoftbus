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

#include "fillp_flow_control_alg1.h"
#include "res.h"
#include "fillp_algorithm.h"
#include "fillp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

static void FillpFcPktLossProbeThreshInc(struct FillpFlowControlAlg1 *flowControl)
{
    flowControl->fcPktLossContinueInTheRangeCount++;

    // 15 is three times of max pack interval factor (3,4,5)
    if (flowControl->fcPktLossContinueInTheRangeCount >= FILLP_FC_PKT_LOSS_IN_RANGE_THRESHOLD) {
        flowControl->fcPktLossProbeThresholdNow++;
        if (flowControl->fcPktLossProbeThresholdNow >= FILLP_FC_PKT_LOSS_PROBE_THRESH_MAX) {
            flowControl->fcPktLossProbeThresholdNow = FILLP_FC_PKT_LOSS_PROBE_THRESH_MAX;
        }
        flowControl->fcPktLossContinueInTheRangeCount = FILLP_NULL;
    }
}

static inline void FillpInnerFcResetFlag(struct FillpFlowControlAlg1 *flowControl)
{
    flowControl->lastAjustTypeCount = FILLP_NULL;
    flowControl->lossTooMuchCount = FILLP_NULL;
    flowControl->lastAjustType = RATE_ADJUST_TYPE_INCREASE;
    flowControl->fc3DecreasStatusMaxRate = FILLP_DEFAULT_MIN_RATE;
    flowControl->fcDecreasStatusAvgRate = FILLP_NULL;
}

static void FillpInnerAdjustSendRate(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT32 maxRateAllowed, struct FillpFlowControlAlg1 *flowControlAlg1)
{
    FILLP_UINT32 tempFlowControlSendRate;
    struct FillpFlowControl *flowControl = flowControlAlg1->flowControl;

    /* to protect the sending rate,not to exceed u32_t */
    if (flowControl->sendRate >= FILLP_SEND_RATE_UPPER_GUARD) {
        flowControl->sendRate = maxRateAllowed;

        flowControlAlg1->lastAjustTypeCount = FILLP_NULL;
        flowControlAlg1->lastAjustType = RATE_ADJUST_TYPE_INCREASE;

        FillpCalSendInterval(pcb);
        return;
    }

    /* the multiNumber is liner increasing, the increasing step is 0.02, if we want to slow down, change to 0.01 or
     * smaller */
    flowControlAlg1->multiNumber = (flowControlAlg1->multiNumber + FILLP_FLOW_CONTROL_MULTI_NUM_STEP);

    if (flowControlAlg1->multiNumber > FILLP_FLOW_CONTROL_MULTI_NUM_UPPER_LIMIT) {
        flowControlAlg1->multiNumber = FILLP_FLOW_CONTROL_MULTI_NUM_UPPER_LIMIT;
    }

    tempFlowControlSendRate = (FILLP_UINT32)((flowControlAlg1->multiNumber) * (pack->rate));

    /* change the sending rate: the real receive rate to replace the last send
       rate when ajust the send rate of next cycle */
    if (tempFlowControlSendRate > flowControl->sendRate) {
        flowControl->sendRate = tempFlowControlSendRate;
    }

    FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed);

    FillpCalSendInterval(pcb);
}

/* rate self adaption, only used by fillp_analyse_pack */
static void FillpRateAdaptNoPktloss(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT32 maxRateAllowed, FILLP_UINT32 periodSendRate)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg1 *alg1 = (struct FillpFlowControlAlg1 *)flowControl->fcAlg;
    double rateRatio;

    /* Fix slow start Issue [BEGIN] */
    if (pack->rate == 0) {
        return;
    }
    rateRatio = ((double)periodSendRate) / (double)pack->rate;

    /* Fix slow start Issue [END] */
    FILLP_LOGDTL("fillp_sock_id:%d FC1 recvRate:%u,"
        "loss:%u,multi:%f,maxAllowed:%u,ratio:%f",
        FILLP_GET_SOCKET(pcb)->index, pack->rate, pack->pktLoss, alg1->multiNumber, maxRateAllowed, rateRatio);

    /* new condition added, if the pack->rate is larger than 0.70*periodRecvRate,
       we would change the flowControl->sendRate to pack->rate immediately.
       This if condition is for quick rate convergence, at the same time,
       some control variable, like  flowControl->multiNumber,
       flowControl->lastAjustTypeCount,
       flowControl->lossTooMuchCount,flowControl->lastAjustType
       should be change accordingly.
    */
    FillpFcPktLossProbeThreshInc(alg1);
    if ((rateRatio < FILLP_FC_SYNC_RATE_CONST) && (pack->rate > flowControl->sendRate)) {
        if (pack->rate <= FILLP_DEFAULT_MIN_RATE) {
            return;
        }

        FILLP_FC_ADJUST_ON_HIGH_RECV_RATE(alg1, maxRateAllowed, pack->rate);
        FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed);
        FillpCalSendInterval(pcb);
        FILLP_LOGDTL("fillp_sock_id:%d FC1 in-middle:newExpected:%u", FILLP_GET_SOCKET(pcb)->index,
            flowControl->sendRate);
        return;
    }
    FillpInnerFcResetFlag(alg1);

    /* To see if we can increase the sending rate, condition is  (-0.08 ~ +0.08) *(rl->rate)
      (-0.10 ~ +0.10) is allow_error_rate
      be caution, this allow_error_rate can cause big difference of sending
      behavior, when we want to use redundancy method to reduce memony cost,
      this value better be less than 0.10
      if flowControl->sendRate is below than 1000 Kbps (1Mbps),
      we use large range to decide if sending-rate can be increased
      if flowControl->sendRate is large than 1000 Kbps (1Mbps),
      we give more precise range to decide if sending-rate can be increased
    */
    if ((rateRatio < FILLP_NO_LOSS_RANGE_LCL) || (rateRatio > FILLP_NO_LOSS_RANGE_UCL)) {
        return;
    }

    FillpInnerAdjustSendRate(pcb, pack, maxRateAllowed, alg1);

    FILLP_LOGDTL("fillp_sock_id:%d FC1 end,newExcepted:%u", FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate);
}

static void FillpPktLossInRangeRate(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT16 maxPktLossAllowed, FILLP_UINT32 maxRateAllowed, FILLP_UINT32 periodSendRate)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg1 *alg1 = (struct FillpFlowControlAlg1 *)flowControl->fcAlg;
    double rateRatio;

    if (pack->rate == 0) {
        return;
    }

    /* Fix slow start Issue [BEGIN] */
    rateRatio = ((double)periodSendRate / (double)pack->rate);

    /* Fix slow start Issue [END] */
    FILLP_LOGDTL("fillp_sock_id:%d FC2 recvRate:%u,loss:%u,multi:%f,maxAllowed:%u,upper:%f,ratio:%f",
        FILLP_GET_SOCKET(pcb)->index, pack->rate, pack->pktLoss, alg1->multiNumber, maxRateAllowed,
        FILLP_LESS_PKT_LOSS_UCL(maxPktLossAllowed), rateRatio);

    /* Adding new condition, same as in FC 1 branch, if the pack->rate is larger
       than 0.70*periodRecvRate, we would change the flowControl->sendRate
       to pack->rate immediately.this if condition for quickly rate convergence,
       at the same time, some control variable, like  flowControl->multiNumber,
       flowControl->lastAjustTypeCount,
       flowControl->lossTooMuchCount,flowControl->lastAjustType should be
       change accordingly.
    */
    FillpFcPktLossProbeThreshInc(alg1);

    if ((rateRatio < FILLP_FC_SYNC_RATE_CONST) && (pack->rate > flowControl->sendRate)) {
        if (pack->rate <= FILLP_DEFAULT_MIN_RATE) {
            return;
        }

        FILLP_FC_ADJUST_ON_HIGH_RECV_RATE(alg1, maxRateAllowed, pack->rate);
        FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed);
        FillpCalSendInterval(pcb);
        FILLP_LOGDTL("fillp_sock_id:%d FC2 middle-newExpected:%u",
            FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate);
        return;
    }

    FillpInnerFcResetFlag(alg1);

    if ((rateRatio < FILLP_LESS_PKT_LOSS_LCL) || (rateRatio > FILLP_LESS_PKT_LOSS_UCL(maxPktLossAllowed))) {
        return;
    }

    FillpInnerAdjustSendRate(pcb, pack, maxRateAllowed, alg1);

    FILLP_LOGDTL("fillp_sock_id:%d FC2 end-newExpected:%u", FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate);
}

static FILLP_INT FillpPktlossTooMuchChk(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT16 maxPktLossAllowed, FILLP_UINT32 maxRateAllowed)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg1 *alg1 = (struct FillpFlowControlAlg1 *)flowControl->fcAlg;

    FILLP_LOGDTL("fillp_sock_id:%d FC3 Part2:lossLow:%f,lossUp:%f,"
        "typeCount:%u,lossTooMuch:%u,multi:%f,maxRateAllowed:%u",
        FILLP_GET_SOCKET(pcb)->index, FILLP_HIGH_PKT_LOSS_RANGE_LCL(pack->pktLoss),
        FILLP_HIGH_PKT_LOSS_RANGE_UCL(pack->pktLoss), alg1->lastAjustTypeCount, alg1->lossTooMuchCount,
        alg1->multiNumber, maxRateAllowed);
    /*
    in FC3, if the pack->pktLoss >1.3* maxPktLossAllowed for 4 pack times,
    we immediately change the flowControl->sendRate =   0.90*pack->rate in
    order to deal with the unstable bandwidth change when the original
    physical bandwidth changes rapidly, the old FC3 branch can not decrease
    the rate accordingly, so we add a new if condition, only use the
    pack->pktLoss >1.3* maxPktLossAllowed as condition to decrease the
    sending rate. We wait for 4 times (which are almost large than one rtt time),
    and decrease the rate, please notice that, any other FC branch
    (the sending rate is trully changed) would make the
    flowControl->lossTooMuchCount to 0
    */
    if (pack->pktLoss > FILLP_FC_PKT_LOSS_THRESHOLD_FACTOR * maxPktLossAllowed) {
        ++alg1->lossTooMuchCount;

        alg1->fcDecreasStatusAvgRate += pack->rate;

        if (alg1->fc3DecreasStatusMaxRate <= pack->rate) {
            alg1->fc3DecreasStatusMaxRate = pack->rate;
        }

        if (alg1->lossTooMuchCount >= alg1->fcPktLossProbeThresholdNow) {
            flowControl->sendRate =
                (FILLP_UINT32)FILLP_FC_NINTY_PERCENT_VAL((double)alg1->fcDecreasStatusAvgRate / alg1->lossTooMuchCount);
            FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed);

            alg1->multiNumber = FILLP_FLOW_CONTROL_MULTI_NUM_LOWER_LIMIT;
            alg1->fcPktLossContinueInTheRangeCount = FILLP_NULL;

            alg1->fcPktLossProbeThresholdNow--;

            if (alg1->fcPktLossProbeThresholdNow <= FILLP_FC_PKT_LOSS_PROBE_THRESH_MIN) {
                alg1->fcPktLossProbeThresholdNow = FILLP_FC_PKT_LOSS_PROBE_THRESH_MIN;
            }

            FillpInnerFcResetFlag(alg1);

            FillpCalSendInterval(pcb);

            FILLP_LOGDTL("fillp_sock_id:%d FC3 newExpected:%u", FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate);
            return 1;
        }
    }

    return 0;
}

static void FillpPktLossOutRangeRate(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT16 maxPktLossAllowed, FILLP_UINT32 maxRateAllowed, FILLP_UINT32 periodSendRate)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FillpFlowControlAlg1 *alg1 = (struct FillpFlowControlAlg1 *)flowControl->fcAlg;

    double rateRatio;

    FILLP_LOGDTL("fillp_sock_id:%d FC3 Part1:recvRate:%u,loss:%u, maxLossAllowed:%u",
        FILLP_GET_SOCKET(pcb)->index, pack->rate, pack->pktLoss, maxPktLossAllowed);

    if (FillpPktlossTooMuchChk(pcb, pack, maxPktLossAllowed, maxRateAllowed) != 0) {
        return;
    }

    /* Fix slow start Issue [BEGIN]
     * because sometimes periodSendRate == 0, but pack->rate != 0
     */
    if (periodSendRate == 0) {
        return;
    }

    rateRatio = (double)pack->rate / (double)periodSendRate;

    /* Fix slow start Issue [END] */
    FILLP_LOGDTL("fillp_sock_id:%d FC3 rateRatio:%f, lossLow:%f", FILLP_GET_SOCKET(pcb)->index, rateRatio,
        1 - rateRatio);

    if (((1 - rateRatio) < FILLP_HIGH_PKT_LOSS_RANGE_LCL(pack->pktLoss)) ||
        ((1 - rateRatio) > FILLP_HIGH_PKT_LOSS_RANGE_UCL(pack->pktLoss))) {
        return;
    }

    if (alg1->lastAjustType != RATE_ADJUST_TYPE_DECREASE) {
        alg1->lastAjustType = RATE_ADJUST_TYPE_DECREASE;
        alg1->lastAjustTypeCount = FILLP_FC_AJUST_TYPE_FIRST_TIME;

        if (alg1->fc3DecreasStatusMaxRate <= pack->rate) {
            alg1->fc3DecreasStatusMaxRate = pack->rate;
        }

        return;
    } else {
        ++alg1->lastAjustTypeCount;
        if (alg1->fc3DecreasStatusMaxRate <= pack->rate) {
            alg1->fc3DecreasStatusMaxRate = pack->rate;
        }

        if (alg1->lastAjustTypeCount >= FILLP_FC_AJUST_TYPE_MAX_TIMES) {
            alg1->lastAjustTypeCount = FILLP_FC_AJUST_TYPE_MAX_TIMES;
        }
    }

    if (alg1->lastAjustTypeCount < FILLP_FC_AJUST_TYPE_MAX_TIMES) {
        return;
    }

    /* Reduce the rate to 90% of the pack rate */
    flowControl->sendRate = (FILLP_UINT32)FILLP_FC_NINTY_PERCENT_VAL(alg1->fc3DecreasStatusMaxRate);
    FILLP_FC_SET_SEND_RATE_IN_RANGE(flowControl, maxRateAllowed);

    alg1->multiNumber = FILLP_FLOW_CONTROL_MULTI_NUM_LOWER_LIMIT;
    alg1->fcPktLossContinueInTheRangeCount = FILLP_NULL;

    FillpInnerFcResetFlag(alg1);

    FillpCalSendInterval(pcb);

    FILLP_LOGDTL("fillp_sock_id:%d FC3 newExpected:%u", FILLP_GET_SOCKET(pcb)->index, flowControl->sendRate);
}

static void FillpRateStaticUpdate(struct FillpPcb *pcb, FILLP_UINT32 rate)
{
    /* Fix slow start Issue [BEGIN] */
    pcb->statistics.pack.periodAckByPackRate = rate;
    /* Fix slow start Issue [END] */
    pcb->statistics.debugPcb.packRecvedTimeInterval = pcb->pcbInst->curTime;
    pcb->statistics.debugPcb.packIntervalSendBytes = FILLP_NULL;
    pcb->statistics.debugPcb.packIntervalSendPkt = FILLP_NULL;
}

/* rate self adaption, only used by fillp_analyse_pack */
static void FillpRateSelfAdaption(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack,
    FILLP_UINT16 maxPktLossAllowed, FILLP_UINT32 maxRateAllowed)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;

    FILLP_LLONG detaUs;
    /* Fix slow start Issue [BEGIN] */
    FILLP_UINT32 periodSendRate; /* Kbps */
    /* Fix slow start Issue [END] */
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    detaUs = curTime - pcb->statistics.debugPcb.packRecvedTimeInterval;
    if (detaUs == FILLP_NULL) {
        FILLP_LOGDTL("fillp_sock_id:%d detaUs is null curTime:%lld,packRecvedTimeInterval:%lld",
            FILLP_GET_SOCKET(pcb)->index, curTime, pcb->statistics.debugPcb.packRecvedTimeInterval);

        pcb->statistics.debugPcb.packRecvedTimeInterval = pcb->pcbInst->curTime;
        pcb->statistics.debugPcb.packIntervalSendBytes = FILLP_NULL;
        pcb->statistics.debugPcb.packIntervalSendPkt = FILLP_NULL;
        return;
    }

    FillpRateStaticUpdate(pcb, pack->rate);
    periodSendRate =
        (FILLP_UINT32)(((FILLP_LLONG)pcb->statistics.debugPcb.packIntervalSendBytes * 8 * FILLP_BPS_TO_KBPS) / detaUs);
    pcb->statistics.pack.periodSendRate = periodSendRate;

    FILLP_LOGDTL("fillp_sock_id:%d Part1 gap:%lld us,pktSent:%u,BytesSent:%u,"
        "periodSentRate:%u,rateExpected:%u,maxRateAllowed:%u,cur_seq:%u",
        FILLP_GET_SOCKET(pcb)->index, detaUs, pcb->statistics.debugPcb.packIntervalSendPkt,
        pcb->statistics.debugPcb.packIntervalSendBytes, periodSendRate, flowControl->sendRate, maxRateAllowed,
        pcb->send.seqNum);

    /* non-negative number cannot be less than 0 */
    if ((periodSendRate == 0) && (pack->rate == 0)) {
        FILLP_LOGDTL("fillp_sock_id:%d won't go into FC,periodSendRate:%u,pack->rate:%u",
            FILLP_GET_SOCKET(pcb)->index, periodSendRate, pack->rate);
        return;
    }
    /*
    FC branch 1, for loss rate = 0, the increase rate is
    multiNumber * flowControl->sendRate, the init multiNumber is 1.5
    (can be changed to a larger number,to quick start), when the flow go though
    FC  branch 3, the multiNumber starts from 1.1
    */
    if (pack->pktLoss == 0) {
        if (flowControl->lastCycleNoEnoughData == FILLP_TRUE) {
            FILLP_LOGDTL("fillp_sock_id:%d,won't go into FC1,lastCycleNoEnoughData", FILLP_GET_SOCKET(pcb)->index);
            flowControl->lastCycleNoEnoughData = FILLP_FALSE;
            return;
        }

        FillpRateAdaptNoPktloss(pcb, pack, maxRateAllowed, periodSendRate);
    }

    /*
        FC branch 2,   for 0<pack->pktLoss <=  g_resource.flowControl.pktLossAllow, the sending_rate should  be
       increased. the increase rate is multiNumber*pack->rate
    */
    if ((pack->pktLoss <= maxPktLossAllowed) && (pack->pktLoss > FILLP_NULL)) {
        if (flowControl->lastCycleNoEnoughData == FILLP_TRUE) {
            flowControl->lastCycleNoEnoughData = FILLP_FALSE;
            FILLP_LOGDTL("fillp_sock_id:%d,won't go into FC2,lastCycleNoEnoughData", FILLP_GET_SOCKET(pcb)->index);
            return;
        }

        FillpPktLossInRangeRate(pcb, pack, maxPktLossAllowed, maxRateAllowed, periodSendRate);
    }

    /* branch 3,   for loss rate >=  g_resource.flowControl.pktLossAllow, the sending_rate should  be  decreased. */
    if (pack->pktLoss > maxPktLossAllowed) {
        flowControl->lastCycleNoEnoughData = FILLP_FALSE;

        FillpPktLossOutRangeRate(pcb, pack, maxPktLossAllowed, maxRateAllowed, periodSendRate);
    }
}

static void FillpAnalysePackStable(struct FillpPcb *pcb, FILLP_CONST struct FillpPktPack *pack)
{
    FILLP_UINT32 maxRateAllowed = FILLP_GET_SOCKET(pcb)->resConf.flowControl.maxRate;
    FILLP_UINT16 maxPktLossAllowed = g_resource.flowControl.pktLossAllow;

    if (pack->oppositeSetRate && (pack->flag & FILLP_PACK_FLAG_WITH_RATE_LIMIT) &&
        (pack->oppositeSetRate < maxRateAllowed)) {
        maxRateAllowed = pack->oppositeSetRate;
    }

    /* Implementing Fair Bandwidth sharing among sockets [BEGIN] */
    /* For server sending, it should not exceed the value configured by
    fairness */
    if (pcb->send.flowControl.sendRateLimit && (pcb->send.flowControl.sendRateLimit < maxRateAllowed)) {
        maxRateAllowed = pcb->send.flowControl.sendRateLimit;
    }

    /* If the maxRateAllowed drops below the minimum threshold, then still we
    can send up to the minimum rate */
    if (maxRateAllowed < FILLP_INITIAL_RATE) {
        maxRateAllowed = FILLP_INITIAL_RATE;
    }

    FillpRateSelfAdaption(pcb, pack, maxPktLossAllowed, maxRateAllowed);
    if (pack->oppositeSetRate && (pack->flag & FILLP_PACK_FLAG_WITH_RATE_LIMIT) &&
        (pcb->send.flowControl.sendRate > pack->oppositeSetRate)) {
        pcb->send.flowControl.sendRate = pack->oppositeSetRate;
        FillpCalSendInterval(pcb);
    }

    if (pcb->send.flowControl.sendRateLimit &&
        (pcb->send.flowControl.sendRate > pcb->send.flowControl.sendRateLimit)) {
        pcb->send.flowControl.sendRate = pcb->send.flowControl.sendRateLimit;
        FillpCalSendInterval(pcb);
    }

    FILLP_LOGDTL("fillp_sock_id:%d, newSentRate:%u,onePktMaxSendCount:%u", FILLP_GET_SOCKET(pcb)->index,
        pcb->send.flowControl.sendRate, pcb->statistics.debugPcb.onePktMaxSendCount);

    return;
    /* Implementing Fair Bandwidth sharing among sockets [END] */
}

FILLP_INT FillpAlg1FcInit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControlAlg1 *alg1;

    alg1 = SpungeAlloc(1, sizeof(struct FillpFlowControlAlg1), SPUNGE_ALLOC_TYPE_CALLOC);
    if (alg1 == FILLP_NULL_PTR) {
        return -1;
    }

    alg1->flowControl = &pcb->send.flowControl;
    alg1->multiNumber = FILLP_FLOW_CONTROL_MULTI_NUM_INITIAL_VAL;
    alg1->lossTooMuchCount = FILLP_NULL;
    alg1->fc3DecreasStatusMaxRate = FILLP_DEFAULT_MIN_RATE;
    alg1->fcDecreasStatusAvgRate = FILLP_NULL;
    alg1->lastAjustType = RATE_ADJUST_TYPE_NONE;
    alg1->lastAjustTypeCount = FILLP_NULL;
    alg1->fcPktLossProbeThresholdNow = FILLP_FC_PKT_LOSS_PROBE_THRESH_MAX;
    alg1->fcPktLossContinueInTheRangeCount = FILLP_NULL;

    pcb->send.flowControl.fcAlg = alg1;

    FillpCalSendInterval(pcb);
    return 0;
}

void FillpAlg1FcDeinit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;

    if (pcb->send.flowControl.fcAlg == FILLP_NULL_PTR) {
        return;
    }

    SpungeFree(pcb->send.flowControl.fcAlg, SPUNGE_ALLOC_TYPE_CALLOC);
    pcb->send.flowControl.fcAlg = FILLP_NULL_PTR;
}

void FillpAlg1CalPackInterval(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    if (pcb->rtt < FILLP_RTT_TIME_LEVEL1) {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_ONE_THIRD_OF_RTT);
        if (pcb->statistics.pack.packInterval < FILLP_MIN_PACK_INTERVAL) {
            pcb->statistics.pack.packInterval = FILLP_MIN_PACK_INTERVAL;
        }
        if (pcb->rtt < FILLP_RTT_TIME_LEVEL1_HALF) {
            pcb->send.packMoveToUnrecvThreshold = FILLP_ONE_THIRD_OF_RTT - 1;
        } else {
            pcb->send.packMoveToUnrecvThreshold = FILLP_ONE_THIRD_OF_RTT;
        }
    } else if (pcb->rtt < FILLP_RTT_TIME_LEVEL2) {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_ONE_FOURTH_OF_RTT);
        pcb->send.packMoveToUnrecvThreshold = FILLP_ONE_FOURTH_OF_RTT - 1;
    } else {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_ONE_FIFTH_OF_RTT);
        pcb->send.packMoveToUnrecvThreshold = FILLP_ONE_FIFTH_OF_RTT - 1;
    }
}

void FillpAlg1PackTimer(void *argPcb)
{
    (void)argPcb;
}

void FillpAlg1AnalysePack(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPktPack *pack = (struct FillpPktPack *)argPack;
    if ((pack->pktLoss >= FILLP_MAX_LOSS_PERCENTAGE) || (pack->rate == FILLP_NULL)) {
        FILLP_LLONG detaUs;
        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        detaUs = curTime - pcb->statistics.debugPcb.packRecvedTimeInterval;
        if (detaUs != FILLP_NULL) {
            pcb->statistics.pack.periodSendRate = (FILLP_UINT32)(
                ((FILLP_LLONG)pcb->statistics.debugPcb.packIntervalSendBytes * 8 * FILLP_BPS_TO_KBPS) / detaUs);
        } else {
            pcb->statistics.pack.periodSendRate = FILLP_NULL;
        }
        pcb->statistics.debugPcb.packIntervalSendBytes = FILLP_NULL;
        pcb->statistics.debugPcb.packIntervalSendPkt = FILLP_NULL;
        pcb->statistics.debugPcb.packRecvedTimeInterval = curTime;

        FILLP_LOGDTL("fillp_sock_id:%d Won't go into flowcontrol, pack->pktLoss:%u,pack->rate:%u",
            FILLP_GET_SOCKET(pcb)->index, pack->pktLoss, pack->rate);
        return;
    }

    FillpAnalysePackStable(pcb, pack);
}

#ifdef __cplusplus
}
#endif
