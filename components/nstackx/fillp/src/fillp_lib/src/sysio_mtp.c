/*
 * Copyright (c) 2025~2026 Huawei Device Co., Ltd.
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

#include "sysio_mtp.h"
#ifdef FILLP_LINUX
#include <stdio.h>
#include <sys/types.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <string.h>
#include <arpa/inet.h>
#endif

#include "fillp_common.h"
#include "nstackx_mintp.h"
#include "fillp_cookie.h"

#ifdef __cplusplus
extern "C" {
#endif

void InitMtpManager(struct FillpPcb *pcb)
{
    (void)memset_s(&pcb->mtpManager, sizeof(pcb->mtpManager), 0, sizeof(pcb->mtpManager));
    pcb->mtpManager.sockfd = INVALID_SOCKET;
    pcb->mtpManager.isLocalCreateMtp = FILLP_FALSE;
}

void InitMtpConnect(struct FtNetconn *conn)
{
    (void)memset_s(&conn->mtpConnect, sizeof(conn->mtpConnect), 0, sizeof(conn->mtpConnect));
    conn->mtpConnect.mtpfd = INVALID_SOCKET;
    conn->mtpConnect.peerSupportMtp = FILLP_FALSE;
}

void FillpCloseLocalMtpSocket(struct FillpPcb *pcb)
{
    if (pcb->mtpManager.sockfd != INVALID_SOCKET) {
        if (close(pcb->mtpManager.sockfd) != 0) {
            FILLP_LOGERR("mintp close fd failed, errno:%d", FtGetErrno());
        }
    }

    (void)memset_s(&pcb->mtpManager, sizeof(pcb->mtpManager), 0, sizeof(pcb->mtpManager));
    pcb->mtpManager.sockfd = INVALID_SOCKET;
    pcb->mtpManager.isLocalCreateMtp = FILLP_FALSE;
    FILLP_LOGINF("mintp close local socket success");
}

static int32_t FillpMtpBind(int32_t mtpSocket, struct sockaddr_in *inAddr)
{
    FILLP_BOOL isIp4 = inAddr->sin_family == AF_INET;
    struct sockaddr_mtp tmpAddr;

    (void)memset_s(&tmpAddr, sizeof(tmpAddr), 0, sizeof(tmpAddr));
    tmpAddr.sa_family = inAddr->sin_family;
    tmpAddr.port = 0;
    tmpAddr.type = isIp4 ? MTP_ADDR_TYPE_IPV4 : MTP_ADDR_TYPE_IPV6;
    if (isIp4) {
        tmpAddr.ip.addr = inAddr->sin_addr.s_addr;
    } else {
        struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)inAddr;
        tmpAddr.ip6.flowinfo = addr6->sin6_flowinfo;
        tmpAddr.ip6.scope = addr6->sin6_scope_id;
        (void)memcpy_s(tmpAddr.ip6.addr, sizeof(tmpAddr.ip6.addr), &addr6->sin6_addr, sizeof(addr6->sin6_addr));
    }

    socklen_t addrlen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(tmpAddr);
    return bind(mtpSocket, (struct sockaddr *)&tmpAddr, addrlen);
}

static FILLP_INT32 SetMintpSocketNonBlocking(int mtpSocket)
{
#ifdef FILLP_LINUX
    FILLP_INT flags = fcntl(mtpSocket, F_GETFL, 0);
    if (flags < 0) {
        FILLP_LOGERR("get mintp socket flags failed, errno:%d", FtGetErrno());
        return FILLP_FAILURE;
    }
    flags = (FILLP_INT)(((FILLP_UINT)flags | (FILLP_UINT)O_NONBLOCK));
    if (fcntl(mtpSocket, F_SETFL, flags) < 0) {
        FILLP_LOGERR("set mintp socket flags failed, errno:%d", FtGetErrno());
        return FILLP_FAILURE;
    }
    return FILLP_SUCCESS;
#else
    return FILLP_FAILURE;
#endif
}

static FILLP_INT32 SetMintpSocketBlocking(int mtpSocket)
{
#ifdef FILLP_LINUX
    FILLP_INT flags = fcntl(mtpSocket, F_GETFL, 0);
    if (flags < 0) {
        FILLP_LOGERR("get mintp socket flags failed, errno:%d", FtGetErrno());
        return FILLP_FAILURE;
    }
    flags = (FILLP_INT)(((FILLP_UINT)flags & ~(FILLP_UINT)O_NONBLOCK));
    if (fcntl(mtpSocket, F_SETFL, flags) < 0) {
        FILLP_LOGERR("set mintp socket flags failed, errno:%d", FtGetErrno());
        return FILLP_FAILURE;
    }
    return FILLP_SUCCESS;
#else
    return FILLP_FAILURE;
#endif
}

#ifndef WIN32
static void SetDetTp(int mtpSocket)
{
#ifdef FILLP_LINUX
    FILLP_INT trans_type = 1;
    FILLP_INT ret = setsockopt(mtpSocket, SOL_MTP, MTP_TRANS_TYPE, &trans_type, sizeof(trans_type));
    if (ret < 0) {
        FILLP_LOGERR("mintp fd:%d, set detTp failed, errno:%d", mtpSocket, FtGetErrno());
    }
#else
    (void)mtpSocket;
#endif
}
#endif

static FILLP_INT32 FillpCreateMtpSocket(struct FillpPcb *pcb, struct sockaddr_in *inAddr)
{
    struct FtSocket *sock = FILLP_GET_SOCKET(pcb);
    if (sock->enableMtp == FILLP_FALSE) {
        FILLP_LOGINF("sock %d not enable mintp", sock->index);
        return FILLP_FAILURE;
    }
    int32_t mtp_sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_MINTP);
    if (mtp_sockfd == INVALID_SOCKET) {
        FILLP_LOGERR("mintp socket create fail, error :%d", FtGetErrno());
        return FILLP_FAILURE;
    }
    FILLP_LOGINF("local support mintp, create fd :%d", mtp_sockfd);

    int32_t ret = FillpMtpBind(mtp_sockfd, inAddr);
    if (ret < 0) {
        FILLP_LOGERR("Failed to bind mintp socket, error :%d", FtGetErrno());
        goto FAIL_SOCKET;
    }

    socklen_t len = (socklen_t)sizeof(pcb->mtpManager.localAddr);
    struct sockaddr_mtp *localAddr = &(pcb->mtpManager.localAddr);

    ret = getsockname(mtp_sockfd, (struct sockaddr *)localAddr, &len);
    if (ret != 0) {
        FILLP_LOGERR("Failed to get mintp socket name! errno :%d", FtGetErrno());
        goto FAIL_SOCKET;
    }

    FILLP_LOGINF("mintp bind success, local port:%u", pcb->mtpManager.localAddr.port);

    if (SetMintpSocketNonBlocking(mtp_sockfd) == FILLP_FAILURE) {
        goto FAIL_SOCKET;
    }

#ifndef WIN32
    if (sock->enableDetTp) {
        SetDetTp(mtp_sockfd);
    }
#endif

    pcb->mtpManager.sockfd = mtp_sockfd;
    return FILLP_SUCCESS;

FAIL_SOCKET:
    FillpCloseLocalMtpSocket(pcb);
    return FILLP_FAILURE;
}

void FillpCreateMtpClient(struct FillpPcb *pcb, struct sockaddr_in *inAddr)
{
    if (pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("fpcb is null");
        return;
    }
    if (inAddr == FILLP_NULL_PTR) {
        FILLP_LOGERR("inAddr is null");
        return;
    }
    if (pcb->mtpManager.isLocalCreateMtp) {
        FILLP_LOGINF("mintp client already create");
        return;
    }
    if (FillpCreateMtpSocket(pcb, inAddr) != FILLP_SUCCESS) {
        return;
    }
    pcb->mtpManager.isLocalCreateMtp = FILLP_TRUE;
}

void FillpCreateMtpServer(struct FillpPcb *pcb, struct sockaddr_in *inAddr)
{
    if (pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("fpcb is null");
        return;
    }
    if (inAddr == FILLP_NULL_PTR) {
        FILLP_LOGERR("inAddr is null");
        return;
    }
    if (pcb->mtpManager.isLocalCreateMtp) {
        FILLP_LOGINF("mintp server already create");
        return;
    }
    if (FillpCreateMtpSocket(pcb, inAddr) != FILLP_SUCCESS) {
        return;
    }
    if (listen(pcb->mtpManager.sockfd, MTP_LISTEN_NUM) != 0) {
        FILLP_LOGERR("Failed to listen mintp server errno :%d", FtGetErrno());
        FillpCloseLocalMtpSocket(pcb);
        return;
    }

    pcb->mtpManager.isLocalCreateMtp = FILLP_TRUE;
}

FILLP_BOOL IsLocalSupportMtp(const struct FillpPcb *pcb)
{
    return pcb->mtpManager.isLocalCreateMtp;
}

void CheckClientSupportMtp(struct FtNetconn *conn)
{
    if (conn->mtpConnect.peerSupportMtp) {
        FILLP_LOGINF("client support mintp");
        if (conn->pcb == FILLP_NULL_PTR) {
            FILLP_LOGERR("spcb is null");
            return;
        }
        FillpCreateMtpServer(&conn->pcb->fpcb, (struct sockaddr_in *)&conn->pcb->localAddr);
    } else {
        FILLP_LOGINF("client not support mintp");
    }
}

void MtpServerAcceptPrepare(struct FillpPcb *pcb)
{
    if (pcb->mtpManager.sockfd == INVALID_SOCKET) {
        FILLP_LOGINF("maybe not support mintp");
        return;
    }
    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    if (conn->mtpConnect.mtpfd != INVALID_SOCKET) {
        FILLP_LOGINF("mintp server already accept, fd:%d", conn->mtpConnect.mtpfd);
        return;
    }
    struct SpungeInstance *inst = SPUNGE_GET_CUR_INSTANCE();
    if (inst == FILLP_NULL_PTR) {
        FILLP_LOGERR("mintp get inst failed");
        FillpCloseLocalMtpSocket(pcb);
        return;
    }
    pcb->mtpManager.isServer = FILLP_TRUE;
    inst->mintpPcb = pcb;
    if (g_udpIo.maxUdpSock < pcb->mtpManager.sockfd) {
        g_udpIo.maxUdpSock = pcb->mtpManager.sockfd;
    }
    FILLP_FD_SET((FILLP_UINT)pcb->mtpManager.sockfd, g_udpIo.readSet);
    FILLP_LOGINF("mintp wait client accept");
    pcb->mtpConnectTimerNode.interval = MINTP_CONNECT_TIME;
    FillpEnableMtpConnectTimer(pcb);
}

static void MtpClientConnect(struct FtNetconn *conn, struct FillpPcb *pcb, struct sockaddr_in *serverAddr)
{
    if (conn->mtpConnect.mtpfd != INVALID_SOCKET) {
        FILLP_LOGINF("mintp client already connect, fd:%u", conn->mtpConnect.mtpfd);
        return;
    }
    FILLP_BOOL isIp4 = serverAddr->sin_family == AF_INET;
    struct sockaddr_mtp tmpAddr;
    tmpAddr.sa_family = serverAddr->sin_family;
    tmpAddr.port = conn->mtpConnect.peerAddr.port;
    tmpAddr.type = isIp4 ? MTP_ADDR_TYPE_IPV4 : MTP_ADDR_TYPE_IPV6;
    if (isIp4) {
        tmpAddr.ip.addr = serverAddr->sin_addr.s_addr;
    } else {
        struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)serverAddr;
        tmpAddr.ip6.flowinfo = addr6->sin6_flowinfo;
        tmpAddr.ip6.scope = addr6->sin6_scope_id;
        (void)memcpy_s(tmpAddr.ip6.addr, sizeof(tmpAddr.ip6.addr), &addr6->sin6_addr, sizeof(addr6->sin6_addr));
    }

    socklen_t addrlen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(tmpAddr); /* avoid HM kernel failure */

    int32_t ret = connect(pcb->mtpManager.sockfd, (struct sockaddr *)&tmpAddr, addrlen);
    if (ret < 0) {
        if (errno != EINPROGRESS) {
            FILLP_LOGERR("mintp connect errno, %d", FtGetErrno());
            goto FAIL_CONNECT;
        }
    }
    struct SpungeInstance *inst = SPUNGE_GET_CUR_INSTANCE();
    if (inst == FILLP_NULL_PTR) {
        FILLP_LOGERR("mintp get inst failed");
        goto FAIL_CONNECT;
    }
    pcb->mtpManager.isServer = FILLP_FALSE;
    inst->mintpPcb = pcb;
    if (g_udpIo.maxUdpSock < pcb->mtpManager.sockfd) {
        g_udpIo.maxUdpSock = pcb->mtpManager.sockfd;
    }
    FillpFuncWriteFdSet((FILLP_UINT)(pcb->mtpManager.sockfd));
    FILLP_LOGINF("connect send, mintp wait server ack");
    pcb->mtpConnectTimerNode.interval = MINTP_CONNECT_TIME;
    FillpEnableMtpConnectTimer(pcb);
    return;
