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

#include "socket_opt.h"
#include "sockets.h"
#include "socket_common.h"
#include "spunge.h"
#include "spunge_message.h"

#ifdef __cplusplus
extern "C" {
#endif

static FILLP_INT SockGetOptSendCache(FILLP_CONST struct FtSocket *sock, void *optVal, FILLP_INT *optLen)
{
    struct FillpCurrentSendCacheInf *currentSendCacheInfo = FILLP_NULL_PTR;
    struct FillpSendPcb *sendPcb = FILLP_NULL_PTR;
    if ((*optLen < (FILLP_INT)sizeof(struct FillpCurrentSendCacheInf)) || (sock->netconn == FILLP_NULL_PTR)) {
        SET_ERRNO(FILLP_EINVAL);
        return -1;
    }
    if ((sock->netconn == FILLP_NULL_PTR) || (sock->netconn->state != CONN_STATE_CONNECTED)) {
        FILLP_LOGERR("SockGetSockOpt: sock state must be connected Invalid sock = %d", sock->index);
        SET_ERRNO(FILLP_EBADF);
        return -1;
    }

    currentSendCacheInfo = (struct FillpCurrentSendCacheInf *)optVal;
    sendPcb = &(sock->netconn->pcb->fpcb.send);
    currentSendCacheInfo->currentSendCacheSize = sendPcb->curItemCount;
    currentSendCacheInfo->currentDataSizeInCache = (FILLP_UINT32)(sendPcb->unSendList.size +
        sendPcb->unackList.count + sendPcb->redunList.nodeNum + sendPcb->unrecvList.nodeNum +
        sendPcb->itemWaitTokenLists.nodeNum);
    *optLen = (FILLP_INT)sizeof(struct FillpCurrentSendCacheInf);

    return ERR_OK;
}

static inline FILLP_INT SockGetSockOptSemiReli(FILLP_CONST struct FtSocket *sock, void *optVal, FILLP_INT *optLen)
{
    FILLP_INT err;
    if (*optLen < (FILLP_INT)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        err = ERR_PARAM;
    } else {
        *(FILLP_INT *)optVal = sock->semiReli;
        *optLen = (FILLP_INT)sizeof(FILLP_INT);
        err = ERR_OK;
    }

    return err;
}

static inline FILLP_INT SockGetSockOptFrameRttReport(FILLP_CONST struct FtSocket *sock,
    void *optVal, FILLP_INT *optLen)
{
    if (*optLen < (FILLP_INT)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    *(FILLP_INT *)optVal = (FILLP_INT)sock->rttFrameEventOn;
    *optLen = (FILLP_INT)sizeof(FILLP_INT);
    return ERR_OK;
}

static inline FILLP_INT SockGetSockRealtimeRttMs(FILLP_CONST struct FtSocket *sock, void *optVal, FILLP_INT *optLen)
{
    if (*optLen < (FILLP_INT)sizeof(FILLP_UINT32)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }
    struct FillpPcb *pcb = FILLP_NULL_PTR;
 
    if (sock->netconn == FILLP_NULL_PTR) {
        FILLP_LOGERR("netconn is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }
 
    if (sock->netconn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("pcb is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }
    pcb = &sock->netconn->pcb->fpcb;
    if (pcb->algFuncs.getSrtt == FILLP_NULL_PTR) {
        FILLP_LOGERR("getSrtt callback is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }
    *(FILLP_UINT32 *)optVal = (FILLP_UINT32 )(pcb->algFuncs.getSrtt(pcb) / 1000);
    *optLen = (FILLP_INT)sizeof(FILLP_UINT32);
    return ERR_OK;
}

static inline FILLP_INT SockGetOptMultiLayerParam(FILLP_CONST struct FtSocket *sock,
    void *optVal, FILLP_INT *optLen)
{
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    FtMultiLayerParams *param = FILLP_NULL_PTR;
    if (*optLen < (FILLP_INT)sizeof(FtMultiLayerParams)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    param = (FtMultiLayerParams *)optVal;
    pcb = &sock->netconn->pcb->fpcb;
    param->frameInfoFeedback = pcb->frameHandle.frameInfoFeedback;
    param->keyFrameMode = pcb->frameHandle.keyFrameMode;
    param->dropFramesUntilNewIFrame = pcb->frameHandle.dropFramesUntilNewIFrame;
    param->frameKeepNumDefault = pcb->frameHandle.frameKeepNumDefault;
    *optLen = (FILLP_INT)sizeof(FtMultiLayerParams);
    return ERR_OK;
}

static inline FILLP_INT SockGetFrameSendThreshold(FILLP_CONST struct FtSocket *sock,
    void *optVal, FILLP_INT *optLen)
{
    FILLP_INT *threshold = FILLP_NULL_PTR;
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    if (*optLen < (FILLP_INT)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    threshold = (FILLP_INT *)optVal;
    pcb = &sock->netconn->pcb->fpcb;
    *threshold = SYS_ARCH_ATOMIC_READ(&pcb->frameHandle.sendFrameThreshold);
    *optLen = (FILLP_INT)sizeof(FILLP_INT);
    return ERR_OK;
}

static FILLP_INT SockGetOptLinger(FILLP_CONST struct FtSocket *sock, void *optVal, FILLP_INT *optLen)
{
    FILLP_INT err;
    if (*optLen < (FILLP_INT)sizeof(struct linger)) {
        SET_ERRNO(FILLP_EINVAL);
        err = -1;
    } else {
        err = memcpy_s(optVal, (FILLP_UINT32)(*optLen), (void *)&sock->fillpLinger, sizeof(struct linger));
        if (err != EOK) {
            FILLP_LOGERR("memcpy_s failed with errcode %d", err);
            SET_ERRNO(FILLP_EINVAL);
            err = -1;
        } else {
            *optLen = (FILLP_INT)sizeof(struct linger);
            err = ERR_OK;
        }
    }

    return err;
}

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
static FILLP_INT SockMpOptGetFrameTrafficEvent(FILLP_CONST struct FtSocket *sock, void *optVal, FILLP_INT *optLen)
{
    if (*optLen < (FILLP_INT)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if (sock->netconn == FILLP_NULL_PTR) {
        FILLP_LOGERR("netconn is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }

    if (sock->netconn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("pcb is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }

    *(FILLP_INT *)optVal = sock->netconn->pcb->fpcb.frameTrafficEventOn;
    *optLen = (FILLP_INT)sizeof(FILLP_INT);
    return ERR_OK;
}
#endif

static FILLP_INT SockGetSockOptFillp(FILLP_CONST struct FtSocket *sock, FILLP_INT optName,
    void *optVal, FILLP_INT *optLen)
{
    FILLP_INT err;
    switch (optName) {
        case FILLP_PKT_DATA_OPTS_TIMESTAMP:
            if (*optLen < (FILLP_INT)sizeof(FILLP_INT)) {
                SET_ERRNO(FILLP_EINVAL);
                err = -1;
                break;
            }
            if (sock->dataOptionFlag & FILLP_OPT_FLAG_TIMESTAMP) {
                *(FILLP_INT *)optVal = 1;
            } else {
                *(FILLP_INT *)optVal = 0;
            }
            *optLen = (FILLP_INT)sizeof(FILLP_INT);
            err = ERR_OK;
            break;
        case FILLP_SOCK_SEND_CACHE_INFO:
            err = SockGetOptSendCache(sock, optVal, optLen);
            break;
        case SO_LINGER:
            err = SockGetOptLinger(sock, optVal, optLen);
            break;
        case FILLP_SEMI_RELIABLE:
            err = SockGetSockOptSemiReli(sock, optVal, optLen);
            break;
        case FILLP_SOCK_MULTI_LAYER_PARAMS:
            err = SockGetOptMultiLayerParam(sock, optVal, optLen);
            break;
        case FILLP_SOCK_FRAME_SEND_THRESHOLD:
            err = SockGetFrameSendThreshold(sock, optVal, optLen);
            break;
#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
        case FILLP_SOCK_TRAFFIC:
            err = SockMpOptGetFrameTrafficEvent(sock, optVal, optLen);
            break;
#endif
        case FILLP_SOCK_FRAME_RTT_REPORT:
            err = SockGetSockOptFrameRttReport(sock, optVal, optLen);
            break;
        case FILLP_SOCK_REALTIME_RTT_MS:
            err = SockGetSockRealtimeRttMs(sock, optVal, optLen);
            break;
        default:
            SET_ERRNO(FILLP_EINVAL);
            err = -1;
            break;
    }
    return err;
}

FILLP_INT SockGetSockOpt(
    FILLP_INT           sockIndex,
    FILLP_INT           level,
    FILLP_INT           optName,
    void               *optVal,
    FILLP_INT          *optLen)
{
    struct FtSocket *sock = SockApiGetAndCheck(sockIndex);
    struct SockOsSocket *osSock = FILLP_NULL_PTR;
    FillpErrorType err = ERR_OK;

    FILLP_LOGINF("SockGetSockOpt: sock = %d", sockIndex);

    if (sock == FILLP_NULL_PTR) {
        return -1;
    }

    if ((optLen == FILLP_NULL_PTR) || (optVal == FILLP_NULL_PTR)) {
        (void)SYS_ARCH_RWSEM_RDPOST(&sock->sockConnSem);
        SET_ERRNO(FILLP_EFAULT);
        FILLP_LOGERR("SockGetSockOpt: optLen or optVal NULL");
        return -1;
    }

    if ((optName == SO_ERROR) && (level == SOL_SOCKET)) {
        if (*optLen < (FILLP_INT)sizeof(int)) {
            (void)SYS_ARCH_RWSEM_RDPOST(&sock->sockConnSem);
            SET_ERRNO(FILLP_EINVAL);
            return -1;
        }

        if (sock->err == FILLP_EINPROGRESS) {
            int errToErrno = FillpErrToErrno(sock->netconn->lastErr);
            FILLP_SOCK_SET_ERR(sock, errToErrno);
        }

        *(int *)optVal = sock->err;
        sock->err = ERR_OK;
    } else if (level == IPPROTO_FILLP) {
        err = SockGetSockOptFillp(sock, optName, optVal, optLen);
    } else {
        osSock = NETCONN_GET_OSSOCK(sock->netconn, sock->inst->instIndex);
        if (!OS_SOCK_OPS_FUNC_VALID(osSock, getsockopt)) {
            SET_ERRNO(FILLP_EINVAL);
            err = -1;
        } else {
            err = osSock->ioSock->ops->getsockopt(osSock->ioSock, level, optName, optVal, optLen);
#ifdef FILLP_WIN32
            if (err == ERR_OK) {
                err = WinQosCheckAndGet(level, optName, optVal, optLen, sock->netconn);
            }
#endif
        }
    }

    (void)SYS_ARCH_RWSEM_RDPOST(&sock->sockConnSem);
    FILLP_LOGINF("SockGetSockOpt: return fillp_sock_id:%d, err:%d", sockIndex, err);

    if (err != ERR_OK) {
        err = -1;
    }

    return err;
}

#ifdef FILLP_SUPPORT_BW_DET
static FILLP_INT SockSetBwDetOpt(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeBwDetMsg bwDetMsg;
    FILLP_INT para;

    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    para = *(FILLP_CONST FILLP_INT *)optVal;
    bwDetMsg.sock = (void *)sock;
    bwDetMsg.enable = para;

    err = SpungePostMsg(sock->inst, &bwDetMsg, MSG_TYPE_ENABLE_BW_DET, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_ENABLE_BW_DET];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    FILLP_LOGINF("set bw det opt %d ok.", para);
    return ERR_OK;
}

static FILLP_INT SockCheckBwDetAlgoPktIntvlParams(struct FtSocket *sock, FILLP_CONST FtBwDetParams *para)
{
    FILLP_UINT8 i;

    if ((sock->skBwDet != FILLP_NULL_PTR) && (sock->skBwDet->type == FILLP_BW_DET_TX_ENABLE)) {
        if ((para->p.algo1.bwDetRateWindow < FILLP_BW_DET_RATE_MIN_CNT) ||
            (para->p.algo1.evtHoldTime < FT_BW_DET_EVT_MIN_HOLD_TIME) ||
            (para->p.algo1.jitterThreshold < FT_BW_DET_JITTER_MIN_THRESHOLD)) {
            return -1;
        }
        return ERR_OK;
    }

    if ((para->p.algo1.bwDetWindow < FILLP_BW_DET_PKT_SAMPLE_WIN_LEN) ||
        (para->p.algo1.bwDetMinPktIntvlNum < FILLP_BW_DET_PKT_INTVL_MIN_NUM) ||
        (para->p.algo1.bwDetMinPktIntvlNum > para->p.algo1.bwDetWindow)) {
        return -1;
    }

    if ((para->p.algo1.num == 0) || (para->p.algo1.num > FT_BW_DET_PARAM_NUM) ||
        (para->p.algo1.bwDetMean[0] == 0) || (para->p.algo1.evtHoldTime < FT_BW_DET_EVT_MIN_HOLD_TIME) ||
        (para->p.algo1.maxJitterHoldTime < FT_BW_DET_JITTER_MIN_HOLD_TIME) ||
        (para->p.algo1.jitterThreshold < FT_BW_DET_JITTER_MIN_THRESHOLD)) {
        return -1;
    }

    for (i = 0; i < para->p.algo1.num - 1; i++) {
        if (para->p.algo1.param[i] >= para->p.algo1.param[i + 1]) {
            return -1;
        }
    }

    return ERR_OK;
}

static FILLP_INT SockSetBwDetParams(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeBwDetParamsMsg paraMsg;
    FILLP_CONST FtBwDetParams *para = FILLP_NULL_PTR;

    if (optLen < (socklen_t)sizeof(FtBwDetParams)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    para = (FILLP_CONST FtBwDetParams *)optVal;
    if (para->type == FT_BW_DET_ALG_PKT_INTVL) {
        err = SockCheckBwDetAlgoPktIntvlParams(sock, para);
        if (err != ERR_OK) {
            SET_ERRNO(FILLP_EINVAL);
            return ERR_PARAM;
        }
    } else {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    paraMsg.sock = (void *)sock;
    paraMsg.params = (void *)para;
    err = SpungePostMsg(sock->inst, &paraMsg, MSG_TYPE_SET_BW_DET_PARAMS, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_SET_BW_DET_PARAMS];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    return ERR_OK;
}
#endif

#ifdef FILLP_SUPPORT_CQE
static FILLP_INT SockSetCqeOpt(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeCqeMsg cqeMsg;
    FILLP_INT para;

    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    para = *(FILLP_CONST FILLP_INT *)optVal;
    cqeMsg.sock = (void *)sock;
    cqeMsg.enable = para;

    err = SpungePostMsg(sock->inst, &cqeMsg, MSG_TYPE_ENABLE_CQE, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_ENABLE_CQE];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    FILLP_LOGINF("set cqe opt %d ok.", para);
    return ERR_OK;
}

static FILLP_INT SockCheckCqeAlgoFrameIntvlParams(FILLP_CONST FtCqeParams *para)
{
    FILLP_UINT8 i;
    if ((para->p.algo1.sampleWinLen == 0) ||
        (para->p.algo1.num == 0) || (para->p.algo1.num > FT_CQE_PARAM_NUM) ||
        (para->p.algo1.evtHoldTime < FT_FRAME_EVT_MIN_HOLD_TIME)) {
        return -1;
    }

    for (i = 0; i < para->p.algo1.num - 1; i++) {
        if (para->p.algo1.param[i] >= para->p.algo1.param[i + 1]) {
            return -1;
        }
    }

    return ERR_OK;
}

static FILLP_INT SockSetCqeParams(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeCqeParamsMsg paraMsg;
    FILLP_CONST FtCqeParams *para = FILLP_NULL_PTR;

    if (optLen < (socklen_t)sizeof(FtCqeParams)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    para = (FILLP_CONST FtCqeParams *)optVal;
    if (para->type == FT_CQE_ALG_FRAME_INTVL) {
        err = SockCheckCqeAlgoFrameIntvlParams(para);
        if (err != ERR_OK) {
            SET_ERRNO(FILLP_EINVAL);
            return ERR_PARAM;
        }
    } else {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    paraMsg.sock = (void *)sock;
    paraMsg.params = (void *)para;
    err = SpungePostMsg(sock->inst, &paraMsg, MSG_TYPE_SET_CQE_PARAMS, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_SET_CQE_PARAMS];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    return ERR_OK;
}
#endif

static FILLP_INT SockSetOptTimestamp(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;

    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if (*(FILLP_CONST FILLP_INT *)optVal) {
        err = SockUpdatePktDataOpt(sock, (FILLP_UINT16)FILLP_OPT_FLAG_TIMESTAMP, 0);
    } else {
        err = SockUpdatePktDataOpt(sock, 0, (FILLP_UINT16)FILLP_OPT_FLAG_TIMESTAMP);
    }
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_EINVAL);
    }

    return err;
}

static FILLP_INT SockSetOptLinger(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err = ERR_PARAM;
    if (optLen < (socklen_t)sizeof(struct linger)) {
        SET_ERRNO(FILLP_EINVAL);
    } else {
        err = memcpy_s((void *)&sock->fillpLinger, sizeof(struct linger), optVal, (FILLP_UINT32)optLen);
        if (err != EOK) {
            FILLP_LOGERR("memcpy_s failed with errcode %d", err);
            SET_ERRNO(FILLP_EINVAL);
            err = ERR_PARAM;
        }
    }

    return err;
}

static FILLP_INT SockSetFcAlg(struct FtSocket *sock, FILLP_UINT32 alg)
{
    FILLP_UINT8 connState;

    if (sock->netconn == FILLP_NULL_PTR) {
        FILLP_LOGERR("netconn is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }

    connState = NETCONN_GET_STATE(sock->netconn);
    if (connState != CONN_STATE_IDLE) {
        FILLP_LOGERR("Netconn state is not idle fillp_sock_id:%d,state:%u", sock->index, connState);
        return FILLP_EINVAL;
    }

    if (sock->netconn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("pcb is NULL, fillp_sock_id:%d", sock->index);
        return FILLP_EINVAL;
    }

    if (alg != FILLP_ALG_ONE && alg != FILLP_ALG_TWO && alg != FILLP_ALG_THREE &&
        alg != FILLP_ALG_MSG && alg != FILLP_ALG_BASE) {
        FILLP_LOGERR("alg %u is not supported", alg);
        return FILLP_EINVAL;
    }

    if (alg != FILLP_ALG_BASE) {
        sock->netconn->pcb->fpcb.fcAlg = (FILLP_UINT8)FILLP_SUPPORT_ALG_N(alg);
    } else {
        sock->netconn->pcb->fpcb.fcAlg = FILLP_SUPPORT_ALG_BASE;
    }
    if (alg == FILLP_ALG_MSG) {
        sock->resConf.common.recvCache = FILLP_DEFAULT_MSG_RECV_CACHE;
        sock->resConf.common.sendCache = FILLP_DEFAULT_MSG_SEND_CACHE;
        NetconnSetRecvCacheSize(sock->netconn, sock->resConf.common.recvCache);
        NetconnSetSendCacheSize(sock->netconn, sock->resConf.common.sendCache);
    }
    return FILLP_OK;
}

static FILLP_INT SockSetOptFcAlg(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err = ERR_PARAM;

    if (optLen < (socklen_t)sizeof(FILLP_UINT32)) {
        SET_ERRNO(FILLP_EINVAL);
        return err;
    }

    if (SockSetFcAlg(sock, *(FILLP_UINT32 *)optVal) != ERR_OK) {
        SET_ERRNO(FILLP_EINVAL);
    } else {
        err = 0;
    }

    return err;
}

static FILLP_INT SockSetOptSemiReli(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    sock->semiReli = *(FILLP_CONST FILLP_INT *)optVal;
    FILLP_LOGBUTT("fillp sock id: %d, set semi-reliable to %d", sock->index, sock->semiReli);
    return ERR_OK;
}

static FILLP_INT SockSetOptDirectlySend(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    sock->directlySend = *(FILLP_INT *)optVal;
    FILLP_LOGBUTT("fillp sock id: %d, set directlySend to %d", sock->index, sock->directlySend);
    return ERR_OK;
}

static FILLP_INT SockSetOptFrameRttReport(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    sock->rttFrameEventOn = !!*(FILLP_INT *)optVal;
    FILLP_LOGBUTT("fillp sock id: %d, set rttFrameReport %d", sock->index, sock->rttFrameEventOn);
    return ERR_OK;
}

static FILLP_INT SockSetOptMiracastVideoParam(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err = ERR_PARAM;
    if (optLen < (socklen_t)sizeof(FtMiracastVideoParams)) {
        SET_ERRNO(FILLP_EINVAL);
    } else {
        err = memcpy_s((void *)&sock->miracastVideoInfo, sizeof(FtMiracastVideoParams),
            optVal, (FILLP_UINT32)optLen);
        if (err != EOK) {
            FILLP_LOGERR("memcpy_s failed with errcode %d", err);
            SET_ERRNO(FILLP_EINVAL);
            err = ERR_PARAM;
        } else {
            err = ERR_OK;
        }
    }

    return err;
}

static FILLP_INT SockSetOptMultiLayerParam(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeMultiLayerParamMsg paraMsg;
    FILLP_CONST FtMultiLayerParams *param = FILLP_NULL_PTR;
    if (optLen != (socklen_t)sizeof(FtMultiLayerParams)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    param = (FILLP_CONST FtMultiLayerParams *)optVal;

    if (sock->sockDataHasSent) {
        SET_ERRNO(FILLP_EFAULT);
        return ERR_WRONGSTATE;
    }

    paraMsg.sock = (void *)sock;
    paraMsg.para = param;

    err = SpungePostMsg(sock->inst, &paraMsg, MSG_TYPE_SET_MULTILAYER_PARAM, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_SET_MULTILAYER_PARAM];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_EFAULT);
        return ERR_FAILURE;
    }

    return ERR_OK;
}

static FILLP_INT SockSetOptFrameSendThreshold(struct FtSocket *sock,
    FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_CONST FILLP_INT *threshold = FILLP_NULL_PTR;
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if (SockCanSendData(sock) == FILLP_FALSE) {
        SET_ERRNO(FILLP_ENOTCONN);
        return ERR_FAILURE;
    }

    threshold = (FILLP_CONST FILLP_INT *)optVal;
    pcb = &sock->netconn->pcb->fpcb;

    (void)SYS_ARCH_ATOMIC_SET(&pcb->frameHandle.sendFrameThreshold, *threshold);

    FILLP_LOGINF("set threshold %d ok.", *threshold);
    return ERR_OK;
}

#ifdef FILLP_SUPPORT_MP
static FILLP_INT SockSetMpEnable(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT para;

    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    int netConnState = NETCONN_GET_STATE(sock->netconn);
    if (netConnState != CONN_STATE_IDLE) {
        SET_ERRNO(FILLP_ECONNREFUSED);
        return ERR_FAILURE;
    }

    para = *(FILLP_CONST FILLP_INT *)optVal;
    if (para == FILLP_MP_DISABLE) {
        sock->enableMpSetting = FILLP_FALSE;
    } else {
        sock->enableMpSetting = FILLP_TRUE;
    }

    FILLP_LOGINF("set mp enable %d ok.", para);
    return ERR_OK;
}

static FILLP_INT SockSetMpExtraLinkInfo(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    if (optVal == FILLP_NULL_PTR || optLen < (socklen_t)sizeof(FillpSockMpExtraLinkInfo)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if ((sock->netconn == FILLP_NULL_PTR) || (sock->netconn->pcb == FILLP_NULL_PTR)) {
        return ERR_OK;
    }

    struct SpungeMpExtraLinkInfoMsg msg = { sock, (FILLP_CONST FillpSockMpExtraLinkInfo *)optVal };
    err = SpungePostMsg(sock->inst, (void *)&msg, MSG_TYPE_MP_EXTRA_LINK, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_MP_EXTRA_LINK];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_EFAULT);
        return ERR_FAILURE;
    }

    return ERR_OK;
}

static FILLP_INT SockRegMpEncryptCb(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    if (optVal == FILLP_NULL_PTR || optLen < (socklen_t)sizeof(FillpSockMpRegEncCb)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if (sock->netconn == FILLP_NULL_PTR || sock->netconn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("%s is NULL, fillp_sock_id:%d",
            (sock->netconn == FILLP_NULL_PTR) ? "netconn" : "pcb", sock->index);
        SET_ERRNO(FILLP_ENOTCONN);
        return FILLP_ENOTCONN;
    }

    if (sock->netconn->pcb->fpcb.mpPcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("mpPcb is null, please reg after connect");
        SET_ERRNO(FILLP_EOPNOTSUPP);
        return FILLP_EOPNOTSUPP;
    }

    struct SpungeMpRegEncCbMsg msg = { sock, (FILLP_CONST FillpSockMpRegEncCb *)optVal };
    err = SpungePostMsg(sock->inst, (void *)&msg, MSG_TYPE_MP_REG_ENCRYPT_CB, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    return ERR_OK;
}

static FILLP_INT SockMpOptSetStore(struct FtSocket *sock, FILLP_INT level, FILLP_INT optName,
    FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    struct SpungeMpSetOptMsg paraMsg;

    if ((optName != IP_TOS) && (optName != IPV6_TCLASS)) {
        return ERR_OK;
    }

    if ((sock->netconn == FILLP_NULL_PTR) || (sock->netconn->pcb == FILLP_NULL_PTR)) {
        return ERR_OK;
    }

    if (optLen >= (socklen_t)sizeof(FILLP_INT)) {
        sock->tos = *(FILLP_INT *)optVal;
    } else if (optLen >= (socklen_t)sizeof(FILLP_UINT8)) {
        sock->tos = *(FILLP_UINT8 *)optVal;
    } else {
        sock->tos = 0; /* set to 0 when the optLen = 0 */
    }
    sock->sockOptLevel = level;
    sock->sockOptName = optName;

    if ((sock->netconn->pcb->fpcb.mpPcb == FILLP_NULL_PTR) ||
        (sock->netconn->pcb->fpcb.mpPcb->enable == FILLP_FALSE)) {
        return ERR_OK;
    }

    paraMsg.sock = (void *)sock;
    paraMsg.level = level;
    paraMsg.optName = optName;
    paraMsg.optVal = optVal;
    paraMsg.optLen = optLen;
    err = SpungePostMsg(sock->inst, &paraMsg, MSG_TYPE_MP_OPT_SET, FILLP_TRUE);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to post msg to fillp sock->index = %d", sock->index);
        return ERR_NOBUFS;
    }

    err = sock->coreErrType[MSG_TYPE_MP_OPT_SET];
    FILLP_LOGINF("fillp_sock_id:%d,ret:%d", sock->index, err);
    if (err != ERR_OK) {
        SET_ERRNO(FILLP_ENOBUFS);
        return ERR_NOBUFS;
    }

    return ERR_OK;
}
#endif

#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
static FILLP_INT SockSetFrameTrafficEvent(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT para;

    if (optLen < (FILLP_INT)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }

    if (sock->netconn == FILLP_NULL_PTR || sock->netconn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("%s is NULL, fillp_sock_id:%d",
            (sock->netconn == FILLP_NULL_PTR) ? "netconn" : "pcb", sock->index);
        return FILLP_EINVAL;
    }

    para = *(FILLP_CONST FILLP_INT *)optVal;
    if (para != 0 && !sock->netconn->pcb->fpcb.frameTrafficEventOn) {
        sock->netconn->pcb->fpcb.frameTrafficEventOn = FILLP_TRUE;
    } else if (para == 0 && sock->netconn->pcb->fpcb.frameTrafficEventOn) {
        sock->netconn->pcb->fpcb.frameTrafficEventOn = FILLP_FALSE;
    }

    FILLP_LOGINF("fillp_sock_id:%d, set traffic event enable %d ok.", sock->index, para);
    return ERR_OK;
}
#endif

static FILLP_INT SockSetOptEnableMintp(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }
    if (sock->netconn == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock->netconn is null, sock id: %d", sock->index);
        return ERR_PARAM;
    }
    if (sock->netconn->state > CONN_STATE_LISTENING) {
        FILLP_LOGERR("too late to enable mintp, sock id: %d, state: %u", sock->index, sock->netconn->state);
        return ERR_FAILURE;
    }
    FILLP_INT optValue = *(FILLP_INT *)optVal;
    sock->enableMtp = (optValue == 0) ? FILLP_FALSE : FILLP_TRUE;
    FILLP_LOGINF("fillp sock id: %d, set enable mintp to %d", sock->index, (FILLP_INT)sock->enableMtp);
    return ERR_OK;
}

static FILLP_INT SockSetOptEnableDettp(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen < (socklen_t)sizeof(FILLP_INT)) {
        SET_ERRNO(FILLP_EINVAL);
        return ERR_PARAM;
    }
    if (sock->netconn == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock->netconn is null, sock id: %d", sock->index);
        return ERR_PARAM;
    }
    if (sock->netconn->state > CONN_STATE_LISTENING) {
        FILLP_LOGERR("too late to enable mintp, sock id: %d, state: %u", sock->index, sock->netconn->state);
        return ERR_FAILURE;
    }
    if (!sock->enableMtp) {
        FILLP_LOGINF("sock id: %d not enable mintp", sock->index);
        return ERR_FAILURE;
    }
    FILLP_INT optValue = *(FILLP_INT *)optVal;
    sock->enableDetTp = (optValue == 0) ? FILLP_FALSE : FILLP_TRUE;
    FILLP_LOGINF("fillp sock id: %d, set enable dettp to %d", sock->index, (FILLP_INT)sock->enableDetTp);
    return ERR_OK;
}

typedef FILLP_INT (*SockSetOptHandler)(struct FtSocket *sock, FILLP_CONST void *optVal, socklen_t optLen) ;
static SockSetOptHandler g_sockOptHandler[] = {
    [FILLP_PKT_DATA_OPTS_TIMESTAMP] = SockSetOptTimestamp,
    [SO_LINGER] = SockSetOptLinger,
    [FILLP_SOCK_FC_ALG] = SockSetOptFcAlg,
    [FILLP_SEMI_RELIABLE] = SockSetOptSemiReli,
    [FILLP_SOCK_DIRECTLY_SEND] = SockSetOptDirectlySend,
    [FILLP_SOCK_MIRACAST_VIDEO_PARAMS] = SockSetOptMiracastVideoParam,
    [FILLP_SOCK_MULTI_LAYER_PARAMS] = SockSetOptMultiLayerParam,
    [FILLP_SOCK_FRAME_SEND_THRESHOLD] = SockSetOptFrameSendThreshold,
#ifdef FILLP_SUPPORT_BW_DET
    [FILLP_SOCK_BW_DET_ALGO] = SockSetBwDetOpt,
    [FILLP_SOCK_BW_DET_PARAMS] = SockSetBwDetParams,
#endif
#ifdef FILLP_SUPPORT_CQE
    [FILLP_SOCK_CQE_ALGO] = SockSetCqeOpt,
    [FILLP_SOCK_CQE_PARAMS] = SockSetCqeParams,
#endif
#ifdef FILLP_SUPPORT_MP
    [FILLP_SOCK_MP_ENABLE] = SockSetMpEnable,
    [FILLP_SOCK_MP_EXTRA_LINK_INFO] = SockSetMpExtraLinkInfo,
    [FILLP_SOCK_MP_REG_ENCRYPT_CB] = SockRegMpEncryptCb,
#endif
#ifdef FILLP_SUPPORT_FRAME_TRAFFIC_EVENT
    [FILLP_SOCK_TRAFFIC] = SockSetFrameTrafficEvent,
#endif
    [FILLP_SOCK_FRAME_RTT_REPORT] = SockSetOptFrameRttReport,
    [FILLP_SOCK_ENABLE_MINTP] = SockSetOptEnableMintp,
    [FILLP_SOCK_ENABLE_DETTP] = SockSetOptEnableDettp,
};

static FILLP_INT SockSetSockOptFillp(struct FtSocket *sock,
    FILLP_INT optName, FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optName >= 0 && (FILLP_UINT32)optName < (sizeof(g_sockOptHandler) / sizeof(g_sockOptHandler[0])) &&
        g_sockOptHandler[optName] != NULL) {
        return g_sockOptHandler[optName](sock, optVal, optLen);
    }

    SET_ERRNO(FILLP_EINVAL);
    return -1;
}

static FILLP_INT SetSockOptParaCheck(FILLP_INT sockIndex, FILLP_INT level, FILLP_INT optName, FILLP_CONST void* optVal)
{
    if (optVal == FILLP_NULL_PTR) {
        SET_ERRNO(FILLP_EFAULT);
        return -1;
    }

    if ((level == SOL_SOCKET) && ((optName == SO_SNDBUF) || (optName == SO_RCVBUF))) {
        FILLP_LOGERR("SockSetSockOpt: sock = %d invalid param optName=%d", sockIndex, optName);
        SET_ERRNO(FILLP_EOPNOTSUPP);
        return -1;
    }
    return ERR_OK;
}

FILLP_INT SockSetSockOpt(
    FILLP_INT           sockIndex,
    FILLP_INT           level,
    FILLP_INT           optName,
    FILLP_CONST void   *optVal,
    socklen_t           optLen)
{
    struct FtSocket *sock = FILLP_NULL_PTR;
    struct SockOsSocket *osSock = FILLP_NULL_PTR;
    FillpErrorType err = -1;

    FILLP_LOGINF("SockSetSockOpt: sock = %d", sockIndex);

    if (SetSockOptParaCheck(sockIndex, level, optName, optVal) != ERR_OK) {
        return err;
    }

    sock = SockApiGetAndCheck(sockIndex);
    if (sock == FILLP_NULL_PTR) {
        return err;
    }

    if (level == IPPROTO_FILLP) {
        err = SockSetSockOptFillp(sock, optName, optVal, optLen);
    } else {
        osSock = NETCONN_GET_OSSOCK(sock->netconn, sock->inst->instIndex);
        if (OS_SOCK_OPS_FUNC_VALID(osSock, setsockopt)) {
            err = osSock->ioSock->ops->setsockopt(osSock->ioSock, level, optName, optVal, optLen);
#ifdef FILLP_SUPPORT_MP
            if (err == ERR_OK) {
                err = SockMpOptSetStore(sock, level, optName, optVal, optLen);
            }
#endif
#ifdef FILLP_WIN32
            if (err == ERR_OK) {
                err = WinQosCheckAndAdd(level, optName, optVal, optLen, sock->netconn);
            }
#endif
        } else {
            SET_ERRNO(FILLP_EINVAL);
        }
    }

    if (err != ERR_OK) {
        err = -1;
    }

    (void)SYS_ARCH_RWSEM_RDPOST(&sock->sockConnSem);
    FILLP_LOGINF("SockSetSockOpt: return fillp_sock_id:%d, err:%d", sockIndex, err);

    return err;
}

#ifdef __cplusplus
}
#endif
