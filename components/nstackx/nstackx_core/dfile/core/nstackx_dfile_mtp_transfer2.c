/*
 * Copyright (c) 2023~2026 Huawei Device Co., Ltd.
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

#ifdef DFILE_ADAPT_MTP
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "nstackx_dfile_mtp_transfer.h"
#include <sys/sendfile.h>
#include <sys/time.h>
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_mtp_file.h"
#include "securec.h"
#include "nstackx_dfile_log.h"
#include "nstackx_error.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "nstackx_dfile_retransmission.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_dfx.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_file_buffer_manager.h"
#include "nstackx_dfile_inner.h"
#include "nstackx_dfile_mtp_recv.h"
#include "nstackx_dfile_mtp_dpa.h"

#define TAG "nStackXDFileMTP"

uint64_t GetMinFrameSize(uint64_t a, uint64_t b)
{
    return a < b ? a : b;
}

void ModEpollEvents(EpollDesc epollFd, MtpSession *mtpSession, __poll_t events, uint8_t sockId)
{
    if (mtpSession == NULL || sockId >= NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGI(TAG, "mtpSession is null or sockid: %u", sockId);
        return;
    }
    DFILE_LOGI(TAG, "events: %u, sockId: %u", events, sockId);
    struct epoll_event ev;
    if (mtpSession->dFileSession->sessionType == DFILE_SESSION_TYPE_CLIENT && mtpSession->mtpSocket[sockId] != NULL &&
        mtpSession->mtpSocket[sockId]->sockTask != NULL && mtpSession->mtpSocket[sockId]->sockfd != INVALID_SOCKET) {
        ev.events = events;
        mtpSession->mtpSocket[sockId]->sockTask->sockId = (uint32_t)sockId;
        ev.data.ptr = (void *)mtpSession->mtpSocket[sockId]->sockTask;
        if (epoll_ctl(epollFd, EPOLL_CTL_MOD, mtpSession->mtpSocket[sockId]->sockfd, &ev) != 0) {
            DFILE_LOGE(TAG, "epoll_ctl failed: fd %d, errno %d", mtpSession->mtpSocket[sockId]->sockfd, errno);
        }
    }
    if (mtpSession->dFileSession->sessionType == DFILE_SESSION_TYPE_SERVER &&
        mtpSession->mtpAcceptSocket[sockId] != NULL && mtpSession->mtpAcceptSocket[sockId]->sockfd != INVALID_SOCKET &&
        mtpSession->mtpAcceptSocket[sockId]->sockTask != NULL) {
        ev.events = events;

        mtpSession->mtpAcceptSocket[sockId]->sockTask->sockId = (uint32_t)sockId;
        ev.data.ptr = (void *)mtpSession->mtpAcceptSocket[sockId]->sockTask;
        if (epoll_ctl(epollFd, EPOLL_CTL_MOD, mtpSession->mtpAcceptSocket[sockId]->sockfd, &ev) != 0) {
            DFILE_LOGE(TAG, "epoll_ctl events: %u, sockId: %u, errno: %d", events, sockId, errno);
        }
    }
}

#ifdef ENABLE_IOURING
void PrintMtpErrorLog(MtpSession *mtpSession)
{
    PrintMtpSockStat(mtpSession);
    struct io_uring *ring0 = &mtpSession->libUring[0].ring;
    int32_t cqeCnt0 = (*ring0->cq.ktail - *ring0->cq.khead);
    int32_t sqeCnt0 = (*ring0->sq.ktail - *ring0->sq.khead);
    struct io_uring *ring1 = &mtpSession->libUring[1].ring;
    int32_t cqeCnt1 = (*ring1->cq.ktail - *ring1->cq.khead);
    int32_t sqeCnt1 = (*ring1->sq.ktail - *ring1->sq.khead);
    DFILE_LOGI(TAG, "sockid 0, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, noConsumeEntries: %d, "
        "readyIndex: %d, inPipeCnt: %d, needToSwapList: %d"
        "sockid 1, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, noConsumeEntries: %d, "
        "readyIndex: %d, inPipeCnt: %d, needToSwapList: %d",
        LfQueueGetCnt(&mtpSession->freeQueueBuffers[0]), cqeCnt0, sqeCnt0,
        NSTACKX_ATOM_FETCH(&mtpSession->libUring[0].noConsumeEntries),
        mtpSession->freeQueueBuffers[0].readyIndex,
        NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[0].inPipeCnt),
        mtpSession->needToSwapList[0],
        LfQueueGetCnt(&mtpSession->freeQueueBuffers[1]), cqeCnt1, sqeCnt1,
        NSTACKX_ATOM_FETCH(&mtpSession->libUring[1].noConsumeEntries),
        mtpSession->freeQueueBuffers[1].readyIndex,
        NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[1].inPipeCnt),
        mtpSession->needToSwapList[1]);
}
#endif
static int32_t SendHeader(MtpSession *mtpSession, uint8_t *frame, size_t length, SocketDesc sockfd)
{
    int sendRet = 0;
    size_t offset = 0;
    int32_t ret = NSTACKX_EFAILED;
    uint32_t cnt = 0;
    do {
        if (MtpSessionCheckCloseFlag(mtpSession)) {
            DFILE_LOGE(TAG, "send frame failed, sendRet: %d, ret:%d, cnt: %u, fd:%d, errno:%d",
                sendRet, ret, cnt, sockfd, errno);
#ifdef ENABLE_IOURING
            if (mtpSession->dFileSession->isMultiPathMtp) {
                PrintMtpErrorLog(mtpSession);
            }
#endif
            return NSTACKX_EFAILED;
        }
        cnt++;
        if (cnt == UINT32_MAX) {
            DFILE_LOGE(TAG, "send frame MAX, sendRet: %d, ret:%d, cnt: %u, fd:%d, errno:%d",
                sendRet, ret, cnt, sockfd, errno);
#ifdef ENABLE_IOURING
            if (mtpSession->dFileSession->isMultiPathMtp) {
                PrintMtpErrorLog(mtpSession);
            }
#endif
        }
        sendRet = send(sockfd, frame + offset, length - offset, 0);
        if (sendRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "send frame failed, sendRet: %d, ret:%d, cnt: %u, fd:%d, errno:%d",
                sendRet, ret, cnt, sockfd, errno);
#ifdef ENABLE_IOURING
            if (mtpSession->dFileSession->isMultiPathMtp) {
                PrintMtpErrorLog(mtpSession);
            }
#endif
            return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
        }
        offset += (size_t)sendRet;
    } while (offset < length);
    return NSTACKX_EOK;
}

static int32_t HandleSinglePathSend(MtpTransferTask *mtpTransferTask, int sockId)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpSession->mtpSocket[sockId]->sockfd;
    int32_t ret = NSTACKX_EOK;
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, &mtpTransferTask->headerList)
    {
        FileHeaderList *headerListNode = (FileHeaderList *)pos;
        if (headerListNode == NULL || headerListNode->ptr == NULL) {
            continue;
        }
        ret = SendHeader(mtpSession, headerListNode->ptr, headerListNode->sendBufferLength, sockfd);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Failed to send frame via single path, fd:%d, error code: %d", sockfd, ret);
            return ret;
        }
    }

    mtpTransferTask->sendHeaderFlags |= (1u << sockId);
    DFILE_LOGI(TAG, "Frame sent successfully via single path, sockId:%d", sockId);

    return ret;
}

static int32_t HandleMultiPathSend(MtpTransferTask *mtpTransferTask, uint8_t *frame, size_t length)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    int32_t ret = NSTACKX_EFAILED;

    mtpTransferTask->sendHeaderFlags = 0;
    for (uint16_t i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        if (!(mtpSession->activePathFlags & (1u << i))) {
            continue;
        }

        SocketDesc sockfd = mtpSession->mtpSocket[i]->sockfd;
        ret = SendHeader(mtpSession, frame, length, sockfd);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "Failed to send frame via path %d, fd:%d, error code: %d", i, sockfd, ret);
            if (i == 1) {
                HandleSocketFailure(mtpTransferTask, mtpTransferTask->mtpSession, i);
                continue;
            } else {
                return ret;
            }
        }
        mtpTransferTask->sendHeaderFlags |= (1u << i);
    }

    return NSTACKX_EOK;
}

int32_t SendMtpFrame(MtpTransferTask *mtpTransferTask, uint8_t *frame,
    size_t length, bool multiPathSend, int sockId)
{
    int32_t ret = NSTACKX_EFAILED;
    if (multiPathSend) {
        ret = HandleMultiPathSend(mtpTransferTask, frame, length);
    } else {
        ret = HandleSinglePathSend(mtpTransferTask, sockId);
    }
    return ret;
}

PeerInfo *MtpSearchPeerInfoNode(const DFileSession *session)
{
    List *pos = NULL;
    PeerInfo *peerInfo = NULL;
    LIST_FOR_EACH(pos, &session->peerInfoChain) {
        peerInfo = (PeerInfo *)pos;
        if (peerInfo->session->sessionId == session->sessionId && peerInfo->isValid) {
            return peerInfo;
        }
    }
    return NULL;
}

static int32_t CheckMtpAllFileNameReceived(MtpSession *mtpSession, DFileTrans *trans)
{
    if (!trans->allFileNameReceived) {
        /* Check whether all file names are receviced only when previous allFileNameReceived is false */
        trans->allFileNameReceived = FileListAllFileNameReceived(trans->fileList);
        if (trans->allFileNameReceived) {
            NotifyTransMsg(trans, DFILE_TRANS_MSG_FILE_LIST_RECEIVED);
            mtpSession->receiverStatus = MTP_RECEIVER_STATUS_FILE;
        }
    } else {
        mtpSession->receiverStatus = MTP_RECEIVER_STATUS_FILE;
    }
    return NSTACKX_EOK;
}

typedef struct {
    DFileTrans *dFileTrans;
    bool setMtpRecvDoneFlag;
} MtpReadDFileFrameCtx;

static void MtpReadDFileFrameHandle(void *arg)
{
    MtpReadDFileFrameCtx *ctx = (MtpReadDFileFrameCtx *)arg;
    if (ctx->setMtpRecvDoneFlag) {
        ctx->dFileTrans->mtpRecvDoneFlag = NSTACKX_TRUE;
    }
    free(ctx);
}

void MtpUpdataDFileTransFSM(DFileSession *dFileSession, DFileTrans *trans, bool setMtpRecvDoneFlag)
{
    MtpReadDFileFrameCtx *ctx = (MtpReadDFileFrameCtx *)calloc(1, sizeof(MtpReadDFileFrameCtx));
    if (ctx == NULL) {
        DFILE_LOGD(TAG, "ctx calloc failed");
        return;
    }
    ctx->dFileTrans = trans;
    ctx->setMtpRecvDoneFlag = setMtpRecvDoneFlag;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd, MtpReadDFileFrameHandle, ctx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post mtp read dfile frame failed");
        MTP_ATOM_FETCH_DEC(&dFileSession->unprocessedReadEventCount);
        dFileSession->mainLoopActiveReadFlag = NSTACKX_TRUE;
        free(ctx);
    } else {
        dFileSession->mainLoopActiveReadFlag = NSTACKX_FALSE;
    }
}

int32_t MtpProcessDFileFrame(MtpSession *mtpSession, uint8_t *frame)
{
    DFileSession *dFileSession = mtpSession->dFileSession;
    DFileFrame *dFileFrame = (DFileFrame *)frame;
    if (dFileFrame->header.type != NSTACKX_DFILE_FILE_HEADER_FRAME &&
        dFileFrame->header.type != NSTACKX_DFILE_FILE_HEADER_FRAME_V2) {
        DFILE_LOGE(TAG, "mtp useless frame");
        return NSTACKX_EFAILED;
    }

    uint16_t transId = ntohs(dFileFrame->header.transId);
    if (transId == 0) {
        DFILE_LOGE(TAG, "transId is 0");
        return NSTACKX_EFAILED;
    }

    PeerInfo *peerInfo = MtpSearchPeerInfoNode(dFileSession);
    if (peerInfo == NULL) {
        DFILE_LOGE(TAG, "can't find peerInfo");
        return NSTACKX_EFAILED;
    }
    SetPeerInfoStateNegotiated(peerInfo);

    DFileTrans *trans = SearchDFileTransNode(&(dFileSession->dFileTransChain), transId);
    if (trans == NULL) {
        if (IsTransIdDone(dFileSession, transId) == NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        trans = CreateTrans(transId, dFileSession, peerInfo, NSTACKX_FALSE);
        if (trans == NULL) {
            NotifyCreateTransFailed(dFileSession);
            return NSTACKX_ENOMEM;
        }
        if (DFileTransSetMtu(trans, peerInfo->mtuInuse) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "set trans mtu failed");
        }
        CalculateSessionTransferRatePrepare(dFileSession);
        ListInsertTail(&(dFileSession->dFileTransChain), &(trans->list));
        peerInfo->currentTransCount++;
        trans->oriPeerInfo = peerInfo;
    }

    int32_t ret = DecodeFileHeaderFrame(trans, trans->fileList, (FileHeaderFrame *)dFileFrame);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "decode file hearder frame failed");
        return ret;
    }

    ret = CheckMtpAllFileNameReceived(mtpSession, trans);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "check all file name received failed");
        return ret;
    }
    MtpUpdataDFileTransFSM(dFileSession, trans, NSTACKX_FALSE);
    return NSTACKX_EOK;
}

typedef struct {
    DFileSession *dFileSession;
    DFileMsg sessionMsg;
    DFileTransMsg transMsg;
} MtpNotifySessionMsgCtx;

static void MtpNoticeSessionProgress(void *arg)
{
    MtpNotifySessionMsgCtx *ctx = arg;
    DFileSession *dFileSession = ctx->dFileSession;

    DFileTrans *dFileTrans = SearchDFileTransNode(&(dFileSession->dFileTransChain),
        ctx->transMsg.transferUpdate.transId);
    if (dFileTrans == NULL) {
        DFILE_LOGW(TAG, "session %d trans is closed, no notify required", dFileSession->sessionId);
        free(ctx);
        return;
    }
    DFileCopyTransMsg(dFileTrans, &ctx->transMsg);

    free(ctx);
}

