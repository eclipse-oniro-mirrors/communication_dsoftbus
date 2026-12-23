/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_MP_ADAPTER_H
#define FILLP_MP_ADAPTER_H

#include "hlist.h"
#include "skiplist.h"
#include "fillpinc.h"
#include "timing_wheel.h"
#ifdef FILLP_SUPPORT_MP
#include "mp.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef FILLP_SUPPORT_MP

#define FILLP_RECV_HASH_TYPE_PCB  0x01
#define FILLP_RECV_HASH_TYPE_FLOW 0x02

struct FillpPcb;
struct FillpPcbItem;
struct SockOsSocket;
struct SpungeInstance;

struct SpungeRecvHashNode {
    struct HlistNode hashNode;
    FILLP_INT type;
};

static __inline struct SpungeRecvHashNode *SpungeRecvHashNodeEntry(struct HlistNode *node)
{
    return (struct SpungeRecvHashNode *)((char *)(node) -
        (uintptr_t)(&(((struct SpungeRecvHashNode *)0)->hashNode)));
}

struct SpungeSubFlow {
    struct HlistNode listNode;
    struct SpungeRecvHashNode hashNode;
    struct SpungeMpPcb *mpPcb;
    struct SockOsSocket *osSock;
    struct sockaddr_in6 localAddr;
    struct sockaddr_in6 remoteAddr;
    FILLP_INT localPort;
    FILLP_UINT16 addrType;
    FILLP_UINT16 addrLen;
    FILLP_INT flowId;
    FILLP_BOOL inited;
    FILLP_BOOL sendmsgEio;
    struct FillpTimingWheelTimerNode destroyTimer;
};

struct SpungeMpPcb {
    struct FillpPcb *pcb;
    struct Hlist flowList;
    FILLP_BOOL inited;
    FILLP_BOOL enable;
    FILLP_BOOL qosStarted;
    FILLP_INT chnId;
    struct SpungeSubFlow masterFlow;

    FILLP_LLONG frameTxTs;
    FillpSockMpRegEncCb cb;
};

static __inline struct SpungeSubFlow *SpungeSubFlowListNodeEntry(struct HlistNode *node)
{
    return (struct SpungeSubFlow *)((char *)(node) - (uintptr_t)(&(((struct SpungeSubFlow *)0)->listNode)));
}

static __inline struct SpungeSubFlow *SpungeSubFlowHashNodeEntry(struct SpungeRecvHashNode *node)
{
    return (struct SpungeSubFlow *)((char *)(node) - (uintptr_t)(&(((struct SpungeSubFlow *)0)->hashNode)));
}

void FillpMpAptCtrlRecv(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct SpungeSubFlow *subflow,
    FILLP_CHAR *buf, FILLP_UINT16 len);
FILLP_INT FillpMpSetSockOpt(struct SpungeMpPcb *mpPcb, FILLP_INT level, FILLP_INT optName,
    FILLP_CONST void *optVal, socklen_t optLen);
FILLP_INT FillpMpAptSubFlowDataRecv(FILLP_CONST struct SpungeSubFlow *subflow,  struct FillpPcbItem *item,
    FILLP_UINT8 *option, FILLP_UINT8 optLen);
FILLP_INT FillpMpAptDataRecv(struct SpungeMpPcb *mpPcb, struct FillpPcbItem *item);

void FillpMpInitSockSchedName(struct FtSocket *sock);
void FillpMpOptSetItem(FILLP_CONST struct FtSocket *sock, struct FillpPcbItem *item);
FILLP_UINT16 FillpMpBuildOption(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT8 *option);
FILLP_INT FillpMpAptDataSend(struct SpungeMpPcb *mpPcb, const struct iovec *sendIov, size_t iovCount);

FILLP_INT FillpMpAptInit(struct FillpPcb *pcb, FILLP_CONST struct MpCapability *cap);
FILLP_INT FillpMpAptDeinit(struct SpungeMpPcb *mpPcb);
FILLP_INT FillpMpInit(struct SpungeInstance *inst);
void FillpMpDeinit(struct SpungeInstance *inst);

void FillpMpSetLogLevel(FILLP_UINT8 level);
void FillpMpSetLogCallback(FILLP_CONST FillpLmCallbackFunc *lmFuncCallback);

FILLP_BOOL FillpMpIsEnabled(FILLP_CONST struct FillpPcb *pcb);
FILLP_LLONG FillpMpGetExpireInterval(FILLP_CONST struct SpungeInstance *inst);
void FillpMpTimeout(FILLP_CONST struct SpungeInstance *inst);
void FillpMpHandleMsg(FILLP_CONST struct SpungeInstance *inst, void *data);
void FillpMpHandleRegEncCb(FILLP_CONST struct SpungeInstance *inst, void *data);
FILLP_INT FillpMpHandleExtraLinkMsg(struct FillpPcb *pcb, FILLP_CONST FillpSockMpExtraLinkInfo *extraLink);
void FillpMpIoRead(FILLP_CONST struct SpungeInstance *inst);
void FillpMpUpdateRtt(const struct FillpPcb *pcb, uint32_t rtt, uint32_t sendTs);
void FillpMpNotifyPacketTx(const struct SpungeMpPcb *mpPcb);
void FillpMpStartRttDetection(struct FillpPcb *pcb, FILLP_INT frameType);

FILLP_INT FillpMpDecodePeerMpCapability(FILLP_CONST struct FillpPcb *pcb,
    FILLP_CONST FILLP_UCHAR *buf, FILLP_INT bufLen, struct MpCapability *cap);
FILLP_UINT16 FillpMpEncodeCapability(FILLP_CONST struct FillpPcb *pcb, FILLP_UCHAR *buf, FILLP_INT bufLen,
    const struct MpCapability *cap);

void FillpMpNotifyFrameTxStart(struct FillpPcb *pcb, FILLP_UINT16 seq);
void FillpMpNotifyFrameRxInterval(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT32 interval);
void FillpMpNotifyFrameRxInfo(struct FillpPcb *pcb, FILLP_UINT16 seq, FILLP_UINT32 gain, FILLP_UINT32 recvCost);
void FillpMpNotifyBwDecrease(FILLP_CONST struct FillpPcb *pcb);

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
FILLP_BOOL FillpMpGetFrameTxRealTimeSwitch(void);
#endif

void FillpMpCheckAndHandleFdErrorEvent(struct FillpPcb *pcb, FILLP_CONST struct SockOsSocket *osSock);

#else
struct SpungeSubFlow {
    FILLP_INT rsv[0]; /* useless member, advoid compile error */
};
#endif

#ifdef __cplusplus
}
#endif

#endif /* FILLP_MP_ADAPTER_H */

