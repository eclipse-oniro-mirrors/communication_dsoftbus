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

#ifdef FILLP_SUPPORT_WIFI_RATE
#include "spunge_wifi.h"
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include "spunge_stack.h"
#include "nstackx_dev.h"
#include "fillp_dfx.h"
#include "spunge_assist_msg_box.h"

/* maxWifiSendRate = 7/8 pcb->maxWifiSendRate + 1/8 maxWifiSendRate */
#define FILLP_WIFI_UPDATE_RATE(_pre, _cur) (((_pre) * 7 + (_cur)) >> 3U)

static FILLP_BOOL SpungeWifiInfoUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst,
    struct SpungeWifiInfo *wifiInfo)
{
    FILLP_BOOL found = FILLP_FALSE;
    FILLP_INT32 ret;

    if (strncmp(pcb->devName, wifiInfo->devName, IFNAMESIZE) == 0) {
        FILLP_UINT32 maxRate;
        found = FILLP_TRUE;
        if (wifiInfo->infoTs > pcb->fpcb.sendRateTs) {
            pcb->fpcb.selfWifiTxRate = wifiInfo->wifiInfo.txRate;
            pcb->fpcb.selfWifiRxRate = wifiInfo->wifiInfo.rxRate != 0 ? wifiInfo->wifiInfo.rxRate :
                wifiInfo->wifiInfo.txRate;

            ret = GetConngestSendRateDMsg(pcb->devName, pcb->fpcb.selfWifiTxRate, pcb->fpcb.peerWifiRate,
                &maxRate, FILLP_FRAME_MTU);
            if (ret != ERR_OK) {
                FILLP_LOGDBG("Calculate max rate failure");
                return found;
            }
            pcb->fpcb.sendRateTs = wifiInfo->infoTs;
            FILLP_UINT32 maxWifiSendRate = maxRate * KB_SIZE * BITINBYTE; // to Kbps
            if (pcb->fpcb.maxWifiSendRate != 0) {
                pcb->fpcb.maxWifiSendRate = FILLP_WIFI_UPDATE_RATE(pcb->fpcb.maxWifiSendRate, maxWifiSendRate);
            } else {
                pcb->fpcb.maxWifiSendRate = maxWifiSendRate;
            }
            FILLP_LOGINF("WIFI INFO: tx=%uMbps, rx=%uMbps, maxRate=%uKbps", pcb->fpcb.selfWifiTxRate,
                pcb->fpcb.peerWifiRate, pcb->fpcb.maxWifiSendRate);
        } else if (wifiInfo->infoTs < inst->curTime &&
                   (inst->curTime - UTILS_MAX(pcb->fpcb.sendRateTs, wifiInfo->infoTs)) > GET_WIFI_INFO_ITV) {
            pcb->fpcb.sendRateTs = inst->curTime;
            wifiInfo->wakeTs = inst->curTime;
            wifiInfo->waitingProcess = FILLP_TRUE;
            /* wakeup the wifiInfo thread */
            SpungeAssistWakeUp(inst);
        }
    }
    return found;
}

static void SpungeWifiInfoNewNode(struct SpungeWifiInfo *wifiInfo, struct SpungeInstance *inst,
    FILLP_CONST struct SpungePcb *pcb)
{
    FILLP_INT32 ret = SYS_ARCH_SEM_WAIT(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT lock failed");
        return;
    }
    (void)strncpy_s(wifiInfo->devName, IFNAMESIZE, pcb->devName, IFNAMESIZE - 1);
    wifiInfo->wakeTs = inst->curTime;
    wifiInfo->infoTs = 0;
    wifiInfo->waitingProcess = FILLP_TRUE;
    ret = SYS_ARCH_SEM_POST(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST lock failed");
    }

    /* wakeup the wifiInfo thread */
    SpungeAssistWakeUp(inst);
}

static struct SpungeWifiInfo *SpungeWifiFindNode(struct SpungePcb *pcb, struct SpungeInstance *inst)
{
    FILLP_INT32 i, ret;
    FILLP_BOOL found = FILLP_FALSE;
    struct SpungeWifiInfo *unused = FILLP_NULL_PTR;
    struct SpungeWifiInfo *oldest = FILLP_NULL_PTR;
    struct SpungeWifiInfo *insert = FILLP_NULL_PTR;

    for (i = 0; i < FILLP_INST_WIFI_INFO_NUM; i++) {
        ret = SYS_ARCH_SEM_WAIT(&inst->wifiInfo[i].lock);
        if (ret != 0) {
            FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
            continue;
        }

        if (inst->wifiInfo[i].devName[0] == '\0') {
            if (unused == FILLP_NULL_PTR) {
                unused = &inst->wifiInfo[i];
            }
            goto WIFIINFOTIMEREND;
        } else {
            if (oldest == FILLP_NULL_PTR) {
                oldest = &inst->wifiInfo[i];
            } else if (inst->wifiInfo[i].wakeTs < oldest->wakeTs) {
                oldest = &inst->wifiInfo[i];
            }
        }

        found = SpungeWifiInfoUpdate(pcb, inst, &inst->wifiInfo[i]);
WIFIINFOTIMEREND:
        ret = SYS_ARCH_SEM_POST(&inst->wifiInfo[i].lock);
        if (ret != 0) {
            FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
        }
        if (found == FILLP_TRUE) {
            return FILLP_NULL_PTR;
        }
    }

