/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "fillp_flow_control.h"
#include "res.h"
#include "spunge_stack.h"
#include "fillp_algorithm.h"
#include "fillp_common.h"
#include "fillp_flow_control_alg3.h"
#include "fillp_output.h"
#include "fillp_dfx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FILLP_FC_DIFFER_TRANSMIT_UNACK_LOWER_PRECENTAGE 30
#define FILLP_FC_DIFFER_TRANSMIT_UNACK_UPPER_PRECENTAGE 60
#define FILLP_FC_DIFFER_TRANSMIT_PERCENT(_s, _p) ((_s) * (_p) / 100)

#define FILLP_FC_DIFFER_TRANSMIT_UPDATE_RATE(_pre, _cur) ((((_pre) * 7U) + (_cur)) >> 3U)

/*
 * unit of the rate is kbps, and the unit of the srtt is us,
 * so the threshold is (rate * 1024 / 8) * (srtt / 10^6).
 * ignore the difference of 1024 and 1000, then get BDP as (rate * srtt) >> 13
 */
#define FILLP_FC_DIFFER_TRANSMIT_CALC_THRES(_rate, _srtt) (((FILLP_ULLONG)(_rate) * (_srtt)) >> 13U)
#define FILLP_FC_DIFFER_TRANSMIT_THRES_SPAN_PERCENTAGE 10
#define FILLP_FC_DIFFER_TRANSMIT_ROUND_THRES(_thres, _span) ((((_thres) + ((_span) - 1)) / (_span)) * (_span))

static void FillpFcDifferTransmitInit(struct FillpPcb *pcb);
static void FillpFcDifferTransmitUpdateThreshold(struct FillpPcb *pcb, FILLP_UINT32 rate, FILLP_UINT32 srtt);

/* FEC Redundancy rate matrix */
static const FILLP_UINT8 g_fillpRedunRateMatrix[FILLP_FEC_MAX_BDP_RATE + 1][FILLP_FEC_MAX_LOSS_RATE + 1] = {
    { 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3 },
    { 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3 },
    { 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3 },
    { 0, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3 },
    { 0, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3 },
    { 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2 },
    { 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1 }
};
static float g_hisLossRate = 0;
#define RED_NUMBER_THRESHOLD 0.6
#define TIME_PAR 1000
#define SEND_COUNT_THRESHOLD 6
#define LOSS_RATE_MAX 100
#define LOSS_RATE_ELE  3
#define LOSS_RATE_DEN  4

void FillpCalRedunRate(struct FillpPcb *pcb, FILLP_UINT32 baseRate, FILLP_UINT16 lossRate, FILLP_LLONG rttUs)
{
    FILLP_UINT32 sendBufSize;
    FILLP_UINT32 loss;
    FILLP_ULLONG bdp;
    FILLP_UINT32 bdpRate;

    sendBufSize = pcb->send.curItemCount;

    bdp = ((FILLP_ULLONG)baseRate * (FILLP_ULLONG)rttUs) / ((FILLP_ULLONG)pcb->pktSize * FILLP_FC_IN_KBPS);
    if (bdp > 0) {
        bdpRate = (FILLP_UINT32)(sendBufSize / bdp);
    } else {
        bdpRate = FILLP_FEC_MAX_BDP_RATE;
    }

    if (bdpRate > FILLP_FEC_MAX_BDP_RATE) {
        bdpRate = FILLP_FEC_MAX_BDP_RATE;
    }

    if (lossRate < LOSS_RATE_MAX) {
        g_hisLossRate = (lossRate + g_hisLossRate * LOSS_RATE_ELE) / LOSS_RATE_DEN;
    }
    loss = (FILLP_UINT32)g_hisLossRate;
    if (loss > FILLP_FEC_MAX_LOSS_RATE) {
        loss = FILLP_FEC_MAX_LOSS_RATE;
    }

    pcb->send.fecRedunRate = g_fillpRedunRateMatrix[bdpRate][loss];
    FILLP_LOGDBG(" rtt:%llu maxRate:%u sendBufSize:%u bdpRate:%u lossRate:%u loss:%u level:%u",
        pcb->rtt, baseRate, sendBufSize, bdpRate, (FILLP_UINT32)g_hisLossRate, lossRate,
        pcb->send.fecRedunRate);
}

