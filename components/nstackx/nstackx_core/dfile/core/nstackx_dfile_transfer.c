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

#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_dfile_frame.h"
#include "nstackx_dfile_mp.h"
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_private.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_retry.h"
#include "nstackx_dfile_session.h"
#include "nstackx_file_manager.h"
#include "nstackx_link_seq.h"
#include "nstackx_dfile.h"
#include "nstackx_file_manager_client.h"

#include "nstackx_congestion.h"
#include "nstackx_error.h"
#include "nstackx_list.h"
#include "nstackx_dfile_log.h"
#include "nstackx_timer.h"
#include "nstackx_util.h"
#include "securec.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_mtp_dpa.h"

#define TAG "nStackXDFile"

#define NSTACKX_DFILE_BACKOFF_FACTOR 2
#define TRANSFER_DONE_ACK_REPEATED_TIMES 3
#define RADIO_DIVISOR 95
#define RADIO_DIVIDEND 100
#define NSTACKX_DFILE_NOTIFY_TIMEOUT 1000
#define S_TO_US 1000000
#define US_TO_NS 1000

static uint64_t GetTotalFrameCount(DFileTrans *dFileTrans);
static int32_t StartFileManagerSenderTask(DFileTrans *dFileTrans);
static int32_t StartFileManagerReceiverTask(DFileTrans *dFileTrans);
static void SendFileTransferDoneFrame(DFileTrans *dFileTrans, DFileReceiveState *nextState);

static inline uint64_t NstackAdjustAckIntervalRatio(uint64_t num)
{
    return num * RADIO_DIVISOR / RADIO_DIVIDEND; /* (num) * 9 / 10 means ratio is 0.9 times */
}

static void ReceiverFsm(DFileTrans *dFileTrans);
static void SetSendState(DFileTrans *dFileTrans, DFileSendState nextState);
static void SetReceiveState(DFileTrans *dFileTrans, DFileReceiveState nextState);

int32_t DFileTransSendFiles(DFileTrans *trans, FileListInfo *fileListInfo)
{
    DFILE_LOGI(TAG, "transId %hu, fileNum %u", trans->transId, fileListInfo->fileNum);
    return FileListSetSendFileList(trans->session, trans->fileList, fileListInfo);
}

int32_t DFileTransAddExtraInfo(DFileTrans *trans, uint16_t pathType, uint8_t noticeFileNameType, char *userData)
{
    DFILE_LOGI(TAG, "transId %hu, pathType %hu", trans->transId, pathType);
    return FileListAddExtraInfo(trans->fileList, pathType, noticeFileNameType, userData);
}

/* DFX */
static void RecordDfxTransError(uint16_t sessionId, uint16_t errorCode)
{
    DfileDfxTempData *dfileDfxTempData = GetDfileDfxTempData(sessionId);
    if (dfileDfxTempData != NULL && dfileDfxTempData->dfileStatisticalEntry != NULL) {
        dfileDfxTempData->dfileStatisticalEntry->transferFailReason = errorCode;
        dfileDfxTempData->dfileStatisticalEntry->transferResult = TRANSFER_RESULT_FAIL;
    } else {
        LOGW(TAG, "dfileDfxTempData or dfileStatisticalEntry is null");
    }
}

void DFileCopyTransMsg(struct DFileTrans *dFileTrans, DFileTransMsg *oldMsg)
{
    if (!dFileTrans->isTotalBytesUpdated) {
        DFILE_LOGI(TAG, "isTotalBytesUpdated set true, transId %hu totalBytes %llu bytesTransferred %llu",
            oldMsg->transferUpdate.transId, oldMsg->transferUpdate.totalBytes, oldMsg->transferUpdate.bytesTransferred);
        dFileTrans->isTotalBytesUpdated = true;
    }
    dFileTrans->transMsg.transferUpdate.transId = oldMsg->transferUpdate.transId;
    dFileTrans->transMsg.transferUpdate.totalBytes = oldMsg->transferUpdate.totalBytes;
    dFileTrans->transMsg.transferUpdate.bytesTransferred = oldMsg->transferUpdate.bytesTransferred;
    dFileTrans->transMsg.transferUpdate.mcastBytesTransferred = oldMsg->transferUpdate.mcastBytesTransferred;
}

void ReviewSuccessMsg(const DFileTrans *dFileTrans, DFileTransMsgType *msgType,
    DFileTransMsg *msg, char *files[])
{
    if (*msgType != DFILE_TRANS_MSG_FILE_SENT && *msgType != DFILE_TRANS_MSG_FILE_RECEIVED) {
        return;
    }
    if (*msgType == DFILE_TRANS_MSG_FILE_SENT) {
        if (msg->fileList.fileNum == 0) {
            msg->fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
            FileListGetNames(dFileTrans->fileList, files, &msg->fileList.fileNum,
                             dFileTrans->fileList->noticeFileNameType);
            msg->fileList.files = (const char **)files;
            msg->errorCode = NSTACKX_EFAILED;
            /*
             * Both DFILE_TRANS_MSG_FILE_SENT and DFILE_TRANS_MSG_FILE_SEND_FAIL are ending status, which means that
             * the trans will be destroyed in DTransMsgReceiver(). So DFILE_TRANS_MSG_FILE_SENT can be changed to
             * DFILE_TRANS_MSG_FILE_SEND_FAIL directly.
             */
            *msgType = DFILE_TRANS_MSG_FILE_SEND_FAIL;
            DFILE_LOGI(TAG, "transId %u: no success file", dFileTrans->transId);
        }
    }
    if (*msgType == DFILE_TRANS_MSG_FILE_RECEIVED) {
        if (msg->fileList.fileNum == 0) {
            msg->fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
            FileListGetNames(dFileTrans->fileList, files, &msg->fileList.fileNum, NOTICE_FILE_NAME_TYPE);
            msg->fileList.files = (const char **)files;
            msg->errorCode = NSTACKX_EFAILED;
            /*
             * DFILE_TRANS_MSG_FILE_RECEIVED isn't an ending status, so it can't be changed to the ending status
             * DFILE_TRANS_MSG_FILE_RECEIVE_FAIL directly.
             */
            *msgType = DFILE_TRANS_MSG_FILE_RECEIVED_TO_FAIL;
            DFILE_LOGI(TAG, "transId %u: no success file", dFileTrans->transId);
        }
    }
}

static void NotifyTransProgress(DFileTrans *dFileTrans, uint64_t bytesTransferred)
{
    DFileTransMsg transMsg;
    char *files[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    (void)memset_s(&transMsg, sizeof(transMsg), 0, sizeof(transMsg));
    transMsg.transferUpdate.transId = dFileTrans->transId;
    transMsg.transferUpdate.totalBytes = dFileTrans->totalBytes;
    transMsg.transferUpdate.bytesTransferred = bytesTransferred;
    transMsg.fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
    transMsg.fileList.userData = dFileTrans->fileList->userData;
    transMsg.fileList.transId = dFileTrans->transId;
    FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum, NOTICE_FILE_NAME_TYPE);
    transMsg.fileList.files = (const char **)files;
    dFileTrans->msgReceiver(dFileTrans, DFILE_TRANS_MSG_IN_PROGRESS, &transMsg);
}

void NotifyTransMsg(DFileTrans *dFileTrans, DFileTransMsgType msgType)
{
    if (dFileTrans->msgReceiver == NULL) {
        return;
    }

    DFileTransMsg transMsg;
    char *files[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    (void)memset_s(&transMsg, sizeof(transMsg), 0, sizeof(transMsg));
    transMsg.fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
    transMsg.fileList.userData = dFileTrans->fileList->userData;
    transMsg.fileList.transId = dFileTrans->transId;

    switch (msgType) {
        case DFILE_TRANS_MSG_FILE_LIST_RECEIVED:
            FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum, NOTICE_FILE_NAME_TYPE);
            transMsg.fileList.files = (const char **)files;
            break;
        case DFILE_TRANS_MSG_FILE_RECEIVED:
            FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum, NOTICE_FILE_NAME_TYPE);
            transMsg.fileList.completeFileNum = dFileTrans->fileList->completeFileNum;
            transMsg.fileList.files = (const char **)files;
            break;
        case DFILE_TRANS_MSG_FILE_SENT:
            FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum,
                             dFileTrans->fileList->noticeFileNameType);
            transMsg.fileList.completeFileNum = dFileTrans->fileList->completeFileNum;
            transMsg.fileList.files = (const char **)files;
            break;
        case DFILE_TRANS_MSG_FILE_RECEIVE_FAIL:
            /*
             * May encounter failure durinng HEADER stage, and not all the file names are received. In this case, we
             * don't provide the file list.
             */
            transMsg.fileList.fileNum = 0;
            if (FileListAllFileNameReceived(dFileTrans->fileList)) {
                transMsg.fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
                FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum, NOTICE_FILE_NAME_TYPE);
                transMsg.fileList.files = (const char **)files;
            }
            transMsg.errorCode = ConvertTransError(dFileTrans->errorCode);
            break;
        case DFILE_TRANS_MSG_FILE_SEND_FAIL:
            FileListGetNames(dFileTrans->fileList, files, &transMsg.fileList.fileNum,
                             dFileTrans->fileList->noticeFileNameType);
            transMsg.fileList.files = (const char **)files;
            transMsg.errorCode = ConvertTransError(dFileTrans->errorCode);
            break;
        default:
            break;
    }
    ReviewSuccessMsg(dFileTrans, &msgType, &transMsg, files);
    dFileTrans->msgReceiver(dFileTrans, msgType, &transMsg);
}

/* To post message when come to end */
static void DFileTransNotifyEndMsg(DFileTrans *dFileTrans)
{
    if (dFileTrans->isSender) {
        if (dFileTrans->sendState == STATE_SEND_FILE_FAIL) {
            NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SEND_FAIL);
        } else if (dFileTrans->sendState == STATE_SEND_FILE_DONE) {
            NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SENT);
        }
    } else {
        if (dFileTrans->recvState == STATE_RECEIVE_FILE_FAIL) {
            NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_RECEIVE_FAIL);
        } else if (dFileTrans->recvState == STATE_RECEIVE_FILE_DONE) {
            NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_END);
        }
    }
}

static uint8_t DFileTransStateFinished(DFileTrans *dFileTrans)
{
    if ((dFileTrans->isSender &&
        (dFileTrans->sendState == STATE_SEND_FILE_FAIL || dFileTrans->sendState == STATE_SEND_FILE_DONE)) ||
        (!dFileTrans->isSender &&
        (dFileTrans->recvState == STATE_RECEIVE_FILE_FAIL || dFileTrans->recvState == STATE_RECEIVE_FILE_DONE))) {
        return NSTACKX_TRUE;
    }

    return NSTACKX_FALSE;
}

static inline void ExtendTimeout(uint32_t *timeout, uint32_t maxTimeout)
{
    if (*timeout < maxTimeout) {
        *timeout *= NSTACKX_DFILE_BACKOFF_FACTOR;
        if (*timeout > maxTimeout) {
            *timeout = maxTimeout;
        }
    }
}

static void TcpSenderNoFileHeaderConfirmFsm(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    int32_t ret = StartFileManagerSenderTask(dFileTrans);
    if (ret == NSTACKX_EOK) {
        *nextState = STATE_SEND_FILE_DATA_ONGOING;
    } else {
        *nextState = STATE_SEND_FILE_FAIL;
        dFileTrans->errorCode = DFILE_TRANS_INTERNAL_ERROR;
        RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_INTERNAL_ERROR);
    }
}

static int32_t SendFrameViaSendBlockListInner(DFileTrans *trans, PeerInfo *peerInfo)
{
    SendBlockFrameListPara *para = NULL;
    FileDataFrame *fakeDataFrame = calloc(1, trans->sendBufferLength);
    if (fakeDataFrame == NULL) {
        return NSTACKX_ENOMEM;
    }

    FileListTask *fakeSendTask = malloc(sizeof(FileListTask));
    if (fakeSendTask == NULL) {
        free(fakeDataFrame);
        return NSTACKX_EFAILED;
    }

    if (memcpy_s(fakeDataFrame, trans->sendBufferLength,
        trans->sendBuffer, trans->sendBufferLength) != EOK) {
        free(fakeDataFrame);
        free(fakeSendTask);
        return NSTACKX_EFAILED;
    }
    fakeDataFrame->header.transId = htons(trans->transId);
    fakeDataFrame->header.type = NSTACKX_DFILE_FILE_HEADER_FRAME;

    fakeSendTask->bindedSendBlockListIdx = GetTargetSendBlockListIdx(trans->fileManager, peerInfo->socketIndex);
    fakeSendTask->socketIndex = peerInfo->socketIndex;
    para = &trans->fileManager->sendBlockFrameListPara[fakeSendTask->bindedSendBlockListIdx];
    SemPost(&para->semBlockListNotFull);
    uint8_t isAdded = PushSendBlockFrame(trans->fileManager, fakeSendTask, fakeDataFrame);
    if (isAdded != NSTACKX_TRUE) {
        free(fakeDataFrame);
        free(fakeSendTask);
        return NSTACKX_EFAILED;
    }

    free(fakeSendTask);
    return NSTACKX_EOK;
}

static int32_t SendFrameViaSendBlockList(DFileTrans *dFileTrans)
{
    int32_t ret = NSTACKX_EFAILED;
    List *cur = NULL;
    DFileSession *session = dFileTrans->session;

    if (!CapsMpLinkSeq(session)) {
        return SendFrameViaSendBlockListInner(dFileTrans, dFileTrans->context);
    }
    LIST_FOR_EACH(cur, &session->peerInfoChain) {
        PeerInfo *peerInfo = (PeerInfo *)cur;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        ret = SendFrameViaSendBlockListInner(dFileTrans, peerInfo);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGI(TAG, "SendFrameViaSendBlockListInner failed");
            break;
        }
    }
    return ret;
}

