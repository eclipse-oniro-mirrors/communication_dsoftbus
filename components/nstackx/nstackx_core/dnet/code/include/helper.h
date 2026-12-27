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

#ifndef DNET_HELPER_H
#define DNET_HELPER_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <linux/nl80211.h>
#include <netlink/netlink.h>

#ifndef ETH_ALEN
#define ETH_ALEN 6
#endif

typedef int (*ValidHandlerCb)(struct nl_msg *msg, void *arg);

bool GetIfIndex(const char *ifName, uint32_t *ifIndex);
struct nl_sock *CreateNlSocket(int *nlId);
struct nl_msg *CreateNlMsg(int nlId, uint32_t ifIndex, int flags, uint8_t cmd);
int NlSendAndRecv(struct nl_sock *nlSocket, struct nl_msg *msg, ValidHandlerCb validHandler, void *validData);
bool CanGetIfIp(int fd, const char *ifName);
bool GetMac(const char *ifName, uint8_t *buf, uint16_t bufSize);

#endif
