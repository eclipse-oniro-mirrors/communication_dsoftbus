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

#include "fillp_common.h"
#include "fillp_output.h"
#include "opt.h"
#include "fillp_dfx.h"
#include "spunge_stack.h"
#include "sysio_mtp.h"

#define FILLP_FRAME_INTVL_MIN_INDEX(len) ((FILLP_UINT16)((((FILLP_UINT32)(len)) * 5) / 100))
#define FILLP_FRAME_INTVL_MAX_INDEX(len) ((FILLP_UINT16)((((FILLP_UINT32)(len)) * 95) / 100))
#define FILLP_UNLIMIT_SEND_INTERVAL 100 /* try to send every 100us */

#ifdef __cplusplus
extern "C" {
#endif

static void FillpEnablePackTimerInCb(struct FillpPcb *pcb, FILLP_BOOL enNormalPackTimer)
{
#ifdef FILLP_POWER_SAVE
    if (enNormalPackTimer == FILLP_FALSE) {
        struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
        pcb->adhocPackReplied = FILLP_FALSE;
        switch (pcb->packState) {
            case FILLP_PACK_STATE_NORMAL:
                if (sock->resConf.common.enlargePackIntervalFlag == FILLP_TRUE) {
                    pcb->statistics.pack.packInterval = FILLP_NODATARECV_PACK_INTERVAL;
                    pcb->packTimerNode.interval = pcb->statistics.pack.packInterval;
                    pcb->packState = FILLP_PACK_STATE_ENLARGE;
                } else {
                    pcb->packTimerNode.interval = FillpGetKeepAliveSendInterval(sock->resConf.common.keepAliveTime);
                    pcb->packState = FILLP_PACK_STATE_KEEP_ALIVE;
                }
                break;
            case FILLP_PACK_STATE_ENLARGE:
                // If a packet is received during the enlarge state, the state will switch to NORMAL
                pcb->packTimerNode.interval = FillpGetKeepAliveSendInterval(sock->resConf.common.keepAliveTime);
                pcb->packState = FILLP_PACK_STATE_KEEP_ALIVE;
                break;
            case FILLP_PACK_STATE_KEEP_ALIVE:
                pcb->packTimerNode.interval = FillpGetKeepAliveSendInterval(sock->resConf.common.keepAliveTime);
                break;
            default:
                break;
        }
    }
#else
    (void)enNormalPackTimer;
#endif
    FillpEnablePackTimer(pcb);
}

static void LogFcFcAppStastics(const struct FillpPcb *pcb, const struct FillAppFcStastics *appFcStastics)
{
    FILLP_LOGDBG("fillp_sock_id:%d periodRtt:<%u>, periodRecvRate: <%u, %llu>, periodRecvPktLoss: <%u, %u>",
        FILLP_GET_SOCKET(pcb)->index, appFcStastics->periodRtt, appFcStastics->periodRecvRate,
        appFcStastics->periodRecvRateBps, appFcStastics->periodRecvPktLoss,
        appFcStastics->periodRecvPktLossHighPrecision);
}

static void FillpCalFcAppRecvStastics(struct FillpPcb *pcb)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    struct FillpPackStastics *packStastics = &pcb->statistics.pack;
    struct FillAppFcStastics *appFcStastics = &pcb->statistics.appFcStastics;

    appFcStastics->periodTimePassed += packStastics->packTimePassed;
    appFcStastics->periodRecvBits += (FILLP_LLONG)packStastics->periodRecvBits;
    appFcStastics->periodRecvPkts += packStastics->periodRecvedOnes;

    if (appFcStastics->periodTimePassed < (FILLP_LLONG)(sock->resConf.common.fcStasticsInterval)) {
        return;
    }

    FILLP_UINT32 pktData = pcb->recv.pktNum - appFcStastics->pktNum;
    if (pktData == 0) {
        appFcStastics->periodRecvPktLossHighPrecision = 0;
    } else if (pktData >= appFcStastics->periodRecvPkts) {
        appFcStastics->periodRecvPktLossHighPrecision = (pktData - appFcStastics->periodRecvPkts) *
            FILLP_RECV_PKT_LOSS_H_PERCISION * FILLP_RECV_PKT_LOSS_MAX / pktData;
    } else {
        appFcStastics->periodRecvPktLossHighPrecision = 0;
        FILLP_LOGINF("fillp_sock_id:%d, recv_pkt_num:%u, pre_pkt_num:%u, periodRecvPkts:%u",
            FILLP_GET_SOCKET(pcb)->index, pcb->recv.pktNum, appFcStastics->pktNum,
            appFcStastics->periodRecvPkts);
    }
    appFcStastics->periodRecvPktLoss =
        appFcStastics->periodRecvPktLossHighPrecision / (FILLP_UINT32)FILLP_RECV_PKT_LOSS_H_PERCISION;

    /* bits num / (us / 1,000,000) equal to (bits num * 1,000,000) / us */
    appFcStastics->periodRecvRateBps =
        (FILLP_ULLONG)(((FILLP_ULLONG)appFcStastics->periodRecvBits * FILLP_UTILS_MS2US(FILLP_ONE_SECOND)) /
        (FILLP_ULLONG)appFcStastics->periodTimePassed);
    appFcStastics->periodRecvRate = (FILLP_UINT32)FILLP_UTILS_BPS2KBPS(appFcStastics->periodRecvRateBps);

    appFcStastics->periodTimePassed = 0;
    appFcStastics->periodRecvBits = 0;
    appFcStastics->periodRecvPkts = 0;
    appFcStastics->pktNum = pcb->recv.pktNum;
    LogFcFcAppStastics(pcb, appFcStastics);
}

