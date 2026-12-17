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

#include "nstackx_dfile_retry.h"

#include <math.h>

#include "nstackx_dfile.h"
#include "nstackx_dfile_session.h"
#include "nstackx_error.h"
#include "nstackx_dfile_log.h"

#define TAG "nStackXDFile"
#define TAGWLANCC "nStackXDFileWLANCC"

static uint32_t GetFirstDropPacketLevel(const PeerInfo *peerInfo)
{
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        return NSTACKX_P2P_RETRY_FIRST_LEVEL_DROP_PACKET;
    } else {
        return NSTACKX_WLAN_RETRY_FIRST_LEVEL_DROP_PACKET;
    }
}

static uint32_t GetSecondDropPacketLevel(const PeerInfo *peerInfo)
{
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        return NSTACKX_P2P_RETRY_SECOND_LEVEL_DROP_PACKET;
    } else {
        return NSTACKX_WLAN_RETRY_SECOND_LEVEL_DROP_PACKET;
    }
}

static uint32_t GetLastDropPacketLevel(const PeerInfo *peerInfo)
{
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        return NSTACKX_P2P_RETRY_LAST_LEVEL_DROP_PACKET;
    } else {
        return NSTACKX_WLAN_RETRY_LAST_LEVEL_DROP_PACKET;
    }
}

static uint32_t GetHistoryAverageSpeed(const PeerInfo *peerInfo)
{
    int32_t i;
    uint32_t averageSpeed = 0;
    uint32_t calculateNum = 0;

    for (i = 0; i < NSTACKX_RETRY_HISTORY_DATA_ARRAY_SIZE; i++) {
        if (peerInfo->recvRateHistoryData[i] > 0) {
            averageSpeed += peerInfo->recvRateHistoryData[i];
            calculateNum++;
        }
    }
    if (calculateNum == 0) {
        return 0;
    }
    return (averageSpeed / calculateNum);
}

static int32_t GetRetryCountDecreaseTrend(const PeerInfo *peerInfo)
{
    int32_t i;
    uint8_t decreaseTrend = NSTACKX_TRUE;
    uint32_t tmpRetryCount = peerInfo->retryCountHistoryData[0];

    for (i = 1; i < NSTACKX_RETRY_HISTORY_DATA_ARRAY_SIZE - 1; i++) {
        if (peerInfo->retryCountHistoryData[i] > tmpRetryCount &&
            peerInfo->retryCountHistoryData[i + 1] > tmpRetryCount) {
            decreaseTrend = NSTACKX_FALSE;
            break;
        }
        tmpRetryCount = peerInfo->retryCountHistoryData[i];
    }
    return decreaseTrend;
}

static uint32_t GetMaxRecvRate(const PeerInfo *peerInfo)
{
    uint32_t maxRecvRate = GetHistoryAverageSpeed(peerInfo);
    if (maxRecvRate == 0) {
        maxRecvRate = peerInfo->sendRate;
    }
    return maxRecvRate;
}

static void LimitSendRateByRecvRate(PeerInfo *peerInfo)
{
    uint32_t maxRecvRate = GetMaxRecvRate(peerInfo);
    uint32_t sendRate = peerInfo->sendRate;
    uint32_t limitMaxSendRate = maxRecvRate *  NSTACKX_LIMIT_RATE_RATIO;
    if (sendRate > limitMaxSendRate) {
        peerInfo->sendRate = (uint16_t)limitMaxSendRate;
    }
}

static void LimitMinMaxSendRate(PeerInfo *peerInfo)
{
    uint16_t minRate = 0;
    LimitSendRateByRecvRate(peerInfo);

    if (peerInfo->sendRate > peerInfo->maxSendRate) {
        peerInfo->sendRate = peerInfo->maxSendRate;
    }
    if (peerInfo->sendRate < peerInfo->maxSendRate / NSTACKX_RETRY_LEAST_SENDRATE_P2P_DIVISOR) {
        peerInfo->sendRate = peerInfo->maxSendRate / NSTACKX_RETRY_LEAST_SENDRATE_P2P_DIVISOR;
    }

    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        minRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
    } else if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        minRate = NSTACKX_RETRY_LEAST_SENDRATE;
    } else {
    }

    if (peerInfo->sendRate < minRate) {
        peerInfo->sendRate = minRate;
    }
}

static inline uint16_t FirstAdjustSendRateRatio(uint16_t rate)
{
    return (uint16_t)(rate * NSTACKX_SECOND_RATE_RATIO / NSTACKX_RATE_DIVISOR); /* 0.8 times */
}