FILLP_UINT16 FillpAlg2GetRedunCount(void *argPcb, void *argItem)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPcbItem *item = (struct FillpPcbItem *)argItem;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FILLP_UINT16 number;
    FILLP_UINT16 fstRetra = 1;
    FILLP_UINT16 rate;

    if ((g_resource.flowControl.fecEnable == FILLP_FALSE) || (item->sendCount == 0) ||
        !UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_REDUNDANT)) {
        return 1;
    }

    switch (sock->resConf.common.fecRedundancyLevel) {
        case FILLP_FEC_REDUNDANCY_LEVEL_LOW: /* number = item->sendCount */
            rate = 1;
            break;
        case FILLP_FEC_REDUNDANCY_LEVEL_MID: /* (number = item->sendCount -1) * 2 + 1 */
            rate = FILLP_FEC_REDUNDANCY_LEVEL_MID;
            break;
        case FILLP_FEC_REDUNDANCY_LEVEL_HIGH: /* (number = item->sendCount -1) * 3 + 1 */
            rate = FILLP_FEC_REDUNDANCY_LEVEL_HIGH;
            break;
        case FILLP_FEC_REDUNDANCY_LEVEL_REAL: /* number = item->sendCount * 2 */
            rate = FILLP_FEC_REDUNDANCY_LEVEL_MID;
            fstRetra = FILLP_FEC_REDUNDANCY_LEVEL_MID;
            break;
        case FILLP_FEC_REDUNDANCY_LEVEL_AUTO:
            rate = (FILLP_UINT16)pcb->send.fecRedunRate;
            fstRetra = 1;
            break;
        default:
            rate = 1;
            break;
    }

    number = (FILLP_UINT16)((item->sendCount - 1u) * rate + fstRetra);
    if (number > g_resource.flowControl.maxRedundancyNumber) {
        number = (FILLP_UINT16)g_resource.flowControl.maxRedundancyNumber;
    }

    return number;
}

FILLP_UINT16 FillpAlg1GetRedunCount(void *argPcb, void *argItem)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpPcbItem *item = (struct FillpPcbItem *)argItem;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FILLP_LLONG delayTimeCal;

    if (!g_resource.flowControl.fecEnable) {
        return 1;
    }

    if (sock->resConf.common.fecRedundancyLevel != FILLP_FEC_REDUNDANCY_LEVEL_HIGH) {
        return 1;
    }

    if ((item->sendCount > 0) && (item->sendCount <= SEND_COUNT_THRESHOLD) &&
        (item->resendTrigger != (FILLP_UINT8)FILLP_ITEM_RESEND_TRIGGER_PACK)) {
        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        FILLP_LLONG interval = curTime - item->firstSendTimestamp;
        FILLP_UINT32 number;
        FILLP_UINT32 maxNackLostPktGap =
            pcb->statistics.nackHistory.historyMaxLostPktGap[NACK_HISTORY_BY_TIME_INDEX];
        FILLP_UINT32 minNackLostPktGap =
            pcb->statistics.nackHistory.historyMinLostPktGap[NACK_HISTORY_BY_TIME_INDEX];
        FILLP_UINT32 avgNackLostPktGap =
            pcb->statistics.nackHistory.historyAvgLostPktGap[NACK_HISTORY_BY_TIME_INDEX];
        FILLP_LLONG redundancyCheckTime = g_appResource.common.redundancyCheckTime * TIME_PAR;
        FILLP_LLONG nackDelayTimeout = pcb->statistics.nack.nackDelayTimeout;

        delayTimeCal = (FILLP_LLONG)pcb->rtt + nackDelayTimeout;
        if (delayTimeCal == 0) {
            return 1;
        }

        if (((double)((double)(redundancyCheckTime - interval) / (double)delayTimeCal)) > RED_NUMBER_THRESHOLD) {
            number = 1;
        } else {
            number = maxNackLostPktGap + 1;
        }

        if (number > g_resource.flowControl.maxRedundancyNumber) {
            number = g_resource.flowControl.maxRedundancyNumber;
        }

        FILLP_LOGDBG("fillp_sock_id:%d %u  Retransmit, difftime:%lld lost_gap min:%u max:%u avg:%u "
            "redundancy_num:%u recv_loss:%u sendCount:%d seqNum:%u",
            FILLP_GET_SOCKET(pcb)->index, item->sendCount, interval, minNackLostPktGap, maxNackLostPktGap,
            avgNackLostPktGap, number, pcb->statistics.nackHistory.pktLoss, item->sendCount + 1, item->seqNum);
        return (FILLP_UINT16)number;
    } else {
        FILLP_LOGDBG("fillp_sock_id:%d First transmit, recv_loss:%u sendCount:%u seqNum:%u, resendTrigger:%u",
            FILLP_GET_SOCKET(pcb)->index, pcb->statistics.nackHistory.pktLoss, item->sendCount + 1U, item->seqNum,
                     item->resendTrigger);
        return 1;
    }
}