void PrintMtpSockStat(MtpSession *mtpSession)
{
    if (mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        return;
    }

    struct mtp_sock_stat stat;
    socklen_t optlen = sizeof(stat);
    for (int sockId = 0; sockId < NSTACKX_MULTI_PATH_NUM; sockId++) {
        if (mtpSession->activePathFlags & (1u << sockId)) {
            int32_t ret = getsockopt(mtpSession->mtpSocket[sockId]->sockfd, SOL_MTP, MTP_STATS, &stat, &optlen);
            if (ret == 0) {
                DFILE_LOGI(TAG, "linktype: %d, stats: out_segs %u out_msgs %u unfulfill %u retrans %u in_acks %u",
                    mtpSession->dFileSession->linkType[sockId], stat.out_segs, stat.out_msgs,
                    stat.out_segs_unfulfilled, stat.out_segs_retrans, stat.in_acks);
                DFILE_LOGI(TAG, "stats: app_limit %u rwnd_limit %u cwnd_limit %u out_dev_limit %u out_dsq_limit %u"
                    " out_dev_error %u cwnd_reduction %u cwnd_undo_reduction %u cwnd %u srtt %u"
                    " limit_output_bytes %u rto_times %u rto_init %u rto_exit %u send_rate %llu sk_wmem_queued %u"
                    " sk_sndbuf %u snd_nxt %u packets_out %u sacked_out %u lost_out %u retrans_out %u",
                    stat.out_app_limit, stat.out_rwnd_limit, stat.out_cwnd_limit, stat.out_dev_limit,
                    stat.out_dsq_limit, stat.out_dev_error, stat.cwnd_reduction, stat.cwnd_undo_reduction,
                    stat.cwnd, stat.srtt, stat.limit_output_bytes, stat.rto_times, stat.rto_init, stat.rto_exit,
                    stat.send_rate, stat.sk_wmem_queued, stat.sk_sndbuf, stat.snd_nxt,
                    stat.packets_out, stat.sacked_out, stat.lost_out, stat.retrans_out);
            }
        }
        if (mtpSession->dFileSession->isMultiPathMtp) {
            DFILE_LOGI(TAG, "sock0 sendLimit: %u, sendLimitBlockTime: %u ms; "
                "sock1 sendLimit: %u, sendLimitBlockTime: %u ms",
                mtpSession->sendLimit[0], mtpSession->sendLimitBlockTime[0],
                mtpSession->sendLimit[1], mtpSession->sendLimitBlockTime[1]);
        }
    }
}

static void MtpControlSendSpeed(MtpTransferTask *mtpTransferTask)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpTransferTask->mtpSession->sessionType != MTP_SESSION_TYPE_CLIENT) {
        return;
    }
    uint32_t frameSize = mtpSession->dFileSession->isMultiPathMtp ? mtpSession->msgSize : mtpSession->maxFrameSize;
    if (mtpSession->dFileSession->speedLimit <= DFILE_MAX_POSSIBLE_RATE_MB) {
        uint32_t dfileSpeedLimit = mtpSession->dFileSession->speedLimit;
        if (mtpSession->isDpaEnable && IsMultipathRunning(mtpSession) &&
            mtpTransferTask->sendStatus != MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE) {
            dfileSpeedLimit = dfileSpeedLimit * DFILE_MTP_USB_SPEED_LIMIT_PROPORTION;
        }
        mtpTransferTask->amendSendRate = dfileSpeedLimit * DFILE_MEGABYTES /
            frameSize / (MSEC_TICKS_PER_SEC / MTP_FRAME_SEND_INTERVAL_MS);
    } else {
        return;
    }
    if (mtpSession->dFileSession->isMultiPathMtp && mtpSession->usbType == DFILE_USB3 &&
        mtpSession->dFileSession->speedLimit > DFILE_USB_CONTRONL_RATE_MB) {
        return;
    }

    if (mtpTransferTask->intervalSendCount >= mtpTransferTask->amendSendRate) {
        struct timespec afterSleep;
        ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodEndTime);
        int64_t elapseUs = GetTimeDiffUs(&mtpTransferTask->periodEndTime, &mtpTransferTask->periodStartTime);
        elapseUs += mtpTransferTask->overRun;
        if (elapseUs < MTP_FRAME_SEND_INTERVAL_US) {
            int64_t expectUs = (int64_t)MTP_FRAME_SEND_INTERVAL_US - elapseUs;
            if (usleep((useconds_t)expectUs) != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "usleep(MTP_FRAME_SEND_INTERVAL_US - elapseUs) failed %d", errno);
            }
            ClockGetTime(CLOCK_MONOTONIC, &afterSleep);
            int64_t sleepUs = GetTimeDiffUs(&afterSleep, &mtpTransferTask->periodEndTime);
            mtpTransferTask->overRun = (sleepUs - expectUs);
        } else {
            int64_t delta = (elapseUs - MTP_FRAME_SEND_INTERVAL_US);
            mtpTransferTask->overRun = delta;
        }
        mtpTransferTask->periodRunning = NSTACKX_FALSE;
        mtpTransferTask->intervalSendCount = 0;
    }
}

static void SetMtpTransferDoneStatus(MtpTransferTask *mtpTransferTask, DFileSession *dFileSession)
{
    if (!mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
        mtpTransferTask->isTransferDone = NSTACKX_TRUE;
    }
    // 切换传ack报文状态
    if (dFileSession->isMultiPathMtp && dFileSession->sessionType == DFILE_SESSION_TYPE_SERVER) {
        mtpTransferTask->sendStatus = MTP_EVENT_TRANSMIT_ACK;
    }
    DFILE_LOGI(TAG, "sid %u trasnId %u isTransferDone",
        mtpTransferTask->mtpSession->dFileSession->sessionId, mtpTransferTask->transId);
}

void MtpRefreshBytesTransferredMcast(MtpTransferTask *mtpTransferTask, uint64_t curSendBytes,
    uint64_t curSendBytesMcast, bool canBeIgnore)
{
    if (mtpTransferTask->isTransferDone == NSTACKX_TRUE && canBeIgnore) {
        return;
    }
    
    MtpControlSendSpeed(mtpTransferTask);
    DFileSession *dFileSession = mtpTransferTask->mtpSession->dFileSession;
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;

    if (curSendBytes == mtpTransferTask->totalBytes) {
        SetMtpTransferDoneStatus(mtpTransferTask, dFileSession);
    } else if (GetElapseTime(&mtpTransferTask->lastRecordTime) < NOTIFY_PROGRESS_TIME_MS && canBeIgnore) {
        if (!dFileTrans->isTotalBytesUpdated && mtpTransferTask->postEventCnt == 0) {
            mtpTransferTask->postEventCnt++;
            DFILE_LOGI(TAG, "MtpRefreshBytesTransferred too fast");
        }
        return;
    }

    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    if (mtpTransferTask->postEventCnt >= MTP_PRINTF_SOCKSTAT_PER_CNT) {
        PrintMtpSockStat(mtpTransferTask->mtpSession);
        mtpTransferTask->postEventCnt = 0;
    }
    mtpTransferTask->bytesTransferredLastRecord = curSendBytes;
    mtpTransferTask->bytesTransferredLastRecordMcast = curSendBytesMcast;

    MtpNotifySessionMsgCtx *ctx = (MtpNotifySessionMsgCtx *)calloc(1, sizeof(MtpNotifySessionMsgCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "MCAST failed: ctx calloc failed");
        return;
    }

    ctx->dFileSession = dFileSession;
    mtpTransferTask->dFileTrans->mcastPeriodTime = mtpTransferTask->mcastTime;

    ctx->sessionMsg.transferUpdate.totalBytes = mtpTransferTask->totalBytes;
    ctx->sessionMsg.transferUpdate.bytesTransferred = mtpTransferTask->bytesTransferredLastRecord;
    ctx->sessionMsg.transferUpdate.mcastBytesTransferred = mtpTransferTask->bytesTransferredLastRecordMcast;

    ctx->transMsg.transferUpdate.transId = dFileTrans->transId;
    ctx->transMsg.transferUpdate.totalBytes = mtpTransferTask->totalBytes;
    ctx->transMsg.transferUpdate.bytesTransferred = mtpTransferTask->bytesTransferredLastRecord;
    ctx->transMsg.transferUpdate.mcastBytesTransferred = mtpTransferTask->bytesTransferredLastRecordMcast;

    mtpTransferTask->postEventCnt++;
    if (!dFileTrans->isTotalBytesUpdated) {
        DFILE_LOGI(TAG, "MtpRefreshBytesTransferred start post");
    }
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd, MtpNoticeSessionProgress,
        ctx) != NSTACKX_EOK) {
        DFILE_LOGD(TAG, "post mtp notice session progress event failed");
        free(ctx);
        return;
    }
}

void MtpRefreshBytesTransferred(MtpTransferTask *mtpTransferTask, uint64_t curSendBytes,
    uint64_t curSendByteMp, int16_t sockId)
{
    if (curSendBytes > mtpTransferTask->totalBytes) {
        return;
    }
    if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp &&
        !mtpTransferTask->recBytesTranferred[sockId].inited) {
        mtpTransferTask->recBytesTranferred[sockId].linkType =
            mtpTransferTask->mtpSession->dFileSession->linkType[sockId];
        ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->recBytesTranferred[sockId].startTime);
        mtpTransferTask->recBytesTranferred[sockId].inited = NSTACKX_TRUE;
    }
    MtpControlSendSpeed(mtpTransferTask);
    DFileSession *dFileSession = mtpTransferTask->mtpSession->dFileSession;
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
    mtpTransferTask->recBytesTranferred[sockId].bytesTransferred += curSendByteMp;
    if (curSendBytes == mtpTransferTask->totalBytes) {
        SetMtpTransferDoneStatus(mtpTransferTask, dFileSession);
    } else if (GetElapseTime(&mtpTransferTask->lastRecordTime) < NOTIFY_PROGRESS_TIME_MS) {
        if (!dFileTrans->isTotalBytesUpdated && mtpTransferTask->postEventCnt == 0) {
            mtpTransferTask->postEventCnt++;
            DFILE_LOGI(TAG, "MtpRefreshBytesTransferred too fast");
        }
        return;
    }
    if (dFileSession->sessionType == DFILE_SESSION_TYPE_SERVER && dFileSession->isMultiPathMtp) {
        mtpTransferTask->AckTimeCount++;
        if (mtpTransferTask->AckTimeCount * NOTIFY_PROGRESS_TIME_MS > ACK_TIME_INTERVAL_MS) {
            // 切换传ack报文状态
            mtpTransferTask->sendStatus = MTP_EVENT_TRANSMIT_ACK;
            mtpTransferTask->AckTimeCount = 0;
        }
    }
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->lastRecordTime);
    if (mtpTransferTask->postEventCnt >= MTP_PRINTF_SOCKSTAT_PER_CNT) {
        PrintMtpSockStat(mtpTransferTask->mtpSession);
        mtpTransferTask->postEventCnt = 0;
    }
    mtpTransferTask->bytesTransferredLastRecord = curSendBytes;

    MtpNotifySessionMsgCtx *ctx = (MtpNotifySessionMsgCtx *)calloc(1, sizeof(MtpNotifySessionMsgCtx));
    if (ctx == NULL) {
        DFILE_LOGE(TAG, "ctx calloc failed");
        return;
    }

    ctx->dFileSession = dFileSession;
    ctx->sessionMsg.transferUpdate.totalBytes = mtpTransferTask->totalBytes;
    ctx->sessionMsg.transferUpdate.bytesTransferred = mtpTransferTask->bytesTransferredLastRecord;
    ctx->sessionMsg.transferUpdate.mcastBytesTransferred = mtpTransferTask->bytesTransferredLastRecordMcast;

    ctx->transMsg.transferUpdate.transId = dFileTrans->transId;
    ctx->transMsg.transferUpdate.totalBytes = mtpTransferTask->totalBytes;
    ctx->transMsg.transferUpdate.bytesTransferred = mtpTransferTask->bytesTransferredLastRecord;
    ctx->transMsg.transferUpdate.mcastBytesTransferred = mtpTransferTask->bytesTransferredLastRecordMcast;

    mtpTransferTask->postEventCnt++;
    if (!dFileTrans->isTotalBytesUpdated) {
        DFILE_LOGI(TAG, "MtpRefreshBytesTransferred start post");
    }
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd, MtpNoticeSessionProgress,
        ctx) != NSTACKX_EOK) {
        DFILE_LOGD(TAG, "post mtp notice session progress event failed");
        free(ctx);
        return;
    }
}

int32_t IsFileSizeChange(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx, uint64_t totalSend, bool isOrder)
{
    struct stat statbuf;
    int32_t ret = fstat(mtpFileCtx->fd, &statbuf);
    if (ret == -1) {
        DFILE_LOGE(TAG, "send fd: %d failed, first fstat: %llu, totalSend: %llu, errno: %d",
            mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, (uint64_t)totalSend, GetErrno());
        return NSTACKX_EFAILED;
    }
    if (((uint64_t)statbuf.st_size != mtpFileCtx->fileListEntry.fileSize ||
        (isOrder && (uint64_t)totalSend != mtpFileCtx->fileListEntry.fileSize)) &&
        mtpTransferTask->mtpSession->dFileSession->isMultiPath == NSTACKX_FALSE) {
        DFILE_LOGE(TAG, "send fd: %d failed, first fstat: %llu, second fstat: %llu,totalSend: %llu",
            mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, (uint64_t)statbuf.st_size, (uint64_t)totalSend);
        return NSTACKX_FILE_SIZE_ERROR;
    }
    return NSTACKX_EOK;
}

int32_t MtpSendFileZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx)
{
#ifndef MTP_ZERO_COPY
    return NSTACKX_NOTSUPPORT;
#endif
    int32_t ret = 0;
    off_t totalSend = 0;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    uint64_t fileSendSize = mtpFileCtx->fileListEntry.fileSize;
    uint64_t bytesTransferredBeforeCurrentFile = mtpTransferTask->bytesTransferred;

    bool hasSetProcess = false;
    uint64_t miniFrameSize = 0;
    do {
        if (mtpTransferTask->periodRunning == NSTACKX_FALSE) {
            ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodStartTime);
            mtpTransferTask->periodRunning = NSTACKX_TRUE;
        }
        miniFrameSize = GetMinFrameSize(fileSendSize, mtpSession->maxFrameSize);
        if (((uint64_t)totalSend + miniFrameSize) == mtpFileCtx->fileListEntry.fileSize) {
            ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, ((uint64_t)totalSend + miniFrameSize), true);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
                mtpFileCtx->totalSend = (uint64_t)totalSend;
                return ret;
            }
        }
        ret = sendfile(sockfd, mtpFileCtx->fd, &totalSend, miniFrameSize);
        DFILE_LOGD(TAG, "send fd progress: %d, original size: %llu, totalSend: %llu",
                   mtpFileCtx->fd, mtpFileCtx->fileListEntry.fileSize, (uint64_t)totalSend);
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "send file failed, ret:%d, fd:%d, errno:%d", ret, sockfd, errno);
            return (totalSend == 0) ? NSTACKX_NOTSUPPORT : ret;
        } else if (ret == 0) {
            ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, totalSend, true);
            if (ret != NSTACKX_EOK) {
                DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
                mtpFileCtx->totalSend = (uint64_t)totalSend;
                return ret;
            }
        }
        if (!hasSetProcess && totalSend > 0) {
            FileListSetFileSendProcessing(mtpFileCtx->dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
            hasSetProcess = true;
        }
        fileSendSize -= (uint64_t)ret;
        mtpTransferTask->intervalSendCount++;
        MtpRefreshBytesTransferred(mtpTransferTask,
            bytesTransferredBeforeCurrentFile + (uint64_t)totalSend, (uint64_t)ret, 0);
    } while (!MtpSessionCheckCloseFlag(mtpSession) && (uint64_t)totalSend < mtpFileCtx->fileListEntry.fileSize);

    mtpTransferTask->bytesTransferred = bytesTransferredBeforeCurrentFile + (uint64_t)totalSend;
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG");
        return NSTACKX_EFAILED;
    }
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);
    return NSTACKX_EOK;
}