static inline uint16_t SecondAdjustSendRateRatio(uint16_t rate)
{
    return (uint16_t)(rate * NSTACKX_THIRD_RATE_RATIO / NSTACKX_RATE_DIVISOR); /* 0.9 times */
}

static uint16_t GetDataFrameSize(const PeerInfo *peerInfo)
{
    uint16_t dataFrameSize = peerInfo->dataFrameSize / peerInfo->mtuInuse;
    if (dataFrameSize == 0) {
        dataFrameSize = 1;
    }
    return dataFrameSize;
}

static void CalculateClientSendRateIncreaseP2p(PeerInfo *peerInfo, uint16_t recvFrameRate, uint16_t extra)
{
    uint16_t dataFrameSize = GetDataFrameSize(peerInfo);

    DFILE_LOGI(TAG, "maxSendrate %u extra %u dataFrameSize %u", peerInfo->maxSendRate, extra, dataFrameSize);

    if (peerInfo->sendRate < FirstAdjustSendRateRatio(peerInfo->maxSendRate)) {
        peerInfo->sendRate = (peerInfo->sendRate + peerInfo->maxSendRate) / 2 + extra; /* use 2 to get averagespeed */
    } else if (peerInfo->sendRate < SecondAdjustSendRateRatio(peerInfo->maxSendRate)) {
        peerInfo->sendRate = peerInfo->sendRate + NSTACKX_THIRD_RATE_STEP / dataFrameSize + extra;
    } else {
        if (peerInfo->sendRate < recvFrameRate * NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_HIGHSPEED /
            (NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_HIGHSPEED - 1)) {
            peerInfo->sendRate = peerInfo->sendRate + NSTACKX_RATE_UNIT / dataFrameSize;
        }
    }
}

static void IncreaseClientSendRateP2p(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    if (peerInfo->sendRate > recvFrameRate * NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES /
        (NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES - 1)) {
        return; /* if the standard send rate is more than the real send rate, don't increase send rate */
    }
    CalculateClientSendRateIncreaseP2p(peerInfo, recvFrameRate, NSTACKX_RATE_STEP_EXTRA);
    LimitMinMaxSendRate(peerInfo);
}

static void IncreaseClientSendRateSecondP2p(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    if (peerInfo->sendRate > recvFrameRate * NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES /
        (NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES - 1)) {
        return; /* if the standard send rate is more than the real send rate, don't increase send rate */
    }
    CalculateClientSendRateIncreaseP2p(peerInfo, recvFrameRate, 0);
    LimitMinMaxSendRate(peerInfo);
}

static void IncreaseClientSendRateByStepP2p(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    if (peerInfo->sendRate > recvFrameRate * NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES /
        (NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES - 1)) {
        return; /* if the standard send rate is more than the real send rate, don't increase send rate */
    }
    if (GetRetryCountDecreaseTrend(peerInfo) != NSTACKX_TRUE)  {
        DFILE_LOGI(TAG, "in decrease trend");
        return;
    }

    CalculateClientSendRateIncreaseP2p(peerInfo, recvFrameRate, 0);
    LimitMinMaxSendRate(peerInfo);
}

static uint32_t CalculateClientSendRateDecreaseMuchP2p(const PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    (void)recvFrameRate;
    uint32_t sendRate = peerInfo->sendRate;
    uint32_t maxRecvRate = GetMaxRecvRate(peerInfo);
    if (sendRate <= maxRecvRate) {
        sendRate /= NSTACKX_P2P_RETRY_DECREASE_LAST_RATIO_DIVISOR;
    } else {
        sendRate = maxRecvRate / NSTACKX_P2P_RETRY_DECREASE_LAST_RATIO_DIVISOR;
    }
    return sendRate;
}

static uint32_t CalculateClientSendRateDecreaseLessP2p(PeerInfo *peerInfo, uint32_t maxRecvRate, uint16_t recvFrameRate)
{
    uint16_t dataFrameSize = GetDataFrameSize(peerInfo);

    if (peerInfo->sendFrameRate == 0) {
        peerInfo->sendFrameRate = peerInfo->sendRate;
    }
    if (peerInfo->sendFrameRate < recvFrameRate) {
        return peerInfo->sendRate; /* if sendRate < recvRate, don't decrease */
    }

    uint32_t sendRate = peerInfo->sendRate;
    if (sendRate > maxRecvRate * NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_DECREASE /
        (NSTACKX_RETRY_DIFFERENCE_VALUE_IN_SENDRATES_DECREASE - 1)) {
        sendRate = (sendRate + maxRecvRate) / 2; /* divide by 2 means get the mean of the two number */
    } else {
        sendRate = sendRate - NSTACKX_SECOND_RATE_STEP / dataFrameSize;
    }
    return sendRate;
}