static void SendFileHeader(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    uint32_t fileNum;
    int32_t ret;

    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    if (dFileTrans->fileList->tarFlag == NSTACKX_TRUE) {
        fileNum = 1;
    } else {
        fileNum = FileListGetNum(dFileTrans->fileList);
    }
    do {
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
        (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
        int32_t lastEncodeHeaderFileId = dFileTrans->lastSentHeaderFileId;
        if (CapsEmptyDir(dFileTrans->session)) {
            EncodeFileHeaderFrameV2(dFileTrans->fileList, &lastEncodeHeaderFileId, encodeBuff,
                encodeLen, &dFileTrans->sendBufferLength);
        } else {
            EncodeFileHeaderFrame(dFileTrans->fileList, &lastEncodeHeaderFileId, encodeBuff,
                encodeLen, &dFileTrans->sendBufferLength);
        }
        if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get encrypt frame failed");
            *nextState = STATE_SEND_FILE_FAIL;
            break;
        }

        if (CapsTcpNoRtt(dFileTrans->session)) {
            /* TCP no_rtt. make sure header frame is sent before data. */
            ret = SendFrameViaSendBlockList(dFileTrans);
        } else {
            struct iovec iov = {
                .iov_base = dFileTrans->sendBuffer,
                .iov_len = dFileTrans->sendBufferLength,
            };
            ret = SendFrame(dFileTrans, &iov, dFileTrans->context, nextState, NULL);
        }
        if (ret != NSTACKX_EOK) {
            break;
        }

        DFILE_LOGI(TAG, "transId %hu send header successfully. len %zu lastEncodeHeaderFileId %d, fileNum %u",
                   dFileTrans->transId, dFileTrans->sendBufferLength, lastEncodeHeaderFileId, fileNum);

        dFileTrans->lastSentHeaderFileId = lastEncodeHeaderFileId;
        if (dFileTrans->lastSentHeaderFileId == (int32_t)fileNum) {
            *nextState = STATE_WAIT_FOR_FILE_HEADER_CONFIRM;
            if (CapsTcpNoRtt(dFileTrans->session)) {
                TcpSenderNoFileHeaderConfirmFsm(dFileTrans, nextState);
            }
            break;
        }
    } while (NSTACKX_TRUE);
}

static void RemoveRstNode(DFileTrans *dFileTrans)
{
    List *tmp = NULL;
    List *p = NULL;

    LIST_FOR_EACH_SAFE(p, tmp, &dFileTrans->resetList) {
        ResetNode *tmpResetNode = (ResetNode *)p;
        uint16_t fileId = tmpResetNode->fileId;
        if (FileListGetFlags(dFileTrans->fileList, fileId) & NSTACKX_FLAGS_FILE_SEND_FAIL) {
            ListRemoveNode(p);
            free(tmpResetNode);
        }
    }
}

static void SendRstFrame(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    PeerInfo *peerInfo = dFileTrans->context;
    List *pos = NULL;
    if (ListIsEmpty(&dFileTrans->resetList)) {
        *nextState = STATE_SEND_FILE_DATA_ONGOING;
        return;
    }

    RemoveRstNode(dFileTrans);

    LIST_FOR_EACH(pos, &dFileTrans->resetList) {
        ResetNode *node = (ResetNode *)pos;
        struct timespec now;
        ClockGetTime(CLOCK_MONOTONIC, &now);

        uint32_t spendTime = GetTimeDiffMs(&now, &node->startTs);
        if (spendTime < NSTACKX_MAX_WAIT_RST_ACK_TIMEOUT * MSEC_TICKS_PER_SEC && node->sendTimes != 0) {
            continue;
        }

        if (node->sendTimes >= NSTACKX_MAX_WAIT_RST_ACK_RETRY_CNT) {
            *nextState = STATE_SEND_FILE_FAIL;
            break;
        }

        RstFramePara rstFramePara;
        (void)memset_s(&rstFramePara, sizeof(RstFramePara), 0, sizeof(RstFramePara));
        rstFramePara.type = DFILE_RST_FRAME_TYPE_NOTIFY;
        rstFramePara.transId = dFileTrans->transId;
        rstFramePara.fileId = node->fileId;

        int32_t ret = DFileSessionSendRstFrame(peerInfo, &rstFramePara);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u send rst frame fail", dFileTrans->transId);
            *nextState = STATE_SEND_FILE_FAIL;
            return;
        }
        ClockGetTime(CLOCK_MONOTONIC, &node->startTs);
        node->sendTimes++;
    }
}

static void SkipErrorFiles(DFileTrans *dFileTrans, uint32_t fileId)
{
    if (FileListGetFlags(dFileTrans->fileList, fileId) & NSTACKX_FLAGS_FILE_SEND_FAIL) {
        return;
    }
    ResetNode *resetNode = malloc(sizeof(ResetNode));
    if (resetNode == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        goto L_ERROR_SKIP;
    }
    resetNode->fileId = fileId;
    resetNode->sendTimes = 0;
    ClockGetTime(CLOCK_MONOTONIC, &resetNode->startTs);
    ListInsertTail(&dFileTrans->resetList, &resetNode->list);
    SetSendState(dFileTrans, STATE_SEND_RST_FRAME);
    DFILE_LOGI(TAG, "send file continue");
    return;
L_ERROR_SKIP:
    SetSendState(dFileTrans, STATE_SEND_FILE_FAIL);
    NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SEND_FAIL);
    return;
}

void FileManagerSenderMsgHandler(uint16_t fileId, FileManagerMsgType msgType, FileManagerMsg *msg,
                                 DFileTrans *dFileTrans)
{
    char *files[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    if (dFileTrans == NULL) {
        return;
    }
    if (msgType == FILE_MANAGER_SEND_PROCESSING) {
        FileListSetFileSendProcessing(dFileTrans->fileList, fileId);
        return;
    }
    if (msgType != FILE_MANAGER_TRANS_IN_PROGRESS) {
        DFILE_LOGI(TAG, "transId %u, Sender: File Id %u got message (%d) from file manager, code %d",
                   dFileTrans->transId, fileId, msgType, (msgType == FILE_MANAGER_SEND_FAIL) ? msg->errorCode : 0);
    }

    if (msgType == FILE_MANAGER_TRANS_IN_PROGRESS) {
        msg->fileList.fileNum = NSTACKX_DFILE_MAX_FILE_NUM;
        msg->fileList.userData = dFileTrans->fileList->userData;
        msg->fileList.transId = dFileTrans->transId;
        FileListGetNames(dFileTrans->fileList, files, &msg->fileList.fileNum, dFileTrans->fileList->noticeFileNameType);
        msg->fileList.files = (const char **)files;
        dFileTrans->msgReceiver(dFileTrans, DFILE_TRANS_MSG_IN_PROGRESS, msg);
        return;
    }
    if (msgType == FILE_MANAGER_SEND_FAIL) {
        if (dFileTrans->session->clearPolicy != CLEAR_POLICY_ALL) {
            if (msg->errorCode == FILE_MANAGER_FILE_SIZE_ERROR) {
                dFileTrans->fileList->list[fileId - 1].fileError = NSTACKX_FILE_SIZE_ERROR;
                SkipErrorFiles(dFileTrans, fileId);
                return;
            } else if (msg->errorCode == FILE_MANAGER_FILE_EACCES) {
                dFileTrans->fileList->list[fileId - 1].fileError = NSTACKX_EFAILED;
                SkipErrorFiles(dFileTrans, fileId);
                return;
            }
        }
        dFileTrans->errorCode = msg->errorCode == FILE_MANAGER_FILE_SIZE_ERROR ?
            DFILE_TRANS_FILE_SIZE_ERROR : DFILE_TRANS_FILE_SEND_TASK_ERROR;
        SetSendState(dFileTrans, STATE_SEND_FILE_FAIL);
        NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SEND_FAIL);
    }
}

static void FileManagerTransMsgHandler(uint16_t fileId, FileManagerMsgType msgType, FileManagerMsg *msg, void *context,
    uint16_t transId)
{
    DFileSession *session = (DFileSession *)context;
    List *pos = NULL;
    DFileTrans *dFileTrans = NULL;
    uint8_t isFound = NSTACKX_FALSE;
    if (session == NULL || session->closeFlag) {
        return;
    }
    LIST_FOR_EACH(pos, &session->dFileTransChain) {
        dFileTrans = (DFileTrans *)pos;
        if (dFileTrans != NULL && dFileTrans->transId == transId) {
            isFound = NSTACKX_TRUE;
            break;
        }
    }
    if (!isFound) {
        DFILE_LOGE(TAG, "can't get valid trans %u to send msg", transId);
        return;
    }
    if (dFileTrans->isSender) {
        FileManagerSenderMsgHandler(fileId, msgType, msg, dFileTrans);
    } else {
        FileManagerReceiverMsgHandler(fileId, msgType, msg, dFileTrans);
    }
}

static int32_t StartFileManagerSenderTask(DFileTrans *dFileTrans)
{
    FileListMsgPara msgPara;
    uint32_t i;
    FileList *fileList = dFileTrans->fileList;
    if (dFileTrans->fileManagerTaskStarted) {
        return NSTACKX_EOK;
    }
    uint16_t fileNum = FileListGetNum(fileList);
    if (fileNum > NSTACKX_DFILE_MAX_FILE_NUM) {
        DFILE_LOGE(TAG, "too many files: %u", fileNum);
        return NSTACKX_ENOMEM;
    }
    SendFileListInfo *sendFileListInfo = malloc(sizeof(SendFileListInfo));
    if (sendFileListInfo == NULL) {
        return NSTACKX_ENOMEM;
    }

    (void)memset_s(sendFileListInfo, sizeof(SendFileListInfo), 0, sizeof(SendFileListInfo));
    (void)memset_s(&msgPara, sizeof(msgPara), 0, sizeof(msgPara));

    for (i = 0; i < FileListGetNum(fileList); i++) {
        sendFileListInfo->fileList[i] = fileList->list[i].fullFileName;
        sendFileListInfo->fileSize[i] = fileList->list[i].fileSize;
        sendFileListInfo->startOffset[i] = fileList->list[i].startOffset;
        sendFileListInfo->specState[i] = fileList->list[i].specState;
    }

    if (fileList->tarFlag == NSTACKX_TRUE) {
        sendFileListInfo->fileList[i] = fileList->tarFile;
    }
    sendFileListInfo->transId = dFileTrans->transId;
    sendFileListInfo->fileNum = FileListGetNum(fileList);
    sendFileListInfo->tarFlag = fileList->tarFlag;
    sendFileListInfo->smallFlag = fileList->smallFlag;
    msgPara.msgReceiver = FileManagerTransMsgHandler;
    msgPara.context = dFileTrans->session;
    int32_t ret = FileManagerSendFileTask(dFileTrans->fileManager, sendFileListInfo, &msgPara);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Start send file task fail %d", ret);
        free(sendFileListInfo);
        return ret;
    }
    dFileTrans->fileManagerTaskStarted = NSTACKX_TRUE;
    dFileTrans->totalDataFrameCnt = GetTotalFrameCount(dFileTrans);
    free(sendFileListInfo);
    return NSTACKX_EOK;
}

static void WaitForFileHeaderConfirmPrepare(DFileTrans *dFileTrans)
{
    dFileTrans->lastSentHeaderFileId = -1;
    if (dFileTrans->headerRetryCnt == 0) {
        dFileTrans->timeout = dFileTrans->config.maxRtt;
    } else {
        ExtendTimeout(&dFileTrans->timeout, dFileTrans->config.maxFileHeaderConfirmFrameTimeout);
    }
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
}

static void WaitForFileHeaderConfirm(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    if (FileListAllFileNameAcked(dFileTrans->fileList)) {
        int32_t ret = StartFileManagerSenderTask(dFileTrans);
        if (ret == NSTACKX_EOK) {
            *nextState = STATE_SEND_FILE_DATA_ONGOING;
        } else {
            *nextState = STATE_SEND_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_INTERNAL_ERROR;
            RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_INTERNAL_ERROR);
        }
        return;
    }

    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        if (dFileTrans->headerRetryCnt > dFileTrans->config.maxCtrlFrameRetryCnt) {
            *nextState = STATE_SEND_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_FILE_HEADER_CONFIRM_TIMEOUT;
            WaitFileHeaderTimeoutEvent(dFileTrans->errorCode);
            RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_FILE_HEADER_CONFIRM_TIMEOUT);
            return;
        }
        dFileTrans->headerRetryCnt++;
        *nextState = STATE_SEND_FILE_HEADER_ONGOING;
    }
}

static void SendFileBlockPrepare(DFileTrans *dFileTrans)
{
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    dFileTrans->timeout = dFileTrans->config.initialAckInterval;
    NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SEND_DATA);
}

static void SendFileDataOngoing(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    if (dFileTrans->fileTransferDoneReceived) {
#ifdef DFILE_ADAPT_MTP
        if (dFileTrans->session->useMtpFlag && dFileTrans->session->mtpSession->isDpaEnable &&
            !dFileTrans->allFileEmpty) {
            if (!dFileTrans->dpaNotifyMainLoopDone) {
                DFILE_LOGI(TAG, "trans id %d wait for dpa finish", dFileTrans->transId);
                *nextState = STATE_WAIT_FOR_DPA_FINISH;
            } else {
                *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
                dFileTrans->dpaNotifyMainLoopDone = false;
            }
        } else {
            *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
        }
#else
        *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
#endif
        return;
    }

    if (FileManagerIsLastBlockRead(dFileTrans->fileManager, dFileTrans->transId)) {
        *nextState = STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME;
        if (CapsTcpNoRtt(dFileTrans->session) && !dFileTrans->session->isMultiPath) {
            if (FileManagerStopTask(dFileTrans->fileManager, dFileTrans->transId, FILE_LIST_TRANSFER_FINISH) !=
                NSTACKX_EOK) {
                DFILE_LOGE(TAG, "transId %u FileManagerStopTask failed", dFileTrans->transId);
            }
            StartPendingTrans(dFileTrans->session, dFileTrans->fileList->smallFlag);
        }
    }
#ifdef DFILE_ADAPT_MTP
    if (dFileTrans->session->useMtpFlag == NSTACKX_TRUE) {
        return;
    }
#endif
    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        if (!CapsTcp(dFileTrans->session)) {
            dFileTrans->lostAckCnt++;
            DFILE_LOGW(TAG, "transId %u Sender lost ACK count %u totalRecvBlocks %llu inboundQueueSize %llu",
                       dFileTrans->transId, dFileTrans->lostAckCnt,
                       NSTACKX_ATOM_FETCH(&(dFileTrans->session->totalRecvBlocks)),
                       dFileTrans->session->inboundQueueSize);
            if (dFileTrans->lostAckCnt >= dFileTrans->config.maxAckCnt) {
                *nextState = STATE_SEND_FILE_FAIL;
                dFileTrans->errorCode = DFILE_TRANS_FILE_DATA_ACK_TIMEOUT;
                RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_FILE_DATA_ACK_TIMEOUT);
                DFILE_LOGW(TAG, "transId %u Sender lost too many ACK count", dFileTrans->transId);
                AckLossEvent(dFileTrans->lostAckCnt);
                return;
            }
            AdjustClientSendRateByAckDrop((PeerInfo *)(dFileTrans->context), dFileTrans->lostAckCnt);
        }

        /* Update timestamp */
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
        return;
    }
}

static bool TimeStampBefore(struct timespec *a, struct timespec *b)
{
    if (a->tv_sec < b->tv_sec) {
        return true;
    }
    if (a->tv_sec > b->tv_sec) {
        return false;
    }
    return a->tv_nsec < b->tv_nsec;
}

