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

#include "sysio.h"
#include "sockets.h"
#include "socket_common.h"
#include "spunge_mem.h"
#include "opt.h"
#include "res.h"
#include "spunge.h"
#ifdef FILLP_SUPPORT_MP
#include "mp_adapter.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif
static int SysioSendUdp(
    void *arg,
    FILLP_CONST char *buf,
    FILLP_SIZE_T size,
    FILLP_SOCKADDR *dest,
    FILLP_UINT16 destAddrLen);

#ifdef FILLP_SUPPORT_MP
static struct SpungePcb *SysioGetSubFlowFromRemoteaddrUdp(
    struct sockaddr *addr,
    FILLP_CONST struct SockOsSocket *osSock,
    FILLP_CONST struct Hlist *list,
    void **subFlow);
#else
static struct SpungePcb*SysioGetPcbFromRemoteaddrUdp(
    struct sockaddr *addr,
    FILLP_CONST struct SockOsSocket *osSock,
    FILLP_CONST struct Hlist *list);
#endif

static int SysioDoSocketUdp(void *argSock);
static void *SysioRecvUdp(void *arg, FILLP_CONST void *buf, void *databuf);
static void *SysioCreateSocketUdp(
    FILLP_INT domain,
    FILLP_INT type,
    FILLP_INT protocol);
static int SysioDestroySocketUdp(void *arg);
static int SysioBindUdp(void *argSock, void *argPcb, FILLP_SOCKADDR *addr, FILLP_UINT16 len);
static int SysioCanSockReadUdp(void *arg);
static int SysioSelectUdp(void *arg, FILLP_INT timeoutUs);
static void *SysioFetchPacketUdp(void *sock, void *buf, void *count, void **subflow);
static int SysioConnectUdp(void *argSock, void *argPcb);
static void SysioRemovePcbUdp(void *argSock, void *argPcb);
static void SysioAddPcbUdp(void *argSock, void *argPcb);
static void SysioFreeSocketUdp(void *argSock, void *argOsSock);
static int SysioSendPacketUdp(
    int msgType,
    void *argSock,
    void *argPcb,
    void *argBuf);
static int SysioHandlePacketUdp(
    int msgType,
    void *argSock,
    void *argPcb,
    void *argBuf);

static int SysioListenUdp(void *argSock);

static int SysioGetSocknameUdp(void *argSock, void *name, void *nameLen);

static int SysioGetOsSocketUdp(void *argSock)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;
    return udpSock->udpSock;
}

static void SysioConnectedUdp(void *argSock, void *argOsSock);
static int SysioGetsockoptUdp(
    void *arg,
    FILLP_INT level,
    FILLP_INT optName,
    void *optVal,
    FILLP_INT *optLen);
static int SysioSetsockoptUdp(
    void *arg,
    FILLP_INT level,
    FILLP_INT optName,
    FILLP_CONST void *optVal,
    socklen_t optLen);

static FILLP_BOOL SysioGetSockFdErrorEvent(void *arg);
static void SysioHandleSockFdErrorEvent(void *arg);

SysioUdpT g_udpIo = {
    {
        SysioDoSocketUdp,
        SysioSendUdp,
        SysioRecvUdp,
        SysioFetchPacketUdp,
        SysioSelectUdp,
        SysioCreateSocketUdp,
        SysioDestroySocketUdp,
        SysioListenUdp,
        SysioBindUdp,
        SysioConnectUdp,
        SysioCanSockReadUdp,
        SysioHandlePacketUdp,
        SysioSendPacketUdp,
        SysioRemovePcbUdp,
        SysioFreeSocketUdp,
        SysioGetSocknameUdp,
        SysioAddPcbUdp,
        SysioGetOsSocketUdp,
        SysioConnectedUdp,
        SysioGetsockoptUdp,
        SysioSetsockoptUdp,
        SysioGetSockFdErrorEvent,
        SysioHandleSockFdErrorEvent,
    },
    0,
    0,
    0,
    {
        {
            0, 0, 0,
        },
        0,
#ifdef FILLP_64BIT_ALIGN
        {
            0
        }
#endif
    }
};

static int SysioDoSocketUdp(void *argSock)
{
    FILLP_UNUSED_PARA(argSock);
    return ERR_OK;
}

static int SysioListenUdp(void *argSock)
{
    struct FtSocket *sock = (struct FtSocket *)argSock;
    HlistAddTail(&g_udpIo.listenPcbList, &sock->listenNode);
    return ERR_OK;
}

