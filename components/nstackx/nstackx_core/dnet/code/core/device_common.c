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

#include "device_common.h"
#include <netlink/genl/genl.h>
#include "dlog.h"
#include "securec.h"

#define MAX_ALLOWED_FAILURES 10

static void SetBssId(DeviceCommon *device, const uint8_t *bssId);
static void SetIfType(DeviceCommon *device, uint32_t ifType);

int GetStationChload(struct nl_msg *msg, uint32_t *chload)
{
    struct nlattr **tb = NULL;
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *sinfo[NL80211_STA_INFO_MAX_EXT + 1] = {NULL};
    static struct nla_policy policy[NL80211_STA_INFO_MAX_EXT + 1] = {
        [NL80211_STA_INFO_CHANLOAD] = { .type = NLA_U32 },
    };

    tb = malloc(sizeof(struct nlattr *) * (NL80211_ATTR_MAX + 1));
    if (tb == NULL) {
        DNET_LOGE("malloc failed");
        return -1;
    }
    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);
    if (tb[NL80211_ATTR_STA_INFO] == NULL) {
        free(tb);
        return -1;
    }

    if (nla_parse_nested(sinfo, NL80211_STA_INFO_MAX_EXT, tb[NL80211_ATTR_STA_INFO], policy)) {
        DNET_LOGD("Filed to parse nested attributes");
        free(tb);
        return -1;
    }

    if (sinfo[NL80211_STA_INFO_CHANLOAD] == NULL) {
        DNET_LOGD("NL80211_STA_INFO_CHANLOAD not set");
        free(tb);
        return -1;
    }

    *chload = nla_get_u32(sinfo[NL80211_STA_INFO_CHANLOAD]);
    free(tb);
    return 0;
}

static int GetStationResult(struct nl_msg *msg, void *arg)
{
    uint32_t chload = 0;
    int ret = GetStationChload(msg, &chload);
    if (ret == 0) {
        Device *p = (Device *)arg;
        SetWorkingChannleChload(p, chload);
    }

    return NL_SKIP;
}

static int GetScanResult(struct nl_msg *msg, void *arg)
{
    struct nlattr *tb[NL80211_ATTR_MAX + 1] = {NULL};
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *bss[NL80211_BSS_MAX + 1] = {NULL};
    static struct nla_policy policy[NL80211_BSS_MAX + 1] = {
        [NL80211_BSS_FREQUENCY] = { .type = NLA_U32 },
        [NL80211_BSS_BSSID] = { .type = NLA_UNSPEC },
        [NL80211_BSS_STATUS] = { .type = NLA_U32 },
    };

    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);

    if (!tb[NL80211_ATTR_BSS]) {
        return NL_SKIP;
    }
    if (nla_parse_nested(bss, NL80211_BSS_MAX, tb[NL80211_ATTR_BSS], policy)) {
        DNET_LOGD("Failed to parse nested attributes");
        return NL_SKIP;
    }

    if (!bss[NL80211_BSS_STATUS]) {
        return NL_SKIP;
    }

    DeviceCommon *p = (DeviceCommon *)arg;
    if (!bss[NL80211_BSS_BSSID]) {
        return NL_SKIP;
    } else {
        SetBssId(p, (uint8_t *)nla_data(bss[NL80211_BSS_BSSID]));
    }

    if (bss[NL80211_BSS_FREQUENCY]) {
        SetWorkingChannleFreq(&p->device, nla_get_u32(bss[NL80211_BSS_FREQUENCY]));
    }

    return NL_SKIP;
}

static int GetInterfaceResult(struct nl_msg *msg, void *arg)
{
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *tb[NL80211_ATTR_MAX + 1] = {NULL};

    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);
    if (tb[NL80211_ATTR_IFTYPE]) {
        SetIfType((DeviceCommon *)arg, nla_get_u32(tb[NL80211_ATTR_IFTYPE]));
    }

    return NL_SKIP;
}

static void SetIfType(DeviceCommon *device, uint32_t ifType)
{
    DNET_LOGI("ifType=%u", ifType);
    device->ifType = ifType;
}

static void SetBssId(DeviceCommon *device, const uint8_t *bssId)
{
    int ret = memcpy_s(device->bssId, sizeof(device->bssId), bssId, ETH_ALEN);
    if (ret != EOK) {
        DNET_LOGE("memcpy_s failed: %d", ret);
    }
}