static int32_t HandleSendError(const MtpSession *mtpSession, SocketDesc sockfd, int offset)
{
    int ret = ErrnoToNstackxErrorCode(errno);
    if (ret == NSTACKX_EAGAIN) {
        if (offset == 0 && mtpSession->dFileSession->isMultiPathMtp) {
            return NSTACKX_EOK;
        }
        return NSTACKX_EAGAIN;
    }
    DFILE_LOGE(TAG, "MCAST failed: sendRet %d, fd:%d, errno %d", ret, sockfd, errno);
    return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
}

int32_t MtpSocketSend(const MtpSession *mtpSession, SocketDesc sockfd,
    const uint8_t *buf, int length, size_t msgSize)
{
    int offset = 0;
    int ret;
    do {
        ret = (int)send(sockfd, buf + offset, GetMinFrameSize((uint64_t)(length - offset), (uint64_t)msgSize), 0);
        if (ret < 0) {
            ret = HandleSendError(mtpSession, sockfd, offset);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            // mpmtp is noblock, use other path to send
            return ret == NSTACKX_EOK ? NSTACKX_EAGAIN : ret;
        }
        offset += ret;
    } while (!MtpSessionCheckCloseFlag(mtpSession) && offset < length);
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "sid %u, mtp socket send faild for session close", mtpSession->dFileSession->sessionId);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t MtpSendFileLargeDataFrameHeader(MtpTransferTask *mtpTransferTask, uint16_t fileId, uint64_t dataLen,
    uint32_t blockIndex)
{
    FileLargeDataFrame fileDataFrame;
    // header.flag header.sessionId will not be used in LargeDataFrameHeader
    fileDataFrame.header.type = NSTACKX_DFILE_FILE_LARGE_DATA_FRAME;
    fileDataFrame.header.transId = htons(mtpTransferTask->dFileTrans->transId);
    fileDataFrame.header.length = htons(sizeof(FileLargeDataFrame) - sizeof(DFileFrameHeader));

    fileDataFrame.fileId = htons(fileId);
    fileDataFrame.blockSequence = htonl(blockIndex);
    fileDataFrame.payloadLen = htobe64(dataLen);
    return MtpSocketSend(mtpTransferTask->mtpSession, mtpTransferTask->mtpSession->mtpSocket[0]->sockfd,
                         (uint8_t *)&fileDataFrame, sizeof(FileLargeDataFrame), sizeof(FileLargeDataFrame));
}

void EncodeFileLargeDataFrame(MtpTransferTask *mtpTransferTask, FileLargeDataFrame *fileLargeDataFrame,
    MtpFileCtx *mtpFileCtx, uint16_t fileId, int readRet)
{
    // header.flag header.sessionId will not be used in LargeDataFrameHeader
    fileLargeDataFrame->header.type = NSTACKX_DFILE_FILE_LARGE_DATA_FRAME;
    fileLargeDataFrame->header.transId = htons(mtpTransferTask->dFileTrans->transId);
    // header.length is not used in NSTACKX_DFILE_FILE_LARGE_DATA_FRAME, which only use payloadLen
    fileLargeDataFrame->header.length = htons(sizeof(FileLargeDataFrame));
    fileLargeDataFrame->fileId = htons(fileId);
    fileLargeDataFrame->blockSequence = htonl(mtpFileCtx->blockIndex);
    fileLargeDataFrame->payloadLen = htobe64(readRet);
}

static bool IsSocketValid(MtpSession *mtpSession, uint16_t workSockId)
{
    return CheckIfMtpSocketValid(mtpSession, workSockId) &&
           mtpSession->socketCanSendData[workSockId] &&
           mtpSession->onlySendInfo[workSockId].canPostData &&
           !mtpSession->needToSwapList[workSockId];
}

void SetEpollOutTimeOut(MtpSession *mtpSession)
{
    if (!IsSocketValid(mtpSession, 0) && !IsSocketValid(mtpSession, 1)) {
        mtpSession->epollTimeOut = -1;
    }
}

int32_t CheckReadValid(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx, int32_t readRet)
{
    int32_t ret = NSTACKX_EOK;
    if (readRet < 0) {
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return ret;
        }
        DFILE_LOGE(TAG, "read failed: ret %d, fd:%d, errno %d", ret, mtpFileCtx->fd, errno);
        return ret;
    }
    if (readRet == 0 || (mtpFileCtx->totalSend + readRet) == mtpFileCtx->fileListEntry.fileSize) {
        ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, (mtpFileCtx->totalSend + readRet), true);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
            return ret;
        }
    }
    return ret;
}

static int32_t GetSendSockId(MtpSession *mtpSession, uint8_t sockId, uint32_t sendStatus)
{
    int32_t returnSockId = 0;
    if (!CheckIfMtpSocketValid(mtpSession, 1)) {
        if (!IsSocketValid(mtpSession, 0)) {
            mtpSession->epollTimeOut = -1;
            return -1;
        }
        return 0;
    }
    uint8_t USBSockId = mtpSession->USBSockId;
    if ((mtpSession->dFileSession->speedLimit <= DFILE_MAX_POSSIBLE_RATE_MB && mtpSession->usbType == DFILE_USB3) ||
        (mtpSession->isDpaEnable && sendStatus != MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE)) {
        if (!IsSocketValid(mtpSession, USBSockId)) {
            mtpSession->epollTimeOut = -1;
            return -1;
        }
        return USBSockId;
    } else if (mtpSession->usbType == DFILE_USB3) {
        if (!IsSocketValid(mtpSession, USBSockId)) {
            returnSockId = (USBSockId + 1) % NSTACKX_MULTI_PATH_NUM;
            if (!IsSocketValid(mtpSession, returnSockId)) {
                SetEpollOutTimeOut(mtpSession);
                return -1;
            }
            return returnSockId;
        }
        return USBSockId;
    } else {
        returnSockId = (sockId + 1) % NSTACKX_MULTI_PATH_NUM;
        if (!IsSocketValid(mtpSession, returnSockId)) {
            returnSockId = sockId;
        }
        if (!IsSocketValid(mtpSession, returnSockId)) {
            SetEpollOutTimeOut(mtpSession);
            return -1;
        }
        return returnSockId;
    }
}

static int32_t CheckHasSendHeaderFrame(MtpTransferTask *mtpTransferTask, int sockId)
{
    DFileTrans *dFileTrans = mtpTransferTask->dFileTrans;
    if (CheckIfMtpSocketValid(mtpTransferTask->mtpSession, sockId) &&
        !(mtpTransferTask->sendHeaderFlags & (1u << sockId)) &&
        !mtpTransferTask->headerConfirm) {
        int32_t result =
            SendMtpFrame(mtpTransferTask, dFileTrans->sendBuffer, dFileTrans->sendBufferLength, false, sockId);
        if (result != NSTACKX_EOK) {
            HandleSocketFailure(mtpTransferTask, mtpTransferTask->mtpSession, sockId);
            DFILE_LOGE(TAG, "SendMtpFrame failed");
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

int32_t IsNeedToCloseSocket(MtpSession *mtpSession, uint8_t sockId)
{
    return mtpSession->needToClearFlags & (1u << sockId);
}

int32_t IsNeedToHandleSockFail(MtpSession *mtpSession, uint8_t sockId)
{
    return mtpSession->handleSockFailFlags & (1u << sockId);
}
int32_t PrepareAndSendData(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx,
    uint16_t workSockId, uint64_t wantRead)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    Buffer *buffer = NULL;
    uint16_t fileId = mtpFileCtx->fileListEntry.fileId;
    LfQueueGetRear(&mtpSession->freeQueueBuffers[workSockId], &buffer);

    if (buffer == NULL) {
        DFILE_LOGD(TAG, "buffer null");
        mtpSession->sendLimit[workSockId]++;
        mtpSession->sendLimitBlock[workSockId] = NSTACKX_TRUE;
        ClockGetTime(CLOCK_MONOTONIC, &mtpSession->lastSendLimitTime[workSockId]);
        mtpSession->onlySendInfo[workSockId].canPostData = NSTACKX_FALSE;
        SetEpollOutTimeOut(mtpSession);
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->sendLimitBlock[workSockId]) {
        mtpSession->sendLimitBlock[workSockId] = NSTACKX_FALSE;
        struct timespec endTs;
        ClockGetTime(CLOCK_MONOTONIC, &endTs);
        uint32_t spendTime = GetTimeDiffMs(&endTs, &mtpSession->lastSendLimitTime[workSockId]);
        mtpSession->sendLimitBlockTime[workSockId] += spendTime;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    int32_t readRet = pread64(mtpFileCtx->fd, fileLargeDataFrame->blockPayload, wantRead, mtpFileCtx->totalSend);
    int32_t ret = CheckReadValid(mtpTransferTask, mtpFileCtx, readRet);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    EncodeFileLargeDataFrame(mtpTransferTask, fileLargeDataFrame, mtpFileCtx,
        fileId, readRet);
    buffer->size = readRet + offsetof(FileLargeDataFrame, blockPayload);
    buffer->isDpaSocketData = false;
    LfQueueUpdateRear(&mtpSession->freeQueueBuffers[workSockId]);
#ifndef ENABLE_IOURING
    if (RecordSendInfo(mtpSession, workSockId, fileId,
        mtpFileCtx->blockIndex, readRet, mtpTransferTask->transId) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
#endif

    ret = MtpMpWriteDataPipe(mtpSession, (uint8_t)workSockId, (uint8_t)buffer->bufferId);
    DFILE_LOGD(TAG, "SEND workSockId: %d, fileid: %u, seq: %u, playloadlen: %llu,"
        "idx: %d, inPipeCnt:%d",
        workSockId, fileId, mtpFileCtx->blockIndex, wantRead,
        buffer->bufferId, NSTACKX_ATOM_FETCH(&mtpSession->dataPipe[workSockId].inPipeCnt));
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t MtpMpSendFileNonZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx, uint16_t sockId)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;

    bool hasSetProcess = false;
    int32_t ret = NSTACKX_EFAILED;
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    SocketDesc sockfd = mtpSession->mtpSocket[0]->sockfd;
    int32_t workSockId = sockId;
    do {
        if (mtpTransferTask->periodRunning == NSTACKX_FALSE) {
            ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->periodStartTime);
            mtpTransferTask->periodRunning = NSTACKX_TRUE;
        }
        uint64_t wantRead = GetMinFrameSize(mtpSession->msgSize - frameOffset, mtpFileCtx->fileSendSize);
        if (wantRead == 0) {
            break;
        }
        workSockId = GetSendSockId(mtpSession, (uint8_t)workSockId, mtpTransferTask->sendStatus);
        if (workSockId == -1) {
            return NSTACKX_EAGAIN;
        }
        mtpTransferTask->mtpMpWorkIndex = (uint8_t)workSockId;
        if (workSockId == 1) {
            ret = CheckHasSendHeaderFrame(mtpTransferTask, workSockId);
            if (ret != NSTACKX_EOK) {
                HandleSocketFailure(mtpTransferTask, mtpSession, workSockId);
                return NSTACKX_EAGAIN;
            }
        }

        sockfd = mtpSession->mtpSocket[workSockId]->sockfd;
#ifdef ENABLE_IOURING
        if (mtpFileCtx->notUseIoUring || mtpSession->dFileSession->notUseIoUring) {
            ret = PrepareAndSendData(mtpTransferTask, mtpFileCtx, workSockId, wantRead);
        } else {
            ret = PrepareAndSendDataByUring(mtpTransferTask, mtpFileCtx, workSockId, wantRead);
        }
#else
        ret = PrepareAndSendData(mtpTransferTask, mtpFileCtx, (uint16_t)workSockId, wantRead);
#endif
        if (ret != NSTACKX_EOK) {
            return ret;
        }
        mtpTransferTask->bytesTransferred += (uint64_t)wantRead;
        mtpFileCtx->totalSend += (uint64_t)wantRead;
        mtpFileCtx->fileSendSize -= (uint64_t)wantRead;
        mtpFileCtx->blockIndex++;
        if (!hasSetProcess && mtpFileCtx->totalSend > 0) {
            FileListSetFileSendProcessing(mtpFileCtx->dFileTrans->fileList, mtpFileCtx->fileListEntry.fileId);
            hasSetProcess = true;
        }
        mtpTransferTask->intervalSendCount++;
        MtpRefreshBytesTransferred(mtpTransferTask, mtpTransferTask->bytesTransferred, (uint64_t)wantRead, workSockId);
    } while (!MtpSessionCheckCloseFlag(mtpSession) &&
        (uint64_t)mtpFileCtx->totalSend < mtpFileCtx->fileListEntry.fileSize);
#ifdef ENABLE_IOURING
    if (mtpFileCtx->fileListEntry.fileId % OPENFD_PRINT_MAX == 0) {
        struct io_uring *ring0 = &mtpSession->libUring[0].ring;
        int32_t cqeCnt0 = (*ring0->cq.ktail - *ring0->cq.khead);
        int32_t sqeCnt0 = (*ring0->sq.ktail - *ring0->sq.khead);
        struct io_uring *ring1 = &mtpSession->libUring[1].ring;
        int32_t cqeCnt1 = (*ring1->cq.ktail - *ring1->cq.khead);
        int32_t sqeCnt1 = (*ring1->sq.ktail - *ring1->sq.khead);
        DFILE_LOGI(TAG, "usbType: %d, fileId: %d senddone, bytesTransferred: %llu, totalBytes: %llu, "
            "sockid 0, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d, "
            "sockid 1, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d",
            mtpSession->usbType, mtpFileCtx->fileListEntry.fileId, mtpTransferTask->bytesTransferred,
            mtpTransferTask->totalBytes, LfQueueGetCnt(&mtpSession->freeQueueBuffers[0]), cqeCnt0, sqeCnt0,
            mtpSession->freeQueueBuffers[0].readyIndex,
            LfQueueGetCnt(&mtpSession->freeQueueBuffers[1]), cqeCnt1, sqeCnt1,
            mtpSession->freeQueueBuffers[1].readyIndex);
        DFILE_LOGI(TAG,
            "sockid 0, CheckIfMtpSocketValid:%d, socketCanSendData:%d, canPostData: %d, needToSwapList: %d, "
            "sockid 1, CheckIfMtpSocketValid:%d, socketCanSendData:%d, canPostData: %d, needToSwapList: %d",
            CheckIfMtpSocketValid(mtpSession, 0), mtpSession->socketCanSendData[0],
            mtpSession->onlySendInfo[0].canPostData,
            mtpSession->needToSwapList[0], CheckIfMtpSocketValid(mtpSession, 1), mtpSession->socketCanSendData[1],
            mtpSession->onlySendInfo[1].canPostData,
            mtpSession->needToSwapList[1]);
    }
#endif
    if (MtpSessionCheckCloseFlag(mtpSession)) {
        DFILE_LOGE(TAG, "MTP_SESSION_CLOSE_FLAG");
        return NSTACKX_EFAILED;
    }
    (void)send(sockfd, NULL, 0, MSG_SENDPAGE_NOPOLICY);
    return NSTACKX_EOK;
}

static int32_t CheckFrameValid(int32_t ret, MtpTransferTask *mtpTransferTask, int sockId, DFileFrameHeader *frameHeader,
    uint16_t payloadLen)
{
    size_t sizeHeader = sizeof(DFileFrameHeader);
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint16_t inTransId = ntohs(frameHeader->transId);
    if (frameHeader->type >= NSTACKX_DFILE_TYPE_MAX || payloadLen > mtpSession->maxFrameSize - sizeHeader) {
        DFILE_LOGW(TAG, "recv length is %d, sockId:%d, headerlen: %u, type %u", ret, sockId, payloadLen,
            frameHeader->type);
        return NSTACKX_EAGAIN;
    }
    if (inTransId != mtpTransferTask->transId) {
        DFILE_LOGW(TAG, "recv length is %d, sockId:%d, headerpayloadlen: %u, type %u, inTransId: %u, nowTransId: %u",
            ret, sockId, payloadLen, frameHeader->type, inTransId, mtpTransferTask->transId);
        return NSTACKX_EAGAIN;
    }
    if (payloadLen + sizeof(DFileFrameHeader) != ret) {
        DFILE_LOGW(TAG, "recv length is %d, sockId:%d, headerpayloadlen: %u, type %u", ret, sockId, payloadLen,
            frameHeader->type);
        return NSTACKX_EAGAIN;
    }
    return NSTACKX_EOK;
}

static void SetClientTransferStatus(int32_t ret, MtpTransferTask *mtpTransferTask, int sockId,
    DFileFrameHeader *frameHeader, uint16_t payloadLen)
{
    mtpTransferTask->recvStatus = MTP_EVENT_DEFAULT;
    if (frameHeader->type == NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME) {
        DFILE_LOGI(TAG, "recv NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME");
        mtpTransferTask->recvStatus = STATE_PROCESSING_FILE_HEADER_CONFIRM;
    } else if (frameHeader->type == NSTACKX_DFILE_ACK_AND_SOCKERR) {
        DFILE_LOGI(TAG, "recv NSTACKX_DFILE_ACK_AND_SOCKERR");
        mtpTransferTask->recvStatus = STATE_PROCESSING_ACK_OR_SOCKERR;
        return;
    } else if (frameHeader->type == NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME) {
        DFILE_LOGI(TAG, "recv NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME");
        MtpSession *mtpSession = mtpTransferTask->mtpSession;
#ifdef ENABLE_IOURING
        FileHostAckFrame hostackframe = {0};
        hostackframe.header.transId = mtpTransferTask->transId;
        hostackframe.ackAndSockerr[0].fileId = mtpSession->SendInfoLastPacket[0].fileId;
        hostackframe.ackAndSockerr[0].blockSequence = mtpSession->SendInfoLastPacket[0].blockSequence;
        hostackframe.ackAndSockerr[1].fileId = mtpSession->SendInfoLastPacket[1].fileId;
        hostackframe.ackAndSockerr[1].blockSequence = mtpSession->SendInfoLastPacket[1].blockSequence;
        PostToClearAckList(mtpTransferTask, &hostackframe, 0, NSTACKX_FALSE);
        PostToClearAckList(mtpTransferTask, &hostackframe, 1, NSTACKX_FALSE);
#endif
        mtpSession->transIdSendDone = mtpTransferTask->transId;
        DFILE_LOGI(TAG, "MTP_EVENT_SET_DONE transId: %u", mtpTransferTask->transId);
        // 收到对端transferdone
        mtpTransferTask->sendStatus = MTP_PEER_RECV_DONE;
    } else {
        mtpTransferTask->recvStatus = MTP_EVENT_DEFAULT;
        DFILE_LOGE(TAG, "recv length is %d, sockId:%d, headerlen: %u, type %u", ret, sockId, payloadLen,
            frameHeader->type);
    }
}

static void SetServerTransferStatus(int32_t ret, MtpTransferTask *mtpTransferTask, int sockId,
    DFileFrameHeader *frameHeader, uint16_t payloadLen)
{
    mtpTransferTask->recvStatus = MTP_EVENT_DEFAULT;
    DFILE_LOGW(TAG, "recv length is %d, sockId:%d, headerlen: %u, type %u", ret, sockId, payloadLen,
        frameHeader->type);
}

static void SetTransferStatus(int32_t ret, MtpTransferTask *mtpTransferTask, int sockId, DFileFrameHeader *frameHeader,
    uint16_t payloadLen)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        SetClientTransferStatus(ret, mtpTransferTask, sockId, frameHeader, payloadLen);
    } else {
        SetServerTransferStatus(ret, mtpTransferTask, sockId, frameHeader, payloadLen);
    }
}