static void FillpCalRecvRate(struct FillpPcb *pcb)
{
    struct FillpPackStastics *packStastics = &pcb->statistics.pack;
    FILLP_UINT32 recvRate;

    /* Cal Pkt loss and rate */
    FILLP_UINT32 pktData = pcb->recv.pktNum - packStastics->packPktNum;
    if (pktData == 0) {
        packStastics->periodRecvPktLoss = 0;
    } else {
        if (pktData <= packStastics->periodRecvedOnes) {
            packStastics->periodRecvPktLoss = 0;
        } else {
            packStastics->periodRecvPktLoss = (FILLP_UINT16)(
                (FILLP_ULLONG)(pktData - packStastics->periodRecvedOnes) * FILLP_RECV_PKT_LOSS_MAX / pktData);
        }
    }
    /*  kbps  */
    recvRate = (FILLP_UINT32)((packStastics->periodRecvBits * FILLP_ONE_SECOND) /
        (FILLP_ULLONG)packStastics->packTimePassed);
#if FILLP_DEFAULT_RCV_RATE_SMOOTH
    packStastics->periodRecvRate = (packStastics->lastPackRecvRate + recvRate) >> 1;
    packStastics->lastPackRecvRate = recvRate;
#else
    packStastics->periodRecvRate = recvRate;
#endif

    if (packStastics->maxRecvRate < packStastics->periodRecvRate) {
        packStastics->maxRecvRate = packStastics->periodRecvRate;
    }
    FILLP_LOGDBG("fillp_sock_id:%d nackSend: %u nackFailed: %u nackRcv: %u "
                 "packSend: %u packFailed: %u packRcv: %u nackPktNum: %u "
                 "totalSendBytes: %u packIntervalSendPkt: %u "
                 "total_recvd_count: %u recv rate: %u pack input interval: %lld",
                 FILLP_GET_SOCKET(pcb)->index, pcb->statistics.debugPcb.nackSend,
                 pcb->statistics.debugPcb.nackFailed, pcb->statistics.debugPcb.nackRcv,
                 pcb->statistics.debugPcb.packSend, pcb->statistics.debugPcb.packFailed,
                 pcb->statistics.debugPcb.packRcv, pcb->statistics.debugPcb.nackPktNum,
                 pcb->statistics.traffic.totalSendBytes, pcb->statistics.debugPcb.packIntervalSendPkt,
                 pcb->statistics.traffic.totalRecved, pcb->statistics.pack.periodRecvRate,
                 pcb->statistics.debugPcb.packRecvedTimeInterval);

    FILLP_LOGDBG("fillp_sock_id:%d periodRecvRate: %u, maxRecvRate: %u", FILLP_GET_SOCKET(pcb)->index,
        packStastics->periodRecvRate, packStastics->maxRecvRate);

    pcb->recv.prePackPktNum = packStastics->packPktNum;
    packStastics->packPktNum = pcb->recv.pktNum;
    packStastics->periodRecvBits = 0;
    packStastics->periodRecvedOnes = 0;
}

void FillpPackTimerCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    struct FillpPackStastics *pack = &pcb->statistics.pack;
    FILLP_BOOL enableNormalTimer;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