FAIL_CONNECT:
    FillpCloseLocalMtpSocket(pcb);
}

void CheckServerSupportMtp(struct FtNetconn *conn)
{
    if (conn->mtpConnect.peerSupportMtp) {
        FILLP_LOGINF("server support mintp");
        if (conn->pcb == FILLP_NULL_PTR) {
            FILLP_LOGERR("spcb is null");
            return;
        }
        MtpClientConnect(conn, &conn->pcb->fpcb, (struct sockaddr_in *)&conn->pcb->remoteAddr);
    } else {
        FILLP_LOGINF("server not support mintp");
        if (conn->pcb == FILLP_NULL_PTR) {
            FILLP_LOGERR("spcb is null");
            return;
        }
        FillpCloseLocalMtpSocket(&conn->pcb->fpcb);
    }
}

static FILLP_BOOL CheckAcceptSuccess(struct FtNetconn *conn, struct sockaddr_mtp *accepttAddr, int32_t client_sockfd)
{
    if (client_sockfd == INVALID_SOCKET) {
        FILLP_LOGERR("mintp accept return errno: %d", FtGetErrno());
        return FILLP_FALSE;
    }
    struct sockaddr_mtp *clientAddr = &(conn->mtpConnect.peerAddr);
    if (clientAddr->port != accepttAddr->port) {
        FILLP_LOGERR("mintp port not match, peer port: %u, accept port:%u", clientAddr->port, accepttAddr->port);
        close(client_sockfd);
        return FILLP_FALSE;
    }
    for (int i = 0; i < MIP_MAC_LENGTH; i++) {
        if (clientAddr->mac.addr[i] != accepttAddr->mac.addr[i]) {
            FILLP_LOGERR("mintp mac addr not match");
            close(client_sockfd);
            return FILLP_FALSE;
        }
    }
    return FILLP_TRUE;
}

