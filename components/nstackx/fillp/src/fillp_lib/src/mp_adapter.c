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

#include "mp_adapter.h"
#include "spunge.h"
#include "fillp_pcb.h"
#include "fillp_common.h"
#include "net.h"
#include "check_gso_support.h"
#include "fillp_output.h"
#include "fillp_frame.h"
#include "fillp_bw_det.h"

#ifdef FILLP_ASSIST_THREAD
#include "spunge_assist_msg_box.h"
#endif

#ifdef FILLP_LINUX
#include <netinet/udp.h>
#endif

#ifdef FILLP_SUPPORT_MP

#include "mp.h"

#ifndef FILLP_LINUX
#error "now the mp feature just be supported in linux."
#endif

#ifndef FILLP_SUPPORT_GSO
#error "the mp feature uses the gso."
#endif

#define FILLP_MP_MSG_POOL_INIT_SIZE 10
#define FILLP_MP_MSG_POOL_MAX_SIZE 20

struct FillpMpMsg {
    FILLP_UINT32 msgType;
    FILLP_UCHAR *data;
    size_t dataLen;
};

#define FILLP_MP_APT_FLOW_DESTROY_TIMEOUT (10 * 1000) /* ms */

static struct MpConfig g_mpConfig;
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
static MpDcConfig g_mpConfigFromDc;
#endif

static void FillpMpAptFlowDeinit(void *flowSock);
static void FillpMpFlowDestroyTimerInit(struct SpungeSubFlow *flow);
static int FillpMpAptPostMsg(void *appInst, FILLP_UINT32 type,
    const void *data, size_t dataLen, bool execOnMainThread);

FILLP_INT FillpMpSetSockOpt(struct SpungeMpPcb *mpPcb, FILLP_INT level, FILLP_INT optName,
    FILLP_CONST void *optVal, socklen_t optLen)
{
    FILLP_INT err;
    FILLP_BOOL success = FILLP_TRUE;
    struct HlistNode *node = FILLP_NULL_PTR;
    if ((mpPcb == FILLP_NULL_PTR) || (mpPcb->inited != FILLP_TRUE)) {
        return ERR_PARAM;
    }

    if (mpPcb->masterFlow.osSock->portBindable != FILLP_TRUE) {
        return ERR_OK;
    }

    node = HLIST_FIRST(&mpPcb->flowList);
    while (node != FILLP_NULL_PTR) {
        struct SpungeSubFlow *flow = SpungeSubFlowListNodeEntry(node);
        node = node->next;
        if (flow == &mpPcb->masterFlow) {
            continue;
        }

        if (!OS_SOCK_OPS_FUNC_VALID(flow->osSock, setsockopt)) {
            continue;
        }

        err = flow->osSock->ioSock->ops->setsockopt(flow->osSock->ioSock, level, optName, optVal, optLen);
        if (err != ERR_OK) {
            success = FILLP_FALSE;
        }
    }

    if (success != FILLP_TRUE) {
        return ERR_FAILURE;
    }

    return ERR_OK;
}

FILLP_INT FillpMpAptSubFlowDataRecv(FILLP_CONST struct SpungeSubFlow *subflow,  struct FillpPcbItem *item,
    FILLP_UINT8 *option, FILLP_UINT8 optLen)
{
    if (subflow == FILLP_NULL_PTR) {
        struct FillpPcb *pcb = (struct FillpPcb *)item->fpcb;
        if (pcb->mpPcb == FILLP_NULL_PTR) {
            return ERR_OK;
        }

        subflow = &pcb->mpPcb->masterFlow;
    }

    item->subflowIndex = subflow->flowId;
    item->mpHeader = option;
    item->mpHeaderLen = optLen;

    UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_PKT_SUBFLOW);
    return ERR_OK;
}

static inline void *FillpMpAptGetMp(FILLP_CONST struct FillpPcb *pcb)
{
    return pcb->pcbInst->mp;
}

void FillpMpAptCtrlRecv(FILLP_CONST struct FillpPcb *pcb, FILLP_CONST struct SpungeSubFlow *subflow,
    FILLP_CHAR *buf, FILLP_UINT16 len)
{
    int ret;
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;
    void *mp = FillpMpAptGetMp(pcb);

    if ((pcb->mpPcb == FILLP_NULL_PTR) || (pcb->mpPcb->inited == FILLP_FALSE)) {
        return;
    }

    mpPcb = pcb->mpPcb;
    if (subflow == FILLP_NULL_PTR) {
        subflow = &mpPcb->masterFlow;
    }

    ret = MpCtrlRecv(mp, mpPcb->chnId, subflow->flowId, buf, len);
    if (ret != 0) {
        FILLP_LOGERR("receive mp control msg failed.");
    }
}

FILLP_INT FillpMpAptDataRecv(struct SpungeMpPcb *mpPcb, struct FillpPcbItem *item)
{
    int ret;
    struct iovec data;
    struct iovec hdr;
    void *mp = FillpMpAptGetMp(mpPcb->pcb);

    if ((FILLP_INT)item->dataLen + (FILLP_INT)item->dataOptLen != item->buf.len) {
        return ERR_FAILURE;
    }

    data.iov_base = item;
    data.iov_len = (size_t)item->buf.len;

    hdr.iov_base = item->mpHeader;
    hdr.iov_len = item->mpHeaderLen;
    item->fromMasterFlow = (item->subflowIndex == mpPcb->masterFlow.flowId);

    ret = MpRecv(mp, mpPcb->chnId, item->subflowIndex, &data, &hdr);
    if (ret != 0) {
        return ERR_FAILURE;
    }

    return ERR_OK;
}

void FillpMpInitSockSchedName(struct FtSocket *sock)
{
    FILLP_CONST char *defaultSched = MP_SCHED_CONTRIB;
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    defaultSched = g_mpConfigFromDc.defaultSched;
#endif
    (void)strncpy_s(sock->schedName, MP_SCHED_NAME_MAX, defaultSched, MP_SCHED_NAME_MAX - 1);
    FILLP_LOGINF("set default scheduler to %s", sock->schedName);
}

void FillpMpOptSetItem(FILLP_CONST struct FtSocket *sock, struct FillpPcbItem *item)
{
    if (!UTILS_FLAGS_CHECK(sock->dataOptionFlag, FILLP_OPT_FLAG_MP) || sock->mpOptionLen == 0) {
        return;
    }

    UTILS_FLAGS_SET(item->dataOptFlag, FILLP_OPT_FLAG_MP);
    item->dataOptLen += FILLP_DATA_OPT_HLEN + sock->mpOptionLen;
    UTILS_FLAGS_SET(item->flags, FILLP_ITEM_FLAGS_PKT_SUBFLOW);
}

FILLP_UINT16 FillpMpBuildOption(FILLP_CONST struct FillpPcb *pcb, FILLP_UINT8 *option)
{
    struct iovec hdr;
    FillpDataOption *dataOpt = FILLP_NULL_PTR;
    void *mpInst = FillpMpAptGetMp(pcb);
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);

    dataOpt = (FillpDataOption *)option;
    dataOpt->type = FILLP_OPT_MP;
    dataOpt->len = (FILLP_UINT8)sock->mpOptionLen;

    hdr.iov_base = &dataOpt->value[0];
    hdr.iov_len = (size_t)sock->mpOptionLen;
    (void)MpFillHeader(mpInst, pcb->mpPcb->chnId, &hdr);
    return (FILLP_UINT16)(FILLP_DATA_OPT_HLEN + sock->mpOptionLen);
}

static void FillpMpAptFlowDataCmsg(struct msghdr *mh, FILLP_CHAR *control, size_t clen, size_t iovCount)
{
    struct cmsghdr *cm = FILLP_NULL_PTR;
    FILLP_UINT16 *valp = FILLP_NULL_PTR;

    /* if there is only one buffer, it is no need use the GSO feature. */
    if (iovCount == 1) {
        mh->msg_control = FILLP_NULL_PTR;
        mh->msg_controllen = 0;
        return;
    }

    mh->msg_control = control;
    mh->msg_controllen = clen;

    cm = CMSG_FIRSTHDR(mh);
    cm->cmsg_level = SOL_UDP;
    cm->cmsg_type = UDP_SEGMENT;
    cm->cmsg_len = CMSG_LEN(sizeof(FILLP_UINT16));
    valp = (FILLP_UINT16 *)(void *)CMSG_DATA(cm);
    *valp = CFG_MSS;
}