void FillpUpdateRecvRateSample(struct FillpMaxRateSample *maxRateSample, FILLP_UINT32 rateValue,
    FILLP_UINT8 rateI)
{
    FILLP_UINT32 index;
    FILLP_UINT32 indexK;
    struct FillpRateSample val;
    struct FillpRateSample *rateSample = maxRateSample->rateSample;

    val.i = rateI;
    val.v = rateValue;

    // m->s[] stores few numbers of maximal rates, when do update, if the index is already in s->m[], just resort
    // or , we need to insert a new one
    for (index = 0; index < maxRateSample->maxCnt; index++) {
        if (rateSample[index].i == val.i) {
            break;
        }
    }
    // Now m->s[index] not include pack_index, means we need to update the m->s[]
    if (index >= maxRateSample->maxCnt) {
        for (indexK = 0; indexK < maxRateSample->maxCnt; indexK++) {
            if (val.v > rateSample[indexK].v) {
                struct FillpRateSample tmp = rateSample[indexK];
                rateSample[indexK] = val;
                val = tmp;
            }
        }
        return;
    }

    // Don't need to re-sort the whole list, because the list always be sorted already
    // such as if val.v > m->s[index].v, then just need to update the upper ones
    if (rateSample[index].v > val.v) { // The new value is lighter , then float up
        rateSample[index].v = val.v;

        for (indexK = index; indexK < maxRateSample->maxCnt - 1; indexK++) {
            FILLP_UINT32 indexN = indexK + 1;
            if (rateSample[indexK].v < rateSample[indexN].v) {
                struct FillpRateSample tmp = rateSample[indexK];
                rateSample[indexK] = rateSample[indexN];
                rateSample[indexN] = tmp;
                continue;
            }

            break;
        }
    } else { // The new value is bigger, then sink down
        rateSample[index].v = val.v;

        for (indexK = index; indexK > 0; indexK--) {
            FILLP_UINT32 indexN = indexK - 1;
            if (rateSample[indexK].v > rateSample[indexN].v) {
                struct FillpRateSample tmp = rateSample[indexK];
                rateSample[indexK] = rateSample[indexN];
                rateSample[indexN] = tmp;
                continue;
            }

            break;
        }
    }

    FILLP_LOGDBG("max expired pack_index %u the max is %u the 2ed max is %u the 3th max is %u,recv rate is %u", rateI,
        rateSample[0].v, rateSample[1].v, rateSample[2].v, rateValue);
}

