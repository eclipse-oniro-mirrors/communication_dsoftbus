/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#include "helper.h"
#include <net/if.h>
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "dlog.h"
#include "securec.h"

#define NL_SOCKET_BUFFER_SIZE 8192
#define NL_NOT_READY 1

bool GetIfIndex(const char *ifName, uint32_t *ifIndex)
{
    *ifIndex = if_nametoindex(ifName);
    if (*ifIndex == 0) {
        DNET_LOGE("if_nametoindex failed");
        return false;
    }

    return true;
}

struct nl_sock *CreateNlSocket(int *nlId)
{
    struct nl_sock *sk = nl_socket_alloc();
    if (!sk) {
        DNET_LOGE("Failed to allocate netlink socket");
        return NULL;
    }

    (void)nl_socket_set_buffer_size(sk, NL_SOCKET_BUFFER_SIZE, NL_SOCKET_BUFFER_SIZE);

    if (genl_connect(sk) != 0) {
        DNET_LOGE("Failed to connect to netlink socket");
        nl_close(sk);
        nl_socket_free(sk);
        return NULL;
    }

    *nlId = genl_ctrl_resolve(sk, "nl80211");
    if (*nlId < 0) {
        DNET_LOGE("Nl80211 interface not found");
        nl_close(sk);
        nl_socket_free(sk);
        return NULL;
    }

    return sk;
}

struct nl_msg *CreateNlMsg(int nlId, uint32_t ifIndex, int flags, uint8_t cmd)
{
    struct nl_msg *msg = nlmsg_alloc();
    if (!msg) {
        DNET_LOGE("nlmsg_alloc failed");
        return NULL;
    }

    if (!genlmsg_put(msg, 0, 0, nlId, 0, flags, cmd, 0) ||
        nla_put_u32(msg, NL80211_ATTR_IFINDEX, ifIndex)) {
        nlmsg_free(msg);
        DNET_LOGE("genlmsg_put failed");
        return NULL;
    }

    return msg;
}

static int AckHandler(struct nl_msg *msg, void *arg)
{
    (void)msg;
    int *err = (int *)arg;
    *err = 0;
    DNET_LOGD("Acked");
    return NL_STOP;
}

static int FinishHandler(struct nl_msg *msg, void *arg)
{
    (void)msg;
    int *ret = (int *)arg;
    *ret = 0;
    DNET_LOGD("Finished");
    return NL_SKIP;
}

static int ErrorHandler(struct sockaddr_nl *addr, struct nlmsgerr *err, void *arg)
{
    (void)addr;
    int *ret = (int *)arg;
    *ret = err->error;
    DNET_LOGD("error=%d", err->error);
    return NL_SKIP;
}

int NlSendAndRecv(struct nl_sock *nlSocket, struct nl_msg *msg, ValidHandlerCb validHandler, void *validData)
{
    int err = 0;
    struct nl_cb *cb = nl_cb_alloc(NL_CB_DEFAULT);
    if (!cb) {
        DNET_LOGE("nl_cb_alloc failed");
        goto out;
    }

    err = nl_send_auto_complete(nlSocket, msg);
    if (err < 0) {
        DNET_LOGE("nl_send_auto_complete failed: %d", err);
        goto out;
    }

    err = NL_NOT_READY;

    (void)nl_cb_err(cb, NL_CB_CUSTOM, ErrorHandler, &err);
    (void)nl_cb_set(cb, NL_CB_FINISH, NL_CB_CUSTOM, FinishHandler, &err);
    (void)nl_cb_set(cb, NL_CB_ACK, NL_CB_CUSTOM, AckHandler, &err);

    if (validHandler) {
        (void)nl_cb_set(cb, NL_CB_VALID, NL_CB_CUSTOM, validHandler, validData);
    }

    /* err will changed in nl_recvmsgs's callback */
    while (*((volatile int *)&err) > 0) {
        int res = nl_recvmsgs(nlSocket, cb);
        if (res < 0) {
            DNET_LOGE("nl_recvmsgs failed: %d", res);
        }
    }
out:
    nl_cb_put(cb);
    nlmsg_free(msg);
    return err;
}

bool CanGetIfIp(int fd, const char *ifName)
{
    struct ifreq ifr;
    if (strcpy_s(ifr.ifr_name, IFNAMSIZ, ifName) != EOK) {
        DNET_LOGE("strcpy_s failed");
        return false;
    }

    if (ioctl(fd, SIOCGIFADDR, &ifr) < 0) {
        DNET_LOGD("ioctl failed");
        return false;
    }

    return true;
}

bool GetMac(const char *ifName, uint8_t *buf, uint16_t bufSize)
{
    struct ifreq ifreq;
    int sock;
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == -1) {
        DNET_LOGE("create socket error, errno %d!", errno);
        return false;
    }
    if (strcpy_s(ifreq.ifr_name, sizeof(ifreq.ifr_name), ifName) != EOK) {
        DNET_LOGE("strcpy_s failed!");
        goto GET_MAC_FAIL;
    }
    if (ioctl(sock, SIOCGIFHWADDR, &ifreq) == -1) {
        DNET_LOGE("ioctl failed! errno %d", errno);
        goto GET_MAC_FAIL;
    }
    if (memcpy_s(buf, bufSize, ifreq.ifr_hwaddr.sa_data, ETH_ALEN) != EOK) {
        DNET_LOGE("memcpy_s failed!");
        goto GET_MAC_FAIL;
    }
    (void)close(sock);
    return true;

GET_MAC_FAIL:
    (void)close(sock);
    return false;
}
