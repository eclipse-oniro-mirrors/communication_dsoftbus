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

#include "nstackx_dfile_netlink.h"

#ifdef ABM_SWITCH
#include <stdlib.h>
#include <securec.h>
#include <unistd.h>
#include <pthread.h>
#include <ifaddrs.h>
#include <errno.h>
#include <fcntl.h>

#include <sys/stat.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <linux/netlink.h>
#include <netlink/netlink.h>
#include <netlink/genl/genl.h>
#include <netlink/genl/ctrl.h>

#include <signal.h>
#include "nstackx_dfile_log.h"

#define TAG "nStackXDFileNetlink"

static int32_t g_isAlreadyBindSocket = 0;

static int32_t g_monitorSocket = -1;

static int32_t g_warningBufferRmem = DEFAULT_VALUE;
static int32_t g_serverFeedbackBufferRmem = DEFAULT_VALUE;

static int32_t g_warningBufferWrite = DEFAULT_VALUE;
static int32_t g_serverFeedbackBufferWrite = DEFAULT_VALUE;

NetlinkEventCallback g_pfnSubModCallback[SUB_MOD_MAX] = {NULL, NULL, NULL, NULL, NULL, NULL};

typedef struct TagMsgToKernel {
    struct nlmsghdr hdr;
} MsgToKernel;

struct NetlinkRequest {
    struct nlmsghdr nlh;
    char data[MAX_NETLINK_MESSAGE_LENGTH];
};

void ResetBufferLevelNetlink()
{
    g_warningBufferRmem = DEFAULT_VALUE;
    g_serverFeedbackBufferRmem = DEFAULT_VALUE;
    g_warningBufferWrite = DEFAULT_VALUE;
    g_serverFeedbackBufferWrite = DEFAULT_VALUE;
    DFILE_LOGD(TAG, "ABM_SWITCH, Reset Rmem:%d, serverFeedbackRmem:%d, WriteBuffer:%d, serverFeedbackWriteBuffer:%d",
        g_warningBufferRmem, g_serverFeedbackBufferRmem, g_warningBufferWrite, g_serverFeedbackBufferWrite);
}

int GetWarningBufferRmem(void)
{
    return g_warningBufferRmem;
}

void SetWarningBufferRmem(int warningBufferRmem)
{
    g_warningBufferRmem = warningBufferRmem;
}

int GetServerFeedbackBufferRmem(void)
{
    return g_serverFeedbackBufferRmem;
}

void SetServerFeedbackBufferRmem(int feedbackBufferRmem)
{
    g_serverFeedbackBufferRmem = feedbackBufferRmem;
}

int GetWarningBufferWrite(void)
{
    return g_warningBufferWrite;
}

void SetWarningBufferWrite(int warningBufferWrite)
{
    g_warningBufferWrite = warningBufferWrite;
}

int GetServerFeedbackBufferWrite(void)
{
    return g_serverFeedbackBufferWrite;
}

void SetServerFeedbackBufferWrite(int feedbackBufferWrite)
{
    g_serverFeedbackBufferWrite = feedbackBufferWrite;
}

void SocketUnregister(int socket)
{
    struct sockaddr_nl kpeer;
    MsgToKernel message;
    int32_t ret;
    (void)memset_s(&kpeer, sizeof(kpeer), 0, sizeof(kpeer));
    kpeer.nl_family = AF_NETLINK;
    kpeer.nl_pid = 0;
    kpeer.nl_groups = 0;

    (void)memset_s(&message, sizeof(message), 0, sizeof(message));
    message.hdr.nlmsg_len = NLMSG_LENGTH(0);
    message.hdr.nlmsg_flags = 0;
    message.hdr.nlmsg_type = NETLINK_DK_UNREG;
    message.hdr.nlmsg_pid = getpid();

    ret = (int32_t)sendto(socket, &message, message.hdr.nlmsg_len, 0, (struct sockaddr *)(&kpeer), sizeof(kpeer));
    if (ret == RESULT_FAIL) {
        DFILE_LOGE(TAG, "xmd_nl_rec send to kernel to register fail\n");
    }
    (void)close(socket);
}

/*
 * register kenel event callback function
 */
void RegKernelEvtCallback(uint8_t subMod, NetlinkEventCallback pfn)
{
    if (subMod >= SUB_MOD_MAX) {
        DFILE_LOGE(TAG, "sub mod %d invalid.\n", subMod);
        return;
    }
    g_pfnSubModCallback[subMod] = pfn;
}

long GetCurrentTime(void)
{
    struct timeval time;
    if (gettimeofday(&time, NULL) == 0) {
        return time.tv_sec * SEC_TO_USEC + time.tv_usec;
    } else {
        return 0;
    }
}