FILLP_BOOL FillpAppLimitedStatus(struct FillpPcb *pcb, FILLP_UINT32 beginPktNum, FILLP_UINT32 endPktNum)
{
    struct FillpHashLlist *mapList = &pcb->send.pktSeqMap;
    struct Hlist *list = FILLP_NULL_PTR;
    struct HlistNode *pos = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    FILLP_UINT32 i, j;
    FILLP_UINT32 mapLevel;
    FILLP_BOOL appLimited = FILLP_FALSE;

    if (!FillpNumIsbigger(endPktNum, beginPktNum)) {
        return appLimited;
    }

    for (i = beginPktNum, j = 0; !FillpNumIsbigger(i, endPktNum) && j < mapList->count; i++, j++) {
        mapLevel = (FILLP_UINT32)(i & mapList->hashModSize);
        list = &mapList->hashMap[mapLevel];
        pos = HLIST_FIRST(list);
        while (pos != FILLP_NULL_PTR) {
            item = FillpPcbPktSeqMapNodeEntry(pos);
            if (FillpNumIsbigger(item->pktNum, endPktNum)) {
                break;
            }

            if ((!FillpNumIsbigger(beginPktNum, item->pktNum)) &&
                UTILS_FLAGS_CHECK(item->flags, FILLP_ITEM_FLAGS_APP_LIMITED)) {
                appLimited = FILLP_TRUE;
                break;
            }
            pos = pos->next;
        }

        if (appLimited == FILLP_TRUE) {
            break;
        }
    }

    return appLimited;
}

void FillpCalSendInterval(struct FillpPcb *pcb)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    if (sock->resConf.flowControl.constRateEnbale) {
        flowControl->sendRate = sock->resConf.flowControl.maxRate;
    }

    if (flowControl->sendRate == 0) {
        flowControl->sendInterval = FILLP_NULL;
        return;
    }

    /* The rate is calculated based on Kbps, hence multiplied by 8 and 1000 */
    flowControl->sendInterval = (FILLP_LLONG)(pcb->pktSize * FILLP_FC_IN_KBPS * FILLP_FC_IN_BIT);
    /* need round up to avoid sendInterval is smaller */
    flowControl->sendInterval = FILLP_DIV_ROUND_UP(flowControl->sendInterval, (FILLP_LLONG)flowControl->sendRate);
    if (flowControl->sendInterval < FILLP_NULL) {
        flowControl->sendInterval = FILLP_NULL;
    }

    pcb->sendTimerNode.interval = (FILLP_UINT32)(flowControl->sendInterval / FILLP_FC_IN_BIT);
    FILLP_LOGDBG("Send interval %lld, timer_interval:%u", flowControl->sendInterval, pcb->sendTimerNode.interval);
}

void FillpFcTailProtected(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    void *alg = flowControl->fcAlg;
    struct FillpTailLostProtected *tailProtect = FILLP_NULL_PTR;
    FILLP_LLONG deltaUs;
    FILLP_UINT32 infBytes = 0;
    FILLP_UINT32 infCap = 0;

    if (pcb->fcAlg == FILLP_SUPPORT_ALG_3) {
        infBytes = ((struct FillpFlowControlAlg3 *)alg)->infBytes;
        infCap = ((struct FillpFlowControlAlg3 *)alg)->infCap;
    }

    struct FillpPktHead *pktHdr = (struct FillpPktHead *)pack->head;
    FILLP_UINT32 ackSeqNum = pktHdr->seqNum;
    FILLP_UINT32 lostSeqNum = pack->lostSeq;

    FILLP_UINT32 unackNum = pcb->send.unackList.count;
    FILLP_UINT32 unsendSize =
        pcb->send.unrecvList.nodeNum + pcb->send.itemWaitTokenLists.nodeNum + pcb->send.redunList.nodeNum;
    FILLP_BOOL isDataWaitedEmpty = (unsendSize == 0);

#ifdef PDT_MIRACAST
    if (infBytes < infCap || pcb->fcAlg != FILLP_SUPPORT_ALG_3) {
#endif
        unsendSize += pcb->send.unSendList.size;
        isDataWaitedEmpty = (unsendSize == 0) && (SpungeConnCheckUnsendBoxEmpty(FILLP_GET_CONN(pcb)) == FILLP_TRUE);
#ifdef PDT_MIRACAST
    }
#endif

    deltaUs = pcb->pcbInst->curTime - pcb->send.lastSendTs;

    /* ackSeqNum equal to lostSeqNum, peer doesn't recv valid packet which can be give to app */
    tailProtect = &pcb->send.tailProtect;
    if ((ackSeqNum == lostSeqNum) && (ackSeqNum == tailProtect->lastPackSeq) && (unackNum != 0) &&
        (pack->rate == 0) && isDataWaitedEmpty && (pcb->statistics.debugPcb.curPackDeltaUs != 0) &&
        (deltaUs >= pcb->statistics.pack.packIntervalBackup)) {
        tailProtect->samePackCount++;
        if (tailProtect->samePackCount >= tailProtect->judgeThreshold) {
            FILLP_LOGDTL("fillp_sock_id:%d tail protection active,Threshold:%u,infBytes:%u,"
                         "infCap:%u,unSendList:%u,unackList:%u, ackSeqNum%u",
                         FILLP_GET_SOCKET(pcb)->index, tailProtect->judgeThreshold, infBytes, infCap,
                         pcb->send.unSendList.size, pcb->send.unackList.count, ackSeqNum);
            FillpMoveUnackToUnrecv(ackSeqNum, pcb->send.seqNum, pcb, FILLP_FALSE);
            tailProtect->judgeThreshold = tailProtect->maxJudgeThreshold;
            tailProtect->samePackCount = FILLP_NULL;
        }
    } else {
        pcb->send.tailProtect.judgeThreshold = tailProtect->minJudgeThreshold;
        pcb->send.tailProtect.samePackCount = FILLP_NULL;
        pcb->send.tailProtect.lastPackSeq = ackSeqNum;
    }
}