static int32_t RecvStateMachine(MtpTransferTask *mtpTransferTask, int sockId)
{
    int32_t ret;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    MtpSocket *socket = mtpSession->mtpSocket[sockId];
    if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_SERVER) {
        socket = mtpSession->mtpAcceptSocket[sockId];
    }
    ret = (int32_t)recv(socket->sockfd, mtpSession->mtpBuffer, mtpSession->maxFrameSize, 0);
    if (ret < 0) {
        if (errno == EPIPE) {
            return NSTACKX_PEER_CLOSE;
        }
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "mtp recv frame failed ret:%d, fd:%d, errno:%d", ret, socket->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    } else if (ret == 0) {
        DFILE_LOGD(TAG, "mtp recv frame ret = 0, errno:%d, eagain", errno);
        return NSTACKX_EAGAIN;
    }
    if ((uint32_t)ret < sizeof(DFileFrameHeader)) {
        DFILE_LOGE(TAG, "sockid: %d recv invalid size frame %d",
            sockId, ret);
        return NSTACKX_EAGAIN;
    }
    DFileFrameHeader *frameHeader = (DFileFrameHeader *)(mtpSession->mtpBuffer);
    uint16_t payloadLen = ntohs(frameHeader->length);
    if (CheckFrameValid(ret, mtpTransferTask, sockId, frameHeader, payloadLen) != NSTACKX_EOK) {
        return NSTACKX_EAGAIN;
    }
    SetTransferStatus(ret, mtpTransferTask, sockId, frameHeader, payloadLen);
    return NSTACKX_EOK;
}

static int32_t MtpDecodeSenderFileAckFrame(MtpTransferTask *mtpTransferTask, const uint8_t *buf,
    FileHostAckFrame *hostackframe, MtpFileCtx *mtpFileCtxArray)
{
    FileAckFrame *netackframe = (FileAckFrame *)buf;
    hostackframe->ackNumber = ntohs(netackframe->ackNumber);
    hostackframe->header.transId = ntohs(netackframe->header.transId);
    if (hostackframe->ackNumber > NSTACKX_MULTI_PATH_NUM) {
        DFILE_LOGE(TAG, "ackNumber is illegal, ackNumber:%d", hostackframe->ackNumber);
        return NSTACKX_EFAILED;
    }

    for (uint16_t i = 0; i < hostackframe->ackNumber; i++) {
        AckAndSockerr *ack = &netackframe->ackAndSockerr[i];
        hostackframe->ackAndSockerr[i].sockId = ntohs(ack->sockId);
        hostackframe->ackAndSockerr[i].fileId = ntohs(ack->fileId);
        hostackframe->ackAndSockerr[i].blockSequence = ntohl(ack->blockSequence);
        hostackframe->ackAndSockerr[i].datalen = ntohl(ack->datalen);
        hostackframe->ackAndSockerr[i].isError = ack->isError;
        DFILE_LOGI(TAG, "sockid:%u, fileId:%u, blockSequence: %u, iserror: %u",
            hostackframe->ackAndSockerr[i].sockId, hostackframe->ackAndSockerr[i].fileId,
            hostackframe->ackAndSockerr[i].blockSequence, hostackframe->ackAndSockerr[i].isError);
        if (hostackframe->ackAndSockerr[i].sockId >= NSTACKX_MULTI_PATH_NUM) {
            DFILE_LOGE(TAG, "sockId is illegal, sockId:%d", hostackframe->ackAndSockerr[i].sockId);
            goto FAIL;
        }
        if (hostackframe->ackAndSockerr[i].fileId > mtpTransferTask->maxSendFileid ||
            hostackframe->ackAndSockerr[i].fileId == 0) {
            DFILE_LOGE(TAG, "fileId is illegal, sockId:%d, fileId:%d", hostackframe->ackAndSockerr[i].sockId,
                hostackframe->ackAndSockerr[i].fileId);
            goto FAIL;
        }
        if (hostackframe->ackAndSockerr[i].blockSequence >
            mtpFileCtxArray[hostackframe->ackAndSockerr[i].fileId - 1].totalBlock - 1) {
            DFILE_LOGE(TAG, "blockIndex is too large, sockId:%d, fileId:%d, blockIndex:%u",
                hostackframe->ackAndSockerr[i].sockId, hostackframe->ackAndSockerr[i].fileId,
                hostackframe->ackAndSockerr[i].blockSequence);
            goto FAIL;
        }
            // 刷新链表
#ifndef ENABLE_IOURING
        ClearMtpMpAckList(mtpTransferTask->mtpSession, hostackframe->ackAndSockerr[i].sockId,
            hostackframe->ackAndSockerr[i].fileId, hostackframe->ackAndSockerr[i].blockSequence,
            ack->isError, mtpTransferTask->transId);
#endif
    }
    return NSTACKX_EOK;
FAIL:
    return NSTACKX_EFAILED;
}

static int32_t ProcessSenderAckFrame(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray)
{
    FileHostAckFrame hostackframe;
    (void)memset_s(&hostackframe, sizeof(hostackframe), 0, sizeof(hostackframe));
    uint8_t *buf = mtpTransferTask->mtpSession->mtpBuffer;
    int32_t ret = MtpDecodeSenderFileAckFrame(mtpTransferTask, buf, &hostackframe, mtpFileCtxArray);
    if (ret != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Decode AckAndSockerrFrame failed, error: %d", ret);
        return ret;
    }
#ifdef ENABLE_IOURING
    SetStatusByAckFrameByUring(mtpTransferTask, &hostackframe);
#else
    SetStatusByAckFrame(mtpTransferTask, &hostackframe);
#endif
    return NSTACKX_EOK;
}

void ClearHeaderList(List *headerList)
{
    if (headerList == NULL) {
        return;
    }
    List *pos = NULL;
    List *tmp = NULL;
    LIST_FOR_EACH_SAFE(pos, tmp, headerList)
    {
        FileHeaderList *fileHeader = (FileHeaderList *)pos;
        ListRemoveNode(&fileHeader->list);
        free(fileHeader->ptr);
        free(pos);
    }
}

static int32_t ProcessByStatus(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray)
{
    uint32_t status = mtpTransferTask->recvStatus;
    int32_t result;

    switch (status) {
        case STATE_PROCESSING_FILE_HEADER_CONFIRM:
            mtpTransferTask->headerConfirm = NSTACKX_TRUE;
            if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
                ClearHeaderList(&mtpTransferTask->headerList);
            }
            break;
        case STATE_PROCESSING_ACK_OR_SOCKERR:
            result = ProcessSenderAckFrame(mtpTransferTask, mtpFileCtxArray);
            if (result == NSTACKX_ENOMEM) {
                return NSTACKX_ENOMEM;
            }
            break;
        default:
            break;
    }
    return NSTACKX_EOK;
}

static int32_t ProcessSendReadable(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray)
{
    int32_t ret;
    bool recvHeader = false;

    while (!recvHeader) {
        ret = RecvStateMachine(mtpTransferTask, sockId);
        if (ret == NSTACKX_EAGAIN) {
            break;
        }
        if (ret != NSTACKX_EOK) {
            HandleSocketFailure(mtpTransferTask, mtpTransferTask->mtpSession, sockId);
            return sockId == 1 ? NSTACKX_EAGAIN : NSTACKX_EFAILED;
        }
        ret = ProcessByStatus(mtpTransferTask, mtpFileCtxArray);
        if (ret == NSTACKX_ENOMEM) {
            return ret;
        }

        return NSTACKX_EOK;
    }
    return NSTACKX_EOK;
}

static int32_t MtpReadFile(uint8_t *buf, int32_t fileFd, uint64_t fileOffset, uint32_t targetLen)
{
    uint32_t alreadyRead = 0;
    while (alreadyRead < targetLen) {
        int readRet = pread64(fileFd, buf + alreadyRead,
            targetLen - alreadyRead, (uint64_t)(fileOffset + alreadyRead));
        if (readRet <= 0) {
            int32_t ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "read failed: ret %d, fd:%d, fileOffset: %llu, targetLen: %u, errno %d", ret,
                fileFd, fileOffset, targetLen, errno);
            return readRet == 0 ? readRet : ret;
        }
        alreadyRead += readRet;
    }
    return alreadyRead;
}

