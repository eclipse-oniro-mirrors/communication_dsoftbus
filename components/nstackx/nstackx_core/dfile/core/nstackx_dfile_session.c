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

#include "nstackx_dfile_session.h"
#ifndef DFILE_ADAPT_MTP
#define DEFAULT_WAIT_TIME_MS 1000
#endif

#include "nstackx_congestion.h"
#include "nstackx_dfile_config.h"
#include "nstackx_dfile_control.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_frame.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_send.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_epoll.h"
#include "nstackx_error.h"
#include "nstackx_event.h"
#include "nstackx_link_seq.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_file_manager_client.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_mtp.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_dpa.h"
#ifdef MBEDTLS_INCLUDED
#include "nstackx_mbedtls.h"
#else
#include "nstackx_openssl.h"
#endif
#include "nstackx_timer.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXDFile"

#define MULTI_THREADS_SOCKET_WAIT_TIME_MS  1
#define DEFAULT_NEGOTIATE_TIMEOUT          1000
#define TCP_NEGOTIATE_TIMEOUT              10000
#define MAX_SERVER_NEGOTIATE_VALID_TIMEOUT (600 * DEFAULT_NEGOTIATE_TIMEOUT)
#define MAX_NEGOTIATE_TIMEOUT_COUNT        3
#define MAX_UNPROCESSED_READ_EVENT_COUNT   3

typedef struct RstTransferArgs RstTransferArgs;

static void ReadEventHandle(void *arg);
static void ProcessSessionTrans(const DFileSession *session, uint16_t exceptTransId);
void FreeTransFileListInfo(FileListInfo *fileListInfo);
DFileEventFunc g_dfileEventFunc;

int32_t NotifyFilesState(const DFileSession *session, DFileMsgType msgType, const DFileMsg *msg)
{
    // do not support multipath
    if (session->isMultiPath || session->clearPolicy == CLEAR_POLICY_ALL) {
        return NSTACKX_EFAILED;
    }
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        NotifyRecvFilesState(session, msgType, msg);
    } else {
        NotifySendFilesState(session, msgType, msg);
    }
    return NSTACKX_EOK;
}

static void CheckAllFileSuccess(DFileSession *session, DFileMsgType *msgType, const DFileMsg *msg)
{
    // not support multipath
    if (session->isMultiPath || session->isMultiPathMtp) {
        return;
    }
    if (*msgType ==  DFILE_ON_FILE_SEND_SUCCESS) {
        if (msg->fileList.completeFileNum < msg->fileList.fileNum) {
            // Not all the files are sent successfully
            *msgType = DFILE_ON_FILE_SEND_FAIL;
            DFILE_LOGI(TAG, "session %d: not all file send success", session->sessionId);
        }
    }
    if (*msgType == DFILE_ON_FILE_RECEIVE_SUCCESS) {
        if (msg->fileList.completeFileNum < msg->fileList.fileNum) {
            // Not all the files are sent successfully
            *msgType = DFILE_ON_FILE_RECEIVE_FAIL;
            DFILE_LOGI(TAG, "session %d: not all file receive success", session->sessionId);
        }
    }
}

void NotifyMsgRecver(DFileSession *session, DFileMsgType msgType, const DFileMsg *msg)
{
    if (session == NULL) {
        DFILE_LOGI(TAG, "session is NULL");
        return;
    }

    if (session->msgReceiver == NULL) {
        DFILE_LOGI(TAG, "msgReceiver is NULL");
        return;
    }
    // if some of files fail and are ignored, change msgType to fail
    CheckAllFileSuccess(session, &msgType, msg);
#ifndef NSTACKX_WITH_LITEOS
    DFILE_LOGI(TAG, "notify session %u msgType %d errcode:%d", session->sessionId, msgType, msg->errorCode);
#endif
    if (msgType == DFILE_ON_CONNECT_FAIL || msgType == DFILE_ON_FILE_RECEIVE_FAIL ||
        msgType == DFILE_ON_FILE_SEND_FAIL || msgType == DFILE_ON_FATAL_ERROR ||
        msgType == DFILE_ON_FILE_RECEIVE_SUCCESS || msgType == DFILE_ON_FILE_SEND_SUCCESS) {
        if (CapsMemLog(session)) {
            FlushMemLog();
            CloseMemLog();
        }
        if (msgType == DFILE_ON_FILE_SEND_SUCCESS || msgType == DFILE_ON_FILE_RECEIVE_SUCCESS) {
            if (NotifyFilesState(session, msgType, msg) != NSTACKX_EOK) {
                session->msgReceiver(session->sessionId, msgType, msg);
            }
            return;
        }
        if (msgType == DFILE_ON_FILE_SEND_FAIL || msgType == DFILE_ON_FATAL_ERROR ||
            msgType == DFILE_ON_FILE_RECEIVE_FAIL) {
            if (NotifyFilesState(session, msgType, msg) != NSTACKX_EOK) {
                if (CapsResumableTrans(session)) {
                    NotifyIncompleteRecvFiles(session, msgType, msg);
                } else {
                    session->msgReceiver(session->sessionId, msgType, msg);
                }
            }
            return;
        }
    }
    session->msgReceiver(session->sessionId, msgType, msg);
}

void CalculateSessionTransferRatePrepare(DFileSession *session)
{
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && (!ListIsEmpty(&session->pendingFileLists)
        || !ListIsEmpty(&session->smallFileLists))) {
        return;
    }
#else
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && !ListIsEmpty(&session->pendingFileLists)) {
        return;
    }
#endif
    if (!ListIsEmpty(&session->dFileTransChain)) {
        return;
    }
    DFILE_LOGI(TAG, "begin to calculate transfer rate");
    session->bytesTransferred = 0;
    session->transCount = 0;
    ClockGetTime(CLOCK_MONOTONIC, &session->startTs);
#ifdef DFILE_ADAPT_MTP
    session->startCpu = GetCpuCount();
#endif
    /* DFX */
    SetTransferStartTime(session->sessionId);
}

#ifdef NSTACKX_SMALL_FILE_SUPPORT
static int32_t SendSmallList(DFileSession *session)
{
    FileListInfo *fileListInfo = NULL;
    DFileMsg data;
    if (session->fileListProcessingCnt > 0 || session->fileListPendingCnt == 0) {
        while (!ListIsEmpty(&session->smallFileLists)) {
            fileListInfo = (FileListInfo *)ListPopFront(&session->smallFileLists);
            session->smallListPendingCnt--;
            if (fileListInfo == NULL) {
                continue;
            }
            int32_t ret = DFileStartTrans(session, fileListInfo);
            if (ret == NSTACKX_EOK) {
                FreeTransFileListInfo(fileListInfo);
                return NSTACKX_TRUE;
            }
            DFILE_LOGE(TAG, "DFileStartTrans fail, error: %d", ret);
            (void)memset_s(&data, sizeof(data), 0, sizeof(data));
            data.errorCode = ret;
            data.fileList.files = (const char **)fileListInfo->files;
            data.fileList.fileNum = fileListInfo->fileNum;
            data.fileList.userData = fileListInfo->userData;
            NotifyMsgRecver(session, DFILE_ON_FILE_SEND_FAIL, &data);
            DestroyFileListInfo(fileListInfo);
        }
    }
    return NSTACKX_FALSE;
}
#endif

static void SendPendingList(DFileSession *session)
{
    FileListInfo *fileListInfo = NULL;
    DFileMsg data;
    while (!ListIsEmpty(&session->pendingFileLists)) {
        fileListInfo = (FileListInfo *)ListPopFront(&session->pendingFileLists);
        session->fileListPendingCnt--;
        if (fileListInfo == NULL) {
            continue;
        }
        int32_t ret = DFileStartTrans(session, fileListInfo);
        if (ret == NSTACKX_EOK) {
            FreeTransFileListInfo(fileListInfo);
            break;
        }
        DFILE_LOGE(TAG, "DFileStartTrans fail, error: %d", ret);
        (void)memset_s(&data, sizeof(data), 0, sizeof(data));
        data.errorCode = ret;
        data.fileList.files = (const char **)fileListInfo->files;
        data.fileList.fileNum = fileListInfo->fileNum;
        data.fileList.userData = fileListInfo->userData;
        NotifyMsgRecver(session, DFILE_ON_FILE_SEND_FAIL, &data);
        DestroyFileListInfo(fileListInfo);
    }
}

static void SendSmallAndPendingList(DFileSession *session)
{
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    DFILE_LOGI(TAG, "fileListPendingCnt %u fileListProcessingCnt %u smallListPendingCnt %u smallListProcessingCnt %u",
        session->fileListPendingCnt, session->fileListProcessingCnt, session->smallListPendingCnt,
        session->smallListProcessingCnt);
    if (SendSmallList(session) != NSTACKX_TRUE) {
        SendPendingList(session);
    }
#else
    DFILE_LOGI(TAG, "fileListPendingCnt %u fileListProcessingCnt %u",
        session->fileListPendingCnt, session->fileListProcessingCnt);
    SendPendingList(session);
#endif
}

static void UpdateMsgProcessInfo(const DFileSession *session, struct DFileTrans *dFileTrans,
                                 DFileTransMsgType msgType, DFileTransMsg *msg)
{
    uint64_t totalBytes = 0;
    uint64_t bytesTrans = 0;
    if (session == NULL || dFileTrans == NULL || msg == NULL ||
        (msgType != DFILE_TRANS_MSG_FILE_RECEIVED && msgType != DFILE_TRANS_MSG_FILE_RECEIVE_FAIL &&
        msgType != DFILE_TRANS_MSG_FILE_SEND_FAIL && msgType != DFILE_TRANS_MSG_FILE_SENT)) {
        return;
    }

    msg->transferUpdate.transId = dFileTrans->transId;

    if (msgType == DFILE_TRANS_MSG_FILE_RECEIVED ||  msgType == DFILE_TRANS_MSG_FILE_SENT) {
        totalBytes = DFileTransGetTotalBytes(dFileTrans);
        if (totalBytes >= 0) {
            bytesTrans = totalBytes;
            goto L_END;
        }
    }

    if (FileManagerGetTransUpdateInfo(session->fileManager, dFileTrans->transId, &totalBytes, &bytesTrans) !=
        NSTACKX_EOK) {
        return;
    }

L_END:
    msg->transferUpdate.totalBytes = totalBytes;
    msg->transferUpdate.bytesTransferred = bytesTrans;
    msg->transferUpdate.mcastBytesTransferred = dFileTrans->transMsg.transferUpdate.mcastBytesTransferred;
    if (msgType == DFILE_TRANS_MSG_FILE_SENT && dFileTrans->mcastPeriodTime) {
        msg->mcastRate = 1.0 * msg->transferUpdate.mcastBytesTransferred / DFILE_MEGABYTES * MSEC_TICKS_PER_SEC
            / dFileTrans->mcastPeriodTime;
    }

    if (msgType == DFILE_TRANS_MSG_FILE_RECEIVED || msgType == DFILE_TRANS_MSG_FILE_SENT) {
        if (dFileTrans->fileList->vtransFlag) {
            msg->fileList.transId = dFileTrans->fileList->vtransRealTransId;
            msg->transferUpdate.transId = dFileTrans->fileList->vtransRealTransId;
            GetVtransTotalProgress(dFileTrans, msg, msg);
        }
        DFileCopyTransMsg(dFileTrans, msg);
        DFileNotifyTransProgressHandle((void *)dFileTrans);
    }
}

static void WakeSendThread(DFileSession *session, uint8_t isSender, uint8_t socketIndex)
{
    if (CapsMpLinkSeq(session)) {
        for (int i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
            SemPost(&session->outboundQueueWait[i]);
        }
    } else {
        SemPost(&session->outboundQueueWait[socketIndex]);
    }
    if (isSender && session->clientSendThreadNum > 1) {
        for (uint16_t i = 0; i < session->clientSendThreadNum - 1; i++) {
            SemPost(&session->sendThreadPara[i].sendWait);
        }
    }
}

static void CalculateSessionTransferRate(DFileSession *session, uint64_t totalBytes, DFileTransMsgType msgType)
{
    if (msgType != DFILE_TRANS_MSG_FILE_SENT && msgType != DFILE_TRANS_MSG_END) {
        return;
    }
    if (totalBytes <= UINT64_MAX - session->bytesTransferred) {
        session->bytesTransferred += totalBytes;
    } else {
        session->bytesTransferred = UINT64_MAX;
    }
    session->transCount++;
    if (!ListIsEmpty(&session->dFileTransChain)) {
        return;
    }
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && (!ListIsEmpty(&session->pendingFileLists)
        || !ListIsEmpty(&session->smallFileLists))) {
        return;
    }
#else
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && !ListIsEmpty(&session->pendingFileLists)) {
        return;
    }
#endif
    struct timespec endTs;
    ClockGetTime(CLOCK_MONOTONIC, &endTs);

    uint32_t spendTime = GetTimeDiffMs(&endTs, &session->startTs);
    if (spendTime == 0) {
        return;
    }
    const double rate = 1.0 * session->bytesTransferred / DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / spendTime;
#ifdef DFILE_ADAPT_MTP
    uint64_t endCpu = GetCpuCount();
    DFILE_LOGW(TAG, "Total %u trans, %llu bytes, used %u ms. rate %.2f MB/s, maxRate %u MB/s, cpu cost:%lu",
        session->transCount, session->bytesTransferred, spendTime, rate, session->maxRate, endCpu - session->startCpu);
#else
    DFILE_LOGW(TAG, "Total %u trans, %llu bytes, used %u ms. rate %.2f MB/s",
               session->transCount, session->bytesTransferred, spendTime, rate);
#endif
    /* DFX */
    SetTransferDoneInfo(session->sessionId, session->bytesTransferred, session->totalRecvFileNum);

    DFileMsg msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    msgData.rate = (uint32_t)rate;
    NotifyMsgRecver(session, DFILE_ON_SESSION_TRANSFER_RATE, &msgData);

    TransferCompleteEvent(rate);
}

void StartPendingTrans(DFileSession *session, uint8_t smallFlag)
{
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        if (smallFlag == NSTACKX_TRUE && session->smallListProcessingCnt > 0) {
            session->smallListProcessingCnt--;
        } else if (session->fileListProcessingCnt > 0) {
            session->fileListProcessingCnt--;
        }
        SendSmallAndPendingList(session);
    }
}

#ifdef DFILE_ADAPT_MTP
static void calculateCurTransRate(struct DFileTrans *dFileTrans, uint64_t totalBytes, DFileTransMsgType msgType)
{
    if (msgType != DFILE_TRANS_MSG_FILE_SENT && msgType != DFILE_TRANS_MSG_END) {
        return;
    }

    struct timespec endTs;
    ClockGetTime(CLOCK_MONOTONIC, &endTs);

    uint32_t spendTime = GetTimeDiffMs(&endTs, &dFileTrans->transStartTs);
    if (spendTime == 0) {
        return;
    }
    const double rate = 1.0 * totalBytes / DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / spendTime;
    uint64_t endCpu = GetCpuCount();
    DFILE_LOGI(TAG, "trans id %d, %llu bytes, used %u ms. rate %.2f MB/s, cpu cost: %lu",
        dFileTrans->transId, totalBytes, spendTime, rate, endCpu - dFileTrans->startCpu);
}
#endif

static void CheckTransDone(DFileSession *session, struct DFileTrans *dFileTrans, DFileTransMsgType msgType)
{
    if (msgType == DFILE_TRANS_MSG_FILE_RECEIVE_FAIL || msgType == DFILE_TRANS_MSG_FILE_SENT ||
        msgType == DFILE_TRANS_MSG_FILE_SEND_FAIL || msgType == DFILE_TRANS_MSG_END) {
        uint8_t flag = dFileTrans->fileList->smallFlag;
        if (SetTransIdState(session, dFileTrans->transId, STATE_TRANS_DONE) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "set trans id state fail");
        }
        if (((PeerInfo *)dFileTrans->context)->currentTransCount > 0) {
            ((PeerInfo *)dFileTrans->context)->currentTransCount--;
        }
        ListRemoveNode(&dFileTrans->list);
        uint64_t totalBytes = DFileTransGetTotalBytes(dFileTrans);
#ifdef DFILE_ADAPT_MTP
        calculateCurTransRate(dFileTrans, totalBytes, msgType);
#endif
        DFileTransDestroy(dFileTrans, NSTACKX_FALSE);
        if (!CapsTcpNoRtt(session) || session->isMultiPath) {
            StartPendingTrans(session, flag);
        }
        CalculateSessionTransferRate(session, totalBytes, msgType);
    }
}