static void DecreaseClientSendRateP2p(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    uint32_t maxRecvRate = GetMaxRecvRate(peerInfo);
    uint16_t dataFrameSize = GetDataFrameSize(peerInfo);

    DFILE_LOGI(TAG, "sendFrameRate %u maxRecvRate %u dataFrameSize %u",
               peerInfo->sendFrameRate, maxRecvRate, dataFrameSize);

    uint32_t sendRate = peerInfo->sendRate;
    if (peerInfo->maxRetryCountPerSec >= GetLastDropPacketLevel(peerInfo) *
        NSTACKX_RETRY_DROP_TIMES / dataFrameSize) {
        DFILE_LOGI(TAG, "retry count %u is too much. sendrate %u, recvrate %u",
            peerInfo->maxRetryCountPerSec, sendRate, recvFrameRate);
        sendRate = CalculateClientSendRateDecreaseMuchP2p(peerInfo, recvFrameRate);
    } else {
        sendRate = CalculateClientSendRateDecreaseLessP2p(peerInfo, maxRecvRate, recvFrameRate);
    }
    if (sendRate < peerInfo->sendRate) {
        peerInfo->sendRate = (uint16_t)sendRate;
    }
    peerInfo->decreaseStatus = 1;
    LimitMinMaxSendRate(peerInfo);
}

static double Integral(PeerInfo *peerInfo, double newLossRate)
{
    double intLoss = 0;

    for (int32_t i = 1; i < INTEGRAL_TIME; i++) {
        peerInfo->integralLossRate[i - 1] = peerInfo->integralLossRate[i];
        intLoss += peerInfo->integralLossRate[i];
    }
    peerInfo->integralLossRate[INTEGRAL_TIME - 1] = newLossRate;
    intLoss += peerInfo->integralLossRate[INTEGRAL_TIME - 1];

    return intLoss;
}

double NormalizeLossRate(double lossRate)
{
    double norLossRate = lossRate;

    if (norLossRate > 1) {
        norLossRate = 1;
    } else if (norLossRate < 0) {
        norLossRate = 0;
    } else { // do nothing
    }

    return norLossRate;
}

static double CalculateLossRate(const PeerInfo *peerInfo,
    const uint16_t recvFrameRate, uint32_t interval)
{
    double lossRate;
    uint32_t recvCount = recvFrameRate * (peerInfo->ackInterval / DATA_FRAME_SEND_INTERVAL_MS);
    if (recvCount == 0) {
        lossRate = NSTACKX_WLAN_CC_LOSS_RATE;
        return lossRate;
    }

    // variation of loss count, could be a negative value
    int32_t lossCountVar = (int32_t)((int32_t)(peerInfo->maxRetryCountPerSec - peerInfo->maxRetryCountLastSec)
        / (1.0 * interval / peerInfo->ackInterval));
    if (lossCountVar < 0) {
        lossRate = 0;
    } else {
        lossRate = 1.0 * lossCountVar / ((int32_t)recvCount + lossCountVar);
    }

    if (isnan(lossRate)) {
        lossRate = 0;
    }

    lossRate = NormalizeLossRate(lossRate);

    DFILE_LOGI(TAGWLANCC, "PIDCC, recvCount=%u, LossCount=%d, lossRate=%f",
        recvCount, lossCountVar, lossRate);

    return lossRate;
}

uint32_t PIControlSendRateUpdatePositive(PeerInfo *peerInfo)
{
    uint32_t sendRateUpdate;
    double du;

#ifndef NSTACKX_WITH_LITEOS
    if (!peerInfo->gotWifiRate) {
        sendRateUpdate = (uint32_t)((double)peerInfo->sendRate * NSTACKX_WLAN_CC_PI_INCREASE_THR);
        if (sendRateUpdate < 1) {
            sendRateUpdate = 1;
        }
        return sendRateUpdate;
    }
#endif

    if (peerInfo->fastStartCounter < NSTACKX_WLAN_CC_FAST_START_TIME) {
        du = (peerInfo->maxSendRate * NSTACKX_WLAN_CC_MAX_SENDRATE_THR - peerInfo->sendRate) /
            NSTACKX_WLAN_CC_FAST_START_INC_FACTOR;
        peerInfo->fastStartCounter++;
    } else {
        du = (peerInfo->maxSendRate * NSTACKX_WLAN_CC_MAX_SENDRATE_THR - peerInfo->sendRate) /
            NSTACKX_WLAN_CC_INC_FACTOR;
    }

    if (du <= NSTACKX_DOUBLE_EPS) {
        du = 0.0;
    }

    sendRateUpdate = (uint32_t)(du + NSTACKX_WLAN_CC_CARRY);
    DFILE_LOGI(TAGWLANCC, "PIDCC, fastStartCounter=%u maxSendRate=%u sendRate=%u", peerInfo->fastStartCounter,
               peerInfo->maxSendRate, peerInfo->sendRate);
    return sendRateUpdate;
}

