/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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
#ifndef _FILTER_MSG_H_
#define _FILTER_MSG_H_

#include <stdint.h>
#include <sys/ioctl.h>

namespace Udx {

// filter to serice message
enum MessageType {
    SetInputBQReq = 1,  // fd
    SetOutputBQReq,     // fd
    AttachBufferIdReq,  // fd
    MapBufferReq,       // fd
    PrepareReq,         // void
    StartReq,           //
    StopReq,
    ResetReq,
    PauseReq,
    ResumeReq,
    SetSendMsgBuffer,     // 同set bufferqueue
    SendMsg,          // 更新msg q的写指针，带ofst
    Init,
    Free,
    RegNotify,
    UnregNotify,
    LinkNotify,
    UnlinkNotify,
    Error = 20,
    BeginTrans,
    EndTrans
};

#define UDX_BUFFER_NODE_NUM (3)
#define UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE _IOW('u', SetInputBQReq, struct Fifo[UDX_BUFFER_NODE_NUM])
#define UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE _IOW('u', SetOutputBQReq, struct Fifo[UDX_BUFFER_NODE_NUM])
#define UDX_IOCTL_CMD_ATTACH_BUFFER _IOW('u', AttachBufferIdReq, unsigned long)
#define UDX_IOCTL_CMD_MAP_BUFFER _IOW('u', MapBufferReq, unsigned long)
#define UDX_IOCTL_CMD_PREPARE_REQ _IO('u', PrepareReq)
#define UDX_IOCTL_CMD_START_REQ _IO('u', StartReq)
#define UDX_IOCTL_CMD_STOP_REQ _IO('u', StopReq)
#define UDX_IOCTL_CMD_RESET_REQ _IO('u', ResetReq)
#define UDX_IOCTL_CMD_PAUSE_REQ _IO('u', PauseReq)
#define UDX_IOCTL_CMD_RESUME_REQ _IO('u', ResumeReq)

#define UDX_IOCTL_CMD_SET_SEND_MSG_BUFFER     _IOW('u', SetSendMsgBuffer, unsigned long)
#define UDX_IOCTL_CMD_SEND_MSG                _IO('u', SendMsg)

#define UDX_IOCTL_CMD_REG_NOTIFY                 _IO('u', RegNotify)
#define UDX_IOCTL_CMD_UNREG_NOTIFY                 _IO('u', UnregNotify)
#define UDX_IOCTL_CMD_LINK_NOTIFY                 _IO('u', LinkNotify)
#define UDX_IOCTL_CMD_UNLINK_NOTIFY                 _IO('u', UnlinkNotify)

struct MapBufferParam {
    unsigned int bufferFd;
    unsigned int bufferId;
    unsigned int bufferQId;
};

struct BufferId {
    unsigned int bufferId;
    unsigned int bufferQId;
};

struct SwitchToHACParam {
    uint32_t buffersCnt;    // how many buffer to process
    BufferId *buffersToProc;    // buffers to process and return queue
    void *curState;    // current filter proc state
};

// service to filter message
struct UdxMsg {
    uint32_t msgType;
    uint32_t msgSize;  // 消息头+消息体，单位：字节 sizeof(KernelMsg) + sizeof(Msg)
    char data[];
};

enum RspMsgType {
    SetInputBQRsp = 0xffffff00,
    SetOutputBQRsp,
    AttachBufferIdRsp,
    PrepareRsp,
    StartRsp,
    StopRsp,
    ResetRsp,
    PauseRsp,
    ResumeRsp,
    RecvUsrMsgFromHAC,
    SWToHACProcRsp,
};

struct RspMsgData {
    int32_t status;
};

}

#endif