int ParseMsg(int msgType, void *data, int dataLen)
{
    (void)dataLen;
    uint8_t subMod;
    unsigned int type;

    if (data == NULL) {
        DFILE_LOGE(TAG, "Received kernel message is null.\n");
        return RESULT_FAIL;
    }

    type = (unsigned int)msgType;
    subMod = (type & SUB_MOD_MASK) >> SHIFT_LEN_8;
    if (subMod >= SUB_MOD_MAX) {
        DFILE_LOGE(TAG, "sub mod %d invalid.\n", subMod);
        return RESULT_FAIL;
    }

    long receiveTime = GetCurrentTime();
    if (receiveTime == 0) {
        return RESULT_FAIL;
    }
    long *rcvData = (long*)data;
    long qdicLen = rcvData[RCV_DATA_FIRST];
    long timeToDaemon = rcvData[RCV_DATA_SECOND];
    long rmemPercentage = rcvData[RCV_DATA_THIRD];
    long t1 = receiveTime - timeToDaemon;

    if (qdicLen == DEFAULT_VALUE) {
        DFILE_LOGD(TAG,
            "ParseMsg, Received kernel message: rmemPercentage: %ld, timeToDaemon: %ld, t1: %ld",
            rmemPercentage, timeToDaemon, t1);
        g_warningBufferRmem = (int32_t)rmemPercentage;
    }

    return RESULT_SUCC;
}

/*
 * process netlink mesasge function
 */
int ProcessNetlinkMsg(int socket)
{
    struct sockaddr_nl destAddr;
    struct iovec iov;
    struct nlmsghdr *pNlh = NULL;
    struct msghdr msg;
    int32_t ret;
    uint32_t len;
    char buf[MAX_NETLINK_MESSAGE_LENGTH] = {0};
    int32_t dataLen;

    (void)memset_s(&destAddr, sizeof(destAddr), 0, sizeof(destAddr));
    (void)memset_s(&msg, sizeof(msg), 0, sizeof(msg));

    destAddr.nl_family = AF_NETLINK;
    destAddr.nl_pid = 0;
    destAddr.nl_groups = 0;
    iov.iov_base = buf;
    iov.iov_len = sizeof(buf);
    msg.msg_name = (void*)(&destAddr);
    msg.msg_namelen = sizeof(destAddr);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    ret = (int32_t)recvmsg(socket, &msg, 0);
    if (ret > 0) {
        len = (uint8_t)ret;
        for (pNlh = (struct nlmsghdr *)buf; NLMSG_OK(pNlh, len); pNlh = NLMSG_NEXT(pNlh, len)) {
            if ((pNlh->nlmsg_type == NLMSG_DONE) || (pNlh->nlmsg_type == NLMSG_ERROR)) {
                return RESULT_FAIL;
            }
            dataLen  = (int32_t)(pNlh->nlmsg_len) - (int32_t)sizeof(struct nlmsghdr);
            if (dataLen < 0) {
                return RESULT_FAIL;
            }
            if (ParseMsg(pNlh->nlmsg_type, NLMSG_DATA(pNlh), dataLen) == 0) {
                return RESULT_SUCC;
            }
        }
    } else {
        DFILE_LOGE(TAG, "ProcessNetlinkMsg, ret <= 0");
    }

    return ret;
}

void RestartNetlink(int p)
{
    DFILE_LOGD(TAG, "Restart Netlink...p is%x\n", p);
}

/*
 * netlink init function
 */
int InitNetlink()
{
    struct sockaddr_nl srcAddr;

    g_monitorSocket = socket(PF_NETLINK, SOCK_DGRAM, SOCKET_LEN);
    if (g_monitorSocket < 0) {
        DFILE_LOGE(TAG, "Init Netlink fail, %s. open socket error, res=%d, errno:%d",
            __func__, g_monitorSocket, errno);
        return RESULT_FAIL;
    }

    (void)memset_s(&srcAddr, sizeof(srcAddr), 0, sizeof(srcAddr));
    srcAddr.nl_family = AF_NETLINK;
    srcAddr.nl_pid = getpid();
    srcAddr.nl_groups = 0;

    if (bind(g_monitorSocket, (struct sockaddr*)&srcAddr, sizeof(srcAddr)) != 0) {
        DFILE_LOGE(TAG, "Init Netlink fail, %s. bind socket error:%d", __func__, errno);
        if (g_monitorSocket >= 0) {
            (void)close(g_monitorSocket);
            g_monitorSocket = DEFAULT_VALUE;
        }
        return RESULT_FAIL;
    }

    DFILE_LOGD(TAG, "bind g_monitorSocket success! g_monitorSocket=%d\n", g_monitorSocket);
    g_isAlreadyBindSocket = ALREADY_BIND_SOCKET;
    return RESULT_SUCC;
}