static int SysioSendUdp(
    void *arg,
    FILLP_CONST char *buf,
    FILLP_SIZE_T size,
    FILLP_SOCKADDR *dest,
    FILLP_UINT16 destAddrLen)
{
    int ret;

#ifdef FILLP_LINUX
    FILLP_INT flg = MSG_NOSIGNAL;
#else
    FILLP_INT flg = 0;
#endif

    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;

    if (udpSock->connected) {
        ret = (int)FILLP_SEND(udpSock->udpSock, buf, (FILLP_INT)size, flg);
    } else {
        ret = (int)FILLP_SENDTO(udpSock->udpSock, buf, size, flg, dest, destAddrLen);
    }

    return ret;
}

static int SysioGetsockoptUdp(
    void *arg,
    FILLP_INT level,
    FILLP_INT optName,
    void *optVal,
    FILLP_INT *optLen)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;

    return FILLP_GETSOCKOPT(udpSock->udpSock, level, optName, optVal, optLen);
}

static int SysioSetsockoptUdp(
    void *arg,
    FILLP_INT level,
    FILLP_INT optName,
    FILLP_CONST void *optVal,
    socklen_t optLen)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;

    return FILLP_SETSOCKOPT(udpSock->udpSock, level, optName, optVal, optLen);
}

static void *SysioRecvUdp(void *arg, FILLP_CONST void *buf, void *databuf)
{
    FILLP_UNUSED_PARA(arg);
    FILLP_UNUSED_PARA(buf);
    FILLP_UNUSED_PARA(databuf);
    return FILLP_NULL_PTR;
}

static int SysioSelectUdp(void *arg, FILLP_INT timeoutUs)
{
    (void)FILLP_FD_COPY_FD_SET(g_udpIo.readableSet, g_udpIo.readSet);

    FILLP_UNUSED_PARA(arg);
    struct timeval timeOut;
    timeOut.tv_sec = timeoutUs / FILLP_SECOND_IN_US;
    timeOut.tv_usec = timeoutUs % FILLP_SECOND_IN_US;
    return FILLP_SELECT(g_udpIo.maxUdpSock + 1, g_udpIo.readableSet, FILLP_NULL_PTR, FILLP_NULL_PTR, &timeOut);
}

static void SysioFreeSocketUdp(void *argSock, void *argOsSock)
{
    struct FtSocket *sock = (struct FtSocket *)argSock;
    if (sock->isListenSock) {
        struct HlistNode *node = HLIST_FIRST(&g_udpIo.listenPcbList);
        while (node != FILLP_NULL_PTR) {
            if (node == &sock->listenNode) {
                HlistDelete(&g_udpIo.listenPcbList, node);
                break;
            }
            node = node->next;
        }
    }

    FILLP_UNUSED_PARA(argOsSock);
}

#if defined(FILLP_LINUX) && defined(FILLP_SUPPORT_BW_DET)
static FILLP_INT SysioFetchPacketUdpWithRecvTime(SysIoUdpSock *sysioUdpSock, struct NetBuf *netbuf,
    FILLP_LLONG *recvTime)
{
    FILLP_INT len;
    struct msghdr msg;
    struct iovec msg_iov;
    struct cmsghdr *cmsg = FILLP_NULL_PTR;
    FILLP_CHAR control[CMSG_SPACE(sizeof(struct timeval))];
    FILLP_SIZE_T addLen = sizeof(struct sockaddr_in6);

    (void)memset_s(&msg, sizeof(msg), 0, sizeof(msg));
    (void)memset_s(control, sizeof(control), 0, sizeof(control));
    msg.msg_name  = &netbuf->addr;
    msg.msg_namelen = (socklen_t)addLen;
    msg_iov.iov_base = netbuf->p;
    msg_iov.iov_len = FILLP_MAX_PKT_SIZE;
    msg.msg_iov = &msg_iov;
    msg.msg_iovlen = 1;
    msg.msg_control = control;
    msg.msg_controllen = sizeof(control);
    len = (FILLP_INT)recvmsg(sysioUdpSock->udpSock, &msg, 0);
    if (len <= 0) {
        return 0;
    }

    if ((((FILLP_UINT32)msg.msg_flags) & MSG_TRUNC) != 0) {
        return 0;
    }

    for (cmsg = CMSG_FIRSTHDR(&msg); cmsg != FILLP_NULL_PTR; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
        if ((cmsg->cmsg_level == SOL_SOCKET) && (cmsg->cmsg_type == SCM_TIMESTAMP)) {
            struct timeval *ts = (struct timeval *)CMSG_DATA(cmsg);
            *recvTime = FILLP_UTILS_S2US((FILLP_LLONG)ts->tv_sec) + (FILLP_LLONG)ts->tv_usec;
            break;
        }
    }

    return len;
}
#endif