static int FillpMpAptFlowGetFd(struct SpungeSubFlow *flow)
{
    SysIoUdpSock *udpSock = FILLP_NULL_PTR;
    struct SockOsSocket *osSock = flow->osSock;

    udpSock = (SysIoUdpSock *)osSock->ioSock;

    return udpSock->udpSock;
}

static ssize_t FillpMpAptFlowDataEachSend(struct SpungeSubFlow *flow,
    const struct iovec *sendIov, size_t iovCount, int flags)
{
    FILLP_INT ret;
    ssize_t total = 0;
    FILLP_BOOL sendFail = FILLP_FALSE;
    struct SockOsSocket *osSock = flow->osSock;

    if (!OS_SOCK_OPS_FUNC_VALID(osSock, send)) {
        return -1;
    }

    size_t i;
    for (i = 0; i < iovCount; i++) {
        ret = (FILLP_INT)osSock->ioSock->ops->send(osSock->ioSock, sendIov[i].iov_base, sendIov[i].iov_len,
            (struct sockaddr *)&flow->remoteAddr, flow->addrLen);
        if (ret != (int)sendIov[i].iov_len) {
            sendFail = FILLP_TRUE;
        } else {
            total += ret;
        }
    }

    if (sendFail == FILLP_TRUE) {
        return -1;
    }

    FILLP_UNUSED_PARA(flags);

    return total;
}

static ssize_t FillpMpAptFlowDataSendmsg(void *subflow, const struct iovec *sendIov, int iovCount,
    int flags)
{
    ssize_t ret;
    int fd;
    struct msghdr mh;
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    FILLP_CHAR control[CMSG_SPACE(sizeof(FILLP_UINT16))] = {0};

    if ((iovCount == 0) || (subflow == FILLP_NULL_PTR) || (sendIov == FILLP_NULL_PTR)) {
        return -1;
    }

    flow = (struct SpungeSubFlow *)subflow;
    if (flow->sendmsgEio == FILLP_TRUE) {
        return FillpMpAptFlowDataEachSend(flow, sendIov, iovCount, flags);
    }

    fd = FillpMpAptFlowGetFd(flow);
    mh.msg_name = (struct sockaddr *)&flow->remoteAddr;
    mh.msg_namelen = flow->addrLen;
    mh.msg_iov = (struct iovec *)sendIov;
    mh.msg_iovlen = iovCount;
    mh.msg_flags = 0;
    FillpMpAptFlowDataCmsg(&mh, control, sizeof(control), iovCount);

    ret = sendmsg(fd, &mh, flags);
    if ((ret == -1) && (errno == EIO)) {
        ret = FillpMpAptFlowDataEachSend(flow, sendIov, iovCount, flags);
        FILLP_LOGERR("fallback to send, ret %d", ret);
        flow->sendmsgEio = FILLP_TRUE;
    }

    FILLP_LOGDBG("gso send %d pkt", iovCount);

    return ret;
}

static ssize_t FillpMpAptFlowDataSend(void *subflow, const void *buf, size_t len, int flags)
{
    struct SockOsSocket *osSock = FILLP_NULL_PTR;
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;

    if (subflow == FILLP_NULL_PTR) {
        return -1;
    }

    flow = (struct SpungeSubFlow *)subflow;
    osSock = flow->osSock;

    if (!OS_SOCK_OPS_FUNC_VALID(osSock, send)) {
        return -1;
    }

    FILLP_UNUSED_PARA(flags);

    return osSock->ioSock->ops->send(osSock->ioSock, (const char *)buf, len,
                                     (struct sockaddr *)&flow->remoteAddr, flow->addrLen);
}

FILLP_INT FillpMpAptDataSend(struct SpungeMpPcb *mpPcb, const struct iovec *sendIov, size_t iovCount)
{
    if (iovCount == 0) {
        return 0;
    }
    return MpSend(FillpMpAptGetMp(mpPcb->pcb), mpPcb->chnId, sendIov, iovCount);
}

static FILLP_INT FillpMpAptEnable(struct SpungeSubFlow *flow)
{
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;

    if (flow->inited != FILLP_TRUE) {
        return FILLP_EINVAL;
    }

    mpPcb = flow->mpPcb;
    if (mpPcb->enable == FILLP_TRUE || flow == &mpPcb->masterFlow) {
        return ERR_OK;
    }

    struct FtSocket *sock = FILLP_GET_SOCKET(mpPcb->pcb);
    sock->mpOptionLen = MpHeaderLenGet();
    if (SockUpdatePktDataOpt(sock, FILLP_OPT_FLAG_MP, 0) != ERR_OK) {
        sock->mpOptionLen = 0;
        return FILLP_EINVAL;
    }

    mpPcb->enable = FILLP_TRUE;
    FILLP_LOGINF("mp enabled.");
    return ERR_OK;
}

static FILLP_INT FillpMpAptDisable(struct SpungeSubFlow *flow)
{
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;

    if (flow->inited != FILLP_TRUE) {
        return ERR_OK;
    }

    mpPcb = flow->mpPcb;
    if (mpPcb->enable == FILLP_FALSE) {
        return ERR_OK;
    }

    if (SockUpdatePktDataOpt(FILLP_GET_SOCKET(mpPcb->pcb), 0, FILLP_OPT_FLAG_MP) != ERR_OK) {
        return FILLP_EINVAL;
    }

    mpPcb->enable = FILLP_FALSE;
    FILLP_LOGINF("mp disabled.");
    return ERR_OK;
}

static FILLP_INT FillpMpAptMasterFlowInit(struct FillpPcb *pcb, struct SpungeMpPcb *mpPcb)
{
    struct MpSockPara para;
    void *mpInst = FillpMpAptGetMp(pcb);
    struct SpungeSubFlow *flow = &mpPcb->masterFlow;
    struct SpungePcb *spcb = (struct SpungePcb *)pcb->spcb;
    struct SockOsSocket *osSock = NETCONN_GET_OSSOCK(FILLP_GET_CONN(pcb), SPUNGE_GET_CUR_INSTANCE()->instIndex);

    if (flow->inited == FILLP_TRUE) {
        return 0;
    }

    (void)memset_s(flow, sizeof(struct SpungeSubFlow), 0, sizeof(struct SpungeSubFlow));
    HLIST_INIT_NODE(&(flow->hashNode.hashNode));
    flow->hashNode.type = FILLP_RECV_HASH_TYPE_FLOW;
    flow->mpPcb = mpPcb;
    flow->sendmsgEio = FILLP_FALSE;
    flow->localAddr = spcb->localAddr;
    flow->remoteAddr = spcb->remoteAddr;
    flow->localPort = spcb->localPort;
    flow->addrType = spcb->addrType;
    flow->addrLen = spcb->addrLen;
    flow->osSock = osSock;
    osSock->reference++;

    (void)memset_s(&para, sizeof(para), 0, sizeof(para));
    para.sock = flow;
    para.link.type = MP_LINK_TYPE_IP;
    para.link.ip.local = flow->localAddr;
    para.link.ip.remote = flow->remoteAddr;

    flow->flowId = MpAddFlow(mpInst, mpPcb->chnId, &para);
    if (flow->flowId == -1) {
        FILLP_LOGINF("add flow failed");
        NetconnFreeOsSocket(flow->osSock, SPUNGE_GET_CUR_INSTANCE());
        return -1;
    }

    FILLP_LOGINF("add flow success, flowid : %d", flow->flowId);
    FillpMpFlowDestroyTimerInit(flow);
    flow->inited = FILLP_TRUE;
    return 0;
}