static int32_t ReadAndSendPacket(MtpTransferTask *mtpTransferTask, int sockId, FileDataPacket *packet)
{
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint64_t fileOffset = packet->blockSequence * (mtpSession->msgSize - frameOffset);
    Buffer *buffer = NULL;
    bool isWireless = mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRELESS;
    if (mtpSession->isDpaEnable && isWireless) {
        PthreadMutexLock(&mtpSession->dpaCtx->bufferQueueLock);
    }
    LfQueueGetRear(&mtpSession->freeQueueBuffers[sockId], &buffer);
    if (buffer == NULL) {
        mtpSession->sendLimit[sockId]++;
        mtpSession->sendLimitBlock[sockId] = NSTACKX_TRUE;
        ClockGetTime(CLOCK_MONOTONIC, &mtpSession->lastSendLimitTime[sockId]);
        mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
        SetEpollOutTimeOut(mtpSession);
        if (mtpSession->isDpaEnable && isWireless) {
            PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        }
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->sendLimitBlock[sockId]) {
        mtpSession->sendLimitBlock[sockId] = NSTACKX_FALSE;
        struct timespec endTs;
        ClockGetTime(CLOCK_MONOTONIC, &endTs);
        uint32_t spendTime = GetTimeDiffMs(&endTs, &mtpSession->lastSendLimitTime[sockId]);
        mtpSession->sendLimitBlockTime[sockId] += spendTime;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    uint32_t alreadyRead = MtpReadFile(fileLargeDataFrame->blockPayload,
        mtpTransferTask->fdList[packet->fileId - 1], fileOffset, packet->dataLen);
    if (alreadyRead != packet->dataLen) {
        if (mtpTransferTask->dFileTrans->transId ==
            NSTACKX_ATOM_FETCH(&mtpTransferTask->dFileTrans->session->transIdSendDone)) {
            if (mtpSession->isDpaEnable && isWireless) {
                PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
            }
            return NSTACKX_EOK;
        }
        goto ERROR;
    }
    fileLargeDataFrame->header.type = NSTACKX_DFILE_FILE_LARGE_DATA_FRAME;
    fileLargeDataFrame->header.transId = htons(mtpTransferTask->dFileTrans->transId);
    fileLargeDataFrame->header.length = htons(sizeof(FileLargeDataFrame));
    fileLargeDataFrame->fileId = htons(packet->fileId);
    fileLargeDataFrame->blockSequence = htonl(packet->blockSequence);
    fileLargeDataFrame->payloadLen = htobe64(alreadyRead);
    buffer->size = alreadyRead + frameOffset;
    buffer->isDpaSocketData = false;
    LfQueueUpdateRear(&mtpSession->freeQueueBuffers[sockId]);
    DFILE_LOGD(TAG, "sockId: %u, errSockId %u, fileId: %u, Seq: %u, datalen: %d, offset: %llu",
        sockId, mtpTransferTask->errSockId, packet->fileId, packet->blockSequence, packet->dataLen, fileOffset);
    int32_t ret = MtpMpWriteDataPipe(mtpSession, (uint8_t)sockId, (uint8_t)buffer->bufferId);
    if (ret != NSTACKX_EOK) {
        goto ERROR;
    }
    if (mtpSession->isDpaEnable && isWireless) {
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
    }
    return NSTACKX_EOK;
ERROR:
    if (mtpSession->isDpaEnable && isWireless) {
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
    }
    return NSTACKX_EFAILED;
}

static int32_t MtpRetrySend(MtpTransferTask *mtpTransferTask, int sockId)
{
    uint8_t errSockId = mtpTransferTask->errSockId;
    if (errSockId == sockId) {
        return NSTACKX_EAGAIN;
    }
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    DFILE_LOGI(TAG, "MtpRetrySend in");
    int32_t ret;
    while (!ListIsEmpty(&mtpSession->mtpSendInfoList[errSockId]) &&
        mtpTransferTask->dFileTrans->transId !=
            NSTACKX_ATOM_FETCH(&mtpTransferTask->dFileTrans->session->transIdSendDone)) {
        FileDataPacket *packet = (FileDataPacket *)ListPopTail(&mtpSession->mtpSendInfoList[errSockId]);
        if (packet == NULL) {
            DFILE_LOGD(TAG, "packet is buffer");
            continue;
        }
        ret = ReadAndSendPacket(mtpTransferTask, sockId, packet);
        if (ret != NSTACKX_EOK) {
            ListInsertTail(&mtpSession->mtpSendInfoList[errSockId], (List *)packet);
            return ret;
        }
        free(packet);
    }
    mtpTransferTask->sendStatus = STATE_SENDING_EVENT_DATA;
    mtpTransferTask->mtpSession->socketCanSendData[errSockId] = NSTACKX_TRUE;
    mtpTransferTask->errSockId = -1;
    DFILE_LOGI(TAG, "MtpRetrySend done");

    return NSTACKX_EOK;
}

#define MTP_TRANSFER_TIME_OUT 200
int32_t ProssSendData(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray)
{
    uint32_t status = mtpTransferTask->sendStatus;
    int32_t result = NSTACKX_EOK;
    MtpFileCtx *curMtpFileCtx = NULL;
    switch (status) {
        case MTP_EVENT_RETRANSMIT_FILE:
#ifndef ENABLE_IOURING
            result = MtpRetrySend(mtpTransferTask,
                (mtpTransferTask->errSockId + 1) % NSTACKX_MULTI_PATH_NUM);
            return result;
#else
            result = MtpRetrySendByUring(mtpTransferTask,
                (mtpTransferTask->errSockId + 1) % NSTACKX_MULTI_PATH_NUM, mtpFileCtxArray);
            return result;
        case MTP_EVENT_FAST_RETRY_FILE:
            result = MtpFastRetrySend(mtpTransferTask, mtpTransferTask->fastRetrySockId, mtpFileCtxArray);
            return result;
#endif
        case STATE_SENDING_EVENT_DATA:
        default:
            if ((mtpTransferTask->mtpSession->isDpaEnable &&
                mtpTransferTask->sendStatus == MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE) ||
                mtpTransferTask->sendStatus == MTP_EVENT_DFILE_SEND_DONE) {
                return NSTACKX_EOK;
            }
            if (mtpTransferTask->isTransferDone == NSTACKX_TRUE) {
                mtpTransferTask->mtpSession->epollTimeOut = -1;
                return NSTACKX_EOK;
            }
            if (mtpTransferTask->isFileCtxRetry) {
                curMtpFileCtx = mtpTransferTask->lastFileCtx;
                mtpTransferTask->isFileCtxRetry = false;
                goto RETRY_SEND;
            }
            MtpFileCtx tmpFileCtx;
            (void)memset_s(&tmpFileCtx, sizeof(MtpFileCtx), 0, sizeof(MtpFileCtx));
            if (mtpTransferTask->mtpSession->isDpaEnable) {
                PthreadMutexLock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                if (mtpTransferTask->hasSentFileNum == mtpTransferTask->fileNum) {
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                    mtpTransferTask->isTransferDone = NSTACKX_TRUE;
                    return NSTACKX_EOK;
                }
                // only wifi conn, all files send by dpa
                if (!IsMultipathRunning(mtpTransferTask->mtpSession) &&
                    mtpTransferTask->sendStatus != MTP_EVENT_DPA_ERROR) {
                    // 当前是单径，如果后面加usb，transfer无法感知，所以200ms判断一次
                    mtpTransferTask->mtpSession->epollTimeOut = MTP_TRANSFER_TIME_OUT;
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                    return NSTACKX_EOK;
                }
                if (IsMultipathRunning(mtpTransferTask->mtpSession)) {
                    mtpTransferTask->mtpSession->epollTimeOut = 0;
                }
            } else {
                if (mtpTransferTask->hasSentFileNum == mtpTransferTask->fileNum) {
                    DFILE_LOGI(TAG, "hasSentFileNum: %d, fileNum: %d",
                        mtpTransferTask->hasSentFileNum, mtpTransferTask->fileNum);
                    mtpTransferTask->isTransferDone = NSTACKX_TRUE;
                    return NSTACKX_EOK;
                }
            }

            if (ReadMtpFileCtxFromPipe(mtpTransferTask->mtpSession, &tmpFileCtx) != NSTACKX_EOK) {
                if (mtpTransferTask->mtpSession->isDpaEnable) {
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                }
                DFILE_LOGE(TAG, "client read mintp file ctx failed!");
                return NSTACKX_EFAILED;
            }
            if (tmpFileCtx.transId != mtpTransferTask->transId) {
                DFILE_LOGE(TAG, "invalid transId %u, now transId is %u",
                    tmpFileCtx.transId, mtpTransferTask->transId);
                if (mtpTransferTask->mtpSession->isDpaEnable) {
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                }
                return NSTACKX_EOK;
            }
            if (CheckInvalidFd(mtpTransferTask->mtpSession, &tmpFileCtx)) {
                DFILE_LOGE(TAG, "client pipe get file fd is wrong");
                if (mtpTransferTask->mtpSession->isDpaEnable) {
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                }
                return NSTACKX_EFAILED;
            }
            uint32_t fileId = tmpFileCtx.fileListEntry.fileId;
            if (fileId < 1 || fileId > mtpTransferTask->fileNum) {
                DFILE_LOGE(TAG, "invalid fileId %u, filenum is %u", fileId, mtpTransferTask->fileNum);
                if (mtpTransferTask->mtpSession->isDpaEnable) {
                    PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
                }
                return NSTACKX_EFAILED;
            }
            curMtpFileCtx = &mtpFileCtxArray[fileId - 1];
            (void)memcpy_s(curMtpFileCtx, sizeof(MtpFileCtx), &tmpFileCtx, sizeof(MtpFileCtx));
            mtpTransferTask->fdList[fileId - 1] = curMtpFileCtx->fd;
            mtpTransferTask->mtpFileIdList[fileId - 1] = curMtpFileCtx->mtpFileId;
            InitMtpMpSendFileCtx(curMtpFileCtx, mtpTransferTask);
            mtpTransferTask->hasSentFileNum++;
            if (!mtpTransferTask->hasFileSendByMtp) {
                mtpTransferTask->hasFileSendByMtp = true;
            }
            if (mtpTransferTask->mtpSession->isDpaEnable) {
                PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
            }
            if (curMtpFileCtx->fileListEntry.fileSize == 0) {
                return NSTACKX_EOK;
            }
RETRY_SEND:
            // use sockid = 1 init, can send first data block by 0 sockid by GetSendSockId
            result = MtpMpSendFileNonZeroCopy(mtpTransferTask, curMtpFileCtx, mtpTransferTask->mtpMpWorkIndex);
            if (result == NSTACKX_EAGAIN) {
                mtpTransferTask->isFileCtxRetry = true;
                mtpTransferTask->lastFileCtx = curMtpFileCtx;
            }
            break;
    }

    return result;
}

int32_t HandleSendEpollEvent(MtpTransferTask *mtpTransferTask, int sockId,
    uint32_t eventFlags, MtpFileCtx *mtpFileCtxArray)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;

    if (eventFlags & (EPOLLHUP | EPOLLERR)) {
        DFILE_LOGE(TAG, "Socket error detected on path %d, eventFlags: %u, error: %d", sockId, eventFlags, errno);
        if (sockId == 0) {
            return NSTACKX_EFAILED;
        } else {
            HandleSocketFailure(mtpTransferTask, mtpSession, sockId);
            return NSTACKX_EAGAIN;
        }
    }

    if (eventFlags & EPOLLIN) {
        int ret = ProcessSendReadable(mtpTransferTask, sockId, mtpFileCtxArray);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "ProcessSendReadable fail");
            return NSTACKX_EFAILED;
        }
    }

    return NSTACKX_EAGAIN;
}

int32_t MtpSpliceFromSocket(MtpRecvFileCtx *ctx, uint64_t length)
{
    int32_t ret = splice(ctx->sockfd, NULL, ctx->pipeIn, NULL, length, SPLICE_F_MORE | SPLICE_F_MOVE);
    if (ret == -1) {
        ret = ErrnoToNstackxErrorCode(errno);
        if (ret == NSTACKX_EAGAIN) {
            return NSTACKX_EAGAIN;
        }
        DFILE_LOGE(TAG, "splice socket failed, ret:%d, fd:%d, errno:%d", ret, ctx->sockfd, errno);
        return (ret == NSTACKX_EFAILED) ? NSTACKX_ENETDOWN : ret;
    }
    return ret;
}

int32_t MtpSpliceToFile(MtpRecvFileCtx *ctx, uint64_t length)
{
    int32_t ret;
    uint32_t retryTimes = 0;
    do {
        if (MtpSessionCheckCloseFlag(ctx->mtpSession)) {
            return NSTACKX_EFAILED;
        }
        ret = splice(ctx->pipeOut, NULL, ctx->fileFd, (loff_t *)&ctx->totalWrite,
            length, SPLICE_F_MORE | SPLICE_F_MOVE);
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "splice file failed, ret:%d, fd:%d, errno:%d", ret, ctx->fileFd, errno);
            return ret;
        } else if (ret == 0) {
            DFILE_LOGI(TAG, "splice file warning, ret:%d, fd:%d, errno:%d", ret, ctx->fileFd, errno);
            usleep(MTP_WAIT_FILE_CAN_WRITE_US);
            retryTimes++;
            continue;
        }
    } while (ret <= 0 && retryTimes < MTP_SPLICE_RETRY_MAX_TIMES);
    if (ret <= 0) {
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t MtpWriteFile(MtpRecvFileCtx *ctx, const uint8_t *buf, int length)
{
    int offset = 0;
    int ret;
    do {
        ret = pwrite64(ctx->fileFd, buf + offset, length - offset, ctx->totalWrite + (uint64_t)offset);
        if (ret < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "mtp write failed: ret %d, fd:%d, errno %d", ret, ctx->fileFd, errno);
            return ret;
        }
        offset += ret;
    } while (!MtpSessionCheckCloseFlag(ctx->mtpSession) && offset < length);
    return NSTACKX_EOK;
}

int32_t MtpWriteFileFromPipe(MtpRecvFileCtx *ctx)
{
    uint8_t *buf = ctx->mtpSession->mtpBuffer;
    int needReadLen = ctx->totalRecv;
    int32_t ret = NSTACKX_EFAILED;
    do {
        int readRet = read(ctx->pipeOut, buf, needReadLen);
        if (readRet < 0) {
            ret = ErrnoToNstackxErrorCode(errno);
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "read file ctx failed, ret:%d errno:%d", ret, errno);
            return ret;
        }
        needReadLen -= readRet;

        ret = MtpWriteFile(ctx, buf, readRet);
        if (ret != NSTACKX_EOK) {
            return ret;
        }

        ctx->totalWrite += readRet;
        MtpRefreshBytesTransferred(ctx->mtpTransferTask,
            ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv, (uint64_t)readRet, 0);
    } while (!MtpSessionCheckCloseFlag(ctx->mtpSession) && ctx->totalWrite < ctx->totalRecv);

    if (ctx->totalWrite != ctx->totalRecv) {
        DFILE_LOGE(TAG, "recv file failed, recv data:%lu, write data:%lu", ctx->totalRecv, ctx->totalWrite);
        return NSTACKX_EFAILED;
    }
    if (ctx->totalWrite == ctx->fileRecvSize) {
        ctx->mtpTransferTask->bytesTransferred = ctx->bytesTransferredBeforeCurrentFile + ctx->totalRecv;
        return NSTACKX_EOK;
    }
    return NSTACKX_NOTSUPPORT;
}