static void DTransMsgReceiver(struct DFileTrans *dFileTrans, DFileTransMsgType msgType,
                              DFileTransMsg *msg)
{
    PeerInfo *peerInfo = dFileTrans->context;
    DFileSession *session = peerInfo->session;

    UpdateMsgProcessInfo(session, dFileTrans, msgType, msg);

    if (dFileTrans->fileList->vtransFlag &&
        (msgType == DFILE_TRANS_MSG_FILE_LIST_RECEIVED || msgType == DFILE_TRANS_MSG_FILE_RECEIVED ||
        msgType == DFILE_TRANS_MSG_FILE_RECEIVE_FAIL || msgType == DFILE_TRANS_MSG_FILE_SENT ||
        msgType == DFILE_TRANS_MSG_FILE_SEND_FAIL || msgType == DFILE_TRANS_MSG_IN_PROGRESS)) {
        VtransNotifyMsg(dFileTrans, msgType, msg);
    } else {
        switch (msgType) {
            case DFILE_TRANS_MSG_FILE_SEND_DATA:
                WakeSendThread(session, dFileTrans->isSender, peerInfo->socketIndex);
                break;
            case DFILE_TRANS_MSG_FILE_LIST_RECEIVED:
                NotifyMsgRecver(session, DFILE_ON_FILE_LIST_RECEIVED, msg);
                break;
            case DFILE_TRANS_MSG_FILE_RECEIVED: /* Receiver receive all the file data */
                NotifyMsgRecver(session, DFILE_ON_FILE_RECEIVE_SUCCESS, msg);
                break;
            case DFILE_TRANS_MSG_FILE_RECEIVED_TO_FAIL:
            case DFILE_TRANS_MSG_FILE_RECEIVE_FAIL:
                NotifyMsgRecver(session, DFILE_ON_FILE_RECEIVE_FAIL, msg);
                break;
            case DFILE_TRANS_MSG_FILE_SENT: /* Sender send TRANSFER DONE ACK frame and come to end */
                NotifySessionProgress(session);
                NotifyMsgRecver(session, DFILE_ON_FILE_SEND_SUCCESS, msg);
                break;
            case DFILE_TRANS_MSG_FILE_SEND_FAIL:
                NotifyMsgRecver(session, DFILE_ON_FILE_SEND_FAIL, msg);
                break;
            case DFILE_TRANS_MSG_IN_PROGRESS:
                DFileCopyTransMsg(dFileTrans, msg);
                break;
            case DFILE_TRANS_MSG_FILE_SEND_ACK:
                ProcessSessionTrans(session, dFileTrans->transId);
                break;
            default:
                break;
        }
    }
    CheckTransDone(session, dFileTrans, msgType);
}

static void ClientSettingTimeoutHandle(void *data)
{
    PeerInfo *peerInfo = data;
    uint8_t cnt = 0;
    DFileMsg msgData;
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "peerinfo is null");
        return;
    }
    if (peerInfo->session == NULL) {
        DFILE_LOGE(TAG, "session is null");
        return;
    }
    if (peerInfo->session->closeFlag) {
        DFILE_LOGE(TAG, "session closed");
        return;
    }
    if (peerInfo->state == SETTING_NEGOTIATED) {
        return;
    }
    cnt = peerInfo->settingTimeoutCnt++;

    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    if (CapsTcp(peerInfo->session) || cnt >= MAX_NEGOTIATE_TIMEOUT_COUNT) {
        DFILE_LOGI(TAG, "DFileClient negotiation timeout, falied to build connection");
        TimerDelete(peerInfo->settingTimer);
        peerInfo->settingTimer = NULL;
        peerInfo->settingTimeoutCnt = 0;
        msgData.errorCode = NSTACKX_ENETDOWN;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &msgData);
    } else {
        DFILE_LOGI(TAG, "Client negotiation timeout %u times", peerInfo->settingTimeoutCnt);
        DFileSessionSendSetting(peerInfo);
        uint32_t timeout = DEFAULT_NEGOTIATE_TIMEOUT + peerInfo->settingTimeoutCnt * DEFAULT_NEGOTIATE_TIMEOUT;
        if (TimerSetTimeout(peerInfo->settingTimer, timeout, NSTACKX_FALSE) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Client restarting timer failed");
            msgData.errorCode = NSTACKX_EFAILED;
            NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &msgData);
        }
    }
}

DFileTrans *SearchDFileTransNode(List *dFileTransChain, uint16_t transId)
{
    List *pos = NULL;
    DFileTrans *trans = NULL;

    if (dFileTransChain == NULL || transId == 0) {
        return NULL;
    }

    LIST_FOR_EACH(pos, dFileTransChain)
    {
        trans = (DFileTrans *)pos;
        if (trans->transId == transId) {
            return trans;
        }
    }
    return NULL;
}

PeerInfo *SearchPeerInfoNode(const DFileSession *session, const struct sockaddr_in *peerAddr)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        if (peerInfo->dstAddr.sin_family != peerAddr->sin_family ||
            peerInfo->session->sessionId != session->sessionId) {
            continue;
        }
        bool isIp4 = peerAddr->sin_family == AF_INET;
        if (isIp4) {
            if (memcmp(&peerInfo->dstAddr, peerAddr, sizeof(struct sockaddr_in)) == 0) {
                return peerInfo;
            }
        } else {
            const struct sockaddr_in6 *a = (const struct sockaddr_in6 *)&peerInfo->dstAddr;
            const struct sockaddr_in6 *b = (const struct sockaddr_in6 *)peerAddr;
            if ((a->sin6_port == b->sin6_port) && (memcmp(&a->sin6_addr, &b->sin6_addr, sizeof(b->sin6_addr)) == 0)) {
                return peerInfo;
            }
        }
    }
    return NULL;
}

PeerInfo *SearchMpPeerInfoByIndex(const DFileSession *session, uint8_t socketIndex)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;

    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (peerInfo->session->sessionId != session->sessionId || peerInfo->socketIndex != socketIndex) {
            continue;
        }
        return peerInfo;
    }
    return NULL;
}

void InitSettingFrame(const PeerInfo *peerInfo, SettingFrame *settingFramePara, uint8_t socketIndex)
{
    settingFramePara->connType = peerInfo->connType;
    settingFramePara->mtu = peerInfo->localMtu;
    settingFramePara->capability = peerInfo->session->capability & NSTACKX_CAPS_LINK_SEQUENCE;
    settingFramePara->capability |= peerInfo->session->capability & NSTACKX_CAPS_NO_RTT;
    if (peerInfo->session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        settingFramePara->capability |= peerInfo->session->capability & NSTACKX_CAPS_ALG_NORATE;
    }
    settingFramePara->capability |= peerInfo->session->capability & NSTACKX_CAPS_RESUMABLE_TRANS;
    settingFramePara->capability |= peerInfo->session->capability & NSTACKX_CAPS_DPA;
    if (peerInfo->session->isMultiPath) {
        settingFramePara->capability |= NSTACKX_CAPS_MULTIPATH;
    }
    if (peerInfo->session->isMultiPathMtp) {
        settingFramePara->capability |= NSTACKX_CAPS_MULTIPATH_MTP;
    }
    settingFramePara->capsCheck = NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK;
#if defined(NSTACKX_DEVICE_L2)
    settingFramePara->capsCheck |= NSTACKX_INTERNAL_CAPS_DEVICE_L2;
#endif
    settingFramePara->capsCheck |= NSTACKX_INTERNAL_CAPS_CRC_CHECK;
    settingFramePara->capsCheck |= peerInfo->session->internalCaps & NSTACKX_INTERNAL_CAPS_EMPTY_DIR;
    settingFramePara->capsCheck |= peerInfo->session->internalCaps & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY;
    settingFramePara->capsCheck |= peerInfo->session->internalCaps & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG;
    settingFramePara->capsCheck |= peerInfo->session->internalCaps & NSTACKX_INTERNAL_CAPS_DPA;
    settingFramePara->capsCheck |= peerInfo->session->internalCaps & NSTACKX_INTERNAL_CAPS_MULTIPATH_MTPV2;

    if (CapsTcp(peerInfo->session)) {
        settingFramePara->dataFrameSize = peerInfo->session->maxFrameSize;
    } else {
        if (peerInfo->session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
#if defined(BUILD_FOR_WINDOWS)
            settingFramePara->dataFrameSize = settingFramePara->mtu * NSTACKX_SIZE_TRIPLE;
#else
            settingFramePara->dataFrameSize = settingFramePara->mtu;
#endif
        } else {
            settingFramePara->dataFrameSize = peerInfo->peerFrameSize;
        }
    }
#ifdef DFILE_ADAPT_MTP
    settingFramePara->isSupportMtp = peerInfo->session->isSupportMtp;
    if (peerInfo->session->isSupportMtp == NSTACKX_TRUE && peerInfo->session->mtpSocket[socketIndex] != NULL) {
        settingFramePara->mtpPort = peerInfo->session->mtpSocket[socketIndex]->srcAddr.port;
    }
    settingFramePara->mtpCapability = peerInfo->session->mtpCapability;
    settingFramePara->hasDpa = peerInfo->session->hasDpa;
    if (peerInfo->session->isUseDpa && peerInfo->session->useMtpFlag &&
        peerInfo->session->linkType[socketIndex] == DFILE_LINK_WIRELESS &&
        peerInfo->session->mtpSession->dpaCtx != NULL) {
        settingFramePara->dpaPort = peerInfo->session->mtpSession->dpaCtx->dpaPort;
    }
#else
    (void)socketIndex;
#endif
    settingFramePara->headerEnc = peerInfo->session->localUseHeaderEnc;
    if (peerInfo->session->fileManager->keyLen) {
        DFileGetCipherCaps(peerInfo->session, settingFramePara);
    }
}

void EnableSettingTimer(PeerInfo *peerInfo, DFileMsg* data)
{
    uint32_t timeout = CapsTcp(peerInfo->session) ? TCP_NEGOTIATE_TIMEOUT : DEFAULT_NEGOTIATE_TIMEOUT;

    if (peerInfo->session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        peerInfo->settingTimer = TimerStart(peerInfo->session->epollfd, timeout,
                                            NSTACKX_FALSE, ClientSettingTimeoutHandle, peerInfo);
        if (peerInfo->settingTimer == NULL) {
            DFILE_LOGE(TAG, "setting timmer creat fail");
            data->errorCode = NSTACKX_EFAILED;
            NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, data);
        }
    }
}

int32_t DFileSessionSendRstFrame(PeerInfo *peerInfo, RstFramePara* rstFramePara)
{
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = peerInfo->session->plaintBuff;
    uint8_t *sendBuff = peerInfo->session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen = CapsEncryptCtrlMsg(peerInfo->session) ?
        (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(peerInfo->session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;
    size_t frameLen = 0;
    EncodeRstFrame(encodeBuff, encodeLen, &frameLen, rstFramePara);
    if (CapsEncryptCtrlMsg(peerInfo->session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, peerInfo->session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, peerInfo);
    return ret == (int32_t)frameLen ? NSTACKX_EOK : NSTACKX_EFAILED;
}

void DFileSessionSendSetting(PeerInfo *peerInfo)
{
    uint8_t buf[NSTACKX_DEFAULT_FRAME_SIZE];
    size_t frameLen = 0;
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    SettingFrame settingFramePara;
    (void)memset_s(&settingFramePara, sizeof(settingFramePara), 0, sizeof(settingFramePara));

    InitSettingFrame(peerInfo, &settingFramePara, 0);
    EncodeSettingFrame(buf, DFileGetFrameLen(&peerInfo->dstAddr), &frameLen, &settingFramePara);
#ifdef ABM_SWITCH
    SettingFrame *frame = (SettingFrame *)buf;
    AddAbmCapability(frame, peerInfo->session->abmSwitchStatus, peerInfo->localMtu);
#endif

    if (peerInfo->settingTimer == NULL) {
        EnableSettingTimer(peerInfo, &data);
    }
    int32_t ret = DFileWriteHandle(buf, frameLen, peerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        data.errorCode = ret;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &data);
        return;
    }
}

int32_t DFileSessionSendOption(PeerInfo *peerInfo, const DFileOpt *opt)
{
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = peerInfo->session->plaintBuff;
    uint8_t *sendBuff = peerInfo->session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen = CapsEncryptCtrlMsg(peerInfo->session) ?
        (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(peerInfo->session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;
    size_t frameLen = 0;
    EncodeSessionOptFrame(encodeBuff, encodeLen, &frameLen, opt);
    if (CapsEncryptCtrlMsg(peerInfo->session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, peerInfo->session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, peerInfo);
    return ret == (int32_t)frameLen ? NSTACKX_EOK : NSTACKX_EFAILED;
}

static void SetDFileSessionConfig(DFileSession *session, DFileConfig *dFileConfig, uint16_t connType,
    PeerInfo *peerInfo)
{
    peerInfo->maxSendRate = dFileConfig->sendRate;
    (void)memset_s(peerInfo->integralLossRate, INTEGRAL_TIME * sizeof(double), 0, INTEGRAL_TIME * sizeof(double));
    peerInfo->fastStartCounter = 0;
    ClockGetTime(CLOCK_MONOTONIC, &peerInfo->measureBefore);
    peerInfo->dataFrameSize = dFileConfig->dataFrameSize;
    if (connType == CONNECT_TYPE_WLAN) {
        peerInfo->sendRate = dFileConfig->sendRate / NSTACKX_WLAN_INIT_SPEED_DIVISOR;
    } else {
        peerInfo->sendRate = dFileConfig->sendRate / NSTACKX_P2P_INIT_SPEED_DIVISOR;
    }

    if (!CapsAlgNoRate(session)) {
        if (DFileSenderCalculateSendRate(peerInfo) == NSTACKX_EOK) {
            // Use latest maxSendRate to init sendRate
            peerInfo->sendRate = peerInfo->maxSendRate / 2; /* divided by 2 means using the average of max sendrate */
        }
#ifndef NSTACKX_WITH_LITEOS
        if ((!peerInfo->gotWifiRate) && (connType == CONNECT_TYPE_WLAN)) {
            peerInfo->sendRate = (uint16_t)(NSTACKX_WLAN_INIT_RATE / MSEC_TICKS_PER_SEC * DATA_FRAME_SEND_INTERVAL_MS
            / dFileConfig->dataFrameSize + NSTACKX_WLAN_COMPENSATION_RATE);
        }
#endif
        if (peerInfo->sendRate < NSTACKX_MIN_SENDRATE) {
            peerInfo->sendRate = NSTACKX_MIN_SENDRATE;
        }
    }

    if (FileManagerSetMaxFrameLength(session, session->fileManager, peerInfo->dataFrameSize) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "failed to set max frame length");
    }

    DFILE_LOGI(TAG, "connType is %u set sendrate is %u maxSendRate is %u peerInfo->dataFrameSize is %u",
               connType, peerInfo->sendRate, peerInfo->maxSendRate, peerInfo->dataFrameSize);
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        if (FileManagerSetRecvParaWithConnType(session->fileManager, connType) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "failed to set recv para");
        }
    }
}

static void DFileSessionSetPeerInfo(PeerInfo *peerInfo, SettingState state, SettingFrame *settingFrame)
{
    peerInfo->state = state;
    peerInfo->mtu = settingFrame->mtu;
    peerInfo->connType = settingFrame->connType;
    uint16_t localMtu = peerInfo->localMtu;
    peerInfo->mtuInuse = (localMtu < peerInfo->mtu) ? localMtu : peerInfo->mtu;
    peerInfo->remoteSessionId = settingFrame->header.sessionId;
    peerInfo->peerFrameSize = settingFrame->dataFrameSize;
#ifdef DFILE_ADAPT_MTP
    peerInfo->isSupportMtp = settingFrame->isSupportMtp;
    peerInfo->mtpPort = settingFrame->mtpPort;
    peerInfo->dpaPort = settingFrame->dpaPort;
    DFILE_LOGI(TAG, "mtu is %hu mtuInuse is %hu, port: %u, dpa port: %u",
        peerInfo->mtu, peerInfo->mtuInuse, peerInfo->mtpPort, peerInfo->dpaPort);
#endif
}

static void ClientHandleSettingCaps(const SettingFrame *hostSettingFrame, DFileSession *session)
{
    if (hostSettingFrame->capability & NSTACKX_CAPS_LINK_SEQUENCE) {
        DFILE_LOGI(TAG, "server replies support Link Sequence");
    } else {
        DFILE_LOGI(TAG, "server replies using normal ACK");
        session->capability &= ~NSTACKX_CAPS_LINK_SEQUENCE;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_NO_RTT) {
        DFILE_LOGI(TAG, "server replies use No Rtt");
    } else {
        DFILE_LOGI(TAG, "server replies use Normal Rtt");
        session->capability &= ~NSTACKX_CAPS_NO_RTT;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_DPA) {
        DFILE_LOGI(TAG, "server replies use dpa");
    } else {
        DFILE_LOGI(TAG, "server replies no dpa");
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_RESUMABLE_TRANS) {
        DFILE_LOGI(TAG, "server replies use resumable");
    } else {
        DFILE_LOGI(TAG, "server replies no use resumable");
        session->capability &= ~NSTACKX_CAPS_RESUMABLE_TRANS;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_ALG_NORATE) {
        session->capability |= NSTACKX_CAPS_ALG_NORATE; // client can enable norate alg by both server and itself
        DFILE_LOGI(TAG, "server replies use NoRate algorithm");
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_CLEAR_POLICY;
        DFILE_LOGI(TAG, "server support clear policy");
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG;
        DFILE_LOGI(TAG, "server support encrypt ctrl msg");
    }

    if (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_CRC_CHECK) {
        DFILE_LOGI(TAG, "server support crc check");
    } else {
        DFILE_LOGI(TAG, "server do not support crc check");
        session->capsCheck &= ~NSTACKX_INTERNAL_CAPS_CRC_CHECK;
    }

    if (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_DEVICE_L2) {
        DFILE_LOGI(TAG, "server device is L2");
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_DEVICE_L2;
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_EMPTY_DIR) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_EMPTY_DIR)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_EMPTY_DIR;
        DFILE_LOGI(TAG, "server support empty dir");
    }

    DFILE_LOGI(TAG, "handle server setting, current caps gso:%d link_sequence:%d tcp:%d norw:%d memlog:%d AlgNoRate:%d"
               " resumable:%d noRtt:%d crcCheck:%d clearPolicy:%d encryptCtrlMsg:%d dpa:%d",
               CapsGSO(session), CapsLinkSeq(session), CapsTcp(session), CapsNoRW(session), CapsMemLog(session),
               CapsAlgNoRate(session), CapsResumableTrans(session), CapsNoRtt(session), CapsCrcCheck(session),
               CapsClearPolicy(session), CapsEncryptCtrlMsg(session), CapsSoftDpa(session));
}