static void FillpMpAptMasterFlowDeinit(struct SpungeMpPcb *mpPcb)
{
    struct FillpPcb *pcb = mpPcb->pcb;
    void *mpInst = FillpMpAptGetMp(pcb);
    struct SpungeSubFlow *flow = &mpPcb->masterFlow;

    if (flow->inited != FILLP_TRUE) {
        return;
    }

    MpDelFlow(mpInst, mpPcb->chnId, flow->flowId);
    NetconnFreeOsSocket(flow->osSock, SPUNGE_GET_CUR_INSTANCE());
    flow->inited = FILLP_FALSE;
}

FILLP_INT FillpMpAptInit(struct FillpPcb *pcb, FILLP_CONST struct MpCapability *cap)
{
    int chnid;
    FILLP_INT ret;
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;

    if (UTILS_ADDR_IS_ANY((struct sockaddr *)(&((struct SpungePcb *)pcb->spcb)->localAddr)) ||
        UTILS_ADDR_IS_ANY((struct sockaddr *)(&((struct SpungePcb *)pcb->spcb)->remoteAddr))) {
        return -1;
    }

    if (pcb->mpPcb != FILLP_NULL_PTR) {
        return 0;
    }

    mpPcb = (struct SpungeMpPcb *)SpungeAlloc(1, sizeof(struct SpungeMpPcb), SPUNGE_ALLOC_TYPE_CALLOC);
    if (mpPcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("mp struct alloc fails.");
        return -1;
    }

    struct MpChannelConfig config = { cap->sched, MP_DEFAULT_REORDER_TIMEOUT };
    void *mpInst = FillpMpAptGetMp(pcb);
    chnid = MpCreateChannel(mpInst, &config);
    if (chnid == -1) {
        FILLP_LOGERR("channel create fail.");
        SpungeFree(mpPcb, SPUNGE_ALLOC_TYPE_CALLOC);
        return -1;
    }
    FILLP_LOGINF("create channel success, channel id: %d", chnid);

    mpPcb->chnId = chnid;
    ret = FillpMpAptMasterFlowInit(pcb, mpPcb);
    if (ret != 0) {
        FILLP_LOGERR("master flow create fail.");
        MpDestroyChannel(mpInst, chnid);
        SpungeFree(mpPcb, SPUNGE_ALLOC_TYPE_CALLOC);
        return -1;
    }

    HLIST_INIT(&mpPcb->flowList);
    pcb->mpPcb = mpPcb;
    mpPcb->pcb = pcb;
    mpPcb->inited = FILLP_TRUE;
    mpPcb->enable = FILLP_FALSE;
    return 0;
}

static void FillpMpAptAllSubflowDeinit(struct SpungeMpPcb *mpPcb)
{
    struct HlistNode *node = HLIST_FIRST(&mpPcb->flowList);
    while (node != FILLP_NULL_PTR) {
        struct SpungeSubFlow *flow = SpungeSubFlowListNodeEntry(node);
        node = node->next;
        if (flow == &mpPcb->masterFlow) {
            continue;
        }
        FillpMpAptFlowDeinit(flow);
    }
}

FILLP_INT FillpMpAptDeinit(struct SpungeMpPcb *mpPcb)
{
    FILLP_INT ret;
    void *mpInst = FILLP_NULL_PTR;
    struct FillpPcb *pcb = FILLP_NULL_PTR;

    if ((mpPcb == FILLP_NULL_PTR) || (mpPcb->pcb == FILLP_NULL_PTR) || (mpPcb->inited != FILLP_TRUE)) {
        return 0;
    }

    pcb = mpPcb->pcb;
    mpInst = FillpMpAptGetMp(pcb);
    if (mpInst == FILLP_NULL_PTR) {
        return -1;
    }

    ret = FillpMpAptDisable(&mpPcb->masterFlow);
    if (ret != ERR_OK) {
        return -1;
    }

    FillpMpAptAllSubflowDeinit(mpPcb);
    FillpMpAptMasterFlowDeinit(mpPcb);
    MpDestroyChannel(mpInst, mpPcb->chnId);
    SpungeFree(mpPcb, SPUNGE_ALLOC_TYPE_CALLOC);
    pcb->mpPcb = FILLP_NULL_PTR;
    return 0;
}

static void FillpMpFlowDestroyTimerInit(struct SpungeSubFlow *flow)
{
    FILLP_TIMING_WHEEL_INIT_NODE(&flow->destroyTimer);
    flow->destroyTimer.cbNode.cb = FillpMpAptFlowDeinit;
    flow->destroyTimer.cbNode.arg = (void *)flow;
}

static void FillpMpFlowEnableDestroyTimer(struct SpungeSubFlow *flow)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&flow->destroyTimer)) {
        return;
    }

    FillpTimingWheelAddTimer(&((struct SpungeInstance *)flow->mpPcb->pcb->pcbInst)->timingWheel,
        FILLP_MP_APT_FLOW_DESTROY_TIMEOUT, &flow->destroyTimer);

    FILLP_LOGDBG("enable the destroy timer");
}

static void FillpMpFlowDisableDestroyTimer(struct SpungeSubFlow *flow)
{
    if (FILLP_TIMING_WHEEL_IS_NODE_ENABLED(&flow->destroyTimer)) {
        FillpTimingWheelDelTimer(&((struct SpungeInstance *)flow->mpPcb->pcb->pcbInst)->timingWheel,
            &flow->destroyTimer);
    }
}

static int FillpMpAptSubflowInit(struct SpungeSubFlow *flow, FILLP_INT newFlowId, const struct LinkInfo *link)
{
    struct SpungeMpPcb *mpPcb = flow->mpPcb;
    struct SpungeSubFlow *mflow = &mpPcb->masterFlow;
    struct SockOsSocket *osSock = flow->osSock;

    HLIST_INIT_NODE(&(flow->hashNode.hashNode));
    flow->hashNode.type = FILLP_RECV_HASH_TYPE_FLOW;
    flow->mpPcb = mpPcb;
    flow->sendmsgEio = FILLP_FALSE;
    flow->localAddr = link->ip.local;
    flow->remoteAddr = link->ip.remote;
    flow->localPort = mflow->localPort;
    flow->addrType = mflow->addrType;
    flow->addrLen = mflow->addrLen;
    flow->flowId = newFlowId;

    if (!OS_SOCK_OPS_FUNC_VALID(osSock, connect) ||
        osSock->ioSock->ops->connect(osSock->ioSock, &flow->hashNode) != ERR_OK) {
        return -1;
    }

    FillpMpFlowDestroyTimerInit(flow);
    HlistAddTail(&mpPcb->flowList, &flow->listNode);
    flow->inited = FILLP_TRUE;
    return 0;
}

static struct SockOsSocket *FillpMpFlowOsSockNew(struct SpungeMpPcb *mpPcb,
    const struct LinkInfo *link)
{
    struct FtNetconn *conn = FILLP_GET_CONN(mpPcb->pcb);
    struct FtSocket *sock = FILLP_GET_SOCKET(mpPcb->pcb);
    struct SockOsSocket *osSock = SpungeAllocSystemSocket(conn->domain, conn->type, conn->protocol);
    if (osSock == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }

    osSock->reference++;
    if (!OS_SOCK_OPS_FUNC_VALID(osSock, bind) ||
        osSock->ioSock->ops->bind((void *)osSock->ioSock, (void *)mpPcb->pcb,
            (FILLP_SOCKADDR *)&link->ip.local, mpPcb->masterFlow.addrLen) != ERR_OK) {
        NetconnFreeOsSocket(osSock, SPUNGE_GET_CUR_INSTANCE());
        return FILLP_NULL_PTR;
    }

    if (!OS_SOCK_OPS_FUNC_VALID(osSock, setsockopt) || (sock->sockOptLevel == 0) || (sock->sockOptName == 0) ||
        (sock->tos == 0)) {
        return osSock;
    }

    if (osSock->ioSock->ops->setsockopt((void *)osSock->ioSock, sock->sockOptLevel, sock->sockOptName,
        &sock->tos, sizeof(int)) != ERR_OK) {
        NetconnFreeOsSocket(osSock, SPUNGE_GET_CUR_INSTANCE());
        return FILLP_NULL_PTR;
    }

    return osSock;
}

