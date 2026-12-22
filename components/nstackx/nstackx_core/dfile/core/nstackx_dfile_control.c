/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include "nstackx_dfile_control.h"
#include "nstackx_dfile_config.h"
#include "securec.h"
#include "nstackx_error.h"
#include "nstackx_dfile_mtp_dpa.h"
#include "nstackx_dfile_log.h"

#define TAG "nStackXDFile"

static void SendSessionFileTransferDoneAckFrame(TransferDoneAckNode *transferDoneAckNode)
{
    PeerInfo *peerInfo = transferDoneAckNode->peerInfo;
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));

    int32_t ret = DFileWriteHandle(transferDoneAckNode->sendBuff, transferDoneAckNode->sendBufferLength, peerInfo);
    if (ret != (int32_t)transferDoneAckNode->sendBufferLength && ret != NSTACKX_EAGAIN) {
        data.errorCode = ret;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &data);
    }
}

void DFileSendTransferDoneAck(DFileSession *session)
{
    if (session->transferDoneAckList.size == 0) {
        return;
    }

    List *pos = NULL;
    List *tmp = NULL;
    TransferDoneAckNode *transferDoneAckNode = NULL;
    if (PthreadMutexLock(&session->transferDoneAckList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    LIST_FOR_EACH_SAFE(pos, tmp, &session->transferDoneAckList.head) {
        transferDoneAckNode = (TransferDoneAckNode *)pos;
        if (transferDoneAckNode == NULL) {
            continue;
        }
        if (transferDoneAckNode->sendNum > 0) {
            SendSessionFileTransferDoneAckFrame(transferDoneAckNode);
            transferDoneAckNode->sendNum--;
        } else {
            ListRemoveNode(&transferDoneAckNode->list);
            free(transferDoneAckNode->sendBuff);
            free(transferDoneAckNode);
            session->transferDoneAckList.size--;
        }
    }
    if (PthreadMutexUnlock(&session->transferDoneAckList.lock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex unlock error");
    }
}

static int32_t UpdatePeerInfoDestinationSendRate(PeerInfo *peerInfo)
{
    uint16_t maxSendRate = 0;
    int32_t ret = GetConngestSendRate(&peerInfo->rxWifiStationInfo, peerInfo->connType,
                                      peerInfo->dataFrameSize, peerInfo->socketIndex, &maxSendRate);
    if (ret == NSTACKX_EOK) {
        DFILE_LOGI(TAG, "maxSendRate %hu peerInfo->sendRate is %hu", maxSendRate, peerInfo->sendRate);
        peerInfo->maxSendRate = maxSendRate;
    } else {
        DFILE_LOGE(TAG, "failed to GetConngestSendRate");
    }
    return ret;
}

static void DFileSendCongestionFrame(PeerInfo *peerInfo, WifiStationInfo wifiStationInfo)
{
    uint8_t buf[NSTACKX_DEFAULT_FRAME_SIZE];
    size_t frameLen = 0;
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));

    /*
     * The congestion-control frame is a new-protocol extension. Old-version peers reject it in
     * DFileSessionHandleFrame (its transId is 0) and, worse, their receiver re-queues the failed
     * frame at the head of the inbound queue, which starves all subsequent frames (e.g. every
     * FILE_HEADER frame) and the transfer never starts. All other send paths already emit this
     * frame only for non-TCP sessions (see DFileSenderControlHandle/DFileReceiverControlHandle),
     * so keep the same rule here.
     */
    if (CapsTcp(peerInfo->session)) {
        DFILE_LOGI(TAG, "tcp session, skip sending congestion frame");
        return;
    }

    wifiStationInfo.rxRate = wifiStationInfo.txRate;

    /* DFX */
    SetCpuUsageInfo(peerInfo->session->sessionId);
    DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(peerInfo->session->sessionId);
    MemoryInfo localMemoryInfo;
    if (dfileDfxTempData != NULL) {
        HandleGetMemoryInfo(&localMemoryInfo);
        dfileDfxTempData->localAvailableRam = CalculateAccumulativeAverage(dfileDfxTempData->localAvailableRam,
            localMemoryInfo.availableRam, dfileDfxTempData->localAvailableRamCount);
        dfileDfxTempData->localAvailableRamCount++;
        dfileDfxTempData->localTotalRam = localMemoryInfo.totalRam;
    }

    EncodeCongestionControlFrame(buf, DFileGetFrameLen(&peerInfo->dstAddr), &frameLen,
        &wifiStationInfo, &localMemoryInfo);
    int32_t ret = DFileWriteHandle(buf, frameLen, peerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        data.errorCode = ret;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &data);
    }
    return;
}