int32_t PIControlSendRateUpdate(PeerInfo *peerInfo, double lossRate, double iglLossRate)
{
    int32_t sendRateUpdate;

    // PI Control based on loss rate and maxSendRate
    if (fabs(iglLossRate) <= NSTACKX_DOUBLE_EPS) {
        // Positive State: increase to maxSendRate rapidly
        sendRateUpdate = (int32_t)PIControlSendRateUpdatePositive(peerInfo);
    } else if (fabs(lossRate) <= NSTACKX_DOUBLE_EPS) {
        // Negative to Positive State
        sendRateUpdate = NSTACKX_WLAN_CC_MIN_SENDRATE;
    } else if (lossRate < NSTACKX_WLAN_CC_LOSS_RATE_THR) {
        // Stable state: handle random small packet loss
        sendRateUpdate = 0;
    } else {
        // Negative State, PI control
        sendRateUpdate = -(int32_t)((NSTACKX_WLAN_CC_PI_CONTROL_KP * lossRate +
                NSTACKX_WLAN_CC_PI_CONTROL_KT * iglLossRate) * peerInfo->sendRate);
    }

    return sendRateUpdate;
}

void CheckSendRateWLAN(PeerInfo *peerInfo)
{
    // Keep sendRate stay in [NSTACKX_WLAN_CC_MIN_SENDRATE, maxSendRate * NSTACKX_WLAN_CC_MAX_SENDRATE_THR]
    if (peerInfo->maxSendRate != 0 && peerInfo->sendRate > peerInfo->maxSendRate * NSTACKX_WLAN_CC_MAX_SENDRATE_THR) {
        peerInfo->sendRate = (uint16_t)(peerInfo->maxSendRate * NSTACKX_WLAN_CC_MAX_SENDRATE_THR);
    } else if (peerInfo->sendRate < NSTACKX_WLAN_CC_MIN_SENDRATE) {
        peerInfo->sendRate = NSTACKX_WLAN_CC_MIN_SENDRATE;
    } else { // do nothing
    }
}

void AdjustClientSendRateWlanPIDCC(PeerInfo *peerInfo, const uint16_t recvFrameRate, uint32_t interval)
{
    double lossRate = CalculateLossRate(peerInfo, recvFrameRate, interval);
    double iglLossRate = Integral(peerInfo, lossRate);

    // calculate sendRate update value using PI control
    int32_t sendRateUpdate = PIControlSendRateUpdate(peerInfo, lossRate, iglLossRate);
    // update sendRate
    if (sendRateUpdate < 0) {
        if ((-1) * sendRateUpdate < peerInfo->sendRate) {
            peerInfo->sendRate += sendRateUpdate;
        } else {
            peerInfo->sendRate = NSTACKX_WLAN_CC_MIN_SENDRATE;
        }
    } else {
        peerInfo->sendRate += sendRateUpdate;
    }

    CheckSendRateWLAN(peerInfo);

    DFILE_LOGI(TAGWLANCC, "PIDCC, lossRate=%f Integral(lossRate)=%f, new_sendRate=%hu, update=%d, maxSendRate=%hu",
               lossRate, iglLossRate, peerInfo->sendRate, sendRateUpdate, peerInfo->maxSendRate);
}

void UpdateMaxRetryCount(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    if (peerInfo->maxRetryCountPerSec < dDataRetryFeedback->curRetryCount) {
        peerInfo->maxRetryCountPerSec = dDataRetryFeedback->curRetryCount;
    }
}

void UpdateMaxRetryCountV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    if (peerInfo->maxRetryCountPerSec < dDataRetryFeedback->curRetryCount) {
        peerInfo->maxRetryCountPerSec = dDataRetryFeedback->curRetryCount;
    }
}

static uint32_t GetElapsTime(PeerInfo *peerInfo)
{
    struct timespec now;
    ClockGetTime(CLOCK_MONOTONIC, &now);
    uint32_t elapsTime = GetTimeDiffMs(&now, &(peerInfo->measureBefore));

    return elapsTime;
}