static void *FillpMpAptCreateSubflow(void *chanSock, FILLP_INT newFlowId, const struct LinkInfo *link)
{
    int err;
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    struct SpungeSubFlow *mFlow = FILLP_NULL_PTR;
    struct SockOsSocket *osSock = FILLP_NULL_PTR;

    if ((chanSock == FILLP_NULL_PTR) || (link == FILLP_NULL_PTR) ||
        (link->type != MP_LINK_TYPE_IP) || newFlowId < 0) {
        return FILLP_NULL_PTR;
    }

    mFlow = (struct SpungeSubFlow *)chanSock;
    mpPcb = mFlow->mpPcb;

    if ((((struct sockaddr *)&mFlow->localAddr)->sa_family != ((struct sockaddr *)&link->ip.local)->sa_family) ||
        (mFlow->inited != FILLP_TRUE)) {
        return FILLP_NULL_PTR;
    }

    flow = (struct SpungeSubFlow *)SpungeAlloc(1, sizeof(struct SpungeSubFlow), SPUNGE_ALLOC_TYPE_CALLOC);
    if (flow == FILLP_NULL_PTR) {
        FILLP_LOGERR("flow create fail.");
        return FILLP_NULL_PTR;
    }

    if (mFlow->osSock->portBindable != FILLP_TRUE) {
        osSock = mFlow->osSock;
        osSock->reference++;
    } else {
        osSock = FillpMpFlowOsSockNew(mpPcb, link);
        if (osSock == FILLP_NULL_PTR) {
            SpungeFree(flow, SPUNGE_ALLOC_TYPE_CALLOC);
            return FILLP_NULL_PTR;
        }
    }

    flow->osSock = osSock;
    flow->mpPcb = mpPcb;

    err = FillpMpAptSubflowInit(flow, newFlowId, link);
    if (err != ERR_OK) {
        SpungeFree(flow, SPUNGE_ALLOC_TYPE_CALLOC);
        NetconnFreeOsSocket(osSock, SPUNGE_GET_CUR_INSTANCE());
        return FILLP_NULL_PTR;
    }

    return flow;
}

static void FillpMpAptFlowDeinit(void *flowSock)
{
    struct SpungeMpPcb *mpPcb = FILLP_NULL_PTR;
    struct SpungeSubFlow *flow = (struct SpungeSubFlow *)flowSock;
    struct SockOsSocket *osSock = FILLP_NULL_PTR;
    void *mpInst = FILLP_NULL_PTR;

    if ((flowSock == FILLP_NULL_PTR) || (flow->inited != FILLP_TRUE)) {
        return;
    }

    FillpMpFlowDisableDestroyTimer(flow);

    mpPcb = flow->mpPcb;
    osSock = flow->osSock;
    mpInst = FillpMpAptGetMp(mpPcb->pcb);

    if (flow == &mpPcb->masterFlow) {
        FillpMpAptMasterFlowDeinit(mpPcb);
        return;
    }

    if (OS_SOCK_OPS_FUNC_VALID(osSock, removePcb)) {
        osSock->ioSock->ops->removePcb(osSock->ioSock, &flow->hashNode);
    }
    NetconnFreeOsSocket(flow->osSock, SPUNGE_GET_CUR_INSTANCE());
    HlistDelete(&mpPcb->flowList, &flow->listNode);
    if (flow->flowId != -1) {
        MpDelFlow(mpInst, mpPcb->chnId, flow->flowId);
    }

    if (mpPcb->flowList.size == 0) {
        FILLP_LOGINF("all sub flow is freed, now disable mp header");
        FillpMpAptDisable(flow);
    }

    SpungeFree(flow, SPUNGE_ALLOC_TYPE_CALLOC);
}

static void FillpMpHandlerQosState(struct SpungeSubFlow *flow, const void *detail, size_t len)
{
    if (detail == NULL || len < sizeof(struct QosInfo)) {
        FILLP_LOGERR("invalid argument, len: %zu", len);
        return;
    }

    FILLP_CONST struct QosInfo *qosInfo = (FILLP_CONST struct QosInfo *)detail;
    struct FtSocket *sock = FILLP_GET_SOCKET(flow->mpPcb->pcb);

    FtEventCbkInfo event;
    event.evt = FT_EVT_QOS_STATE;
    event.info.qosInfo.qosState = (FILLP_INT)qosInfo->qosState;
    event.info.qosInfo.meanRtt = (FILLP_INT)qosInfo->srtt;
    event.info.qosInfo.bwStat = FT_BW_STAT_REMAIN;
#ifdef FILLP_SUPPORT_BW_DET
    if (sock->skBwDet != NULL && sock->skBwDet->type == FILLP_BW_DET_TX_ENABLE) {
        event.info.qosInfo.bwStat = sock->skBwDet->info.bwStat;
    }
#endif

    SockEventSend(sock, &event);
}

static void FillpMpHandlerDfxStats(struct SpungeSubFlow *flow, const void *detail, size_t len)
{
    if (detail == NULL || len < sizeof(struct MpDfxStats)) {
        FILLP_LOGERR("invalid argument, len: %zu", len);
        return;
    }

    const struct MpDfxStats *dfx = (const struct MpDfxStats *)detail;

    FtEventCbkInfo event;
    event.evt = FT_EVT_MP_DFX;
    event.info.mpDfxInfo.mpRatio = dfx->mpRatio;
    event.info.mpDfxInfo.averageFrameDelayDecreased = dfx->averageFrameDelayDecreased;

    if (strcpy_s(event.info.mpDfxInfo.subPathRatio, FILLP_MP_DFX_STR_LEN, dfx->subPathRatio) != EOK) {
        FILLP_LOGERR("copy subPathRatio failed");
        return;
    }

    if (strcpy_s(event.info.mpDfxInfo.mpStatus, FILLP_MP_DFX_STR_LEN, dfx->mpStatus) != EOK) {
        FILLP_LOGERR("copy mpStats failed");
        return;
    }

    if (strcpy_s(event.info.mpDfxInfo.errorInfo, FILLP_MP_DFX_STR_LEN, dfx->errorInfo) != EOK) {
        FILLP_LOGERR("copy errorInfo failed");
        return;
    }

    event.info.mpDfxInfo.extend = NULL;
    SockEventSend(FILLP_GET_SOCKET(flow->mpPcb->pcb), &event);
}

static void FillpMpNotifyCb(void *sock, FILLP_UINT32 event, const void *detail, size_t len)
{
    struct SpungeSubFlow *flow = (struct SpungeSubFlow *)sock;
    if (flow == FILLP_NULL_PTR) {
        return;
    }

    FILLP_LOGDBG("get event: %u", event);
    switch (event) {
        case MP_EVENT_FLOW_DESTORYED:
            flow->flowId = -1;
            FillpMpFlowEnableDestroyTimer(flow);
            break;
        case MP_EVENT_FLOW_NEGO_FAILED:
            FillpMpFlowEnableDestroyTimer(flow);
            break;
        case MP_EVENT_FLOW_NEGO_SUCCESS:
            FillpMpAptEnable(flow);
            break;
        case MP_EVENT_FLOW_ALL_DESTORYED:
            FillpMpAptDisable(flow);
            break;
        case MP_EVENT_QOS_STATE:
            FillpMpHandlerQosState(flow, detail, len);
            break;
        case MP_EVENT_DFX_STATS:
            FillpMpHandlerDfxStats(flow, detail, len);
            break;
        default:
            /* do nothing */
            break;
    }
}

static void FillpMpFlowCbSet(void)
{
    g_mpConfig.cb.flow.createSock = FillpMpAptCreateSubflow;
    g_mpConfig.cb.flow.notify = FillpMpNotifyCb;
}

int FillpMpPollAdd(void *appInst, int fd)
{
    if (appInst == FILLP_NULL_PTR || fd < 0) {
        FILLP_LOGERR("invalid arguments");
        return -1;
    }

    FILLP_FD_SET(fd, g_udpIo.readSet);
    return 0;
}

int FillpMpPollDel(void *appInst, int fd)
{
    if (appInst == FILLP_NULL_PTR || fd < 0) {
        FILLP_LOGERR("invalid arguments");
        return -1;
    }

    FILLP_FD_CLR(fd, g_udpIo.readSet);
    return 0;
}