static void *SysioFetchPacketUdp(void *sock, void *buf, void *count, void **subflow)
{
    struct SockOsSocket *osSock = (struct SockOsSocket *)sock;
    SysIoUdpSock *sysioUdpSock = (SysIoUdpSock *)osSock->ioSock;
    struct NetBuf *netbuf = (struct NetBuf *)buf;
    FILLP_SIZE_T addLen = sizeof(struct sockaddr_in6);
    FILLP_UINT32 hashIndex;
    FILLP_LLONG recvTime = 0;

    struct SpungePcb *spcb = FILLP_NULL_PTR;
    struct Hlist *list = FILLP_NULL_PTR;

    FILLP_UNUSED_PARA(count);
#if defined(FILLP_LINUX) && defined(FILLP_SUPPORT_BW_DET)
    FILLP_UNUSED_PARA(addLen);
    netbuf->len = SysioFetchPacketUdpWithRecvTime(sysioUdpSock, netbuf, &recvTime);
#else
    FILLP_UNUSED_PARA(recvTime);
    netbuf->len = (int)FILLP_RECVFROM(sysioUdpSock->udpSock, netbuf->p,
        (size_t)FILLP_MAX_PKT_SIZE, 0, &netbuf->addr, (FILLP_SIZE_T *)&addLen);
#endif
    if (netbuf->len <= FILLP_HLEN) {
        return FILLP_NULL_PTR; /* No data received */
    }

    netbuf->len -= FILLP_HLEN;

    hashIndex = UtilsAddrHashKey((struct sockaddr_in *)&netbuf->addr);
    list = &(sysioUdpSock->pcbHash[hashIndex & (UDP_HASH_TABLE_SIZE - 1)].list);

#ifdef FILLP_SUPPORT_MP
    spcb = SysioGetSubFlowFromRemoteaddrUdp((struct sockaddr *)&netbuf->addr, osSock, list, subflow);
#else
    spcb = SysioGetPcbFromRemoteaddrUdp((struct sockaddr *)&netbuf->addr, osSock, list);
    FILLP_UNUSED_PARA(subflow);
#endif

#ifdef FILLP_SUPPORT_BW_DET
    if (spcb != FILLP_NULL_PTR) {
        spcb->fpcb.rxTimestamp = recvTime;
    }
#endif
    return spcb;
}

static int SysioSetSocketOpt(SysIoUdpSock *udpSock)
{
    if (SysArchSetSockBlocking(udpSock->udpSock, FILLP_FALSE)) {
        SET_ERRNO(FT_OS_GET_ERRNO);
        FILLP_LOGERR("set sock nonblocking fail errno=%d", FT_OS_GET_ERRNO);
        return -1;
    }

    if (SysArchSetSockRcvbuf(udpSock->udpSock, g_appResource.common.recvBufSize)) {
        SET_ERRNO(FT_OS_GET_ERRNO);
        FILLP_LOGERR("Fail to set sock recvBuf errno=%d", FT_OS_GET_ERRNO);
        return -1;
    }
#ifndef NSTACKX_WITH_LITEOS
    if (SysArchSetSockSndbuf(udpSock->udpSock, g_appResource.common.udpSendBufSize)) {
        SET_ERRNO(FT_OS_GET_ERRNO);
        FILLP_LOGERR("Fail to set sock sndBuf errno=%d", FT_OS_GET_ERRNO);
        return -1;
    }
#endif
    return 0;
}

static inline void SysioMaxUdpSockSet(int fd)
{
    if (fd > g_udpIo.maxUdpSock) {
        g_udpIo.maxUdpSock = fd;
    }
}