static void MtpServerAccept(struct FillpPcb *pcb)
{
    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    if (conn->mtpConnect.mtpfd != INVALID_SOCKET) {
        FILLP_LOGINF("mintp server already accept, fd:%d", conn->mtpConnect.mtpfd);
        return;
    }
    struct sockaddr_mtp clientAddr;
    socklen_t addrLen = (socklen_t)sizeof(clientAddr);

    (void)memset_s(&clientAddr, addrLen, 0, addrLen);
    int32_t client_mtp_sockfd = accept(pcb->mtpManager.sockfd, (struct sockaddr *)&clientAddr, &addrLen);

    if (CheckAcceptSuccess(conn, &clientAddr, client_mtp_sockfd)) {
        FillpDisableMtpConnectTimer(pcb);
        struct FtSocket *sock = (struct FtSocket *)conn->sock;
        FILLP_LOGINF("mintp accept success, release connmintpBlockSem");
        (void)SYS_ARCH_SEM_POST(&sock->connmintpBlockSem);

        conn->mtpConnect.mtpfd = client_mtp_sockfd;
        SetMintpSocketBlocking(conn->mtpConnect.mtpfd);
        FILLP_FD_CLR((FILLP_UINT)pcb->mtpManager.sockfd, g_udpIo.readSet);
        if (g_udpIo.maxUdpSock < client_mtp_sockfd) {
            g_udpIo.maxUdpSock = client_mtp_sockfd;
        }
        FILLP_FD_SET((FILLP_UINT)client_mtp_sockfd, g_udpIo.readSet);
        struct SpungeInstance *inst = SPUNGE_GET_CUR_INSTANCE();
        inst->mintpConn = conn;
        FILLP_LOGINF("mintp accept success, client fd: %d, client port:%u, client ftsock index: %d",
            client_mtp_sockfd, clientAddr.port, sock->index);
    }
}