bool FillpMpReadable(void *appInst, int fd)
{
    if (appInst == FILLP_NULL_PTR || fd < 0) {
        FILLP_LOGERR("invalid arguments");
        return false;
    }

    return FILLP_FD_ISSET(fd, g_udpIo.readableSet);
}

static void FillpMpIoCbSet(void)
{
    g_mpConfig.cb.io.send = FillpMpAptFlowDataSend;
    g_mpConfig.cb.io.sendv = FillpMpAptFlowDataSendmsg;
    g_mpConfig.cb.io.pollAdd = FillpMpPollAdd;
    g_mpConfig.cb.io.pollDel = FillpMpPollDel;
    g_mpConfig.cb.io.readable = FillpMpReadable;
}

static inline FILLP_INT FillpMpSkiplistCmp(void *t1, void *t2)
{
    struct FillpPcbItem *value1 = (struct FillpPcbItem *)t1;
    struct FillpPcbItem *value2 = (struct FillpPcbItem *)t2;

    if (value1->subSeqNum == value2->subSeqNum) {
        return ERR_OK;
    }

    return ((FILLP_INT32)(value1->subSeqNum - value2->subSeqNum)) > 0;
}

static void *FillpMpAptSkipListInit(void)
{
    struct SkipList *recvList = FILLP_NULL_PTR;

    recvList = (struct SkipList *)SpungeAlloc(1, sizeof(struct SkipList), SPUNGE_ALLOC_TYPE_CALLOC);
    if (recvList == FILLP_NULL_PTR) {
        FILLP_LOGERR("mp Skiplist alloc fails.");
        return FILLP_NULL_PTR;
    }

    if (SkiplistInit(recvList, FillpMpSkiplistCmp)) {
        FILLP_LOGERR("mp Skiplist Init fails.");
        SpungeFree(recvList, SPUNGE_ALLOC_TYPE_CALLOC);
        return FILLP_NULL_PTR;
    }

    return recvList;
}

static int FillpMpAptSkipListDeinit(void *list)
{
    struct SkipList *recvList = FILLP_NULL_PTR;
    struct SkipListNode *node = FILLP_NULL_PTR;

    if (list == FILLP_NULL_PTR) {
        return -1;
    }

    recvList = (struct SkipList *)list;
    node = SkipListGetPop(recvList);
    while (node != FILLP_NULL_PTR) {
        struct FillpPcbItem *item = (struct FillpPcbItem *)node->item;
        FillpFreeBufItem(item);
        (void)SkipListPopValue(recvList);
        node = SkipListGetPop(recvList);
    }

    SkiplistDestroy(recvList);
    SpungeFree(recvList, SPUNGE_ALLOC_TYPE_CALLOC);
    return 0;
}

static int FillpMpAptSkipListPush(void *list, const struct MpReorder *reorder)
{
    struct SkipList *recvList = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;

    if ((list == FILLP_NULL_PTR) || (reorder == FILLP_NULL_PTR) || (reorder->iov.iov_base == FILLP_NULL_PTR)) {
        return -1;
    }

    recvList = (struct SkipList *)list;
    item = (struct FillpPcbItem *)reorder->iov.iov_base;
    item->subSeqNum = reorder->seq;
    if (SkipListInsert(recvList, (void *)item, &item->skipListNode, FILLP_TRUE)) {
        return -1;
    }

    return 0;
}

static int FillpMpAptSkipListTop(void *list, struct MpReorder *reorder)
{
    struct SkipList *recvList = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    struct SkipListNode *node = FILLP_NULL_PTR;

    if ((list == FILLP_NULL_PTR) || (reorder == FILLP_NULL_PTR)) {
        return -1;
    }

    recvList = (struct SkipList *)list;
    node = SkipListGetPop(recvList);
    if (node == FILLP_NULL_PTR) {
        return -1;
    }

    item = (struct FillpPcbItem *)node->item;
    reorder->iov.iov_base = item;
    reorder->iov.iov_len = (size_t)item->buf.len;
    reorder->recvTime = item->rxTimeStamp;
    reorder->subflowIndex = item->subflowIndex;
    reorder->seq = item->subSeqNum;
    return 0;
}

static void *FillpMpAptSkipListPop(void *list, struct MpReorder *reorder)
{
    struct SkipList *recvList = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;

    if (list == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }

    recvList = (struct SkipList *)list;
    item = (struct FillpPcbItem *)SkipListPopValue(recvList);
    if (item == FILLP_NULL_PTR) {
        return FILLP_NULL_PTR;
    }

    if (reorder != FILLP_NULL_PTR) {
        reorder->iov.iov_base = item;
        reorder->iov.iov_len = (size_t)item->buf.len;
        reorder->recvTime = item->rxTimeStamp;
        reorder->subflowIndex = item->subflowIndex;
        reorder->seq = item->subSeqNum;
    }

    return item;
}

static void FillpMpListCbSet(void)
{
    g_mpConfig.cb.reorder.init = FillpMpAptSkipListInit;
    g_mpConfig.cb.reorder.deinit = FillpMpAptSkipListDeinit;
    g_mpConfig.cb.reorder.push = FillpMpAptSkipListPush;
    g_mpConfig.cb.reorder.pop = FillpMpAptSkipListPop;
    g_mpConfig.cb.reorder.top = FillpMpAptSkipListTop;
}

static int FillpMpAptUpload(void *sock, void *buf, size_t len)
{
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    struct FillpPcbItem *item = FILLP_NULL_PTR;
    struct FillpPcb *pcb = FILLP_NULL_PTR;

    if ((sock == FILLP_NULL_PTR) || (buf == FILLP_NULL_PTR)) {
        return -1;
    }

    flow = (struct SpungeSubFlow *)sock;
    item = (struct FillpPcbItem *)buf;
    pcb = flow->mpPcb->pcb;

    FillpMpProcessItemData(pcb, item);
    FILLP_UNUSED_PARA(len);
    return 0;
}

static void FillpMpAptRxFeedback(void *sock, void *buf, size_t len, uint32_t fbType)
{
    if (sock == FILLP_NULL_PTR || buf == FILLP_NULL_PTR) {
        return;
    }

    struct SpungeSubFlow *flow = (struct SpungeSubFlow *)sock;
    struct FillpPcbItem *item = (struct FillpPcbItem *)buf;
    struct FillpPcb *pcb = flow->mpPcb->pcb;
    if (fbType == MP_RX_FEEDBACK_TYPE_DUPLICATED) {
        FillpFrameRxMpPktStats(pcb, item->seqNum, (flow == &flow->mpPcb->masterFlow));
    }

    FILLP_UNUSED_PARA(len);
}

static size_t FillpMpAptRsvSpaceGet(void)
{
    return sizeof(struct FillpPktCtrl);
}

static int FillpMpAptCtrlSend(void *sock, void *buf, size_t len, size_t rsvLen)
{
    int ret;
    size_t totalLen;
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    struct FillpPcb *pcb = FILLP_NULL_PTR;
    FILLP_CHAR *msg = FILLP_NULL_PTR;
    struct FillpPktCtrl *ctrl = FILLP_NULL_PTR;

    if ((rsvLen > len) || (len > (FILLP_MAX_PKT_SIZE - sizeof(struct FillpPktCtrl)))) {
        return -1;
    }

    flow = (struct SpungeSubFlow *)sock;
    pcb = flow->mpPcb->pcb;

    if (rsvLen == sizeof(struct FillpPktCtrl)) {
        msg = (FILLP_CHAR *)buf;
        totalLen = len;
    } else {
        msg = pcb->pcbInst->tmpBuf[0];
        ret = memcpy_s(msg + sizeof(struct FillpPktCtrl), FILLP_MAX_PKT_SIZE - sizeof(struct FillpPktCtrl),
            (FILLP_CHAR *)buf + rsvLen, len - rsvLen);
        if (ret != EOK) {
            return -1;
        }
        totalLen = (size_t)(len - rsvLen + sizeof(struct FillpPktCtrl));
    }

    ctrl = (struct FillpPktCtrl *)msg;
    FillpBuildCtrlMpMsg(pcb, ctrl, totalLen - sizeof(struct FillpPktCtrl));

    return (int)FillpMpAptFlowDataSend(flow, msg, totalLen, 0);
}

