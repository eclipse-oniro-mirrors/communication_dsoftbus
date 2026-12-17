/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <limits.h>
#include <sys/types.h>
#include <sys/socket.h>
#include "securec.h"
#include "dnet.h"
#include "dlog.h"
#include "dnet_netlink.h"

#define DNET_NETLINK_MSG_DONE INT_MAX

#define DNET_NETLINK_BUF_MIN 32768
#define DNET_NETLINK_SEND_BUF 32768
#define DNET_NETLINK_RECV_BUF (1024 * 1024)

void DNetNetlinkClose(DNetNetlink *netlink)
{
    if (netlink->fd >= 0) {
        (void)close(netlink->fd);
        netlink->fd = -1;
    }
}

static int32_t DNetNetlinkSetOpt(DNetNetlink *netlink)
{
    int opt;

    opt = DNET_NETLINK_SEND_BUF;
    if (setsockopt(netlink->fd, SOL_SOCKET, SO_SNDBUF, &opt, sizeof(opt)) < 0) {
        DNET_LOGE("set SO_SNDBUF fail %d", errno);
        return DNET_FAILED;
    }
    opt = DNET_NETLINK_RECV_BUF;
    if (setsockopt(netlink->fd, SOL_SOCKET, SO_RCVBUF, &opt, sizeof(opt)) < 0) {
        DNET_LOGE("set SO_RCVBUF fail %d", errno);
        return DNET_FAILED;
    }
    opt = 1;
    if (setsockopt(netlink->fd, SOL_NETLINK, NETLINK_EXT_ACK, &opt, sizeof(opt)) < 0) {
        /* not as error */
        DNET_LOGE("set NETLINK_EXT_ACK fail %d", errno);
    }
    return DNET_OK;
}

static int32_t DNetNetlinkBind(DNetNetlink *netlink)
{
    socklen_t addr_len;

    netlink->local.nl_family = AF_NETLINK;
    netlink->local.nl_groups = 0;
    if (bind(netlink->fd, (struct sockaddr *)&netlink->local, sizeof(netlink->local)) < 0) {
        DNET_LOGE("bind fail %d", errno);
        return DNET_FAILED;
    }
    addr_len = sizeof(netlink->local);
    if (getsockname(netlink->fd, (struct sockaddr *)&netlink->local, &addr_len) < 0) {
        DNET_LOGE("getsockname fail %d", errno);
        return DNET_FAILED;
    }
    if (addr_len != sizeof(netlink->local)) {
        DNET_LOGE("addr len mismatch %d", addr_len);
        return DNET_FAILED;
    }
    if (netlink->local.nl_family != AF_NETLINK) {
        DNET_LOGE("addr family mismatch %d", netlink->local.nl_family);
        return DNET_FAILED;
    }
    return DNET_OK;
}

int32_t DNetNetlinkOpen(DNetNetlink *netlink, int protocol)
{
    (void)memset_s(netlink, sizeof(DNetNetlink), 0, sizeof(DNetNetlink));
    netlink->protocol = protocol;
    netlink->fd = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, protocol);
    if (netlink->fd < 0) {
        DNET_LOGE("create socket fail %d", errno);
        return DNET_FAILED;
    }
    if (DNetNetlinkSetOpt(netlink) != DNET_OK) {
        goto FAIL;
    }

    if (DNetNetlinkBind(netlink) != DNET_OK) {
        goto FAIL;
    }
    netlink->seq = (uint32_t)time(NULL);
    return DNET_OK;
FAIL:
    DNetNetlinkClose(netlink);
    return DNET_FAILED;
}

static int32_t DNetNetlinkSysRecvMsg(int32_t fd, struct msghdr *msg, int flags)
{
    int32_t len;

    do {
        len = (int32_t)recvmsg(fd, msg, flags);
    } while ((len < 0) && (errno == EINTR || errno == EAGAIN));

    if (len < 0) {
        DNET_LOGE("recvmsg error %d", errno);
        return DNET_FAILED;
    }

    if (len == 0) {
        DNET_LOGE("EOF on netlink");
        return DNET_FAILED;
    }

    return len;
}

