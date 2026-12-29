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

#ifndef NSTACKX_SOCKET_H
#define NSTACKX_SOCKET_H

#include "nstackx_common_header.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum SocketProtocol {
    NSTACKX_PROTOCOL_TCP = 0,
    NSTACKX_PROTOCOL_UDP,
    NSTACKX_PROTOCOL_MTP
} SocketProtocol;

typedef struct Socket {
    SocketProtocol protocol;
    uint8_t isServer;
    uint8_t supportGSO;
    SocketDesc sockfd;
    union {
        struct sockaddr_in dstAddr;
        struct sockaddr_in6 dstAddr6;
    };
    union {
        struct sockaddr_in srcAddr;
        struct sockaddr_in6 srcAddr6;
    };
} Socket;

NSTACKX_EXPORT int32_t SocketModuleInit(void);
NSTACKX_EXPORT void SocketModuleClean(void);
NSTACKX_EXPORT int32_t SetSocketNonBlock(SocketDesc fd);
NSTACKX_EXPORT int32_t SocketOpInProgress(void);
NSTACKX_EXPORT int32_t SocketOpWouldBlock(void);
NSTACKX_EXPORT int32_t CheckSocketError(void);
NSTACKX_EXPORT Socket *ClientSocket(SocketProtocol protocol, const struct sockaddr_in *sockAddr);
NSTACKX_EXPORT Socket *ServerSocket(SocketProtocol protocol, const struct sockaddr_in *sockAddr);
#ifndef NSTACKX_WITH_LITEOS_M
NSTACKX_EXPORT void CloseSocket(Socket *socket);
#endif
NSTACKX_EXPORT Socket *AcceptSocket(Socket *serverSocket);
NSTACKX_EXPORT int32_t SocketSend(const Socket *socket, const uint8_t *buffer, size_t length);
NSTACKX_EXPORT int32_t SocketSendEx(const Socket *socket, uint16_t mss, const struct iovec *iov, uint32_t cnt);
NSTACKX_EXPORT int32_t SocketRecv(Socket *socket, uint8_t *buffer, size_t length, struct sockaddr_in *srcAddr,
                                  const socklen_t *addrLen);
NSTACKX_EXPORT Socket *ClientSocketWithTargetDev(SocketProtocol protocol, const struct sockaddr_in *sockAddr,
                                                 const char *localInterface, uint8_t blockConnect);
NSTACKX_EXPORT void SetAbmSwitchStatus(uint32_t abmSwitchStatus);
NSTACKX_EXPORT int32_t ZeroCopyIoPending(void);

#ifdef __cplusplus
}
#endif

#endif  /* NSTACKX_SOCKET_H */