/*
 * send netlink message to kernel function
 */
int SendMsgToKernel(int cmd, const void *data, unsigned int len)
{
    struct sockaddr_nl destAddr;
    struct iovec iov;
    struct msghdr msg;
    struct NetlinkRequest req;
    int32_t ret;

    (void)memset_s(&destAddr, sizeof(destAddr), 0, sizeof(destAddr));
    (void)memset_s(&req, sizeof(req), 0, sizeof(req));
    (void)memset_s(&msg, sizeof(msg), 0, sizeof(msg));

    req.nlh.nlmsg_type = (uint16_t)cmd;
    req.nlh.nlmsg_pid = getpid();
    req.nlh.nlmsg_len = NLMSG_SPACE(len);
    req.nlh.nlmsg_flags = 0;
    if (data != NULL && len > 0 && len <= MAX_NETLINK_MESSAGE_LENGTH) {
        ret = memcpy_s(NLMSG_DATA(&req.nlh), MAX_NETLINK_MESSAGE_LENGTH, data, len);
        if (ret != EOK) {
            DFILE_LOGE(TAG, "memcpy_s error!\n");
            return ret;
        }
    }

    destAddr.nl_family = AF_NETLINK;
    destAddr.nl_pid = 0;
    destAddr.nl_groups = 0;

    iov.iov_base = &req;
    iov.iov_len = req.nlh.nlmsg_len;

    msg.msg_name = (void*)(&destAddr);
    msg.msg_namelen = sizeof(destAddr);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    ret = (int32_t)sendmsg(g_monitorSocket, &msg, 0);
    if (ret == RESULT_FAIL) {
        DFILE_LOGE(TAG, "%s. sendmsg error", __func__);
        return ret;
    }

    return RESULT_SUCC;
}

/*
 * init the event monitor thread function.
 */
void *EventMonitorThread()
{
    struct pollfd pollfds[POLL_FDS_LEN];
    int timeout = DEFAULT_VALUE;
    int msgType = NETLINK_DK_REG;
    int ret;
    struct sigaction timeoutsigact;

    (void)memset_s(&timeoutsigact, sizeof(timeoutsigact), 0, sizeof(timeoutsigact));
    timeoutsigact.sa_handler = RestartNetlink;
    (void)sigemptyset(&timeoutsigact.sa_mask);
    (void)sigaddset(&timeoutsigact.sa_mask, SIGALRM);
    (void)sigaction(SIGALRM, &timeoutsigact, 0);

    if (InitNetlink() == RESULT_FAIL) {
        return NULL;
    }

    ret = SendMsgToKernel(msgType, &msgType, sizeof(msgType));
    if (ret == RESULT_FAIL) {
        DFILE_LOGE(TAG, "net dfile event monitor send to kernel to register fail\n");
        if (g_monitorSocket >= 0) {
            (void)close(g_monitorSocket);
            g_monitorSocket = DEFAULT_VALUE;
        }
        return NULL;
    }
    DFILE_LOGD(TAG, "send to kernel to register succeed\n");

    pollfds[0].fd = g_monitorSocket;
    pollfds[0].events = POLLIN;
    pollfds[0].revents = 0;

    ret = fcntl(g_monitorSocket, F_SETFL, O_NONBLOCK);
    if (ret < 0) {
        DFILE_LOGE(TAG, "Error on fcntl:%d", errno);
    }

    while (1) {
        ret = poll(pollfds, POLL_FDS_CNT_ONE, timeout);

        switch (ret) {
            case POLL_TIMEOUT:
                DFILE_LOGE(TAG, "poll timeout");
                continue;
            case POLL_ERROR:
                DFILE_LOGE(TAG, "poll error:%d", errno);
                break;
            default:
                if ((unsigned int)(pollfds[0].revents) & POLLIN) {
                    (void)ProcessNetlinkMsg(g_monitorSocket);
                } else {
                    DFILE_LOGE(TAG, "(pollfds[0].revents) & POLLIN error:%d", errno);
                }
        }
    }
    return NULL;
}

/*
 * start netlink function.
 */
int StartNetlink()
{
    pthread_t pthUeventMonitor;

    if (g_isAlreadyBindSocket == ALREADY_BIND_SOCKET) {
        DFILE_LOGD(TAG, "already bind socket");
        return RESULT_SUCC;
    }

    DFILE_LOGD(TAG, "Start Netlink\n");
    return pthread_create(&pthUeventMonitor, NULL, EventMonitorThread, NULL);
}
#endif