#ifdef ABM_SWITCH
static void UpdateAbmSwitchStatus(const SettingFrame *settingFrame, uint8_t socketIndex, DFileSession *session)
{
    uint32_t remoteAbmCapability = ABM_SWITCH_OFF;
    uint32_t localAbmCapability = session->abmSwitchStatus;
    if (settingFrame->dFileVersion >= NSTACKX_DFILE_ABM_MIN_VERSION) {
        remoteAbmCapability = settingFrame->abmCapability;
        session->abmSwitchStatus = remoteAbmCapability & localAbmCapability;
    } else {
        session->abmSwitchStatus = ABM_SWITCH_OFF;
    }

    int32_t sockSendBufLen = (session->abmSwitchStatus == ABM_SWITCH_ON) ? SOCKET_SEND_BUFFER_ABM : SOCKET_SEND_BUFFER;
    if (setsockopt(session->socket[socketIndex]->sockfd, SOL_SOCKET, SO_SNDBUF, (void *)&sockSendBufLen,
        sizeof(sockSendBufLen)) != 0) {
        LOGE(TAG, "set sender socket send buffer size failed");
    }

    int32_t sockRecvBufLen = (session->abmSwitchStatus == ABM_SWITCH_ON) ? SOCKET_RECV_BUFFER_ABM : SOCKET_RECV_BUFFER;
    if (setsockopt(session->socket[socketIndex]->sockfd, SOL_SOCKET, SO_RCVBUF, (void *)&sockRecvBufLen,
        sizeof(sockRecvBufLen)) != 0) {
        LOGE(TAG, "set receiver socket recv buffer size failed");
    }

    LOGI(TAG, "abmSwitchStatus is %d, sockSendBufLen is %d, sockRecvBufLen is %d, socketIndex is %u",
        session->abmSwitchStatus, sockSendBufLen, sockRecvBufLen, socketIndex);

    SetAbmSwitchStatus(session->abmSwitchStatus);
    if (session->abmSwitchStatus == ABM_SWITCH_ON) {
        session->capability &= ~NSTACKX_CAPS_UDP_GSO;
    }
    if (localAbmCapability == ABM_SWITCH_ON && remoteAbmCapability == ABM_SWITCH_OFF) {
        DFileMsg data;
        (void)memset_s(&data, sizeof(data), 0, sizeof(data));
        NotifyMsgRecver(session, DFILE_ON_RECOVER_KERNEL_PARA, &data);
    }
    DFILE_LOGI(TAG, "ABM_SWITCH, remoteAbmCapability: %u, localAbmCapability: %u, finalSwitchStatus: %u",
        remoteAbmCapability, localAbmCapability, session->abmSwitchStatus);
    SetDfxAbmSwitchStatus(session->sessionId, session->abmSwitchStatus);
}
#endif

static void DFileSessionSetAllTransMtu(DFileSession *session, PeerInfo *peerInfo)
{
    List *pos = NULL;
    LIST_FOR_EACH(pos, &session->dFileTransChain) {
        DFileTrans *trans = (DFileTrans *)pos;
        if (session->isMultiPath && !CapsLinkSeq(session)) {
            if (ClientGetPeerInfoByTransId(trans->transId, session) != peerInfo) {
                continue;
            }
        }
        if (DFileTransSetMtu(trans, peerInfo->mtuInuse) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "set trans mtu failed");
        }
    }
}

static void UpdateDFileSessionHeaderEnc(DFileSession *session, uint8_t remoteUseHeaderEnc)
{
    if (session->settingUseHeaderEnc == NSTACKX_TRUE) {
        DFILE_LOGE(TAG, "useHeaderEnc %u/%u/%u has set but remote request to update %u",
            session->localUseHeaderEnc, session->remoteUseHeaderEnc, session->settingUseHeaderEnc, remoteUseHeaderEnc);
        return;
    }

    session->remoteUseHeaderEnc = remoteUseHeaderEnc;
    if (session->localUseHeaderEnc == NSTACKX_TRUE && session->remoteUseHeaderEnc == NSTACKX_TRUE) {
        session->settingUseHeaderEnc = NSTACKX_TRUE;
    } else {
        DFileMsg data;
        (void)memset_s(&data, sizeof(data), 0, sizeof(data));
        NotifyMsgRecver(session, DFILE_ON_NOT_USE_HDRENC, &data);
        DFILE_LOGI(TAG, "not both support data header enc, advice update version");
    }
    DFILE_LOGI(TAG, "useHeaderEnc local/remote/setting %u/%u/%u",
        session->localUseHeaderEnc, session->remoteUseHeaderEnc, session->settingUseHeaderEnc);
}

static void DFileClientUpdateDFileConfig(DFileSession *session, PeerInfo *peerInfo, SettingFrame *hostSettingFrame)
{
    DFileConfig dFileConfig;
    (void)memset_s(&dFileConfig, sizeof(dFileConfig), 0, sizeof(dFileConfig));
#ifdef ABM_SWITCH
    if (GetDFileConfig(&dFileConfig, peerInfo->mtuInuse, hostSettingFrame->connType,
        session->abmSwitchStatus, hostSettingFrame->dataFrameSize) == NSTACKX_EOK) {
#else
    if (GetDFileConfig(&dFileConfig, peerInfo->mtuInuse, hostSettingFrame->connType, ABM_SWITCH_OFF,
        hostSettingFrame->dataFrameSize) == NSTACKX_EOK) {
#endif
        SetDFileSessionConfig(session, &dFileConfig, hostSettingFrame->connType, peerInfo);
    }
}

static int32_t SetSessionCryptPara(DFileSession *session, const uint8_t key[], uint32_t keyLen)
{
    uint32_t keyLenNew = keyLen;
    if (session->cryptPara.ctx != NULL) {
        DFILE_LOGW(TAG, "crypt ctx has created");
        return NSTACKX_EOK;
    }
    if (CapsChaCha(session)) {
        session->cryptPara.cipherType = CIPHER_CHACHA;
    } else {
        session->cryptPara.cipherType = CIPHER_AES_GCM;
        keyLenNew = AES_128_KEY_LENGTH;
    }

    if (memcpy_s(session->cryptPara.key, sizeof(session->cryptPara.key), key, keyLenNew) != EOK) {
        DFILE_LOGE(TAG, "memcpy key failed");
        return NSTACKX_EFAILED;
    }
    session->cryptPara.keylen = keyLenNew;

    uint32_t aadLen = sizeof(session->cryptPara.aad);
    if (memset_s(session->cryptPara.aad, aadLen, GCM_AAD_CHAR, aadLen) != EOK) {
        LOGE(TAG, "memset aad failed");
        return NSTACKX_EFAILED;
    }
    session->cryptPara.aadLen = aadLen;
    session->cryptPara.ctx = CreateCryptCtx();
    if (session->cryptPara.ctx == NULL) {
        DFILE_LOGE(TAG, "failed to create crypt ctx");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "set encrypt/decrypt type is %d", session->cryptPara.cipherType);
    return NSTACKX_EOK;
}

static void DFileSetSessionCryptPara(DFileSession *session)
{
    if (CapsEncryptCtrlMsg(session) &&
        SetSessionCryptPara(session, session->fileManager->key, session->fileManager->keyLen) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "create session cryptpara failed");
        DFileMsg data;
        (void)memset_s(&data, sizeof(data), 0, sizeof(data));
        data.errorCode = NSTACKX_EFAILED;
        NotifyMsgRecver(session, DFILE_ON_FATAL_ERROR, &data);
    }
}

#ifdef DFILE_ADAPT_MTP
static bool CheckPeerInfoValid(PeerInfo *peerInfo)
{
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "peerinfo is null");
        return false;
    }
    if (peerInfo->state == SETTING_NEGOTIATED) {
        return false;
    }
    if (peerInfo->session == NULL) {
        DFILE_LOGE(TAG, "session is null");
        return false;
    }
    if (peerInfo->session->closeFlag) {
        DFILE_LOGE(TAG, "session closed");
        return false;
    }
    if (MtpSessionCheckCloseFlag(peerInfo->session->mtpSession)) {
        DFILE_LOGE(TAG, "session closed session id : %u", peerInfo->session->sessionId);
        return false;
    }
    return true;
}

static int32_t AddMpPathTimeoutClearResource(PeerInfo *peerInfo)
{
    DFileMsg msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (NSTACKX_ATOM_CMPXHG_STRONG(&peerInfo->session->mtpMpPathStatus[1],
        &expectVal, MTP_MP_PATH_DELETING)) {
        CloseInvalidPathSocketMainLoop(peerInfo->session, 1);
        expectVal = MTP_MP_PATH_DELETING;
        NSTACKX_ATOM_CMPXHG_STRONG(&peerInfo->session->mtpMpPathStatus[1],
            &expectVal, MTP_MP_PATH_NOT_INIT);
    }

    return NSTACKX_EOK;
}

static void ClientAddPathTimeoutHandle(void *data)
{
    PeerInfo *peerInfo = data;
    uint8_t cnt = 0;
    if (!CheckPeerInfoValid(peerInfo)) {
        return;
    }
    DFileMsg msgData;
    cnt = peerInfo->settingTimeoutCnt++;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    if (CapsTcp(peerInfo->session) || cnt >= MAX_NEGOTIATE_TIMEOUT_COUNT) {
        DFILE_LOGI(TAG, "DFileClient negotiation timeout, falied to build connection");
        TimerDelete(peerInfo->settingTimer);
        peerInfo->settingTimer = NULL;
        peerInfo->settingTimeoutCnt = 0;
        if (AddMpPathTimeoutClearResource(peerInfo) != NSTACKX_EOK) {
            return;
        }
        msgData.errorCode = NSTACKX_ENETDOWN;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, &msgData);
    } else {
        DFILE_LOGI(TAG, "Client negotiation timeout %u times", peerInfo->settingTimeoutCnt);
        if (DFileSessionSendMpRequest(peerInfo) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Client send mp request failed");
        }
        uint32_t timeout = DEFAULT_NEGOTIATE_TIMEOUT + peerInfo->settingTimeoutCnt * DEFAULT_NEGOTIATE_TIMEOUT;
        if (TimerSetTimeout(peerInfo->settingTimer, timeout, NSTACKX_FALSE) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Client restarting timer failed");
            if (AddMpPathTimeoutClearResource(peerInfo) != NSTACKX_EOK) {
                return;
            }
            msgData.errorCode = NSTACKX_EFAILED;
            NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, &msgData);
        }
    }
}

void EnableAddPathTimer(PeerInfo *peerInfo, DFileMsg* data)
{
    uint32_t timeout = CapsTcp(peerInfo->session) ? TCP_NEGOTIATE_TIMEOUT : DEFAULT_NEGOTIATE_TIMEOUT;

    if (peerInfo->session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        peerInfo->settingTimer = TimerStart(peerInfo->session->epollfd, timeout,
                                            NSTACKX_FALSE, ClientAddPathTimeoutHandle, peerInfo);
        if (peerInfo->settingTimer == NULL) {
            DFILE_LOGE(TAG, "setting timmer creat fail");
            data->errorCode = NSTACKX_EFAILED;
            NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, data);
        }
    }
}

static uint8_t DFileSessionSendMpResponse(PeerInfo *peerInfo)
{
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = peerInfo->session->plaintBuff;
    uint8_t *sendBuff = peerInfo->session->sendBuff;
    size_t frameLen = 0;
    DFileMsg data;
    SettingFrame settingFramePara;

    uint16_t encodeLen = CapsEncryptCtrlMsg(peerInfo->session) ?
        (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(peerInfo->session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;

    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)memset_s(&settingFramePara, sizeof(settingFramePara), 0, sizeof(settingFramePara));

    InitSettingFrame(peerInfo, &settingFramePara, 1);
    if (!peerInfo->createMtpServerSuccess) {
        settingFramePara.capability &= ~(NSTACKX_CAPS_MULTIPATH_MTP);
        settingFramePara.capability &= ~(NSTACKX_INTERNAL_CAPS_MULTIPATH_MTPV2);
    }
    EncodeMpSettingFrame(encodeBuff, encodeLen, &frameLen, &settingFramePara, NSTACKX_DFILE_SESSION_MP_RESPONSE);
    if (CapsEncryptCtrlMsg(peerInfo->session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, peerInfo->session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        return NSTACKX_EFAILED;
    }

    PeerInfo *mainPeerInfo = SearchMpPeerInfoByIndex(peerInfo->session, 0);
    if (mainPeerInfo == NULL) {
        DFILE_LOGE(TAG, "there no find mainPeerInfo");
        return NSTACKX_EFAILED;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, mainPeerInfo);
    if (ret != (int32_t)frameLen && ret != NSTACKX_EAGAIN) {
        data.errorCode = ret;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, &data);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t ClientCheckMtpSupportStatus(PeerInfo *peerInfo, DFileSession *session)
{
    if (IsBothSupportMtp(peerInfo->session->isSupportMtp, peerInfo->isSupportMtp)) {
        session->useMtpFlag = NSTACKX_TRUE;
        if (CreateMtpSession(session) != NSTACKX_EOK) {
            LOGE(TAG, "create mtp sender session fail");
            DestroyMtpSocket(session->mtpSocket[0]);
            session->mtpSocket[0] = NULL;
            session->useMtpFlag = NSTACKX_FALSE;
            session->isMultiPathMtp = NSTACKX_FALSE;
            session->isMultiPathMtpV2 = NSTACKX_FALSE;
            return NSTACKX_EFAILED;
        }
    } else {
        if (peerInfo->session->isSupportMtp == NSTACKX_TRUE) {
            DestroyMtpSocket(session->mtpSocket[0]);
            session->mtpSocket[0] = NULL;
        }
        session->isMultiPathMtp = NSTACKX_FALSE;
        session->isMultiPathMtpV2 = NSTACKX_FALSE;
        LOGI(TAG, "not both support mtp, client close mtp socket");
    }
    return NSTACKX_EOK;
}
#endif

static uint8_t IsBothSupportMtpMp(DFileSession *session, const SettingFrame *hostSettingFrame)
{
    uint8_t remoteMtpMp = (hostSettingFrame->capability & NSTACKX_CAPS_MULTIPATH_MTP) ? NSTACKX_TRUE : NSTACKX_FALSE;
    if (remoteMtpMp && session->isMultiPathMtp) {
        return NSTACKX_TRUE;
    }
    DFILE_LOGI(TAG, "remoteMtpMp:%u. localMtpMp:%u. Use single path.",
        remoteMtpMp, session->isMultiPathMtp);
    return NSTACKX_FALSE;
}

static uint8_t IsBothSupportMtpMpV2(DFileSession *session, const SettingFrame *hostSettingFrame)
{
    uint8_t remoteMpV2 = (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_MULTIPATH_MTPV2) ?
        NSTACKX_TRUE : NSTACKX_FALSE;
    if (remoteMpV2 && session->isMultiPathMtpV2) {
        return NSTACKX_TRUE;
    }
    DFILE_LOGI(TAG, "remoteMpV2:%u. localMpV2:%u",
        remoteMpV2, session->isMultiPathMtpV2);
    return NSTACKX_FALSE;
}

static uint8_t IsUseDpa(DFileSession *session, SettingFrame *hostSettingFrame)
{
    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_DPA) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_DPA)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_DPA;
        DFILE_LOGI(TAG, "both support software dpa");
    } else {
        DFILE_LOGI(TAG, "not both support software dpa");
        return NSTACKX_FALSE;
    }

    bool enableDpa = NSTACKX_FALSE;
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        // client localusedpa decided by it self
        enableDpa = (hostSettingFrame->capability & NSTACKX_CAPS_DPA);
        session->localUseDpa = enableDpa ? session->hasDpa : NSTACKX_FALSE;
    } else {
        enableDpa = (session->capability & NSTACKX_CAPS_DPA);
    }
    session->remoteUseDpa = enableDpa ? hostSettingFrame->hasDpa : NSTACKX_FALSE;
    if (session->remoteUseDpa || session->localUseDpa) {
        DFILE_LOGI(TAG, "remoteDpa:%u. localDpa:%u. Use Dpa.", session->remoteUseDpa, session->localUseDpa);
        return NSTACKX_TRUE;
    }
    DFILE_LOGI(TAG, "remoteDpa:%u. localDpa:%u. Use without Dpa.",
        session->remoteUseDpa, session->localUseDpa);
    return NSTACKX_FALSE;
}

static void DFileSessionHandleClientSetting(DFileSession *session, DFileFrame *dFileFrame, struct sockaddr_in *peerAddr)
{
    SettingFrame hostSettingFrame;
    (void)memset_s(&hostSettingFrame, sizeof(hostSettingFrame), 0, sizeof(hostSettingFrame));
    DFILE_LOGI(TAG, "handle Setting Frame, DFileSessionType %u", session->sessionType);
    /* unsupport version */
    if (DecodeSettingFrame((SettingFrame *)dFileFrame, &hostSettingFrame) != NSTACKX_EOK || hostSettingFrame.mtu == 0) {
        return;
    }

    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "recv unknown peer setting, maybe be attacked");
        return;
    }
    if (peerInfo->state == SETTING_NEGOTIATED) {
        DFILE_LOGW(TAG, "state is %d, shouldn't repeated negotiation", peerInfo->state);
        return;
    }
    session->isMultiPathMtp = IsBothSupportMtpMp(session, &hostSettingFrame);
    session->isMultiPathMtpV2 = (int8_t)IsBothSupportMtpMpV2(session, &hostSettingFrame);

    UpdateDFileSessionHeaderEnc(session, hostSettingFrame.headerEnc);
    /* DFX */
    SetRemoteInfo(session->sessionId, hostSettingFrame.productVersion, hostSettingFrame.isSupport160M);

    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));