static int32_t DNetNetlinkRecvMsg(int32_t fd, struct msghdr *msg, char **retBuf)
{
    struct iovec *iov = msg->msg_iov;
    char *buf = NULL;
    int32_t len;

    iov->iov_base = NULL;
    iov->iov_len = 0;

    len = DNetNetlinkSysRecvMsg(fd, msg, MSG_PEEK | MSG_TRUNC);
    if (len < 0) {
        return len;
    }
    if (len > DNET_NETLINK_RECV_BUF) {
        DNET_LOGE("recvmsg len over limitation %d", len);
        return DNET_FAILED;
    }
    if (len < DNET_NETLINK_BUF_MIN) {
        len = DNET_NETLINK_BUF_MIN;
    }
    buf = (char *)malloc((size_t)len);
    if (buf == NULL) {
        DNET_LOGE("malloc %d fail", len);
        return DNET_NO_MEM;
    }

    iov->iov_base = buf;
    iov->iov_len = (size_t)len;

    len = DNetNetlinkSysRecvMsg(fd, msg, 0);
    if (len < 0) {
        DNET_LOGE("recvmsg fail");
        free(buf);
        return len;
    }

    *retBuf = buf;
    return len;
}

static int32_t DNetNetlinkParseMsgErr(const struct nlmsghdr *h, int32_t len)
{
    if (len < (int32_t)sizeof(struct nlmsgerr)) {
        DNET_LOGE("len %d not enough for nlmsgerr", len);
        return DNET_FAILED;
    }
    struct nlmsgerr *err = (struct nlmsgerr *)NLMSG_DATA(h);
    if (err->error == 0) {
        return DNET_OK;
    }
    DNET_LOGE("msgErr error %d", err->error);
    return err->error;
}

static bool DNetNetlinkMsgValidLen(const struct msghdr *msg, int32_t msgLen, int32_t nlMsgLen, int32_t nlDataLen)
{
    if ((nlDataLen < 0) || (nlMsgLen > msgLen)) {
        if ((msg->msg_flags & MSG_TRUNC) == MSG_TRUNC) {
            DNET_LOGI("msg truncated");
        }
        return false;
    }
    return true;
}

static int32_t DNetNetlinkParseMsg(const DNetNetlink *netlink, const struct msghdr *msg, int32_t msgLen,
    const char *buf, const DNetNetlinkCbArgs *cbArgs)
{
    struct nlmsghdr *h = NULL;
    int32_t len, l, ret;

    for (h = (struct nlmsghdr *)buf; msgLen >= (int32_t)sizeof(*h); msgLen -= (int32_t)NLMSG_ALIGN((uint32_t)len),
         h = (struct nlmsghdr *)((char *)h + NLMSG_ALIGN((uint32_t)len))) {
        len = (int32_t)h->nlmsg_len;
        l = len - (int32_t)sizeof(*h);
        if (!DNetNetlinkMsgValidLen(msg, msgLen, len, l)) {
            DNET_LOGE("invalid msgLen %d nlMsgLen %d nlDataLen %d", msgLen, len, l);
            return DNET_FAILED;
        }
        if ((h->nlmsg_pid != netlink->local.nl_pid) || (h->nlmsg_seq != netlink->seq)) {
            DNET_LOGE("mismatch: msg pid %u local pid %u, msg seq %u local seq %u", h->nlmsg_pid, netlink->local.nl_pid,
                h->nlmsg_seq, netlink->seq);
            continue;
        }
        if (cbArgs == NULL) {
            if (h->nlmsg_type != NLMSG_ERROR) {
                DNET_LOGD("unexpected msg type %hu", h->nlmsg_type);
                continue;
            }
            ret = DNetNetlinkParseMsgErr(h, l);
            if (ret != DNET_OK) {
                DNET_LOGE("NLMSG_ERROR fail");
                return ret;
            }
            return DNET_NETLINK_MSG_DONE;
        } else {
            if (h->nlmsg_type == NLMSG_DONE) {
                DNET_LOGD("get NLMSG_DONE");
                return DNET_NETLINK_MSG_DONE;
            }
            if (h->nlmsg_type == NLMSG_ERROR) {
                DNET_LOGE("NLMSG_ERROR %d", DNetNetlinkParseMsgErr(h, l));
                return DNET_FAILED;
            }
            ret = cbArgs->cb(h, cbArgs->arg);
            if (ret < 0) {
                DNET_LOGE("cb fail %d", ret);
                return DNET_FAILED;
            }
        }
    }
    return msgLen;
}