static void *SysioCreateSocketUdp(FILLP_INT domain, FILLP_INT type, FILLP_INT protocol)
{
    int i;
    size_t sockSize = sizeof(SysIoUdpSock);

    SysIoUdpSock *udpSock = (SysIoUdpSock *)SpungeAlloc(1, sockSize, SPUNGE_ALLOC_TYPE_CALLOC);
    if (udpSock == FILLP_NULL_PTR) {
        goto FAIL;
    }

    udpSock->sysIoSock.ops = &g_udpIo.ops;
    udpSock->connected = FILLP_FALSE;

    FILLP_UNUSED_PARA(type);
    FILLP_UNUSED_PARA(protocol);

    udpSock->udpSock = FILLP_SOCKET(domain, (FILLP_INT)SOCK_DGRAM, 0);
    udpSock->addrType = domain;
    if (udpSock->udpSock == -1) {
        SET_ERRNO(FT_OS_GET_ERRNO);
        FILLP_LOGERR("Can't create udp socket errno=%d", FT_OS_GET_ERRNO);
        goto FAIL;
    }
    FILLP_LOGINF("alloc udp socket %d", udpSock->udpSock);
    if (SysioSetSocketOpt(udpSock) != 0) {
        goto FAIL;
    }
    SysioMaxUdpSockSet(udpSock->udpSock);
    FILLP_FD_SET((FILLP_UINT)udpSock->udpSock, g_udpIo.readSet);

    udpSock->pcbHash = (struct SpungePcbhashbucket *)SpungeAlloc(UDP_HASH_TABLE_SIZE,
        sizeof(struct SpungePcbhashbucket), SPUNGE_ALLOC_TYPE_CALLOC);
    if (udpSock->pcbHash == FILLP_NULL_PTR) {
        FILLP_FD_CLR((FILLP_UINT32)udpSock->udpSock, g_udpIo.readSet);
        FILLP_LOGERR("Failed to allocate memory for pcb hash bucket");
        goto FAIL;
    }
    for (i = 0; i < UDP_HASH_TABLE_SIZE; i++) {
        HLIST_INIT(&udpSock->pcbHash[i].list);
    }

    return (void *)udpSock;
FAIL:
    if (udpSock != FILLP_NULL_PTR) {
        if (udpSock->udpSock >= 0) {
            (void)FILLP_CLOSE(udpSock->udpSock);
            udpSock->udpSock = -1;
        }
        SpungeFree(udpSock, SPUNGE_ALLOC_TYPE_CALLOC);
        udpSock = FILLP_NULL_PTR;
    }

    return (void *)udpSock;
}

static int SysioDestroySocketUdp(void *arg)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;
    if (udpSock->udpSock >= 0) {
        if (g_udpIo.readSet != FILLP_NULL_PTR) {
            FILLP_FD_CLR((FILLP_UINT32)udpSock->udpSock, g_udpIo.readSet);
        }
        (void)FILLP_CLOSE(udpSock->udpSock);
        FILLP_LOGINF("close udp socket %d", udpSock->udpSock);
        udpSock->udpSock = -1;
    }

    udpSock->connected = FILLP_FALSE;
    if (udpSock->pcbHash != FILLP_NULL_PTR) {
        SpungeFree(udpSock->pcbHash, SPUNGE_ALLOC_TYPE_CALLOC);
        udpSock->pcbHash = FILLP_NULL_PTR;
    }
    SpungeFree(udpSock, SPUNGE_ALLOC_TYPE_CALLOC);
    return ERR_OK;
}

static int SysioBindUdp(void *argSock, void *argPcb, FILLP_SOCKADDR *addr, FILLP_UINT16 len)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;

    int err = FILLP_BIND(udpSock->udpSock, addr, (FILLP_INT32)len);
    if (err != ERR_OK) {
        FILLP_LOGERR("Bind error");
        return err;
    }

    FILLP_UNUSED_PARA(argPcb);

    return err;
}

static int SysioConnectUdp(void *argSock, void *argPcb)
{
    FILLP_UINT32 addrHashKey;
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;
#ifdef FILLP_SUPPORT_MP
    struct SpungeRecvHashNode *node = (struct SpungeRecvHashNode *)argPcb;
    if (node->type == FILLP_RECV_HASH_TYPE_FLOW) {
        struct SpungeSubFlow *flow = SpungeSubFlowHashNodeEntry(node);
        addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&flow->remoteAddr);
    } else if (node->type == FILLP_RECV_HASH_TYPE_PCB) {
        struct SpungePcb *pcb = SpungePcbHashNodeEntry(node);
        addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&pcb->remoteAddr);
    } else {
        FILLP_LOGERR("Unsupported message type");
        return ERR_PARAM;
    }

    HlistAddTail(&udpSock->pcbHash[addrHashKey & (UDP_HASH_TABLE_SIZE - 1)].list, &node->hashNode);
#else
    struct SpungePcb *pcb = (struct SpungePcb *)argPcb;
    addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&pcb->remoteAddr);
    HlistAddTail(&udpSock->pcbHash[addrHashKey & (UDP_HASH_TABLE_SIZE - 1)].list, &pcb->hashNode);
#endif
    return ERR_OK;
}