#ifdef ABM_SWITCH
    UpdateAbmSwitchStatus(&hostSettingFrame, peerInfo->socketIndex, session);
#endif

    peerInfo->remoteDFileVersion = hostSettingFrame.dFileVersion;
    if (peerInfo->settingTimer != NULL) {
        peerInfo->settingTimer->disabled = NSTACKX_TRUE;
    }
    DFileSessionSetPeerInfo(peerInfo, SETTING_NEGOTIATED, &hostSettingFrame);
#ifdef DFILE_ADAPT_MTP
    session->isUseDpa = IsUseDpa(session, &hostSettingFrame);
    session->peerMtpCapability = hostSettingFrame.mtpCapability;
    int32_t ret = ClientCheckMtpSupportStatus(peerInfo, session);
    if (ret != NSTACKX_EOK) {
        data.errorCode = NSTACKX_EFAILED;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_FAIL, &data);
        return;
    }
#endif

    DFileSessionSetAllTransMtu(session, peerInfo);

    DFileClientUpdateDFileConfig(session, peerInfo, &hostSettingFrame);
    ClientHandleSettingCaps(&hostSettingFrame, session);
    DFileChooseCipherType(&hostSettingFrame, session);
    DFileSetSessionCryptPara(session);

    data.errorCode = NSTACKX_EOK;
    
    if (peerInfo->session->hasReportConnSucc == NSTACKX_FALSE) {
        peerInfo->session->hasReportConnSucc = NSTACKX_TRUE;
        NotifyMsgRecver(peerInfo->session, DFILE_ON_CONNECT_SUCCESS, &data);
    }
}

static uint8_t CheckMpCapSame(DFileSession *session, SettingFrame *hostSettingFrame)
{
    uint8_t isClientMp = (hostSettingFrame->capability & NSTACKX_CAPS_MULTIPATH) ? NSTACKX_TRUE : NSTACKX_FALSE;
    if (isClientMp ^ session->isMultiPath) {
        DFILE_LOGE(TAG, "Client Support Mp:%u. Server Support Mp:%u. Connection Refused.",
                   isClientMp, session->isMultiPath);
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

static void ServerHandleSettingCaps(DFileSession *session, SettingFrame *hostSettingFrame)
{
    if (hostSettingFrame->capability & NSTACKX_CAPS_LINK_SEQUENCE) {
        DFILE_LOGI(TAG, "client wants to enable Link Sequence");
    } else {
        DFILE_LOGI(TAG, "client wants to use normal ACK");
        session->capability &= ~NSTACKX_CAPS_LINK_SEQUENCE;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_NO_RTT) {
        DFILE_LOGI(TAG, "client wants to use No Rtt");
    } else {
        DFILE_LOGI(TAG, "client wants to use Normal Rtt");
        session->capability &= ~NSTACKX_CAPS_NO_RTT;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_DPA) {
        DFILE_LOGI(TAG, "client wants to use dpa");
    } else {
        DFILE_LOGI(TAG, "client has no dpa");
    }

    if (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK) {
        DFILE_LOGI(TAG, "client support recv feedback");
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK;
    } else {
        DFILE_LOGI(TAG, "client do not support recv feedback");
        session->capsCheck &= ~NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK;
    }

    if (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_CRC_CHECK) {
        DFILE_LOGI(TAG, "client support crc check");
    } else {
        DFILE_LOGI(TAG, "client do not support crc check");
        session->capsCheck &= ~NSTACKX_INTERNAL_CAPS_CRC_CHECK;
    }

    if (hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_DEVICE_L2) {
        DFILE_LOGI(TAG, "client device is L2");
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_DEVICE_L2;
    }

    if (hostSettingFrame->capability & NSTACKX_CAPS_RESUMABLE_TRANS) {
        DFILE_LOGI(TAG, "client wants to enable resumable");
    } else {
        DFILE_LOGI(TAG, "client do not enable resumable");
        session->capability &= ~NSTACKX_CAPS_RESUMABLE_TRANS;
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_EMPTY_DIR) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_EMPTY_DIR)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_EMPTY_DIR;
        DFILE_LOGI(TAG, "client support empty dir");
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_CLEAR_POLICY;
        DFILE_LOGI(TAG, "client support clear policy");
    }

    if ((hostSettingFrame->capsCheck & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG) &&
        (session->internalCaps & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG)) {
        session->capsCheck |= NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG;
        DFILE_LOGI(TAG, "client support encrypt ctrl msg");
    }
}

static PeerInfo *AllocPeerInfo(DFileSession *session, const struct sockaddr_in *peerAddr, const SettingFrame *frame,
    uint8_t socketIndex)
{
    PeerInfo *peerInfo = NULL;

    peerInfo = CreatePeerInfo(session, peerAddr, frame->mtu, frame->connType, socketIndex);
    if (peerInfo == NULL) {
        return NULL;
    }

    peerInfo->peerFrameSize = frame->dataFrameSize;
    peerInfo->remoteSessionId = frame->header.sessionId;
    peerInfo->state = SETTING_NEGOTIATING;
#ifdef DFILE_ADAPT_MTP
    peerInfo->session->isSupportMtp = CheckIsSupportMtp(session, 0);
    peerInfo->isSupportMtp = frame->isSupportMtp;
    peerInfo->mtpPort = frame->mtpPort;
    session->peerMtpCapability = frame->mtpCapability;
    if (IsBothSupportMtp(peerInfo->session->isSupportMtp, peerInfo->isSupportMtp)) {
        session->mtpCapability = GetMtpCapability(session);
        session->useMtpFlag = NSTACKX_TRUE;
        if (CreateMtpSession(session) != NSTACKX_EOK) {
            LOGE(TAG, "create mtp receiver session fail");
            DestroyMtpSocket(session->mtpSocket[0]);
            session->mtpSocket[0] = NULL;
            session->useMtpFlag = NSTACKX_FALSE;
            peerInfo->session->isSupportMtp = NSTACKX_FALSE;
            peerInfo->session->isMultiPathMtp = NSTACKX_FALSE;
            peerInfo->session->isMultiPathMtpV2 = NSTACKX_FALSE;
        }
    } else {
        if (peerInfo->session->isSupportMtp == NSTACKX_TRUE) {
            DestroyMtpSocket(session->mtpSocket[0]);
            session->mtpSocket[0] = NULL;
        }
        peerInfo->session->isMultiPathMtp = NSTACKX_FALSE;
        peerInfo->session->isMultiPathMtpV2 = NSTACKX_FALSE;
        LOGI(TAG, "not both support mtp, server close mtp socket");
    }
#endif  /* DFILE_ADAPT_MTP */
    if (!CapsTcp(session)) {
        DFileReceiverSendCongestionFrame(peerInfo);
    }
    DFileSessionSendSetting(peerInfo);
    ListInsertTail(&peerInfo->session->peerInfoChain, &peerInfo->list);
    return peerInfo;
}

static void DFileSpecialHandleFrameSize(SettingFrame *hostSettingFrame, const DFileSession *session)
{
#ifdef NSTACKX_WITH_LITEOS
    if (!CapsTcp(session)) {
        hostSettingFrame->dataFrameSize = DFileGetFrameLen(&session->socket[0]->srcAddr);
    }
#else
    (void)hostSettingFrame;
    (void)session;
#endif
}

static void DFileSessionHandleServerSetting(DFileSession *session, DFileFrame *dFileFrame,
    struct sockaddr_in *peerAddr, uint8_t socketIndex)
{
    if (session->state == SETTING_NEGOTIATED) {
        DFILE_LOGE(TAG, "already connected, can not connect twice");
        return;
    }
    SettingFrame hostSettingFrame;
    DFileConfig dFileConfig;
    (void)memset_s(&hostSettingFrame, sizeof(hostSettingFrame), 0, sizeof(hostSettingFrame));
    (void)memset_s(&dFileConfig, sizeof(dFileConfig), 0, sizeof(dFileConfig));
    DFILE_LOGI(TAG, "handle Setting Frame, DFileSessionType %u", session->sessionType);
    if (DecodeSettingFrame((SettingFrame *)dFileFrame, &hostSettingFrame) != NSTACKX_EOK || hostSettingFrame.mtu == 0) {
        return;
    }

    if (!CheckMpCapSame(session, &hostSettingFrame)) {
        return;
    }

    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo != NULL) {
        if (peerInfo->settingTimeoutCnt >= MAX_NEGOTIATE_TIMEOUT_COUNT || peerInfo->state == SETTING_NEGOTIATED) {
            DFILE_LOGW(TAG, "receive more than %d Setting for one peer or state is %d, drop",
                MAX_NEGOTIATE_TIMEOUT_COUNT, peerInfo->state);
            return;
        } else {
            DFileSessionSetPeerInfo(peerInfo, SETTING_NEGOTIATING, &hostSettingFrame);
            DFileSessionSendSetting(peerInfo);
            goto L_END;
        }
    }
    if (session->peerInfoCnt >= 1 && peerInfo == NULL && !session->isMultiPath) {
        return;
    }
    session->isMultiPathMtp = IsBothSupportMtpMp(session, &hostSettingFrame);
    session->isMultiPathMtpV2 = (int8_t)IsBothSupportMtpMpV2(session, &hostSettingFrame);
    session->isUseDpa = IsUseDpa(session, &hostSettingFrame);
    peerInfo = AllocPeerInfo(session, peerAddr, &hostSettingFrame, socketIndex);
    if (peerInfo == NULL) {
        return;
    }
L_END:
    UpdateDFileSessionHeaderEnc(session, hostSettingFrame.headerEnc);
    /* DFX */
    SetRemoteInfo(session->sessionId, hostSettingFrame.productVersion, hostSettingFrame.isSupport160M);
    DFileSpecialHandleFrameSize(&hostSettingFrame, session);
#ifdef ABM_SWITCH
    UpdateAbmSwitchStatus(&hostSettingFrame, socketIndex, session);
#endif
    peerInfo->settingTimeoutCnt++;
    FindBrotherPeer(session, peerInfo);
    DFILE_LOGI(TAG, "DFileServer response Setting Frame. count %u", peerInfo->settingTimeoutCnt);
    peerInfo->remoteDFileVersion = hostSettingFrame.dFileVersion;
#ifdef ABM_SWITCH
    if (GetDFileConfig(&dFileConfig, peerInfo->mtuInuse, hostSettingFrame.connType,
        session->abmSwitchStatus, hostSettingFrame.dataFrameSize) == NSTACKX_EOK)
#else
    if (GetDFileConfig(&dFileConfig, peerInfo->mtuInuse, hostSettingFrame.connType, ABM_SWITCH_OFF,
        hostSettingFrame.dataFrameSize) == NSTACKX_EOK)
#endif
    {
        SetDFileSessionConfig(session, &dFileConfig, hostSettingFrame.connType, peerInfo);
    }
    ServerHandleSettingCaps(session, &hostSettingFrame);
    DFileChooseCipherType(&hostSettingFrame, session);
    DFileSetSessionCryptPara(session);
}

static void DFileSessionHandleSetting(DFileSession *session, DFileFrame *dFileFrame,
    struct sockaddr_in *peerAddr, uint8_t socketIndex)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFileSessionHandleServerSetting(session, dFileFrame, peerAddr, socketIndex);
    } else if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        DFileSessionHandleClientSetting(session, dFileFrame, peerAddr);
    } else {
        return;
    }

#ifdef DFILE_ADAPT_MTP
    if (CapsTcp(session) && session->useMtpFlag == NSTACKX_TRUE) {
        ConfigTcpWhenUseMtp(session);
    }
#endif
}

static void DFileSessionHandleCongestionControl(
    const DFileSession *session, const DFileFrame *dFileFrame, const struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }
    WifiStationInfo wifiStationInfo;
    MemoryInfo remoteMemoryInfo;
    if (DecodeCongestionControlFrame((CongestionControlFrame *)dFileFrame, &wifiStationInfo,
        &remoteMemoryInfo) != NSTACKX_EOK) {
        return;
    }
    SetServerWifiStationInfo(peerInfo, &wifiStationInfo, sizeof(wifiStationInfo));

    /* DFX */
    DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(peerInfo->session->sessionId);
    if (dfileDfxTempData == NULL) {
        return;
    }

    // wifi info
    dfileDfxTempData->averSignalIntensity = CalculateAccumulativeAverage(dfileDfxTempData->averSignalIntensity,
        wifiStationInfo.signal, dfileDfxTempData->signalIntensityCount);
    dfileDfxTempData->signalIntensityCount++;

    dfileDfxTempData->averNegotiatedRate = CalculateAccumulativeAverage(dfileDfxTempData->averNegotiatedRate,
        wifiStationInfo.txRate, dfileDfxTempData->negotiatedRateCount);
    dfileDfxTempData->negotiatedRateCount++;

    // remote Memory
    dfileDfxTempData->remoteAvailableRam = CalculateAccumulativeAverage(dfileDfxTempData->remoteAvailableRam,
        remoteMemoryInfo.availableRam, dfileDfxTempData->remoteAvailableRamCount);
    dfileDfxTempData->remoteAvailableRamCount++;
    dfileDfxTempData->remoteTotalRam = remoteMemoryInfo.totalRam;

    if (dfileDfxTempData->dfileStatisticalEntry == NULL) {
        LOGE(TAG, "dfileStatisticalEntry is null");
        return;
    }

    // Temperature
    uint32_t temperature = 0;
    HandleGetTemp(&temperature);
    dfileDfxTempData->dfileStatisticalEntry->temperature = (uint32_t)CalculateAccumulativeAverage(
        (float)dfileDfxTempData->dfileStatisticalEntry->temperature, (float)temperature,
        dfileDfxTempData->temperatureCount);
    dfileDfxTempData->temperatureCount++;
    return;
}

static void DFileSessionResolveBackPress(DFileSession *session, DataBackPressure backPress, uint32_t count)
{
    uint32_t index;

    if (PthreadMutexLock(&session->backPressLock) != 0) {
        DFILE_LOGE(TAG, "pthread backPressLock mutex lock failed");
        return;
    }

    if (backPress.recvListOverIo == 1) {
        for (index = 0; index < count; index++) {
            session->stopSendCnt[index]++;
        }
    } else {
        for (index = 0; index < count; index++) {
            session->stopSendCnt[index] = 0;
        }
    }

    if (PthreadMutexUnlock(&session->backPressLock) != 0) {
        DFILE_LOGE(TAG, "pthread backPressLock mutex unlock failed");
        return;
    }

    return;
}

static void DFileSessionHandleBackPressure(DFileSession *session, const DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    DataBackPressure backPress;
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }

    if (DecodeBackPressFrame((const BackPressureFrame *)dFileFrame, &backPress) != NSTACKX_EOK) {
        return;
    }

    if (session->isMultiPath == NSTACKX_TRUE) {
        DFileSessionResolveBackPress(session, backPress, NSTACKX_WLAN_CLIENT_SEND_THREAD_NUM_MP);
    } else {
        DFileSessionResolveBackPress(session, backPress, session->clientSendThreadNum);
    }

    if (backPress.recvListOverIo == 1) {
        peerInfo->overIoFlag = 1;
#ifndef NSTACKX_WITH_LITEOS
        DFILE_LOGI(TAG, "handle back pressure recvListOverIo %u recvBufThreshold %u stopSendPeriod %u",
                   backPress.recvListOverIo, backPress.recvBufThreshold,
                   backPress.stopSendPeriod);
#endif
    } else {
        peerInfo->overIoFlag = 0;
    }

    return;
}

DFileTrans *CreateTrans(uint16_t transId, DFileSession *session, PeerInfo *peerInfo, uint8_t isSender)
{
    DFileTransPara transPara;

    if (peerInfo == NULL) {
        return NULL;
    }
    (void)memset_s(&transPara, sizeof(transPara), 0, sizeof(transPara));
    transPara.isSender = isSender;
    transPara.transId = transId; /* for receiver, use transId of sender */
    transPara.fileManager = session->fileManager;
    transPara.writeHandle = DFileWriteHandle;
    transPara.msgReceiver = DTransMsgReceiver;
    transPara.connType = peerInfo->connType;
    transPara.context = peerInfo;
    transPara.session = session;
    transPara.onRenameFile = session->onRenameFile;

    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        ClockGetTime(CLOCK_MONOTONIC, &peerInfo->startTime);
    }
    return DFileTransCreate(&transPara);
}

static uint8_t GetEscapeSocketIndex(DFileFrame *frame)
{
    uint8_t socketIndex = 0;
    uint16_t payloadLen = ntohs(frame->header.length);
    size_t length;
    FileDataFrameZS *f1 = (FileDataFrameZS *)frame;
    FileDataAckFrameZS *f2 = (FileDataAckFrameZS *)frame;

    switch (frame->header.type) {
        case NSTACKX_DFILE_FILE_DATA_FRAME:
            length = offsetof(FileDataFrameZS, blockPayload) - offsetof(FileDataFrameZS, fileId);
            if (payloadLen >= length) {
                socketIndex = f1->socketIndex;
            }
            break;
        case NSTACKX_DFILE_FILE_DATA_ACK_FRAME:
            length = sizeof(DataRetryFeedbackZS);
            if (payloadLen >= length) {
                socketIndex = f2->feedback.socketIndex;
            }
            break;
        default:
            DFILE_LOGE(TAG, "non-target frame type %hhu", frame->header.type);
            break;
    }
    return socketIndex;
}

