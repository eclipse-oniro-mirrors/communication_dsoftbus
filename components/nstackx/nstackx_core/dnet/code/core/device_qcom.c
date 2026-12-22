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

#include "device_qcom.h"
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>
#include "dlog.h"
#include "helper.h"
#include "securec.h"

#define MIN_ON_TIME_GAP 30 /* ms */
#define RADIO_STATISTICS 0x00000001
#define OUI_QCA 0x001374
#define QCA_NL80211_VENDOR_SUBCMD_LL_STATS_GET 15
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_GET_CONFIG_REQ_ID 1
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_GET_CONFIG_REQ_MASK 2
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_TX_TIME 51
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_RX_TIME 52
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_NUM_CHANNELS 59
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_WIDTH  60
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ 61
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ0  62
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ1  63
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_ON_TIME 64
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_CCA_BUSY_TIME 65
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CH_INFO 67
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_TX_TIME 84
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_RX_TIME 85
#define QCA_WLAN_VENDOR_ATTR_LL_STATS_MAX 100
#define QCA_WLAN_VENDOR_ATTR_MAX QCA_WLAN_VENDOR_ATTR_LL_STATS_MAX
#define DNET_WLAN0_IFNAME "wlan0"

static struct nla_policy g_vendorStatsPolicy[QCA_WLAN_VENDOR_ATTR_LL_STATS_MAX + 1] = {
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_WIDTH] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ0] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ1] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_ON_TIME] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_CCA_BUSY_TIME] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_TX_TIME] = { .type = NLA_U32 },
    [QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_RX_TIME] = { .type = NLA_U32 },
};

static void UpdateStat(DeviceQcom *device, const QcomLLStat *stat)
{
    device->stat.centerFreq = stat->centerFreq;
    device->stat.onTime = stat->onTime;
    device->stat.busyTime = stat->busyTime;
    device->stat.txTime = stat->txTime;
    device->stat.rxTime = stat->rxTime;
}

static void UpdateWorkingChload(DeviceQcom *device, const QcomLLStat *stat)
{
    /* No result */
    if (stat->onTime == 0) {
        return;
    }

    QcomLLStat *oldStat = &device->stat;
    if (stat->centerFreq == oldStat->centerFreq && stat->onTime > oldStat->onTime) {
        uint32_t chload;
        if (stat->onTime - oldStat->onTime < MIN_ON_TIME_GAP) {
            device->isFirstGetWorkingChload = true;
            DNET_LOGD("On time gap too short, ignore it");
            return;
        }

        chload = (uint32_t)((DNET_MAX_CHLOAD * (stat->busyTime - oldStat->busyTime + stat->txTime - oldStat->txTime)) /
                            (stat->onTime - oldStat->onTime));
        if (chload < DNET_MAX_CHLOAD) {
            SetWorkingChannleChload(&device->device, chload);
            DNET_LOGD("freq=%u, total_time=%u, chload=%u", stat->centerFreq, stat->onTime - oldStat->onTime, chload);
        }
    } else {
        device->isFirstGetWorkingChload = true;
        DNET_LOGD("First get working chload");
    }
    UpdateStat(device, stat);
}

static void UpdateNowStat(QcomLLStat *nowStat, const QcomLLStat *stat)
{
    if (nowStat->centerFreq != stat->centerFreq) {
        DNET_LOGI("workingFreq=%u, centerFreq=%u", nowStat->centerFreq, stat->centerFreq);
        return;
    }

    nowStat->onTime += stat->onTime;
    nowStat->busyTime += stat->busyTime;
    nowStat->txTime += stat->txTime;
    nowStat->rxTime += stat->rxTime;
}

static void ParseVendorStats(void *arg, struct nlattr *const ch[], QcomLLStat *stat)
{
    if (ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ]) {
        stat->centerFreq = nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ]);
        DNET_LOGD("CENTER_FREQ=%u", nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_INFO_CENTER_FREQ]));
    }

    if (ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_ON_TIME]) {
        stat->onTime = nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_ON_TIME]);
        DNET_LOGD("ON_TIME=%u", nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_ON_TIME]));
    }

    if (ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_CCA_BUSY_TIME]) {
        stat->busyTime = nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_CCA_BUSY_TIME]);
        DNET_LOGD("BUSY_TIME=%u", nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_CCA_BUSY_TIME]));
    }

    if (ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_TX_TIME]) {
        stat->txTime = nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_TX_TIME]);
        DNET_LOGD("TX_TIME=%u", nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_TX_TIME]));
    }

    if (ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_RX_TIME]) {
        stat->rxTime = nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_RX_TIME]);
        DNET_LOGD("RX_TIME=%u", nla_get_u32(ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_CHANNEL_RX_TIME]));
    }

    UpdateNowStat((QcomLLStat *)arg, stat);
}

