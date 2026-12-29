/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#ifndef UDX_DSS_INTF_H
#define UDX_DSS_INTF_H

#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DSS_MAX_FILE_CNT 500
#define DSS_MAX_FILE_PATH_LEN 256

#pragma pack(push)
#pragma pack(4)

typedef enum {
    DSS_MODE_CLIENT = 0,
    DSS_MODE_SERVER,
    DSS_MODE_BUTT
} UdxDssMode;

typedef enum {
    DPA_WITH_TCP,
    DPA_WITH_MTP,
} Proto;

typedef struct {
    char fileName[DSS_MAX_FILE_PATH_LEN];
    int32_t fd;
    int64_t fileSize;
    int32_t fileId;
} UdxFileCtx;

typedef struct {
    int transId;
    int num;
    int pid;
    int nsid;
    UdxFileCtx fileList[DSS_MAX_FILE_CNT];
} UdxFileCtxList;

typedef enum {
    UDX_TRANS_MSG_FILE_SEND_DATA,
    UDX_TRANS_MSG_FILE_LIST_RECEIVED,
    UDX_TRANS_MSG_FILE_RECEIVED, /* Receiver receive all the file data */
    UDX_TRANS_MSG_FILE_RECEIVE_FAIL,
    UDX_TRANS_MSG_FILE_RECEIVED_TO_FAIL,
    UDX_TRANS_MSG_FILE_SENT, /* Sender send TRANSFER DONE ACK frame and come to end */
    UDX_TRANS_MSG_FILE_SEND_FAIL,
    UDX_TRANS_MSG_IN_PROGRESS,
    UDX_TRANS_MSG_FILE_SEND_ACK,
    UDX_TRANS_MSG_DPA_FILE_ERROR,
    UDX_TRANS_MSG_LINK_OFFLOAD,
    UDX_TRANS_MSG_OFFLOAD_FAILED,
    UDX_TRANS_MSG_END,
} UdxTransMsgType;

// 最少900ms上报上报一次
typedef struct {
    int msgType;
    int transId;
    uint64_t sendBytes;
    uint64_t totalBytes;
    int32_t errorCode; // 0 succ， other 1 error
    int32_t fileId; // ERROR : errorid ; succ : last succ file id (900ms);
} UdxDssMsg;

#pragma pack(pop)
int UdxDssStartServer(int32_t sessionId, struct sockaddr_in *localAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
int UdxDssStartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
int UdxDssSendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen);
int UdxDssRecvFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen);

typedef int (*UdxDssRecvListener)(int32_t sessionId, UdxDssMsg *msg, uint32_t len);
typedef int (*UdxDssSendListener)(int32_t sessionId, UdxDssMsg *msg, uint32_t len);
int UdxDssRegisterSendListener(int32_t sessionId, UdxDssSendListener onSend);
int UdxDssRegisterRecvListener(int32_t sessionId, UdxDssRecvListener onRecv);

int UdxDssStopServer(int32_t sessionId);
int UdxDssStopClient(int32_t sessionId);

int UdxDssSetSpeedLimit(int32_t sessionId, uint32_t speedLimit);

#ifdef __cplusplus
}
#endif

#endif  // UDX_DSS_INTF_H