    /* not found, add the wifi node to inst->wifiInfo */
    insert = (unused != FILLP_NULL_PTR) ? unused : oldest;
    if (insert == FILLP_NULL_PTR) {
        FILLP_LOGERR("find RES failure");
    }
    return insert;
}

void SpungeSendRateUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst)
{
    struct SpungeWifiInfo *insert = FILLP_NULL_PTR;

    if (!inst->wifiInited) {
        return;
    }

    if (pcb->devName[0] == 0) {
        FILLP_INT32 ret = GetInterfaceNameByIP(((struct sockaddr_in *)&pcb->localAddr)->sin_addr.s_addr,
            pcb->devName, IFNAMESIZE);
        if (ret != FILLP_OK) {
            FILLP_LOGERR("Get dev name failed");
            return;
        }
    }

    if (pcb->fpcb.sendRateTs >= inst->curTime) {
        return;
    }

    insert = SpungeWifiFindNode(pcb, inst);
    if (insert == FILLP_NULL_PTR) {
        return;
    }
    SpungeWifiInfoNewNode(insert, inst, pcb);
}

static void SpungeWifiInfoGet(struct SpungeWifiInfo *wifiInfo)
{
    char devName[IFNAMESIZE];
    FILLP_INT ret;
    ret = SYS_ARCH_SEM_WAIT(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
        return;
    }

    if (wifiInfo->waitingProcess == FILLP_FALSE) {
        goto RELEASE_EXIT;
    }

    (void)memcpy_s(devName, IFNAMESIZE, wifiInfo->devName, IFNAMESIZE);
    if (devName[0] == '\0') {
        goto RELEASE_EXIT;
    }

    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    if (curTime > wifiInfo->wakeTs &&
        (curTime - wifiInfo->wakeTs) > FILLP_UTILS_MS2US(FILLP_DEFAULT_APP_KEEP_ALIVE_TIME)) {
        /* reclaim the unused item */
        wifiInfo->devName[0] = '\0';
        goto RELEASE_EXIT;
    }
    ret = SYS_ARCH_SEM_POST(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
    }

    WifiStationInfo selfWifiStationInfo;
    (void)memset_s(&selfWifiStationInfo, sizeof(selfWifiStationInfo), 0, sizeof(selfWifiStationInfo));
    ret = GetWifiInfoDMsg(devName, &selfWifiStationInfo);
    if (ret != ERR_OK) {
        FILLP_LOGERR("Get WiFi %s info failed", devName);
        return;
    }

    ret = SYS_ARCH_SEM_WAIT(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
        return;
    }

    if (strncmp(devName, wifiInfo->devName, IFNAMESIZE) == 0) {
        (void)memcpy_s(&wifiInfo->wifiInfo, sizeof(WifiStationInfo), &selfWifiStationInfo,
            sizeof(WifiStationInfo));
        wifiInfo->infoTs = curTime;
        wifiInfo->waitingProcess = FILLP_FALSE;
    }

RELEASE_EXIT:
    ret = SYS_ARCH_SEM_POST(&wifiInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
    }
}

void SpungeWifiEvent(struct SpungeInstance *inst)
{
    FILLP_INT i;

    if (!inst->wifiInited) {
        return;
    }

    for (i = 0; i < FILLP_INST_WIFI_INFO_NUM; i++) {
        SpungeWifiInfoGet(&inst->wifiInfo[i]);
    }
}