static int GetVendorResult(struct nl_msg *msg, void *arg)
{
    struct nlattr *tb[NL80211_ATTR_MAX + 1] = {NULL};
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);

    struct nlattr *nlVend = tb[NL80211_ATTR_VENDOR_DATA];
    if (!nlVend) {
        DNET_LOGD("NL80211_ATTR_VENDOR_DATA missing");
        return NL_SKIP;
    }

    struct nlattr *tbVendor[QCA_WLAN_VENDOR_ATTR_MAX + 1] = {NULL};
    (void)nla_parse(tbVendor, QCA_WLAN_VENDOR_ATTR_MAX, (struct nlattr *)nla_data(nlVend), nla_len(nlVend), NULL);

    if (!tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_TX_TIME]) {
        DNET_LOGD("QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_TX_TIME missing");
        return NL_SKIP;
    }
    if (!tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_RX_TIME]) {
        DNET_LOGD("QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_RX_TIME missing");
        return NL_SKIP;
    }
    if (!tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_CH_INFO]) {
        DNET_LOGD("QCA_WLAN_VENDOR_ATTR_LL_STATS_CH_INFO missing");
        return NL_SKIP;
    }

    QcomLLStat stat = {0};
    stat.txTime = nla_get_u32(tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_TX_TIME]);
    stat.rxTime = nla_get_u32(tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_RADIO_RX_TIME]);
    DNET_LOGD("tx_time=%lu rx_time=%lu", stat.txTime, stat.rxTime);

    struct nlattr *chInfos = (struct nlattr *)nla_data(tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_CH_INFO]);
    int remLimit = nla_len(tbVendor[QCA_WLAN_VENDOR_ATTR_LL_STATS_CH_INFO]);
    for (; nla_ok(chInfos, remLimit); chInfos = nla_next(chInfos, &remLimit)) {
        struct nlattr *ch[QCA_WLAN_VENDOR_ATTR_LL_STATS_MAX + 1] = {NULL};
        if (nla_parse_nested(ch, QCA_WLAN_VENDOR_ATTR_LL_STATS_MAX, chInfos, g_vendorStatsPolicy)) {
            return NL_SKIP;
        }

        ParseVendorStats(arg, ch, &stat);
    }
    return NL_SKIP;
}

static int GetSurveyResult(struct nl_msg *msg, void *arg)
{
    struct nlattr *tb[NL80211_ATTR_MAX + 1] = {NULL};
    struct genlmsghdr *hdr = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *sInfo[NL80211_SURVEY_INFO_MAX + 1] = {NULL};
    static struct nla_policy surveyPolicy[NL80211_SURVEY_INFO_MAX + 1] = {
        [NL80211_SURVEY_INFO_FREQUENCY] = { .type = NLA_U32 },
        [NL80211_SURVEY_INFO_NOISE] = { .type = NLA_U8 },
    };

    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(hdr, 0), genlmsg_attrlen(hdr, 0), NULL);
    if (!tb[NL80211_ATTR_SURVEY_INFO]) {
        DNET_LOGD("NL80211_ATTR_SURVEY_INFO missing");
        return NL_SKIP;
    }

    if (nla_parse_nested(sInfo, NL80211_SURVEY_INFO_MAX, tb[NL80211_ATTR_SURVEY_INFO], surveyPolicy)) {
        return NL_SKIP;
    }

    if (sInfo[NL80211_SURVEY_INFO_FREQUENCY] && sInfo[NL80211_SURVEY_INFO_IN_USE]) {
        DeviceQcom *p = (DeviceQcom *)arg;
        SetWorkingChannleFreq(&p->device, nla_get_u32(sInfo[NL80211_SURVEY_INFO_FREQUENCY]));
    }

    return NL_SKIP;
}