void FillpFcPackInput(struct FillpPcb *pcb, struct FillpPktPack *pack)
{
    if (pcb->send.differTransmit) {
        if (pcb->algFuncs.getSrtt != FILLP_NULL_PTR) {
            FillpFcDifferTransmitUpdateThreshold(pcb, pack->rate, pcb->algFuncs.getSrtt(pcb));
        }
        (void)FillpDifferentiatedTransmit(pcb);
    } else {
        if (pcb->algFuncs.analysisPack != FILLP_NULL_PTR) {
            pcb->algFuncs.analysisPack(pcb, (void *)pack);
        }

#ifndef FILLP_POWER_SAVE
        if (!(pack->flag & FILLP_PACK_FLAG_REQURE_RTT)) {
            FillpFcTailProtected(pcb, pack);
        }
#endif
    }
}

#ifdef FILLP_SUPPORT_WIFI_RATE
void FillpFcNackInput(struct FillpPcb *pcb, FILLP_CONST struct FillpPktNack *nack)
{
    if (pcb->algFuncs.analysisNack != FILLP_NULL_PTR) {
        pcb->algFuncs.analysisNack(pcb, (FILLP_CONST void *)nack);
    }
}
#endif

static int FillpGetAlgFun(struct FillpPcb *pcb)
{
    switch (pcb->fcAlg) {
        case FILLP_SUPPORT_ALG_BASE:
            pcb->algFuncs = g_fillpAlg0;
            break;
        case FILLP_SUPPORT_ALG_1:
            pcb->algFuncs = g_fillpAlg1;
            break;
        case FILLP_SUPPORT_ALG_2:
            pcb->algFuncs = g_fillpAlg2;
            break;
        case FILLP_SUPPORT_ALG_3:
            pcb->algFuncs = g_fillpAlg3;
            break;
        case FILLP_SUPPORT_ALG_MSG:
            pcb->algFuncs = g_fillpAlgMsg;
            break;
        default:
            FILLP_LOGERR("flow control not set");
            return -1;
    }
    return 0;
}