#ifdef FILLP_POWER_SAVE
    if (pcb->packState == FILLP_PACK_STATE_KEEP_ALIVE) {
        // Only ADHOC PACK with RTT required will be send in KEEP_ALIVE STATE
        if (pcb->adhocPackReplied != FILLP_TRUE) {
            FillpSendAdhocpackToDetectRtt(pcb);
            pack->packRttDetectTime = curTime;
        }
        pack->packTimePassed = curTime - pack->packSendTime;
        pack->packSendTime = curTime;
        FillpCalRecvRate(pcb);
        (void)FillpSendPackWithPcbBuffer(pcb);
        // When ADHOC has been replied during this keep alive period, it's unnecessary to send another PACK
        FillpEnablePackTimerInCb(pcb, FILLP_FALSE);
        return;
    }
#endif

    pack->packTimePassed = curTime - pack->packSendTime;
    pack->packSendTime = curTime;

    FILLP_LOGDBG("pack fire time =%lld", pcb->pcbInst->curTime);
    FillpCalFcAppRecvStastics(pcb);
    FillpCalRecvRate(pcb);
    FillpUploadRecvBox(pcb);

    if (pcb->algFuncs.packTimer != FILLP_NULL_PTR) {
        pcb->algFuncs.packTimer(pcb);
    }

    enableNormalTimer = FillpSendPackWithPcbBuffer(pcb);
    if (enableNormalTimer &&
        (curTime - pack->packRttDetectTime) > (FILLP_LLONG)(sock->resConf.common.fcStasticsInterval)) {
        FillpSendAdhocpackToDetectRtt(pcb);
        pack->packRttDetectTime = curTime;
    }

    FillpUpdateHistoryNackByRecvStatus(pcb);

    pack->packSendTime = pcb->pcbInst->curTime;
    FillpEnablePackTimerInCb(pcb, enableNormalTimer);
}

void FillpSendTimerCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;
    FILLP_LLONG detaTime = (FILLP_LLONG)(pcb->pcbInst->curTime - flowControl->sendTime);
    FILLP_LLONG realDetaTime = (FILLP_LLONG)((FILLP_ULLONG)detaTime << FILLP_TIME_PRECISION);

    if (pcb->send.differTransmit) {
        (void)FillpDifferentiatedTransmit(pcb);
        FillpEnableSendTimer(pcb);
        return;
    }

    FILLP_LOGDBG("cur %lld, deta_time:%lld, send_interval:%lld",
        pcb->pcbInst->curTime, realDetaTime, flowControl->sendInterval);
    if (realDetaTime >= flowControl->sendInterval) {
        SpungeDoSendCycle((struct SpungePcb *)pcb->spcb, pcb->pcbInst, realDetaTime);
    } else {
        FillpEnableSendTimer(pcb);
    }
}

void FillpFrameTimerCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_UINT32 pktCnt = FillpPcbGetTotalPktCnt(pcb);

    FILLP_LOGDTL("%u item in the cache, max cache: %u", pktCnt, pcb->send.curItemCount);
    if (pktCnt == pcb->send.curItemCount) {
        FillpSemiReliDropTimeout(&pcb->send.semiReli, &pcb->frameHandle);
    }
}

void FillpHistoryNackTimer(void *arg)
{
    struct FillpPcb *pcb = (struct FillpPcb *)arg;
    struct FillpNackStastics *nack = &pcb->statistics.nack;
    FillpSendHistoryNack(pcb);
    nack->nackSendTime = pcb->pcbInst->curTime;
    FillpEnableHistoryNackTimer(pcb);
}

static void FillpEnableDifferTransmitTimer(struct FillpPcb *pcb)
{
    FILLP_UINT32 pktCnt = pcb->send.unSendList.size + pcb->send.unrecvList.nodeNum +
        pcb->send.redunList.nodeNum + pcb->send.itemWaitTokenLists.nodeNum;

    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->sendTimerNode)) {
        return;
    }

    if (pktCnt == 0) { /* no packet is sending, no need to start the send timer */
        pcb->pcbInst->minSendInterval = FILLP_MAX_SEND_INTERVAL;
        FILLP_LOGDBG("no pkt need to send, not start the send timer");
        return;
    }

    pcb->pcbInst->minSendInterval = FILLP_UNLIMIT_SEND_INTERVAL << FILLP_TIME_PRECISION;

    /* try to send every 100us when semi reliable is enabled */
    FILLP_LOGDBG("enable time=%lld, next expire timer=%lld, pkt cnt=%u, unsent=%u, unack=%u",
        pcb->pcbInst->curTime, pcb->pcbInst->curTime + FILLP_UNLIMIT_SEND_INTERVAL,
        pktCnt, pcb->send.unSendList.size, pcb->send.unackList.count);
    FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
        pcb->pcbInst->curTime + FILLP_UNLIMIT_SEND_INTERVAL, &pcb->sendTimerNode);
}