static uint32_t GetAckDropElapsTime(PeerInfo *peerInfo)
{
    struct timespec now;
    ClockGetTime(CLOCK_MONOTONIC, &now);
    uint32_t elapsTime = GetTimeDiffMs(&now, &(peerInfo->ackDropTimer));

    return elapsTime;
}

void UpdatePeerInfoStats(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    peerInfo->retryCountHistoryData[peerInfo->locationHistoryData] = peerInfo->maxRetryCountPerSec;
    peerInfo->sendRateHistoryData[peerInfo->locationHistoryData] = peerInfo->sendRate;
    peerInfo->recvRateHistoryData[peerInfo->locationHistoryData] = dDataRetryFeedback->recvFrameRate;
    peerInfo->locationHistoryData = (peerInfo->locationHistoryData + 1) % NSTACKX_RETRY_HISTORY_DATA_ARRAY_SIZE;

    DFILE_LOGI(TAG, "Retry %u sendFrameRate %u %uMB/s recvFrameRate %u sendRate %u", dDataRetryFeedback->curRetryCount,
        peerInfo->sendFrameRate, peerInfo->sendCountRateMB, dDataRetryFeedback->recvFrameRate, peerInfo->sendRate);

    ClockGetTime(CLOCK_MONOTONIC, &(peerInfo->measureBefore));
    peerInfo->maxRetryCountLastSec = peerInfo->maxRetryCountPerSec;
    peerInfo->maxRetryCountPerSec = 0;
}

void UpdatePeerInfoStatsV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    peerInfo->retryCountHistoryData[peerInfo->locationHistoryData] = peerInfo->maxRetryCountPerSec;
    peerInfo->sendRateHistoryData[peerInfo->locationHistoryData] = peerInfo->sendRate;
    peerInfo->recvRateHistoryData[peerInfo->locationHistoryData] = dDataRetryFeedback->recvFrameRate;
    peerInfo->locationHistoryData = (peerInfo->locationHistoryData + NSTACKX_LOCATION_HISTORY_DATA_ADDITION) %
        NSTACKX_RETRY_HISTORY_DATA_ARRAY_SIZE;

    DFILE_LOGI(TAG, "Retry %u sendFrameRate %u %uMB/s recvFrameRate %u sendRate %u", dDataRetryFeedback->curRetryCount,
        peerInfo->sendFrameRate, peerInfo->sendCountRateMB, dDataRetryFeedback->recvFrameRate, peerInfo->sendRate);

    ClockGetTime(CLOCK_MONOTONIC, &(peerInfo->measureBefore));
    peerInfo->maxRetryCountLastSec = peerInfo->maxRetryCountPerSec;
    peerInfo->maxRetryCountPerSec = 0;
}