static void SysioRemovePcbUdp(void *argSock, void *argPcb)
{
    FILLP_UINT32 addrHashKey;
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;
    struct SpungePcb *pcb = NULL;
#ifdef FILLP_SUPPORT_MP
    struct SpungeRecvHashNode *recvNode = (struct SpungeRecvHashNode *)argPcb;
#else
    pcb = (struct SpungePcb *)argPcb;
#endif
    if (udpSock->pcbHash == FILLP_NULL_PTR) {
        return;
    }

#ifdef FILLP_SUPPORT_MP
    if (recvNode->type == FILLP_RECV_HASH_TYPE_FLOW) {
        struct SpungeSubFlow *flow = SpungeSubFlowHashNodeEntry(recvNode);
        pcb = (struct SpungePcb *)flow->mpPcb->pcb->spcb;
        addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&flow->remoteAddr);
    } else if (recvNode->type == FILLP_RECV_HASH_TYPE_PCB) {
        pcb = SpungePcbHashNodeEntry(recvNode);
        addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&pcb->remoteAddr);
    } else {
        FILLP_LOGERR("Unsupported message type");
        return;
    }
#else
    addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&pcb->remoteAddr);
#endif

    struct Hlist *pcbHashList = &(udpSock->pcbHash[addrHashKey & (UDP_HASH_TABLE_SIZE - 1)].list);
    struct HlistNode *node = FILLP_NULL_PTR;
    /* Ipv6 is not supported for raw socket so check is not added */
    if ((pcbHashList != FILLP_NULL_PTR) && !HLIST_EMPTY(pcbHashList)) {
        node = HLIST_FIRST(pcbHashList);
        while (node != FILLP_NULL_PTR) {
#ifdef FILLP_SUPPORT_MP
            if (node == &recvNode->hashNode)
#else
            if (node == &pcb->hashNode)
#endif
            {
                break;
            }
            node = node->next;
        }
    }

    if (node != FILLP_NULL_PTR) {
        HlistDelete(pcbHashList, node);
    }

#ifdef FILLP_WIN32
    WinQosRemove((struct FtNetconn *)pcb->conn);
#endif
}

static void SysioAddPcbUdp(void *argSock, void *argPcb)
{
    FILLP_UNUSED_PARA(argSock);
    FILLP_UNUSED_PARA(argPcb);
}

static int SysioCanSockReadUdp(void *arg)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;
    FILLP_INT readable = FILLP_FD_ISSET(udpSock->udpSock, g_udpIo.readableSet);
    udpSock->fdErrorEvent = FillpFuncFdHasError(udpSock->udpSock, g_udpIo.readableSet);
    return readable;
}

static int SysioHandlePacketUdp(
    int msgType,
    void *argSock,
    void *argPcb,
    void *argBuf)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;
    struct SpungePcb *pcb = (struct SpungePcb *)argPcb;

    switch (msgType) {
        case FILLP_PKT_TYPE_CONN_CONFIRM: {
            FILLP_UINT32 addrHashKey = UtilsAddrHashKey((struct sockaddr_in *)&pcb->remoteAddr);
#ifdef FILLP_SUPPORT_MP
            HlistAddTail(&udpSock->pcbHash[addrHashKey & (UDP_HASH_TABLE_SIZE - 1)].list, &pcb->hashNode.hashNode);
#else
            HlistAddTail(&udpSock->pcbHash[addrHashKey & (UDP_HASH_TABLE_SIZE - 1)].list, &pcb->hashNode);
#endif
            break;
        }
        default:
            FILLP_LOGERR("Unsupported message type");
            return ERR_PARAM;
    }

    FILLP_UNUSED_PARA(argBuf);

    return ERR_OK;
}

static int SysioGetSocknameUdp(void *argSock, void *name, void *nameLen)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argSock;
    return FILLP_GETSOCKNAME(udpSock->udpSock, name, nameLen);
}

static int SysioSendPacketUdp(
    int msgType,
    void *argSock,
    void *argPcb,
    void *argBuf)
{
    struct SpungePcb *pcb = (struct SpungePcb*)argPcb;
    struct FtNetconn *conn = (struct FtNetconn *)pcb->conn;

    FILLP_UNUSED_PARA(argSock);

    switch (msgType) {
        case FILLP_PKT_TYPE_DATA: {
            struct NetBuf *sendBuf = (struct NetBuf *)argBuf;
            return pcb->fpcb.sendFunc(conn, sendBuf->p, sendBuf->len + FILLP_HLEN, pcb);
        }

        case FILLP_PKT_TYPE_CONN_REQ: {
            return FillpSendConnReq(&pcb->fpcb);
        }

        default:
            FILLP_LOGERR("Unsupported message type");
            return ERR_PARAM;
    }
}

