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

#include "nstackx_socket.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "nstackx_util.h"
#include "nstackx_dev.h"
#include "locale.h"
#include "securec.h"

#define NSTACKX_MAX_LISTEN_NUMBER 3
#define NSTACKX_TCP_SOCKET_BUFFER_SIZE (8 * 1024 * 1024)

#define TAG "nStackXSocket"

#ifndef NSTACKX_WITH_LITEOS_M
void CloseSocket(Socket *socket)
{
    if (socket == NULL) {
        return;
    }
    CloseSocketInner(socket->sockfd);
    socket->sockfd = INVALID_SOCKET;
    free(socket);
}
#endif

#if !defined(NSTACKX_WITH_LITEOS)
static void GetTcpSocketBufSize(SocketDesc fd)
{
    int32_t ret;
    int32_t bufSize;
    socklen_t optLen = sizeof(bufSize);

    ret = getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &bufSize, &optLen);
    if (ret < 0) {
        LOGE(TAG, "getsockopt SO_SNDBUF failed");
        return;
    }
    LOGD(TAG, "SO_SNDBUF = %d", bufSize);

    ret = getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &bufSize, &optLen);
    if (ret < 0) {
        LOGE(TAG, "getsockopt SO_RCVBUF failed");
        return;
    }
    LOGD(TAG, "SO_RCVBUF = %d", bufSize);
}

static int32_t SetTcpSocketBufSize(SocketDesc fd, int32_t bufSize)
{
    int32_t ret;
    socklen_t optLen = sizeof(bufSize);

    if (bufSize < 0) {
        return NSTACKX_EFAILED;
    }

    GetTcpSocketBufSize(fd);
    ret = setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &bufSize, optLen);
    if (ret < 0) {
        LOGE(TAG, "setsockopt SO_SNDBUF failed");
        return NSTACKX_EFAILED;
    }
    LOGD(TAG, "setsockopt SO_SNDBUF = %d", bufSize);

    ret = setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &bufSize, optLen);
    if (ret < 0) {
        LOGE(TAG, "setsockopt SO_RCVBUF failed");
        return NSTACKX_EFAILED;
    }
    LOGD(TAG, "setsockopt SO_RCVBUF = %d", bufSize);
    GetTcpSocketBufSize(fd);
    return NSTACKX_EOK;
}
#endif

static void GetTcpSocketAddr(Socket *socket, const struct sockaddr_in *sockAddr)
{
    socklen_t addrLen = sizeof(struct sockaddr_in6);
    int32_t err = getsockname(socket->sockfd, (struct sockaddr *)&socket->srcAddr6, &addrLen);
    if (err != 0) {
        LOGE(TAG, "getsockname failed %d", GetErrno());
    }

    if (sockAddr->sin_family == AF_INET) {
        socket->dstAddr = *sockAddr;
    } else if (sockAddr->sin_family == AF_INET6) {
        socket->dstAddr6 = *(const struct sockaddr_in6 *)sockAddr;
    }
}

static int32_t ConnectTcpServerWithTargetDev(Socket *clientSocket, const struct sockaddr_in *sockAddr,
                                             const char *localInterface, uint8_t blockConnect)
{
    socklen_t addrLen = sockAddr->sin_family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);

    clientSocket->sockfd = socket(sockAddr->sin_family, SOCK_STREAM, 0);
    if (clientSocket->sockfd == INVALID_SOCKET) {
        LOGE(TAG, "socket create failed, error :%d", GetErrno());
        return NSTACKX_EFAILED;
    }
#if !defined(NSTACKX_WITH_LITEOS)
    if (SetTcpSocketBufSize(clientSocket->sockfd, NSTACKX_TCP_SOCKET_BUFFER_SIZE) != NSTACKX_EOK) {
        LOGE(TAG, "set socket buf failed");
        goto FAIL_SOCKET;
    }