void AdjustClientSendRateWlan(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    UpdateMaxRetryCount(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    AdjustAckInterval(peerInfo);

    AdjustClientSendRateWlanPIDCC(peerInfo, dDataRetryFeedback->recvFrameRate, elapsTime);
    UpdatePeerInfoStats(peerInfo, dDataRetryFeedback);
}

void AdjustClientSendRateWlanV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    UpdateMaxRetryCountV2(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    if (elapsTime < NSTACKX_ACK_INTERVAL) {
        return;
    }
    AdjustAckInterval(peerInfo);

    AdjustClientSendRateWlanPIDCC(peerInfo, dDataRetryFeedback->recvFrameRate, elapsTime);
    UpdatePeerInfoStatsV2(peerInfo, dDataRetryFeedback);
}

void AdjustAckInterval(PeerInfo *peerInfo)
{
    if (peerInfo->sendAckNum <= NSTACKX_INIT_ACK_COUNT) {
        peerInfo->sendAckNum++;
        if (peerInfo->sendAckNum > NSTACKX_INIT_ACK_COUNT && peerInfo->ackInterval != NSTACKX_ACK_INTERVAL) {
            peerInfo->ackInterval = NSTACKX_ACK_INTERVAL;
            peerInfo->rateStateInterval = NSTACKX_RATE_STAT_INTERVAL;
        }
    }
}

void AdjustClientSendRateP2p(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    UpdateMaxRetryCount(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    AdjustAckInterval(peerInfo);

    uint16_t dataFrameSize = GetDataFrameSize(peerInfo);

    DFILE_LOGI(TAG, "dataFrameSize %u maxRetryCountLastSec %u maxRetryCountPerSec %u recvFrameRate %u sendRate %u",
               dataFrameSize, peerInfo->maxRetryCountLastSec, peerInfo->maxRetryCountPerSec,
               dDataRetryFeedback->recvFrameRate, peerInfo->sendRate);

    if (peerInfo->maxRetryCountPerSec >= GetSecondDropPacketLevel(peerInfo) / dataFrameSize) {
        if (peerInfo->maxRetryCountPerSec > peerInfo->maxRetryCountLastSec) {
            DecreaseClientSendRateP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
        } else {
            IncreaseClientSendRateByStepP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
        }
    } else if (peerInfo->maxRetryCountPerSec <= GetFirstDropPacketLevel(peerInfo) / dataFrameSize) {
        IncreaseClientSendRateP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
    } else {
        IncreaseClientSendRateSecondP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
    }

    UpdatePeerInfoStats(peerInfo, dDataRetryFeedback);
}

void AdjustClientSendRateP2pV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    UpdateMaxRetryCountV2(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    AdjustAckInterval(peerInfo);

    uint16_t dataFrameSize = GetDataFrameSize(peerInfo);

    DFILE_LOGI(TAG, "dataFrameSize %u maxRetryCountLastSec %u maxRetryCountPerSec %u recvFrameRate %u sendRate %u",
               dataFrameSize, peerInfo->maxRetryCountLastSec, peerInfo->maxRetryCountPerSec,
               dDataRetryFeedback->recvFrameRate, peerInfo->sendRate);

    if (peerInfo->maxRetryCountPerSec >= GetSecondDropPacketLevel(peerInfo) / dataFrameSize) {
        if (peerInfo->maxRetryCountPerSec > peerInfo->maxRetryCountLastSec) {
            DecreaseClientSendRateP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
        } else {
            IncreaseClientSendRateByStepP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
        }
    } else if (peerInfo->maxRetryCountPerSec <= GetFirstDropPacketLevel(peerInfo) / dataFrameSize) {
        IncreaseClientSendRateP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
    } else {
        IncreaseClientSendRateSecondP2p(peerInfo, dDataRetryFeedback->recvFrameRate);
    }

    UpdatePeerInfoStatsV2(peerInfo, dDataRetryFeedback);
}

void AdjCliSndRateAckDropP2P(PeerInfo *peerInfo, uint8_t lostAckCnt)
{
    uint16_t sendRate = peerInfo->sendRate;
    uint16_t decreaseRate = NSTACKX_THIRD_RATE_STEP;
    uint16_t decreaseRateRatio = sendRate / NSTACKX_DROP_ACK_DIVIDE;
    if (decreaseRate < decreaseRateRatio) {
        decreaseRate = decreaseRateRatio;
    }

    if (lostAckCnt < NSTACKX_DROP_ACK_FIRST_LEVEL) {
        return;
    } else {
        if (sendRate > NSTACKX_THIRD_RATE_STEP) {
            peerInfo->sendRate = (uint16_t)(sendRate - decreaseRate);
        } else {
            sendRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
        }
    }
    peerInfo->decreaseStatus = 1;

    DFILE_LOGI(TAG, "lost ack %u sendrate is set from %u to %u", lostAckCnt, sendRate, peerInfo->sendRate);
    LimitMinMaxSendRate(peerInfo);
}

uint16_t CalSndRateUpdateAckDropWLAN(const PeerInfo *peerInfo, uint8_t lostAckCnt)
{
    uint16_t sendRateUpdate;

    if (lostAckCnt <= NSTACKX_DROP_ACK_FIRST_LEVEL) {
        sendRateUpdate = (uint16_t)((lostAckCnt - 1) * NSTACKX_WLAN_CC_MIN_SENDRATE);
    } else if (lostAckCnt < NSTACKX_DROP_ACK_SECOND_LEVEL &&
        peerInfo->sendRate > peerInfo->maxSendRate * NSTACKX_WLAN_CC_MID_SENDRATE_THR) {
        // sendRate decrease has a delayed effect, so keep <= NSTACKX_WLAN_CC_MID_SENDRATE_THR of maxSendRate
        sendRateUpdate = (uint16_t)(peerInfo->sendRate - peerInfo->maxSendRate * NSTACKX_WLAN_CC_MID_SENDRATE_THR);
    } else {
        sendRateUpdate = (uint16_t)((lostAckCnt - NSTACKX_DROP_ACK_FIRST_LEVEL) * NSTACKX_WLAN_CC_MIN_SENDRATE);
    }

    return sendRateUpdate;
}

void AdjCliSndRateAckDropWLAN(PeerInfo *peerInfo, uint8_t lostAckCnt)
{
    uint16_t oldSendRate = peerInfo->sendRate;
    uint16_t sendRateUpdate;

    sendRateUpdate = CalSndRateUpdateAckDropWLAN(peerInfo, lostAckCnt);
    if (peerInfo->sendRate > sendRateUpdate) {
        peerInfo->sendRate -= sendRateUpdate;
    } else {
        peerInfo->sendRate = NSTACKX_RETRY_LEAST_SENDRATE;
    }
    LimitMinMaxSendRate(peerInfo);
    DFILE_LOGI(TAG, "Lost ack %hhu sendrate is set from %hu to %hu", lostAckCnt, oldSendRate, peerInfo->sendRate);
}

void AdjustClientSendRateByAckDrop(PeerInfo *peerInfo, uint8_t lostAckCnt)
{
    uint32_t elapsTime = GetAckDropElapsTime(peerInfo);
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        AdjCliSndRateAckDropP2P(peerInfo, lostAckCnt);
    } else if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        AdjCliSndRateAckDropWLAN(peerInfo, lostAckCnt);
    } else { // do nothing
    }
    ClockGetTime(CLOCK_MONOTONIC, &(peerInfo->ackDropTimer));
}