static struct SpungePcb *SysioGetListenSocketByOssock(
    FILLP_CONST struct SockOsSocket *osSock)
{
    struct HlistNode *node = FILLP_NULL_PTR;
    struct FtSocket *sock = FILLP_NULL_PTR;
    FILLP_INT instIndex = SPUNGE_GET_CUR_INSTANCE()->instIndex;

    if ((instIndex < 0) || (instIndex >= MAX_SPUNGEINSTANCE_NUM)) {
        return FILLP_NULL_PTR;
    }

    node = HLIST_FIRST(&g_udpIo.listenPcbList);
    while (node != FILLP_NULL_PTR) {
        sock = SockEntryListenSocket(node);
        if (osSock == sock->netconn->osSocket[instIndex]) {
            return sock->netconn->pcb;
        }
        node = node->next;
    }

    return FILLP_NULL_PTR;
}

#ifdef FILLP_SUPPORT_MP
static struct SpungePcb *SysioGetSubFlowFromHashNode(
    struct SpungeRecvHashNode *recvNode,
    void **subFlow)
{
    struct SpungePcb *spcb = FILLP_NULL_PTR;
    struct SpungeSubFlow *sSubFlow = FILLP_NULL_PTR;

    if (recvNode->type == FILLP_RECV_HASH_TYPE_FLOW) {
        sSubFlow = SpungeSubFlowHashNodeEntry(recvNode);
        spcb = (struct SpungePcb *)sSubFlow->mpPcb->pcb->spcb;
    } else if (recvNode->type == FILLP_RECV_HASH_TYPE_PCB) {
        spcb = SpungePcbHashNodeEntry(recvNode);
    } else {
        FILLP_LOGERR("Unsupported message type");
        return FILLP_NULL_PTR;
    }

    if ((subFlow != FILLP_NULL_PTR) && (sSubFlow != FILLP_NULL_PTR)) {
        *subFlow = sSubFlow;
    }

    return spcb;
}

static struct SpungePcb *SysioGetSubFlowFromRemoteaddrUdp(
    struct sockaddr *addr,
    FILLP_CONST struct SockOsSocket *osSock,
    FILLP_CONST struct Hlist *list,
    void **subFlow)
{
    struct HlistNode *node = FILLP_NULL_PTR;
    struct sockaddr_in *nodeAddr = FILLP_NULL_PTR;
    struct SpungeRecvHashNode *recvNode = FILLP_NULL_PTR;

    if (list != FILLP_NULL_PTR) {
        node = HLIST_FIRST(list);
        while (node != FILLP_NULL_PTR) {
            recvNode = SpungeRecvHashNodeEntry(node);
            if (recvNode->type == FILLP_RECV_HASH_TYPE_FLOW) {
                struct SpungeSubFlow *subflow = SpungeSubFlowHashNodeEntry(recvNode);
                nodeAddr = (struct sockaddr_in *)&subflow->remoteAddr;
            } else if (recvNode->type == FILLP_RECV_HASH_TYPE_PCB) {
                struct SpungePcb *spcb = SpungePcbHashNodeEntry(recvNode);
                nodeAddr = (struct sockaddr_in *)&spcb->remoteAddr;
            } else {
                FILLP_LOGERR("Unsupported recv hash type:%d", recvNode->type);
                continue;
            }

            if (UtilsAddrMatch((struct sockaddr_in *)addr, nodeAddr)) {
                return SysioGetSubFlowFromHashNode(recvNode, subFlow);
            }

            node = node->next;
        }
    }

    return SysioGetListenSocketByOssock(osSock);
}
#else
static struct SpungePcb *SysioGetPcbFromRemoteaddrUdp(
    struct sockaddr *addr,
    FILLP_CONST struct SockOsSocket *osSock,
    FILLP_CONST struct Hlist *list)
{
    struct HlistNode *node = FILLP_NULL_PTR;
    struct SpungePcb *spcb = FILLP_NULL_PTR;

    if (list != FILLP_NULL_PTR) {
        node = HLIST_FIRST(list);
        while (node != FILLP_NULL_PTR) {
            spcb = SpungePcbHashNodeEntry(node);
            if (UtilsAddrMatch((struct sockaddr_in *)addr, (struct sockaddr_in *)&spcb->remoteAddr)) {
                return spcb;
            }
            spcb = FILLP_NULL_PTR;
            node = node->next;
        }
    }

    /* Now trying to find listen socket */
    return SysioGetListenSocketByOssock(osSock);
}
#endif

static void SysioConnectedUdp(void *argSock, void *argOsSock)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)argOsSock;
    struct FtSocket *sock = (struct FtSocket *)argSock;

    if (FILLP_CONNECT(udpSock->udpSock, (struct sockaddr *)&sock->netconn->pcb->remoteAddr,
        (FILLP_INT32)UtilsAddrValidLength((struct sockaddr_in *)&sock->netconn->pcb->remoteAddr)) == 0) {
        FILLP_LOGDBG("UDP Connect success!!!!");
        udpSock->connected = FILLP_TRUE;
    } else {
        FILLP_LOGERR("UDP Connect Failure !!!!");
    }
}