static void MtpClientConnectSuccess(struct FillpPcb *pcb)
{
    FillpDisableMtpConnectTimer(pcb);
    struct FtNetconn *conn = FILLP_GET_CONN(pcb);
    if (conn->mtpConnect.mtpfd != INVALID_SOCKET) {
        FILLP_LOGINF("mintp client already connect, fd:%d", conn->mtpConnect.mtpfd);
        return;
    }
    struct FtSocket *sock = (struct FtSocket *)conn->sock;
    FILLP_LOGINF("mintp connect success, release connmintpBlockSem");
    (void)SYS_ARCH_SEM_POST(&sock->connmintpBlockSem);

    FILLP_FD_CLR((FILLP_UINT)pcb->mtpManager.sockfd, g_udpIo.readSet);
    conn->mtpConnect.mtpfd = pcb->mtpManager.sockfd;

    SetMintpSocketBlocking(conn->mtpConnect.mtpfd);

    FILLP_LOGINF("mintp connect success, client fd: %d, client ftsock index: %d",
        conn->mtpConnect.mtpfd, sock->index);
}

void CheckMtpCanReadOrWrite(struct SpungeInstance *inst)
{
    if (inst == FILLP_NULL_PTR || inst->mintpPcb == FILLP_NULL_PTR) {
        return;
    }
    if (inst->mintpPcb->mtpManager.sockfd == INVALID_SOCKET) {
        return;
    }
    struct FtNetconn *conn = inst->mintpConn;
    int mtpfd = inst->mintpPcb->mtpManager.sockfd;

    if (conn != FILLP_NULL_PTR && conn->mtpConnect.mtpfd != INVALID_SOCKET) {
        mtpfd = conn->mtpConnect.mtpfd;
        if (FILLP_FD_ISSET(mtpfd, g_udpIo.readableSet) != 0) {
            SpungeEpollEventCallback((struct FtSocket *)conn->sock, (FILLP_INT)SPUNGE_EPOLLIN, 1);
        }
    } else if (FILLP_FD_ISSET(mtpfd, g_udpIo.readableSet) != 0) {
        FILLP_LOGINF("mintp can read connect");
        MtpServerAccept(inst->mintpPcb);
    } else if (FillpFuncFdCanWrite(mtpfd)) {
        FILLP_LOGINF("mintp can write connect");
        MtpClientConnectSuccess(inst->mintpPcb);
    }
    if (FillpFuncFdHasError(mtpfd, g_udpIo.readableSet)) {
        FILLP_FD_CLR((FILLP_UINT)mtpfd, g_udpIo.readSet);

        if (conn != FILLP_NULL_PTR && conn->mtpConnect.mtpfd != INVALID_SOCKET) {
            if (close(conn->mtpConnect.mtpfd) != 0) {
                FILLP_LOGERR("close fd failed, errno:%d", FtGetErrno());
            } else if (inst->mintpPcb->mtpManager.sockfd == conn->mtpConnect.mtpfd) {
                inst->mintpPcb->mtpManager.sockfd = INVALID_SOCKET;
            }
            conn->mtpConnect.mtpfd = INVALID_SOCKET;
            inst->mintpConn = FILLP_NULL_PTR;
            FILLP_LOGERR("mintp error after connect");
        } else {
            FILLP_LOGERR("mintp error before connect");
        }
        FillpCloseLocalMtpSocket(inst->mintpPcb);
        inst->mintpPcb = FILLP_NULL_PTR;
    }
}