static void CheckSpeedAndBindCore(PeerInfo *peerInfo)
{
    uint32_t localRxRateMB = 0;
    uint32_t localTxRateMB = 0;
    BindType bindType;
    List *pos = NULL;
    PeerInfo *temp = NULL;

    LIST_FOR_EACH(pos, &(peerInfo->session->peerInfoChain)) {
        temp = (PeerInfo *)pos;
        if (!temp->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %u", temp->socketIndex);
            continue;
        }
        localRxRateMB = localRxRateMB + temp->recvCountRateMB;
        localTxRateMB = localTxRateMB + temp->sendCountRateMB;
    }

    if (localTxRateMB > SPEED_BOUNDS || localRxRateMB > SPEED_BOUNDS) {
        bindType = HIGH_SPEED;
    } else {
        bindType = LOW_SPEED;
    }

    if (peerInfo->session->bindType == INIT_STATUS) {
        bindType = HIGH_SPEED;
    }

    if (bindType != peerInfo->session->bindType) {
        BindAllThreadsToTarget8Core(peerInfo->session, HIGH_SPEED);
        peerInfo->session->bindType = bindType;
        DFILE_LOGI(TAG, "bindType changed, new type is %d", bindType);
    }
}

int32_t DFileSenderCalculateSendRate(PeerInfo *peerInfo)
{
    int changeStatus = 0;
    WifiStationInfo txWifiStationInfo;

    CheckSpeedAndBindCore(peerInfo);
    int32_t ret = UpdateWifiStationInfo(peerInfo->localInterfaceName, &txWifiStationInfo,
                                        peerInfo->socketIndex, &changeStatus);
#ifdef NSTACKX_WITH_LITEOS
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "failed to UpdateClientWifiStationInfo");
        return NSTACKX_EFAILED;
    }
#else
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "failed to UpdateClientWifiStationInfo");
        peerInfo->gotWifiRate = 0;
        return NSTACKX_EFAILED;
    } else {
        peerInfo->gotWifiRate = 1;
    }
#endif

    DFileSendCongestionFrame(peerInfo, txWifiStationInfo);
    if ((changeStatus == 0) && (peerInfo->rxWifiStationInfoStatus == 0)) {
        return NSTACKX_EOK;
    }

    peerInfo->rxWifiStationInfoStatus = 0;
    return UpdatePeerInfoDestinationSendRate(peerInfo);
}

static void DFileSenderCongestionControlAdjustSendRate(DFileSession *session)
{
    List *pos = NULL;

    if (ListIsEmpty(&session->dFileTransChain)) {
        return;
    }

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        PeerInfo *peerInfo = (PeerInfo *)pos;
        if (strlen(peerInfo->localInterfaceName) == 0) {
            return;
        }
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        if (DFileSenderCalculateSendRate(peerInfo) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "DFileSender calculate Sendrate failed");
        }
    }

    return;
}

void DFileSenderControlHandle(DFileSession *session)
{
    int32_t periodNum = 0;
    while (!session->closeFlag) {
#ifdef DFILE_ADAPT_MTP
        if (session->useMtpFlag == NSTACKX_TRUE) {
            return;
        }
#endif
        DFileSendTransferDoneAck(session);
        if (periodNum % NSTACKX_CONGESTION_CONTROL_TIMES == 0 && !CapsTcp(session)) {
            DFileSenderCongestionControlAdjustSendRate(session);
        }
        periodNum = (periodNum + 1) % NSTACKX_MAX_CONTROL_TIMES;
        if (usleep(NSTACKX_CONTROL_INTERVAL) != 0) {
            DFILE_LOGE(TAG, "usleep(NSTACKX_CONTROL_INTERVAL) failed %d", errno);
        }
    }
}

void DFileReceiverSendCongestionFrame(PeerInfo *peerInfo)
{
    WifiStationInfo txWifiStationInfo;

    CheckSpeedAndBindCore(peerInfo);
    int32_t ret = UpdateWifiStationInfo(peerInfo->localInterfaceName, &txWifiStationInfo,
                                        peerInfo->socketIndex, NULL);
#ifdef NSTACKX_WITH_LITEOS
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "failed to UpdateClientWifiStationInfo");
        return;
    }
#else
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "failed to UpdateClientWifiStationInfo");
        peerInfo->gotWifiRate = 0;
        return;
    } else {
        peerInfo->gotWifiRate = 1;
    }
#endif

    DFileSendCongestionFrame(peerInfo, txWifiStationInfo);
}

static void DFileReceiverCongestionControlAdjustSendRate(DFileSession *session)
{
    List *pos = NULL;

    if (ListIsEmpty(&session->dFileTransChain)) {
        return;
    }

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        PeerInfo *peerInfo = (PeerInfo *)pos;
        if (strlen(peerInfo->localInterfaceName) == 0) {
            return;
        }
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        DFileReceiverSendCongestionFrame(peerInfo);
    }
    return;
}