static void FillpFcRecvInit(struct FillpPcb *pcb)
{
    FILLP_INT i;

    pcb->recv.fcRecv.owd = 0;
    pcb->recv.fcRecv.maxOwd = (FILLP_LLONG)FILLP_MIN_LLONG_VALUE;
    pcb->recv.fcRecv.minOwd = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;
    pcb->recv.fcRecv.maxOwdCurPack = (FILLP_LLONG)FILLP_MIN_LLONG_VALUE;
    pcb->recv.fcRecv.minOwdCurPack = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;
    pcb->recv.fcRecv.minOwdPktSendTs = 0;
    pcb->recv.fcRecv.minOwdPktRecvTs = 0;
    pcb->recv.fcRecv.minOwdLastPack = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;
    pcb->recv.fcRecv.queueingDelay = 0;

    pcb->recv.fcRecv.owdSampleIndex = 0;
    for (i = 0; i < FILLP_HISTORY_OWD_MAX_SAMPLE_NUM; i++) {
        pcb->recv.fcRecv.owdSample[i].maxOwd = (FILLP_LLONG)FILLP_MIN_LLONG_VALUE;
        pcb->recv.fcRecv.owdSample[i].minOwd = (FILLP_LLONG)FILLP_MAX_LLONG_VALUE;
    }
}

FILLP_INT FillpFcInit(struct FillpPcb *pcb)
{
    FILLP_INT ret = ERR_OK;

    if (pcb->send.slowStart) {
        /* Sender interval, be used to control the sending rate kbits/s */
        pcb->send.flowControl.sendRate = FILLP_INITIAL_RATE;
        FILLP_LOGDBG("slowStart:%u init_rate:%u", pcb->send.slowStart, pcb->send.flowControl.sendRate);
    } else {
        /* The maxRate configured by the user is in Mbps, hence multiplied by
              100 to get the value in Kbps */
        pcb->send.flowControl.sendRate = g_resource.flowControl.maxRate;
        FILLP_LOGDBG("slowStart not enabled, init_rate:%u", pcb->send.flowControl.sendRate);
    }

    pcb->send.flowControl.sendTime = 0;
    pcb->send.flowControl.sendRateLimit = 0;
    pcb->send.flowControl.remainBytes = 0;
    pcb->send.flowControl.lastCycleNoEnoughData = FILLP_FALSE;
    pcb->send.flowControl.sendOneNoData = FILLP_TRUE;

    if (pcb->send.differTransmit) {
        FillpFcDifferTransmitInit(pcb);
    }

    pcb->send.tailProtect.lastPackSeq = 0;
    pcb->send.tailProtect.samePackCount = 0;

    pcb->statistics.keepAlive.lastRecvTime = pcb->pcbInst->curTime;
    pcb->statistics.keepAlive.lastDataRecvTime = pcb->pcbInst->curTime;

    pcb->send.flowControl.fcAlg = FILLP_NULL_PTR;
    FILLP_LOGERR("fillp_sock_id:%d, fc alg:%xh, characters:%xh, peer_alg:%xh, peerCharacters:%xh",
        FILLP_GET_SOCKET(pcb)->index, pcb->fcAlg, pcb->characters, FILLP_GET_CONN(pcb)->peerFcAlgs,
        FILLP_GET_CONN(pcb)->peerCharacters);
    if (FillpGetAlgFun(pcb) != 0) {
        return -1;
    }

    FillpAdjustFcParamsByRtt(pcb);

    if (pcb->algFuncs.fcInit != FILLP_NULL_PTR) {
        ret = pcb->algFuncs.fcInit(pcb);
    }
    FillpFcRecvInit(pcb);

    return ret;
}

void FillpFcDeinit(struct FillpPcb *pcb)
{
    if (pcb->algFuncs.fcDeinit != FILLP_NULL_PTR) {
        pcb->algFuncs.fcDeinit(pcb);
    }
    pcb->send.flowControl.fcAlg = FILLP_NULL_PTR;
}