static void HandleTimeout(DFileTrans *trans)
{
    PeerInfo *peerInfo = trans->context;
    uint8_t socketIndex = peerInfo->socketIndex;

    if (CapsMpLinkSeq(trans->session)) {
        uint8_t otherSocketIndex = GetOtherSocketIndex(socketIndex);
        PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherSocketIndex, trans->session);
        if (otherPeerInfo == NULL) {
            DFILE_LOGE(TAG, "get otherPeerInfo failed, socket index:%hhu", otherSocketIndex);
            HandlePeerDown(trans->session, socketIndex, NSTACKX_ETIMEOUT);
            return;
        }
        if (TimeStampBefore(&otherPeerInfo->timeStamp, &peerInfo->timeStamp)) {
            socketIndex = otherSocketIndex;
            ClockGetTime(CLOCK_MONOTONIC, &otherPeerInfo->timeStamp);
        } else {
            ClockGetTime(CLOCK_MONOTONIC, &peerInfo->timeStamp);
        }
    }
    DFILE_LOGI(TAG, "peerInfo->socketIndex %hhu socketIndex %hhu", peerInfo->socketIndex, socketIndex);
    HandlePeerDown(trans->session, socketIndex, NSTACKX_ETIMEOUT);
}

static void WaitForFileTransferDonePrepare(DFileTrans *dFileTrans)
{
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    dFileTrans->timeout = NSTACKX_MAX_WAIT_TRANSFER_DONE_TIMEOUT;
}

static void WaitForFileTransferDoneFrame(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    DFileSession *session = dFileTrans->session;
    int ret;

    if (dFileTrans->fileTransferDoneReceived) {
#ifdef DFILE_ADAPT_MTP
        if (dFileTrans->session->useMtpFlag && dFileTrans->session->mtpSession->isDpaEnable &&
            !dFileTrans->allFileEmpty) {
            if (!dFileTrans->dpaNotifyMainLoopDone) {
                DFILE_LOGI(TAG, "trans id %d wait for dpa finish", dFileTrans->transId);
                *nextState = STATE_WAIT_FOR_DPA_FINISH;
            } else {
                *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
                dFileTrans->dpaNotifyMainLoopDone = false;
            }
        } else {
            *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
        }
#else
        *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
        if (CapsTcpNoRtt(dFileTrans->session)) {
            for (uint32_t i = 1; i <= dFileTrans->fileList->num; i++) {
                FileListSetFileSendSuccess(dFileTrans->fileList, (uint16_t)i);
            }
            *nextState = STATE_SEND_FILE_DONE;
        }
#endif
    }

    if (session->isMultiPath && GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        if (session->mpSingleMode == MP_SINGLE_MODE_OFF) {
            HandleTimeout(dFileTrans);
        }
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
        if (CapsTcpNoRtt(session) && !CapsLinkSeq(session)) {
            dFileTrans->lastSentHeaderFileId = -1;
            SendFileHeader(dFileTrans, nextState);
#ifdef ABM_SWITCH
            ret = FileManagerResetSendOutSet(dFileTrans->fileManager, 1, 0, dFileTrans->transId,
                dFileTrans->session->abmSwitchStatus);
#else
            ret = FileManagerResetSendOutSet(dFileTrans->fileManager, 1, 0, dFileTrans->transId);
#endif
            DFILE_LOGI(TAG, "transId %u RetransFile fileId 1 sequenceId 0, RetransNode count %d",
                       dFileTrans->transId, ret);
        }
    }

    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        *nextState = STATE_SEND_FILE_FAIL;
        dFileTrans->errorCode = DFILE_TRANS_TRANSFER_DONE_TIMEOUT;
        RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_TRANSFER_DONE_TIMEOUT);
        return;
    }

    /* Need to re-send data block. */
    if (!FileManagerIsLastBlockRead(dFileTrans->fileManager, dFileTrans->transId)) {
        *nextState = STATE_SEND_FILE_DATA_ONGOING;
        return;
    }
}

static int32_t AddNodeToTransferDoneAckList(DFileTrans *dFileTrans)
{
    TransferDoneAckNode *transferDoneAckNode = calloc(1, sizeof(TransferDoneAckNode));
    if (transferDoneAckNode == NULL) {
        DFILE_LOGE(TAG, "transferDoneAckNode calloc failed");
        return NSTACKX_ENOMEM;
    }
    transferDoneAckNode->sendBuff = calloc(1, dFileTrans->sendBufferLength);
    if (transferDoneAckNode->sendBuff == NULL) {
        DFILE_LOGE(TAG, "transferDoneAckNode->sendBuff calloc failed");
        free(transferDoneAckNode);
        return NSTACKX_ENOMEM;
    }
    transferDoneAckNode->transId = dFileTrans->transId;
    transferDoneAckNode->sendNum = MAX_SEND_TRANSFERDONE_ACK_FRAME_COUNT;
    transferDoneAckNode->peerInfo = dFileTrans->context;
    (void)memcpy_s(transferDoneAckNode->sendBuff, dFileTrans->sendBufferLength,
        dFileTrans->sendBuffer, dFileTrans->sendBufferLength);
    transferDoneAckNode->sendBufferLength = dFileTrans->sendBufferLength;
    if (MutexListAddNode(&dFileTrans->session->transferDoneAckList, &transferDoneAckNode->list, 0) != NSTACKX_EOK) {
        free(transferDoneAckNode->sendBuff);
        free(transferDoneAckNode);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void SendFileTransferDoneAckFrame(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    uint32_t i;
    PeerInfo *peerInfo = dFileTrans->context;
    /**
     * Old peers reject late type-7 frames (trans already deleted) with EFAILED and
     * re-queue them at the head of their inbound list, starving all following frames
     * (e.g. the next FILE_HEADER, see send_four_450M_file). They are always TCP where
     * a single ACK is delivered reliably, and if it gets lost the receiver re-sends
     * TRANSFER_DONE which re-enters this state, so repeating and list-based resend
     * can be skipped. Local build version is intentionally not checked: whether the
     * peer can process the frame depends solely on the peer's version.
     */
    bool oldTcpPeer = CapsTcp(dFileTrans->session) && peerInfo->remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION;
    uint32_t repeatedTimes = oldTcpPeer ? 1 : TRANSFER_DONE_ACK_REPEATED_TIMES;
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    EncodeFileTransferDoneAckFrame(encodeBuff, encodeLen, dFileTrans->transId, &dFileTrans->sendBufferLength);

    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        *nextState = STATE_SEND_FILE_FAIL;
        return;
    }
    for (i = 0; i < repeatedTimes; i++) {
        struct iovec iov = {
            .iov_base = dFileTrans->sendBuffer,
            .iov_len = dFileTrans->sendBufferLength,
        };
        int32_t ret = SendFrame(dFileTrans, &iov, dFileTrans->context, nextState, NULL);
        if (ret != NSTACKX_EOK) {
            break;
        }
    }
    if (oldTcpPeer) {
        DFILE_LOGI(TAG, "old peer over tcp, send done ack once only, transId %u session %d",
            dFileTrans->transId, dFileTrans->session->sessionId);
    } else {
#ifdef DFILE_ADAPT_MTP
        if (!dFileTrans->session->useMtpFlag && AddNodeToTransferDoneAckList(dFileTrans) != NSTACKX_EOK) {
            return;
        }
#else
        if (AddNodeToTransferDoneAckList(dFileTrans) != NSTACKX_EOK) {
            return;
        }
#endif
        DFILE_LOGI(TAG, "transferDoneAckNode add transId %u session %d", dFileTrans->transId,
            dFileTrans->session->sessionId);
    }
    if (i == 0) {
        return;
    }

    *nextState = STATE_SEND_FILE_DONE;
}

static void SetSendState(DFileTrans *dFileTrans, DFileSendState nextState)
{
    if (dFileTrans->sendState == nextState) {
        return;
    }

    switch (nextState) {
        case STATE_WAIT_FOR_FILE_HEADER_CONFIRM:
            WaitForFileHeaderConfirmPrepare(dFileTrans);
            break;
        case STATE_SEND_FILE_DATA_ONGOING:
            SendFileBlockPrepare(dFileTrans);
            break;
        case STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME:
            WaitForFileTransferDonePrepare(dFileTrans);
            break;
        default:
            break;
    }

    if (dFileTrans->sendState >= STATE_SEND_FILE_TRANSFER_DONE_ACK &&
        dFileTrans->sendState <= STATE_SEND_FILE_FAIL && nextState == STATE_SEND_FILE_FAIL) {
        /*
         * After receiving TRANSFER_DONE frame, sender still may encounter error, such as sending TRANSFER_DONE_ACK
         * frame. In such case, we just stop the state machine and report finish to user.
         */
        DFILE_LOGW(TAG, "transId %u Sender error during state %s - %s, ignore error and finish sending process",
            dFileTrans->transId, GetSendStateMessage(dFileTrans->sendState), GetErrorMessage(dFileTrans->errorCode));
        nextState = STATE_SEND_FILE_DONE;
    }

    if (dFileTrans->errorCode != DFILE_TRANS_NO_ERROR) {
        DFILE_LOGE(TAG, "transId %u error: %s", dFileTrans->transId, GetErrorMessage(dFileTrans->errorCode));
    }
    dFileTrans->sendState = nextState;

    if ((nextState == STATE_SEND_FILE_DONE || nextState == STATE_SEND_FILE_FAIL) &&
        dFileTrans->fileManagerTaskStarted) {
        DFILE_LOGI(TAG, "transId: %u, Send state: %s -> %s",
                   dFileTrans->transId, GetSendStateMessage(dFileTrans->sendState), GetSendStateMessage(nextState));
        if (!CapsTcpNoRtt(dFileTrans->session) || dFileTrans->session->isMultiPath) {
            if (FileManagerStopTask(dFileTrans->fileManager, dFileTrans->transId, FILE_LIST_TRANSFER_FINISH) !=
                NSTACKX_EOK) {
                DFILE_LOGE(TAG, "transId %u FileManagerStopTask failed", dFileTrans->transId);
            }
        }
        dFileTrans->fileManagerTaskStarted = NSTACKX_FALSE;
    }
}

#ifdef DFILE_ADAPT_MTP
static uint8_t isDFileSessionNegotiated(DFileSession *session)
{
    PeerInfo *peerInfo = NULL;
    List *pos = NULL;
    uint8_t ret = NSTACKX_FALSE;
    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (!peerInfo->isValid) {
            DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
            continue;
        }
        if (peerInfo->state == SETTING_NEGOTIATED) {
            ret |= NSTACKX_TRUE;
        }
    }
    return ret;
}

static void ReceiverWaitDFileNegotiated(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    if (isDFileSessionNegotiated(dFileTrans->session) == NSTACKX_TRUE) {
        if (dFileTrans->session->useMtpFlag == NSTACKX_TRUE) {
            *nextState = STATE_MTP_RECV_FILE;
        } else {
            *nextState = STATE_RECEIVE_FILE_HEADER_ONGOING;
            dFileTrans->session->transFlag = NSTACKX_TRUE;
            dFileTrans->fileManager->transFlag = NSTACKX_TRUE;
        }
    } else {
        *nextState = STATE_RECEIVE_FILE_INIT;
    }
}

static void SendMulticastNegotiateFrame(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    uint8_t buf[NSTACKX_DEFAULT_FRAME_SIZE];
    MulticastNegotiateFrame *multicastNegotiateFrame = (MulticastNegotiateFrame *)buf;
    size_t frameLength = sizeof(MulticastNegotiateFrame);
    multicastNegotiateFrame->header.type = NSTACKX_DFILE_MULTICAST_NEGOTIATE_FRAME;
    multicastNegotiateFrame->header.flag = 0;
    multicastNegotiateFrame->header.sessionId = 0;
    multicastNegotiateFrame->header.transId = htons(dFileTrans->transId);
    multicastNegotiateFrame->header.length = htons((uint16_t)(frameLength - DFILE_FRAME_HEADER_LEN));
    CopyKeyAndAddrFromMulticastGruop(multicastNegotiateFrame);
    int32_t ret = DFileWriteHandle(buf, frameLength, dFileTrans->context);
    if (ret != (int32_t)frameLength) {
        *nextState = STATE_MTP_SEND_FILE;
        DFILE_LOGE(TAG, "send multicastNegotiateFrame failed, ret:%d frameLength:%d", ret, (int32_t)frameLength);
        return;
    }
    DFILE_LOGI(TAG, "send multicastSettingFrame done, transId:%u", dFileTrans->transId);
    *nextState = STATE_WAIT_FOR_MULTICAST_NEGOTIATE_FRAME_ACK;
    dFileTrans->timeout = dFileTrans->config.maxRtt;
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
}
 
#define MULTICAST_NEGOTIATE_RETRY_MAX_TIME 9
 
static void WaitForMulticastNegotiateAck(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    DFILE_LOGI(TAG, "MCAST waiting multicast negotiate ack");
    if (dFileTrans->session->mcastNegotiateAcked) {
        *nextState = STATE_MTP_SEND_FILE;
        DFILE_LOGI(TAG, "MCAST multicast negotiate acked, set to STATE_MTP_SEND_FILE");
        return;
    }
 
    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        if (dFileTrans->multicastNegotiateRetryCnt > MULTICAST_NEGOTIATE_RETRY_MAX_TIME) {
            *nextState = STATE_SEND_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_MULTICAST_ACK_TIMEOUT;
            dFileTrans->session->mcastNegotiateTimeout = 1; // 组播协商超时，后续该session需要关闭, 阻止其他trans继续加入
            if (dFileTrans->session->isJoinMultiGroup) {
                McastRemoveSession(dFileTrans->session);
            }
            DFILE_LOGI(TAG, "MCAST wait multicast negotiate ack timeout, set to STATE_SEND_FILE_FAIL");
            return;
        }
        dFileTrans->multicastNegotiateRetryCnt++;
        DFILE_LOGI(TAG, "MCAST retry send multicast negotiate, retry time: %d, max retrytime: %d",
            (int)dFileTrans->multicastNegotiateRetryCnt, MULTICAST_NEGOTIATE_RETRY_MAX_TIME);
        *nextState = STATE_SEND_MULTICAST_NEGOTIATE_FRAME_ONGOING;
    }
}
 
static uint8_t IsClientNeedCreateMcastGroup(const DFileTrans *dFileTrans)
{
    if (!dFileTrans->session->isBothSupportMulticast) {
        DFILE_LOGW(TAG, "Not Both Support Multicast, Can not Create Multicast Group");
        return NSTACKX_FALSE;
    }
    if (dFileTrans->session->mcastNegotiateAcked) {
        DFILE_LOGW(TAG, "multicast negotiate acked, no need to Create Multicast Group");
        return NSTACKX_FALSE;
    }
    if (dFileTrans->session->mcastNegotiateTimeout) {
        DFILE_LOGW(TAG, "multicast negotiate timeout, no need to Create Multicast Group");
        return NSTACKX_FALSE;
    }
    if (!dFileTrans->session->multicastGroupId) {
        DFILE_LOGW(TAG, "Multicast Groupid Not Set, Can not Create Multicast Group");
        return NSTACKX_FALSE;
    }
    return NSTACKX_TRUE;
}