static int32_t TransUpdatePeerinfo(DFileTrans *trans, PeerInfo *peerInfo, DFileFrame *frame)
{
    if (CapsLinkSeq(trans->session)) {
        if (CapsMpLinkSeq(trans->session)) {
            if (CheckDfileFrameEscapeFlag(&frame->header)) {
                uint8_t socketIndex = GetEscapeSocketIndex(frame);
                trans->context = GetPeerInfoBySocketIndex(socketIndex, trans->session);
                if (trans->context == NULL) {
                    DFILE_LOGE(TAG, "get peerinfo by socket index %u failed", socketIndex);
                    return NSTACKX_EFAILED;
                }
            } else {
                // always switch to new peerInfo on MP-LinkSeq
                trans->context = peerInfo;
            }
        }
        ClockGetTime(CLOCK_MONOTONIC, &peerInfo->timeStamp);
        if (trans->context != peerInfo) {
            ClockGetTime(CLOCK_MONOTONIC, &((PeerInfo *)trans->context)->timeStamp);
        }
        return NSTACKX_EOK;
    }
    if (trans->isSender == NSTACKX_FALSE) {
        if (trans->oriPeerInfo && trans->oriPeerInfo != peerInfo) {
            PeerInfo *ori = (PeerInfo *)trans->oriPeerInfo;
            DFILE_LOGI(TAG, "trans%u change peer from %u to %u",
                       trans->transId, ori->socketIndex, peerInfo->socketIndex);
            trans->context = peerInfo;
            /* ONLY change once */
            trans->oriPeerInfo = NULL;
        }
    }
    return NSTACKX_EOK;
}

void NotifyCreateTransFailed(DFileSession *session)
{
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    data.errorCode = NSTACKX_ENOMEM;
    NotifyMsgRecver(session, DFILE_ON_FATAL_ERROR, &data);
    DFILE_LOGE(TAG, "trans is NULL");
}

void SetPeerInfoStateNegotiated(PeerInfo *peerInfo)
{
    if (peerInfo->session->sessionType == DFILE_SESSION_TYPE_SERVER && peerInfo->state == SETTING_NEGOTIATING) {
        peerInfo->state = SETTING_NEGOTIATED;
        peerInfo->session->state = SETTING_NEGOTIATED;
        TimerDelete(peerInfo->settingTimer);
        peerInfo->settingTimer = NULL;
    }
}

static int32_t DFileSessionHandleFrame(DFileSession *session, DFileFrame *dFileFrame, struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't find peerInfo");
        return NSTACKX_EFAILED;
    }

    SetPeerInfoStateNegotiated(peerInfo);

    uint16_t transId = ntohs(dFileFrame->header.transId);
    if (transId == 0) {
        DFILE_LOGE(TAG, "transId is 0");
        return NSTACKX_EFAILED;
    }

    DFileTrans *trans = SearchDFileTransNode(&(session->dFileTransChain), transId);
    if (trans == NULL) {
        if (dFileFrame->header.type != NSTACKX_DFILE_FILE_HEADER_FRAME &&
            dFileFrame->header.type != NSTACKX_DFILE_FILE_HEADER_FRAME_V2) {
            /* Only HEADER frame can start dfile transfer (receiver) */
            return NSTACKX_EFAILED;
        }
        if (IsTransIdDone(session, transId) == NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        trans = CreateTrans(transId, session, peerInfo, NSTACKX_FALSE);
        if (trans == NULL) {
            NotifyCreateTransFailed(session);
            return NSTACKX_EFAILED;
        }
        if (DFileTransSetMtu(trans, peerInfo->mtuInuse) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "set trans mtu failed");
        }
        CalculateSessionTransferRatePrepare(session);
        ListInsertTail(&(session->dFileTransChain), &(trans->list));
        peerInfo->currentTransCount++;
        trans->oriPeerInfo = peerInfo;
    }

    /* recever: update peerinfo because it may change in MP. In order to find correct peer to calculate transfer rate */
    if (TransUpdatePeerinfo(trans, peerInfo, dFileFrame) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    return HandleDFileFrame(trans, dFileFrame);
}

static void BindMainLoopToTargetCpu(void)
{
    int32_t cpu;
    int32_t cpus = GetCpuNum();
    if (cpus >= FIRST_CPU_NUM_LEVEL) {
        return;
    } else if (cpus >= THIRD_CPU_NUM_LEVEL) {
        cpu = CPU_IDX_0;
    } else {
        return;
    }
    StartThreadBindCore(cpu);
}

static int64_t GetEpollWaitTimeOut(DFileSession *session)
{
    int64_t minTimeout = DEFAULT_WAIT_TIME_MS;
#ifdef DFILE_ADAPT_MTP
    if (session->useMtpFlag == NSTACKX_TRUE && session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        return minTimeout;
    }
#endif
    if (session->mainLoopActiveReadFlag && session->inboundQueueSize) {
        minTimeout = 0;
        return minTimeout;
    }
    List *pos = NULL;
    DFileTrans *trans = NULL;
    int64_t timeout;
    LIST_FOR_EACH(pos, &session->dFileTransChain) {
        trans = (DFileTrans *)pos;
        timeout = DFileTransGetTimeout(trans);
        if (timeout >= 0 && timeout < minTimeout) {
            minTimeout = timeout;
        }
    }
    if (minTimeout > DEFAULT_WAIT_TIME_MS) {
        minTimeout = DEFAULT_WAIT_TIME_MS;
    }
    return minTimeout;
}

static void ProcessSessionTrans(const DFileSession *session, uint16_t exceptTransId)
{
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &session->dFileTransChain) {
        DFileTrans *trans = (DFileTrans *)pos;
        if (trans->transId != exceptTransId) {
            DFileTransProcess(trans);
        }
    }
}

static void NotifyBindPort(DFileSession *session)
{
    DFileMsg data;
    int32_t socketNum;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    if (session->isMultiPath) {
        socketNum = NSTACKX_MULTI_PATH_NUM;
    } else {
        socketNum = 1;
    }

    bool isIp4 = session->socket[0]->srcAddr.sin_family == AF_INET;
    for (int i = 0; i < socketNum; i++) {
        if (isIp4) {
            data.sockAddr[i].sin_family = AF_INET;
            data.sockAddr[i].sin_port = ntohs(session->socket[i]->srcAddr.sin_port);
            data.sockAddr[i].sin_addr.s_addr = ntohl(session->socket[i]->srcAddr.sin_addr.s_addr);
        } else {
            data.sockAddr6[i] = session->socket[i]->srcAddr6;
            data.sockAddr6[i].sin6_port = ntohs(data.sockAddr6[i].sin6_port);
            data.sockAddr6[i].sin6_family = AF_INET6;
        }
    }
    NotifyMsgRecver(session, DFILE_ON_BIND, &data);
}

static int32_t GetDetailErrorCode(const struct DFileSession *session)
{
    return (session->detailErrorCode != NSTACKX_EOK) ? session->detailErrorCode : NSTACKX_EFAILED;
}

void *DFileMainLoop(void *arg)
{
    DFileSession *session = arg;
    int32_t ret = NSTACKX_EOK;
    DFileMsg msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    uint8_t isBind = NSTACKX_FALSE;
    DFILE_LOGI(TAG, "main thread start");
    SetThreadName(DFFILE_MAIN_THREAD_NAME);
    SetMaximumPriorityForThread();
    SetTidToBindInfo(session, POS_MAIN_THERD_START);
    NotifyBindPort(session);
#ifndef BUILD_FOR_WINDOWS
    (void)signal(SIGPIPE, SIG_IGN);
#endif
    while (!session->closeFlag) {
        int64_t minTimeout = GetEpollWaitTimeOut(session);
        ret = EpollLoop(session->epollfd, (int32_t)minTimeout);
        if (ret == NSTACKX_EFAILED) {
            DFILE_LOGE(TAG, "epoll wait failed");
            break;
        }
        if (isBind == NSTACKX_FALSE && session->transFlag == NSTACKX_TRUE) {
            BindMainLoopToTargetCpu();
            isBind = NSTACKX_TRUE;
        }
        ProcessSessionTrans(session, 0);
        if (session->mainLoopActiveReadFlag && session->inboundQueueSize) {
            session->partReadFlag = NSTACKX_TRUE;
            ReadEventHandle(session);
            session->partReadFlag = NSTACKX_FALSE;
        }
    }
    DFILE_LOGI(TAG, "session %u main thread start to exit", session->sessionId);
#ifdef DFILE_ADAPT_MTP
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        FileTransCloseNotify(session->sessionId);
    }
#endif
    if (ret == NSTACKX_EFAILED || DFileSessionCheckFatalFlag(session)) {
        msgData.errorCode = GetDetailErrorCode(session);
        NotifyMsgRecver(session, DFILE_ON_FATAL_ERROR, &msgData);
    }
    /* Notify sender thread to terminate */
    PostOutboundQueueWait(session);
    /* Unblock "select" and notify receiver thread to terminate */
    NotifyPipeEvent(session);
    /* Unblock PostEventBlock */
    BlockEvtBreak(session);
    DFILE_LOGI(TAG, "session %u main thread exit", session->sessionId);
    return NULL;
}

void DFileRecvCalculateRate(DFileSession *session, DFileFrame *dFileFrame,
                            struct sockaddr_in *peerAddr)
{
    struct timespec nowTime;
    uint64_t recvCount;
    uint32_t timeOut;

    if (session->sessionType != DFILE_SESSION_TYPE_SERVER) {
        return;
    }
    if (dFileFrame->header.type != NSTACKX_DFILE_FILE_DATA_FRAME) {
        return;
    }

    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        return;
    }

    timeOut = (peerInfo->connType == CONNECT_TYPE_P2P) ? NSTACKX_P2P_MAX_CONTROL_FRAME_TIMEOUT :
        NSTACKX_WLAN_MAX_CONTROL_FRAME_TIMEOUT;

    peerInfo->recvCount++;
    ClockGetTime(CLOCK_MONOTONIC, &nowTime);
    uint64_t measureElapse = GetTimeDiffUs(&nowTime, &session->measureBefore);
    if (measureElapse > peerInfo->rateStateInterval) {
        session->fileManager->iowRate = (uint32_t)(session->fileManager->iowBytes *
            NSTACKX_MICRO_TICKS / measureElapse / DFILE_KILOBYTES);
        session->fileManager->iowCount = session->fileManager->iowBytes / peerInfo->dataFrameSize *
            (NSTACKX_MILLI_TICKS * timeOut - peerInfo->rateStateInterval) / measureElapse;
        if (session->fileManager->iowRate > session->fileManager->iowMaxRate) {
            session->fileManager->iowMaxRate = session->fileManager->iowRate;
        }
#ifndef NSTACKX_WITH_LITEOS
        DFILE_LOGI(TAG, "measureElapse %llu iowBytes %llu iowCount %llu IO write rate : %u KB/s", measureElapse,
                   session->fileManager->iowBytes, session->fileManager->iowCount, session->fileManager->iowRate);
#endif
        session->fileManager->iowBytes = 0;
        ClockGetTime(CLOCK_MONOTONIC, &session->measureBefore);
    }

    measureElapse = GetTimeDiffUs(&nowTime, &peerInfo->startTime);
    if (measureElapse > peerInfo->rateStateInterval) {
        recvCount = (uint64_t)peerInfo->recvCount;
        peerInfo->recvFrameRate = (uint32_t)(recvCount * DATA_FRAME_SEND_INTERVAL_US / measureElapse);
        peerInfo->recvCountRateMB = (uint32_t)(recvCount * peerInfo->dataFrameSize *
            NSTACKX_MICRO_TICKS / measureElapse / DFILE_MEGABYTES);
        peerInfo->recvCount = 0;
        ClockGetTime(CLOCK_MONOTONIC, &peerInfo->startTime);
    }
}

static void BindClientSendThreadToTargetCpu(uint32_t idx)
{
    int32_t cpu;
    int32_t cpus = GetCpuNum();
    if (cpus >= FIRST_CPU_NUM_LEVEL) {
        return;
    } else if (cpus >= SECOND_CPU_NUM_LEVEL) {
        cpu = CPU_IDX_1 + (int32_t)idx;
    } else if (cpus >= THIRD_CPU_NUM_LEVEL) {
        cpu = CPU_IDX_1;
    } else {
        return;
    }
    if (cpu > cpus) {
        cpu = cpus - 1;
    }
    StartThreadBindCore(cpu);
}

static void DFileSenderUpdateMeasureTime(DFileSession *session, uint8_t socketIndex)
{
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
        if (peerInfo == NULL) {
            return;
        }
        ClockGetTime(CLOCK_MONOTONIC, &peerInfo->startTime);
        BindClientSendThreadToTargetCpu(0);
    }
}

static uint32_t GetSocketWaitMs(uint32_t threadNum)
{
    if (threadNum > 1) {
        return MULTI_THREADS_SOCKET_WAIT_TIME_MS;
    }
    return DEFAULT_WAIT_TIME_MS;
}

static void SetSendThreadName(uint32_t threadIdx)
{
    char name[MAX_THREAD_NAME_LEN] = {0};
    if (sprintf_s(name, sizeof(name), "%s%u", DFFILE_SEND_THREAD_NAME_PREFIX, threadIdx) < 0) {
        DFILE_LOGE(TAG, "sprintf send thead name failed");
    }
    SetThreadName(name);
}

typedef struct {
    struct DFileSession *session;
    uint32_t threadIdx;
}SendThreadCtx;

static void UpdateNoPendingTimes(struct DFileSession *session)
{
    PeerInfo *peerInfo = NULL;

    peerInfo = GetPeerInfoBySocketIndex(0, session);
    if (peerInfo) {
        NSTACKX_ATOM_FETCH_INC(&peerInfo->noPendingDataTimes);
    }
}

static void *DFileAddiSenderHandle(void *arg)
{
    SendThreadCtx *sendThreadCtx = (SendThreadCtx *)arg;
    struct DFileSession *session = sendThreadCtx->session;
    uint32_t threadIdx = sendThreadCtx->threadIdx;
    free(sendThreadCtx);
    int32_t ret = NSTACKX_EOK;
    DFILE_LOGI(TAG, "send thread %u start", threadIdx);
    SetSendThreadName(threadIdx);
    SetTidToBindInfo(session, threadIdx + POS_SEND_THERD_START);
    List unsent;
    uint8_t canWrite = NSTACKX_FALSE;
    uint32_t socketWaitMs = GetSocketWaitMs(session->clientSendThreadNum);
    BindClientSendThreadToTargetCpu(threadIdx + 1);
    ListInitHead(&unsent);
    while (!session->addiSenderCloseFlag) {
        if (ListIsEmpty(&unsent) && !FileManagerHasPendingData(session->fileManager, 0)) {
            UpdateNoPendingTimes(session);
            SemWait(&session->sendThreadPara[threadIdx].sendWait);
            if (session->addiSenderCloseFlag) {
                break;
            }
        }
        if (ret == NSTACKX_EAGAIN) {
            ret = WaitSocketEvent(NULL, session->socket[0]->sockfd, socketWaitMs, NULL, &canWrite);
            if (ret != NSTACKX_EOK || session->closeFlag) {
                break;
            }
            if (!canWrite) {
                ret = NSTACKX_EAGAIN;
                continue;
            }
        }
        ret = SendDataFrame(session, &unsent, threadIdx, 0);
        if ((ret < 0 && ret != NSTACKX_EAGAIN) || session->closeFlag) {
            break;
        }
        if (ret == NSTACKX_EAGAIN) {
            continue;
        }
        SemWait(&session->sendThreadPara[threadIdx].semNewCycle);
    }
    if (ret < 0 && ret != NSTACKX_EAGAIN) {
        PostFatalEvent(session, ret);
    }
    DestroyIovList(&unsent, session, threadIdx);
    return NULL;
}

static void CloseAddiSendThread(struct DFileSession *session)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER || session->clientSendThreadNum <= 1) {
        return;
    }
    session->addiSenderCloseFlag = NSTACKX_TRUE;
    for (uint16_t i = 0; i < session->clientSendThreadNum - 1; i++) {
        SemPost(&session->sendThreadPara[i].sendWait);
        SemPost(&session->sendThreadPara[i].semNewCycle);
        PthreadJoin(session->sendThreadPara[i].senderTid, NULL);
        SemDestroy(&session->sendThreadPara[i].sendWait);
        SemDestroy(&session->sendThreadPara[i].semNewCycle);
    }
}

static void ErrorHandle(struct DFileSession *session, uint16_t cnt)
{
    while (cnt > 0) {
        SemPost(&session->sendThreadPara[cnt - 1].sendWait);
        SemPost(&session->sendThreadPara[cnt - 1].semNewCycle);
        PthreadJoin(session->sendThreadPara[cnt - 1].senderTid, NULL);
        SemDestroy(&session->sendThreadPara[cnt - 1].sendWait);
        SemDestroy(&session->sendThreadPara[cnt - 1].semNewCycle);
        cnt--;
    }
}