static void FastIncreaseSendRate(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    if (peerInfo->overIoFlag == 1) {
        peerInfo->sendRate = peerInfo->sendRate / NSTACKX_OVERIO_DIVISOR;
    } else if ((peerInfo->sendFrameRate != 0
        && peerInfo->sendRate > peerInfo->sendFrameRate * NSTACKX_NORATE_LIMIT_RATIO)
        || (recvFrameRate != 0 && peerInfo->sendRate > recvFrameRate * NSTACKX_NORATE_LIMIT_RATIO)) {
        return;
    } else {
        peerInfo->sendRate = (uint16_t)(peerInfo->sendRate * NSTACKX_FASTINC_FACTOR / NSTACKX_NORATE_DIVISOR);
    }
    if (peerInfo->sendRate < NSTACKX_RETRY_LEAST_SENDRATE_P2P) {
        peerInfo->sendRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
    }
}

static void DecreaseSendRateToRecvRate(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    if (peerInfo->sendRate >= recvFrameRate) {
        peerInfo->sendRate = recvFrameRate;
    }

    if (peerInfo->sendRate < NSTACKX_RETRY_LEAST_SENDRATE_P2P) {
        peerInfo->sendRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
    }
}

static void StepIncreaseSendRate(PeerInfo *peerInfo)
{
    peerInfo->sendRate = (uint16_t)(peerInfo->sendRate * NSTACKX_STEPINC_FACTOR / NSTACKX_NORATE_DIVISOR);
    if (peerInfo->sendRate < NSTACKX_RETRY_LEAST_SENDRATE_P2P) {
        peerInfo->sendRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
    }
}

static void LimitSendRateAlgNoRate(PeerInfo *peerInfo, uint16_t recvFrameRate)
{
    uint32_t limitMaxSendRate = recvFrameRate * NSTACKX_STEPINC_FACTOR / NSTACKX_NORATE_DIVISOR;
    if (peerInfo->sendRate > limitMaxSendRate) {
        peerInfo->sendRate = (uint16_t)limitMaxSendRate;
    }
    if (peerInfo->sendRate < NSTACKX_RETRY_LEAST_SENDRATE_P2P) {
        peerInfo->sendRate = NSTACKX_RETRY_LEAST_SENDRATE_P2P;
    }
}

static void SendRateFsm(PeerInfo *peerInfo, uint32_t recvFrameRate)
{
    uint32_t maxRecvRate = GetMaxRecvRate(peerInfo);
    switch (peerInfo->dFileAlgcStat) {
        case DFILE_INIT_STAT:
            FastIncreaseSendRate(peerInfo, (uint16_t)recvFrameRate);
            break;
        case DFILE_DETECT_STAT:
            StepIncreaseSendRate(peerInfo);
            break;
        case DFILE_STABLE_STAT:
            LimitSendRateAlgNoRate(peerInfo, (uint16_t)maxRecvRate);
            break;
        case DFILE_LOSS_STAT:
            DecreaseSendRateToRecvRate(peerInfo, (uint16_t)recvFrameRate);
            break;
        default:
            break;
    }
    if (peerInfo->sendRate < recvFrameRate) {
        peerInfo->sendRate = (uint16_t)recvFrameRate;
    }
}