static void FillpMpQosThreshInit(void)
{
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    (void)memcpy_s(&g_mpConfig.qos, sizeof(struct MpQosConfig), &g_mpConfigFromDc.qos, sizeof(struct MpQosConfig));
#else
    g_mpConfig.qos.rttTriggerMode = MP_RTT_UPDATE_BY_UPLAYER;
    g_mpConfig.qos.rttDetectInterval = MP_DEFAULT_QOS_SEND_INTERVAL;
    g_mpConfig.qos.rttWindows.goodToBad = MP_DEFAULT_QOS_WINDOW_GOOD_TO_BAD;
    g_mpConfig.qos.rttWindows.badToGood = MP_DEFAULT_QOS_WINDOW_BAD_TO_GOOD;
    g_mpConfig.qos.rttThresh.goodToBad = MP_DEFAULT_QOS_RTT_THRESH_GOOD_TO_BAD;
    g_mpConfig.qos.rttThresh.badToGood = MP_DEFAULT_QOS_RTT_THRESH_BAD_TO_GOOD;
    g_mpConfig.qos.rttJitterThresh = MP_DEFAULT_QOS_RTT_JITTER_THRESH;
    g_mpConfig.qos.pktLossRatioThresh = MP_DEFAULT_QOS_PKT_LOSS_THRESH;
    g_mpConfig.qos.chloadThresh = MP_DEFAULT_QOS_CHLOAD_THRESH;
    g_mpConfig.qos.rttMedianThresh.goodToBad = MP_DEFAULT_QOS_RTT_MEDIAN_THRESH_GOOD_TO_BAD;
    g_mpConfig.qos.rttMedianThresh.badToGood = MP_DEFAULT_QOS_RTT_MEDIAN_THRESH_BAD_TO_GOOD;
    g_mpConfig.qos.pktContribThresh = MP_DEFAULT_QOS_PKT_CONTRIB_THRESH;
    g_mpConfig.qos.lowPktContribThresh = MP_DEFAULT_QOS_LOW_PKT_CONTRIB_THRESH;
    g_mpConfig.qos.frameDelayP95OptimizedThresh = MP_DEFAULT_QOS_FRAME_DELAY_P95_OPTIMIZED_THRESH;
    g_mpConfig.qos.lowFrameDelayP95OptimizedThresh = MP_DEFAULT_QOS_LOW_FRAME_DELAY_P95_OPTIMIZED_THRESH;
#endif
}

static int FillpMpEncryptCb(void *sock, const char *inBuf, size_t inBufLen, char *outBuf, size_t outBufLen)
{
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    flow = (struct SpungeSubFlow *)sock;
    struct SpungeMpPcb *mpPcb = flow->mpPcb;
    struct FtSocket *sk = FILLP_GET_SOCKET(mpPcb->pcb);

    if (mpPcb->cb.encrypt == FILLP_NULL_PTR) {
        FILLP_LOGERR("encrypt cb is null");
        return -1;
    }
    return mpPcb->cb.encrypt(sk->index, inBuf, inBufLen, outBuf, outBufLen);
}

static int FillpMpDecryptCb(void *sock, const char *inBuf, size_t inBufLen, char *outBuf, size_t outBufLen)
{
    struct SpungeSubFlow *flow = FILLP_NULL_PTR;
    flow = (struct SpungeSubFlow *)sock;
    struct SpungeMpPcb *mpPcb = flow->mpPcb;
    struct FtSocket *sk = FILLP_GET_SOCKET(mpPcb->pcb);

    if (mpPcb->cb.decrypt == FILLP_NULL_PTR) {
        FILLP_LOGERR("decrypt cb is null");
        return -1;
    }
    return mpPcb->cb.decrypt(sk->index, inBuf, inBufLen, outBuf, outBufLen);
}

static void FillpMpPreInit(struct SpungeInstance *inst)
{
    (void)memset_s(&g_mpConfig, sizeof(g_mpConfig), 0, sizeof(g_mpConfig));

    g_mpConfig.appInst = (void *)inst;
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    g_mpConfig.chanMaxCnt = g_mpConfigFromDc.chanMaxCnt;
    g_mpConfig.pathCtrl.interval = g_mpConfigFromDc.pathCtrl.interval;
    g_mpConfig.pathCtrl.count = g_mpConfigFromDc.pathCtrl.count;
#else
    g_mpConfig.chanMaxCnt = MP_DEFAULT_CHAN_MAX_CNT;
    g_mpConfig.pathCtrl.interval = MP_DEFAULT_DYNAMIC_PATH_CREATE_INTERVAL;
    g_mpConfig.pathCtrl.count = MP_DEFAULT_DYNAMIC_PATH_CREATE_COUNT;
#endif
    g_mpConfig.cb.rxIndication = FillpMpAptUpload;
    g_mpConfig.cb.rxFeedback = FillpMpAptRxFeedback;
    g_mpConfig.cb.getRsvSpace = FillpMpAptRsvSpaceGet;
    g_mpConfig.cb.send = FillpMpAptCtrlSend;
    g_mpConfig.cb.postMsg = FillpMpAptPostMsg;
    g_mpConfig.cb.getCurTime = SYS_ARCH_GET_CUR_TIME_LONGLONG;
    g_mpConfig.cb.rand = FILLP_RAND;
    g_mpConfig.cb.crypto.encrypt = FillpMpEncryptCb;
    g_mpConfig.cb.crypto.decrypt = FillpMpDecryptCb;
    FillpMpListCbSet();
    FillpMpIoCbSet();
    FillpMpFlowCbSet();
    FillpMpQosThreshInit();
}

#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
static FILLP_INT FillpMpRegisterMpAndDc(const struct SpungeInstance *inst)
{
    struct MpOperation mops;
    int ret = MpGetOperation(&mops);
    if (ret < 0) {
        FILLP_LOGERR("get mp operation failed");
        return -1;
    }

    ret = DecisionCenterRegisterMpOperation(inst->dc, &mops, inst->mp);
    if (ret < 0) {
        FILLP_LOGERR("dc register mp operation failed");
        return -1;
    }

    struct DecisionCenterOperation dops;
    ret = DecisionCenterGetOperation(inst->dc, &dops);
    if (ret < 0) {
        FILLP_LOGERR("get dc operation failed");
        return -1;
    }

    ret = MpRegisterDecisionCenterOperation(inst->mp, &dops, inst->dc);
    if (ret < 0) {
        FILLP_LOGERR("mp register dc operation failed");
        return -1;
    }

    FILLP_LOGINF("mp and dc register success");
    return 0;
}

static void FillpMpUnregisterMpAndDc(const struct SpungeInstance *inst)
{
    MpUnregisterDecisionCenterOperation(inst->mp);
    DecisionCenterUnregisterMpOperation(inst->dc);
}
#endif

static inline FILLP_INT FillpMpMsgDympCreateCb(DympItemType *item)
{
    struct FillpMpMsg *msg = (struct FillpMpMsg *)DYMP_ITEM_DATA(item);
    (void)memset_s(msg, sizeof(struct FillpMpMsg), 0, sizeof(struct FillpMpMsg));
    return FILLP_OK;
}

static inline void FillpMpMsgDataFree(struct FillpMpMsg *msg)
{
    if (msg->data != FILLP_NULL_PTR) {
        SpungeFree(msg->data, SPUNGE_ALLOC_TYPE_MALLOC);
        msg->data = FILLP_NULL_PTR; /* must set to null, or it would be double freed in FillpMpMsgDympDestroyCb */
        msg->dataLen = 0;
    }
}

static inline void FillpMpMsgDympDestroyCb(DympItemType *item)
{
    struct FillpMpMsg *msg = (struct FillpMpMsg *)DYMP_ITEM_DATA(item);
    if (msg->data != FILLP_NULL_PTR) {
        FILLP_LOGWAR("msg not processed, now free mp msg %u, size: %zu", msg->msgType, msg->dataLen);
        FillpMpMsgDataFree(msg);
    }
}