/* recv a data packet  */
void FillpFcDataInput(struct FillpPcb *pcb, FILLP_CONST struct FillpPktHead *pkt)
{
    pcb->statistics.traffic.totalRecved++;

    if (pcb->statistics.traffic.totalRecved == 1) {
        FILLP_LOGDBG("fillp_sock_id:%d "
                     "First data receiving time =%lld, recv seq num = %u, recv pkt num = %u",
            FILLP_GET_SOCKET(pcb)->index, pcb->pcbInst->curTime, pcb->recv.seqNum, pcb->recv.pktNum);
    }

    pcb->statistics.traffic.totalRecvedBytes += ((FILLP_UINT32)pkt->dataLen);
    pcb->statistics.pack.periodRecvedOnes++;
    pcb->statistics.pack.periodRecvBits += FILLP_FC_VAL_IN_BITS((FILLP_ULLONG)pkt->dataLen);
}

/* discard a data packet */
void FillpFcRecvDropOne(struct FillpPcb *pcb)
{
    pcb->statistics.pack.periodDroped++;
    pcb->statistics.traffic.totalDroped++;
}

/* recv an packet outof order */
void FillpFcRecvOutOfOrder(struct FillpPcb *pcb)
{
    pcb->statistics.traffic.totalOutOfOrder++;
}

/* calculate the lost packets on recv side */
void FillpFcRecvLost(struct FillpPcb *pcb, FILLP_UINT32 ones)
{
    pcb->statistics.traffic.totalRecvLost += ones;
}

static void FillpCheckIsRecvingData(struct FillpPcb *pcb)
{
    FILLP_UINT32 recvboxPktNum = FillpGetRecvpcbRecvlistPktNum(&(pcb->recv));
    if (recvboxPktNum == 0) {
        pcb->recv.isRecvingData = 0;
    } else {
        pcb->recv.isRecvingData = 1;
    }
}

void FillpUpdateHistoryNackByRecvStatus(struct FillpPcb *pcb)
{
    if (pcb == FILLP_NULL_PTR) {
        return;
    }

    FillpCheckIsRecvingData(pcb);

    if (pcb->recv.isRecvingData == 0) {
        FillpDisableHistoryNackTimer(pcb);
        pcb->statistics.nack.currentHistoryNackNum = 0;
        pcb->statistics.nack.nackHistorySendQueueNum = 0;

        pcb->send.retryIndex = 0;
    }
}

void FillpFcCycle(void *arg)
{
    struct FillpPcb *pcb = (struct FillpPcb *)arg;
    /* The unit of the time returned here is micro seconds */
    FILLP_LLONG detaTime;
    struct FtNetconn *netconn = FILLP_GET_CONN(pcb);
    struct FtSocket *sock;

    sock = (struct FtSocket *)netconn->sock;

    if (sock->isListenSock) {
        FILLP_LOGERR("Listen socket should not hit here!!!");
        return;
    }

    detaTime = pcb->pcbInst->curTime - pcb->statistics.keepAlive.lastRecvTime;

    if (detaTime >= (FILLP_LLONG)FILLP_UTILS_MS2US((FILLP_LLONG)sock->resConf.common.keepAliveTime)) {
        FILLP_LOGERR("Keep alive timeout, fillp_sock_id:%d,detaTime:%lld,keepAliveTime:%u(ms)",
            sock->index, detaTime, sock->resConf.common.keepAliveTime);

        FillpDfxSockLinkAndQosNotify(sock, FILLP_DFX_LINK_KEEPALIVE_TIMEOUT);
        SpungeShutdownSock(sock, SPUNGE_SHUT_RDWR);
        sock->errEvent |= SPUNGE_EPOLLERR;
        SpungeEpollEventCallback(sock, (FILLP_INT)SPUNGE_EPOLLIN | (FILLP_INT)SPUNGE_EPOLLERR, 1);
        SpungeConnClosed(FILLP_GET_CONN(pcb));
        return;
    }

    pcb->keepAliveTimerNode.interval =
        (FILLP_UINT32)(FILLP_UTILS_MS2US((FILLP_LLONG)sock->resConf.common.keepAliveTime) - detaTime);
    FILLP_LOGDTL("update the keep alive interval to %u, fillp_sock_id:%d, detaTime:%lld, keepAliveTime:%u(ms)",
        pcb->keepAliveTimerNode.interval, sock->index, detaTime, sock->resConf.common.keepAliveTime);
    FillpEnableKeepAliveTimer(pcb);
}