static void SenderWaitDFileNegotiated(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    if (isDFileSessionNegotiated(dFileTrans->session) == NSTACKX_TRUE) {
        if (dFileTrans->session->useMtpFlag == NSTACKX_TRUE) {
            if (IsClientNeedCreateMcastGroup(dFileTrans) &&
                DFileGrabAndCreateMulticastGroup(dFileTrans->session, NULL) == NSTACKX_EOK) {
                *nextState = STATE_SEND_MULTICAST_NEGOTIATE_FRAME_ONGOING;
                dFileTrans->multicastNegotiateRetryCnt = 0;
                DFILE_LOGI(TAG, "set to SEND_MULTICAST_NEGOTIATE_FRAME_ONGOING");
                return;
            }
            DFILE_LOGI(TAG, "set to STATE_MTP_SEND_FILE");
            /* 协商超时，此时session直接报错关闭 */
            if (dFileTrans->session->mcastNegotiateTimeout) {
                *nextState = STATE_SEND_FILE_FAIL;
            } else if (dFileTrans->session->isJoinMultiGroup && !dFileTrans->session->toUseMcast) {
                /* 如果session已经加入了组播组且未协商完成，此时不生成task发送文件,退回init状态 */
                *nextState = STATE_SEND_FILE_INIT;
            } else {
                *nextState = STATE_MTP_SEND_FILE;
            }
        } else {
            *nextState = STATE_SEND_FILE_HEADER_ONGOING;
            dFileTrans->session->transFlag = NSTACKX_TRUE;
            dFileTrans->fileManager->transFlag = NSTACKX_TRUE;
        }
    } else {
        *nextState = STATE_SEND_FILE_INIT;
    }
}

static void WaitForDpaFinish(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    if (dFileTrans->session->useMtpFlag && dFileTrans->session->mtpSession->isDpaEnable
        && !dFileTrans->dpaNotifyMainLoopDone) {
        DFILE_LOGI(TAG, "trans id %d, mainloop wait for dpa finish", dFileTrans->transId);
        *nextState = STATE_WAIT_FOR_DPA_FINISH;
    } else {
        *nextState = STATE_SEND_FILE_TRANSFER_DONE_ACK;
        dFileTrans->dpaNotifyMainLoopDone = false;
    }
}

#else
static void ReceiverWaitDFileNegotiated(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    *nextState = STATE_RECEIVE_FILE_HEADER_ONGOING;
    dFileTrans->session->transFlag = NSTACKX_TRUE;
    dFileTrans->fileManager->transFlag = NSTACKX_TRUE;
}

static void SenderWaitDFileNegotiated(DFileTrans *dFileTrans, DFileSendState *nextState)
{
    *nextState = STATE_SEND_FILE_HEADER_ONGOING;
    dFileTrans->session->transFlag = NSTACKX_TRUE;
    dFileTrans->fileManager->transFlag = NSTACKX_TRUE;
}
#endif

static void SenderFsm(DFileTrans *dFileTrans)
{
#ifdef DFILE_ADAPT_MTP
    if (dFileTrans->sendState == STATE_SEND_FILE_INIT && !CanParallelTx(dFileTrans->session)) {
        return;
    }
#endif
    DFileSendState nextState = dFileTrans->sendState;

    do {
        switch (dFileTrans->sendState) {
            case STATE_SEND_FILE_INIT:
                SenderWaitDFileNegotiated(dFileTrans, &nextState);
                break;
            case STATE_SEND_FILE_HEADER_ONGOING:
                SendFileHeader(dFileTrans, &nextState);
                break;
            case STATE_WAIT_FOR_FILE_HEADER_CONFIRM:
                WaitForFileHeaderConfirm(dFileTrans, &nextState);
                break;
            case STATE_SEND_FILE_DATA_ONGOING:
                SendFileDataOngoing(dFileTrans, &nextState);
                break;
            case STATE_SEND_RST_FRAME:
                SendRstFrame(dFileTrans, &nextState);
                break;
            case STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME:
                WaitForFileTransferDoneFrame(dFileTrans, &nextState);
                break;
            case STATE_SEND_FILE_TRANSFER_DONE_ACK:
                SendFileTransferDoneAckFrame(dFileTrans, &nextState);
                break;
#ifdef DFILE_ADAPT_MTP
            case STATE_SEND_MULTICAST_NEGOTIATE_FRAME_ONGOING:
                SendMulticastNegotiateFrame(dFileTrans, &nextState);
                break;
            case STATE_WAIT_FOR_MULTICAST_NEGOTIATE_FRAME_ACK:
                WaitForMulticastNegotiateAck(dFileTrans, &nextState);
                break;
            case STATE_MTP_SEND_FILE:
                SendMtpFile(dFileTrans, &nextState);
                break;
            case STATE_WAIT_FOR_DPA_FINISH:
                WaitForDpaFinish(dFileTrans, &nextState);
                break;
#endif
            default:
                break;
        }
        if (dFileTrans->sendState == nextState) {
            break;
        }
        SetSendState(dFileTrans, nextState);
    } while (dFileTrans->sendState != STATE_SEND_FILE_FAIL && dFileTrans->sendState != STATE_SEND_FILE_DONE);
}

static void ReceiveFileHeaderPrepare(DFileTrans *dFileTrans)
{
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    if (dFileTrans->headerAckRetryCnt == 0) {
        dFileTrans->timeout = dFileTrans->config.maxRtt;
    } else {
        ExtendTimeout(&dFileTrans->timeout, dFileTrans->config.maxCtrlFrameTimeout);
    }
}

static void ReceiveFileHeaderOngoing(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    uint8_t timeout = (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) ? NSTACKX_TRUE : NSTACKX_FALSE;
    if (dFileTrans->allFileNameReceived || (!CapsTcpNoRtt(dFileTrans->session) && timeout)) {
        *nextState = STATE_SEND_FILE_HEADER_CONFIRM;
        if (CapsTcpNoRtt(dFileTrans->session)) {
            if (StartFileManagerReceiverTask(dFileTrans) != NSTACKX_EOK) {
                *nextState = STATE_RECEIVE_FILE_FAIL;
                dFileTrans->errorCode = DFILE_TRANS_INTERNAL_ERROR;
                RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_INTERNAL_ERROR);
            } else {
                *nextState = STATE_RECEIVE_FILE_DATA_ONGOING;
            }
        }
        return;
    }
}

static void NotifyRecvSucMsg(DFileTrans *dFileTrans)
{
    if (dFileTrans->isRecvSucMsgNotified) {
        return;
    }
    NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_RECEIVED);
    dFileTrans->isRecvSucMsgNotified = NSTACKX_TRUE;
}

static int32_t EncryptAndSendFileIdSuccFrame(DFileTrans *trans)
{
    struct iovec iov;
    if (CapsEncryptCtrlMsg(trans->session)) {
        (void)memset_s(trans->sendBuffer, sizeof(trans->sendBuffer), 0, sizeof(trans->sendBuffer));
        (void)memset_s(trans->encodeBuffer, sizeof(trans->encodeBuffer), 0, sizeof(trans->encodeBuffer));
        (void)memcpy_s(trans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN, trans->fileList->fileIdSuccFrameLen,
            trans->fileList->fileIdSuccFrame, trans->fileList->fileIdSuccFrameLen);

        trans->sendBufferLength = trans->fileList->fileIdSuccFrameLen;
        if (GetEncryptedFrame(trans, trans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get encrypt frame failed");
            trans->recvState = STATE_RECEIVE_FILE_FAIL;
            return NSTACKX_EFAILED;
        }
        iov.iov_base = trans->sendBuffer;
        iov.iov_len = trans->sendBufferLength;
    } else {
        iov.iov_base = trans->fileList->fileIdSuccFrame;
        iov.iov_len = trans->fileList->fileIdSuccFrameLen;
    }
    int ret = SendFrame(trans, &iov, trans->context, NULL, &trans->recvState);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send file id done fail, ret %d", ret);
        trans->recvState = STATE_RECEIVE_FILE_FAIL;
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

int32_t SendFileIdSuccFrame(DFileTrans *trans, uint16_t fileId)
{
    if (trans->session->isMultiPath || !CapsResumableTrans(trans->session)) {
        return NSTACKX_EOK;
    }

    if (!trans->fileList->fileIdSuccFrame) {
        trans->fileList->fileIdSuccFrame = calloc(1,
            DFILE_FRAME_HEADER_LEN + NSTACKX_DFILE_MAX_FILE_NUM * sizeof(fileId));
        if (!trans->fileList->fileIdSuccFrame) {
            DFILE_LOGE(TAG, "malloc fail");
            trans->recvState = STATE_RECEIVE_FILE_FAIL;
            return NSTACKX_ENOMEM;
        }
        trans->fileList->fileIdSuccFrameLen = 0;
    }

    /* fileIdSuccFrame is not only sent to the peer, but also used by local, need keep it encode */
    EncodeFileIdSuccFrame(trans->fileList->fileIdSuccFrame, &trans->fileList->fileIdSuccFrameLen, fileId);
    return EncryptAndSendFileIdSuccFrame(trans);
}

#ifdef DFILE_ADAPT_MTP
int32_t DpaSendFileIdSuccFrame(DFileTrans *trans, DpaSuccFileIdRecord *record)
{
    if (trans->session->isMultiPath || !CapsResumableTrans(trans->session)) {
        return NSTACKX_EOK;
    }

    if (!trans->fileList->fileIdSuccFrame) {
        trans->fileList->fileIdSuccFrame = calloc(1,
            DFILE_FRAME_HEADER_LEN + NSTACKX_DFILE_MAX_FILE_NUM * sizeof(uint16_t));
        if (!trans->fileList->fileIdSuccFrame) {
            DFILE_LOGE(TAG, "malloc fail");
            trans->recvState = STATE_RECEIVE_FILE_FAIL;
            return NSTACKX_ENOMEM;
        }
        trans->fileList->fileIdSuccFrameLen = 0;
    }

    /* fileIdSuccFrame is not only sent to the peer, but also used by local, need keep it encode */
    /* dpa maybe has several files need to ack */
    for (uint16_t i = 0; i < record->fileNum; i++) {
        EncodeFileIdSuccFrame(trans->fileList->fileIdSuccFrame,
            &trans->fileList->fileIdSuccFrameLen, record->fileId[i]);
    }
    return EncryptAndSendFileIdSuccFrame(trans);
}

void DpaSendFileIdSuccFrameHandle(void *arg)
{
    DpaSuccFileIdCtx *ctx = (DpaSuccFileIdCtx *)arg;
    (void)DpaSendFileIdSuccFrame(ctx->dFileTrans, &ctx->record);
    free(ctx);
}
#endif

void FileManagerReceiverMsgHandler(uint16_t fileId, FileManagerMsgType msgType, FileManagerMsg *msg,
                                   DFileTrans *dFileTrans)
{
    if (dFileTrans == NULL) {
        return;
    }
    if (msgType == FILE_MANAGER_RECEIVE_PROCESSING) {
        FileListSetFileReceiveProcessing(dFileTrans->fileList, fileId);
        return;
    }
    if (msgType != FILE_MANAGER_RECEIVE_SUCCESS) {
        DFILE_LOGE(TAG, "transId %u, Receiver: File Id %u got message (%d) from file manager, code %d",
                   dFileTrans->transId, fileId, msgType, (msgType == FILE_MANAGER_RECEIVE_FAIL) ? msg->errorCode : 0);
    }

    if (msgType == FILE_MANAGER_RECEIVE_FAIL) {
        dFileTrans->errorCode = (msg->errorCode == FILE_MANAGER_FILE_ENOSPC) ?
            DFILE_TRANS_FILE_RECV_EDQUOT : DFILE_TRANS_FILE_RECEIVE_TASK_ERROR;
        SetReceiveState(dFileTrans, STATE_RECEIVE_FILE_FAIL);
        NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_RECEIVE_FAIL);
        return;
    }

    if (fileId) {
        if (msgType == FILE_MANAGER_RECEIVE_SUCCESS) {
            FileListSetFileReceiveSuccess(dFileTrans->fileList, fileId);
            if (SendFileIdSuccFrame(dFileTrans, fileId) != NSTACKX_EOK) {
                return;
            }
        }
        if (FileListAllFileReceived(dFileTrans->fileList)) {
            /*
             * When all files are empty, it won't enter RECEIVE_DATA_ON_GOING state.
             * We have to set allFileDataReceived in this case
             */
            dFileTrans->allFileDataReceived = NSTACKX_TRUE;
            dFileTrans->ioWriteFinishFlag = NSTACKX_TRUE;
            NotifyRecvSucMsg(dFileTrans);
            ReceiverFsm(dFileTrans);
            if (CapsTcpNoRtt(dFileTrans->session)) {
                DFileTransNotifyEndMsg(dFileTrans);
                return;
            }
            dFileTrans->isAckSend = NSTACKX_FALSE;
        }
    }
}

static int32_t StartFileManagerReceiverTask(DFileTrans *dFileTrans)
{
    RecvFileListInfo fileListInfo;
    FileList *fileList = dFileTrans->fileList;
    FileListMsgPara msgPara;

    if (dFileTrans->fileManagerTaskStarted) {
        return NSTACKX_EOK;
    }
    fileListInfo.fileBasicInfo = calloc(FileListGetNum(fileList), sizeof(FileBaseInfo));
    if (fileListInfo.fileBasicInfo == NULL) {
        return NSTACKX_ENOMEM;
    }

    for (uint32_t i = 0; i < FileListGetNum(fileList); i++) {
        fileListInfo.fileBasicInfo[i].fileSize = fileList->list[i].fileSize;
        fileListInfo.fileBasicInfo[i].fileId = fileList->list[i].fileId;
        fileListInfo.fileBasicInfo[i].fileName = fileList->list[i].fileName;
        fileListInfo.fileBasicInfo[i].startOffset = fileList->list[i].startOffset;
        fileListInfo.fileBasicInfo[i].specState = fileList->list[i].specState;
        dFileTrans->totalBytes += fileList->list[i].fileSize;
    }

    fileListInfo.pathType = FileListGetPathType(fileList);
    fileListInfo.fileNum = FileListGetNum(fileList);
    fileListInfo.transId = dFileTrans->transId;
    fileListInfo.noSyncFlag = fileList->noSyncFlag;
    msgPara.msgReceiver = FileManagerTransMsgHandler;
    msgPara.context = dFileTrans->session;
    msgPara.vtransFlag = fileList->vtransFlag;
    msgPara.vtransRealFileId = fileList->vtransRealFileId;
    msgPara.vtransRealTransId = fileList->vtransRealTransId;
    msgPara.onRenameFile = dFileTrans->onRenameFile;
    int32_t ret = FileManagerRecvFileTask(dFileTrans->fileManager, &fileListInfo, &msgPara);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Start receive task fail %d", ret);
        free(fileListInfo.fileBasicInfo);
        return NSTACKX_EFAILED;
    }
    dFileTrans->fileManagerTaskStarted = NSTACKX_TRUE;
    free(fileListInfo.fileBasicInfo);
    return NSTACKX_EOK;
}

