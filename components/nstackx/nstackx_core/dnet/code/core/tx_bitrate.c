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
#include "tx_bitrate.h"

#define NL80211_STA_INFO_TX_BITRATE 8
#define NL80211_STA_INFO_MAX_EXT 100
#define RATE_INFO_BITRATE_SCALE 10
#define KBPS_TO_MBPS (1000)

static int DoUpdateIfType(struct nl_msg *msg, void *arg)
{
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr **tb = malloc(sizeof(struct nlattr *) * (NL80211_ATTR_MAX + 1));
    if (tb == NULL) {
        DNET_LOGE("malloc failed");
        return NL_SKIP;
    }

    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);
    if (tb[NL80211_ATTR_IFTYPE]) {
        TxBitrate *bitrate = (TxBitrate *)arg;
        bitrate->ifType = nla_get_u32(tb[NL80211_ATTR_IFTYPE]);
    }

    free(tb);
    return NL_SKIP;
}

static bool BitrateGetIfType(TxBitrate *bitrate)
{
    if (bitrate->nlSocket == NULL) {
        DNET_LOGE("nul nlSocket");
        return false;
    }
    struct nl_msg *msg = CreateNlMsg(bitrate->nlId, bitrate->ifIndex, 0, NL80211_CMD_GET_INTERFACE);
    if (msg == NULL) {
        DNET_LOGE("CreateNlMsg fail");
        return false;
    }

    if (NlSendAndRecv(bitrate->nlSocket, msg, DoUpdateIfType, bitrate) == 0) {
        return true;
    }

    DNET_LOGE("Failed");
    return false;
}

static bool ParseBitrate(struct nlattr *bitrateAttr, uint32_t *bitrate)
{
    int rate = 0;
    struct nlattr *rinfo[NL80211_RATE_INFO_MAX + 1] = {NULL};
    static struct nla_policy ratePolicy[NL80211_RATE_INFO_MAX + 1] = {
        [NL80211_RATE_INFO_BITRATE] = { .type = NLA_U16 },
        [NL80211_RATE_INFO_BITRATE32] = { .type = NLA_U32 },
    };

    if (nla_parse_nested(rinfo, NL80211_RATE_INFO_MAX, bitrateAttr, ratePolicy) != 0) {
        DNET_LOGE("failed to parse nested rate attributes!");
        return false;
    }

    if (rinfo[NL80211_RATE_INFO_BITRATE32]) {
        rate = (int)nla_get_u32(rinfo[NL80211_RATE_INFO_BITRATE32]);
    } else if (rinfo[NL80211_RATE_INFO_BITRATE]) {
        rate = (int)nla_get_u16(rinfo[NL80211_RATE_INFO_BITRATE]);
    }

    if (rate <= 0) {
        DNET_LOGE("get unknow rate!");
        return false;
    }
    *bitrate = (uint32_t)rate * KBPS_TO_MBPS / RATE_INFO_BITRATE_SCALE;
    return true;
}

static int DoUpdateBitrate(struct nl_msg *msg, void *arg)
{
    struct nlattr **tb = NULL;
    struct genlmsghdr *gnlh = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *sinfo[NL80211_STA_INFO_MAX_EXT + 1] = {NULL};
    static struct nla_policy policy[NL80211_STA_INFO_MAX_EXT + 1] = {
        [NL80211_STA_INFO_TX_BITRATE] = { .type = NLA_NESTED },
    };
    TxBitrate *bitrate = (TxBitrate *)arg;

    tb = malloc(sizeof(struct nlattr *) * (NL80211_ATTR_MAX + 1));
    if (tb == NULL) {
        DNET_LOGE("malloc failed");
        return NL_SKIP;
    }
    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(gnlh, 0), genlmsg_attrlen(gnlh, 0), NULL);
    if (!tb[NL80211_ATTR_STA_INFO]) {
        free(tb);
        return NL_SKIP;
    }

    if (nla_parse_nested(sinfo, NL80211_STA_INFO_MAX_EXT, tb[NL80211_ATTR_STA_INFO], policy) != 0) {
        DNET_LOGE("Filed to parse nested attributes");
        free(tb);
        return NL_SKIP;
    }

    if (sinfo[NL80211_STA_INFO_TX_BITRATE]) {
        if (!ParseBitrate(sinfo[NL80211_STA_INFO_TX_BITRATE], &bitrate->txBitrate)) {
            free(tb);
            return NL_SKIP;
        }
        DNET_LOGD("txBitrate is ready!");
        bitrate->bitrateUpdate = true;
    }
    free(tb);
    return NL_SKIP;
}

bool BitrateGetBitrate(TxBitrate *bitrate)
{
    struct nl_msg *msg = NULL;

    if (bitrate->nlSocket == NULL) {
        DNET_LOGE("nlSocket is NULL");
        return false;
    }
    msg = CreateNlMsg(bitrate->nlId, bitrate->ifIndex, 0, NL80211_CMD_GET_STATION);
    if (msg == NULL) {
        DNET_LOGE("CreateNlMsg fail");
        return false;
    }

    if (nla_put(msg, NL80211_ATTR_MAC, ETH_ALEN, bitrate->ifMac) != 0) {
        nlmsg_free(msg);
        DNET_LOGE("nla_put failed");
        return false;
    }

    if (NlSendAndRecv(bitrate->nlSocket, msg, DoUpdateBitrate, bitrate) == 0) {
        return true;
    }

    DNET_LOGE("Failed");
    return false;
}

void BitrateDeint(TxBitrate *bitrate)
{
    if (bitrate->nlSocket != NULL) {
        DNET_LOGD("Close bitrate nl socket");
        nl_close(bitrate->nlSocket);
        nl_socket_free(bitrate->nlSocket);
    }
    (void)memset_s(bitrate, sizeof(TxBitrate), 0, sizeof(TxBitrate));
    DNET_LOGD("bitrate deinit!");
}

bool BitrateInit(const char *ifName, TxBitrate *bitrate)
{
    if (!GetIfIndex(ifName, &bitrate->ifIndex)) {
        DNET_LOGE("get ifIndex of %s fail", ifName);
        return false;
    }
    bitrate->nlSocket = CreateNlSocket(&bitrate->nlId);
    if (bitrate->nlSocket == NULL) {
        DNET_LOGE("CreateNlSocket fail");
        return false;
    }
    (void)BitrateGetIfType(bitrate);
    if (!GetMac(ifName, bitrate->ifMac, ETH_ALEN)) {
        DNET_LOGE("%s GetMac fail", ifName);
        BitrateDeint(bitrate);
        return false;
    }
    return true;
}