FILLP_BOOL CheckMtpSocketReady(FILLP_INT sockIndex)
{
    struct FtSocket *sock = SockGetSocket(sockIndex);
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is null");
        return FILLP_FALSE;
    }
    struct FtNetconn *conn = sock->netconn;
    if (conn == FILLP_NULL_PTR) {
        FILLP_LOGERR("conn is null");
        return FILLP_FALSE;
    }
    if (conn->pcb == FILLP_NULL_PTR) {
        FILLP_LOGERR("spcb is null");
        return FILLP_FALSE;
    }
    if (conn->pcb->fpcb.mtpManager.sockfd == INVALID_SOCKET) {
        FILLP_LOGDBG("fd is invalid, maybe not support mintp or connection is close");
        return FILLP_FALSE;
    }

    return FILLP_TRUE;
}

FILLP_INT FillpMintpSend(FILLP_INT sockIndex, void *data, FILLP_SIZE_T length)
{
    struct FtSocket *sock = SockGetSocket(sockIndex);
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is null");
        return -1;
    }
    struct FtNetconn *conn = sock->netconn;
    if (conn == FILLP_NULL_PTR) {
        FILLP_LOGERR("conn is null");
        return -1;
    }
    int32_t sockfd = conn->mtpConnect.mtpfd;
    if (sockfd == INVALID_SOCKET) {
        FILLP_LOGERR("fd is invalid, maybe mintp connection is not ready or close");
        return -1;
    }

    size_t offset = 0;
    do {
        int sendLen = (int)(length - offset);
        if (sendLen > MTP_MAX_SEND_LENGTH) {
            sendLen = MTP_MAX_SEND_LENGTH;
        }
        int sendRet = (int)send(sockfd, ((FILLP_UINT8 *)data) + offset, sendLen, 0);
        if (sendRet < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                continue;
            }
            FILLP_LOGERR("send failed, errno:%d", FtGetErrno());
            return -1;
        } else if (sendRet == 0) {
            return -1;
        }
        offset += (size_t)sendRet;
    } while (offset < length);
    FILLP_LOGINF("send success, len:%d", (int)length);
    return (FILLP_INT)length;
}