void DFileReceiverControlHandle(DFileSession *session)
{
    int32_t periodNum = 0;
    while (!session->closeFlag) {
#ifdef DFILE_ADAPT_MTP
        if (session->useMtpFlag == NSTACKX_TRUE) {
            return;
        }
#endif
        if (periodNum % NSTACKX_CONGESTION_CONTROL_TIMES == 0 && !CapsTcp(session)) {
            DFileReceiverCongestionControlAdjustSendRate(session);
        }
        periodNum = (periodNum + 1) % NSTACKX_MAX_CONTROL_TIMES;
        if (usleep(NSTACKX_CONTROL_INTERVAL) != 0) {
            DFILE_LOGE(TAG, "usleep(NSTACKX_CONTROL_INTERVAL) failed %d", errno);
        }
    }
}

/* update rx wifi info of server endian saved in client endian */
void SetServerWifiStationInfo(PeerInfo *peerInfo, const WifiStationInfo *wifiStationInfo, uint32_t len)
{
    if (wifiStationInfo == NULL) {
        DFILE_LOGE(TAG, "wifiStationInfo is null");
        return;
    } else if (len < sizeof(WifiStationInfo) || CheckWlanNegoRateValid(wifiStationInfo->rxRate) != NSTACKX_EOK ||
               peerInfo->rxWifiStationInfo.rxRate == wifiStationInfo->rxRate) {
        DFILE_LOGE(TAG, "wifiStationInfo len %u recv endian tx rate %u peerInfo rxRate %u",
                   len, wifiStationInfo->rxRate, peerInfo->rxWifiStationInfo.rxRate);
        return;
    }

    DFILE_LOGI(TAG, "new.rxRate %u old.rxRate %u g_rxWifiStationInfoStatus %d",
               wifiStationInfo->rxRate, peerInfo->rxWifiStationInfo.rxRate, peerInfo->rxWifiStationInfoStatus);
    if (memcpy_s(&peerInfo->rxWifiStationInfo, sizeof(peerInfo->rxWifiStationInfo),
        wifiStationInfo, sizeof(WifiStationInfo)) != EOK) {
        return;
    }
    peerInfo->rxWifiStationInfoStatus = 1;
    return;
}

static int32_t CheckDFileOptSpeedLimit(DFileSession *session, const DFileOpt *opt)
{
    if (session->sessionType != DFILE_SESSION_TYPE_CLIENT) {
        DFILE_LOGW(TAG, "dfile server not support speed limit");
        return NSTACKX_NOTSUPPORT;
    }

    if (opt->valLen != sizeof(uint32_t)) {
        DFILE_LOGE(TAG, "invalid len %u", opt->valLen);
        return NSTACKX_EINVAL;
    }

    if ((uint32_t *)(uintptr_t)opt->value == NULL) {
        DFILE_LOGE(TAG, "invalid opt value");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t DFileSetSpeedLimit(DFileSession *session, const DFileOpt *opt)
{
    int32_t ret = CheckDFileOptSpeedLimit(session, opt);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    uint32_t *speedLimit = (uint32_t *)(uintptr_t)opt->value;
    if (*speedLimit == 0) {
        DFILE_LOGE(TAG, "invalid speed limit %u", *speedLimit);
        return NSTACKX_EINVAL;
    }

    session->speedLimit = *speedLimit;
    // dpa limit
#ifdef DFILE_ADAPT_MTP
    if (session->useMtpFlag && session->mtpSession->isDpaEnable && session->mtpSession->localUseDpa) {
        uint32_t dpaSpeedLimit;
        if (session->speedLimit == UINT32_MAX) {
            dpaSpeedLimit = UINT32_MAX;
        } else {
            dpaSpeedLimit = IsMultipathRunning(session->mtpSession) ?
            (session->speedLimit * DFILE_DPA_SPEED_LIMIT_PROPORTION) : session->speedLimit;
        }
        if (UdxDssSetSpeedLimit(session->sessionId, dpaSpeedLimit) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "UdxDssSetSpeedLimit %u failed", dpaSpeedLimit);
        } else {
            DFILE_LOGI(TAG, "UdxDssSetSpeedLimit %u succ", dpaSpeedLimit);
        }
    }
#endif
    DFILE_LOGI(TAG, "session %hu set speed limit %u", session->sessionId, session->speedLimit);
    return NSTACKX_EOK;
}

int32_t DFileGetSpeedLimit(DFileSession *session, DFileOpt *opt)
{
    int32_t ret = CheckDFileOptSpeedLimit(session, opt);
    if (ret != NSTACKX_EOK) {
        return ret;
    }

    uint32_t *speedLimit = (uint32_t *)(uintptr_t)opt->value;
    *speedLimit = session->speedLimit;
    DFILE_LOGI(TAG, "session %hu get speed limit %u", session->sessionId, session->speedLimit);
    return NSTACKX_EOK;
}