static bool GetVendor(DeviceQcom *device)
{
    DNET_LOGD("Call");
    uint32_t req = device->reqId++;
    struct nl_msg *msg = CreateNlMsg(device->device.nlId, device->wlan0IfIndex, 0, NL80211_CMD_VENDOR);
    if (!msg) {
        return false;
    }

    if (nla_put_u32(msg, NL80211_ATTR_VENDOR_ID, OUI_QCA) ||
        nla_put_u32(msg, NL80211_ATTR_VENDOR_SUBCMD, QCA_NL80211_VENDOR_SUBCMD_LL_STATS_GET)) {
        nlmsg_free(msg);
        DNET_LOGE("Put msg failed");
        return false;
    }
    struct nlattr *params = nla_nest_start(msg, NL80211_ATTR_VENDOR_DATA);
    if (params == NULL || nla_put_u32(msg, QCA_WLAN_VENDOR_ATTR_LL_STATS_GET_CONFIG_REQ_ID, req) ||
        nla_put_u32(msg, QCA_WLAN_VENDOR_ATTR_LL_STATS_GET_CONFIG_REQ_MASK, RADIO_STATISTICS)) {
        nlmsg_free(msg);
        DNET_LOGE("Put msg failed");
        return false;
    }
    (void)nla_nest_end(msg, params);

    QcomLLStat nowStat = {0};
    nowStat.centerFreq = GetWorkingChannleFreq(&device->device);
    if (NlSendAndRecv(device->device.nlSocket, msg, GetVendorResult, &nowStat) == 0) {
        UpdateWorkingChload(device, &nowStat);
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static bool GetSurvey(Device *device)
{
    DNET_LOGD("Call");
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, NLM_F_DUMP, NL80211_CMD_GET_SURVEY);
    if (!msg) {
        return false;
    }

    if (NlSendAndRecv(device->nlSocket, msg, GetSurveyResult, device) == 0) {
        return true;
    }

    DNET_LOGD("Failed");
    return false;
}

static void ResetStat(QcomLLStat *stat)
{
    stat->centerFreq = 0;
    stat->onTime = 0;
    stat->busyTime = 0;
    stat->txTime = 0;
    stat->rxTime = 0;
}

static Device *CreateQcom(DeviceOpt *opt, const DNetOpenDeviceArgs *args, Worker *worker)
{
    DeviceQcom *qcom = malloc(sizeof(DeviceQcom));
    if (!qcom) {
        return NULL;
    }
    if (memset_s(qcom, sizeof(DeviceQcom), 0, sizeof(DeviceQcom)) != EOK) {
        DNET_LOGE("memset_s failed");
        goto FAILED;
    }

    Device *device = &qcom->device;
    device->opt = opt;
    if (!OpenDevice(device, args->qcomArgs.ifName, worker)) {
        goto FAILED;
    }

    qcom->wlan0IfIndex = 0;
    ResetStat(&qcom->stat);
    qcom->isFirstGetWorkingChload = false;
    qcom->reqId = 1;

    if (!GetIfIndex(DNET_WLAN0_IFNAME, &qcom->wlan0IfIndex)) {
        goto BAD_DEVICE;
    }

    if (!CreateWorkingTimer(device)) {
        goto BAD_DEVICE;
    }

    return device;

BAD_DEVICE:
    CloseDevice(device);
FAILED:
    free(qcom);
    return NULL;
}

static void GetWorkingInfo(Device *device)
{
    DeviceQcom *qcom = (DeviceQcom *)device;
    device->workingFreqReady = false;
    device->workingChloadReady = false;
    qcom->isFirstGetWorkingChload = false;
    (void)GetSurvey(device);
    if (device->workingFreqReady) {
        (void)GetVendor(qcom);
    }

    /* Igore notify when first get working chload */
    if (qcom->isFirstGetWorkingChload) {
        return;
    }

    if (device->workingFreqReady && device->workingChloadReady) {
        NotifyChannel(device);
    } else {
        NotifyError(device, DNET_NO_WORKING_CHLOAD);
    }
}

static void ClearQcomWorkingInfo(Device *device)
{
    ClearWorkingInfo(device);
    DeviceQcom *qcom = (DeviceQcom *)device;
    qcom->isFirstGetWorkingChload = false;
    ResetStat(&qcom->stat);
}

static DeviceOpt g_qcomOpt = {
    .create = CreateQcom,
    .close = CloseDevice,
    .getWorkingInfo = GetWorkingInfo,
    .canScan = NULL,
    .getAllChannel = GetAllChannelInner,
    .clearWorkingInfo = ClearQcomWorkingInfo
};

DeviceOpt *GetQcomOpt(void)
{
    return &g_qcomOpt;
}
