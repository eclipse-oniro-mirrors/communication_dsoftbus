/*
 * Copyright (c) 2019~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DMSG1_H
#define NSTACKX_DMSG1_H

#include <stdint.h>
#include <arpa/inet.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NSTACKX_DMSG1_MAX_LEN 1024000 /* 1MB */
#define NSTACKX_DMSG_MAX_IP_STRING_LEN 16

typedef void (*DMsg1LogCallback)(const char *moduleName, uint32_t logLevel, const char *format, ...);

/* Definition of dmsg priority, high priority is recommended */
typedef enum {
    DMSG1_DEFAULT_PRIORITY = 0,
    DMSG1_MIDDLE_PRIORITY,
    DMSG1_HIGHT_PRIORITY,
} DMsg1PriorityType;

/* DMsg session message type */
typedef enum {
    DMSG1_ON_MESSAGE_RECEIVED = 1, /* when msg data received */
    DMSG1_ON_MESSAGE_SEND_SUCCESS, /* when msg sent successfully */
    DMSG1_ON_MESSAGE_SEND_FAIL, /* when send buffer can't allocated */
    DMSG1_ON_CONNETCTED, /* when connected successfully */
    DMSG1_ON_DISCONNETCTED, /* when connection broken, notify user to release session etc. */
    DMSG1_ON_NEW_SESSION, /* when server accepted new connection and created new session */
    DMSG1_ON_FATAL_ERROR, /* when session cannot be used any more, and should be destroyed */
    DMSG1_ON_CLOSE /* when session is closed by DMsg itself */
} DMsg1Type;

typedef struct {
    uint32_t msgLength;
    const uint8_t *msg;
} DMsg1;

/*
 * DMsg session message data. User should fetch corresponding member variable based on message type:
 *   DMSG_ON_MESSAGE_RECEIVED: msg
 *   DMSG_ON_MESSAGE_SEND_FAIL: errorCode
 *   DMSG_ON_DISCONNETCTED: errorCode
 *   DMSG_ON_NEW_SESSION: newSession
 *   DMSG_ON_FATAL_ERROR: errorCode
 * It's invalid when for other message types.
 */
typedef union {
    DMsg1 msg;
    int32_t errorCode;
    struct NewSession {
        int32_t id;
        char peerIp[NSTACKX_DMSG_MAX_IP_STRING_LEN];
    } newSession;
} DMsg1Data;

/* Callback type for DMsg session message receiver. */
typedef void (*DMsg1Receiver)(int32_t sessionId, DMsg1Type type, const DMsg1Data *msgData);

typedef struct {
    struct sockaddr_in *srvAddr;
    socklen_t addrLen;
    const uint8_t *key;
    uint32_t keyLen;
    DMsg1Receiver msgReceiver;
    const char *localInterfaceName;
} NSTACKX_DMsg1SessionPara;

/*
 * Create DMsg server session.
 * param: localAddr - filled with local port number and family for socket binding, the port must be host order
 * param: addrLen - localAddr length
 * param: msgReceiver - callback function
 * param: key - key for data encrypt or decrypt
 * param: keyLen - key length, MUST be 16
 * return positive session id on success, negative value on failure
 */
int32_t NSTACKX_DMsg1Server(const struct sockaddr_in *localAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DMsg1Receiver msgReceiver);
/*
 * Create DMsg client session.
 * param: srvAddr - filled with remote ip addr, port and family, the ip addr and port must be host order
 * param: addrLen - srvAddr length
 * param: key - key for data encrypt or decrypt
 * param: keyLen - key length, MUST be 16
 * param: msgReceiver - callback function
 * return positive session id on success, negative value on failure
 */
int32_t NSTACKX_DMsg1Client(struct sockaddr_in *srvAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen,
                            DMsg1Receiver msgReceiver);

/*
 * Create DMsg client session on target device.
 * param: sessionPara->srvAddr - filled with remote ip addr, port and family, the ip addr and port must be host order
 * param: sessionPara->addrLen - srvAddr length
 * param: sessionPara->key - key for data encrypt or decrypt
 * param: sessionPara->keyLen - key length, MUST be 16
 * param: sessionPara->msgReceiver - callback function
 * param: sessionPara->localInterfaceName - The full name of the target device for the socket of the session to bind.
 *                                          If this param is NULL, the session's socket will bind to the device in the
 *                                          same LAN with the srvAddr, but it will be incorrect when P2P and WLAN
 *                                          running in the same subnet.
 * return positive session id on success, negative value on failure
 */
int32_t NSTACKX_DMsg1ClientWithTargetDev(const NSTACKX_DMsg1SessionPara *sessionPara);

/*
 * Close session instance
 * param: session - session id
 * return NSTACKX_EOK on success, negative value on failure
 */
int32_t NSTACKX_DMsg1Close(int32_t sessionId);

/*
 * Send msg (data block) by client session.
 * param: msgData - data to be sent.
 * param: length - length of data.
 * param: priority - priority of msg, detail definition refers to DMsg1PriorityType.
 * return 0 on success, negative value on failure
 */
int32_t NSTACKX_DMsg1SendData(int32_t sessionId, const uint8_t *msgData, size_t length, DMsg1PriorityType priority);

/*
 * Register log print func
 * param: userLogCallback - log print func.
 * return 0 on success, negative value on failure
 */
int32_t NSTACKX_DMsg1RegisterLogCallback(DMsg1LogCallback userLogCallback);

#ifdef __cplusplus
}
#endif
#endif /* NSTACKX_DMSG1_H */