#endif

    // connect is blocked by default. if blockConnect is NSTACKX_FALSE, set connect as nonblock
    if (blockConnect == NSTACKX_FALSE && SetSocketNonBlock(clientSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed");
        goto FAIL_SOCKET;
    }

    if (sockAddr->sin_family == AF_INET) {
        if (localInterface == NULL) {
            BindToDevInTheSameLan(clientSocket->sockfd, sockAddr);
        } else {
            LOGI(TAG, "bind to target interface %s", localInterface);
            if (BindToTargetDev(clientSocket->sockfd, localInterface) != NSTACKX_EOK) {
                LOGE(TAG, "can't bind to target interface %s", localInterface);
            } else {
                LOGI(TAG, "bind to target interface %s successfully", localInterface);
            }
        }
    }
    LOGI(TAG, "start to connect");
    int32_t ret = connect(clientSocket->sockfd, (struct sockaddr *)sockAddr, addrLen);
    if (ret != 0 && !SocketOpInProgress()) {
        LOGE(TAG, "connect error, %d", GetErrno());
        goto FAIL_SOCKET;
    }
    LOGI(TAG, "connect success");

    // after blocked connect, set nonblock to send & recv
    if (blockConnect == NSTACKX_TRUE && SetSocketNonBlock(clientSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed");
        goto FAIL_SOCKET;
    }

    GetTcpSocketAddr(clientSocket, sockAddr);
    return NSTACKX_EOK;

FAIL_SOCKET:
    CloseSocketInner(clientSocket->sockfd);
    clientSocket->sockfd = INVALID_SOCKET;
    return NSTACKX_EFAILED;
}

static int32_t ConnectUdpServerWithTargetDev(Socket *clientSocket, const struct sockaddr_in *sockAddr,
                                             const char *localInterface)
{
    socklen_t addrLen = sockAddr->sin_family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);

    clientSocket->sockfd = socket(sockAddr->sin_family, SOCK_DGRAM, 0);
    if (clientSocket->sockfd == INVALID_SOCKET) {
        LOGE(TAG, "socket create failed, error :%d", GetErrno());
        return NSTACKX_EFAILED;
    }
    if (SetSocketNonBlock(clientSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed");
        goto FAIL_SOCKET;
    }

    if (sockAddr->sin_family == AF_INET) {
        if (localInterface == NULL) {
            BindToDevInTheSameLan(clientSocket->sockfd, sockAddr);
        } else {
            if (BindToTargetDev(clientSocket->sockfd, localInterface) != NSTACKX_EOK) {
                LOGE(TAG, "can't bind to target interface %s", localInterface);
            } else {
                LOGI(TAG, "bind to target interface %s successfully", localInterface);
            }
        }
    }
    LOGI(TAG, "connect to peer, port=%#x", sockAddr->sin_port);
    int32_t ret = connect(clientSocket->sockfd, (struct sockaddr *)sockAddr, addrLen);
    if (ret != 0) {
        LOGE(TAG, "connect to udp server failed %d", GetErrno());
        goto FAIL_SOCKET;
    }

    ret = getsockname(clientSocket->sockfd, (struct sockaddr *)&clientSocket->srcAddr, &addrLen);
    if (ret != 0) {
        LOGE(TAG, "getsockname failed %d", GetErrno());
        goto FAIL_SOCKET;
    }
    if (sockAddr->sin_family == AF_INET) {
        clientSocket->dstAddr = *sockAddr;
    } else {
        clientSocket->dstAddr6 = *(struct sockaddr_in6 *)sockAddr;
    }
    return NSTACKX_EOK;
FAIL_SOCKET:
    CloseSocketInner(clientSocket->sockfd);
    clientSocket->sockfd = INVALID_SOCKET;
    return NSTACKX_EFAILED;
}

static int32_t SetSocketReuse(Socket *serverSocket, int32_t *reuse)
{
    int optName;
#if defined(_WIN32) || defined(_WIN64)
    optName = SO_REUSEADDR;
#else
    optName = SO_REUSEPORT;
#endif
    if (setsockopt(serverSocket->sockfd, SOL_SOCKET, optName, reuse, sizeof(int32_t)) != 0) {
        return -1;
    }
    return 0;
}

static int32_t CreateTcpServer(Socket *serverSocket, const struct sockaddr_in *sockAddr)
{
    int32_t reuse = 1;
    socklen_t len = sockAddr->sin_family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);

    serverSocket->sockfd = socket(sockAddr->sin_family, SOCK_STREAM, 0);
    if (serverSocket->sockfd == INVALID_SOCKET) {
        LOGE(TAG, "create socket failed, error :%d", GetErrno());
        return NSTACKX_EFAILED;
    }
    if (SetSocketNonBlock(serverSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed, error :%d", GetErrno());
        goto FAIL_SOCKET;
    }
    if (SetSocketReuse(serverSocket, &reuse) != 0) {
        LOGE(TAG, "Failed to set server socket! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (bind(serverSocket->sockfd, (struct sockaddr *)sockAddr, len) != 0) {
        LOGE(TAG, "Failed to bind socket error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (sockAddr->sin_family == AF_INET) {
        if (sockAddr->sin_addr.s_addr != 0 &&
            BindToDevice(serverSocket->sockfd, sockAddr) != NSTACKX_EOK) {
            LOGE(TAG, "Failed to bind socket to device");
        }
    }

    if (getsockname(serverSocket->sockfd, (struct sockaddr *)&(serverSocket->srcAddr), &len) != 0) {
        LOGE(TAG, "Failed to get socket name! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (listen(serverSocket->sockfd, NSTACKX_MAX_LISTEN_NUMBER) != 0) {
        LOGE(TAG, "Failed to listen TCP port! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    return NSTACKX_EOK;
FAIL_SOCKET:
    CloseSocketInner(serverSocket->sockfd);
    serverSocket->sockfd = INVALID_SOCKET;
    return NSTACKX_EFAILED;
}

static int32_t CreateUdpServer(Socket *serverSocket, const struct sockaddr_in *sockAddr)
{
    int32_t reuse = 1;
    if (sockAddr == NULL) {
        LOGE(TAG, "sockAddr is null");
        return NSTACKX_EFAILED;
    }

    socklen_t len = sockAddr->sin_family == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);
    serverSocket->sockfd = socket(sockAddr->sin_family, SOCK_DGRAM, 0);
    if (serverSocket->sockfd == INVALID_SOCKET) {
        LOGE(TAG, "create socket failed, error :%d", GetErrno());
        return NSTACKX_EFAILED;
    }

    if (SetSocketNonBlock(serverSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed, error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (SetSocketReuse(serverSocket, &reuse) != 0) {
        LOGE(TAG, "Failed to set server socket! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    LOGI(TAG, "To bind, sockAddr port: %#x", sockAddr->sin_port);
    if (bind(serverSocket->sockfd, (struct sockaddr *)sockAddr, len) != 0) {
        LOGE(TAG, "Failed to bind socket, error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    if (sockAddr->sin_family == AF_INET) {
        if (sockAddr->sin_addr.s_addr != 0 &&
            BindToDevice(serverSocket->sockfd, sockAddr) != NSTACKX_EOK) {
            LOGE(TAG, "Failed to bind socket to device");
        }
    }

    if (getsockname(serverSocket->sockfd, (struct sockaddr *)(&serverSocket->srcAddr), &len) != 0) {
        LOGE(TAG, "Failed to get socket name! error :%d", GetErrno());
        goto FAIL_SOCKET;
    }

    return NSTACKX_EOK;
FAIL_SOCKET:
    CloseSocketInner(serverSocket->sockfd);
    serverSocket->sockfd = INVALID_SOCKET;
    return NSTACKX_EFAILED;
}

Socket *ClientSocketWithTargetDev(SocketProtocol protocol, const struct sockaddr_in *sockAddr,
                                  const char *localInterface, uint8_t blockConnect)
{
    int32_t ret;
    if (sockAddr == NULL) {
        return NULL;
    }
    Socket *socket = calloc(1, sizeof(Socket));
    if (socket == NULL) {
        LOGE(TAG, "malloc Socket failed\n");
        return NULL;
    }

    switch (protocol) {
        case NSTACKX_PROTOCOL_TCP:
            socket->protocol = NSTACKX_PROTOCOL_TCP;
            ret = ConnectTcpServerWithTargetDev(socket, sockAddr, localInterface, blockConnect);
            break;
        case NSTACKX_PROTOCOL_UDP:
            socket->protocol = NSTACKX_PROTOCOL_UDP;
            ret = ConnectUdpServerWithTargetDev(socket, sockAddr, localInterface);
            break;
        case NSTACKX_PROTOCOL_MTP:
            LOGE(TAG, "d2d not support");
            ret = NSTACKX_EFAILED;
            break;
        default:
            LOGE(TAG, "protocol not support");
            ret = NSTACKX_EFAILED;
            break;
    }

    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "Create client socket failed! %d", ret);
        free(socket);
        return NULL;
    }
    socket->isServer = NSTACKX_FALSE;
    return socket;
}

Socket *ClientSocket(SocketProtocol protocol, const struct sockaddr_in *sockAddr)
{
    return ClientSocketWithTargetDev(protocol, sockAddr, NULL, NSTACKX_FALSE);
}

Socket *ServerSocket(SocketProtocol protocol, const struct sockaddr_in *sockAddr)
{
    int32_t ret;
    if (sockAddr == NULL) {
        return NULL;
    }
    Socket *socket = calloc(1, sizeof(Socket));
    if (socket == NULL) {
        LOGE(TAG, "malloc Socket failed\n");
        return NULL;
    }

    switch (protocol) {
        case NSTACKX_PROTOCOL_TCP:
            socket->protocol = NSTACKX_PROTOCOL_TCP;
            ret = CreateTcpServer(socket, sockAddr);
            break;
        case NSTACKX_PROTOCOL_UDP:
            socket->protocol = NSTACKX_PROTOCOL_UDP;
            ret = CreateUdpServer(socket, sockAddr);
            break;
        case NSTACKX_PROTOCOL_MTP:
            socket->protocol = NSTACKX_PROTOCOL_MTP;
            ret = NSTACKX_EFAILED;
            LOGE(TAG, "d2d not support");
            break;
        default:
            LOGE(TAG, "protocol not support");
            ret = NSTACKX_EFAILED;
            break;
    }

    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "Create server socket failed! %d", ret);
        free(socket);
        return NULL;
    }
    socket->isServer = NSTACKX_TRUE;
    return socket;
}

static int32_t CheckAcceptSocketValid(const Socket *serverSocket)
{
    if (serverSocket == NULL || serverSocket->isServer == NSTACKX_FALSE ||
        serverSocket->protocol != NSTACKX_PROTOCOL_TCP) {
        LOGE(TAG, "invalue Socket for accept");
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

static int32_t SetAcceptSocket(SocketDesc acceptFd)
{
#if !defined(NSTACKX_WITH_LITEOS)
    if (SetTcpSocketBufSize(acceptFd, NSTACKX_TCP_SOCKET_BUFFER_SIZE) != NSTACKX_EOK) {
        LOGE(TAG, "set socket buf failed");
        return NSTACKX_EFAILED;
    }
#endif

    struct sockaddr_in6 localAddr;
    socklen_t localAddrLen = sizeof(localAddr);
    (void)memset_s(&localAddr, localAddrLen, 0, localAddrLen);
    if (getsockname(acceptFd, (struct sockaddr *)&localAddr, &localAddrLen) != 0) {
        LOGE(TAG, "get socket name failed %d", GetErrno());
        return NSTACKX_EFAILED;
    }

    if (localAddr.sin6_family == AF_INET) {
        /* It will always failed on devices without system authority, such as third-party devices. */
        if (BindToDevice(acceptFd, (struct sockaddr_in *)&localAddr) != NSTACKX_EOK) {
            LOGW(TAG, "Accept client bind to device failed");
        }
    }

    if (SetSocketNonBlock(acceptFd) != NSTACKX_EOK) {
        LOGE(TAG, "set socket nonblock failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

Socket *AcceptSocket(Socket *serverSocket)
{
    struct sockaddr_in clientAddr;
    struct sockaddr_in6 clientAddr6;
    bool isIp4 = serverSocket->srcAddr.sin_family == AF_INET;
    struct sockaddr *addr = isIp4 ? (struct sockaddr *)&clientAddr : (struct sockaddr *)&clientAddr6;
    socklen_t addrLen = isIp4 ? sizeof(clientAddr) : sizeof(clientAddr6);
    (void)memset_s(addr, addrLen, 0, addrLen);

    if (CheckAcceptSocketValid(serverSocket) != NSTACKX_EOK) {
        LOGE(TAG, "invalue Socket for accept \n");
        return NULL;
    }

    Socket *clientSocket = calloc(1, sizeof(Socket));
    if (clientSocket == NULL) {
        LOGE(TAG, "client socket malloc failed\n");
        return NULL;
    }
    clientSocket->protocol = NSTACKX_PROTOCOL_TCP;
    clientSocket->isServer = NSTACKX_FALSE;
    clientSocket->sockfd = accept(serverSocket->sockfd, addr, &addrLen);
    if (clientSocket->sockfd == INVALID_SOCKET) {
        LOGE(TAG, "accept return error: %d", GetErrno());
        goto L_SOCKET_FAIL;
    }

    if (SetAcceptSocket(clientSocket->sockfd) != NSTACKX_EOK) {
        LOGE(TAG, "set accept socket failed");
        goto L_SOCKET_FAIL;
    }

    if (isIp4) {
        clientSocket->dstAddr = clientAddr;
    } else {
        clientSocket->dstAddr6 = clientAddr6;
    }

    return clientSocket;
L_SOCKET_FAIL:
    if (clientSocket->sockfd != INVALID_SOCKET) {
        CloseSocketInner(clientSocket->sockfd);
        clientSocket->sockfd = INVALID_SOCKET;
    }
    free(clientSocket);
    return NULL;
}

int32_t CheckSocketError(void)
{
    int32_t ret;
    if (SocketOpWouldBlock()) {
        ret = NSTACKX_EAGAIN;
    } else {
        ret = ErrnoToNstackxErrorCode(GetErrno());
        LOGE(TAG, "sendto/recvfrom error: %d", GetErrno());
    }
    return ret;
}

static int32_t SocketSendUdp(const Socket *socket, const uint8_t *buffer, size_t length)
{
    bool isIp4 = socket->dstAddr.sin_family == AF_INET;
    struct sockaddr *addr = isIp4 ? (struct sockaddr *)&socket->dstAddr : (struct sockaddr *)&socket->dstAddr6;
    socklen_t addrLen = isIp4 ? sizeof(socket->dstAddr) : sizeof(socket->dstAddr6);

    int32_t ret = (int32_t)sendto(socket->sockfd, buffer, length, 0, (struct sockaddr *)addr, addrLen);
    if (ret <= 0) {
        ret = CheckSocketError();
    }
    return ret;
}

static int32_t SocketSendTcp(const Socket *socket, const uint8_t *buffer, size_t length)
{
    int32_t ret = (int32_t)send(socket->sockfd, buffer, length, 0);
    if (ret <= 0) {
        ret = CheckSocketError();
    }
    return ret;
}

int32_t SocketSend(const Socket *socket, const uint8_t *buffer, size_t length)
{
    int32_t ret = NSTACKX_EFAILED;

    if (socket == NULL || buffer == NULL) {
        LOGE(TAG, "invalue socket input");
        return ret;
    }

    if (socket->protocol == NSTACKX_PROTOCOL_TCP) {
        ret = SocketSendTcp(socket, buffer, length);
    } else if (socket->protocol == NSTACKX_PROTOCOL_UDP) {
        ret = SocketSendUdp(socket, buffer, length);
    } else {
        LOGE(TAG, "protocol not support %d", socket->protocol);
    }

    return ret;
}

static int32_t SocketRecvTcp(const Socket *socket, uint8_t *buffer, size_t length, struct sockaddr_in *srcAddr,
                             const socklen_t *addrLen)
{
    int32_t ret = (int32_t)recv(socket->sockfd, buffer, length, 0);
    if (srcAddr != NULL) {
        if (socket->dstAddr.sin_family == AF_INET) {
            if (*addrLen >= (socklen_t)sizeof(struct sockaddr_in)) {
                *srcAddr = socket->dstAddr;
            }
        } else if (socket->dstAddr.sin_family == AF_INET6) {
            if (*addrLen >= (socklen_t)sizeof(struct sockaddr_in6)) {
                *(struct sockaddr_in6 *)srcAddr = socket->dstAddr6;
            }
        }
    }
    return ret;
}

static int32_t SocketRecvUdp(const Socket *socket, uint8_t *buffer, size_t length, struct sockaddr_in *srcAddr,
                             const socklen_t *addrLen)
{
    socklen_t len = *addrLen;
    int32_t ret = (int32_t)recvfrom(socket->sockfd, buffer, length, 0, (struct sockaddr *)srcAddr, &len);
    if (ret < 0) {
        ret = CheckSocketError();
    } else if (ret == 0 || srcAddr->sin_port == 0) {
        ret = NSTACKX_EAGAIN;
    }
    return ret;
}

int32_t SocketRecv(Socket *socket, uint8_t *buffer, size_t length, struct sockaddr_in *srcAddr,
                   const socklen_t *addrLen)
{
    int32_t ret = NSTACKX_EFAILED;

    if (socket == NULL) {
        LOGE(TAG, "invalue socket input");
        return ret;
    }

    if (socket->protocol == NSTACKX_PROTOCOL_TCP) {
        ret = SocketRecvTcp(socket, buffer, length, srcAddr, addrLen);
    } else if (socket->protocol == NSTACKX_PROTOCOL_UDP) {
        ret = SocketRecvUdp(socket, buffer, length, srcAddr, addrLen);
    } else {
        LOGE(TAG, "protocol not support %d", socket->protocol);
    }

    return ret;
}
