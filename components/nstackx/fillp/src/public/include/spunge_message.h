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

#ifndef SPUNGE_MESSAGE_H
#define SPUNGE_MESSAGE_H

#include "spunge.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

struct SpungeSocketMsg {
    void *sock;
    FILLP_INT domain;
    FILLP_INT type;
    FILLP_INT protocol;
};

struct SpungeBindMsg {
    void *sock;
    struct sockaddr_in *addr;
    socklen_t addrLen;
};

struct SpungeShutdownMsg {
    void *sock;
    FILLP_INT how;
};

struct SpungeConnectMsg {
    void *sock;
    struct sockaddr_in *addr;
    socklen_t addrLen;
};

struct SpungeAcceptMsg {
    void *listenSock;
    void *netconn;
};

#ifdef FILLP_SUPPORT_CQE
struct SpungeCqeMsg {
    void *sock;
    FILLP_INT enable;
};

struct SpungeCqeParamsMsg {
    void *sock;
    void *params;
};
#endif

#ifdef FILLP_SUPPORT_BW_DET
struct SpungeBwDetMsg {
    void *sock;
    FILLP_INT enable;
};

struct SpungeBwDetParamsMsg {
    void *sock;
    void *params;
};
#endif /* FILLP_SUPPORT_BW_DET */

#ifdef FILLP_SUPPORT_MP
struct SpungeMpSetOptMsg {
    void *sock;
    FILLP_INT level;
    FILLP_INT optName;
    FILLP_CONST void *optVal;
    socklen_t optLen;
};

struct SpungeMpExtraLinkInfoMsg {
    void *sock;
    FILLP_CONST FillpSockMpExtraLinkInfo *extraLink;
};

struct SpungeMpRegEncCbMsg {
    void *sock;
    FILLP_CONST FillpSockMpRegEncCb *cb;
};
#endif /* FILLP_SUPPORT_MP */

struct SpungeMultiLayerParamMsg {
    void *sock;
    FILLP_CONST FtMultiLayerParams *para;
};

struct SpungeFrameCacheThresholdMsg {
    void *sock;
    FILLP_INT threshold;
};

struct SpungeSocketEvtCbMsg {
    void *sock;
    FillpEvtCbkFunc cb;
};

struct SpungeSocketMainOnlyEvtCbMsg {
    void *sock;
    FillpErrorType err;
    FillpEvtCbkFunc cb;
};

struct SpungeEvtInfoMsg {
    void *sock;
    FtEventCbkInfo *info;
};

struct SpungeHiEventCbMsg {
    void *softObj;
    FillpDfxEventCb cb;
};

struct SpungeMsg {
    void *value;
    int msgType;
    FILLP_BOOL block;
    SYS_ARCH_SEM syncSem;
};

/* If you want to add/del some message type here, please check the macro MAX_SPUNGE_TYPE_NUM in sockets.h */
enum SpungeMsgType {
    MSG_TYPE_ALLOC_SOCK,
    MSG_TYPE_FREE_SOCK_EAGAIN, /* free sock failed before, now try again */
    MSG_TYPE_DO_LISTEN,
    MSG_TYPE_DO_CONNECT,
    MSG_TYPE_DO_BIND,
    MSG_TYPE_NETCONN_ACCPETED,
    MSG_TYPE_DO_CLOSE,
    MSG_TYPE_DO_SHUTDOWN,
    MSG_TYPE_SET_SEND_BUF,
    MSG_TYPE_SET_RECV_BUF,
    MSG_TYPE_SET_NACK_DELAY,
#ifdef FILLP_SUPPORT_CQE
    MSG_TYPE_ENABLE_CQE,
    MSG_TYPE_SET_CQE_PARAMS,
#endif
#ifdef FILLP_SUPPORT_BW_DET
    MSG_TYPE_ENABLE_BW_DET,
    MSG_TYPE_SET_BW_DET_PARAMS,
#endif
    MSG_TYPE_REG_EVT_CB,
    MSG_TYPE_UNREG_EVT_CB,
#ifdef FILLP_ASSIST_THREAD
    MSG_TYPE_REG_MAIN_ONLY_EVT_CB,
    MSG_TYPE_UNREG_MAIN_ONLY_EVT_CB,
#endif
    MSG_TYPE_GET_EVENT_INFO,
    MSG_TYPE_SET_KEEP_ALIVE,
#ifdef FILLP_SUPPORT_MP
    MSG_TYPE_MP_OPT_SET,
    MSG_TYPE_MP_MSG,
    MSG_TYPE_MP_EXTRA_LINK,
    MSG_TYPE_MP_REG_ENCRYPT_CB,
#endif
    MSG_TYPE_SET_MULTILAYER_PARAM,
    MSG_TYPE_SET_FRAME_CACHED,
    MSG_TYPE_SET_HIEVENT_CB,
    MSG_TYPE_END
};

FillpErrorType SpungePostMsg(struct SpungeInstance *inst, void *value, FILLP_INT type, FILLP_BOOL block);

typedef void (*spungeMsgHandler)(void *value, struct SpungeInstance *inst);
extern spungeMsgHandler g_msgHandler[MSG_TYPE_END];

void *SpungeMsgCreatePool(int initSize, int maxSize);
void SpungeMsgPoolDestroy(DympoolType *msgPool);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* SPUNGE_MESSAGE_H */