FILLP_INT FillpMintpRecv(FILLP_INT sockIndex, void *data, FILLP_SIZE_T length)
{
    struct FtSocket *sock = SockGetSocket(sockIndex);
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is null");
        return -1;
    }
    struct FtNetconn *conn = sock->netconn;
    if (conn == FILLP_NULL_PTR) {
        FILLP_LOGERR("conn is null");
        return -1;
    }

    int32_t sockfd = conn->mtpConnect.mtpfd;
    if (sockfd == INVALID_SOCKET) {
        FILLP_LOGERR("fd is invalid, maybe mintp connection is close");
        return -1;
    }

    int recvRet = (int)recv(sockfd, data, length, 0);
    if (recvRet < 0) {
        FILLP_LOGERR("recv failed, errno:%d", FtGetErrno());
        return -1;
    }
    FILLP_LOGINF("recv success, len:%d", (int)length);
    return recvRet;
}

void FillpMintpClose(FILLP_INT sockIndex)
{
    struct FtSocket *sock = SockGetSocket(sockIndex);
    if (sock == FILLP_NULL_PTR) {
        FILLP_LOGERR("sock is null");
        return;
    }
    struct FtNetconn *conn = sock->netconn;
    if (conn == FILLP_NULL_PTR) {
        FILLP_LOGERR("conn is null");
        return;
    }

    int32_t sockfd = conn->mtpConnect.mtpfd;
    if (sockfd == INVALID_SOCKET) {
        FILLP_LOGERR("fd is invalid, maybe mintp connection is close");
        return ;
    }

    FILLP_FD_CLR((FILLP_UINT)sockfd, g_udpIo.readSet);
    if (close(sockfd) != 0) {
        FILLP_LOGERR("close fd failed, errno:%d", FtGetErrno());
    } else if (conn->pcb != FILLP_NULL_PTR) {
        struct FillpPcb *pcb = &conn->pcb->fpcb;
        if (sockfd == pcb->mtpManager.sockfd) {
            pcb->mtpManager.sockfd = INVALID_SOCKET;
        }
    }
    conn->mtpConnect.mtpfd = INVALID_SOCKET;

    if (conn->pcb != FILLP_NULL_PTR) {
        FillpCloseLocalMtpSocket(&conn->pcb->fpcb);
    }

    struct SpungeInstance *inst = SPUNGE_GET_CUR_INSTANCE();
    if (inst != FILLP_NULL_PTR) {
        inst->mintpConn = FILLP_NULL_PTR;
        inst->mintpPcb = FILLP_NULL_PTR;
    }
}

#ifdef __cplusplus
}
#endif
