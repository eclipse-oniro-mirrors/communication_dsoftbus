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

#include <stdbool.h>
#include <unistd.h>
#include <netlink/genl/genl.h>
#include "securec.h"
#include "dlog.h"
#include "device_common.h"
#ifdef NSTACKX_WITH_WIFI_SDK
#include <sys/ioctl.h>
#include "v1_1/iwlan_interface.h"
#include "wifi_p2p.h"
#endif
#include "dnet_chload.h"

#ifdef NSTACKX_WITH_WIFI_SDK
#define FREQUENCY_2G_FIRST 2412
#define FREQUENCY_2G_LAST  2472
#define FREQUENCY_5G_FIRST 5170
#define FREQUENCY_5G_LAST  5825

#define CHANNEL_2G_FIRST   1
#define CHANNEL_2G_LAST    13
#define CHANNEL_5G_FIRST   34
#define CHANNEL_5G_LAST    165

#define FREQUENCY_STEP     5
#define FREQUENCY_INVALID  (-1)
#define CHANNEL_INVALID    (-1)

#define WLAN_SERVICE_NAME "wlan_hal_c_service"
#define MEAS_TIME_PER_CHAN_MS (15)
#define GET_MEAS_RESULT_DELAY_US (100 * 1000)

static int DnetFrequencyToChannel(int frequency)
{
    if (frequency >= FREQUENCY_2G_FIRST && frequency <= FREQUENCY_2G_LAST) {
        return (frequency - FREQUENCY_2G_FIRST) / FREQUENCY_STEP + CHANNEL_2G_FIRST;
    } else if (frequency >= FREQUENCY_5G_FIRST && frequency <= FREQUENCY_5G_LAST) {
        return (frequency - FREQUENCY_5G_FIRST) / FREQUENCY_STEP + CHANNEL_5G_FIRST;
    } else {
        return CHANNEL_INVALID;
    }
}

static int32_t DnetGetChannelId(void)
{
    int32_t frequency;
    int32_t channelId;
    WifiP2pGroupInfo groupInfo;
    WifiErrorCode ret = GetCurrentGroup(&groupInfo);
    if (ret != 0) {
        return DNET_FAILED;
    }
    frequency = groupInfo.frequency;
    channelId = DnetFrequencyToChannel(frequency);
    return channelId;
}

int32_t DNetGetChloadBySdk(const char *ifName)
{
    struct IWlanInterface *wlanObj = IWlanInterfaceGetInstance(WLAN_SERVICE_NAME, false);
    if (wlanObj == NULL) {
        DNET_LOGE("WlanInterfaceGetInstance fail.");
        return DNET_FAILED;
    }

    struct MeasChannelParam measChannelParam;
    measChannelParam.channelId = DnetGetChannelId();
    measChannelParam.measTime = MEAS_TIME_PER_CHAN_MS;
    int32_t ret = wlanObj->StartChannelMeas(wlanObj, ifName, &measChannelParam);
    if (ret != HDF_SUCCESS) {
        DNET_LOGE("StartChannelMeas fail");
        IWlanInterfaceReleaseInstance(WLAN_SERVICE_NAME, wlanObj, false);
        return DNET_FAILED;
    }

    (void)usleep(GET_MEAS_RESULT_DELAY_US);
    struct MeasChannelResult measChannelResult;
    ret = wlanObj->GetChannelMeasResult(wlanObj, ifName, &measChannelResult);
    if (ret != HDF_SUCCESS) {
        IWlanInterfaceReleaseInstance(WLAN_SERVICE_NAME, wlanObj, false);
        DNET_LOGE("GetChannelMeasResult failed ret=%d", ret);
        return DNET_FAILED;
    }

    DNET_LOGI("get current Channel Chload finished chload=%d", measChannelResult.chload);
    IWlanInterfaceReleaseInstance(WLAN_SERVICE_NAME, wlanObj, false);
    return measChannelResult.chload;
}

static bool DnetCheckIfUp(const char *ifName)
{
    int sfd;
    struct ifreq ifr;

    sfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sfd < 0) {
        DNET_LOGE("socket error %d\n", errno);
        return false;
    }

    if (strcpy_s(ifr.ifr_name, IFNAMSIZ, ifName) != EOK) {
        DNET_LOGE("strcpy_s failed");
        close(sfd);
        return false;
    }

    if (ioctl(sfd, SIOCGIFFLAGS, &ifr) < 0) {
        close(sfd);
        return false;
    }

    close(sfd);
    if ((unsigned short)ifr.ifr_flags & IFF_RUNNING) {
        return true;
    }
    return false;
}
#endif

typedef struct {
    struct nl_sock *nlSocket;
    int nlId;
    uint32_t ifIndex;
    uint32_t chload;
    uint8_t bssId[ETH_ALEN];
    bool chloadUpdate;
    bool bssIdUpdate;
} DNetChload;

static int GetChloadFromStationInfo(struct nl_msg *msg, void *arg)
{
    uint32_t load = 0;
    int ret = GetStationChload(msg, &load);
    if (ret == 0) {
        DNetChload *chload = (DNetChload *)arg;
        chload->chload = load;
        chload->chloadUpdate = true;
    }

    return NL_SKIP;
}