static bool GetInterface(Device *device)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, 0, NL80211_CMD_GET_INTERFACE);
    if (!msg) {
        return false;
    }

    if (NlSendAndRecv(device->nlSocket, msg, GetInterfaceResult, device) == 0) {
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static bool GetScan(Device *device)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, NLM_F_DUMP, NL80211_CMD_GET_SCAN);
    if (!msg) {
        return false;
    }

    if (NlSendAndRecv(device->nlSocket, msg, GetScanResult, device) == 0) {
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static uint8_t *GetBssId(Device *device)
{
    DeviceCommon *common = (DeviceCommon *)device;
    return common->bssId;
}

static bool GetStation(Device *device)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, 0, NL80211_CMD_GET_STATION);
    if (!msg) {
        return false;
    }

    if (nla_put(msg, NL80211_ATTR_MAC, ETH_ALEN, GetBssId(device))) {
        nlmsg_free(msg);
        DNET_LOGE("nla_put failed");
        return false;
    }

    if (NlSendAndRecv(device->nlSocket, msg, GetStationResult, device) == 0) {
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static void GetWorkingInfo(Device *device)
{
    DeviceCommon *common = (DeviceCommon *)device;
    bool canGetIfIp = CanGetIfIp(common->ifFD, device->ifName);
    device->workingChloadReady = false;
    if (canGetIfIp) {
        (void)GetScan(device);
        if (device->workingFreqReady) {
            (void)GetStation(device);
        }
    } else {
        device->workingFreqReady = false;
    }

    if (device->workingFreqReady && device->workingChloadReady) {
        common->allowedFailures = MAX_ALLOWED_FAILURES;
        NotifyChannel(device);
    } else {
        if (!canGetIfIp || !device->workingChloadReady) {
            NotifyError(device, DNET_NO_WORKING_CHLOAD);
        } else {
            if (common->allowedFailures > 0) {
                common->allowedFailures--;
            } else {
                NotifyError(device, DNET_NO_WORKING_CHLOAD);
            }
        }
    }
}

static bool TriggerScan(Device *device)
{
    DNET_LOGI("Call");
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, 0, NL80211_CMD_TRIGGER_SCAN);
    if (!msg) {
        return false;
    }

    if (NlSendAndRecv(device->nlSocket, msg, NULL, NULL) == 0) {
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static void TryGetWorkingFreq(DeviceCommon *common)
{
    Device *device = &common->device;
    if (CanGetIfIp(common->ifFD, device->ifName)) {
        (void)GetScan(device);
        if (!device->workingFreqReady) {
            (void)GetInterface(device);
            if (device->opt->canScan(device)) {
                (void)TriggerScan(device);
            }
        }
    }
}

static Device *Create(DeviceOpt *opt, const DNetOpenDeviceArgs *args, Worker *worker)
{
    DeviceCommon *common = malloc(sizeof(DeviceCommon));
    if (!common) {
        return NULL;
    }
    if (memset_s(common, sizeof(DeviceCommon), 0, sizeof(DeviceCommon)) != EOK) {
        DNET_LOGE("memset_s failed");
        goto FAILED;
    }

    Device *device = &common->device;
    device->opt = opt;
    if (!OpenDevice(device, args->hisiArgs.ifName, worker)) {
        goto FAILED;
    }

    common->ifFD = socket(AF_INET, SOCK_DGRAM, 0);
    if (common->ifFD < 0) {
        DNET_LOGE("socket failed");
        goto BAD_SOCKET;
    }

    if (memset_s(common->bssId, sizeof(common->bssId), 0, sizeof(common->bssId)) != EOK) {
        DNET_LOGE("memset_s failed");
        goto BAD_DEVICE;
    }

    common->ifType = NL80211_IFTYPE_UNSPECIFIED;
    common->allowedFailures = MAX_ALLOWED_FAILURES;
    TryGetWorkingFreq(common);

    if (!CreateWorkingTimer(device)) {
        goto BAD_DEVICE;
    }

    return device;

BAD_DEVICE:
    (void)close(common->ifFD);
BAD_SOCKET:
    CloseDevice(device);
FAILED:
    free(common);
    return NULL;
}

static void Close(Device *device)
{
    DNET_LOGI("Call");
    DeviceCommon *common = (DeviceCommon *)device;
    (void)close(common->ifFD);
    CloseDevice(device);
}

static bool HisiCanScan(Device *device)
{
    DeviceCommon *common = (DeviceCommon *)device;
    return (common->ifType == NL80211_IFTYPE_STATION || common->ifType == NL80211_IFTYPE_P2P_CLIENT);
}

static bool MtkCanScan(Device *device)
{
    DeviceCommon *common = (DeviceCommon *)device;
    return (common->ifType == NL80211_IFTYPE_STATION);
}

static void MtkGetAllChannelInner(Device *device, DNetChannel *channel, uint32_t *channelNum)
{
    (void)device;
    (void)channel;
    *channelNum = 0;
}

static DeviceOpt g_hisiOpt = {
    .create = Create,
    .close = Close,
    .getWorkingInfo = GetWorkingInfo,
    .canScan = HisiCanScan,
    .getAllChannel = GetAllChannelInner,
    .clearWorkingInfo = ClearWorkingInfo
};

static DeviceOpt g_mtkOpt = {
    .create = Create,
    .close = Close,
    .getWorkingInfo = GetWorkingInfo,
    .canScan = MtkCanScan,
    .getAllChannel = MtkGetAllChannelInner,
    .clearWorkingInfo = ClearWorkingInfo
};

DeviceOpt *GetHisiOpt(void)
{
    return &g_hisiOpt;
}

DeviceOpt *GetMtkOpt(void)
{
    return &g_mtkOpt;
}