static void FillpFcDifferTransmitInit(struct FillpPcb *pcb)
{
    pcb->send.flowControl.thresSpan = FILLP_FC_DIFFER_TRANSMIT_PERCENT(pcb->mpSendSize,
        FILLP_FC_DIFFER_TRANSMIT_THRES_SPAN_PERCENTAGE);
    if (FillpSemiReliEnabled(&pcb->send.semiReli)) {
        pcb->send.flowControl.upperThresh = FILLP_FC_DIFFER_TRANSMIT_PERCENT(pcb->mpSendSize,
            FILLP_FC_DIFFER_TRANSMIT_UNACK_UPPER_PRECENTAGE);
    } else {
        pcb->send.flowControl.upperThresh = pcb->mpSendSize;
    }
    pcb->send.flowControl.lowerThresh = FILLP_FC_DIFFER_TRANSMIT_PERCENT(pcb->mpSendSize,
        FILLP_FC_DIFFER_TRANSMIT_UNACK_LOWER_PRECENTAGE);
    pcb->send.flowControl.unackNumThreshold = pcb->send.flowControl.upperThresh;
    pcb->send.flowControl.srate = 0;
    FILLP_LOGDTL("init differ transmit threshold to %u, limit to [%u ~ %u]",
        pcb->send.flowControl.unackNumThreshold, pcb->send.flowControl.lowerThresh,
        pcb->send.flowControl.upperThresh);
}

static void FillpFcDifferTransmitUpdateThreshold(struct FillpPcb *pcb, FILLP_UINT32 rate, FILLP_UINT32 srtt)
{
    struct FillpFlowControl *fc = &pcb->send.flowControl;
    FILLP_UINT32 preThres = fc->unackNumThreshold;
    FILLP_UINT32 calcThres;

    if (rate != 0) { /* ignore the rate 0 which means no data received in the past 10ms */
        if (fc->srate == 0) {
            fc->srate = rate;
        } else {
            fc->srate = FILLP_FC_DIFFER_TRANSMIT_UPDATE_RATE(fc->srate, rate);
        }
        calcThres = (FILLP_UINT32)FILLP_FC_DIFFER_TRANSMIT_CALC_THRES(fc->srate, srtt) / pcb->pktSize;
        calcThres = FILLP_FC_DIFFER_TRANSMIT_ROUND_THRES(calcThres, fc->thresSpan);
        fc->unackNumThreshold = UTILS_MIN(fc->upperThresh, UTILS_MAX(fc->lowerThresh, calcThres));
        if (fc->unackNumThreshold != preThres) {
            FILLP_LOGDTL("update the threshold from %u to %u, calc: %u, cur rate: %ukbps, srate: %ukbps, srtt: %uus, "
                "unsend: %u, unack: %u, unrecv: %u",
                preThres, fc->unackNumThreshold, calcThres, rate, fc->srate, srtt,
                pcb->send.unSendList.size, pcb->send.unackList.count, pcb->send.unrecvList.nodeNum);
        }
    }
}

FILLP_BOOL FillpFcDifferTransmitCanSend(struct FillpPcb *pcb, FILLP_CONST struct FillpPcbItem *item)
{
    FILLP_BOOL canSent = FILLP_FALSE;

    if (item->frame != FILLP_NULL_PTR && FILLP_FRAME_IS_VIDEO(item->frame->info.frameType)) {
        /* skip the item of key frame or in same frame */
        if (FILLP_FRAME_VIDEO_IS_KEY(item->frame->info.frameType) ||
            FillpFrameIsSameFrameToSend(&pcb->frameHandle, (FILLP_UINT32)item->frame->info.seqNum)) {
            return FILLP_TRUE;
        }
    }

    if ((pcb->send.unackList.count < pcb->send.flowControl.unackNumThreshold) &&
        FillpFrameCanSend(pcb, item)) {
        canSent = FILLP_TRUE;
        FillpFrameUpdateSendingFrame(pcb, item);
    }

    return canSent;
}

#ifdef __cplusplus
}
#endif