static void SendFileHeaderConfirm(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    struct iovec iov;
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    do {
        (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
        (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
        uint16_t lastEncAckedHeaderFileId = dFileTrans->lastAckedHeaderFileId;
        EncodeFileHeaderConfirmFrame(dFileTrans->fileList, &lastEncAckedHeaderFileId,
            encodeBuff, encodeLen, &dFileTrans->sendBufferLength);
        if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "get encrypt frame failed");
            *nextState = STATE_RECEIVE_FILE_FAIL;
            return;
        }
        iov.iov_base = dFileTrans->sendBuffer;
        iov.iov_len = dFileTrans->sendBufferLength;
        int32_t ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
        if (ret != NSTACKX_EOK) {
            return;
        }
        dFileTrans->lastAckedHeaderFileId = lastEncAckedHeaderFileId;
        if (dFileTrans->lastAckedHeaderFileId == FileListGetNum(dFileTrans->fileList)) {
            DFILE_LOGI(TAG, "transId %u last send header confirm successfully. len %u",
                dFileTrans->transId, dFileTrans->sendBufferLength);
            break;
        }
    } while (NSTACKX_TRUE);

    if (dFileTrans->allFileNameReceived) {
        if (StartFileManagerReceiverTask(dFileTrans) != NSTACKX_EOK) {
            *nextState = STATE_RECEIVE_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_INTERNAL_ERROR;
            RecordDfxTransError(dFileTrans->session->sessionId, DFILE_TRANS_INTERNAL_ERROR);
        } else {
            *nextState = STATE_RECEIVE_FILE_DATA_ONGOING;
        }
    } else {
        /* Timeout, check should retry or fail */
        if (dFileTrans->headerAckRetryCnt > dFileTrans->config.maxCtrlFrameRetryCnt) {
            *nextState = STATE_RECEIVE_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_FILE_HEADER_TIMEOUT;
            return;
        }
        *nextState = STATE_RECEIVE_FILE_HEADER_ONGOING;
        dFileTrans->headerAckRetryCnt++;
    }
}

static uint64_t GetTotalFrameCount(DFileTrans *dFileTrans)
{
    uint64_t totalFrameCount = 0;
    uint32_t lastSequence;

    for (uint16_t fileId = NSTACKX_FIRST_FILE_ID; fileId <= FileListGetNum(dFileTrans->fileList); fileId++) {
        if (!FileListGetFileSize(dFileTrans->fileList, fileId)) {
            continue;
        }
        int32_t ret = FileManagerGetLastSequence(dFileTrans->fileManager, dFileTrans->transId, fileId, &lastSequence);
        if (ret != NSTACKX_EOK) {
            continue;
        }
        totalFrameCount += (lastSequence + 1);
    }
    return totalFrameCount;
}

static void SetPeerinfoTimestampMp(DFileTrans *dFileTrans)
{
    if (!CapsMpLinkSeq(dFileTrans->session)) {
        return;
    }
    PeerInfo *peerInfo = dFileTrans->context;
    uint8_t socketIndex = peerInfo->socketIndex;
    uint8_t otherSocketIndex = GetOtherSocketIndex(socketIndex);
    PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherSocketIndex, dFileTrans->session);
    if (otherPeerInfo == NULL) {
        return;
    }

    ClockGetTime(CLOCK_MONOTONIC, &peerInfo->timeStamp);
    ClockGetTime(CLOCK_MONOTONIC, &otherPeerInfo->timeStamp);
}


static void ReceiveFileDataPrepare(DFileTrans *dFileTrans)
{
    PeerInfo *peerInfo = dFileTrans->context;
    if ((dFileTrans->recvState == STATE_SEND_FILE_HEADER_CONFIRM) ||
        (CapsTcpNoRtt(dFileTrans->session) && (dFileTrans->recvState == STATE_RECEIVE_FILE_HEADER_ONGOING))) {
        /* Update time stamp when entering from "HEADER" stage to "DATA" state */
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->heartBeatTs);

        SetPeerinfoTimestampMp(dFileTrans);
        dFileTrans->timeout = dFileTrans->config.initialRecvIdleTimeout;
        dFileTrans->ackInterval = peerInfo->ackInterval;
        dFileTrans->transRetryCount = dFileTrans->config.maxRetryPageCnt;
        dFileTrans->receivedDataFrameCnt = 0;
        dFileTrans->totalDataFrameCnt = GetTotalFrameCount(dFileTrans);
        dFileTrans->adjustAckIntervalLimit = NstackAdjustAckIntervalRatio(dFileTrans->totalDataFrameCnt);
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->retryAllPacketTs);
#if DFILE_SHOW_RECEIVE_TIME
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->startTs);
#endif
    }
}

static uint32_t GetElapseTimeOfTwo(DFileTrans *trans)
{
    PeerInfo *peerInfo = trans->context;
    uint8_t socketIndex = peerInfo->socketIndex;
    uint32_t time = GetElapseTime(&peerInfo->timeStamp);
    uint8_t otherSocketIndex = GetOtherSocketIndex(socketIndex);
    PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherSocketIndex, trans->session);
    if (otherPeerInfo != NULL) {
        uint32_t otherTime = GetElapseTime(&otherPeerInfo->timeStamp);
        return NSTACKX_MAX(time, otherTime);
    }
    return time;
}

static uint32_t GetTransElapseTime(DFileTrans *trans)
{
    DFileSession *session = trans->session;
    PeerInfo *peerInfo = trans->context;
    uint32_t time = GetElapseTime(&trans->ts);

    if (CapsLinkSeq(session)) {
        time = CapsMpLinkSeq(session) ? GetElapseTimeOfTwo(trans) : GetElapseTime(&peerInfo->timeStamp);
    }

    return time;
}

static uint8_t ReceiverIdleTimeout(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    uint8_t timeout = NSTACKX_FALSE;
    uint32_t elapseTime = GetTransElapseTime(dFileTrans);
    if (elapseTime >= dFileTrans->timeout) {
        dFileTrans->idleTimeoutCnt++;
        DFILE_LOGE(TAG,
            "transId %u: Over %u ms not recv data. idleTimeoutCnt %u last fileid %u sequence %u recv %llu all %llu",
            dFileTrans->transId, elapseTime, dFileTrans->idleTimeoutCnt, dFileTrans->lastFileDataRecvFileId,
            dFileTrans->lastFileDataSequence, dFileTrans->receivedDataFrameCnt, dFileTrans->totalDataFrameCnt);
        ReceiverIdleTimeoutEvent(elapseTime);
        timeout = NSTACKX_TRUE;
    }

    if (timeout && dFileTrans->idleTimeoutCnt >= dFileTrans->config.maxRecvIdleCnt) {
        return NSTACKX_TRUE;
    }

    if (timeout) {
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
        *nextState = STATE_SEND_FILE_DATA_ACK;
    }
    return NSTACKX_FALSE;
}

static int32_t RefreshFileRecvStatus(DFileTrans *dFileTrans)
{
    uint16_t fileIdList[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    uint8_t fileIdSuccessFlag[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    uint32_t fileIdNum = NSTACKX_DFILE_MAX_FILE_NUM;
    if (FileManagerGetReceivedFiles(dFileTrans->fileManager, dFileTrans->transId,
                                    fileIdList, fileIdSuccessFlag, &fileIdNum) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "transId %u get received files failed", dFileTrans->transId);
        return NSTACKX_EFAILED;
    }
    if (fileIdNum == 0) {
        DFILE_LOGI(TAG, "transId %u get zero received files", dFileTrans->transId);
        return NSTACKX_EOK;
    }
    for (uint32_t i = 0; i < fileIdNum; i++) {
        if (fileIdList[i] == 0) {
            continue;
        }
        if (fileIdSuccessFlag[i]) {
            FileListSetFileReceiveSuccess(dFileTrans->fileList, fileIdList[i]);
        } else {
            FileListSetFileReceiveFail(dFileTrans->fileList, fileIdList[i]);
        }
    }
    return NSTACKX_EOK;
}

static void ReceiverFileTimeout(DFileTrans *trans, DFileReceiveState *nextState)
{
    if (trans->session->mpSingleMode == MP_SINGLE_MODE_OFF) {
        HandleTimeout(trans);
    } else {
        PeerInfo *peerInfo = trans->context;
        uint8_t socketIndex = peerInfo->socketIndex;
        uint32_t time = GetElapseTime(&peerInfo->timeStamp);
        uint8_t otherSocketIndex = GetOtherSocketIndex(socketIndex);
        PeerInfo *otherPeerInfo = GetPeerInfoBySocketIndex(otherSocketIndex, trans->session);
        if (otherPeerInfo == NULL) {
            DFILE_LOGE(TAG, "get otherPeerInfo failed, socket index:%hhu", otherSocketIndex);
            ClockGetTime(CLOCK_MONOTONIC, &trans->ts);
            return;
        }
        uint32_t otherTime = GetElapseTime(&otherPeerInfo->timeStamp);
        if (time > trans->timeout && otherTime > trans->timeout) {
            *nextState = STATE_RECEIVE_FILE_FAIL;
            trans->errorCode = DFILE_TRANS_FILE_DATA_TIMEOUT;
        } else {
            if (time > otherTime) {
                peerInfo->timeStamp = otherPeerInfo->timeStamp;
            } else {
                otherPeerInfo->timeStamp = peerInfo->timeStamp;
            }
        }
    }
    ClockGetTime(CLOCK_MONOTONIC, &trans->ts);
}

static void ReceiveFileDataOngoing(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    if (dFileTrans->dupFileName) {
        dFileTrans->dupFileName = NSTACKX_FALSE;
        *nextState = STATE_SEND_FILE_HEADER_CONFIRM;
        return;
    }

    if (dFileTrans->allFileDataReceived) {
        if (dFileTrans->ioWriteFinishFlag == NSTACKX_FALSE) {
            goto L_ACK;
        }
        if (RefreshFileRecvStatus(dFileTrans) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u refresh file receive status failed", dFileTrans->transId);
            *nextState = STATE_RECEIVE_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_FILE_RECEIVE_TASK_ERROR;
            return;
        }
        if (FileListAllFileReceived(dFileTrans->fileList)) {
            *nextState = STATE_SEND_FILE_TRANSFER_DONE;
            if (CapsTcpNoRtt(dFileTrans->session)) {
                SendFileTransferDoneFrame(dFileTrans, nextState);
                *nextState = STATE_RECEIVE_FILE_DONE;
            }
            return;
        }
    } else {
        if (ReceiverIdleTimeout(dFileTrans, nextState)) {
            if (dFileTrans->session->isMultiPath) {
                ReceiverFileTimeout(dFileTrans, nextState);
                return;
            }
            *nextState = STATE_RECEIVE_FILE_FAIL;
            dFileTrans->errorCode = DFILE_TRANS_FILE_DATA_TIMEOUT;
            return;
        }
    }
L_ACK:
    if (*nextState != STATE_SEND_FILE_DATA_ACK && GetElapseTime(&dFileTrans->heartBeatTs) >= dFileTrans->ackInterval) {
        if (dFileTrans->allFileDataReceived) {
            if (FileManagerSetAllDataReceived(dFileTrans->fileManager, dFileTrans->transId) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "transId %u get set all file data received failed", dFileTrans->transId);
                *nextState = STATE_RECEIVE_FILE_FAIL;
                dFileTrans->errorCode = DFILE_TRANS_FILE_RECEIVE_TASK_ERROR;
                return;
            }
        }
        *nextState = STATE_SEND_FILE_DATA_ACK;
        dFileTrans->isAckSend = NSTACKX_TRUE;
    }
}

static void SendFileTransferDoneFrame(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    uint16_t fileIdList[NSTACKX_DFILE_MAX_FILE_NUM] = {0};
    uint32_t fileIdNum = NSTACKX_DFILE_MAX_FILE_NUM;
    struct iovec iov;
    PeerInfo *peerInfo = NULL;
    List *pos = NULL;
    int32_t ret = NSTACKX_EFAILED;

    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout && !CapsTcpNoRtt(dFileTrans->session)) {
        dFileTrans->errorCode = DFILE_TRANS_FILE_WRITE_FAIL;
        DFILE_LOGE(TAG, "SendFileTransferDoneFrame timeout");
        *nextState = STATE_RECEIVE_FILE_FAIL;
        return;
    }
    NotifyRecvSucMsg(dFileTrans);

    FileListGetReceivedFileIdList(dFileTrans->fileList, fileIdList, &fileIdNum);
    (void)memset_s(dFileTrans->sendBuffer, sizeof(dFileTrans->sendBuffer), 0, sizeof(dFileTrans->sendBuffer));
    (void)memset_s(dFileTrans->encodeBuffer, sizeof(dFileTrans->encodeBuffer), 0, sizeof(dFileTrans->encodeBuffer));
    uint16_t encodeLen = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->mtu - DFILE_CTRL_FRAME_EXT_LEN - GCM_ADDED_LEN) : dFileTrans->mtu;
    uint8_t *encodeBuff = CapsEncryptCtrlMsg(dFileTrans->session) ?
        (dFileTrans->encodeBuffer + DFILE_CTRL_FRAME_TS_LEN) : dFileTrans->sendBuffer;
    /*
     * Currently max file number is 500, and default MTU is 1500, so one MTU can contain all the file Id.
     */
    if (CapsLinkSeq(dFileTrans->session)) {
        EncodeFileTransferDoneZS(dFileTrans, encodeBuff, encodeLen, fileIdList, fileIdNum);
    } else {
        EncodeFileTransferDoneFrame(encodeBuff, encodeLen, fileIdList, fileIdNum,
            &dFileTrans->sendBufferLength);
    }
    if (CapsEncryptCtrlMsg(dFileTrans->session) && GetEncryptedFrame(dFileTrans, encodeBuff) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "get encrypt frame failed");
        *nextState = STATE_RECEIVE_FILE_FAIL;
        return;
    }
    iov.iov_base = dFileTrans->sendBuffer;
    iov.iov_len = dFileTrans->sendBufferLength;
    if (CapsTcpNoRtt(dFileTrans->session)) {
        LIST_FOR_EACH(pos, &dFileTrans->session->peerInfoChain) {
            peerInfo = (PeerInfo *)pos;
            if (!peerInfo->isValid) {
                DFILE_LOGD(TAG, "PeerInfo is not valid, index: %hhu", peerInfo->socketIndex);
                continue;
            }
            ret = SendFrame(dFileTrans, &iov, peerInfo, NULL, nextState);
        }
    } else {
        ret = SendFrame(dFileTrans, &iov, dFileTrans->context, NULL, nextState);
    }
    if (ret != NSTACKX_EOK) {
        return;
    }

    DFILE_LOGI(TAG, "transId %hu send file transfer done frame", dFileTrans->transId);
    *nextState = STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK;
}

