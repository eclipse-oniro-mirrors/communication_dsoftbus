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

#ifndef DNET_NETLINK_H
#define DNET_NETLINK_H
#include <stdint.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#define NLMSG_TAIL(n) ((struct rtattr *)(((void *)(n)) + NLMSG_ALIGN((n)->nlmsg_len)))

typedef struct {
    int32_t fd;
    struct sockaddr_nl local;
    uint32_t seq;
    int32_t protocol;
} DNetNetlink;

typedef int32_t (*DNetNetlinkCb)(const struct nlmsghdr *n, void *arg);

typedef struct {
    DNetNetlinkCb cb;
    void *arg;
} DNetNetlinkCbArgs;

int32_t DNetNetlinkOpen(DNetNetlink *netlink, int protocol);
void DNetNetlinkClose(DNetNetlink *netlink);
int32_t DNetNetlinkSendAndRecv(DNetNetlink *netlink, struct nlmsghdr *n, const DNetNetlinkCbArgs *cbArgs);
int32_t DNetNetlinkAddAttr(struct nlmsghdr *n, uint32_t maxLen, uint16_t type, const void *data, uint16_t dataLen);
struct rtattr *DNetNetlinkAddNest(struct nlmsghdr *n, uint32_t maxLen, uint16_t type);

static inline void DNetNetlinkAddNestLen(struct nlmsghdr *n, struct rtattr *nest)
{
    nest->rta_len = (void *)NLMSG_TAIL(n) - (void *)nest;
}

void DNetNetlinkParseRtattrFlags(struct rtattr *tb[], int tbMax, struct rtattr *rta, int len, unsigned short flags);

#ifdef __cplusplus
}
#endif

#endif /* DNET_NETLINK_H */