static FILLP_INT FillpMpMsgPoolCreate(struct SpungeInstance *inst)
{
    DympoolItemOperaCbSt itemOperaCb = { FillpMpMsgDympCreateCb, FillpMpMsgDympDestroyCb };
    inst->mpMsgPool = DympCreatePool(FILLP_MP_MSG_POOL_INIT_SIZE, FILLP_MP_MSG_POOL_MAX_SIZE,
        sizeof(struct FillpMpMsg), FILLP_TRUE, &itemOperaCb);
    if (inst->mpMsgPool == FILLP_NULL_PTR) {
        FILLP_LOGERR("alloc msg pool failed");
        return ERR_NORES;
    }

    FILLP_LOGINF("msg pool init success, pool init size: %u, max size: %d",
        FILLP_MP_MSG_POOL_INIT_SIZE, FILLP_MP_MSG_POOL_MAX_SIZE);
    return ERR_OK;
}

static inline void FillpMpMsgPoolDestroy(struct SpungeInstance *inst)
{
    DympDestroyPool(inst->mpMsgPool);
    inst->mpMsgPool = FILLP_NULL_PTR;
}

static int FillpMpAptPostMsg(void *appInst, FILLP_UINT32 type,
    const void *data, size_t dataLen, bool execOnMainThread)
{
    if (appInst == FILLP_NULL_PTR) {
        FILLP_LOGERR("invalid arguments");
        return -1;
    }

    struct SpungeInstance *inst = (struct SpungeInstance *)appInst;
    struct FillpMpMsg *msg = FILLP_NULL_PTR;
    if (DympAlloc(inst->mpMsgPool, (void **)&msg, FILLP_FALSE) != ERR_OK) {
        FILLP_LOGERR("no mp msg");
        return -1;
    }

    msg->msgType = type;
    msg->data = FILLP_NULL_PTR;
    msg->dataLen = 0;
    if (data != FILLP_NULL_PTR && dataLen != 0) {
        msg->data = SpungeAlloc(1, dataLen, SPUNGE_ALLOC_TYPE_MALLOC);
        if (msg->data == FILLP_NULL_PTR) {
            FILLP_LOGERR("alloc for data len %zu failed", dataLen);
            DympFree((void *)msg);
            return -1;
        }

        (void)memcpy_s(msg->data, dataLen, data, dataLen);
        msg->dataLen = dataLen;
    }

    FILLP_INT ret;
#ifdef FILLP_ASSIST_THREAD
    if (!execOnMainThread) {
        ret = SpungeAssistPostInnerMsg(inst, (void *)msg, MSG_ASSIST_TYPE_MP);
    } else {
        ret = SpungePostMsg(inst, (void *)msg, MSG_TYPE_MP_MSG, FILLP_FALSE);
    }
#else
    FILLP_UNUSED_PARA(execOnMainThread);
    ret = SpungePostMsg(inst, (void *)msg, MSG_TYPE_MP_MSG, FILLP_FALSE);
#endif
    if (ret != ERR_OK) {
        FILLP_LOGERR("post msg failed");
        FillpMpMsgDataFree(msg);
        DympFree((void *)msg);
    }

    return ret;
}

void FillpMpHandleMsg(FILLP_CONST struct SpungeInstance *inst, void *data)
{
    struct FillpMpMsg *msg = (struct FillpMpMsg *)data;

    MpHandleMsg(inst->mp, msg->msgType, msg->data, msg->dataLen);

    FillpMpMsgDataFree(msg);
    DympFree((void *)msg);
}

void FillpMpHandleRegEncCb(FILLP_CONST struct SpungeInstance *inst, void *data)
{
    (void)inst;
    struct SpungeMpRegEncCbMsg *msg = (struct SpungeMpRegEncCbMsg *)data;
    struct FtSocket *sock = (struct FtSocket *)msg->sock;
    struct SpungeMpPcb* mpPcb = sock->netconn->pcb->fpcb.mpPcb;
    mpPcb->cb.encrypt = msg->cb->encrypt;
    mpPcb->cb.decrypt = msg->cb->decrypt;
    FILLP_LOGINF("reg encrypt/decrypt cb succ");
}

FILLP_INT FillpMpHandleExtraLinkMsg(struct FillpPcb *pcb, FILLP_CONST FillpSockMpExtraLinkInfo *extraLink)
{
    if (pcb->mpPcb == NULL) {
        return ERR_PARAM;
    }

    FILLP_INT event;
    if (extraLink->operation == FILLP_SOCK_MP_EXTRA_LINK_INFO_OPERATION_ADD) {
        event = MP_CHANNEL_EVENT_ADD_LINK_INFO;
    } else {
        event = MP_CHANNEL_EVENT_DEL_LINK_INFO;
    }

    struct MpExtraLinkInfo info;
    info.ifname = extraLink->ifname;
    info.link.type = MP_LINK_TYPE_IP;
    info.link.ip.local = extraLink->localIp;
    info.link.ip.remote = extraLink->remoteIp;
    return MpChannelEvent(FillpMpAptGetMp(pcb), pcb->mpPcb->chnId, event, (const void *)&info, sizeof(info));
}

FILLP_INT FillpMpInit(struct SpungeInstance *inst)
{
    if (FillpMpMsgPoolCreate(inst) != ERR_OK) {
        return ERR_NORES;
    }

#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    struct DecisionCenterConfig dcConf = { 0 };
    inst->dc = DecisionCenterInit(&dcConf);
    if (inst->dc == FILLP_NULL_PTR) {
        FILLP_LOGERR("dc init failed");
        FillpMpMsgPoolDestroy(inst);
        inst->mp = FILLP_NULL_PTR;
        return ERR_NORES;
    }

    DecisionCenterGetMpConfig(&g_mpConfigFromDc);
#endif

    FillpMpPreInit(inst);
    inst->mp = MpInit(&g_mpConfig);
    if (inst->mp == FILLP_NULL_PTR) {
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
        DecisionCenterDeinit(inst->dc);
        inst->dc = FILLP_NULL_PTR;
#endif
        FillpMpMsgPoolDestroy(inst);
        FILLP_LOGERR("mp init failed");
        return ERR_NORES;
    }

#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    if (FillpMpRegisterMpAndDc(inst) < 0) {
        FILLP_LOGERR("register hook between mp and dc failed");
        MpDeinit(inst->mp);
        inst->mp = FILLP_NULL_PTR;

        DecisionCenterDeinit(inst->dc);
        inst->dc = FILLP_NULL_PTR;

        FillpMpMsgPoolDestroy(inst);
        return ERR_NORES;
    }
#endif

    FILLP_LOGINF("mp init success");
    return ERR_OK;
}

void FillpMpDeinit(struct SpungeInstance *inst)
{
    FILLP_LOGINF("deinit MP");

#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    FillpMpUnregisterMpAndDc(inst);
    DecisionCenterDeinit(inst->dc);
    inst->dc = FILLP_NULL_PTR;
#endif

    MpDeinit(inst->mp);
    inst->mp = FILLP_NULL_PTR;

    FillpMpMsgPoolDestroy(inst);
}

void FillpMpSetLogLevel(FILLP_UINT8 level)
{
    FILLP_UINT32 mpLevel[FILLP_DBG_LVL_BUTT + 1] = {
        MP_LOG_LEVEL_UNKNOWN, /* 0 */
        MP_LOG_LEVEL_DEBUG, /* FILLP_DBG_LVL_DEBUG */
        MP_LOG_LEVEL_INFO, /* FILLP_DBG_LVL_DETAIL */
        MP_LOG_LEVEL_INFO, /* FILLP_DBG_LVL_INFO */
        MP_LOG_LEVEL_WARN, /* FILLP_DBG_LVL_WARNING */
        MP_LOG_LEVEL_ERROR, /* FILLP_DBG_LVL_ERROR */
        MP_LOG_LEVEL_BUTT, /* FILLP_DBG_LVL_BUTT */
    };
    if (level < (FILLP_UINT8)(sizeof(mpLevel) / sizeof(mpLevel[0]))) {
        MpSetLogLevel(mpLevel[level]);
    }
}