static void WaitForFileTransferDoneAckPrepare(DFileTrans *dFileTrans)
{
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    dFileTrans->timeout = dFileTrans->config.maxRtt;
}

static void WaitForFileTransferDoneAck(DFileTrans *dFileTrans, DFileReceiveState *nextState)
{
    if (dFileTrans->fileTransferDoneAcked) {
        *nextState = STATE_RECEIVE_FILE_DONE;
        return;
    }

    if (GetElapseTime(&dFileTrans->ts) >= dFileTrans->timeout) {
        if (dFileTrans->transferDoneRetryCnt > dFileTrans->config.maxCtrlFrameRetryCnt) {
            dFileTrans->errorCode = DFILE_TRANS_TRANSFER_DONE_ACK_TIMEOUT;
            *nextState = STATE_RECEIVE_FILE_FAIL;
            DFILE_LOGI(TAG, "transId %u enter WaitForFileTransferDoneAck and next state is STATE_RECEIVE_FILE_FAIL",
                       dFileTrans->transId);
            return;
        }
        /* Prepare to enter STATE_SEND_FILE_TRANSFER_DONE again */
        ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
        dFileTrans->transferDoneRetryCnt++;
        *nextState = STATE_SEND_FILE_TRANSFER_DONE;
        DFILE_LOGI(TAG, "transId %u enter WaitForFileTransferDoneAck and next state is STATE_SEND_FILE_TRANSFER_DONE",
                   dFileTrans->transId);
        return;
    }
}

#if DFILE_SHOW_RECEIVE_TIME
static void CalculateRecvRate(DFileTrans *dFileTrans)
{
    struct timespec endTs;

    ClockGetTime(CLOCK_MONOTONIC, &endTs);
    uint64_t allFileSize = dFileTrans->totalDataFrameCnt * dFileTrans->fileManager->maxFrameLength;
    uint32_t spendTime = GetTimeDiffMs(&endTs, &dFileTrans->startTs);
    if (spendTime != 0) {
        const double rate = 1.0 * allFileSize / DFILE_MEGABYTES * MSEC_TICKS_PER_SEC / spendTime;
        DFILE_LOGI(TAG, "Trans#%u Receive time %u ms rate is %.2f MB/s", dFileTrans->transId, spendTime, rate);
    }
}
#endif

static void SetReceiveStateHandle(DFileTrans *dFileTrans, DFileReceiveState nextState)
{
    switch (nextState) {
        case STATE_RECEIVE_FILE_HEADER_ONGOING:
            ReceiveFileHeaderPrepare(dFileTrans);
            break;
        case STATE_RECEIVE_FILE_DATA_ONGOING:
            ReceiveFileDataPrepare(dFileTrans);
            break;
        case STATE_SEND_FILE_HEADER_CONFIRM:
            dFileTrans->lastAckedHeaderFileId = NSTACKX_RESERVED_FILE_ID;
            break;
        case STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK:
            WaitForFileTransferDoneAckPrepare(dFileTrans);
            break;
        case STATE_SEND_FILE_TRANSFER_DONE:
            ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
            dFileTrans->timeout = dFileTrans->config.maxFileWriteTimeout;
            break;
        default:
            break;
    }
}

static bool IsTransRecvDone(const DFileTrans *dFileTrans)
{
    bool ret = false;
    ret |= dFileTrans->recvState == STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK;
    ret |= dFileTrans->recvState == STATE_RECEIVE_FILE_DONE;
#ifdef DFILE_ADAPT_MTP
    ret |= dFileTrans->recvState == STATE_MTP_WAIT_RECV_FILE_DONE;
#endif
    return ret;
}

static void SetReceiveState(DFileTrans *dFileTrans, DFileReceiveState nextState)
{
    if (dFileTrans->recvState == nextState) {
        return;
    }

    SetReceiveStateHandle(dFileTrans, nextState);
    if (IsTransRecvDone(dFileTrans) && nextState == STATE_RECEIVE_FILE_FAIL) {
        /*
         * For receiver, it may encounter error after sending TRANSFER DONE frame.
         * In such case, we just stop the state machine and report finish to user.
         */
        DFILE_LOGW(TAG, "transId %u, Receiver error during state %s - code %d, ignore and finish receiving process",
            dFileTrans->transId, GetReceiveStateMessage(dFileTrans->recvState), dFileTrans->errorCode);
        nextState = STATE_RECEIVE_FILE_DONE;
    }

    if (dFileTrans->errorCode != DFILE_TRANS_NO_ERROR) {
        DFILE_LOGE(TAG, "transId %u error: %s", dFileTrans->transId, GetErrorMessage(dFileTrans->errorCode));
    }
    dFileTrans->recvState = nextState;

    if ((nextState == STATE_RECEIVE_FILE_DONE || nextState == STATE_RECEIVE_FILE_FAIL) &&
        dFileTrans->fileManagerTaskStarted) {
        DFILE_LOGI(TAG, "transId %u, Receive state: %s -> %s", dFileTrans->transId,
            GetReceiveStateMessage(dFileTrans->recvState), GetReceiveStateMessage(nextState));
        if (FileManagerStopTask(dFileTrans->fileManager, dFileTrans->transId, FILE_LIST_TRANSFER_FINISH) !=
            NSTACKX_EOK) {
            DFILE_LOGE(TAG, "transId %u FileManagerStopTask failed", dFileTrans->transId);
        }
        dFileTrans->fileManagerTaskStarted = NSTACKX_FALSE;
    }
#if DFILE_SHOW_RECEIVE_TIME
    if (nextState == STATE_RECEIVE_FILE_DONE) {
        CalculateRecvRate(dFileTrans);
    }
#endif
}

static void ReceiverFsm(DFileTrans *dFileTrans)
{
    DFileReceiveState nextState = dFileTrans->recvState;

    do {
        switch (dFileTrans->recvState) {
            case STATE_RECEIVE_FILE_INIT:
                ReceiverWaitDFileNegotiated(dFileTrans, &nextState);
                break;
            case STATE_RECEIVE_FILE_HEADER_ONGOING:
                ReceiveFileHeaderOngoing(dFileTrans, &nextState);
                break;
            case STATE_SEND_FILE_HEADER_CONFIRM:
                SendFileHeaderConfirm(dFileTrans, &nextState);
                break;
            case STATE_RECEIVE_FILE_DATA_ONGOING:
                ReceiveFileDataOngoing(dFileTrans, &nextState);
                break;
            case STATE_SEND_FILE_DATA_ACK:
                SendFileDataAck(dFileTrans, &nextState, 0);
                break;
            case STATE_SEND_FILE_TRANSFER_DONE:
                SendFileTransferDoneFrame(dFileTrans, &nextState);
                break;
            case STATE_WAIT_FOR_FILE_TRANSFER_DONE_ACK:
                WaitForFileTransferDoneAck(dFileTrans, &nextState);
                break;
#ifdef DFILE_ADAPT_MTP
            case STATE_MTP_RECV_FILE:
                RecvMtpFile(dFileTrans, &nextState);
                break;
            case STATE_MTP_WAIT_RECV_FILE_DONE:
                MtpWaitRecvFileDone(dFileTrans, &nextState);
                break;
#endif
            default:
                break;
        }
        if (dFileTrans->recvState == nextState) {
            break;
        }
        SetReceiveState(dFileTrans, nextState);
    } while (dFileTrans->recvState != STATE_RECEIVE_FILE_FAIL && dFileTrans->recvState != STATE_RECEIVE_FILE_DONE);
}

static void TransferFsm(DFileTrans *dFileTrans)
{
    if (dFileTrans->isSender) {
        SenderFsm(dFileTrans);
    } else {
        ReceiverFsm(dFileTrans);
    }
}

static int32_t HandleFileNameTableFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame)
{
    if (dFileTrans->isSender) {
        return NSTACKX_EFAILED;
    }

    if (dFileTrans->recvState != STATE_RECEIVE_FILE_INIT &&
        dFileTrans->recvState != STATE_RECEIVE_FILE_HEADER_ONGOING &&
        dFileTrans->recvState != STATE_SEND_FILE_HEADER_CONFIRM &&
        dFileTrans->recvState != STATE_RECEIVE_FILE_DATA_ONGOING) {
        return NSTACKX_EFAILED;
    }

    if (DecodeFileHeaderFrame(dFileTrans, dFileTrans->fileList, (FileHeaderFrame *)dFileFrame) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "decode file hearder frame failed");
    }

    if (!dFileTrans->allFileNameReceived) {
        /* Check whether all file names are receviced only when previous allFileNameReceived is false */
        dFileTrans->allFileNameReceived = FileListAllFileNameReceived(dFileTrans->fileList);
        if (dFileTrans->allFileNameReceived) {
            int32_t ret = AddVtransToSession(dFileTrans);
            if (ret != NSTACKX_EOK) {
                return ret;
            }

            NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_LIST_RECEIVED);
        }
    } else {
        dFileTrans->dupFileName = NSTACKX_TRUE;
    }
    return NSTACKX_EOK;
}

static int32_t HandleFileTableAckFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame)
{
    if (!dFileTrans->isSender) {
        return NSTACKX_EFAILED;
    }
    dFileTrans->lostAckCnt = 0;
    if (dFileTrans->sendState != STATE_SEND_FILE_HEADER_ONGOING &&
        dFileTrans->sendState != STATE_WAIT_FOR_FILE_HEADER_CONFIRM) {
        return NSTACKX_EFAILED;
    }

    if (DecodeFileHeaderConfirmFrame(dFileTrans->fileList, (FileHeaderConfirmFrame *)dFileFrame) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint8_t inline HaveRetryRequests(DFileTrans *dFileTrans)
{
    return !ListIsEmpty(&dFileTrans->retryList);
}

static void UpdateTransParam(DFileTrans *dFileTrans, uint8_t endFlag, uint16_t fileId, uint16_t len)
{
    uint32_t maxFileId = FileListGetNum(dFileTrans->fileList);
    if (endFlag) {
        FileListSetLastBlockReceived(dFileTrans->fileList, fileId);
    }
    if (FileListGetLastBlockReceived(dFileTrans->fileList, (uint16_t)maxFileId)) {
        dFileTrans->shouldSendAckDividor = NSTACKX_SEND_ACK_PER_TWO_RECYCLE;
        if (!dFileTrans->recvLastFramePrint) {
            DFILE_LOGI(TAG, "transId %u recv the last frame", dFileTrans->transId);
            dFileTrans->recvLastFramePrint = NSTACKX_TRUE;
        }
    }
    if (FileListGetLastBlockReceived(dFileTrans->fileList, (uint16_t)maxFileId) &&
        HaveRetryRequests(dFileTrans) &&
        dFileTrans->receivedDataFrameCnt >= dFileTrans->adjustAckIntervalLimit) {
        if (!dFileTrans->adjustToLastFrameAckInterval) {
            dFileTrans->ackInterval = dFileTrans->config.lastFrameAckInterval;
            dFileTrans->adjustToLastFrameAckInterval = NSTACKX_TRUE;
        }

        dFileTrans->shouldSendAckDividor = NSTACKX_SEND_ACK_PER_ONE_RECYCLE;

        if (!dFileTrans->adjustAckIntervalLimitPrint) {
            DFILE_LOGI(TAG, "transId %u dFileTrans->ackInterval %u", dFileTrans->transId, dFileTrans->ackInterval);
            dFileTrans->adjustAckIntervalLimitPrint = NSTACKX_TRUE;
        }
    }
    if (endFlag && fileId == maxFileId) {
        DFileReceiveState nextState;
        DFILE_LOGI(TAG, "send all retry packets");
        SendFileDataAck(dFileTrans, &nextState, 1);
    }
    dFileTrans->receivedDataFrameCnt++;
    dFileTrans->bytesTransferred += len;
    dFileTrans->bytesTransferredLastRecord = dFileTrans->bytesTransferred;
    if (dFileTrans->bytesTransferred >= dFileTrans->totalBytes) {
        return;
    } else {
        NotifyTransProgress(dFileTrans, dFileTrans->bytesTransferred);
    }
}

static int32_t WriteDataFrame(DFileTrans *dFileTrans, FileDataFrame *dataFrame)
{
    PeerInfo *peerInfo = dFileTrans->context;
    uint16_t fileId = ntohs(dataFrame->fileId);
    uint16_t len = ntohs(dataFrame->header.length) + sizeof(DFileFrameHeader);
    uint8_t endFlag = CheckDfileFrameEndFlag(dataFrame);

    if (CapsLinkSeq(dFileTrans->session)) {
        len -= sizeof(FileDataFrameZS);
    } else {
        len -= sizeof(FileDataFrame);
    }
    int32_t ret = FileManagerFileWrite(dFileTrans->fileManager, dataFrame, peerInfo->socketIndex);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "FileManagerFileWrite failed! ret %d", ret);
        dFileTrans->errorCode = DFILE_TRANS_FILE_WRITE_FAIL;
        SetReceiveState(dFileTrans, STATE_RECEIVE_FILE_FAIL);
        return ret;
    }
    UpdateTransParam(dFileTrans, endFlag, fileId, len);

    return NSTACKX_EOK;
}