static int32_t ProcessRecvQueueInRecvHeader(MtpSession *mtpSession, int sockId)
{
    int32_t ret;
    while (!MtpSessionCheckCloseFlag(mtpSession)) {
        if (!(mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER ||
                mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER_NEXT)) {
            return NSTACKX_EAGAIN;
        }
        Buffer *buffer = &mtpSession->onlyRecvInfo[sockId].buffer;
        ret = MtpMpReadDataPipe(mtpSession, (uint8_t)sockId, &buffer);
        if (ret != NSTACKX_EOK) {
            return NSTACKX_EAGAIN;
        }

        if (!NSTACKX_ATOM_FETCH(&mtpSession->onlyRecvInfo[sockId].canRecvData)
            && HasEnoughBufferToRecv(mtpSession, sockId)) {
            NSTACKX_ATOM_SET(&mtpSession->onlyRecvInfo[sockId].canRecvData, 1);
            ModEpollEvents(mtpSession->onlyRecvInfo[sockId].epollFd, mtpSession, EPOLLIN, sockId);
        }
        if (CheckHeaderFrameVaild(mtpSession, sockId, buffer->data, buffer->size) != NSTACKX_EOK) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], (uint8_t)buffer->bufferId);
            DFILE_LOGD(TAG, "sock: %d, header frame no valid", sockId);
            continue;
        }
        if (memcpy_s(mtpSession->mtpBuffer, mtpSession->maxFrameSize, buffer->data, buffer->size) != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "sock: %d, memcpy_s failed", sockId);
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], (uint8_t)buffer->bufferId);
            return NSTACKX_EFAILED;
        }
        ret = ProcessReceivedFrame(mtpSession);
        if (ret != NSTACKX_EOK) {
            LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], (uint8_t)buffer->bufferId);
            return ret;
        }
        LfQueueUpdateFront(&mtpSession->freeQueueBuffers[sockId], (uint8_t)buffer->bufferId);
    }
    return NSTACKX_EAGAIN;
}

static int32_t HandleHeaderEpollEvent(MtpSession *mtpSession, int sockId, uint32_t eventFlags)
{
    if (eventFlags & (EPOLLHUP | EPOLLERR)) {
        DFILE_LOGE(TAG, "Socket error detected on path %d, eventFlags: %u, error: %d", sockId, eventFlags, errno);
        if (sockId == 0) {
            return GetRetInSocketError(eventFlags, sockId, mtpSession);
        } else {
            HandleSocketFailure(NULL, mtpSession, sockId);
            return NSTACKX_EOK;
        }
    }

    if (mtpSession->acceptFlag[sockId] == NSTACKX_FALSE) {
        mtpSession->acceptFlag[sockId] = DFileMtpAcceptSocket(mtpSession, sockId);
        return NSTACKX_EOK;
    }

    return NSTACKX_EOK;
}

static int32_t DFileMtpReceiverHeaderLoopEpollEvents(MtpSession *mtpSession, struct epoll_event *events)
{
    int32_t i = 0;
    List *pos = NULL;
    mtpTaskList *node = NULL;
    mtpEpollTask *task = NULL;
    List *taskList = MtpGetEpollTaskList();
    int ret;
    LIST_FOR_EACH(pos, taskList) {
        node = (mtpTaskList *)pos;
        if (node->task == NULL) {
            LOGI(TAG, "node->task is NULL");
            i++;
            continue;
        }
        task = node->task;
        if (task->type == TASK_TYPE_EVENT) {
            HandleMtpEvent(events[i], task);
            if (IsNeedToCloseSocket(mtpSession, 1)) {
                ClearTransferTaskMpStatus(NULL, mtpSession, 1);
            }
            // in recv header status, recv thread not work, so no need to check IsNeedToHandleSockFail
            if (IsNeedToHandleSockFail(mtpSession, 0)) {
                return GetRetBySocketError(0, mtpSession);
            }
            if (IsNeedToHandleSockFail(mtpSession, 1)) {
                HandleSocketFailure(NULL, mtpSession, 1);
            }
        } else if (task->type == TASK_TYPE_SOCKET) {
            int sockId = (int)task->sockId;
            uint32_t eventFlags = events[i].events;
            ret = HandleHeaderEpollEvent(mtpSession, sockId, eventFlags);
            if (ret != NSTACKX_EOK && ret != NSTACKX_EAGAIN) {
                return ret;
            }
        } else if (task->type == TASK_TYPE_DATA_PIPE) {
            int sockId = (int)task->sockId;
            ret = ProcessRecvQueueInRecvHeader(mtpSession, sockId);
            if (ret != NSTACKX_EAGAIN) {
                return ret;
            }
        }
#ifdef ENABLE_IOURING
        else if (task->type == TASK_TYPE_URING) {
            int sockId = (int)task->sockId;
            ret = MtpMpConsumeAllCQE(mtpSession, sockId);
            if (ret != NSTACKX_EOK) {
                return ret;
            }
        }
#endif
        i++;
    }
    return NSTACKX_EAGAIN;
}

static int32_t HandleHeaderSocketRecv(MtpSession *mtpSession)
{
    int ret;
    size_t recvFrameLen = 0;
    ret = RecvMtpFrame(mtpSession, mtpSession->mtpBuffer, &recvFrameLen, 0);
    if (ret == NSTACKX_EAGAIN) {
        return NSTACKX_EAGAIN;
    }
    if (ret < 0) {
        if (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER_NEXT) {
            DFILE_LOGD(TAG, "recv header frame warning");
            return NSTACKX_EAGAIN;
        }
        return ret;
    }
    DFileSession *dFileSession = mtpSession->dFileSession;
    if (PostEvent(&dFileSession->eventNodeChain, dFileSession->epollfd,
        MtpProcessDFileFrameHandle, mtpSession) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "post mtp process dfile frame handle failed");
        return NSTACKX_EFAILED;
    }
    struct timespec expire;
    expire.tv_sec = MTP_RECV_SEMWAIT_TIMEOUT_SEC;
    expire.tv_nsec = 0;
    ret = SemTimedWait(&mtpSession->mtpReceiverWait, expire);
    return ret;
}

static int32_t DFileMtpReceiverHeaderLoopNotMP(MtpSession *mtpSession)
{
    (void)memset_s(mtpSession->mtpBuffer, mtpSession->maxFrameSize, 0, mtpSession->maxFrameSize);
    struct epoll_event events[MAX_EPOLL_SIZE];
    if (mtpSession->acceptFlag[0] == NSTACKX_FALSE) {
        mtpSession->acceptFlag[0] = DFileMtpAcceptSocket(mtpSession, 0);
    }
   while (!MtpSessionCheckCloseFlag(mtpSession) &&
           (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER ||
            mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER_NEXT)) {
        int32_t nfds = epoll_wait(mtpSession->epollFd, events, MAX_EPOLL_SIZE, -1);
        if (nfds < 0) {
            if (errno == EINTR) {
                continue;
            }
            return NSTACKX_EFAILED;
        }
        for (int32_t i = 0; i < nfds; i++) {
            uint32_t eventFlags = events[i].events;
            if (eventFlags & EPOLLHUP) {
                DFILE_LOGE(TAG, "Peer close detected, eventFlags: %u, error: %d", eventFlags, errno);
                return NSTACKX_PEER_CLOSE;
            }
            if (eventFlags & EPOLLERR) {
                DFILE_LOGE(TAG, "Socket error detected, eventFlags: %u, error: %d", eventFlags, errno);
                return NSTACKX_ENETDOWN;
            }
            if (eventFlags & EPOLLIN) {
                int ret = HandleHeaderSocketRecv(mtpSession);
                if (ret == NSTACKX_EAGAIN) {
                    continue;
                }
                if (ret != NSTACKX_EOK) {
                    return ret;
                }
            }
        }
    }
    return NSTACKX_EOK;
}

static int32_t DFileMtpReceiverHeaderLoopMP(MtpSession *mtpSession)
{
    int32_t ret = NSTACKX_EOK;
    (void)memset_s(mtpSession->mtpBuffer, mtpSession->maxFrameSize, 0, mtpSession->maxFrameSize);
    struct epoll_event events[MAX_EPOLL_SIZE];

    while (!MtpSessionCheckCloseFlag(mtpSession) && (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER ||
                mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER_NEXT)) {
        int32_t nfds = epoll_wait(mtpSession->epollFd, events, MAX_EPOLL_SIZE, -1);
        if (nfds < 0) {
            if (errno == EINTR) {
                DFILE_LOGE(TAG, "epoll_wait EINTR");
                continue;
            }
            DFILE_LOGE(TAG, "epoll_wait returned n=%d, error: %d", nfds, errno);
            return NSTACKX_EFAILED;
        }
        if (MtpAddALLTaskToList(events, nfds) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        ret = DFileMtpReceiverHeaderLoopEpollEvents(mtpSession, events);
        MtpCleanTaskList();
        if (ret != NSTACKX_EAGAIN) {
            return ret;
        }
    }
    mtpSession->dFileSession->wantTransId++;
    if (mtpSession->dFileSession->wantTransId == 0) {
        mtpSession->dFileSession->wantTransId = 1;
    }

    return NSTACKX_EOK;
}

static int32_t DFileMtpReceiverHeaderLoop(MtpSession *mtpSession)
{
    if (mtpSession->dFileSession->isMultiPathMtp) {
        return DFileMtpReceiverHeaderLoopMP(mtpSession);
    }
    return DFileMtpReceiverHeaderLoopNotMP(mtpSession);
}

static void ModDpaDataSocketEpollEvt(MtpSession *mtpSession, __poll_t events)
{
    if (mtpSession->isDpaEnable && mtpSession->dpaCtx->dpaAcceptFlag) {
        int sockId = mtpSession->dpaCtx->dpaAcceptSock.sockId;
        struct epoll_event ev;
        ev.data.ptr = mtpSession->dpaCtx->dpaAcceptSock.sockTask;
        ev.events = events;
        if (epoll_ctl(mtpSession->onlyRecvInfo[sockId].epollFd,
            EPOLL_CTL_MOD, mtpSession->dpaCtx->dpaAcceptSock.socket->sockfd, &ev) != 0) {
            DFILE_LOGE(TAG, "epoll_ctl failed: fd %d, errno %d",
                mtpSession->dpaCtx->dpaAcceptSock.socket->sockfd, errno);
        }
    }
}

static int32_t DFileMtpReceiverFileLoop(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "DFileMtpReceiverFileLoop");
    MtpTransferTask *mtpTransferTask = NULL;
    WaitMtpTransferTask(mtpTransferTask, mtpSession);
    if (mtpSession->closeFlag) {
        return NSTACKX_EFAILED;
    }
    if (mtpTransferTask == NULL) {
        if (PopFrontMtpTransferTaskQueue(mtpSession, &mtpTransferTask) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    if (mtpTransferTask == NULL) {
        return NSTACKX_EOK;
    }
    ClockGetTime(CLOCK_MONOTONIC, &mtpTransferTask->dFileTrans->transStartTs);
    mtpTransferTask->dFileTrans->startCpu = GetCpuCount();
    ModDpaDataSocketEpollEvt(mtpSession, EPOLLIN);
    int32_t ret = NSTACKX_EFAILED;
    if (mtpSession->unorderTransSupport || (mtpSession->dFileSession->toUseMcast && !mtpTransferTask->mcastFirstBatchSent)) {
        mtpTransferTask->mcastFirstBatchSent = 1;
        ret = ProcessMtpUnorderRecvTask(mtpTransferTask);
    } else if (mtpSession->dFileSession->isMultiPathMtp) {
        ret = ProcessMtpMpRecvTask(mtpTransferTask);
    } else {
        ret = ProcessMtpRecvTask(mtpTransferTask);
    }

    if (ret != NSTACKX_EOK) {
        MtpPeerShuttedEvent();
        goto L_ERR_MTP_RECV_LOOP;
    }
    ModDpaDataSocketEpollEvt(mtpSession, 0);
    MtpFileTask *mtpFileTask = CreateMtpFileCloseTask(mtpSession, mtpTransferTask->fdList,
        mtpTransferTask->mtpFileIdList, mtpTransferTask->fileNum);
    if (mtpFileTask == NULL) {
        ret = NSTACKX_ENOMEM;
        goto L_ERR_MTP_RECV_LOOP;
    }

    ret = PushMtpFileTask(mtpSession, mtpFileTask);
    if (ret != NSTACKX_EOK) {
        goto L_ERR_MTP_RECV_LOOP;
    }
    DestroyMtpTransferTask(mtpTransferTask);
    mtpSession->receiverStatus = MTP_RECEIVER_STATUS_HEADER_NEXT;
    return NSTACKX_EOK;

L_ERR_MTP_RECV_LOOP:
    DestroyMtpTransferTask(mtpTransferTask);
    return ret;
}

static void DFileMtpReceiverHandle(MtpSession *mtpSession)
{
    DFILE_LOGI(TAG, "DFileMtpReceiverHandle");
    int32_t ret = NSTACKX_EOK;
    while (!mtpSession->closeFlag) {
        if (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER ||
            mtpSession->receiverStatus == MTP_RECEIVER_STATUS_HEADER_NEXT) {
            ret = DFileMtpReceiverHeaderLoop(mtpSession);
            if (ret == NSTACKX_PEER_CLOSE) {
                DFILE_LOGI(TAG, "DFile mtp peer close");
                return;
            }
        } else if (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_FILE) {
            DFILE_LOGI(TAG, "MTP_RECEIVER_STATUS_FILE");
            ret = DFileMtpReceiverFileLoop(mtpSession);
        } else if (mtpSession->receiverStatus == MTP_RECEIVER_STATUS_FAILED) {
            DFILE_LOGI(TAG, "mtp receiver failed, notify error from the dfile mainloop");
            return;
        }
        if (ret != NSTACKX_EOK) {
            if (ret == NSTACKX_EAGAIN) {
                continue;
            }
            DFILE_LOGE(TAG, "DFile mtp receiver loop failed");
            break;
        }
    }
    if (ret < 0 && ret != NSTACKX_EAGAIN && ret != NSTACKX_PEER_CLOSE) {
        PostFatalEvent(mtpSession->dFileSession, ret);
    }
}

void *DFileMtpTransferHandle(void *arg)
{
    SetThreadName(DFILE_MTP_TRANSFER_THREAD_NAME);
    MtpSession *mtpSession = arg;
    if (mtpSession->cpuStartIdx != -1) {
        int32_t cpuArray[] = {mtpSession->cpuStartIdx + 1};
        size_t len = sizeof(cpuArray) / sizeof(cpuArray[0]);
        BindMtpTransferThreadToTargetCpu(cpuArray, len);
    }
    MtpThreadSetSigusr2();
    if (mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        DFileMtpSenderHandle(mtpSession);
    } else {
        DFileMtpReceiverHandle(mtpSession);
    }
    return NULL;
}

static void MtpClearHeaderAndAckList(MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp &&
        mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        if (!ListIsEmpty(&mtpTransferTask->headerList)) {
            ClearHeaderList(&mtpTransferTask->headerList);
        }
    }
}

void DestroyMtpTransferTask(MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask == NULL) {
        return;
    }
    DFILE_LOGI(TAG, "trans id %d ref is %d", mtpTransferTask->transId, NSTACKX_ATOM_FETCH(&mtpTransferTask->refCnt));
    /* 引用计数递减，只有降为0时才真正释放 */
    if (NSTACKX_ATOM_FETCH_DEC(&mtpTransferTask->refCnt) > 1) {
        DFILE_LOGI(TAG, "MCAST: unicast thread releases its ref, task handled by mcast thread");
        return;  /* 还有其他引用，不释放 */
    }

    DFILE_LOGI(TAG, "MCAST MtpTransferTask refCnt=0, destroying task");

    free(mtpTransferTask->fdList);
    mtpTransferTask->fdList = NULL;

    free(mtpTransferTask->mtpFileIdList);
    mtpTransferTask->mtpFileIdList = NULL;

    if (mtpTransferTask->receivedFileList == NULL) {
        free(mtpTransferTask);
        return;
    }

    /* 先释放 mtpFileCtxArray（组播接收场景） */
    if (mtpTransferTask->mtpFileCtxArray != NULL) {
        for (uint32_t i = 0; i < mtpTransferTask->fileNum; ++i) {
            free(mtpTransferTask->mtpFileCtxArray[i].blockBitmap);
        }
        free(mtpTransferTask->mtpFileCtxArray);
        mtpTransferTask->mtpFileCtxArray = NULL;
    }
    DestroyAllPacketBitmaps(mtpTransferTask);
    if (mtpTransferTask->receivedFileList == NULL) {
        free(mtpTransferTask);
        return;
    }

    for (uint32_t i = 0; i < mtpTransferTask->fileNum; ++i) {
        free(mtpTransferTask->receivedFileList[i]);
        mtpTransferTask->receivedFileList[i] = NULL;
    }

    DestroyFileUnorderTransInfoContent(&mtpTransferTask->unorderTransInfo);

    free(mtpTransferTask->receivedFileList);
    mtpTransferTask->receivedFileList = NULL;
    if (mtpTransferTask->mtpSession != NULL && mtpTransferTask->mtpSession->dFileSession != NULL) {
        MtpClearHeaderAndAckList(mtpTransferTask);
        DFileSession *session = mtpTransferTask->mtpSession->dFileSession;
        if (PthreadMutexLock(&session->eventChainLock) != NSTACKX_EOK) {
            LOGE(TAG, "eventChainLock lock failed in DestroyMtpTransferTask");
            return;
        }
        if (PostEvent(&session->eventNodeChain, session->epollfd, PostDFileTransDestroy,
            mtpTransferTask->dFileTrans) != NSTACKX_EOK) {
            DFileTransDestroy(mtpTransferTask->dFileTrans, NSTACKX_FALSE);
        }
        (void)PthreadMutexUnlock(&session->eventChainLock);
        if (mtpTransferTask->mtpSession->dFileSession->toUseMcast &&
            mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
            McastRemoveTransferTask(mtpTransferTask);
        }
    }
    free(mtpTransferTask);
}