static void FillpEnableFcSendTimer(struct FillpPcb *pcb)
{
    if (pcb->send.flowControl.sendInterval < pcb->pcbInst->minSendInterval) {
        pcb->pcbInst->minSendInterval = pcb->send.flowControl.sendInterval;
    }
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->sendTimerNode)) {
        return;
    }
    FILLP_LOGDBG("enable, pcb->send.flowControl.sendTime:%lld, interval:%u", pcb->send.flowControl.sendTime,
        pcb->sendTimerNode.interval);
    if (pcb->send.flowControl.sendTime == 0) {
        pcb->send.flowControl.remainBytes = 0;
        pcb->send.flowControl.sendTime = pcb->pcbInst->curTime;
    }
    FILLP_LOGDBG("enable time =%lld\t next expire timer=%lld", pcb->pcbInst->curTime,
        pcb->send.flowControl.sendTime + pcb->sendTimerNode.interval);
    FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
        pcb->send.flowControl.sendTime + pcb->sendTimerNode.interval, &pcb->sendTimerNode);
}

void FillpEnableSendTimer(struct FillpPcb *pcb)
{
    if (pcb->send.differTransmit) {
        FillpEnableDifferTransmitTimer(pcb);
    } else {
        FillpEnableFcSendTimer(pcb);
    }
}

void FillpDisableSendTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->sendTimerNode)) {
        FillpTimingWheelDelTimer(pcb->sendTimerNode.wheel, &pcb->sendTimerNode);
    }
}

void FillpEnableFrameTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->frameTimerNode)) {
        FILLP_LOGDBG("enable time =%lld\t next expire timer=%lld",
            pcb->pcbInst->curTime, pcb->pcbInst->curTime + FILLP_UTILS_MS2US(pcb->send.semiReli.iFrameInterval));
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            FILLP_UTILS_MS2US((FILLP_LLONG)pcb->send.semiReli.iFrameInterval) + pcb->pcbInst->curTime,
            &pcb->frameTimerNode);
    }
}

void FillpDisableFrameTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->frameTimerNode)) {
        FillpTimingWheelDelTimer(pcb->frameTimerNode.wheel, &pcb->frameTimerNode);
    }
}

void FillpEnablePackTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->packTimerNode)) {
        FILLP_LOGDBG("enable time =%lld\t next expire timer=%u", pcb->pcbInst->curTime,
            pcb->packTimerNode.interval);
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->packTimerNode.interval + pcb->pcbInst->curTime, &pcb->packTimerNode);
    }
}

void FillpDisablePackTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->packTimerNode)) {
        FillpTimingWheelDelTimer(pcb->packTimerNode.wheel, &pcb->packTimerNode);
    }
}

void FillpEnableFcTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->FcTimerNode)) {
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->FcTimerNode.interval + pcb->pcbInst->curTime, &pcb->FcTimerNode);
    }
}
void FillpDisableFcTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->FcTimerNode)) {
        FillpTimingWheelDelTimer(pcb->FcTimerNode.wheel, &pcb->FcTimerNode);
    }
}

void FillpEnableKeepAliveTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->keepAliveTimerNode)) {
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->keepAliveTimerNode.interval + pcb->pcbInst->curTime, &pcb->keepAliveTimerNode);
    }
}

void FillpDisableKeepAliveTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->keepAliveTimerNode)) {
        FillpTimingWheelDelTimer(pcb->keepAliveTimerNode.wheel, &pcb->keepAliveTimerNode);
    }
}

void FillpEnableDelayNackTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->delayNackTimerNode)) {
        FILLP_LOGDBG("Delay NACK Timer Enable: curTime:%lld, interval:%u", pcb->pcbInst->curTime,
            pcb->delayNackTimerNode.interval);
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + pcb->delayNackTimerNode.interval, &pcb->delayNackTimerNode);
    }
}

void FillpDisableDelayNackTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->delayNackTimerNode)) {
        FillpTimingWheelDelTimer(pcb->delayNackTimerNode.wheel, &pcb->delayNackTimerNode);
    }
}

void FillpEnableDataBurstTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->dataBurstTimerNode)) {
        FILLP_LOGDBG("Data Burst Timer Enable: curTime:%lld, interval:%u", pcb->pcbInst->curTime,
            pcb->dataBurstTimerNode.interval);
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + pcb->dataBurstTimerNode.interval, &pcb->dataBurstTimerNode);
    }
}
void FillpDisableDataBurstTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->dataBurstTimerNode)) {
        FillpTimingWheelDelTimer(pcb->dataBurstTimerNode.wheel, &pcb->dataBurstTimerNode);
    }
}

void FillpEnableHistoryNackTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->historyNackTimerNode)) {
        FILLP_LOGDBG("History NACK Timer Enable: curTime:%lld, interval:%u", pcb->pcbInst->curTime,
            pcb->historyNackTimerNode.interval);
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + pcb->historyNackTimerNode.interval, &pcb->historyNackTimerNode);
    }
}
void FillpDisableHistoryNackTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->historyNackTimerNode)) {
        FillpTimingWheelDelTimer(pcb->historyNackTimerNode.wheel, &pcb->historyNackTimerNode);
    }
}

void FillpEnableConnRetryCheckTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->connRetryTimeoutTimerNode)) {
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + pcb->connRetryTimeoutTimerNode.interval, &pcb->connRetryTimeoutTimerNode);
    }
}
void FillpDisableConnRetryCheckTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->connRetryTimeoutTimerNode)) {
        FillpTimingWheelDelTimer(pcb->connRetryTimeoutTimerNode.wheel, &pcb->connRetryTimeoutTimerNode);
    }
}

void FillpEnableFinCheckTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->finCheckTimer)) {
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + pcb->finCheckTimer.interval, &pcb->finCheckTimer);
    }
}

void FillpDisableFinCheckTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->finCheckTimer)) {
        FillpTimingWheelDelTimer(pcb->finCheckTimer.wheel, &pcb->finCheckTimer);
    }
}

void FillpEnableMtpConnectTimer(struct FillpPcb *pcb)
{
    FILLP_LOGINF("mintp connect timer set");
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->mtpConnectTimerNode)) {
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->mtpConnectTimerNode.interval + pcb->pcbInst->curTime, &pcb->mtpConnectTimerNode);
    }
}

void FillpDisableMtpConnectTimer(struct FillpPcb *pcb)
{
    FILLP_LOGINF("mintp connect timer disable");
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->mtpConnectTimerNode)) {
        FillpTimingWheelDelTimer(pcb->mtpConnectTimerNode.wheel, &pcb->mtpConnectTimerNode);
    }
}

void MtpConnectTimeoutCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_LOGERR("mintp connect timeout, close mintp fd");
    FillpCloseLocalMtpSocket(pcb);
    FillpDisableMtpConnectTimer(pcb);
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FILLP_LOGINF("mintp connect timeout, release connmintpBlockSem");
    (void)SYS_ARCH_SEM_POST(&sock->connmintpBlockSem);
}

void FillpFcTimerCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;

    if (pcb->algFuncs.fcTime != FILLP_NULL_PTR) {
        pcb->algFuncs.fcTime(pcb);
        FillpEnableFcTimer(pcb);
    }
}

void FillpRtoTimerCb(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    FILLP_UINT8 connState = NETCONN_GET_STATE(conn);
    struct FtSocket *sock = (struct FtSocket *)conn->sock;
    FILLP_LOGDTL("RTO Timer fired with unack_list count =%u, curTime : %lld retramistCnt %u, conn state: %u",
        pcb->send.unackList.count, pcb->pcbInst->curTime, pcb->send.retramistCnt, connState);

    // connected state: data transmitting
    if (connState != CONN_STATE_CLOSING && pcb->send.unackList.count == 0) {
        pcb->send.retramistCnt = 0;
        return;
    }

    pcb->send.retramistCnt++;
    if (pcb->send.retramistCnt >= FILLP_MAX_RTO_RETRYTIMES) {
        FILLP_LOGINF("rto reach maxretry(%d)", FILLP_MAX_RTO_RETRYTIMES);

        if (connState != CONN_STATE_CONNECTED && connState != CONN_STATE_CLOSING) {
            FILLP_LOGDBG("netconnstate: %d", connState);
            return;
        }

        FillpDfxSockLinkAndQosNotify(sock, FILLP_DFX_LINK_RETRANSMIT_OUT);
        SpungeShutdownSock(sock, SPUNGE_SHUT_RDWR);
        sock->errEvent |= SPUNGE_EPOLLERR;
        SpungeEpollEventCallback(sock, (FILLP_INT)SPUNGE_EPOLLIN | (FILLP_INT)SPUNGE_EPOLLERR, 1);
        SpungeConnClosed(FILLP_GET_CONN(pcb));
        return;
    }

    // connected state: Only Pick the first unack pkt to retransmit,
    // and treat it as triggered by PACK to avoid  Redundancy mechnism
    if (pcb->send.unackList.count != 0) {
        FillpMoveUnackToUnrecvAll(pcb->send.lastPackAckSeq, pcb->send.seqNum, pcb,
            FILLP_TRUE, FILLP_TRUE);
    }

    // closing state: check whether fillp instance destroyed first. if not, retry fin once
    if (SpungeDestroyNoWait(pcb, sock, conn) != 0) {
        return;
    }

    if (pcb->isFinAckReceived == FILLP_TRUE) {
        return;
    }

    if (connState == CONN_STATE_CLOSING) {
        FillpSendFin(pcb);
    }

    FILLP_UINT32 retransmitRto = UTILS_MAX((FILLP_UINT32)pcb->send.retransmitRto, FILLP_MIN_RTO_TIMEOUT);
    retransmitRto <<= pcb->send.retramistCnt;
    FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel, pcb->pcbInst->curTime + retransmitRto,
        &pcb->rtoTimerNode);
}

void FillpEnableRtoTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&(pcb->rtoTimerNode))) {
        FILLP_UINT32 retransmitRto = UTILS_MAX((FILLP_UINT32)pcb->send.retransmitRto, FILLP_MIN_RTO_TIMEOUT);
        retransmitRto = UTILS_MIN(retransmitRto, FILLP_MAX_RTO_TIMEOUT);
        FILLP_LOGDBG("RTO Timer enabled with interval = %u", retransmitRto);
        pcb->send.retramistCnt = 0;
        FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
            pcb->pcbInst->curTime + retransmitRto, &pcb->rtoTimerNode);
    }
}

void FillpDisableRtoTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->rtoTimerNode)) {
        FILLP_LOGDBG("RTO Timer disabled");
        FillpTimingWheelDelTimer(pcb->rtoTimerNode.wheel, &pcb->rtoTimerNode);
    }
}

#ifdef FILLP_SUPPORT_BW_DET
static FILLP_INT FillpPktIntvlHandle(FILLP_CONST FtSockBwDet *bwDet, FILLP_LLONG curTime,
    FILLP_UINT32 *var, FILLP_UINT16 *mean)
{
    FILLP_UINT32 i;
    FILLP_UINT16 intvlMean;
    FILLP_UINT32 startIndex = 0;
    FILLP_UINT32 endIndex = bwDet->pktIntvlCnt;
    FILLP_UINT32 intvlSum = 0;
    FILLP_ULLONG intvlVar = 0;
    FtSockBwDetPkt *intvl = bwDet->pktIntvl;

    if (curTime - intvl[bwDet->pktIntvlCursor].timestamp > FILLP_BW_DET_DATA_TIME) {
        endIndex = bwDet->pktIntvlCursor;
        startIndex = endIndex;
        i = (FILLP_UINT32)((bwDet->pktIntvlCursor + 1) % (FILLP_INT)bwDet->pktIntvlCnt);
        while (i != bwDet->pktIntvlCursor) {
            if (curTime - intvl[i].timestamp < FILLP_BW_DET_DATA_TIME) {
                startIndex = i;
                break;
            }
            i = (FILLP_UINT32)((i + 1) % bwDet->pktIntvlCnt);
        }
    }

    if (startIndex > endIndex) {
        endIndex += bwDet->pktIntvlCnt;
    }

    if (endIndex - startIndex < bwDet->para.p.algo1.bwDetMinPktIntvlNum) {
        FILLP_LOGINF("endIndex %u, startIndex %u", endIndex, startIndex);
        return ERR_FAILURE;
    }

    for (i = startIndex; i < endIndex; i++) {
        intvlSum += intvl[i % bwDet->pktIntvlCnt].intvl;
    }

    intvlMean = (FILLP_UINT16)(intvlSum / (endIndex - startIndex));

    for (i = startIndex; i < endIndex; i++) {
        FILLP_INT diff = intvl[i % bwDet->pktIntvlCnt].intvl - (FILLP_INT)intvlMean;
        intvlVar += (FILLP_ULLONG)(diff * diff);
    }

    *var = (FILLP_UINT32)(intvlVar / (endIndex - startIndex));
    *mean = intvlMean;
    return ERR_OK;
}