static FILLP_BOOL SysioGetSockFdErrorEvent(void *arg)
{
    SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;
    return udpSock->fdErrorEvent;
}

static void SysioHandleSockFdErrorEvent(void *arg)
{
    if (g_udpIo.readSet != FILLP_NULL_PTR) {
        SysIoUdpSock *udpSock = (SysIoUdpSock *)arg;
        FILLP_FD_CLR(udpSock->udpSock, g_udpIo.readSet);
        FILLP_LOGERR("fd %d handle error event", udpSock->udpSock);
    }
}

#ifdef FILLP_WIN32
static HANDLE g_winQosHandle = NULL;
static FILLP_INT WinQosHdlInit(void)
{
    QOS_VERSION Version = {1, 0};
    if (!QOSCreateHandle(&Version, &g_winQosHandle)) {
        FILLP_LOGERR("QOSCreateHandle failed, errno = %d !!!!", FtGetErrno());
        return -1;
    }
    FILLP_LOGDBG("Qos handle create success!");
    return ERR_OK;
}

void WinQosHdlDeinit(void)
{
    if (g_winQosHandle == NULL) {
        return;
    }

    if (!QOSCloseHandle(g_winQosHandle)) {
        FILLP_LOGERR("QOSCloseHandle failed, errno = %d", FtGetErrno());
    } else {
        FILLP_LOGDBG("Qos handle close success!");
    }
    g_winQosHandle = NULL;
}

FILLP_INT WinQosAdd(struct FtNetconn *conn)
{
    if (g_winQosHandle == NULL) {
        return ERR_PARAM;
    }
    struct SockOsSocket *osSock = NETCONN_GET_OSSOCK(conn, SPUNGE_GET_CUR_INSTANCE()->instIndex);
    SysIoUdpSock *udpSock = (SysIoUdpSock *)osSock->ioSock;
    if (conn->flowId != 0) {
        if (!QOSSetFlow(g_winQosHandle, conn->flowId, QOSSetTrafficType,
            sizeof(conn->trafficType), &conn->trafficType, 0, NULL)) {
            FILLP_LOGERR("QOSSetFlow failed, errno = %d !!!!", FtGetErrno());
            return -1;
        }
        FILLP_LOGDBG("Qos add success!, conn udpSock %d trafficType %hhu flowId %u",
            udpSock->udpSock, conn->trafficType, conn->flowId);
        return ERR_OK;
    }
    if (!QOSAddSocketToFlow(g_winQosHandle, udpSock->udpSock, (struct sockaddr *)&conn->pcb->remoteAddr,
        conn->trafficType, QOS_NON_ADAPTIVE_FLOW, &conn->flowId)) {
        FILLP_LOGERR("QOSAddSocketToFlow failed, errno = %d !!!!", FtGetErrno());
        return -1;
    }
    FILLP_LOGDBG("Qos add success!, conn udpSock %d trafficType %hhu flowId %u",
        udpSock->udpSock, conn->trafficType, conn->flowId);
    return ERR_OK;
}

void WinQosRemove(struct FtNetconn *conn)
{
    if (g_winQosHandle == NULL || conn->flowId == 0) {
        return;
    }
    struct SockOsSocket *osSock = NETCONN_GET_OSSOCK(conn, SPUNGE_GET_CUR_INSTANCE()->instIndex);
    SysIoUdpSock *udpSock = (SysIoUdpSock *)osSock->ioSock;
    if (!QOSRemoveSocketFromFlow(g_winQosHandle, udpSock->udpSock, conn->flowId, 0)) {
        FILLP_LOGERR("QOSRemoveSocketFromFlow failed, errno = %d", FtGetErrno());
    } else {
        FILLP_LOGDBG("Qos remove success!, conn udpSock %d trafficType %hhu flowId %u",
            udpSock->udpSock, conn->trafficType, conn->flowId);
    }
    conn->trafficType = 0;
    conn->flowId = 0;
}

void NetconnSetWinQos(struct FtNetconn *newConn, const struct FtNetconn *conn)
{
    newConn->trafficType = conn->trafficType;
    newConn->flowId = conn->flowId;
}

#define WIN_QOS_TYPE_VOICE_VAL 0xe0         /* CS7 DSCP 0x38 */
#define WIN_QOS_TYPE_AUDIO_VOICE_VAL 0xa0   /* CS5 DSCP 0x28 */
#define WIN_QOS_TYPE_BACK_GROUND_VAL 0x20   /* CS1 DSCP 0x08 */
#define WIN_QOS_TYPE_BEST_EFFORT_VAL 0x00   /* CS0 DSCP 0x00 */
#define WIN_DSCP_TO_TOS(n) (n << 2)