static int32_t CreateAddiSendThread(struct DFileSession *session)
{
    uint16_t i;
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER || session->clientSendThreadNum <= 1) {
        return NSTACKX_EOK;
    }
    session->addiSenderCloseFlag = NSTACKX_FALSE;
    for (i = 0; i < session->clientSendThreadNum - 1; i++) {
        SendThreadCtx *sendThreadCtx = (SendThreadCtx *)calloc(1, sizeof(SendThreadCtx));
        if (sendThreadCtx == NULL) {
            goto L_ERR_SENDER_THREAD;
        }

        if (SemInit(&session->sendThreadPara[i].sendWait, 0, 0) != 0) {
            free(sendThreadCtx);
            goto L_ERR_SENDER_THREAD;
        }

        if (SemInit(&session->sendThreadPara[i].semNewCycle, 0, 0) != 0) {
            SemDestroy(&session->sendThreadPara[i].sendWait);
            free(sendThreadCtx);
            goto L_ERR_SENDER_THREAD;
        }

        sendThreadCtx->session = session;
        sendThreadCtx->threadIdx = i;
        int ret = PthreadCreate(&(session->sendThreadPara[i].senderTid), NULL, DFileAddiSenderHandle, sendThreadCtx);
        if (ret != 0) {
            DFILE_LOGE(TAG, "Create sender thread failed, ret %d", ret);
            SemDestroy(&session->sendThreadPara[i].sendWait);
            SemDestroy(&session->sendThreadPara[i].semNewCycle);
            free(sendThreadCtx);
            goto L_ERR_SENDER_THREAD;
        }
    }
    return NSTACKX_EOK;

L_ERR_SENDER_THREAD:
    session->addiSenderCloseFlag = NSTACKX_TRUE;
    ErrorHandle(session, i);
    return NSTACKX_EFAILED;
}

static void WaitNewSendData(const QueueNode *queueNode, const List *unsent, DFileSession *session, uint8_t socketIndex)
{
    struct timespec expire = {0};

retry:
    if (queueNode == NULL && ListIsEmpty(unsent) && !FileManagerHasPendingData(session->fileManager, socketIndex) &&
        !session->outboundQueueSize[socketIndex] && !session->closeFlag) {
        PeerInfo *peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
        if (peerInfo) {
            NSTACKX_ATOM_FETCH_INC(&peerInfo->noPendingDataTimes);
        }
        expire.tv_nsec = DFILE_SEND_SEMWAIT_TIMEOUT;
        int ret = SemTimedWait(&session->outboundQueueWait[socketIndex], expire);
        if (ret != NSTACKX_EOK) {
            if (ret == NSTACKX_EAGAIN || ret == NSTACKX_ETIMEOUT) {
                goto retry;
            } else {
                DFILE_LOGE(TAG, "SemTimedWait fail, ret %d", ret);
                PostFatalEvent(session, ret);
            }
        }
    }
}

static void DFileSenderPre(DFileSession *session, uint8_t socketIndex)
{
    SetSendThreadName((uint32_t)(session->clientSendThreadNum + socketIndex - 1));
    DFileSenderUpdateMeasureTime(session, socketIndex);
    SetMaximumPriorityForThread();
    uint32_t pos = (uint32_t)(session->clientSendThreadNum - 1 + socketIndex + POS_SEND_THERD_START);
    if (pos >= POS_SEND_THERD_START + NSTACKX_MAX_CLIENT_SEND_THREAD_NUM) {
        return;
    }

    SetTidToBindInfo(session, pos);
}

static void DFileSenderClose(DFileSession *session, QueueNode *queueNode, const List *unsent, void *arg)
{
    DFILE_LOGI(TAG, "session %u total send block num %llu.", session->sessionId, session->totalSendBlocks);
    CloseAddiSendThread(session);
    DestroyIovList(unsent, session, session->clientSendThreadNum - 1U);
    DestroyQueueNode(queueNode);
    free(arg);
    return;
}

static int32_t SenderWaitSocket(DFileSession *session, uint8_t socketIndex, uint32_t socketWaitMs, uint8_t *canWrite)
{
    if (session->acceptFlag[socketIndex] == 0) {
        return WaitSocketEvent(NULL, session->socket[socketIndex]->sockfd, socketWaitMs, NULL, canWrite);
    }

    return WaitSocketEvent(NULL, session->acceptSocket[socketIndex]->sockfd, socketWaitMs, NULL, canWrite);
}

void *DFileSenderHandle(void *arg)
{
    DFileSession *session = ((SenderThreadPara *)arg)->session;
    uint8_t socketIndex = ((SenderThreadPara *)arg)->socketIndex;
    QueueNode *queueNode = NULL;
    List unsent;
    int32_t ret = NSTACKX_EOK;
    struct timespec before;
    uint8_t canWrite = NSTACKX_FALSE;
    uint32_t socketWaitMs = GetSocketWaitMs(session->clientSendThreadNum);
    uint8_t isBind = NSTACKX_FALSE;

    if (CreateAddiSendThread(session) != NSTACKX_EOK) {
        PostFatalEvent(session, NSTACKX_EFAILED);
        return NULL;
    }
    ListInitHead(&unsent);
    DFileSenderPre(session, socketIndex);
    while (!session->closeFlag) {
        WaitNewSendData(queueNode, &unsent, session, socketIndex);
        if (session->closeFlag) {
            break;
        }
        if (!session->cycleRunning[socketIndex]) {
            ClockGetTime(CLOCK_MONOTONIC, &before);
        }
        if (ret == NSTACKX_EAGAIN &&
            ((session->mpSingleMode == MP_SINGLE_MODE_OFF) || (session->mpSingleMode == socketIndex))) {
            ret = SenderWaitSocket(session, socketIndex, socketWaitMs, &canWrite);
            if (ret != NSTACKX_EOK || session->closeFlag) {
                break;
            }
            if (!canWrite) {
                ret = NSTACKX_EAGAIN;
                continue;
            }
        }
        if (session->sessionType == DFILE_SESSION_TYPE_CLIENT && isBind == NSTACKX_FALSE &&
            session->transFlag == NSTACKX_TRUE) {
            BindClientSendThreadToTargetCpu(0);
            isBind = NSTACKX_TRUE;
        }
        ret = DFileSessionSendFrame(session, &queueNode, &unsent, &before, socketIndex);
        if (ret < 0 && ret != NSTACKX_EAGAIN) {
            DFILE_LOGE(TAG, "MpEscape. Thread:%u Send Frame error. errno:%d", socketIndex, errno);
            continue;
        }
    }
    DFileSenderClose(session, queueNode, &unsent, arg);
    return NULL;
}

static void ClearDFileFrameList(List *head)
{
    if (head == NULL || ListIsEmpty(head)) {
        return;
    }
    List *tmp = NULL;
    List *pos = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, head) {
        QueueNode *node = (QueueNode *)pos;
        ListRemoveNode(&node->list);
        DestroyQueueNode(node);
    }
}

static bool IsClearPolicyOutOfRange(DFileOptValueClearPolicy policy)
{
    if (policy >= CLEAR_POLICY_BUTT || policy < CLEAR_POLICY_ALL) {
        DFILE_LOGE(TAG, "invalid clear policy value %u", policy);
        return true;
    }
    return false;
}

static void HandleServerClearPolicyOpt(DFileSession *session, SessionOptFrame *frame, PeerInfo *peerInfo)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(uint16_t) + sizeof(uint8_t)) {
        return;
    }
    DFileOpt opt = {
        .optType = OPT_TYPE_CLEAR_POLICY,
        .valLen = sizeof(uint8_t),
        .value = DFILE_OPT_SET_SUCC,
    };
    DFileOptValueClearPolicy policy = (DFileOptValueClearPolicy)frame->data[0];
    if (IsClearPolicyOutOfRange(policy)) {
        opt.value = DFILE_OPT_SET_OUT_OF_RANGE;
    } else {
        session->clearPolicy = policy;
        session->setClearPolicyState = DFILE_SET_CLEAR_POLICY_STATE_DONE;
    }
    // encode response frame
    uint16_t bufLen = DFileGetFrameLen(&peerInfo->dstAddr);
    uint8_t *plaintBuff = session->plaintBuff;
    uint8_t *sendBuff = session->sendBuff;
    (void)memset_s(plaintBuff, NSTACKX_DEFAULT_FRAME_SIZE, 0, NSTACKX_DEFAULT_FRAME_SIZE);
    uint16_t encodeLen = CapsEncryptCtrlMsg(session) ? (bufLen - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : bufLen;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(session) ? (plaintBuff + DFILE_CTRL_FRAME_TS_LEN) : sendBuff;

    size_t frameLen = 0;
    DFileMsg data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    EncodeSessionOptFrame(encodeBuff, encodeLen, &frameLen, &opt);
    if (CapsEncryptCtrlMsg(session) &&
        GetEncryptedFrameWithoutTrans(plaintBuff, sendBuff, &frameLen, session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        data.errorCode = NSTACKX_EFAILED;
        NotifyMsgRecver(session, DFILE_ON_CONNECT_FAIL, &data);
        return;
    }
    int32_t ret = DFileWriteHandle(sendBuff, frameLen, peerInfo);
    if (ret != (int32_t)frameLen) {
        data.errorCode = NSTACKX_EFAILED;
        NotifyMsgRecver(session, DFILE_ON_CONNECT_FAIL, &data);
    }
}

static void HandleClientClearPolicyOpt(DFileSession *session, SessionOptFrame *frame)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(uint16_t) + sizeof(uint8_t)) {
        return;
    }
    session->setClearPolicyRes = (DFileOptSetResType)frame->data[0];
    if (session->setClearPolicyWaitInited) {
        SemPost(&session->setClearPolicyWait);
    }
}

static void DFileSessionHandleServerSessionOpt(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }
    SessionOptFrame *frame = (SessionOptFrame *)dFileFrame;
    if (DecodeSessionOptFrame(frame) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "decode session opt frame failed");
        return;
    }
    switch (frame->type) {
        case OPT_TYPE_CLEAR_POLICY:
            HandleServerClearPolicyOpt(session, frame, peerInfo);
            break;
        default:
            break;
    }
}

static void DFileSessionHandleClientSessionOpt(DFileSession *session, DFileFrame *dFileFrame)
{
    SessionOptFrame *frame = (SessionOptFrame *)dFileFrame;
    if (DecodeSessionOptFrame(frame) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "DecodeSessionOptFrame failed");
        return;
    }
    switch (frame->type) {
        case OPT_TYPE_CLEAR_POLICY:
            HandleClientClearPolicyOpt(session, frame);
            break;
        default:
            break;
    }
}

static void DFileSessionHandleSessionOpt(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFileSessionHandleServerSessionOpt(session, dFileFrame, peerAddr);
    } else if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        DFileSessionHandleClientSessionOpt(session, dFileFrame);
    } else {
        return;
    }
}

static void ClientHandleRst(DFileSession *session, RstFrame *frame)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(RstFrame) - sizeof(DFileFrameHeader)) {
        return;
    }
    uint8_t frameType = frame->type;
    uint16_t fileId = ntohs(frame->fileId);
    uint16_t transId = ntohs(frame->header.transId);
    DFileTrans *dFileTrans = GetTransById(session, transId);
    if (dFileTrans == NULL) {
        DFILE_LOGE(TAG, "cannot find trans, trans id: %u", transId);
        return;
    }

    if (frameType == DFILE_RST_FRAME_TYPE_ACK) {
        if (FileListGetFlags(dFileTrans->fileList, fileId) & NSTACKX_FLAGS_FILE_SEND_FAIL) {
            return;
        }
        FileListSetFileSendFail(dFileTrans->fileList, fileId);
        // respond to server rst ack
        DFILE_LOGI(TAG, "Rst Frame Ack received, fileid %u", fileId);
    } else {
        DFILE_LOGE(TAG, "Rst Frame Type not supported: %u", frameType);
    }
}

static void RemoveErrorFileRetryNode(DFileTrans *dFileTrans, uint32_t fileId, uint64_t blockSequence)
{
    List *p = NULL;
    List *tmp = NULL;

    if (ListIsEmpty(&dFileTrans->retryList)) {
        return;
    }

    LIST_FOR_EACH_SAFE(p, tmp, &dFileTrans->retryList)
    {
        RetryNode *tmpRetryNode = (RetryNode *)p;
        if (tmpRetryNode->retryUnit.fileId == fileId) {
            if (tmpRetryNode->retryUnit.blockSequence <= blockSequence) {
                ListRemoveNode(p);
                free(tmpRetryNode);
                dFileTrans->retryCount--;
            } else if (tmpRetryNode->retryUnit.fileId > fileId) {
                break;
            }
        }
    }
}

static void SkipErrorFileServer(DFileTrans *dFileTrans, uint16_t fileId)
{
    uint32_t sequenceEnd = 0;
    if (fileId == 0) { /* fileid start from 1 */
        DFILE_LOGE(TAG, "tarnsId %u: fileId is 0", fileId);
        return;
    }

    uint16_t lastFileId = dFileTrans->lastFileDataRecvFileId;
    uint32_t lastBlockSequence = dFileTrans->lastFileDataSequence;

    int32_t ret = FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, fileId, &sequenceEnd);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "FileManagerGetLastSequence failed! ret %d", ret);
        return;
    }
    if (lastFileId == fileId) {
        dFileTrans->totalDataFrameCnt = dFileTrans->totalDataFrameCnt - sequenceEnd - 1 + lastBlockSequence;
        dFileTrans->lastFileDataSequence = sequenceEnd;
    } else if (lastFileId < fileId) {
        dFileTrans->totalDataFrameCnt = dFileTrans->totalDataFrameCnt - sequenceEnd - 1;
    }
    uint8_t fileSpecState = dFileTrans->fileList->list[fileId - 1].specState;
    dFileTrans->fileList->list[fileId - 1].fileError =
        (fileSpecState == DFILE_SPEC_STATE_OPEN_FAIL ? NSTACKX_EFAILED : NSTACKX_FILE_SIZE_ERROR);
    FileListSetLastBlockReceived(dFileTrans->fileList, fileId);
    FileListSetFileReceiveFail(dFileTrans->fileList, fileId);
    RemoveErrorFileRetryNode(dFileTrans, fileId, lastBlockSequence);
}

static void ServerHandleRst(DFileSession *session, RstFrame *frame, PeerInfo *peerInfo)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(RstFrame) - sizeof(DFileFrameHeader)) {
        return;
    }

    uint16_t fileId = ntohs(frame->fileId);
    uint16_t transId = ntohs(frame->header.transId);
    uint8_t frameType = frame->type;

    DFileTrans *dFileTrans = GetTransById(session, transId);
    if (dFileTrans == NULL) {
        return;
    }
    if (frameType == DFILE_RST_FRAME_TYPE_NOTIFY) {
        // respond to client error rst frame
        SkipErrorFileServer(dFileTrans, fileId);
        RstFramePara rstFramePara;
        (void)memset_s(&rstFramePara, sizeof(RstFramePara), 0, sizeof(RstFramePara));
        rstFramePara.type = DFILE_RST_FRAME_TYPE_ACK;
        rstFramePara.transId = transId;
        rstFramePara.fileId = fileId;
        int32_t ret = DFileSessionSendRstFrame(peerInfo, &rstFramePara);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u send rst ack fail", transId);
        }
        if (FileListAllFileReceived(dFileTrans->fileList)) {
            dFileTrans->allFileDataReceived = NSTACKX_TRUE;
            dFileTrans->ioWriteFinishFlag = NSTACKX_TRUE;
        }
    }

    return;
}

#ifdef DFILE_ADAPT_MTP
static void MtpRstTransfer(void *arg)
{
    MtpSession *mtpSession = ((RstTransferArgs *)arg)->session->mtpSession;
    MtpBreakQueueNode *breakNode = malloc(sizeof(MtpBreakQueueNode));
    if (breakNode == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        goto L_ERROR_SKIP;
    }

    mtpSession->dFileSession->resetFlag = NSTACKX_TRUE;
    breakNode->breakPointSize = ((RstTransferArgs *)arg)->breakPointSize;
    breakNode->breakFileId = ((RstTransferArgs *)arg)->fileId;
    breakNode->breakTransId = ((RstTransferArgs *)arg)->transId;
    breakNode->breakErrorType = ((RstTransferArgs *)arg)->errorType;
    ListInsertTail(&mtpSession->mtpBreakQueue, &breakNode->list);
    DFILE_LOGI(TAG, "Mtp session push reset info done");
L_ERROR_SKIP:
    free(arg);
}

static void MtpHandleClientRst(DFileSession *session, RstFrame *frame)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(RstFrame) - sizeof(DFileFrameHeader)) {
        return;
    }
    uint8_t frameType = frame->type;
    if (frameType == DFILE_RST_FRAME_TYPE_NOTIFY) {
        DFILE_LOGI(TAG, "Server mtp Rst Frame received");
        return;
    } else if (frameType == DFILE_RST_FRAME_TYPE_ACK) {
        // respond to server rst ack
        SemPost(&session->rstFrameAckWait);
        DFILE_LOGI(TAG, "Mtp Rst Frame Ack received");
    } else {
        DFILE_LOGE(TAG, "Rst Frame Type not supported: %u", frameType);
    }
}