static FILLP_INT FillpBwDetRateHandle(FILLP_CONST FtSockBwDet *bwDet, FILLP_LLONG curTime, FILLP_UINT32 *mean)
{
    FILLP_UINT32 i;
    FILLP_ULLONG sum = 0;
    FILLP_UINT32 startIndex = 0;
    FILLP_UINT32 endIndex = bwDet->rateCnt;
    FtSockBwDetRate *rate = bwDet->rate;

    if (curTime - rate[bwDet->rateCursor].timestamp > FILLP_BW_DET_RATE_TIME) {
        endIndex = bwDet->rateCursor;
        startIndex = endIndex;
        i = (FILLP_UINT32)((bwDet->rateCursor + 1) % (FILLP_INT)bwDet->rateCnt);
        while (i != bwDet->rateCursor) {
            if (curTime - rate[i].timestamp < FILLP_BW_DET_RATE_TIME) {
                startIndex = i;
                break;
            }
            i = (FILLP_UINT32)((i + 1) % bwDet->rateCnt);
        }
    }

    if (startIndex > endIndex) {
        endIndex += bwDet->rateCnt;
    }

    if (endIndex - startIndex < FILLP_BW_DET_RATE_MIN_CNT) {
        FILLP_LOGINF("endIndex %u, startIndex %u", endIndex, startIndex);
        return ERR_FAILURE;
    }

    for (i = startIndex; i < endIndex; i++) {
        sum += rate[i % bwDet->rateCnt].rate;
    }

    *mean = (FILLP_UINT32)(sum / (endIndex - startIndex));
    return ERR_OK;
}

void FillpBwDetTimerCb(void *argPcb)
{
    FILLP_INT ret;
    FILLP_BOOL enable = FILLP_TRUE;
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FtSocket *sk = FILLP_GET_SOCKET(pcb);
    FtSockBwDet *bwDet = sk->skBwDet;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();

    if ((bwDet != FILLP_NULL_PTR) && (bwDet->pktIntvl != FILLP_NULL_PTR) &&
        (bwDet->pktIntvlCnt > 0) && (bwDet->pktIntvlStage == (bwDet->pktIntvlCnt - 1))) {
        /* RX timer */
        FILLP_UINT32 var = 0;
        FILLP_UINT16 mean = 0;
        FillpBwDetUpdateMaxJitterInfo(bwDet);
        ret = FillpPktIntvlHandle(bwDet, curTime, &var, &mean);
        if ((ret == 0) || (bwDet->jitter.maxJitter > bwDet->para.p.algo1.jitterThreshold)) {
            bwDet->pktIntvlVar = var;
            bwDet->pktIntvlMean = mean;
            bwDet->pktIntvlVarSeq++;
            bwDet->pktIntvlVarReady = FILLP_TRUE;
            FILLP_LOGINF("pktIntvlVar %u, pktIntvlMean %u, pktIntvlVarSeq %u", var, mean, bwDet->pktIntvlVarSeq);
        }

        if (curTime - bwDet->pktRecvTimestamp > FILLP_BW_DET_NO_DATA_TIME) {
            FillpBwDetPktAlgoRestart(bwDet);
            enable = FILLP_FALSE;
        }
    }

    if ((bwDet != FILLP_NULL_PTR) && (bwDet->rate != FILLP_NULL_PTR) &&
        (bwDet->rateCnt > 0) && (bwDet->rateStage == (bwDet->rateCnt - 1))) {
        /* TX timer */
        FILLP_UINT32 rate = 0;

        ret = FillpBwDetRateHandle(bwDet, curTime, &rate);
        if (ret == 0) {
            bwDet->meanRate = rate;
            FILLP_LOGINF("rate mean %u", rate);
        }

        if (curTime - bwDet->rateRecvTimestamp > FILLP_BW_DET_NO_DATA_TIME) {
            FillpBwDetRateAlgoRestart(bwDet);
            enable = FILLP_FALSE;
        }
    }

    if (enable == FILLP_TRUE) {
        FillpEnableBwDetTimer(pcb);
    }
}

void FillpEnableBwDetTimer(struct FillpPcb *pcb)
{
    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->bwDetTimerNode)) {
        FILLP_LOGINF("enable time =%lld\t next expire timer=%u", pcb->pcbInst->curTime,
            pcb->bwDetTimerNode.interval);
        if (pcb->bwDetTimerFlag == 0) {
            FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
                FILLP_BW_DET_INIT_INTERVAL + pcb->pcbInst->curTime, &pcb->bwDetTimerNode);
            pcb->bwDetTimerFlag = FILLP_TRUE;
        } else {
            FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
                pcb->bwDetTimerNode.interval + pcb->pcbInst->curTime, &pcb->bwDetTimerNode);
        }
    }
}