typedef struct {
    FILLP_UINT8 tosVal;
    QOS_TRAFFIC_TYPE qosType;
} WinTosValToQosType;

/* The 'tosVal' field must be in strictly decending order so that IpTosToQosTrafficType() will function properly */
static const WinTosValToQosType g_qosTrafficType[] = {
    {WIN_QOS_TYPE_VOICE_VAL, QOSTrafficTypeVoice},
    {WIN_QOS_TYPE_AUDIO_VOICE_VAL, QOSTrafficTypeAudioVideo},
    {WIN_QOS_TYPE_BACK_GROUND_VAL, QOSTrafficTypeBackground},
    {WIN_QOS_TYPE_BEST_EFFORT_VAL, QOSTrafficTypeBestEffort},
};

static QOS_TRAFFIC_TYPE IpTosToQosTrafficType(FILLP_CONST void *optVal, socklen_t optLen)
{
    if (optLen == 0) {
        return QOSTrafficTypeBestEffort;
    }
    optLen = (optLen >= sizeof(FILLP_UINT32)) ? sizeof(FILLP_UINT32) : sizeof(FILLP_UINT8);
    FILLP_UINT32 val = 0;
    (void)memcpy_s(&val, sizeof(FILLP_UINT32), optVal, optLen);
    FILLP_UINT8 tos = (FILLP_UINT8)val;
    FILLP_INT i;
    FILLP_UINT8 winTrafficTypelev = sizeof(g_qosTrafficType) / sizeof(WinTosValToQosType);
    for (i = 0; i < winTrafficTypelev; i++) {
        if (tos >= g_qosTrafficType[i].tosVal) {
            return g_qosTrafficType[i].qosType;
        }
    }
    return QOSTrafficTypeBestEffort;
}

FILLP_INT WinQosCheckAndAdd(FILLP_INT level, FILLP_INT optName, FILLP_CONST void *optVal,
    socklen_t optLen, struct FtNetconn *conn)
{
    FILLP_INT err = 0;
    if (level != IPPROTO_IP || optName != IP_TOS) {
        return ERR_OK;
    }
    conn->trafficType = IpTosToQosTrafficType(optVal, optLen);
    if (g_winQosHandle == NULL) {
        err = WinQosHdlInit();
        if (err != ERR_OK) {
            return err;
        }
    }

    if (conn->state == CONN_STATE_CONNECTED) {
        return WinQosAdd(conn);
    }
    return ERR_OK;
}

FILLP_INT WinQosCheckAndGet(FILLP_INT level, FILLP_INT optName, void *optVal,
    FILLP_INT *optLen, const struct FtNetconn *conn)
{
    if (level != IPPROTO_IP || optName != IP_TOS) {
        return ERR_OK;
    }
    if (*optLen <= 0) {
        FILLP_LOGERR("input optLen %d invalid!", *optLen);
        return ERR_PARAM;
    }
    FILLP_UINT32 tosVal = 0;
    if (conn->state != CONN_STATE_CONNECTED) {
        FILLP_INT i;
        FILLP_UINT8 winTrafficTypelev = sizeof(g_qosTrafficType) / sizeof(WinTosValToQosType);
        for (i = 0; i < winTrafficTypelev; i++) {
            if (conn->trafficType == g_qosTrafficType[i].qosType) {
                tosVal = g_qosTrafficType[i].tosVal;
                break;
            }
        }
        if (i == winTrafficTypelev) {
            FILLP_LOGERR("conn trafficType %hhu error!", conn->trafficType);
            return -1;
        }
    } else {
        QOS_PACKET_PRIORITY pro;
        FILLP_INT len = sizeof(pro);
        if (!QOSQueryFlow(g_winQosHandle, conn->flowId, QOSQueryPacketPriority, &len, &pro, 0, NULL)) {
            FILLP_LOGERR("QOSQueryFlow failed!, conn trafficType %hhu flowId %u, errno = %d",
                conn->trafficType, conn->flowId, FtGetErrno());
            return -1;
        }
        tosVal = WIN_DSCP_TO_TOS(pro.ConformantDSCPValue);
    }
    if (*optLen >= sizeof(FILLP_UINT32)) {
        *(FILLP_UINT32 *)optVal = tosVal;
        *optLen = sizeof(FILLP_UINT32);
    } else {
        *(FILLP_UINT8 *)optVal = (FILLP_UINT8)tosVal;
        *optLen = sizeof(FILLP_UINT8);
    }

    return ERR_OK;
}

#endif /* FILLP_WIN32 */

#ifdef __cplusplus
}
#endif