FILLP_INT SpungeWifiInit(struct SpungeInstance *inst)
{
    FILLP_INT ret;
    FILLP_INT i;
    struct sockaddr_nl addr;

    inst->netlinkFd = FILLP_SOCKET(PF_NETLINK, SOCK_RAW | SOCK_NONBLOCK, NETLINK_ROUTE);
    if (inst->netlinkFd == -1) {
        FILLP_LOGERR("couldn't open NETLINK_ROUTE socket");
        return ERR_NORES;
    }

    (void)memset_s(&addr, sizeof(addr), 0, sizeof(addr));
    addr.nl_family = AF_NETLINK;
    addr.nl_groups = RTMGRP_IPV4_IFADDR;

    if (FILLP_BIND(inst->netlinkFd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        FILLP_LOGERR("bind failed");
        (void)FILLP_CLOSE(inst->netlinkFd);
        inst->netlinkFd = -1;
        return ERR_NORES;
    }
    if (g_udpIo.maxUdpSock < inst->netlinkFd) {
        g_udpIo.maxUdpSock = inst->netlinkFd;
    }
    FILLP_FD_SET((FILLP_UINT)inst->netlinkFd, g_udpIo.readSet);

    (void)memset_s(inst->wifiInfo, sizeof(inst->wifiInfo), 0, sizeof(inst->wifiInfo));
    for (i = 0; i < FILLP_INST_WIFI_INFO_NUM; i++) {
        ret = SYS_ARCH_SEM_INIT(&inst->wifiInfo[i].lock, 1);
        if (ret != FILLP_OK) {
            while (i > 0) {
                (void)SYS_ARCH_SEM_DESTROY(&inst->wifiInfo[i - 1].lock);
                i--;
            }
            (void)FILLP_CLOSE(inst->netlinkFd);
            inst->netlinkFd = -1;
            return ERR_NORES;
        }
    }

    inst->wifiInited = FILLP_TRUE;
    return ERR_OK;
}

void SpungeWifiFreeResource(struct SpungeInstance *inst)
{
    FILLP_INT i;

    if (!inst->wifiInited) {
        return;
    }

    for (i = 0; i < FILLP_INST_WIFI_INFO_NUM; i++) {
        (void)SYS_ARCH_SEM_DESTROY(&inst->wifiInfo[i].lock);
    }

    if (inst->netlinkFd != -1) {
        (void)FILLP_CLOSE(inst->netlinkFd);
        inst->netlinkFd = -1;
    }

    inst->wifiInited = FILLP_FALSE;
}

static void SpungeIpaddrRemoved(FILLP_UINT32 ipaddr, struct SpungeInstance *inst)
{
    struct HlistNode *pcbNode = FILLP_NULL_PTR;
    struct SpungePcb *pcb = FILLP_NULL_PTR;

    pcbNode = HLIST_FIRST(&inst->pcbList.list);
    while (pcbNode != FILLP_NULL_PTR) {
        pcb = SpungePcbListNodeEntry(pcbNode);
        pcbNode = pcbNode->next;

        struct sockaddr_in *localAddr = (struct sockaddr_in *)&pcb->localAddr;
        /* now only AF_INET is supported */
        if (localAddr->sin_family == AF_INET && localAddr->sin_addr.s_addr == ipaddr) {
            struct FtNetconn *netconn = pcb->conn;
            struct FtSocket *sock = (struct FtSocket *)netconn->sock;

            if (netconn->state != CONN_STATE_CONNECTED && netconn->state != CONN_STATE_CONNECTING &&
                netconn->state != CONN_STATE_LISTENING) {
                continue;
            }
            FILLP_LOGINF("Shutdown sock id %d", sock->index);
            FillpDfxSockLinkAndQosNotify(sock, FILLP_DFX_LINK_IP_REMOVED);
            SpungeShutdownSock(sock, SPUNGE_SHUT_RDWR);
            sock->errEvent |= SPUNGE_EPOLLERR;
            SpungeEpollEventCallback(sock, (FILLP_INT)SPUNGE_EPOLLIN | (FILLP_INT)SPUNGE_EPOLLERR, 1);
            SpungeConnClosed(netconn);
        }
    }
}

static void SpungeParseNetlinkMsg(struct nlmsghdr *nlh, struct SpungeInstance *inst)
{
    struct ifaddrmsg *ifa = (struct ifaddrmsg *)NLMSG_DATA(nlh);
    struct rtattr *rth = IFA_RTA(ifa);
    FILLP_ULONG rtl = IFA_PAYLOAD(nlh);

    while (rtl && RTA_OK(rth, rtl)) {
        if (rth->rta_type == IFA_LOCAL) {
            FILLP_UINT32 ipaddr = *(uint32_t *)RTA_DATA(rth);
            SpungeIpaddrRemoved(ipaddr, inst);
        }
        rth = RTA_NEXT(rth, rtl);
    }
}

void SpungeWifiNetlinkRecv(struct SpungeInstance *inst)
{
    if (!inst->wifiInited) {
        return;
    }

    if (!FILLP_FD_ISSET(inst->netlinkFd, g_udpIo.readableSet)) {
        return;
    }

    char buf[NLMSG_SPACE(NETLINK_BUFSIZE)];
    struct sockaddr_in6 addr;
    FILLP_SIZE_T addLen = sizeof(struct sockaddr_in6);
    ssize_t len = FILLP_RECVFROM(inst->netlinkFd, buf, sizeof(buf), 0, &addr, &addLen);
    if (len == -1) {
        FILLP_LOGERR("recv failed");
        return;
    }

    struct nlmsghdr *nlh = (struct nlmsghdr *)buf;
    while ((NLMSG_OK(nlh, (unsigned int)len)) && (nlh->nlmsg_type != NLMSG_DONE)) {
        if (nlh->nlmsg_type == RTM_DELADDR) {
            SpungeParseNetlinkMsg(nlh, inst);
        }
        nlh = NLMSG_NEXT(nlh, len);
    }
}

#endif