static void MtpHandleServerRst(DFileSession *session, RstFrame *frame, PeerInfo *peerInfo)
{
    uint16_t payloadLength = ntohs(frame->header.length);
    if (payloadLength < sizeof(RstFrame) - sizeof(DFileFrameHeader)) {
        return;
    }
    RstTransferArgs *rstArgs = calloc(1, sizeof(RstTransferArgs));
    if (rstArgs == NULL) {
        DFILE_LOGE(TAG, "malloc fail");
        return;
    }

    uint16_t fileId = ntohs(frame->fileId);
    uint16_t transId = ntohs(frame->header.transId);
    int32_t errorType = (int32_t)ntohl(frame->errorType);
    uint8_t frameType = frame->type;
    rstArgs->session = session;
    rstArgs->breakPointSize = be64toh(frame->totalSend);
    rstArgs->fileId = fileId;
    rstArgs->transId = transId;
    rstArgs->errorType = errorType;
    if (frameType == DFILE_RST_FRAME_TYPE_NOTIFY) {
        // respond to client error rst frame
        MtpPostEvent(session->mtpSession->node, MtpRstTransfer, rstArgs);
        RstFramePara rstFramePara;
        (void)memset_s(&rstFramePara, sizeof(RstFramePara), 0, sizeof(RstFramePara));
        rstFramePara.type = DFILE_RST_FRAME_TYPE_ACK;
        rstFramePara.transId = transId;
        rstFramePara.fileId = fileId;
        int32_t ret = DFileSessionSendRstFrame(peerInfo, &rstFramePara);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u send rst ack fail", transId);
        }
    } else if (frameType == DFILE_RST_FRAME_TYPE_ACK) {
        free(rstArgs);
    } else {
        DFILE_LOGE(TAG, "Rst Frame Type not supported: %u", frameType);
        free(rstArgs);
    }
}
#endif

static void DFileSessionHandleServerRst(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }
    RstFrame *frame = (RstFrame *)dFileFrame;
    if (DecodeRstFrame(frame) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "decode session rst frame failed");
        return;
    }
#ifdef DFILE_ADAPT_MTP
    if (session->useMtpFlag == NSTACKX_TRUE) {
        MtpHandleServerRst(session, frame, peerInfo);
    } else {
        ServerHandleRst(session, frame, peerInfo);
    }
#else
    ServerHandleRst(session, frame, peerInfo);
#endif
}

static void DFileSessionHandleClientRst(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }
    RstFrame *frame = (RstFrame *)dFileFrame;
    if (DecodeRstFrame(frame) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "DecodeRstFrame failed");
        return;
    }
#ifdef DFILE_ADAPT_MTP
    if (session->useMtpFlag == NSTACKX_TRUE) {
        MtpHandleClientRst(session, frame);
    } else {
        ClientHandleRst(session, frame);
    }
#else
    ClientHandleRst(session, frame);
#endif
}

static void DFileSessionHandleRst(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        DFileSessionHandleServerRst(session, dFileFrame, peerAddr);
    } else if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        DFileSessionHandleClientRst(session, dFileFrame, peerAddr);
    }
}

#if defined DFILE_ADAPT_MTP && defined NSTACKX_DFILE_SUPPORT_MP
static PeerInfo *AllocMpPeerInfo(DFileSession *session, const struct sockaddr_in *peerAddr, const SettingFrame *frame,
    uint8_t socketIndex)
{
    PeerInfo *peerInfo = NULL;

    peerInfo = CreatePeerInfo(session, peerAddr, frame->mtu, frame->connType, socketIndex);
    if (peerInfo == NULL) {
        return NULL;
    }
    peerInfo->peerFrameSize = frame->dataFrameSize;
    peerInfo->remoteSessionId = frame->header.sessionId;
    peerInfo->state = SETTING_NEGOTIATING;
    peerInfo->isSupportMtp = frame->isSupportMtp;
    peerInfo->mtpPort = frame->mtpPort;
    ListInsertTail(&peerInfo->session->peerInfoChain, &peerInfo->list);
    return peerInfo;
}

static int32_t RefreshEncryptKey(DFileSession *session, uint8_t socketIndex)
{
    DFILE_LOGI(TAG, "RefreshEncryptKey begin");
#ifdef DFILE_ADAPT_MTP
    MtpSession *mtpSession = session->mtpSession;
    if (mtpSession->fileManager->addPathKeyLen > 0 && socketIndex <= NSTACKX_MULTI_PATH_NUM) {
        if (UpdateMtpKey(mtpSession, socketIndex) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    DFILE_LOGI(TAG, "RefreshEncryptKey success");
#else
    (void)session;
    (void)socketIndex;
#endif  /* DFILE_ADAPT_MTP */
    return NSTACKX_EOK;
}

static int32_t CreateMtpMpServerResource(PeerInfo *peerInfo, DFileSession *session)
{
    peerInfo->createMtpServerSuccess = NSTACKX_FALSE;
    if (CheckIsSupportMtp(session, 1) != NSTACKX_TRUE) {
        DFILE_LOGE(TAG, "Create mtp sock failed");
        goto CLOSE_SOCKET;
    }
    peerInfo->linkType = session->linkType[1];
    session->mtpSession->mtpSocket[1] = session->mtpSocket[1];
    if (RefreshEncryptKey(session, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "RefreshEncryptKey failed");
        goto CLOSE_SOCKET;
    }
    if (DFileMtpTransferPrepare(session->mtpSession, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dfile mtp transfer prepare failed");
        goto CLOSE_SOCKET;
    }
    if (AddMultiPathToEpoll(session->mtpSession, 1) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Register mtp session epoll task failed");
        goto CLOSE_SOCKET;
    }
    peerInfo->createMtpServerSuccess = NSTACKX_TRUE;
    return NSTACKX_EOK;
CLOSE_SOCKET:
    DFILE_LOGI(TAG, "CreateMtpMpServerResource  mtpMpPathStatus:%d",
         NSTACKX_ATOM_FETCH(&session->mtpMpPathStatus[1]));
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1],
        &expectVal, MTP_MP_PATH_DELETING)) {
        CloseInvalidPathSocketMainLoop(session, 1);
        expectVal = MTP_MP_PATH_DELETING;
        NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1],
            &expectVal, MTP_MP_PATH_NOT_INIT);
    }
    return NSTACKX_EFAILED;
}

static void DFileSessionHandleSessionMpReq(DFileSession *session, DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    SettingFrame hostSettingFrame;
    DFILE_LOGI(TAG, "handle Setting Frame, DFileSessionType %u", session->sessionType);
    (void)memset_s(&hostSettingFrame, sizeof(hostSettingFrame), 0, sizeof(hostSettingFrame));
    if (DecodeSettingFrame((SettingFrame *)dFileFrame, &hostSettingFrame) != NSTACKX_EOK || hostSettingFrame.mtu == 0) {
        return;
    }
    if (PthreadMutexLock(&session->socketLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    // mtpMpPathStatus在transfer加锁后处理，socket在主线程处理
    if (NSTACKX_ATOM_FETCH(&session->mtpMpPathStatus[1]) != MTP_MP_PATH_WORKING ||
        session->socket[1] == NULL) {
        DFILE_LOGE(TAG, "path 1 is invalid");
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }

    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(session, 1);
    if (peerInfo == NULL) {
        if (session->peerInfoCnt == NSTACKX_MULTI_PATH_NUM) {
            DFILE_LOGW(TAG, "peerInfoCnt: %u", session->peerInfoCnt);
            (void)PthreadMutexUnlock(&session->socketLock);
            return;
        }
        peerInfo = AllocMpPeerInfo(session, peerAddr, &hostSettingFrame, 1);
    }
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "peerInfo is NULL");
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }
    // 查找非法peerinfo
    if (peerInfo->settingTimeoutCnt >= MAX_NEGOTIATE_TIMEOUT_COUNT || peerInfo->state == SETTING_NEGOTIATED) {
        DFILE_LOGW(TAG, "receive more than %d Setting for one peer or state is %d, drop", MAX_NEGOTIATE_TIMEOUT_COUNT,
            peerInfo->state);
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }
    if (peerInfo->settingTimeoutCnt == 0) {
        int32_t ret = CreateMtpMpServerResource(peerInfo, session);
        if (ret != NSTACKX_EOK) {
            (void)PthreadMutexUnlock(&session->socketLock);
            return;
        }
    }
    DFileSessionSetPeerInfo(peerInfo, SETTING_NEGOTIATING, &hostSettingFrame);
    if (DFileSessionSendMpResponse(peerInfo) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dfile session send mp response failed");
    }
    peerInfo->settingTimeoutCnt++;
    (void)PthreadMutexUnlock(&session->socketLock);
    DFILE_LOGI(TAG, "DFileServer response Setting Frame. count %u", peerInfo->settingTimeoutCnt);
}

int32_t DFileSetMintpSocketNonBlocking(int mtpSocket, int nonBlocking)
{
    if (mtpSocket < 0) {
        DFILE_LOGE(TAG, "mtpSocket: %d is invalid", mtpSocket);
        return NSTACKX_EFAILED;
    }
    int flags = fcntl(mtpSocket, F_GETFL, 0);
    if (flags < 0) {
        DFILE_LOGE(TAG, "get mintp socket flags failed, errno:%d", errno);
        return NSTACKX_EFAILED;
    }
    if (nonBlocking) {
        flags = (int)(((uint32_t)flags | (uint32_t)O_NONBLOCK));
    } else {
        flags = (int)(((uint32_t)flags & ~(uint32_t)O_NONBLOCK));
    }
    if (fcntl(mtpSocket, F_SETFL, flags) < 0) {
        DFILE_LOGE(TAG, "set mintp socket flags failed, errno:%d", errno);
        return NSTACKX_EFAILED;
    }
    DFILE_LOGI(TAG, "set mintp socket flags success");
    return NSTACKX_EOK;
}

static void NotifyAddPathConnectFail(DFileSession *session, PeerInfo *peerInfo)
{
    DFileMsg msgData;
    (void)memset_s(&msgData, sizeof(msgData), 0, sizeof(msgData));
    uint64_t expectVal = MTP_MP_PATH_WORKING;
    if (NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1],
        &expectVal, MTP_MP_PATH_DELETING)) {
        CloseInvalidPathSocketMainLoop(session, 1);
        expectVal = MTP_MP_PATH_DELETING;
        NSTACKX_ATOM_CMPXHG_STRONG(&session->mtpMpPathStatus[1],
            &expectVal, MTP_MP_PATH_NOT_INIT);
    }

    msgData.errorCode = NSTACKX_EFAILED;
    NotifyMsgRecver(peerInfo->session, DFILE_ON_MP_ADD_PATH_CONNECT_FAIL, &msgData);
}

static void CleanPeerInfoTimer(PeerInfo *peerInfo)
{
    peerInfo->settingTimer->disabled = NSTACKX_TRUE;
    TimerDelete(peerInfo->settingTimer);
    peerInfo->settingTimer = NULL;
    peerInfo->settingTimeoutCnt = 0;
}

static void DFileSessionHandleSessionMpRes(DFileSession *session, DFileFrame *dFileFrame)
{
    SettingFrame hostSettingFrame;
    (void)memset_s(&hostSettingFrame, sizeof(hostSettingFrame), 0, sizeof(hostSettingFrame));
    DFILE_LOGI(TAG, "handle Setting Frame, DFileSessionType %u", session->sessionType);
    /* unsupport version */
    if (DecodeSettingFrame((SettingFrame *)dFileFrame, &hostSettingFrame) != NSTACKX_EOK || hostSettingFrame.mtu == 0) {
        return;
    }
    if (PthreadMutexLock(&session->socketLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    // mtpMpPathStatus在transfer加锁后处理，socket在主线程处理
    if (NSTACKX_ATOM_FETCH(&session->mtpMpPathStatus[1]) != MTP_MP_PATH_WORKING ||
        session->socket[1] == NULL || session->mtpSocket[1] == NULL) {
        DFILE_LOGE(TAG, "path 1 is invalid");
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }

    PeerInfo *peerInfo = SearchMpPeerInfoByIndex(session, 1);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "recv unknown peer setting, maybe be attacked");
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }
    if (peerInfo->state == SETTING_NEGOTIATED) {
        DFILE_LOGW(TAG, "state is %d, shouldn't repeated negotiation", peerInfo->state);
        (void)PthreadMutexUnlock(&session->socketLock);
        return;
    }

    if (!(hostSettingFrame.capability & NSTACKX_CAPS_MULTIPATH_MTP)) {
        DFILE_LOGE(TAG, "server can't setup");
        goto CONNECT_FAIL;
    }

    peerInfo->remoteDFileVersion = hostSettingFrame.dFileVersion;
    if (peerInfo->settingTimer != NULL) {
        CleanPeerInfoTimer(peerInfo);
    }
    DFileSessionSetPeerInfo(peerInfo, SETTING_NEGOTIATED, &hostSettingFrame);
    DFileClientUpdateDFileConfig(session, peerInfo, &hostSettingFrame);

    uint8_t skIndex = 1;
    if (RefreshEncryptKey(session, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "RefreshEncryptKey failed");
        goto CONNECT_FAIL;
    }
    if (DFileMtpTransferPrepare(session->mtpSession, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "dfile mtp transfer prepare failed");
        goto CONNECT_FAIL;
    }
    DFileSetSockTosMtp(session->mtpSession->mtpSocket[1]->sockfd, session->tos);

    if (AddMultiPathToEpoll(session->mtpSession, skIndex) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Register mtp session epoll task failed");
        goto CONNECT_FAIL;
    }
    if (peerInfo->session->hasReportMpAddPathConnSucc == NSTACKX_FALSE) {
        peerInfo->session->hasReportMpAddPathConnSucc = NSTACKX_TRUE;
        DFileNotifyPathNumberChange(session->mtpSession->dFileSession, MP_SINGLE_TO_DOUBLE,
            session->mtpSession->dFileSession->linkType[1]);
    }
    (void)PthreadMutexUnlock(&session->socketLock);
    return;
CONNECT_FAIL:
    (void)PthreadMutexUnlock(&session->socketLock);
    NotifyAddPathConnectFail(session, peerInfo);
    return;
}
#endif

static void DFileSessionHandlePeerDown(const DFileSession *session, const DFileFrame *dFileFrame,
    const struct sockaddr_in *peerAddr)
{
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        return;
    }

    uint8_t socketIndex;
    if (DecodePeerDownFrame((PeerDownFrame *)dFileFrame, &socketIndex) != NSTACKX_EOK) {
        return;
    }

    DFILE_LOGI(TAG, "MpEscape. Recv PeerDown Frame Peer:%u down. Will Close it.", socketIndex);
    peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    if (peerInfo == NULL) {
        return;
    }
    ShutDownPeer(peerInfo);
    return;
}

static bool IsCtrlMsg(DFileFrame *frame)
{
    return (frame->header.type == NSTACKX_DFILE_FILE_HEADER_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILE_HEADER_FRAME_V2 ||
        frame->header.type == NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILE_DATA_ACK_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILE_TRANSFER_DONE_ACK_FRAME ||
        frame->header.type == NSTACKX_DFILE_PEER_DOWN_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME ||
        frame->header.type == NSTACKX_DFILE_FILEID_SUCC_FRAME ||
        frame->header.type == NSTACKX_DFILE_SESSION_OPT_FRAME ||
        frame->header.type == NSTACKX_DFILE_SESSION_MP_REQUEST ||
        frame->header.type == NSTACKX_DFILE_SESSION_MP_RESPONSE
        );
}

static bool IsCtrlMsgValid(DFileSession *session, uint8_t *decryptBuff, DFileFrame *frame)
{
    DFileFrameHeader *decryptHdr = (DFileFrameHeader *)(decryptBuff + DFILE_CTRL_FRAME_TS_LEN);
    if (decryptHdr->type != frame->header.type || decryptHdr->flag != frame->header.flag ||
        decryptHdr->sessionId != frame->header.sessionId || decryptHdr->transId != frame->header.transId) {
        DFILE_LOGE(TAG, "header is not same");
        return false;
    }
    if (ntohs(decryptHdr->length) > session->maxFrameSize - sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "header length %u is too big", ntohs(decryptHdr->length));
        return false;
    }
    uint64_t timeStamp = be64toh(*(uint64_t *)decryptBuff);
    if (session->lastCtrlMsgTs != 0 && timeStamp <= session->lastCtrlMsgTs) {
        DFILE_LOGD(TAG, "timeStamp is out of bound ts is %u, last ts is %u", timeStamp, session->lastCtrlMsgTs);
        return false;
    }
    session->lastCtrlMsgTs = timeStamp;
    return true;
}

static int GetDecryptedFrame(DFileSession *session, DFileFrame *dFileFrame)
{
    if (ntohs(dFileFrame->header.length) < GCM_ADDED_LEN + DFILE_CTRL_FRAME_TS_LEN + sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "invalid len, drop it");
        return NSTACKX_EFAILED;
    }
    uint32_t decryptLen = ntohs(dFileFrame->header.length) - GCM_ADDED_LEN;
    uint8_t *decryptBuff = (uint8_t *)malloc(decryptLen);
    if (decryptBuff == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_ENOMEM;
    }
    uint32_t dataLen = AesGcmDecrypt(dFileFrame->payload, ntohs(dFileFrame->header.length), &session->cryptPara,
        decryptBuff, decryptLen);
    if (dataLen == 0) {
        free(decryptBuff);
        DFILE_LOGE(TAG, "ctrlmsg decrypt error, drop it");
        return NSTACKX_EFAILED;
    }
    if (!IsCtrlMsgValid(session, decryptBuff, dFileFrame)) {
        free(decryptBuff);
        DFILE_LOGE(TAG, "ctrlmsg is invalid, drop it");
        return NSTACKX_EFAILED;
    }
    (void)memcpy_s(dFileFrame, decryptLen - DFILE_CTRL_FRAME_TS_LEN,
        decryptBuff + DFILE_CTRL_FRAME_TS_LEN, decryptLen - DFILE_CTRL_FRAME_TS_LEN);
    free(decryptBuff);
    return NSTACKX_EOK;
}