void FillpMpSetLogCallback(FILLP_CONST FillpLmCallbackFunc *lmFuncCallback)
{
    MpRegLogCallback(lmFuncCallback->debugCallbackFunc);
}

FILLP_BOOL FillpMpIsEnabled(FILLP_CONST struct FillpPcb *pcb)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    return MpIsEnabled(FillpMpAptGetMp(pcb)) && sock->enableMpSetting;
}

FILLP_LLONG FillpMpGetExpireInterval(FILLP_CONST struct SpungeInstance *inst)
{
    return MpGetExpireInterval(inst->mp);
}

void FillpMpTimeout(FILLP_CONST struct SpungeInstance *inst)
{
    MpTimeout(inst->mp);
}

void FillpMpIoRead(FILLP_CONST struct SpungeInstance *inst)
{
    MpIoRead(inst->mp);
}

void FillpMpUpdateRtt(const struct FillpPcb *pcb, uint32_t rtt, uint32_t sendTs)
{
    if (pcb->mpPcb == NULL) {
        return;
    }

    struct MpRttInfo rttInfo = { rtt, sendTs };
    MpChannelEvent(FillpMpAptGetMp(pcb), pcb->mpPcb->chnId, MP_CHANNEL_EVENT_RTT,
        (void *)&rttInfo, sizeof(rttInfo));
}

void FillpMpNotifyPacketTx(const struct SpungeMpPcb *mpPcb)
{
    /*
     * the mp rtt is triggered in MpSend, but as the MpSend is not called in single path mode,
     * should trigger the rtt transmit actively
     */
    if (mpPcb->qosStarted && !mpPcb->enable) {
        (void)MpChannelEvent(FillpMpAptGetMp(mpPcb->pcb), mpPcb->chnId, MP_CHANNEL_EVENT_PACKET_TX, NULL, 0);
    }
}

void FillpMpStartRttDetection(struct FillpPcb *pcb, FILLP_INT frameType)
{
    if (pcb->mpPcb == NULL || pcb->mpPcb->qosStarted == FILLP_TRUE || !FILLP_FRAME_IS_VIDEO(frameType)) {
        return;
    }

    FILLP_INT start = 1;
    FILLP_INT ret = MpChannelEvent(FillpMpAptGetMp(pcb), pcb->mpPcb->chnId,
        MP_CHANNEL_EVENT_SET_RTT_DETECTION, (void *)&start, sizeof(start));
    if (ret == MP_SUCCESS) {
        FILLP_LOGINF("start the qos success");
        pcb->mpPcb->qosStarted = FILLP_TRUE;
    }
}

FILLP_INT FillpMpDecodePeerMpCapability(FILLP_CONST struct FillpPcb *pcb,
    FILLP_CONST FILLP_UCHAR *buf, FILLP_INT bufLen, struct MpCapability *cap)
{
    void *mp = FillpMpAptGetMp(pcb);
    if (!MpIsEnabled(mp)) {
        FILLP_LOGERR("mp is disabled!!");
        return -1;
    }

    if (bufLen <= 0) {
        return -1;
    }

    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    struct LinkInfo link;
    (void)memset_s(&link, sizeof(link), 0, sizeof(link));
    link.type = MP_LINK_TYPE_IP;
    link.ip.local = *conn->tmpLocalAddr;
    link.ip.remote = *conn->tmpRemoteAddr;

    FILLP_INT ret = MpDecapCapability(mp, &link, (FILLP_CONST FILLP_CHAR *)buf, bufLen, cap);
    if (ret < 0) {
        FILLP_LOGERR("decap peer capability failed");
        return -1;
    }

    FILLP_LOGINF("decap mp enabled: %d", cap->enable);
    if (cap->enable != 0) {
        FILLP_LOGINF("using scheduler %s", cap->sched);
    }

    return FILLP_OK;
}

FILLP_UINT16 FillpMpEncodeCapability(FILLP_CONST struct FillpPcb *pcb, FILLP_UCHAR *buf, FILLP_INT bufLen,
    const struct MpCapability *cap)
{
    void *mp = FillpMpAptGetMp(pcb);

    if (!MpIsEnabled(mp)) {
        FILLP_LOGERR("mp is disabled");
        return 0;
    }

    FILLP_INT len = MpEncapCapability(mp, (FILLP_CHAR *)buf, bufLen, cap);
    if (len < 0 || len > bufLen) {
        FILLP_LOGERR("invalid mp capability info length %d", len);
        return 0;
    }

    return (FILLP_UINT16)len;
}

#ifdef FILLP_SUPPORT_BW_DET
static void FillpMpTryToEnableBwDet(struct FillpPcb *pcb, FILLP_UINT8 type)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    if (sock->bwDetUsedByMp || sock->skBwDet != NULL) {
        return;
    }

    if (FillpBwDetEnable(sock, type) == ERR_OK) {
        sock->bwDetUsedByMp = FILLP_TRUE;
    }
}
#endif

void FillpMpNotifyFrameTxStart(struct FillpPcb *pcb, FILLP_UINT16 seq)
{
    if (pcb->mpPcb == FILLP_NULL_PTR) {
        return;
    }

#ifdef FILLP_SUPPORT_BW_DET
    FillpMpTryToEnableBwDet(pcb, FILLP_BW_DET_TX_ENABLE);
#endif

    FILLP_UNUSED_PARA(seq);
}

#define FILLP_MP_UINT16_MAX 65535

void FillpMpNotifyFrameRxInfo(struct FillpPcb *pcb, FILLP_UINT16 seq, FILLP_UINT32 gain, FILLP_UINT32 recvCost)
{
    if (pcb->mpPcb == FILLP_NULL_PTR) {
        return;
    }

#ifdef FILLP_SUPPORT_BW_DET
    FillpMpTryToEnableBwDet(pcb, FILLP_BW_DET_RX_ENABLE);
#endif

    struct MpFrameRxInfo info = {
        seq,
        (FILLP_UINT16)(UTILS_MIN(FILLP_MP_UINT16_MAX, gain) / MP_FRAME_TIME_INTERVAL_UNIT),
        (FILLP_UINT16)(UTILS_MIN(FILLP_MP_UINT16_MAX, recvCost) / MP_FRAME_TIME_INTERVAL_UNIT),
    };

    if (pcb->mpPcb->flowList.size > 0) {
        MpChannelEvent(FillpMpAptGetMp(pcb), pcb->mpPcb->chnId, MP_CHANNEL_EVENT_FRAME_RX_INFO,
            (const void *)&info, sizeof(info));
    }
}

void FillpMpNotifyBwDecrease(FILLP_CONST struct FillpPcb *pcb)
{
    if (pcb->mpPcb != FILLP_NULL_PTR && pcb->mpPcb->flowList.size == 0) {
        MpChannelEvent(FillpMpAptGetMp(pcb), pcb->mpPcb->chnId, MP_CHANNEL_EVENT_BW_DECREASE, NULL, 0);
    }
}

#ifdef FILLP_OPT_FRAME_TX_REAL_TIME_SUPPORT
FILLP_BOOL FillpMpGetFrameTxRealTimeSwitch(void)
{
#ifdef FILLP_SUPPORT_MP_DECISION_CENTER
    return g_mpConfigFromDc.frameE2eDelaySwitch;
#else
    return FILLP_FALSE;
#endif
}
#endif

void FillpMpCheckAndHandleFdErrorEvent(struct FillpPcb *pcb, FILLP_CONST struct SockOsSocket *osSock)
{
    if (pcb->mpPcb == FILLP_NULL_PTR || !pcb->mpPcb->enable) {
        return;
    }

    struct SpungeMpPcb *mpPcb = pcb->mpPcb;
    struct HlistNode *node = HLIST_FIRST(&mpPcb->flowList);
    while (node != FILLP_NULL_PTR) {
        struct SpungeSubFlow *flow = SpungeSubFlowListNodeEntry(node);
        node = node->next;
        if (flow == &mpPcb->masterFlow) {
            continue;
        }

        if (flow->osSock == osSock) {
            FILLP_LOGINF("mp subflow %d got fd error event, now delete the subflow", flow->flowId);
            FillpMpAptFlowDeinit(flow);
        }
    }
}

#endif