static int32_t CheckReceiverTransAndFrameValid(const DFileTrans *dFileTrans, const FileDataFrame *dataFrame)
{
    if (CapsLinkSeq(dFileTrans->session)) {
        if (ntohs(dataFrame->header.length) <= sizeof(FileDataFrameZS) - sizeof(DFileFrameHeader)) {
            DFILE_LOGW(TAG, "illegal frame length %hu", ntohs(dataFrame->header.length));
            return NSTACKX_EFAILED;
        }
    } else {
        if (ntohs(dataFrame->header.length) <= sizeof(FileDataFrame) - sizeof(DFileFrameHeader)) {
            DFILE_LOGW(TAG, "illegal frame length %hu", ntohs(dataFrame->header.length));
            return NSTACKX_EFAILED;
        }
    }

    if (dFileTrans->isSender || (dFileTrans->recvState != STATE_RECEIVE_FILE_DATA_ONGOING &&
        dFileTrans->recvState != STATE_SEND_FILE_DATA_ACK)) {
        DFILE_LOGD(TAG, "dFileTrans %u state error for receiving, isSendder %hhu recvState %u",
            dFileTrans->transId, dFileTrans->isSender, dFileTrans->recvState);
        return NSTACKX_EFAILED;
    }

    /* validate file id */
    if (GetFileIdFromFileDataFrame(dFileTrans->fileList, dataFrame) == NSTACKX_RESERVED_FILE_ID) {
        DFILE_LOGE(TAG, "dFileTrans %u error. GetFileIdFromFileDataFrame failed", dFileTrans->transId);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static uint8_t CheckRecvBlockList(DFileTrans *trans)
{
    int32_t errCode = NSTACKX_EOK;
    uint8_t ret = FileManagerIsRecvBlockWritable(trans->fileManager, trans->transId, &errCode);
    if (errCode == NSTACKX_OVERFLOW) {
        trans->recvBlockListFullTimes++;
    }
    if (errCode == NSTACKX_EAGAIN) {
        trans->innerBlockListEmptyTimes++;
    }

    return ret;
}

static void TransFinishMessage(DFileTrans *trans)
{
    DFileSession *session = trans->session;

    trans->allFileDataReceived = NSTACKX_TRUE;
    DFILE_LOGI(TAG, "transId %u FINISH!!! retry send %u retry num %u not Insert Count %u %llu/%llu "
        "recvblocklist full times %llu totalSend %llu totalRecv %llu socketIndex %hhu",
        trans->transId, trans->allRetrySendCount, trans->allRetryCount, trans->notInsertCount,
        trans->receivedDataFrameCnt, trans->totalDataFrameCnt, trans->recvBlockListFullTimes,
        NSTACKX_ATOM_FETCH(&session->totalSendBlocks), NSTACKX_ATOM_FETCH(&session->totalRecvBlocks),
        ((PeerInfo *)trans->context)->socketIndex);
}

static int32_t HandleFileDataFrame(DFileTrans *trans, DFileFrame *dFileFrame)
{
    PeerInfo *peerInfo = trans->context;
    FileDataFrame *dataFrame = (FileDataFrame *)dFileFrame;
    int32_t ret = NSTACKX_EFAILED;
    uint8_t received, requests;

    if (CheckReceiverTransAndFrameValid(trans, dataFrame)) {
        goto L_ERR;
    }
    trans->recvCount++;

    if (CheckRecvBlockList(trans) != NSTACKX_TRUE) {
        if (CapsTcp(trans->session)) {
            NotifyTransAddRetryNode(trans->session, dFileFrame, 0);
        }
        goto L_TIMESTAMP_UPDATE;
    }

    ret = HandleRetransFileData(trans, dataFrame);
    if (ret != NSTACKX_EOK) {
        if (CapsLinkSeq(trans->session) && ret == LINK_SEQ_ERROR_DUPLICATE) {
            NSTACKX_ATOM_FETCH_INC(&peerInfo->duplicateCount);
            free(dataFrame);
            ret = NSTACKX_EOK;
            goto L_TIMESTAMP_UPDATE;
        } else if (!CapsLinkSeq(trans->session) && (ret == NSTACKX_OVERFLOW || ret == NSTACKX_NOEXIST)) {
            goto L_TIMESTAMP_UPDATE;
        }
        DFILE_LOGE(TAG, "transId %u error. HandleRetransFileData ret == %d", trans->transId, ret);
        goto L_ERR;
    }

    ret = WriteDataFrame(trans, dataFrame);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "transId %u error. WriteDataFrame ret == %d", trans->transId, ret);
        goto L_ERR;
    }

    received = FileListGetLastBlockReceived(trans->fileList, FileListGetNum(trans->fileList));
    requests = HaveRetryRequests(trans);
    if (trans->receivedDataFrameCnt >= trans->totalDataFrameCnt && received && !requests) {
        TransFinishMessage(trans);
    }

L_TIMESTAMP_UPDATE:
    ClockGetTime(CLOCK_MONOTONIC, &trans->ts);
L_ERR:
    return ret;
}

#define LOST_CHECK_TIMES        3
#define LOST_CHECK_UNITS        3
#define BEYOND_RANGE_TIMES      10

static int32_t LostCheck(PeerInfo *peerInfo, uint32_t maxSeq, uint32_t *pcount, LinkRetryUnit **p)
{
    LinkRetryUnit *unit = NULL;

    if (LinkBeyondRange(peerInfo->priv, maxSeq)) {
        DFILE_LOGI(TAG, "maxSequence %u beyond range", maxSeq);
        if (++peerInfo->beyondRangeTimes >= BEYOND_RANGE_TIMES) {
            peerInfo->beyondRangeTimes = 0;
            goto L_SEND;
        }
        return NSTACKX_EOK;
    }
    if (maxSeq != peerInfo->lastMaxSeq) {
        peerInfo->lastMaxSeq = maxSeq;
        peerInfo->lastTimes = 0;
        return NSTACKX_EOK;
    }
    if (++peerInfo->lastTimes < LOST_CHECK_TIMES) {
        return NSTACKX_EOK;
    }
    peerInfo->lastTimes = 0;
L_SEND:
    unit = calloc(LOST_CHECK_UNITS, sizeof(*unit));
    if (!unit) {
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_EFAILED;
    }
    for (int32_t i = 0; i < LOST_CHECK_UNITS; i++) {
        unit[i].linkSequence = LinkQueryLast(peerInfo->priv, &unit[i].transId, &unit[i].fileId, &unit[i].blockSequence);
        unit[i].socketIndex = peerInfo->socketIndex;
    }
    *pcount = LOST_CHECK_UNITS;
    *p = unit;
    DFILE_LOGI(TAG, "TLP socketIndex %hhu seq %u tid %hu fid %hu bseq %u",
               unit->socketIndex, unit->linkSequence, unit->transId, unit->fileId, unit->blockSequence);
    return NSTACKX_EOK;
}

static uint32_t CalculateMaxRtxNum(const PeerInfo *peerInfo, uint32_t nr)
{
    DFileSession *session = peerInfo->session;
    FileManager *fm = session->fileManager;
    SendBlockFrameListPara *para = NULL;
    uint32_t maxSize;
    uint8_t socketIndex = peerInfo->socketIndex;

    if (InMpEscape(session)) {
        socketIndex = session->mpSingleMode;
        peerInfo = GetPeerInfoBySocketIndex(socketIndex, session);
    }
    para = &fm->sendBlockFrameListPara[socketIndex];
    maxSize = para->sendBlockFrameList.maxSize >> 1;

#if defined(NSTACKX_WITH_LITEOS)
    if (peerInfo->connType == CONNECT_TYPE_WLAN) {
        maxSize = NSTACKX_WLAN_MAX_SIZE;
    }
#endif

    return NSTACKX_MIN(maxSize, nr);
}

static int32_t DecodeLinkSeq(PeerInfo *peerInfo, uint32_t maxSeq, DataRetryUnitZS *interval,
                             uint32_t *pcount, LinkRetryUnit **p)
{
    LinkRetryUnit *unit = NULL;
    uint32_t count = *pcount;
    uint32_t start;
    uint32_t nr = 0;
    uint32_t k = 0;
    int32_t err;

    if (p == NULL) {
        DFILE_LOGE(TAG, "p is null");
        return NSTACKX_EFAILED;
    }
    if (count == 0) {
        return LostCheck(peerInfo, maxSeq, pcount, p);
    }
    for (uint32_t i = 0; i < count; i++) {
        nr += interval[i].count;
    }
    nr = CalculateMaxRtxNum(peerInfo, nr);
    if (nr == 0) {
        goto L_OUT;
    }
    unit = calloc(nr, sizeof(LinkRetryUnit));
    if (!unit) {
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_EFAILED;
    }

    for (uint32_t i = 0; i < count; i++) {
        start = interval[i].start;
        for (uint32_t j = 0; j < interval[i].count; j++) {
            if (k == nr) {
                goto L_BREAK;
            }
            unit[k].socketIndex = peerInfo->socketIndex;
            unit[k].linkSequence = start + j;
            err = LinkQuerySeq(peerInfo->priv, start + j, &unit[k].transId, &unit[k].fileId, &unit[k].blockSequence);
            if (err != 0) {
                DFILE_LOGE(TAG, "LinkQuerySeq failed seq %u err %d", start + j, err);
                break;
            }
            k++;
        }
    }
L_BREAK:
    LinkEraseSeqUntil(peerInfo->priv, maxSeq);

L_OUT:
    *p = unit;
    *pcount = k;
    return NSTACKX_EOK;
}

static int32_t PrepareRetranList(DFileTrans *dFileTrans, DataRetryUnit *retryList, LinkRetryUnit *retryUnits,
                                 uint32_t count)
{
    int32_t ret;
    if (CapsLinkSeq(dFileTrans->session)) {
        ret = FileManagerSendRetranListZS(dFileTrans->fileManager, retryUnits, count);
        free(retryUnits);
    } else {
        ret = FileManagerSendRetranList(dFileTrans->fileManager, retryList, count,
            dFileTrans->transId);
    }
    return ret;
}

static void ClearRetransFileFrameInSendList(DFileTrans *dFileTrans, uint32_t blockSequence)
{
    FileManager *fileManager = dFileTrans->fileManager;
    BlockFrame *blockFrame = NULL;
    uint32_t i;
    SendBlockFrameListPara *para = NULL;
    uint32_t clearCount;
    for (i = 0; i < fileManager->sendFrameListNum; i++) {
        clearCount = 0;
        para = &fileManager->sendBlockFrameListPara[i];
        List *pos = NULL;
        List *tmp = NULL;
        if (PthreadMutexLock(&para->sendBlockFrameList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex lock error");
            return;
        }
        LIST_FOR_EACH_SAFE(pos, tmp, &para->sendBlockFrameList.head) {
            blockFrame = (BlockFrame *)pos;
            if (blockFrame->fileDataFrame->header.transId ==  htons(dFileTrans->transId)) {
                if (para->sendRetranListTail == &blockFrame->list) {
                    para->sendRetranListTail = blockFrame->list.prev;
                }
                ListRemoveNode(&blockFrame->list);
                para->sendBlockFrameList.size--;
                if (blockFrame->dtor) {
                    blockFrame->dtor(blockFrame);
                }
                blockFrame = NULL;
                SemPost(&para->semBlockListNotFull);
                clearCount++;
            }
        }

        if (clearCount) {
            para->dropOnePacket = 1;
            para->blockSequence = blockSequence;
        }

        if (PthreadMutexUnlock(&para->sendBlockFrameList.lock) != 0) {
            DFILE_LOGE(TAG, "pthread mutex unlock error");
            return;
        }

        if (clearCount) {
            DFILE_LOGI(TAG, "sendList %u clear transid: %u, total: %u files", i, dFileTrans->transId, clearCount);
        }
    }
}

static int32_t CheckAckTransPara(DFileTrans *dFileTrans)
{
    if (dFileTrans->context == NULL || (dFileTrans->sendState != STATE_SEND_FILE_DATA_ONGOING &&
        dFileTrans->sendState != STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME)) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static void HandleDfileRetranFileAck(DFileTrans *dFileTrans, DataRetryUnit *retryList)
{
    int32_t ret;

    if (retryList == NULL) {
        DFILE_LOGE(TAG, "Invalid input retryList");
        return;
    }

    ClearRetransFileFrameInSendList(dFileTrans, retryList[0].blockSequence);
#ifdef ABM_SWITCH
    ret = FileManagerResetSendOutSet(dFileTrans->fileManager, retryList[0].fileId,
        retryList[0].blockSequence, dFileTrans->transId, dFileTrans->session->abmSwitchStatus);
#else
    ret = FileManagerResetSendOutSet(dFileTrans->fileManager, retryList[0].fileId,
                                     retryList[0].blockSequence, dFileTrans->transId);
#endif
    DFILE_LOGI(TAG, "transId %u RetransFile fileId %u sequenceId %u new out set make %d drops",
        dFileTrans->transId, retryList[0].fileId, retryList[0].blockSequence, ret);
}

static bool IsOldVersion(uint32_t remoteDFileVersion)
{
    return remoteDFileVersion < NSTACKX_DFILE_ABM_MIN_VERSION ||
        NSTACKX_DFILE_VERSION < NSTACKX_DFILE_ABM_MIN_VERSION;
}

static bool g_isRetranOccurred = false;

static int32_t HandleDfileNoRetranFileAck(DFileTrans *dFileTrans, const DataRetryFeedback *feedback,
    DataRetryUnit *retryList, LinkRetryUnit *retryUnits, uint32_t count)
{
#ifdef ABM_SWITCH
    if (!g_isRetranOccurred) {
        uint8_t isErrorOccurred = NSTACKX_FALSE;
        FileListTask *fileList =
            GetFileListById(&dFileTrans->fileManager->taskList, dFileTrans->transId, &isErrorOccurred);
        if (fileList != NULL && !isErrorOccurred) {
            if (fileList->newReadOutSet.counter != 0) {
                fileList->newReadOutSet.counter = 0;
                DFILE_LOGD(TAG, "ABM_SWITCH newReadOutSet.counter reset to 0");
            }
        } else {
            DFILE_LOGW(TAG, "get target file list error");
        }
    }
    g_isRetranOccurred = false;
#endif
    if (!CapsTcp(dFileTrans->session)) {
        PeerInfo *peerInfo = (PeerInfo *)(dFileTrans->context);
        IsOldVersion(peerInfo->remoteDFileVersion) ? AdjustClientSendRate(dFileTrans->context, feedback) :
            AdjustClientSendRateV2(dFileTrans->context, (DataRetryFeedbackV2 *)feedback);
    }
    if (count) {
        return PrepareRetranList(dFileTrans, retryList, retryUnits, count);
    }
    return NSTACKX_EOK;
}

static int32_t DecodeAckFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame, DataRetryUnit **retryList,
    uint32_t *count, DataRetryFeedback *feedback)
{
    int32_t ret;
    PeerInfo *peerInfo = (PeerInfo *)(dFileTrans->context);

    if (IsOldVersion(peerInfo->remoteDFileVersion)) {
        ret = DecodeFileDataAckFrame((FileDataAckFrame *)dFileFrame, retryList, count, feedback,
            peerInfo->dstAddr.sin_family == AF_INET6);
    } else {
        ret = DecodeFileDataAckFrameV2((FileDataAckFrameV2 *)dFileFrame, retryList, count,
                                       (DataRetryFeedbackV2 *)feedback, peerInfo->dstAddr.sin_family == AF_INET6);
    }

    return ret;
}

static int32_t HandleFileDataAckFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame)
{
    DataRetryUnit *retryList = NULL;
    DataRetryUnitZS *interval = NULL;
    LinkRetryUnit *retryUnits = NULL;
    uint32_t count = 0;
    DataRetryFeedbackZS feedbackZS;
    DataRetryFeedbackV2 feedbackV2;
    DataRetryFeedback *feedback = CapsLinkSeq(dFileTrans->session) ? ((DataRetryFeedback *)&feedbackZS) :
        ((DataRetryFeedback *)&feedbackV2);
    int32_t ret;
    PeerInfo *peerInfo = (PeerInfo *)(dFileTrans->context);

    if (CheckAckTransPara(dFileTrans) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CapsLinkSeq(dFileTrans->session)) {
        ret = DecodeFileDataAckFrameZS(peerInfo, (FileDataAckFrameZS *)(void *)dFileFrame,
                                       &interval, &count, &feedbackZS);
    } else {
        ret = DecodeAckFrame(dFileTrans, dFileFrame, &retryList, &count, feedback);
    }
    if (ret != NSTACKX_EOK) {
        goto L_EXIT;
    }
    if (CapsLinkSeq(dFileTrans->session)) {
        ret = DecodeLinkSeq(dFileTrans->context, feedbackZS.maxSequence, interval, &count, &retryUnits);
        if (ret != NSTACKX_EOK) {
            goto L_EXIT;
        }
        ClearDfileAckRetransFileFlag(dFileFrame);
    }
    if (IsOldVersion(peerInfo->remoteDFileVersion) ? CheckDfileAckRetranFileFlag((FileDataAckFrame *)dFileFrame) :
        CheckDfileAckRetranFileFlagV2((FileDataAckFrameV2 *)dFileFrame)) {
        g_isRetranOccurred = true;
        if (count != 1) {
            return NSTACKX_EINVAL;
        }
        AdjustAckInterval(dFileTrans->context);
        HandleDfileRetranFileAck(dFileTrans, retryList);
    } else {
        ret = HandleDfileNoRetranFileAck(dFileTrans, feedback, retryList, retryUnits, count);
    }
L_EXIT:
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->ts);
    dFileTrans->lostAckCnt = 0;
    return NSTACKX_EOK;
}