static int32_t CheckDFileFrameLengthByType(size_t dFileFrameLength, uint8_t type)
{
    size_t minFrameLen = 0;
    if (CheckDfileType(type) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    } else if (type == NSTACKX_DFILE_RST_FRAME) {
        minFrameLen = sizeof(RstFrame);
    } else if (type == NSTACKX_DFILE_CONGESTION_CONTROL_FRAME) {
        minFrameLen = sizeof(CongestionControlFrame);
    } else if (type == NSTACKX_DFILE_FLOW_CONTROL_FRAME) {
        DFILE_LOGW(TAG, "dfile flow control frame has been discarded");
    } else if (type == NSTACKX_DFILE_PEER_DOWN_FRAME) {
        minFrameLen = sizeof(PeerDownFrame);
    } else if (type == NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME) {
        minFrameLen = sizeof(BackPressureFrame);
    } else if (type == NSTACKX_DFILE_SESSION_OPT_FRAME) {
        minFrameLen = sizeof(SessionOptFrame);
    } else {
        return NSTACKX_EOK;
    }

    if (dFileFrameLength < minFrameLen) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

#ifdef DFILE_ADAPT_MTP
static void SendMulticastNegotiateAck(PeerInfo *peerInfo, uint16_t peerTransId, uint8_t multicastCreateSuccess)
{
    uint8_t buf[NSTACKX_DEFAULT_FRAME_SIZE];
    MulticastNegotiateAck *multicastNegotiateAck = (MulticastNegotiateAck *)buf;

    size_t frameLength = sizeof(MulticastNegotiateAck);
    multicastNegotiateAck->header.type = NSTACKX_DFILE_MULTICAST_NEGOTIATE_ACK_FRAME;
    multicastNegotiateAck->header.flag = 0;
    multicastNegotiateAck->header.sessionId = 0;
    multicastNegotiateAck->header.transId = 0;
    multicastNegotiateAck->header.length = htons((uint16_t)(frameLength - DFILE_FRAME_HEADER_LEN));
    multicastNegotiateAck->peerTransId = htons(peerTransId);
    multicastNegotiateAck->multicastCreateSuccess = multicastCreateSuccess;
    int32_t ret = DFileWriteHandle(buf, frameLength, peerInfo);
    if (ret != (int32_t)frameLength) {
        DFILE_LOGE(TAG, "multicastNegotiateAck send failed, ret:%d frameLength:%d", ret, (int32_t)frameLength);
        return;
    }
    DFILE_LOGI(TAG, "MCAST send multicastNegotiateAck done");
}

static void DFileSessionHandleMulticastNegotiateFrame(DFileSession *session, DFileFrame *dFileFrame,
    struct sockaddr_in *peerAddr)
{
    uint8_t isCreateMulticastGruopSuccess = 0;
    MulticastNegotiateFrame *multicastNegotiateFrame = (MulticastNegotiateFrame *)dFileFrame;
    PeerInfo *peerInfo = SearchPeerInfoNode(session, peerAddr);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't get valid peerinfo");
        (void)memset_s(multicastNegotiateFrame->multicastKey, AES_256_KEY_LENGTH, 0, AES_256_KEY_LENGTH);
        return;
    }
    uint16_t payloadLen = ntohs(multicastNegotiateFrame->header.length);
    uint16_t peerTransId = ntohs(multicastNegotiateFrame->header.transId);
    uint8_t multicastId = multicastNegotiateFrame->multicastId;
    DFILE_LOGI(TAG, "recv multicastNegotiateFrame, len:%u, peerTransId:%u, port:%u, mcast_id:%u, keyLen:%u", 
        payloadLen, peerTransId, multicastNegotiateFrame->multicastPort, multicastId,
        multicastNegotiateFrame->multicastKeyLen);
    /* 协商成功，后续都返回成功 */
    if (session->toUseMcast) {
        isCreateMulticastGruopSuccess = 1;
        goto SEND_NEGOTIATE_ACK;
    }
    /* 协商失败，后续都返回失败 */
    if (session->mcastNegotiateTimeout) {
        isCreateMulticastGruopSuccess = 0;
        goto SEND_NEGOTIATE_ACK;
    }
    isCreateMulticastGruopSuccess =
        (DFileGrabAndCreateMulticastGroup(session, multicastNegotiateFrame) == NSTACKX_EOK);
    if (isCreateMulticastGruopSuccess) {
        (void)AddSessionToMulcastGroup(session);
        session->toUseMcast = 1;
    } else {
        session->mcastNegotiateTimeout = 1; //协商失败
    }
SEND_NEGOTIATE_ACK:
    (void)memset_s(multicastNegotiateFrame->multicastKey, AES_256_KEY_LENGTH, 0, AES_256_KEY_LENGTH);
    SendMulticastNegotiateAck(peerInfo, peerTransId, isCreateMulticastGruopSuccess);
}

static void DFileSessionHandleMulticastNegotiateAck(DFileSession *session, DFileFrame *dFileFrame)
{
    MulticastNegotiateAck *multicastNegotiateAck = (MulticastNegotiateAck *)dFileFrame;
    uint16_t payloadLen = ntohs(multicastNegotiateAck->header.length);
    uint16_t transId = ntohs(multicastNegotiateAck->peerTransId);
 
    DFILE_LOGI(TAG, "recv multicastNegotiatAck, len:%u, transId:%d", payloadLen, transId);
 
    DFileTrans *trans = SearchDFileTransNode(&(session->dFileTransChain), transId);
    if (trans == NULL) {
        DFILE_LOGE(TAG, "can't get valid trans");
        return;
    }
    if (session->mcastNegotiateAcked == NSTACKX_TRUE) {
        DFILE_LOGI(TAG, "recv duplicate negotiate ack, ignore");
        return;
    }
    uint8_t peerMulticastCreateSuccess = multicastNegotiateAck->multicastCreateSuccess;
    /* 如果协商失败，将session从组播组里删除 */
    if (!peerMulticastCreateSuccess) {
        if (session->isJoinMultiGroup) {
            McastRemoveSession(session);
        }
        DFILE_LOGI(TAG, "peer create multicast group failed");
    } else {
        session->toUseMcast = 1;
        DFILE_LOGI(TAG, "peer create multicast group suceess");
    }
    session->mcastNegotiateAcked = NSTACKX_TRUE;
}
#endif

static void ProcessDFileFrameList(DFileSession *session, List *head)
{
    int32_t handleFrameRet = NSTACKX_EOK;
    while (!ListIsEmpty(head) && !session->closeFlag) {
        QueueNode *queueNode = (QueueNode *)ListPopFront(head);
        if (queueNode == NULL) {
            continue;
        }
        DFileFrame *dFileFrame = (DFileFrame *)(queueNode->frame);
        if (dFileFrame == NULL) {
            free(queueNode);
            DFILE_LOGE(TAG, "dFileFrame is NULL");
            continue;
        }
        struct sockaddr_in *peerAddr = &queueNode->peerAddr;
        uint8_t type = dFileFrame->header.type;

        if (CheckDFileFrameLengthByType(queueNode->length, type) != NSTACKX_EOK) {
            free(queueNode);
            DFILE_LOGE(TAG, "dFileFrame length short than expected");
            continue;
        }
        if (ntohs(dFileFrame->header.length) > session->maxFrameSize - sizeof(DFileFrameHeader)) {
            DFILE_LOGE(TAG, "header length %u is too big", ntohs(dFileFrame->header.length));
            DestroyQueueNode(queueNode);
            continue;
        }

        if (CapsEncryptCtrlMsg(session) && IsCtrlMsg(dFileFrame) &&
            GetDecryptedFrame(session, dFileFrame) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get decrypted frame failed, drop this frame");
            DestroyQueueNode(queueNode);
            continue;
        }
        DFilePrintControlFrame(dFileFrame, NSTACKX_FALSE);
        if (CheckSessionType(session->sessionType) != NSTACKX_EOK) {
            handleFrameRet = NSTACKX_EFAILED;
        } else if (dFileFrame->header.type == NSTACKX_DFILE_SETTING_FRAME) {
            DFileSessionHandleSetting(session, dFileFrame, peerAddr, queueNode->socketIndex);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_RST_FRAME) {
            DFileSessionHandleRst(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_CONGESTION_CONTROL_FRAME) {
            DFileSessionHandleCongestionControl(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_FLOW_CONTROL_FRAME) {
            DFILE_LOGW(TAG, "dfile flow control frame has been discarded");
        } else if (dFileFrame->header.type == NSTACKX_DFILE_PEER_DOWN_FRAME) {
            DFileSessionHandlePeerDown(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME) {
            DFileSessionHandleBackPressure(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_SESSION_OPT_FRAME) {
            DFileSessionHandleSessionOpt(session, dFileFrame, peerAddr);
#ifdef DFILE_ADAPT_MTP
        } else if (dFileFrame->header.type == NSTACKX_DFILE_SESSION_MP_REQUEST) {
            DFileSessionHandleSessionMpReq(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_SESSION_MP_RESPONSE) {
            DFileSessionHandleSessionMpRes(session, dFileFrame);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_MULTICAST_NEGOTIATE_FRAME) {
            DFileSessionHandleMulticastNegotiateFrame(session, dFileFrame, peerAddr);
        } else if (dFileFrame->header.type == NSTACKX_DFILE_MULTICAST_NEGOTIATE_ACK_FRAME) {
            DFileSessionHandleMulticastNegotiateAck(session, dFileFrame);
#endif
        } else {
            /*
             * For NSTACKX_DFILE_FILE_DATA_FRAME, "dFileFrame" may be free when handling failed, and become invalid.
             */
            handleFrameRet = DFileSessionHandleFrame(session, dFileFrame, peerAddr);
        }

        if (handleFrameRet != NSTACKX_EOK || type != NSTACKX_DFILE_FILE_DATA_FRAME) {
            /* For FILE_DATA frame, the memory is passed to file manager. */
            free(queueNode->frame);
            queueNode->frame = NULL;
        }
        free(queueNode);
    }
    ClearDFileFrameList(head);
}

static void ReadEventHandle(void *arg)
{
    DFileSession *session = arg;
    List newHead;
    ListInitHead(&newHead);
    struct timespec before, now;
    if (!session->partReadFlag) {
        NSTACKX_ATOM_FETCH_DEC(&session->unprocessedReadEventCount);
    } else {
        ClockGetTime(CLOCK_MONOTONIC, &before);
    }
    while (session->inboundQueueSize && !session->closeFlag) {
        if (session->partReadFlag) {
            ClockGetTime(CLOCK_MONOTONIC, &now);
            if (GetTimeDiffMs(&now, &before) >= DEFAULT_WAIT_TIME_MS) {
                break;
            }
        }
        if (PthreadMutexLock(&session->inboundQueueLock) != 0) {
            DFILE_LOGE(TAG, "PthreadMutexLock error");
            return;
        }
        ListMove(&session->inboundQueue, &newHead);
        session->recvBlockNumInner += session->inboundQueueSize;
        session->inboundQueueSize = 0;
        if (PthreadMutexUnlock(&session->inboundQueueLock) != 0) {
            DFILE_LOGE(TAG, "PthreadMutexUnlock error");
            break;
        }
        ProcessDFileFrameList(session, &newHead);
    }
    ClearDFileFrameList(&newHead);
}

static void DFileReceiverUpdateSessionMeasureTime(DFileSession *session)
{
    if (session->sessionType == DFILE_SESSION_TYPE_SERVER) {
        ClockGetTime(CLOCK_MONOTONIC, &session->measureBefore);
    }
}

static void BindServerRecvThreadToTargetCpu(DFileSession *session)
{
    int32_t cpu;
    int32_t cpus = GetCpuNum();
    if (session->sessionType != DFILE_SESSION_TYPE_SERVER) {
        cpu = CPU_IDX_2;
        StartThreadBindCore(cpu);
        return;
    }
    if (cpus >= FIRST_CPU_NUM_LEVEL) {
        return;
    } else if (cpus >= SECOND_CPU_NUM_LEVEL) {
        cpu = CPU_IDX_1;
    } else if (cpus >= THIRD_CPU_NUM_LEVEL) {
        cpu = CPU_IDX_0;
    } else {
        return;
    }
    StartThreadBindCore(cpu);
}

void PostReadEventToMainLoop(DFileSession *session)
{
    if (NSTACKX_ATOM_FETCH(&(session->unprocessedReadEventCount)) >= MAX_UNPROCESSED_READ_EVENT_COUNT) {
        return;
    }
    NSTACKX_ATOM_FETCH_INC(&session->unprocessedReadEventCount);
    if (PostEvent(&session->eventNodeChain, session->epollfd, ReadEventHandle, session) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post read event failed");
        NSTACKX_ATOM_FETCH_DEC(&session->unprocessedReadEventCount);
        session->mainLoopActiveReadFlag = NSTACKX_TRUE;
    } else {
        session->mainLoopActiveReadFlag = NSTACKX_FALSE;
    }
}

static void DFileRecverPre(DFileSession *session)
{
    SetThreadName(DFFILE_RECV_THREAD_NAME);
    DFileReceiverUpdateSessionMeasureTime(session);
    SetMaximumPriorityForThread();
    SetTidToBindInfo(session, POS_RECV_THERD_START);
}

static int32_t RcverWaitSocket(DFileSession *session, uint8_t *canRead, uint8_t maxReadSize)
{
    if (session->isMultiPath == NSTACKX_FALSE) {
        if (session->acceptFlag[0] == 0) {
            return WaitSocketEvent(session, session->socket[0]->sockfd, DEFAULT_WAIT_TIME_MS, &canRead[0], NULL);
        } else {
            return WaitSocketEvent(session, session->acceptSocket[0]->sockfd, DEFAULT_WAIT_TIME_MS, &canRead[0], NULL);
        }
    } else {
        return RcverWaitSocketMp(session, DEFAULT_WAIT_TIME_MS, canRead, maxReadSize);
    }
}

static int32_t DFileSocketRecv(DFileSession *session, int8_t *canRead, uint8_t maxReadSize)
{
    if (session->isMultiPath == NSTACKX_TRUE) {
        return DFileSocketRecvMP(session, canRead, maxReadSize);
    } else {
        return DFileSocketRecvSP(session);
    }
}

int32_t DFileAcceptSocket(DFileSession *session, uint8_t index)
{
    AcceptSocketEvent();

    session->acceptSocket[index] = AcceptSocket(session->socket[index]);
    if (session->acceptSocket[index] == NULL) {
        DFILE_LOGI(TAG, "accept socket failed");
        return NSTACKX_EFAILED;
    } else {
        DFILE_LOGI(TAG, "accept socket success");
        session->acceptFlag[index] = 1;
        SetTcpKeepAlive(session->acceptSocket[index]->sockfd);
        DFileSetSockTos(session->acceptSocket[index]->sockfd, session->tos);
    }

    return NSTACKX_EOK;
}

static int GetReadSocketNums(const int8_t *canRead, uint8_t size)
{
    int count = 0;

    for (int i = 0; i < size; i++) {
        if (canRead[i] == NSTACKX_TRUE) {
            count++;
        }
    }

    return count;
}

void *DFileReceiverHandle(void *arg)
{
    DFileSession *session = arg;
    int32_t ret = NSTACKX_EAGAIN;
    uint8_t isBind = NSTACKX_FALSE;
    uint8_t maxReadSize = (session->isMultiPath) ? NSTACKX_MULTI_PATH_NUM : 1;
    int8_t *canRead = calloc(1, sizeof(uint8_t) * maxReadSize);
    if (!canRead) {
        DFILE_LOGE(TAG, "malloc fail");
        return NULL;
    }

    DFILE_LOGI(TAG, "recv thread start");
    DFileRecverPre(session);
    while (!session->closeFlag) {
        if (ret == NSTACKX_EAGAIN || !GetReadSocketNums(canRead, maxReadSize)) {
            ret = RcverWaitSocket(session, (uint8_t *)canRead, maxReadSize);
            if (ret != NSTACKX_EOK || session->closeFlag) {
                break;
            }
        }
        if (!GetReadSocketNums(canRead, maxReadSize)) {
            continue;
        }
        if (isBind == NSTACKX_FALSE && session->transFlag == NSTACKX_TRUE) {
            BindServerRecvThreadToTargetCpu(session);
            isBind = NSTACKX_TRUE;
        }

        ret = DFileSocketRecv(session, canRead, maxReadSize);
        if (ret != NSTACKX_EAGAIN && ret != NSTACKX_EOK) {
            break;
        } else if (ret == NSTACKX_EAGAIN) {
            PostReadEventToMainLoop(session);
        }
    }
    DFILE_LOGI(TAG, "Total recv blocks: direct %llu inner %llu",
               session->recvBlockNumDirect, session->recvBlockNumInner);
    if (ret < 0 && ret != NSTACKX_EAGAIN && ret != NSTACKX_PEER_CLOSE) {
        PostFatalEvent(session, ret);
    }

    DFILE_LOGI(TAG, "session %u Exit receiver thread ret %d", session->sessionId, ret);
    free(canRead);
    return NULL;
}

void DFileSetEvent(void *softObj, DFileEventFunc func)
{
    g_dfileEventFunc = func;
    (void)softObj;
}

void NSTACKX_DFileAssembleFunc(void *softObj, const DFileEvent *info)
{
    if (g_dfileEventFunc != NULL) {
        g_dfileEventFunc(softObj, info);
    }
}
