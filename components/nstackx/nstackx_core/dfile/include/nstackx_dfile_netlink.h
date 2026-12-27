/*
 * Copyright (c) 2020~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_NETLINK_H
#define NSTACKX_DFILE_NETLINK_H

#include <stdlib.h>
#include <stdint.h>

#include "nstackx_util.h"

#ifdef ABM_SWITCH
#include <linux/netlink.h>

#define SUB_MOD_MAX 6
#define SUB_MOD_MASK 0xFF00
#define MAX_NETLINK_MESSAGE_LENGTH 1024

#define NETLINK_DK_REG 17
#define NETLINK_DK_UNREG 18
#define MONITOR_REG 0
#define MONITOR_UNREG -1

#define DFILE_NETLINK_EVENT 200

// maximum payload size
#define MAX_PAYLOAD 12
#define POLL_FDS_LEN 2
#define POLL_FDS_CNT_ONE 1
#define SHIFT_LEN_8 8
#define SOCKET_LEN 43

enum PollExceptionCode {
    POLL_ERROR = -1,
    POLL_TIMEOUT = 0
};

#define SEC_TO_USEC 1000000
#define RCV_DATA_FIRST 0
#define RCV_DATA_SECOND 1
#define RCV_DATA_THIRD 2

#define RESULT_SUCC 0
#define RESULT_FAIL -1
#define DEFAULT_VALUE -1
#define WARNING_BUFFER_RMEM_THRESHOLD 60
#define WARNING_BUFFER_WRITE_THRESHOLD 60
#define WARNING_QDISC_LEN_THRESHOLD 75
#define PERCENT_TIMES 100
#define ALREADY_BIND_SOCKET 1

void ResetBufferLevelNetlink(void);

int GetWarningBufferRmem(void);
void SetWarningBufferRmem(int warningBufferRmem);

int GetServerFeedbackBufferRmem(void);
void SetServerFeedbackBufferRmem(int feedbackBufferRmem);

int GetWarningBufferWrite(void);
void SetWarningBufferWrite(int warningBufferWrite);

int GetServerFeedbackBufferWrite(void);
void SetServerFeedbackBufferWrite(int feedbackBufferWrite);

typedef void(*NetlinkEventCallback) (int event, void *data, size_t datalen);

void SocketUnregister(int socket);

void RegKernelEvtCallback(uint8_t subMod, NetlinkEventCallback pfn);

long GetCurrentTime(void);

int ParseMsg(int msgType, void *data, int dataLen);

int ProcessNetlinkMsg(int socket);

void RestartNetlink(int p);

int InitNetlink();

int SendMsgToKernel(int cmd, const void *data, unsigned int len);

void *EventMonitorThread();

int StartNetlink();
#endif /* #ifdef ABM_SWITCH */

#endif /* #ifndef NSTACKX_DFILE_NETLINK_H */