#ifdef DFILE_ADAPT_MTP
static void DFileMpTransferdone(void *arg)
{
    (void)arg;
}
#endif

static int32_t HandleTransferDoneFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame)
{
    int32_t err;

    if (!dFileTrans->isSender) {
        return NSTACKX_EFAILED;
    }

    if (dFileTrans->sendState != STATE_WAIT_FOR_FILE_TRANSFER_DONE_FRAME &&
        dFileTrans->sendState != STATE_SEND_FILE_TRANSFER_DONE_ACK &&
        dFileTrans->sendState != STATE_SEND_FILE_DATA_ONGOING) {
        DFILE_LOGE(TAG, "transId %u, HandleTransferDoneFrame failed.sendState %d",
                   dFileTrans->transId, dFileTrans->sendState);
        return NSTACKX_EFAILED;
    }

    if (!dFileTrans->fileTransferDoneReceived) {
        NSTACKX_ATOM_SET(&dFileTrans->session->transIdSendDone, dFileTrans->transId);
        dFileTrans->fileTransferDoneReceived = NSTACKX_TRUE;
#ifdef DFILE_ADAPT_MTP
        if (dFileTrans->session->useMtpFlag && dFileTrans->session->mtpSession->isDpaEnable) {
            DFILE_LOGI(TAG, "trans with dpa, post transdonesem");
            SemPost(&dFileTrans->session->mtpSession->dpaCtx->transDoneSem);
        }
        if (!dFileTrans->session->isMultiPathMtpV2 && dFileTrans->session->isMultiPathMtp) {
            dFileTrans->session->mtpSession->transferDoneTransId = dFileTrans->transId;
            if (MtpPostEvent(dFileTrans->session->mtpSession->node,
                DFileMpTransferdone, dFileTrans->session->mtpSession) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "PostEvent to mtpsession failed");
                dFileTrans->session->mtpSession->transferDoneTransId = -1;
                return NSTACKX_EFAILED;
            }
        }
#endif
        if (CapsLinkSeq(dFileTrans->session)) {
            err = DecodeFileTransferDoneZS(dFileTrans, (FileTransferDoneFrameZS *)dFileFrame);
        } else {
            err = DecodeFileTransferDoneFrame(dFileTrans, dFileTrans->fileList, (FileTransferDoneFrame *)dFileFrame);
        }
        if (err != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static void DFileHandleFileIdSuccFrame(DFileTrans *dFileTrans, const DFileFrame *dFileFrame)
{
    if (!dFileTrans->isSender || !CapsResumableTrans(dFileTrans->session)) {
        return;
    }

    if (!dFileTrans->fileList->fileIdSuccFrame) {
        dFileTrans->fileList->fileIdSuccFrame = calloc(1, dFileTrans->session->maxFrameSize);
        if (!dFileTrans->fileList->fileIdSuccFrame) {
            DFILE_LOGE(TAG, "malloc fail");
            dFileTrans->sendState = STATE_SEND_FILE_FAIL;
            return;
        }
    }

    dFileTrans->fileList->fileIdSuccFrameLen = ntohs(dFileFrame->header.length);
    if (dFileTrans->fileList->fileIdSuccFrameLen > dFileTrans->session->maxFrameSize) {
        DFILE_LOGE(TAG, "fileIdSuccFrameLen is longer than maxFrameSize");
        return;
    }
    if (memcpy_s(dFileTrans->fileList->fileIdSuccFrame, dFileTrans->fileList->fileIdSuccFrameLen,
        dFileFrame->payload, dFileTrans->fileList->fileIdSuccFrameLen) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "memcpy_s fail");
        return;
    }
    uint16_t *fileIdPtr = (uint16_t *)dFileTrans->fileList->fileIdSuccFrame;
    size_t fileNums = dFileTrans->fileList->fileIdSuccFrameLen / sizeof(uint16_t);
    uint16_t fileId;
    for (uint16_t i = 0; i < fileNums; i++, fileIdPtr++) {
        fileId = ntohs(*fileIdPtr);
        if (fileId == 0 || fileId > FileListGetNum(dFileTrans->fileList)) {
            continue;
        }
        FileListSetFileSendSuccess(dFileTrans->fileList, fileId);
    }
}

int32_t HandleDFileFrame(DFileTrans *dFileTrans, DFileFrame *dFileFrame)
{
    int32_t ret = NSTACKX_EFAILED;

    if (dFileTrans->mtu == 0 || DFileTransStateFinished(dFileTrans)) {
        return ret;
    }

    switch (dFileFrame->header.type) {
        case NSTACKX_DFILE_FILE_HEADER_FRAME:
        case NSTACKX_DFILE_FILE_HEADER_FRAME_V2:
            ret = HandleFileNameTableFrame(dFileTrans, dFileFrame);
            break;
        case NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME:
            ret = HandleFileTableAckFrame(dFileTrans, dFileFrame);
            break;
        case NSTACKX_DFILE_FILE_DATA_FRAME:
            ret = HandleFileDataFrame(dFileTrans, dFileFrame);
            break;
        case NSTACKX_DFILE_FILE_DATA_ACK_FRAME:
            ret = HandleFileDataAckFrame(dFileTrans, dFileFrame);
            break;
        case NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME:
            ret = HandleTransferDoneFrame(dFileTrans, dFileFrame);
            break;
        case NSTACKX_DFILE_FILE_TRANSFER_DONE_ACK_FRAME:
            if (!dFileTrans->isSender) {
                dFileTrans->fileTransferDoneAcked = NSTACKX_TRUE;
            }
            ret = NSTACKX_EOK;
            break;
        case NSTACKX_DFILE_FILEID_SUCC_FRAME:
            DFileHandleFileIdSuccFrame(dFileTrans, dFileFrame);
            break;
        default:
            break;
    }

    /* Continue FSM as per frame */
    TransferFsm(dFileTrans);
    if (dFileTrans->isAckSend) {
        NotifyTransMsg(dFileTrans, DFILE_TRANS_MSG_FILE_SEND_ACK);
        dFileTrans->isAckSend = NSTACKX_FALSE;
    }
    DFileTransNotifyEndMsg(dFileTrans);

    return ret;
}

void DFileTransProcess(DFileTrans *dFileTrans)
{
    if (dFileTrans->mtu == 0 || DFileTransStateFinished(dFileTrans)) {
        DFILE_LOGI(TAG, "session %d transId %hu in wrong state mtu %hu send-state %u recv-state %u",
            dFileTrans->session->sessionId, dFileTrans->transId, dFileTrans->mtu, dFileTrans->sendState,
            dFileTrans->recvState);
        return;
    }

    TransferFsm(dFileTrans);
    dFileTrans->isAckSend = NSTACKX_FALSE;
    DFileTransNotifyEndMsg(dFileTrans);
}

DFileTrans *DFileTransCreate(const DFileTransPara *para)
{
    DFileTrans *dFileTrans = malloc(sizeof(DFileTrans));
    if (dFileTrans == NULL) {
        return NULL;
    }
    (void)memset_s(dFileTrans, sizeof(DFileTrans), 0, sizeof(DFileTrans));

    dFileTrans->fileList = FileListCreate();
    if (dFileTrans->fileList == NULL) {
        free(dFileTrans);
        return NULL;
    }

    dFileTrans->lastSentHeaderFileId = -1;
    dFileTrans->isSender = para->isSender;
    dFileTrans->transId = para->transId;
    dFileTrans->fileManager = para->fileManager;
    dFileTrans->connType = para->connType;
    dFileTrans->writeHandle = para->writeHandle;
    dFileTrans->msgReceiver = para->msgReceiver;
    dFileTrans->context = para->context;
    dFileTrans->session = para->session;
    dFileTrans->onRenameFile = para->onRenameFile;
    dFileTrans->shouldSendAckDividor = NSTACKX_SEND_ACK_PER_THREE_RECYCLE;
    NSTACKX_ATOM_SET(&dFileTrans->refCnt, 1);

    dFileTrans->notifyProgressTimer = TimerStart(para->session->epollfd, NSTACKX_DFILE_NOTIFY_TIMEOUT,
                                                 NSTACKX_TRUE, DFileNotifyTransProgressHandle, dFileTrans);
    if (dFileTrans->notifyProgressTimer == NULL) {
        LOGE(TAG, "setting timer creat fail");
        FileListDestroy(dFileTrans->fileList);
        free(dFileTrans);
        return NULL;
    }
    ClockGetTime(CLOCK_MONOTONIC, &dFileTrans->lastRecordTime);
    dFileTrans->transMsg.maxRate = 0;
    dFileTrans->emptyFileNum = 0;
    ListInitHead(&dFileTrans->retryList);
    ListInitHead(&dFileTrans->resetList);

    if (ConfigDFileTrans(dFileTrans->connType, &dFileTrans->config) != NSTACKX_EOK) {
        TimerDelete(dFileTrans->notifyProgressTimer);
        FileListDestroy(dFileTrans->fileList);
        free(dFileTrans);
        return NULL;
    }

    DFILE_LOGI(TAG, "create dfiletrans transId %u", dFileTrans->transId);
    return dFileTrans;
}

void DFileTransDestroy(DFileTrans *dFileTrans, uint8_t isForce)
{
    if (NSTACKX_ATOM_FETCH_DEC(&dFileTrans->refCnt) > 1) {
        return;
    }
    RemoveTransInSlot(dFileTrans->transId, dFileTrans->session);
    MpSingleModeCheck(dFileTrans);

    if (dFileTrans->fileList->vtransFlag) {
        if (isForce == NSTACKX_FALSE) {
            DFileVtransDelayDestroy(dFileTrans);
        } else {
            DFileVtransForceDestroy(dFileTrans);
        }
        return;
    }

    dFileTrans->session->allTaskCount--;

    RealTransDestroy(dFileTrans);
}

static int GetClockTimeStamp(clockid_t clkId, uint64_t *stamp)
{
    struct timespec now;
    ClockGetTime(clkId, &now);
    *stamp = (uint64_t)now.tv_sec * (uint64_t)S_TO_US + (uint64_t)now.tv_nsec / (uint64_t)US_TO_NS;
    return NSTACKX_EOK;
}

static void EncodeDfileFramePlaintExtHdr(uint8_t *dstBuf, uint8_t *srcBuf)
{
    (void)memcpy_s(dstBuf, DFILE_FRAME_HEADER_LEN, srcBuf, DFILE_FRAME_HEADER_LEN);
    ((DFileFrameHeader *)dstBuf)->length = htons(ntohs(((DFileFrameHeader *)dstBuf)->length) +
        DFILE_CTRL_FRAME_EXT_LEN + GCM_ADDED_LEN);
}

int GetEncryptedFrame(DFileTrans *dFileTrans, uint8_t *encodeBuff)
{
    uint64_t timeStamp;
    if (GetClockTimeStamp(CLOCK_MONOTONIC, &timeStamp) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    *(uint64_t *)dFileTrans->encodeBuffer = htobe64(timeStamp);
    dFileTrans->sendBufferLength += DFILE_CTRL_FRAME_TS_LEN;
    SetDfileFrameTransID((DFileFrame *)encodeBuff, dFileTrans->transId);
    EncodeDfileFramePlaintExtHdr(dFileTrans->sendBuffer, encodeBuff);

    if (AesGcmEncrypt(dFileTrans->encodeBuffer, dFileTrans->sendBufferLength, &dFileTrans->session->cryptPara,
        dFileTrans->sendBuffer + DFILE_FRAME_HEADER_LEN, dFileTrans->sendBufferLength + GCM_ADDED_LEN) == 0) {
        DFILE_LOGE(TAG, "data encrypt failed");
        return NSTACKX_EFAILED;
    }
    dFileTrans->sendBufferLength += GCM_ADDED_LEN;
    dFileTrans->sendBufferLength += DFILE_FRAME_HEADER_LEN;
    return NSTACKX_EOK;
}

int GetEncryptedFrameWithoutTrans(uint8_t *plaintBuff, uint8_t *outBuff, size_t *len, DFileSession *session)
{
    uint64_t timeStamp;
    if (GetClockTimeStamp(CLOCK_MONOTONIC, &timeStamp) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    *(uint64_t *)plaintBuff = htobe64(timeStamp);
    *len += DFILE_CTRL_FRAME_TS_LEN;
    EncodeDfileFramePlaintExtHdr(outBuff, plaintBuff + DFILE_CTRL_FRAME_TS_LEN);
    if (AesGcmEncrypt(plaintBuff, *len, &session->cryptPara,
        outBuff + DFILE_FRAME_HEADER_LEN, *len + GCM_ADDED_LEN) == 0) {
        DFILE_LOGE(TAG, "data encrypt failed");
        return NSTACKX_EFAILED;
    }
    *len += GCM_ADDED_LEN;
    *len += DFILE_FRAME_HEADER_LEN;
    return NSTACKX_EOK;
}