void FillpDisableBwDetTimer(struct FillpPcb *pcb)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->bwDetTimerNode)) {
        pcb->bwDetTimerFlag = 0;
        FillpTimingWheelDelTimer(pcb->bwDetTimerNode.wheel, &pcb->bwDetTimerNode);
    }
}
#endif

#ifdef FILLP_SUPPORT_CQE
void FillpEnableJitterDetTimer(struct FillpPcb *pcb)
{
    if (pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("enable jitter timer fail.");
        return;
    }

    if (!FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->jitterDetTimerNode)) {
        FILLP_LOGINF("enable time =%lld\t next expire timer=%u", pcb->pcbInst->curTime,
            pcb->jitterDetTimerNode.interval);
        if (pcb->jitterTimerFlag == 0) {
            FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
                FILLP_JITTER_DET_INIT_INTERVAL + pcb->pcbInst->curTime, &pcb->jitterDetTimerNode);
            pcb->jitterTimerFlag = FILLP_TRUE;
        } else {
            FillpTimingWheelAddTimer(&pcb->pcbInst->timingWheel,
                pcb->jitterDetTimerNode.interval + pcb->pcbInst->curTime, &pcb->jitterDetTimerNode);
        }
    }
}

void FillpDisableJitterDetTimer(struct FillpPcb *pcb)
{
    if (pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("disable jitter timer fail.");
        return;
    }

    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&pcb->jitterDetTimerNode)) {
        pcb->jitterTimerFlag = 0;
        FillpTimingWheelDelTimer(pcb->jitterDetTimerNode.wheel, &pcb->jitterDetTimerNode);
    }
}

static int FillpFrameIntvlCmp(const void *a, const void *b)
{
    return (*(FILLP_UINT16 *)a - *(FILLP_UINT16 *)b);
}

static FILLP_INT FillpFrameIntvlHandle(FILLP_CONST FILLP_UINT16 *intvl, FILLP_UINT16 len, FILLP_UINT32 *jitter)
{
    FILLP_UINT16 *frameQueue = FILLP_NULL_PTR;
    FILLP_UINT16 minIndex = FILLP_FRAME_INTVL_MIN_INDEX(len);
    FILLP_UINT16 maxIndex = FILLP_FRAME_INTVL_MAX_INDEX(len);;

    frameQueue = (FILLP_UINT16 *)SpungeAlloc(len, sizeof(FILLP_UINT16), SPUNGE_ALLOC_TYPE_CALLOC);
    if (frameQueue == FILLP_NULL_PTR) {
        FILLP_LOGERR("fail to allocate memory for frame interval handle.");
        return -1;
    }

    (void)memcpy_s(frameQueue, len * sizeof(FILLP_UINT16), intvl, len * sizeof(FILLP_UINT16));
    qsort(frameQueue, len, sizeof(FILLP_UINT16), FillpFrameIntvlCmp);

    *jitter = (FILLP_UINT32)(frameQueue[maxIndex] - frameQueue[minIndex]);
    FILLP_LOGINF("frame interval : %u, %u:%u, %u:%u",
                 *jitter, maxIndex, minIndex, frameQueue[maxIndex], frameQueue[minIndex]);
    SpungeFree(frameQueue, SPUNGE_ALLOC_TYPE_CALLOC);
    return 0;
}

void FillpJitterDetTimerCb(void *argPcb)
{
    FILLP_BOOL enable = FILLP_TRUE;
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    FtSockCqe *cqe = sock->skCqe;

    if ((cqe != FILLP_NULL_PTR) && (cqe->frameIntvl != FILLP_NULL_PTR) &&
        (cqe->frameIntvlCnt > 0) && (cqe->frameIntvlStage == (cqe->frameIntvlCnt - 1))) {
        FILLP_INT ret;
        FILLP_UINT32 jitter = 0;

        ret = FillpFrameIntvlHandle(cqe->frameIntvl, cqe->frameIntvlCnt, &jitter);
        if (ret == 0) {
            FillpCqeFrameIntvlEvent(pcb, jitter);
        }

        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        if (curTime - cqe->frameRecvTimestamp > FILLP_CQE_NO_DATA_TIME) {
            FillpCqeAlgoRestart(cqe);
            enable = FILLP_FALSE;
        }
    }

    if (enable == FILLP_TRUE) {
        FillpEnableJitterDetTimer(pcb);
    }
}
#endif

#ifdef __cplusplus
}
#endif