static int32_t InitTransferTaskUnorderTransProperties(MtpTransferTask *mtpTransferTask, MtpFileTask *mtpFileTask)
{
    int fileNum = mtpFileTask->num;
    if (InitFileUnorderTransInfo(&mtpTransferTask->unorderTransInfo, fileNum) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    MtpFileCtx *mtpFileCtxArray = calloc(fileNum, sizeof(MtpFileCtx));
    if (mtpFileCtxArray == NULL) {
        DFILE_LOGE(TAG, "calloc tmp mtp file ctx failed");
        goto L_ERR_MALLOC_UNORDERTRANS_INFO;
    }

    if (memcpy_s(mtpFileCtxArray, fileNum * sizeof(MtpFileCtx), mtpFileTask->mtpFileCtxArray,
                 mtpFileTask->num * sizeof(MtpFileCtx)) != EOK) {
        goto L_ERR_MALLOC_CTX_ARRAY;
    }

    for (uint32_t i = 0; i < mtpFileTask->num; i++) {
        mtpFileCtxArray[i].realFileName = NULL;
        AddFileCtxToUnorderTransInfo(&mtpTransferTask->unorderTransInfo, &mtpFileCtxArray[i]);
    }
    SortFileUnorderTransInfo(&mtpTransferTask->unorderTransInfo);
    mtpTransferTask->mtpFileCtxArray = mtpFileCtxArray;
    return NSTACKX_EOK;
L_ERR_MALLOC_CTX_ARRAY:
    free(mtpFileCtxArray);
L_ERR_MALLOC_UNORDERTRANS_INFO:
    DestroyFileUnorderTransInfoContent(&mtpTransferTask->unorderTransInfo);
    return NSTACKX_EFAILED;
}

static int32_t InitTransferTaskWithFileTask(MtpTransferTask *mtpTransferTask, MtpFileTask *mtpFileTask)
{
    for (uint32_t i = 0; i < mtpFileTask->num; i++) {
        if (mtpFileTask->mtpFileCtxArray[i].fileListEntry.flags & NSTACKX_FLAGS_FILE_SEND_OPEN_FAIL) {
            continue;
        }
        mtpTransferTask->totalBytes += mtpFileTask->mtpFileCtxArray[i].fileListEntry.fileSize;
        mtpTransferTask->fdList[i] = NSTACKX_INVALID_FD;
        mtpTransferTask->mtpFileIdList[i] = 0;
        mtpTransferTask->receivedFileList[i] = strdup(mtpFileTask->mtpFileCtxArray[i].realFileName);
        if (mtpTransferTask->receivedFileList[i] == NULL) {
            DestroyMtpTransferTask(mtpTransferTask);
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

MtpTransferTask *CreateMtpTransferTask(DFileTrans *dFileTrans, MtpFileTask *mtpFileTask)
{
    MtpTransferTask *mtpTransferTask = calloc(1, sizeof(MtpTransferTask));
    if (mtpTransferTask == NULL) {
        DFILE_LOGE(TAG, "calloc failed");
        goto L_ERR_CALLOC_MTP_TRANSFER_TASK;
    }

    mtpTransferTask->mtpSession = dFileTrans->session->mtpSession;
    mtpTransferTask->dFileTrans = dFileTrans;
    mtpTransferTask->transId = dFileTrans->transId;
    mtpTransferTask->emptyFileNum = dFileTrans->emptyFileNum;
    mtpTransferTask->fileNum = mtpFileTask->num;
    mtpTransferTask->fdList = calloc(mtpFileTask->num, sizeof(int));
    if (mtpTransferTask->fdList == NULL) {
        DFILE_LOGE(TAG, "malloc fd list failed");
        goto L_ERR_MALLOC_FD_LIST;
    }
    mtpTransferTask->mtpFileIdList = calloc(mtpFileTask->num, sizeof(uint32_t));
    if (mtpTransferTask->mtpFileIdList == NULL) {
        DFILE_LOGE(TAG, "malloc mtp file id list failed");
        goto L_ERR_MALLOC_MTP_FILE_ID_LIST;
    }
    mtpTransferTask->receivedFileList = calloc(mtpFileTask->num, sizeof(char *));
    if (mtpTransferTask->receivedFileList == NULL) {
        DFILE_LOGE(TAG, "malloc received file list failed");
        goto L_ERR_MALLOC_RECEIVED_FILE_LIST;
    }
    if (mtpTransferTask->mtpSession->dFileSession->isMultiPathMtp) {
        if (mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
            mtpTransferTask->sendStatus = STATE_SENDING_EVENT_DATA;
            ListInitHead(&mtpTransferTask->headerList);
        }
        mtpTransferTask->ackAndSockerr[0].sockId = 0;
        mtpTransferTask->ackAndSockerr[0].fileId = 1;
        mtpTransferTask->ackAndSockerr[1].sockId = 1;
        mtpTransferTask->ackAndSockerr[1].fileId = 1;
    }
    if (mtpTransferTask->mtpSession->unorderTransSupport &&
        mtpTransferTask->mtpSession->sessionType == MTP_SESSION_TYPE_CLIENT) {
        if (InitTransferTaskUnorderTransProperties(mtpTransferTask, mtpFileTask) != NSTACKX_EOK) {
            goto L_ERR_INIT_UNORDER_TRANS;
        }
    }

    if (InitTransferTaskWithFileTask(mtpTransferTask, mtpFileTask) != NSTACKX_EOK) {
        goto L_ERR_CALLOC_MTP_TRANSFER_TASK;
    }
    NSTACKX_ATOM_FETCH_INC(&dFileTrans->refCnt);
    NSTACKX_ATOM_SET(&mtpTransferTask->refCnt, 1);
    mtpTransferTask->errSockId = -1;
    mtpTransferTask->isTransferDone = NSTACKX_FALSE;
    return mtpTransferTask;

L_ERR_INIT_UNORDER_TRANS:
    free(mtpTransferTask->receivedFileList);
L_ERR_MALLOC_RECEIVED_FILE_LIST:
    free(mtpTransferTask->mtpFileIdList);
L_ERR_MALLOC_MTP_FILE_ID_LIST:
    free(mtpTransferTask->fdList);
L_ERR_MALLOC_FD_LIST:
    free(mtpTransferTask);
L_ERR_CALLOC_MTP_TRANSFER_TASK:
    return NULL;
}

int32_t PushMtpTransferTask(MtpSession *mtpSession, MtpTransferTask *mtpTransferTask)
{
    if (PthreadMutexLock(&mtpSession->mtpTransferTaskQueueLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock failed");
        DestroyMtpTransferTask(mtpTransferTask);
        return NSTACKX_EFAILED;
    }
    ListInsertTail(&mtpSession->mtpTransferTaskQueue, &mtpTransferTask->list);
    mtpSession->mtpTransferTaskQueueSize++;
    if (PthreadMutexUnlock(&mtpSession->mtpTransferTaskQueueLock) != 0) {
        /* Don't need to free node, as it's mount to mtpTransferTaskQueue */
        DFILE_LOGE(TAG, "pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
    SemPost(&mtpSession->mtpTransferTaskQueueWait);
    return NSTACKX_EOK;
}

int32_t ProssDpaErrorFilesData(MtpTransferTask *mtpTransferTask)
{
    uint32_t status = mtpTransferTask->sendStatus;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    MtpFileCtx *curMtpFileCtx = NULL;
    int32_t result = NSTACKX_EOK;
    switch (status) {
        case MTP_EVENT_RETRANSMIT_FILE:
            result = MtpRetrySend(mtpTransferTask, 0);
            return result;
        case MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE:
        default:
            mtpSession->epollTimeOut = 0;
            if (mtpTransferTask->isFileCtxRetry) {
                curMtpFileCtx = mtpTransferTask->lastFileCtx;
                mtpTransferTask->isFileCtxRetry = false;
                goto RETRY_SEND;
            }
            if (ListIsEmpty(&mtpSession->dpaCtx->retranFileList)) {
                mtpTransferTask->sendStatus = MTP_EVENT_RETRANSMIT_DPA_ERR_FILE_FINISH;
                return NSTACKX_EOK;
            }

            curMtpFileCtx = (MtpFileCtx *)ListPopFront(&mtpSession->dpaCtx->retranFileList);
            InitMtpMpSendFileCtx(curMtpFileCtx, mtpTransferTask);
            // use sockid = 1 init, can send first data block by 0 sockid by GetSendSockId
            DFILE_LOGI(TAG, "start retran dpa error file id %d", curMtpFileCtx->fileListEntry.fileId);
            if (!mtpTransferTask->hasFileSendByMtp) {
                mtpTransferTask->hasFileSendByMtp = true;
            }
RETRY_SEND:
            result = MtpMpSendFileNonZeroCopy(mtpTransferTask, curMtpFileCtx, 1);
            if (result == NSTACKX_EAGAIN) {
                mtpTransferTask->isFileCtxRetry = true;
                mtpTransferTask->lastFileCtx = curMtpFileCtx;
            }
            break;
    }

    return result;
}

bool JudgeTransferHasDone(MtpTransferTask *mtpTransferTask)
{
    if (mtpTransferTask->mtpSession->isDpaEnable && mtpTransferTask->isTransferDone == NSTACKX_FALSE) {
        PthreadMutexLock(&mtpTransferTask->mtpSession->dpaCtx->lock);
        if (mtpTransferTask->hasSentFileNum == mtpTransferTask->fileNum) {
            PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
            mtpTransferTask->isTransferDone = NSTACKX_TRUE;
            return true;
        }
        PthreadMutexUnlock(&mtpTransferTask->mtpSession->dpaCtx->lock);
    }
    return mtpTransferTask->isTransferDone;
}

#ifdef ENABLE_IOURING
int32_t PrepareAndSendDataByUring(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx,
    uint16_t workSockId, uint64_t wantRead)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    Buffer *buffer = NULL;
    uint16_t fileId = mtpFileCtx->fileListEntry.fileId;
    LfQueueGetRear(&mtpSession->freeQueueBuffers[workSockId], &buffer);
    int32_t ret;
    if (buffer == NULL) {
        mtpSession->sendLimit[workSockId]++;
        mtpSession->sendLimitBlock[workSockId] = NSTACKX_TRUE;
        ClockGetTime(CLOCK_MONOTONIC, &mtpSession->lastSendLimitTime[workSockId]);
        mtpSession->onlySendInfo[workSockId].canPostData = NSTACKX_FALSE;
        SetEpollOutTimeOut(mtpSession);
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->sendLimitBlock[workSockId]) {
        mtpSession->sendLimitBlock[workSockId] = NSTACKX_FALSE;
        struct timespec endTs;
        ClockGetTime(CLOCK_MONOTONIC, &endTs);
        uint32_t spendTime = GetTimeDiffMs(&endTs, &mtpSession->lastSendLimitTime[workSockId]);
        mtpSession->sendLimitBlockTime[workSockId] += spendTime;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;
    EncodeFileLargeDataFrame(mtpTransferTask, fileLargeDataFrame, mtpFileCtx,
        fileId, wantRead);
    buffer->size = wantRead + offsetof(FileLargeDataFrame, blockPayload);
    buffer->isDpaSocketData = false;
    if ((mtpFileCtx->totalSend + wantRead) == mtpFileCtx->fileListEntry.fileSize) {
        ret = IsFileSizeChange(mtpTransferTask, mtpFileCtx, (mtpFileCtx->totalSend + wantRead), true);
        if (ret != NSTACKX_EOK) {
            DFILE_LOGE(TAG, "IsFileSizeChange error: %d", ret);
            return ret;
        }
    }

    LfQueueUpdateRear(&mtpSession->freeQueueBuffers[workSockId]);
    int32_t readRet = MtpMpReadSQE(mtpSession, mtpFileCtx->fd, mtpFileCtx->totalSend, workSockId, wantRead, buffer);
    DFILE_LOGD(TAG, "SEND workSockId: %d, fileid: %u, seq: %u, playloadlen: %llu,"
        "idx: %d, noConsumeEntries:%d",
        workSockId, fileId, mtpFileCtx->blockIndex, wantRead,
        buffer->bufferId, NSTACKX_ATOM_FETCH(&mtpSession->libUring[workSockId].noConsumeEntries));
    if (readRet < 0) {
        return readRet;
    }
    return NSTACKX_EOK;
}

void PostToClearAckList(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe,
    uint8_t sockId, uint8_t isError)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (!CheckIfMtpSocketValid(mtpSession, sockId)) {
        return;
    }
    ClearSendInfoListCtx *clearCtx = (ClearSendInfoListCtx *)calloc(1, sizeof(ClearSendInfoListCtx));
    if (clearCtx == NULL) {
        DFILE_LOGE(TAG, "clearCtx calloc failed errno: %d", errno);
        return;
    }
    clearCtx->mtpSession = mtpTransferTask->mtpSession;
    clearCtx->sockId = sockId;
    clearCtx->fileId = hostackframe->ackAndSockerr[sockId].fileId;
    clearCtx->seq = hostackframe->ackAndSockerr[sockId].blockSequence;
    clearCtx->transId = mtpTransferTask->transId;
    clearCtx->isError = isError;
    if (MtpPostEvent(mtpTransferTask->mtpSession->onlySendInfo[sockId].node,
        ClearSendInfoByAckFrame, clearCtx) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent to mtpsession failed");
        free(clearCtx);
    }
}
static int32_t CheckListWillEmpty(FileHostAckFrame *hostackframe, MtpSession *mtpSession, uint8_t sockId)
{
    if (ListIsEmpty(&mtpSession->mtpSendInfoList[sockId])) {
        return true;
    }
    if (LfQueueGetCnt(&mtpSession->freeQueueBuffers[sockId]) == 0 &&
        hostackframe->ackAndSockerr[sockId].fileId == mtpSession->SendInfoLastPacket[sockId].fileId &&
        hostackframe->ackAndSockerr[sockId].blockSequence == mtpSession->SendInfoLastPacket[sockId].blockSequence &&
        hostackframe->header.transId == mtpSession->SendInfoLastPacket[sockId].transId) {
            return true;
    }
    return false;
}

void SetStatusByAckFrameByUring(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    for (uint16_t i = 0; i < NSTACKX_MULTI_PATH_NUM; i++) {
        AckAndSockerr *ack = &hostackframe->ackAndSockerr[i];
        if (!(ack->fileId == 1 && ack->blockSequence == 0)) {
            PostToClearAckList(mtpTransferTask, hostackframe, i, ack->isError);
        }
    }
    bool isListClear =
        CheckListWillEmpty(hostackframe, mtpSession, 0) && CheckListWillEmpty(hostackframe, mtpSession, 1);
    if (isListClear && JudgeTransferHasDone(mtpTransferTask)) {
        if (mtpTransferTask->mtpSession->isDpaEnable) {
            if (mtpTransferTask->sendStatus == MTP_EVENT_RETRANSMIT_DPA_ERR_FILE_FINISH) {
                DFILE_LOGI(TAG, "transfer set done");
                // 收到对端ack
                mtpTransferTask->sendStatus = MTP_EVENT_SET_DONE;
            } else {
                DFILE_LOGI(TAG, "set dfile send done");
                mtpTransferTask->sendStatus = MTP_EVENT_DFILE_SEND_DONE;
            }
        }
    }
}

int32_t ReadAndSendPacketByUring(MtpTransferTask *mtpTransferTask, int32_t sockId, FileDataPacket *packet)
{
    uint16_t frameOffset = offsetof(FileLargeDataFrame, blockPayload);
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    uint64_t fileOffset = packet->blockSequence * (mtpSession->msgSize - frameOffset);
    Buffer *buffer = NULL;
    bool isWireless = mtpSession->dFileSession->linkType[sockId] == DFILE_LINK_WIRELESS;
    if (mtpSession->isDpaEnable && isWireless) {
        PthreadMutexLock(&mtpSession->dpaCtx->bufferQueueLock);
    }
    LfQueueGetRear(&mtpSession->freeQueueBuffers[sockId], &buffer);
    if (buffer == NULL) {
        mtpSession->sendLimit[sockId]++;
        mtpSession->sendLimitBlock[sockId] = NSTACKX_TRUE;
        ClockGetTime(CLOCK_MONOTONIC, &mtpSession->lastSendLimitTime[sockId]);
        mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
        SetEpollOutTimeOut(mtpSession);
        if (mtpSession->isDpaEnable && isWireless) {
            PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        }
        return NSTACKX_EAGAIN;
    }
    if (mtpSession->sendLimitBlock[sockId]) {
        mtpSession->sendLimitBlock[sockId] = NSTACKX_FALSE;
        struct timespec endTs;
        ClockGetTime(CLOCK_MONOTONIC, &endTs);
        uint32_t spendTime = GetTimeDiffMs(&endTs, &mtpSession->lastSendLimitTime[sockId]);
        mtpSession->sendLimitBlockTime[sockId] += spendTime;
    }
    FileLargeDataFrame *fileLargeDataFrame = (FileLargeDataFrame *)buffer->data;

    fileLargeDataFrame->header.type = NSTACKX_DFILE_FILE_LARGE_DATA_FRAME;
    fileLargeDataFrame->header.transId = htons(mtpTransferTask->dFileTrans->transId);
    fileLargeDataFrame->header.length = htons(sizeof(FileLargeDataFrame));
    fileLargeDataFrame->fileId = htons(packet->fileId);
    fileLargeDataFrame->blockSequence = htonl(packet->blockSequence);
    fileLargeDataFrame->payloadLen = htobe64(packet->dataLen);
    buffer->size = packet->dataLen + frameOffset;
    buffer->isDpaSocketData = false;
    LfQueueUpdateRear(&mtpSession->freeQueueBuffers[sockId]);
    int32_t ret = MtpMpReadSQE(mtpSession, mtpTransferTask->fdList[packet->fileId - 1],
        fileOffset, sockId, packet->dataLen, buffer);
    DFILE_LOGD(TAG, "sockId: %d, fileId: %u, Seq: %u, datalen: %d, offset: %llu",
        sockId, packet->fileId, packet->blockSequence, packet->dataLen, fileOffset);
    if (ret != NSTACKX_EOK) {
        if (mtpSession->isDpaEnable && isWireless) {
            PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
        }
        return ret;
    }
    if (mtpSession->isDpaEnable && isWireless) {
        PthreadMutexUnlock(&mtpSession->dpaCtx->bufferQueueLock);
    }
    return NSTACKX_EOK;
}

int32_t MtpRetrySendByUring(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray)
{
    uint8_t errSockId = mtpTransferTask->errSockId;
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    if (errSockId == sockId) {
        return NSTACKX_EAGAIN;
    }
    DFILE_LOGI(TAG, "MtpRetrySendByUring in");
    int32_t ret = MtpFastRetrySendInner(mtpTransferTask, sockId, mtpFileCtxArray);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    if (mtpTransferTask->dFileTrans->transId ==
        NSTACKX_ATOM_FETCH(&mtpTransferTask->dFileTrans->session->transIdSendDone)) {
        DFILE_LOGI(TAG, "MtpRetrySendByUring transId is send done");
        goto MTP_RETRY_SEND_BY_URING_DONE_END;
    }
    ret = MoveReadyQueueToSendInfoList(mtpSession, errSockId, mtpTransferTask->dFileTrans->transId);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    ret = MoveDataPipeToSendInfoList(mtpSession, errSockId, mtpTransferTask->dFileTrans->transId);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    ClearNoEqualTransId(mtpSession, mtpTransferTask->dFileTrans->transId, &mtpSession->mtpSendInfoList[errSockId]);
    while (!ListIsEmpty(&mtpSession->mtpSendInfoList[errSockId]) &&
        mtpTransferTask->dFileTrans->transId !=
            NSTACKX_ATOM_FETCH(&mtpTransferTask->dFileTrans->session->transIdSendDone)) {
        FileDataPacket *packet = (FileDataPacket *)ListPopTail(&mtpSession->mtpSendInfoList[errSockId]);
        if (packet == NULL) {
            DFILE_LOGD(TAG, "packet is NULL");
            continue;
        }
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[packet->fileId - 1];
        if (curMtpFileCtx->notUseIoUring || mtpSession->dFileSession->notUseIoUring) {
            ret = ReadAndSendPacket(mtpTransferTask, sockId, packet);
        } else {
            ret = ReadAndSendPacketByUring(mtpTransferTask, sockId, packet);
        }
        if (ret != NSTACKX_EOK) {
            ListInsertTail(&mtpSession->mtpSendInfoList[errSockId], (List *)packet);
            mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
            mtpSession->epollTimeOut = -1;
            return ret;
        }
        free(packet);
    }

MTP_RETRY_SEND_BY_URING_DONE_END:
    mtpTransferTask->sendStatus = STATE_SENDING_EVENT_DATA;
    mtpSession->socketCanSendData[errSockId] = NSTACKX_TRUE;
    mtpTransferTask->errSockId = -1;
    if (!ListIsEmpty(&mtpSession->swapMtpSendInfoList[1]) && mtpTransferTask->fastRetrySockId != -1) {
        mtpTransferTask->sendStatus = MTP_EVENT_FAST_RETRY_FILE;
        if (mtpTransferTask->fastRetrySockId == 1 && !CheckIfMtpSocketValid(mtpSession, 1)) {
            // 先posttailblock后，断链，post回transfer设置fastRetrySockId，需要将sock设回0补包
            mtpTransferTask->fastRetrySockId = 0;
        }
    } else {
        mtpTransferTask->fastRetrySockId = -1;
    }
    DFILE_LOGI(TAG, "MtpRetrySendByUring done");

    return NSTACKX_EOK;
}

void ClearNoEqualTransId(MtpSession *mtpSession, uint16_t transId, List *mtpPacketList)
{
    List *pos = NULL;
    List *tmp = NULL;
    FileDataPacket *packet = NULL;
    // can't known normal or error case in the ack, retry first file first seq again is ok
    LIST_FOR_EACH_SAFE(pos, tmp, mtpPacketList)
    {
        packet = (FileDataPacket *)pos;
        if (packet->transId != transId) {
            ListRemoveNode(pos);
            free(pos);
        }
    }
}

int32_t MtpFastRetrySendInner(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray)
{
    MtpSession *mtpSession = mtpTransferTask->mtpSession;
    ClearNoEqualTransId(mtpSession, mtpTransferTask->dFileTrans->transId, &mtpSession->swapMtpSendInfoList[1]);
    int32_t ret = NSTACKX_EOK;
    while (!ListIsEmpty(&mtpSession->swapMtpSendInfoList[1]) &&
        mtpTransferTask->dFileTrans->transId !=
            NSTACKX_ATOM_FETCH(&mtpTransferTask->dFileTrans->session->transIdSendDone)) {
        FileDataPacket *packet = (FileDataPacket *)ListPopTail(&mtpSession->swapMtpSendInfoList[1]);
        if (packet == NULL) {
            DFILE_LOGD(TAG, "packet is NULL");
            continue;
        }
        MtpFileCtx *curMtpFileCtx = &mtpFileCtxArray[packet->fileId - 1];
        if (curMtpFileCtx->notUseIoUring || mtpSession->dFileSession->notUseIoUring) {
            ret = ReadAndSendPacket(mtpTransferTask, sockId, packet);
        } else {
            ret = ReadAndSendPacketByUring(mtpTransferTask, sockId, packet);
        }
        if (ret != NSTACKX_EOK) {
            ListInsertTail(&mtpSession->swapMtpSendInfoList[1], (List *)packet);
            mtpSession->onlySendInfo[sockId].canPostData = NSTACKX_FALSE;
            mtpSession->epollTimeOut = -1;
            return ret;
        }
        free(packet);
    }
    struct io_uring *ring0 = &mtpSession->libUring[0].ring;
    int32_t cqeCnt0 = (*ring0->cq.ktail - *ring0->cq.khead);
    int32_t sqeCnt0 = (*ring0->sq.ktail - *ring0->sq.khead);
    struct io_uring *ring1 = &mtpSession->libUring[1].ring;
    int32_t cqeCnt1 = (*ring1->cq.ktail - *ring1->cq.khead);
    int32_t sqeCnt1 = (*ring1->sq.ktail - *ring1->sq.khead);
    DFILE_LOGI(TAG, "sockId: %d send, sockid 0, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d,"
        " sockid 1, buffercnt:%d, cqeCnt:%d, sqeCnt: %d, readyIndex: %d",
        sockId, LfQueueGetCnt(&mtpSession->freeQueueBuffers[0]), cqeCnt0, sqeCnt0,
        mtpSession->freeQueueBuffers[0].readyIndex,
        LfQueueGetCnt(&mtpSession->freeQueueBuffers[1]), cqeCnt1, sqeCnt1,
        mtpSession->freeQueueBuffers[1].readyIndex);
    DFILE_LOGI(TAG, "MtpFastRetrySend done");
    return NSTACKX_EOK;
}

int32_t MtpFastRetrySend(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray)
{
    if (sockId != 0 && sockId != 1) {
        DFILE_LOGI(TAG, "sockId %d invalid", sockId);
        return NSTACKX_EFAILED;
    }
    int32_t ret = MtpFastRetrySendInner(mtpTransferTask, sockId, mtpFileCtxArray);
    if (ret != NSTACKX_EOK) {
        return ret;
    }
    mtpTransferTask->sendStatus = STATE_SENDING_EVENT_DATA;
    mtpTransferTask->fastRetrySockId = -1;
    return NSTACKX_EOK;
}
#endif
#endif  /* DFILE_ADAPT_MTP */