static int32_t DNetNetlinkRecv(const DNetNetlink *netlink, const DNetNetlinkCbArgs *cbArgs)
{
    struct sockaddr_nl nladdr = { .nl_family = AF_NETLINK };
    struct iovec iov = {0};
    struct msghdr msg = {
        .msg_name = &nladdr,
        .msg_namelen = sizeof(nladdr),
        .msg_iov = &iov,
        .msg_iovlen = 1,
    };
    char *buf = NULL;
    int32_t len;

    do {
        len = DNetNetlinkRecvMsg(netlink->fd, &msg, &buf);
        if (len < 0) {
            DNET_LOGE("recvmsg len %d", len);
            return len;
        }
        if (msg.msg_namelen != sizeof(nladdr)) {
            DNET_LOGE("wrong msg namelen %d", msg.msg_namelen);
            free(buf);
            return DNET_FAILED;
        }
        if (nladdr.nl_pid != 0) {
            DNET_LOGD("nl_pid %u, not 0", nladdr.nl_pid);
            free(buf);
            continue;
        }
        len = DNetNetlinkParseMsg(netlink, &msg, len, buf, cbArgs);
        free(buf);
        if (len < 0) {
            DNET_LOGE("msg parse fail");
            return DNET_FAILED;
        }
        if ((msg.msg_flags & MSG_TRUNC) == MSG_TRUNC) {
            DNET_LOGI("msg truncated");
            continue;
        }
    } while (len <= 0);

    if (len == DNET_NETLINK_MSG_DONE) {
        return DNET_OK;
    }
    DNET_LOGE("remnant length %d", len);
    return DNET_FAILED;
}

int32_t DNetNetlinkSendAndRecv(DNetNetlink *netlink, struct nlmsghdr *n, const DNetNetlinkCbArgs *cbArgs)
{
    struct sockaddr_nl nladdr = { .nl_family = AF_NETLINK };
    struct iovec iov = {
        .iov_base = n,
        .iov_len = n->nlmsg_len
    };
    struct msghdr msg = {
        .msg_name = &nladdr,
        .msg_namelen = sizeof(nladdr),
        .msg_iov = &iov,
        .msg_iovlen = 1,
    };
    int32_t len;

    n->nlmsg_seq = ++netlink->seq;
    if (cbArgs == NULL) {
        n->nlmsg_flags |= NLM_F_ACK;
    }

    len = (int32_t)sendmsg(netlink->fd, &msg, 0);
    if (len < 0) {
        DNET_LOGE("sendmsg fail %d", errno);
        return DNET_FAILED;
    }

    return DNetNetlinkRecv(netlink, cbArgs);
}

int32_t DNetNetlinkAddAttr(struct nlmsghdr *n, uint32_t maxLen, uint16_t type, const void *data, uint16_t dataLen)
{
    uint16_t len = RTA_LENGTH(dataLen);
    uint32_t length = (uint32_t)NLMSG_ALIGN(n->nlmsg_len) + (uint32_t)RTA_ALIGN(len);
    struct rtattr *rtattr = NULL;

    if (length > maxLen) {
        DNET_LOGE("len mismatch %u > %u", length, maxLen);
        return DNET_FAILED;
    }
    rtattr = NLMSG_TAIL(n);
    rtattr->rta_type = type;
    rtattr->rta_len = len;
    if (dataLen != 0) {
        (void)memcpy_s(RTA_DATA(rtattr), dataLen, data, dataLen);
    }
    n->nlmsg_len = length;
    return DNET_OK;
}

struct rtattr *DNetNetlinkAddNest(struct nlmsghdr *n, uint32_t maxLen, uint16_t type)
{
    struct rtattr *nest = NLMSG_TAIL(n);

    if (DNetNetlinkAddAttr(n, maxLen, type, NULL, 0) == DNET_OK) {
        return nest;
    } else {
        return NULL;
    }
}

void DNetNetlinkParseRtattrFlags(struct rtattr *tb[], int tbMax, struct rtattr *rta, int len, unsigned short flags)
{
    unsigned short type;
    int length = len;

    (void)memset_s(tb, sizeof(struct rtattr *) * ((uint32_t)tbMax + 1), 0,
        sizeof(struct rtattr *) * ((uint32_t)tbMax + 1));
    while (RTA_OK(rta, length)) {
        type = rta->rta_type & ~flags;
        if ((type <= tbMax) && (tb[type] == NULL)) {
            tb[type] = rta;
        }
        rta = RTA_NEXT(rta, length);
    }
    if (length != 0) {
        DNET_LOGI("remnant len %d", length);
    }
}