static bool GetChload(DNetChload *chload)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(chload->nlId, chload->ifIndex, 0, NL80211_CMD_GET_STATION);
    if (msg == NULL) {
        return false;
    }

    if (nla_put(msg, NL80211_ATTR_MAC, ETH_ALEN, chload->bssId)) {
        nlmsg_free(msg);
        DNET_LOGE("nla_put failed");
        return false;
    }

    if (NlSendAndRecv(chload->nlSocket, msg, GetChloadFromStationInfo, chload) == 0) {
        return true;
    }

    DNET_LOGE("Failed");
    return false;
}

static int DNetGetBssIdFromScan(struct nl_msg *msg, void *arg)
{
    struct nlattr **tb = NULL;
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *bss[NL80211_BSS_MAX + 1] = {NULL};
    static struct nla_policy policy[NL80211_BSS_MAX + 1] = {
        [NL80211_BSS_BSSID] = { .type = NLA_UNSPEC },
        [NL80211_BSS_STATUS] = { .type = NLA_U32 },
    };

    tb = malloc(sizeof(struct nlattr *) * (NL80211_ATTR_MAX + 1));
    if (tb == NULL) {
        DNET_LOGE("malloc failed");
        return NL_SKIP;
    }
    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);

    if (tb[NL80211_ATTR_BSS] == NULL) {
        DNET_LOGE("NL80211_ATTR_BSS not set");
        free(tb);
        return NL_SKIP;
    }
    if (nla_parse_nested(bss, NL80211_BSS_MAX, tb[NL80211_ATTR_BSS], policy)) {
        DNET_LOGE("Failed to parse nested attributes");
        free(tb);
        return NL_SKIP;
    }

    if (bss[NL80211_BSS_STATUS] == NULL) {
        free(tb);
        return NL_SKIP;
    }
    if (bss[NL80211_BSS_BSSID] == NULL) {
        DNET_LOGE("NL80211_BSS_BSSID not set");
        free(tb);
        return NL_SKIP;
    }

    DNetChload *chload = (DNetChload *)arg;
    (void)memcpy_s(chload->bssId, ETH_ALEN, nla_data(bss[NL80211_BSS_BSSID]), ETH_ALEN);
    chload->bssIdUpdate = true;
    free(tb);
    return NL_SKIP;
}

static bool DNetGetBssId(DNetChload *chload)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(chload->nlId, chload->ifIndex, NLM_F_DUMP, NL80211_CMD_GET_SCAN);
    if (msg == NULL) {
        DNET_LOGE("create nl msg fail");
        return false;
    }

    if (NlSendAndRecv(chload->nlSocket, msg, DNetGetBssIdFromScan, chload) == 0) {
        return true;
    }

    DNET_LOGE("Failed");
    return false;
}

static int32_t DNetChloadInit(DNetChload *chload, const char *ifName)
{
    if (!GetIfIndex(ifName, &chload->ifIndex)) {
        DNET_LOGE("get ifIndex of %s fail", ifName);
        return DNET_FAILED;
    }
    chload->nlSocket = CreateNlSocket(&chload->nlId);
    if (chload->nlSocket == NULL) {
        DNET_LOGE("CreateNlSocket fail");
        return DNET_FAILED;
    }
    return DNET_OK;
}

static void DNetChloadDeinit(DNetChload *chload)
{
    if (chload->nlSocket != NULL) {
        nl_close(chload->nlSocket);
        nl_socket_free(chload->nlSocket);
    }
    (void)memset_s(chload, sizeof(DNetChload), 0, sizeof(DNetChload));
}

int32_t DNetGetChload(DNetDeviceType type, uint32_t ifType, const char *ifName)
{
    DNetChload chload;
    int32_t ret = DNET_FAILED;

    if (type != DNET_DEVICE_HISI) {
        DNET_LOGE("only support hisi");
        return DNET_FAILED;
    }

    if (ifType == NL80211_IFTYPE_P2P_GO) {
#ifdef NSTACKX_WITH_WIFI_SDK
        ifName = "wlan0";
        if (!DnetCheckIfUp(ifName)) {
            /* get chload by Channel Measure on wlan0 */
            return DNetGetChloadBySdk(ifName);
        }
        /* continue get chload on wlan0 instead */
#else
        DNET_LOGE("NL80211_IFTYPE_P2P_GO unsupport");
        return DNET_FAILED;
#endif
    }

    (void)memset_s(&chload, sizeof(chload), 0, sizeof(chload));
    if (DNetChloadInit(&chload, ifName) != DNET_OK) {
        DNET_LOGE("chload init fail");
        return DNET_FAILED;
    }
    if (!DNetGetBssId(&chload)) {
        DNET_LOGE("get dev %s bssid fail", ifName);
        goto RET;
    }
    if (!chload.bssIdUpdate) {
        DNET_LOGE("dev %s bssid not update", ifName);
        goto RET;
    }
    if (!GetChload(&chload)) {
        DNET_LOGE("get dev %s chload fail", ifName);
        goto RET;
    }
    if (!chload.chloadUpdate) {
        DNET_LOGE("dev %s chload not update", ifName);
        goto RET;
    }
    ret = (int32_t)chload.chload;
    if (ret < 0 || ret > DNET_MAX_CHLOAD) {
        DNET_LOGE("invalid chload %d", ret);
        ret = DNET_NUM_LIMIT;
    }
RET:
    DNetChloadDeinit(&chload);
    return ret;
}