static void AdjustClientSendRateAlgNoRate(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    UpdateMaxRetryCount(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    uint32_t recvFrameRate = dDataRetryFeedback->recvFrameRate;
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    AdjustAckInterval(peerInfo);
    if (peerInfo->overIoFlag == 1) { // when backpress over io, enter init stat
        peerInfo->dFileAlgcStat = DFILE_INIT_STAT;
    } else if (peerInfo->maxRetryCountPerSec > peerInfo->maxRetryCountLastSec) { // when loss packets, enter loss stat
        peerInfo->dFileAlgcStat = DFILE_LOSS_STAT;
    } else if ((peerInfo->sendRate > (recvFrameRate * NSTACKX_STEPINC_FACTOR / NSTACKX_NORATE_DIVISOR))
        && (peerInfo->dFileAlgcStat != DFILE_INIT_STAT)) { // when sendrate > 1.2 recvrate, enter stable stat
        peerInfo->dFileAlgcStat = DFILE_STABLE_STAT;
    } else if (peerInfo->dFileAlgcStat != DFILE_INIT_STAT) {
        peerInfo->dFileAlgcStat = DFILE_DETECT_STAT; // when loss packets in decrease trend, into detect stat
    }
    DFILE_LOGI(TAG, "maxRetryCountLastSec %u maxRetryCountPerSec %u recvFrameRate %u sendRate %u Status %u",
        peerInfo->maxRetryCountLastSec, peerInfo->maxRetryCountPerSec,
        recvFrameRate, peerInfo->sendRate, (uint32_t)peerInfo->dFileAlgcStat);
    UpdatePeerInfoStats(peerInfo, dDataRetryFeedback);
    SendRateFsm(peerInfo, recvFrameRate);
}

static void AdjustClientSendRateAlgNoRateV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    UpdateMaxRetryCountV2(peerInfo, dDataRetryFeedback);
    uint32_t elapsTime = GetElapsTime(peerInfo);
    uint32_t recvFrameRate = dDataRetryFeedback->recvFrameRate;
    if (elapsTime < peerInfo->ackInterval) {
        return;
    }
    AdjustAckInterval(peerInfo);
    if (peerInfo->overIoFlag == 1) { // when backpress over io, enter init stat
        peerInfo->dFileAlgcStat = DFILE_INIT_STAT;
    } else if (peerInfo->maxRetryCountPerSec > peerInfo->maxRetryCountLastSec) { // when loss packets, enter loss stat
        peerInfo->dFileAlgcStat = DFILE_LOSS_STAT;
    } else if ((peerInfo->sendRate > (recvFrameRate * NSTACKX_STEPINC_FACTOR / NSTACKX_NORATE_DIVISOR))
        && (peerInfo->dFileAlgcStat != DFILE_INIT_STAT)) { // when sendrate > 1.2 recvrate, enter stable stat
        peerInfo->dFileAlgcStat = DFILE_STABLE_STAT;
    } else if (peerInfo->dFileAlgcStat != DFILE_INIT_STAT) {
        peerInfo->dFileAlgcStat = DFILE_DETECT_STAT; // when loss packets in decrease trend, into detect stat
    }
    DFILE_LOGI(TAG, "maxRetryCountLastSec %u maxRetryCountPerSec %u recvFrameRate %u sendRate %u Status %u",
        peerInfo->maxRetryCountLastSec, peerInfo->maxRetryCountPerSec,
        recvFrameRate, peerInfo->sendRate, (uint32_t)peerInfo->dFileAlgcStat);
    UpdatePeerInfoStatsV2(peerInfo, dDataRetryFeedback);
    SendRateFsm(peerInfo, recvFrameRate);
}

void AdjustClientSendRate(PeerInfo *peerInfo, const DataRetryFeedback *dDataRetryFeedback)
{
    if (peerInfo->mtuInuse == 0) {
        return;
    }
    if (CapsAlgNoRate(peerInfo->session)) {
        AdjustClientSendRateAlgNoRate(peerInfo, dDataRetryFeedback);
        return;
    }
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        AdjustClientSendRateP2p(peerInfo, dDataRetryFeedback);
    } else if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        AdjustClientSendRateWlan(peerInfo, dDataRetryFeedback);
    }
}

void AdjustClientSendRateV2(PeerInfo *peerInfo, const DataRetryFeedbackV2 *dDataRetryFeedback)
{
    if (peerInfo->mtuInuse == 0) {
        return;
    }
    if (CapsAlgNoRate(peerInfo->session)) {
        AdjustClientSendRateAlgNoRateV2(peerInfo, dDataRetryFeedback);
        return;
    }
    if (peerInfo->connType == CONNECT_TYPE_P2P) {
        AdjustClientSendRateP2pV2(peerInfo, dDataRetryFeedback);
    } else if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        AdjustClientSendRateWlanV2(peerInfo, dDataRetryFeedback);
    }
}
