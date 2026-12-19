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
#include <net/if.h>
#include <linux/pkt_sched.h>
#include <linux/gen_stats.h>
#include "securec.h"
#include "dnet.h"
#include "dlog.h"
#include "helper.h"
#include "timer.h"
#include "bidirect_list.h"
#include "dnet_netlink.h"
#include "dnet_cmd.h"
#include "dnet_chload.h"
#include "dnet_qdisc.h"

#define DNET_QDISC_ROOT_HANDLE 65536 // 1:
#define DNET_QDISC_FLOOD_PARENT 65542 // 1:6
#define DNET_QDISC_BURST_PARENT 65543 // 1:7
#define DNET_QDISC_FLOOD_MARK 6
#define DNET_QDISC_BURST_MARK 7

#define DNET_QDISC_LIST_BUF_MAX 256
#define DNET_QDISC_BUF_MAX (64 * 1024)

#define ROOT_QDISC_NAME "mq"
#define DNET_QDISC_NAME "nstack_dnet"

#define DNET_QDISC_CHLOAD_TGT 800
#define DNET_QDISC_FLOOD_CLOSE_TIME_FACTOR 4
#define DNET_QDISC_FLOOD_CLOSE_TIME_MIN 4000 /* us */
#define DNET_QDISC_FLOOD_CLOSE_TIME_MAX 10000 /* us */

#define BYTE_BIT_NUM 8
#define BANDWITH_USE_PCT(bw) ((bw) >> 1) /* 0.5 */
#define TIME_OF_FLOOD_JITTER_PCT(jitter) (3 * (jitter) / 10) /* 0.6 * 0.5 */
#define MAX_FILE_RATE_LOSS_PCT(frameIntervalAvg) ((frameIntervalAvg) / 5) /* 0.2 */
#define BURST_MIN_INTV(frameIntervalAvg) (((frameIntervalAvg) >> 2) + 1000) /* 1ms + 0.25 * frameIntervalAvg */

#define RIPPLE_CMD_NUM 2

#define DNET_TLV_TYPE_BYTE_NUM 1
#define DNET_TLV_LENGTH_BYTE_NUM 4
#define DNET_TLV_LENGTH(valueLen) (DNET_TLV_TYPE_BYTE_NUM + DNET_TLV_LENGTH_BYTE_NUM + (valueLen))
#define DNET_QDISC_STATS_NUM 8
typedef enum {
    DNET_QDISC_STATS_TYPE_IFNAME = 0,
    DNET_QDISC_STATS_TYPE_STATS,
} DNetQdiscStatsType;

typedef struct {
    uint32_t ifIndex;
    DNetQdiscHandleStats handleStats[DNET_QDISC_STATS_NUM];
} DNetQdiscStatsArgs;

/* the size of RippleTrafficModel should be 32 bytes */
#define RIPPLE_TRAFFIC_RESERVERD_SIZE 20
typedef struct {
    uint32_t frameIntervalAvg; /* us */
    uint32_t jitterAvg;
    uint32_t frameLengthAvg; /* byte */
    uint8_t reserved[RIPPLE_TRAFFIC_RESERVERD_SIZE];
} RippleTrafficModel;

typedef struct {
    struct nlmsghdr n;
    struct tcmsg t;
    char buf[DNET_QDISC_BUF_MAX];
} DNetQdiscReq;

typedef struct {
    uint32_t parent;
    uint32_t mark;
    uint32_t burstMark;
    uint32_t floodMark;
    uint32_t burstMinInterval; /* us */
    uint32_t burstInterval; /* us */
    uint32_t floodCloseTime; /* us */
    DNetSchedCmd rippleCmd;
} DNetQdiscRippleArgs;

typedef struct  {
    BiDirList list;
    int32_t ifIdx;
} DNetIfList;

static void DNetQdiscCmdRecordClear(DNetQdiscCmdInfo *cmdInfo);
static int32_t DNetQdiscChangeSerializer(DNetQdiscCmdInfo *cmdInfo, DNetSchedCmd rippleCmd, uint8_t **data,
    uint32_t *len);

static bool DNetQdiscCmdBasicValid(const DNetQdiscBasic *basic)
{
    size_t len;

    if ((basic->cmd < DNET_QDISC_CMD_ADD) || (basic->cmd > DNET_QDISC_CMD_DELETE)) {
        DNET_LOGE("invalid cmd %u", basic->cmd);
        return false;
    }
    len = strnlen(basic->ifName, IF_NAMESIZE);
    if ((len == 0) || (len == IF_NAMESIZE)) {
        DNET_LOGE("invalid ifName");
        return false;
    }
    len = strnlen(basic->qdiscName, DNET_MAX_QDISC_NAME_LEN);
    if ((len == 0) || (len == DNET_MAX_QDISC_NAME_LEN)) {
        DNET_LOGE("invalid qdiscName");
        return false;
    }
    /* 'parent' will be checked in kernel */
    return true;
}

static int32_t DNetQdiscCmdDefValid(const uint8_t *data, uint32_t dataLen)
{
    DNetQdiscDef qdiscDef;
    if ((size_t)dataLen < sizeof(qdiscDef)) {
        DNET_LOGE("dataLen %u smaller than %zd", dataLen, sizeof(qdiscDef));
        return DNET_FAILED;
    }
    (void)memcpy_s(&qdiscDef, sizeof(qdiscDef), data, sizeof(qdiscDef));
    if (!DNetQdiscCmdBasicValid(&qdiscDef.basic)) {
        DNET_LOGE("invalid basic");
        return DNET_FAILED;
    }
    /* 'handle' will be checked in kernel */
    return (int32_t)sizeof(qdiscDef);
}

static int32_t DNetQdiscCmdRippleValid(const uint8_t *data, uint32_t dataLen)
{
    DNetQdiscRipple qdiscRipple;
    if ((size_t)dataLen < sizeof(qdiscRipple)) {
        DNET_LOGE("dataLen %u smaller than %zd", dataLen, sizeof(qdiscRipple));
        return DNET_FAILED;
    }
    (void)memcpy_s(&qdiscRipple, sizeof(qdiscRipple), data, sizeof(qdiscRipple));
    if (!DNetQdiscCmdBasicValid(&qdiscRipple.basic)) {
        DNET_LOGE("invalid basic");
        return DNET_FAILED;
    }
    if ((qdiscRipple.rippleCmd < DNET_SCHED_CMD_ADD) || (qdiscRipple.rippleCmd >= DNET_SCHED_CMD_MAX)) {
        DNET_LOGE("invalid rippleCmd %u", qdiscRipple.rippleCmd);
        return DNET_FAILED;
    }
    if ((qdiscRipple.burstMark == qdiscRipple.floodMark) ||
        ((qdiscRipple.mark != qdiscRipple.burstMark) && (qdiscRipple.mark != qdiscRipple.floodMark))) {
        DNET_LOGE("invalid mark %u burstMark %u floodMark %u", qdiscRipple.mark, qdiscRipple.burstMark,
            qdiscRipple.floodMark);
        return DNET_FAILED;
    }
    return (int32_t)sizeof(qdiscRipple);
}

static int32_t DNetQdiscCmdStatsValid(const uint8_t *data, uint32_t dataLen)
{
    size_t len  = strnlen((const char *)data, IF_NAMESIZE);
    if ((len == 0) || (len == IF_NAMESIZE)) {
        DNET_LOGE("invalid ifName len %zd", len);
        return DNET_FAILED;
    }
    if ((uint32_t)len >= dataLen) {
        DNET_LOGE("mismatch len %zd dataLen %u", len, dataLen);
        return DNET_FAILED;
    }
    /* include string end '\0' */
    return (int32_t)(len + 1);
}

static bool DNetQdiscCmdValid(const uint8_t *data, uint32_t dataLen)
{
    DNetQdiscType cmdType;
    const uint8_t *dataPtr = data;
    uint32_t off = 0;
    int32_t len;
    uint8_t statsCnt = 0;

    while (off < dataLen) {
        if ((size_t)(dataLen - off) < sizeof(cmdType)) {
            DNET_LOGE("off %u dataLen %u smaller than %zd", off, dataLen, sizeof(cmdType));
            return false;
        }
        (void)memcpy_s(&cmdType, sizeof(cmdType), dataPtr, sizeof(cmdType));
        DNET_BUF_OFFSET(off, dataPtr, sizeof(cmdType));
        switch (cmdType) {
            case DNET_QDISC_TYPE_DEF:
                len = DNetQdiscCmdDefValid(dataPtr, dataLen - off);
                break;
            case DNET_QDISC_TYPE_RIPPLE:
                len = DNetQdiscCmdRippleValid(dataPtr, dataLen - off);
                break;
            case DNET_QDISC_TYPE_STATS:
                if (statsCnt != 0) {
                    DNET_LOGE("cmd stats not support more than once");
                    return false;
                }
                statsCnt++;
                len = DNetQdiscCmdStatsValid(dataPtr, dataLen - off);
                break;
            /* if adding more cases, please add it in function DNetQdiscRunCmd too */
            default:
                DNET_LOGE("off %u dataLen %u unknow cmdType %u", off, dataLen, cmdType);
                len = DNET_FAILED;
                break;
        }
        if (len <= 0) {
            return false;
        }
        DNET_BUF_OFFSET(off, dataPtr, (uint32_t)len);
    }
    return true;
}

static __u16 DNetQdiscMsgFlags(DNetQdiscCmd cmd)
{
    __u16 flags = 0;

    switch (cmd) {
        case DNET_QDISC_CMD_ADD:
            flags = NLM_F_EXCL | NLM_F_CREATE;
            break;
        case DNET_QDISC_CMD_REPLACE:
            flags = NLM_F_CREATE | NLM_F_REPLACE;
            break;
        default:
            break;
    }
    return flags;
}

static inline __u16 DNetQdiscMsgType(DNetQdiscCmd cmd)
{
    return (cmd == DNET_QDISC_CMD_DELETE) ? RTM_DELQDISC : RTM_NEWQDISC;
}

static bool DNetQdiscBasicMsg(DNetQdiscReq *req, const DNetQdiscBasic *basic)
{
    uint32_t ifIndex;

    if (!GetIfIndex(basic->ifName, &ifIndex)) {
        DNET_LOGE("%s nametoindex fail", basic->ifName);
        return false;
    }
    if ((basic->qdiscName[0] != '\0') && DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), TCA_KIND,
        basic->qdiscName, (uint16_t)(strlen(basic->qdiscName) + 1)) != DNET_OK) {
        DNET_LOGE("add qdiscName %s fail", basic->qdiscName);
        return false;
    }
    req->t.tcm_ifindex = (int)ifIndex;
    req->t.tcm_parent = basic->parent;
    return true;
}

static int32_t DNetQdiscRunCmdDef(DNetNetlink *netlink, const DNetQdiscDef *qdiscDef)
{
    DNetQdiscReq *req = calloc(1, sizeof(DNetQdiscReq));
    if (req == NULL) {
        DNET_LOGE("calloc fail");
        return DNET_FAILED;
    }

    req->n.nlmsg_len = (unsigned int)NLMSG_LENGTH(sizeof(struct tcmsg));
    req->n.nlmsg_flags = NLM_F_REQUEST | DNetQdiscMsgFlags(qdiscDef->basic.cmd);
    req->n.nlmsg_type = DNetQdiscMsgType(qdiscDef->basic.cmd);
    req->t.tcm_family = AF_UNSPEC;
    DNET_LOGI("run def %u dev %s qdiscName %s parent %u handle %u", qdiscDef->basic.cmd, qdiscDef->basic.ifName,
        qdiscDef->basic.qdiscName, qdiscDef->basic.parent, qdiscDef->handle);
    if (!DNetQdiscBasicMsg(req, &qdiscDef->basic)) {
        free(req);
        DNET_LOGE("qdisc basic msg fail");
        return DNET_FAILED;
    }
    req->t.tcm_handle = qdiscDef->handle;
    int32_t ret = DNetNetlinkSendAndRecv(netlink, &req->n, NULL);
    if (ret != DNET_OK) {
        DNET_LOGI("run def %u dev %s qdiscName %s parent %u handle %u fail", qdiscDef->basic.cmd,
            qdiscDef->basic.ifName, qdiscDef->basic.qdiscName, qdiscDef->basic.parent, qdiscDef->handle);
    }
    free(req);
    return ret;
}

static struct rtattr *DNetQdiscRippleMsgBase(DNetQdiscReq *req, DNetSchedCmd rippleCmd)
{
    struct rtattr *ripple = DNetNetlinkAddNest(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE);
    if (ripple == NULL) {
        DNET_LOGE("add nest fail");
        return NULL;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_CMD, &rippleCmd,
        (uint16_t)sizeof(rippleCmd)) != DNET_OK) {
        DNET_LOGE("add rippleCmd %u fail", rippleCmd);
        return NULL;
    }

    return ripple;
}

static bool DNetQdiscRippleMsgAdd(DNetQdiscReq *req, const DNetQdiscRipple *qdiscRipple)
{
    struct rtattr *ripple = DNetQdiscRippleMsgBase(req, qdiscRipple->rippleCmd);
    if (ripple == NULL) {
        DNET_LOGE("DNetQdiscRippleMsgBase fail");
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_BURST_MARK,
        &qdiscRipple->burstMark, (uint16_t)sizeof(qdiscRipple->burstMark)) != DNET_OK) {
        DNET_LOGE("add burstMark %u fail", qdiscRipple->burstMark);
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_FLOOD_MARK,
        &qdiscRipple->floodMark, (uint16_t)sizeof(qdiscRipple->floodMark)) != DNET_OK) {
        DNET_LOGE("add floodMark %u fail", qdiscRipple->floodMark);
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_BURST_MIN_INTERVAL,
        &qdiscRipple->burstMinInterval, (uint16_t)sizeof(qdiscRipple->burstMinInterval)) != DNET_OK) {
        DNET_LOGE("add burstMinInterval %u fail", qdiscRipple->burstMinInterval);
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_BURST_INTERVAL,
        &qdiscRipple->burstInterval, (uint16_t)sizeof(qdiscRipple->burstInterval)) != DNET_OK) {
        DNET_LOGE("add burstInterval %u fail", qdiscRipple->burstInterval);
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_RIPPLE_FLOOD_CLOSE_TIME,
        &qdiscRipple->floodCloseTime, (uint16_t)sizeof(qdiscRipple->floodCloseTime)) != DNET_OK) {
        DNET_LOGE("add floodCloseTime %u fail", qdiscRipple->floodCloseTime);
        return false;
    }
    DNetNetlinkAddNestLen(&req->n, ripple);
    return true;
}

static bool DNetQdiscRippleMsgDel(DNetQdiscReq *req, const DNetQdiscRipple *qdiscRipple)
{
    struct rtattr *ripple = DNetQdiscRippleMsgBase(req, qdiscRipple->rippleCmd);
    if (ripple == NULL) {
        DNET_LOGE("DNetQdiscRippleMsgBase fail");
        return false;
    }
    DNetNetlinkAddNestLen(&req->n, ripple);
    return true;
}

static bool DNetQdiscRippleMsg(DNetQdiscReq *req, const DNetQdiscRipple *qdiscRipple)
{
    bool ret = false;
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), TCA_OPTIONS, NULL, 0) != DNET_OK) {
        DNET_LOGE("add TCA_OPTIONS fail");
        return false;
    }
    if (DNetNetlinkAddAttr(&req->n, (uint32_t)sizeof(DNetQdiscReq), DNET_SCHED_MARK, &qdiscRipple->mark,
        (uint16_t)sizeof(qdiscRipple->mark)) != DNET_OK) {
        DNET_LOGE("add mark %u fail", qdiscRipple->mark);
        return false;
    }

    if (qdiscRipple->rippleCmd == DNET_SCHED_CMD_ADD || qdiscRipple->rippleCmd == DNET_SCHED_CMD_CHANGE) {
        ret = DNetQdiscRippleMsgAdd(req, qdiscRipple);
    } else if (qdiscRipple->rippleCmd == DNET_SCHED_CMD_DELETE) {
        ret = DNetQdiscRippleMsgDel(req, qdiscRipple);
    }

    return ret;
}

static int32_t DNetQdiscRunCmdRipple(DNetNetlink *netlink, const DNetQdiscRipple *qdiscRipple)
{
    DNetQdiscReq *req = calloc(1, sizeof(DNetQdiscReq));
    if (req == NULL) {
        DNET_LOGE("malloc fail");
        return DNET_FAILED;
    }

    req->n.nlmsg_len = NLMSG_LENGTH(sizeof(struct tcmsg));
    req->n.nlmsg_flags = NLM_F_REQUEST | DNetQdiscMsgFlags(qdiscRipple->basic.cmd);
    req->n.nlmsg_type = DNetQdiscMsgType(qdiscRipple->basic.cmd);
    req->t.tcm_family = AF_UNSPEC;
    struct rtattr *rippleNest = NULL;
    DNET_LOGI("run ripple %u dev %s qdiscName %s parent %u mark %u %u burstMark %u floodMark %u"
        " burstMinInterval %u burstInterval %u floodCloseTime %u", qdiscRipple->basic.cmd, qdiscRipple->basic.ifName,
        qdiscRipple->basic.qdiscName, qdiscRipple->basic.parent, qdiscRipple->mark, qdiscRipple->rippleCmd,
        qdiscRipple->burstMark, qdiscRipple->floodMark, qdiscRipple->burstMinInterval,
        qdiscRipple->burstInterval, qdiscRipple->floodCloseTime);
    if (!DNetQdiscBasicMsg(req, &qdiscRipple->basic)) {
        free(req);
        DNET_LOGE("qdisc basic msg fail");
        return DNET_FAILED;
    }
    rippleNest = NLMSG_TAIL(&req->n);
    if (!DNetQdiscRippleMsg(req, qdiscRipple)) {
        free(req);
        DNET_LOGE("qdisc ripple msg fail");
        return DNET_FAILED;
    }
    DNetNetlinkAddNestLen(&req->n, rippleNest);

    int32_t ret = DNetNetlinkSendAndRecv(netlink, &req->n, NULL);
    if (ret != DNET_OK) {
        DNET_LOGI("run ripple %u dev %s qdiscName %s parent %u mark %u %u burstMark %u floodMark %u"
            " burstMinInterval %u burstInterval %u floodCloseTime %u fail", qdiscRipple->basic.cmd,
            qdiscRipple->basic.ifName, qdiscRipple->basic.qdiscName, qdiscRipple->basic.parent, qdiscRipple->mark,
            qdiscRipple->rippleCmd, qdiscRipple->burstMark, qdiscRipple->floodMark,
            qdiscRipple->burstMinInterval, qdiscRipple->burstInterval, qdiscRipple->floodCloseTime);
    }
    free(req);
    return ret;
}

static void DNetQdiscParseStats2(struct rtattr *tb, DNetQdiscHandleStats *handleStats)
{
    struct rtattr *tbs[TCA_STATS_MAX + 1] = {0};

    DNetNetlinkParseRtattrFlags(tbs, TCA_STATS_MAX, RTA_DATA(tb), RTA_PAYLOAD(tb), NLA_F_NESTED);

    if (tbs[TCA_STATS_BASIC] != NULL) {
        struct gnet_stats_basic bs;
        (void)memset_s(&bs, sizeof(bs), 0, sizeof(bs));
        (void)memcpy_s(&bs, sizeof(bs), RTA_DATA(tbs[TCA_STATS_BASIC]),
            MIN(RTA_PAYLOAD(tbs[TCA_STATS_BASIC]), sizeof(bs)));
        handleStats->bytes = bs.bytes;
        handleStats->packets = bs.packets;
    }

    if (tbs[TCA_STATS_QUEUE] != NULL) {
        struct gnet_stats_queue q;
        (void)memset_s(&q, sizeof(q), 0, sizeof(q));
        (void)memcpy_s(&q, sizeof(q), RTA_DATA(tbs[TCA_STATS_QUEUE]),
            MIN(RTA_PAYLOAD(tbs[TCA_STATS_QUEUE]), sizeof(q)));
        handleStats->drops = q.drops;
        handleStats->overlimits = q.overlimits;
        handleStats->requeues = q.requeues;
    }
}

static void DNetQdiscParseStats(const struct rtattr *tb, DNetQdiscHandleStats *handleStats)
{
    struct tc_stats st;
    (void)memset_s(&st, sizeof(st), 0, sizeof(st));
    /* handle case where kernel returns more/less than we know about */
    (void)memcpy_s(&st, sizeof(st), RTA_DATA(tb), MIN(RTA_PAYLOAD(tb), sizeof(st)));
    handleStats->bytes = st.bytes;
    handleStats->packets = st.packets;
    handleStats->drops = st.drops;
    handleStats->overlimits = st.overlimits;
}

static int32_t DNetQdiscStatsHandle(const struct nlmsghdr *n, void *arg)
{
    DNetQdiscStatsArgs *stats = (DNetQdiscStatsArgs *)arg;
    struct tcmsg *t = NLMSG_DATA(n);
    int32_t len = (int32_t)n->nlmsg_len;
    struct rtattr *tb[TCA_MAX + 1] = {NULL};
    uint32_t idx;

    if (n->nlmsg_type != RTM_NEWQDISC) {
        return DNET_OK;
    }
    len -= NLMSG_LENGTH(sizeof(struct tcmsg));
    if (len < 0) {
        DNET_LOGE("wrong len %d", len);
        return DNET_FAILED;
    }
    if (t->tcm_ifindex != (int)stats->ifIndex) {
        return DNET_OK;
    }
    DNetNetlinkParseRtattrFlags(tb, TCA_MAX, TCA_RTA(t), len, NLA_F_NESTED);
    if (tb[TCA_KIND] == NULL) {
        DNET_LOGE("nul qdisc kind");
        return DNET_FAILED;
    }
    if ((t->tcm_parent == TC_H_ROOT) || (t->tcm_parent == TC_H_UNSPEC)) {
        return DNET_OK;
    }
    idx = TC_H_MIN(t->tcm_parent);
    if (idx < 1 || idx > DNET_QDISC_STATS_NUM) {
        DNET_LOGE("Unrecognized tc min %u", idx);
        return DNET_OK;
    }
    if (tb[TCA_STATS2] != NULL) {
        stats->handleStats[idx - 1].qdiscId = idx;
        DNetQdiscParseStats2(tb[TCA_STATS2], &stats->handleStats[idx - 1]);
    } else if (tb[TCA_STATS] != NULL) {
        stats->handleStats[idx - 1].qdiscId = idx;
        DNetQdiscParseStats(tb[TCA_STATS], &stats->handleStats[idx - 1]);
    }

    return DNET_OK;
}

static uint32_t DNetQdiscStatsSerializeLen(const DNetQdiscStatsArgs *stats, const char *ifName)
{
    uint32_t len = DNET_TLV_LENGTH((uint32_t)strlen(ifName) + 1);

    for (int32_t i = 0; i < DNET_QDISC_STATS_NUM; i++) {
        if (stats->handleStats[i].qdiscId == 0) {
            continue;
        }
        len += DNET_TLV_LENGTH((uint32_t)sizeof(DNetQdiscHandleStats));
    }

    return len;
}

static int32_t DNetSetTlv(uint8_t *buf, uint32_t bufLen, uint8_t type, const uint8_t *data, uint32_t dataLen)
{
    uint8_t *bufPtr = buf;
    uint32_t len = bufLen;

    if (memcpy_s(bufPtr, len, &type, DNET_TLV_TYPE_BYTE_NUM) != EOK) {
        return DNET_FAILED;
    }
    bufPtr += DNET_TLV_TYPE_BYTE_NUM;
    len -= DNET_TLV_TYPE_BYTE_NUM;
    if (memcpy_s(bufPtr, len, &dataLen, DNET_TLV_LENGTH_BYTE_NUM) != EOK) {
        return DNET_FAILED;
    }
    bufPtr += DNET_TLV_LENGTH_BYTE_NUM;
    len -= DNET_TLV_LENGTH_BYTE_NUM;
    if (memcpy_s(bufPtr, len, data, dataLen) != EOK) {
        return DNET_FAILED;
    }
    return DNET_OK;
}

static int32_t DNetQdiscStatsSerializer(const DNetQdiscStatsArgs *stats, const char *ifName, uint8_t **dataRet,
    uint32_t *dataRetLen)
{
    uint32_t len = DNetQdiscStatsSerializeLen(stats, ifName);
    uint8_t *data = (uint8_t *)malloc(len);
    if (data == NULL) {
        DNET_LOGE("alloc fail");
        return DNET_FAILED;
    }
    uint8_t *dataPtr = data;
    uint32_t off = 0;

    if (DNetSetTlv(dataPtr, len, DNET_QDISC_STATS_TYPE_IFNAME, (const uint8_t *)ifName,
        (uint32_t)strlen(ifName) + 1) != DNET_OK) {
        DNET_LOGE("set tlv ifName fail, bufLen %u tlv len %u", len,
            DNET_TLV_LENGTH((uint32_t)strlen(ifName) + 1));
        goto FAIL;
    }
    off += DNET_TLV_LENGTH((uint32_t)strlen(ifName) + 1);
    for (int32_t i = 0; i < DNET_QDISC_STATS_NUM; i++) {
        if (stats->handleStats[i].qdiscId == 0) {
            continue;
        }
        if (DNetSetTlv(dataPtr + off, len - off, DNET_QDISC_STATS_TYPE_STATS, (const uint8_t *)&stats->handleStats[i],
            (uint32_t)sizeof(DNetQdiscHandleStats)) != DNET_OK) {
            DNET_LOGE("<%d> set tlv stats fail, bufLen %u tlv len %u", i, len - off,
                DNET_TLV_LENGTH((uint32_t)sizeof(DNetQdiscHandleStats)));
            goto FAIL;
        }
        off += DNET_TLV_LENGTH((uint32_t)sizeof(DNetQdiscHandleStats));
    }
    *dataRet = data;
    *dataRetLen = off;
    return DNET_OK;
FAIL:
    free(data);
    return DNET_FAILED;
}

struct DNetQdiscListReq {
    struct nlmsghdr n;
    struct tcmsg t;
    char buf[DNET_QDISC_LIST_BUF_MAX];
};

static int32_t DNetQdiscRunCmdStats(DNetNetlink *netlink, const char *ifName, uint8_t **dataRet, uint32_t *dataRetLen)
{
    DNetQdiscStatsArgs stats;
    (void)memset_s(&stats, sizeof(stats), 0, sizeof(stats));
    DNetNetlinkCbArgs cbArgs = {
        .cb = DNetQdiscStatsHandle,
        .arg = &stats,
    };
    struct DNetQdiscListReq req = {
        .n.nlmsg_type = RTM_GETQDISC,
        .n.nlmsg_flags = NLM_F_DUMP | NLM_F_REQUEST,
        .n.nlmsg_len = NLMSG_LENGTH(sizeof(struct tcmsg)),
        .t.tcm_family = AF_UNSPEC,
    };
    if (!GetIfIndex(ifName, &stats.ifIndex)) {
        DNET_LOGE("get ifIndex of %s fail", ifName);
        return DNET_FAILED;
    }
    int32_t ret = DNetNetlinkSendAndRecv(netlink, &req.n, &cbArgs);
    if (ret != DNET_OK) {
        DNET_LOGE("stats netlink fail");
        return DNET_FAILED;
    }

    ret = DNetQdiscStatsSerializer(&stats, ifName, dataRet, dataRetLen);
    return ret;
}

static int32_t DNetQdiscRunCmd(DNetNetlink *netlink, const uint8_t *data, uint32_t dataLen, uint8_t **dataRet,
    uint32_t *dataRetLen)
{
    DNetQdiscType cmdType;
    const uint8_t *dataPtr = data;
    uint32_t off = 0;

    /* validation of 'data' and 'dataLen' been checked in function DNetQdiscCmdValid */
    while (off < dataLen) {
        (void)memcpy_s(&cmdType, sizeof(cmdType), dataPtr, sizeof(cmdType));
        DNET_BUF_OFFSET(off, dataPtr, sizeof(cmdType));
        if (cmdType == DNET_QDISC_TYPE_DEF) {
            DNetQdiscDef qdiscDef;
            (void)memcpy_s(&qdiscDef, sizeof(qdiscDef), dataPtr, sizeof(qdiscDef));
            if (DNetQdiscRunCmdDef(netlink, &qdiscDef) != DNET_OK) {
                DNET_LOGE("run cmd def fail, off %u dataLen %u", off, dataLen);
                return DNET_FAILED;
            }
            DNET_BUF_OFFSET(off, dataPtr, (uint32_t)sizeof(qdiscDef));
        } else if (cmdType == DNET_QDISC_TYPE_RIPPLE) {
            DNetQdiscRipple qdiscRipple;
            (void)memcpy_s(&qdiscRipple, sizeof(qdiscRipple), dataPtr, sizeof(qdiscRipple));
            if (DNetQdiscRunCmdRipple(netlink, &qdiscRipple) != DNET_OK) {
                DNET_LOGE("run cmd ripple fail, off %u dataLen %u", off, dataLen);
                return DNET_FAILED;
            }
            DNET_BUF_OFFSET(off, dataPtr, sizeof(qdiscRipple));
        } else if (cmdType == DNET_QDISC_TYPE_STATS) {
            /* DNetQdiscCmdValid guarantee this cmd can only run once */
            if (DNetQdiscRunCmdStats(netlink, (const char *)dataPtr, dataRet, dataRetLen) != DNET_OK) {
                DNET_LOGE("run cmd stats fail, off %u dataLen %u", off, dataLen);
                return DNET_FAILED;
            }
            uint32_t len = (uint32_t)strlen((const char *)dataPtr) + 1;
            DNET_BUF_OFFSET(off, dataPtr, len);
        }
    }

    return DNET_OK;
}

int32_t DNetQdiscCmdHandler(int32_t seq, const uint8_t *data, uint32_t dataLen)
{
    DNetNetlink netlink;
    int32_t ret;
    uint8_t *dataRet = NULL;
    uint32_t dataRetLen = 0;

    if (!DNetQdiscCmdValid(data, dataLen)) {
        DNET_LOGE("invalid cmd");
        return DNET_INVALID_ARGUMENT;
    }

    if (DNetNetlinkOpen(&netlink, NETLINK_ROUTE) != DNET_OK) {
        DNET_LOGE("netlink open fail");
        return DNET_FAILED;
    }

    ret = DNetQdiscRunCmd(&netlink, data, dataLen, &dataRet, &dataRetLen);
    DNetNetlinkClose(&netlink);
    if (ret == DNET_OK) {
        DNetCmdCompleteNotify(seq, ret, dataRet, dataRetLen);
    }
    if (dataRet != NULL) {
        free(dataRet);
    }
    return ret;
}

static bool DNetQdiscInitArgsValid(const DNetPolicyRippleArgs *args)
{
    size_t len  = strnlen(args->devName, IF_NAMESIZE);
    if ((len == 0) || (len == IF_NAMESIZE)) {
        DNET_LOGE("invalid devName");
        return false;
    }
    if (args->chipType != DNET_DEVICE_HISI) {
        DNET_LOGE("chipType is not hisi");
        return false;
    }
    return true;
}

int32_t DNetQdiscCmdInit(const DNetPolicyArgs *args, void **cmd)
{
    DNetQdiscCmdInfo *cmdInfo = NULL;

    if (!DNetQdiscInitArgsValid(&args->rippleArgs)) {
        DNET_LOGE("invalid init args");
        return DNET_FAILED;
    }
    cmdInfo = (DNetQdiscCmdInfo *)calloc(1, sizeof(DNetQdiscCmdInfo));
    if (cmdInfo == NULL) {
        DNET_LOGE("alloc failed");
        return DNET_FAILED;
    }
    (void)memcpy_s(&cmdInfo->info, sizeof(DNetPolicyRippleArgs), &args->rippleArgs, sizeof(DNetPolicyRippleArgs));
    if (!BitrateInit(cmdInfo->info.devName, &cmdInfo->bitrate)) {
        DNET_LOGE("bitrate init failed");
        goto FAIL;
    }

    if ((cmdInfo->bitrate.ifType != NL80211_IFTYPE_STATION) &&
#ifdef NSTACKX_WITH_WIFI_SDK
        (cmdInfo->bitrate.ifType != NL80211_IFTYPE_P2P_GO) &&
#endif
        (cmdInfo->bitrate.ifType != NL80211_IFTYPE_P2P_CLIENT)) {
        BitrateDeint(&cmdInfo->bitrate);
        DNET_LOGE("ifType %u not support txBitrate", cmdInfo->bitrate.ifType);
        goto FAIL;
    }

    cmdInfo->rootHandle = DNET_QDISC_ROOT_HANDLE;
    cmdInfo->burstParent = DNET_QDISC_BURST_PARENT;
    cmdInfo->floodParent = DNET_QDISC_FLOOD_PARENT;
    cmdInfo->burstMark = DNET_QDISC_BURST_MARK;
    cmdInfo->floodMark = DNET_QDISC_FLOOD_MARK;
    DNetQdiscCmdRecordClear(cmdInfo);
    *cmd = cmdInfo;
    return DNET_OK;
FAIL:
    free(cmdInfo);
    return DNET_FAILED;
}

static uint32_t DNetQdiscFloodCloseTime(DNetQdiscCmdState state, uint32_t chload, uint32_t currFloodCloseTime)
{
    uint32_t floodCloseTime, adjustment;
    if (state != DNET_QDISC_STATE_RIPPLE) {
        return DNET_QDISC_FLOOD_CLOSE_TIME_MIN;
    }
    if (chload > DNET_QDISC_CHLOAD_TGT) {
        adjustment = DNET_QDISC_FLOOD_CLOSE_TIME_FACTOR * (chload - DNET_QDISC_CHLOAD_TGT);
        floodCloseTime = currFloodCloseTime + adjustment;
        if (floodCloseTime > DNET_QDISC_FLOOD_CLOSE_TIME_MAX) {
            floodCloseTime = DNET_QDISC_FLOOD_CLOSE_TIME_MAX;
        }
    } else {
        adjustment = DNET_QDISC_FLOOD_CLOSE_TIME_FACTOR * (DNET_QDISC_CHLOAD_TGT - chload);
        if (currFloodCloseTime < (adjustment + DNET_QDISC_FLOOD_CLOSE_TIME_MIN)) {
            floodCloseTime = DNET_QDISC_FLOOD_CLOSE_TIME_MIN;
        } else {
            floodCloseTime = currFloodCloseTime - adjustment;
        }
    }
    return floodCloseTime;
}

static void DNetQdiscCmdRecordClear(DNetQdiscCmdInfo *cmdInfo)
{
    cmdInfo->frameIntervalAvg = 0;
    cmdInfo->jitterAvg = 0;
    cmdInfo->frameLengthAvg = 0;
    cmdInfo->floodCloseTime = DNET_QDISC_FLOOD_CLOSE_TIME_MIN;
}

static void DNetQdiscCmdRecordSet(DNetQdiscCmdInfo *cmdInfo, const RippleTrafficModel *traffic, uint32_t floodCloseTime)
{
    cmdInfo->frameIntervalAvg = traffic->frameIntervalAvg;
    cmdInfo->jitterAvg = traffic->jitterAvg;
    cmdInfo->frameLengthAvg = traffic->frameLengthAvg;
    cmdInfo->floodCloseTime = floodCloseTime;
}

static uint32_t DNetQdiscSerializerDef(DNetQdiscCmdInfo *cmdInfo, DNetQdiscCmd cmd, uint8_t *data, uint32_t len)
{
    DNetQdiscType cmdType = DNET_QDISC_TYPE_DEF;
    uint32_t dataLen = (uint32_t)(sizeof(cmdType) + sizeof(DNetQdiscDef));
    DNetQdiscDef qdiscDef = {
        .basic.cmd = cmd,
        .basic.qdiscName = ROOT_QDISC_NAME,
        .basic.parent = TC_H_ROOT,
        .handle = cmdInfo->rootHandle,
    };
    if (len < dataLen) {
        DNET_LOGE("len %u < %u", len, dataLen);
        return 0;
    }
    int ret = memcpy_s(qdiscDef.basic.ifName, IF_NAMESIZE, cmdInfo->info.devName, IF_NAMESIZE);
    if (ret != EOK) {
        DNET_LOGE("memcpy_s devName fail");
    }
    ret = memcpy_s(data, len, &cmdType, sizeof(cmdType));
    if (ret != EOK) {
        DNET_LOGE("memcpy_s cmdType fail");
    }
    ret = memcpy_s(data + sizeof(cmdType), sizeof(DNetQdiscDef), &qdiscDef, sizeof(DNetQdiscDef));
    if (ret != EOK) {
        DNET_LOGE("memcpy_s qdiscDef fail");
    }
    return dataLen;
}

static uint32_t DNetQdiscSerializerRipple(DNetQdiscCmdInfo *cmdInfo, DNetQdiscCmd cmd, const DNetQdiscRippleArgs *args,
    uint8_t *data, uint32_t len)
{
    DNetQdiscType cmdType = DNET_QDISC_TYPE_RIPPLE;
    uint32_t dataLen = (uint32_t)(sizeof(cmdType) + sizeof(DNetQdiscRipple));
    DNetQdiscRipple qdiscRipple = {
        .basic.cmd = cmd,
        .basic.qdiscName = DNET_QDISC_NAME,
        .basic.parent = args->parent,
        .mark = args->mark,
        .rippleCmd = args->rippleCmd,
        .burstMark = args->burstMark,
        .floodMark = args->floodMark,
        .burstMinInterval = args->burstMinInterval,
        .burstInterval = args->burstInterval,
        .floodCloseTime = args->floodCloseTime,
    };
    if (len < dataLen) {
        DNET_LOGE("len %u < %u", len, dataLen);
        return 0;
    }
    (void)memcpy_s(qdiscRipple.basic.ifName, IF_NAMESIZE, cmdInfo->info.devName, IF_NAMESIZE);
    (void)memcpy_s(data, len, &cmdType, sizeof(cmdType));
    (void)memcpy_s(data + sizeof(cmdType), sizeof(DNetQdiscRipple), &qdiscRipple, sizeof(DNetQdiscRipple));
    return dataLen;
}

static uint32_t DNetQdiscSerializerRipplePair(DNetQdiscCmdInfo *cmdInfo, DNetQdiscCmd cmd, uint8_t *data, uint32_t len)
{
    uint8_t *ptr = data;
    uint32_t dataLen = (uint32_t)(RIPPLE_CMD_NUM * (sizeof(DNetQdiscType) + sizeof(DNetQdiscRipple)));
    uint32_t off = 0;
    uint32_t ret;
    DNetQdiscRippleArgs args = {
        .parent = cmdInfo->burstParent,
        .mark = cmdInfo->burstMark,
        .burstMark = cmdInfo->burstMark,
        .floodMark = cmdInfo->floodMark,
        .burstMinInterval = BURST_MIN_INTV(cmdInfo->frameIntervalAvg),
        .burstInterval = cmdInfo->frameIntervalAvg,
        .floodCloseTime = cmdInfo->floodCloseTime,
        .rippleCmd = DNET_SCHED_CMD_ADD,
    };
    if (len < dataLen) {
        DNET_LOGE("len %u < %u", len, dataLen);
        return 0;
    }

    ret = DNetQdiscSerializerRipple(cmdInfo, cmd, &args, ptr, dataLen - off);
    DNET_BUF_OFFSET(off, ptr, ret);
    args.parent = cmdInfo->floodParent;
    args.mark = cmdInfo->floodMark;
    ret = DNetQdiscSerializerRipple(cmdInfo, cmd, &args, ptr, dataLen - off);
    DNET_BUF_OFFSET(off, ptr, ret);

    return dataLen;
}

static int32_t DNetQdiscSerializerDisabled(DNetQdiscCmdInfo *cmdInfo, uint8_t **data, uint32_t *len)
{
    uint8_t *dataRet = NULL;
    uint32_t dataLen = (uint32_t)(sizeof(DNetQdiscType) + sizeof(DNetQdiscDef));

    dataRet = (uint8_t *)malloc(dataLen);
    if (dataRet == NULL) {
        DNET_LOGE("alloc %u fail", dataLen);
        return DNET_FAILED;
    }
    (void)DNetQdiscSerializerDef(cmdInfo, DNET_QDISC_CMD_DELETE, dataRet, dataLen);

    *data = dataRet;
    *len = dataLen;
    return DNET_OK;
}

static int32_t DNetQdiscRippleDel(DNetQdiscCmdInfo *cmdInfo, uint8_t **data, uint32_t *len)
{
    if (cmdInfo->state != DNET_QDISC_STATE_RIPPLE) {
        DNET_LOGI("qdisc ripple not set");
        return DNET_OK;
    }
    int32_t ret = DNetQdiscChangeSerializer(cmdInfo, DNET_SCHED_CMD_DELETE, data, len);
    if (ret == DNET_OK) {
        DNetQdiscCmdRecordClear(cmdInfo);
        cmdInfo->state = DNET_QDISC_STATE_ROOT;
    }
    return ret;
}

static int32_t DNetQdiscAddSerializer(DNetQdiscCmdInfo *cmdInfo, uint8_t **data, uint32_t *len)
{
    uint8_t *dataRet = NULL;
    uint8_t *ptr = NULL;
    uint32_t dataLen = (uint32_t)(sizeof(DNetQdiscType) + sizeof(DNetQdiscDef) + RIPPLE_CMD_NUM *
        (sizeof(DNetQdiscType) + sizeof(DNetQdiscRipple)));
    uint32_t off = 0;
    uint32_t ret;

    dataRet = (uint8_t *)malloc(dataLen);
    if (dataRet == NULL) {
        DNET_LOGE("alloc %u fail", dataLen);
        return DNET_FAILED;
    }
    ptr = dataRet;
    ret = DNetQdiscSerializerDef(cmdInfo, DNET_QDISC_CMD_ADD, ptr, dataLen - off);
    DNET_BUF_OFFSET(off, ptr, ret);

    ret = DNetQdiscSerializerRipplePair(cmdInfo, DNET_QDISC_CMD_ADD, ptr, dataLen - off);
    DNET_BUF_OFFSET(off, ptr, ret);

    *data = dataRet;
    *len = dataLen;
    DNET_LOGI("succ");
    return DNET_OK;
}

static inline bool DNetQdiscTrafficModelIsSame(const DNetQdiscCmdInfo *cmdInfo, const RippleTrafficModel *traffic)
{
    return (cmdInfo->frameIntervalAvg == traffic->frameIntervalAvg);
}

static uint32_t DNetQdiscSerializerRippleSingle(DNetQdiscCmdInfo *cmdInfo, DNetQdiscCmd cmd, DNetSchedCmd rippleCmd,
    uint8_t *data, uint32_t len)
{
    uint8_t *ptr = data;
    uint32_t dataLen = (uint32_t)(sizeof(DNetQdiscType) + sizeof(DNetQdiscRipple));
    DNetQdiscRippleArgs args = {
        .parent = cmdInfo->burstParent,
        .mark = cmdInfo->burstMark,
        .burstMark = cmdInfo->burstMark,
        .floodMark = cmdInfo->floodMark,
        .burstMinInterval = BURST_MIN_INTV(cmdInfo->frameIntervalAvg),
        .burstInterval = cmdInfo->frameIntervalAvg,
        .floodCloseTime = cmdInfo->floodCloseTime,
        .rippleCmd = rippleCmd,
    };
    if (len < dataLen) {
        DNET_LOGE("len %u < %u", len, dataLen);
        return 0;
    }

    (void)DNetQdiscSerializerRipple(cmdInfo, cmd, &args, ptr, dataLen);

    return dataLen;
}

static int32_t DNetQdiscChangeSerializer(DNetQdiscCmdInfo *cmdInfo, DNetSchedCmd rippleCmd, uint8_t **data,
    uint32_t *len)
{
    uint8_t *dataRet = NULL;
    uint32_t dataLen = (uint32_t)(sizeof(DNetQdiscType) + sizeof(DNetQdiscRipple));

    dataRet = (uint8_t *)malloc(dataLen);
    if (dataRet == NULL) {
        DNET_LOGE("alloc %u fail", dataLen);
        return DNET_FAILED;
    }
    (void)DNetQdiscSerializerRippleSingle(cmdInfo, DNET_QDISC_CMD_CHANGE, rippleCmd, dataRet, dataLen);
    *data = dataRet;
    *len = dataLen;
    DNET_LOGI("succ");
    return DNET_OK;
}

static int32_t DNetQdiscSerializerEnabled(DNetQdiscCmdInfo *cmdInfo, const DNetPolicyRippleInput *inputInfo,
    uint8_t **data, uint32_t *len, uint32_t floodCloseTime)
{
    int32_t ret;
    if (cmdInfo->state == DNET_QDISC_STATE_INIT) {
        DNET_LOGI("qdisc cmd not set");
        DNetQdiscCmdRecordSet(cmdInfo, (const RippleTrafficModel *)inputInfo->data, floodCloseTime);
        ret = DNetQdiscAddSerializer(cmdInfo, data, len);
    } else {
        if (DNetQdiscTrafficModelIsSame(cmdInfo, (const RippleTrafficModel *)inputInfo->data) &&
            (floodCloseTime == cmdInfo->floodCloseTime)) {
            DNET_LOGI("nothing changed");
            return DNET_OK;
        }
        DNetQdiscCmdRecordSet(cmdInfo, (const RippleTrafficModel *)inputInfo->data, floodCloseTime);
        if (cmdInfo->state == DNET_QDISC_STATE_ROOT) {
            ret = DNetQdiscChangeSerializer(cmdInfo, DNET_SCHED_CMD_ADD, data, len);
        } else {
            ret = DNetQdiscChangeSerializer(cmdInfo, DNET_SCHED_CMD_CHANGE, data, len);
        }
    }

    if (ret == DNET_OK) {
        cmdInfo->state = DNET_QDISC_STATE_RIPPLE;
    } else {
        DNetQdiscCmdRecordClear(cmdInfo);
    }
    return ret;
}

static bool DNetQdiscRippleInputValid(const DNetPolicyRippleInput *inputInfo)
{
    if (inputInfo->dataLen < sizeof(RippleTrafficModel)) {
        DNET_LOGE("invalid dataLen %u < %zd", inputInfo->dataLen, sizeof(RippleTrafficModel));
        return false;
    }
    if (inputInfo->data == NULL) {
        DNET_LOGE("nul data");
        return false;
    }
    return true;
}

int32_t DNetQdiscCmdSerializer(const void *cmd, const DNetPolicyInput *input, uint8_t **data, uint32_t *len)
{
    int32_t ret;
    DNetQdiscCmdInfo *cmdInfo = (DNetQdiscCmdInfo *)cmd;
    DNetPolicyRippleInput *inputInfo = (DNetPolicyRippleInput *)(&input->rippleInput);

    *len = 0;
    if (!DNetQdiscRippleInputValid(inputInfo)) {
        DNET_LOGE("invalid input");
        return DNET_FAILED;
    }
    if (!inputInfo->enabled) {
        DNET_LOGI("qdisc cmd set disable");
        return DNetQdiscRippleDel(cmdInfo, data, len);
    }

    int32_t chload = DNetGetChload(cmdInfo->info.chipType, cmdInfo->bitrate.ifType, cmdInfo->info.devName);
    if (chload == DNET_FAILED) {
        DNET_LOGE("get chload of chipType %u devName %s fail", cmdInfo->info.chipType, cmdInfo->info.devName);
        return DNET_FAILED;
    } else if (chload < 0) {
        DNET_LOGE("get chload of chipType %u devName %s return invalid, ignore it",
            cmdInfo->info.chipType, cmdInfo->info.devName);
        return DNET_OK;
    }
    DNET_LOGI("chload %d of chipType %u devName %s", chload, cmdInfo->info.chipType, cmdInfo->info.devName);
    ret = DNetQdiscSerializerEnabled(cmdInfo, inputInfo, data, len,
        DNetQdiscFloodCloseTime(cmdInfo->state, (uint32_t)chload, cmdInfo->floodCloseTime));
    return ret;
}

void DNetQdiscCmdDeinit(void *cmd, uint8_t **data, uint32_t *len)
{
    DNetQdiscCmdInfo *cmdInfo = (DNetQdiscCmdInfo *)cmd;
    *len = 0;

    if ((cmdInfo->state != DNET_QDISC_STATE_INIT) && (DNetQdiscSerializerDisabled(cmdInfo, data, len) != DNET_OK)) {
        DNET_LOGE("SerializerDisabled fail");
    }
    BitrateDeint(&cmdInfo->bitrate);
    free(cmd);
}

static DNetIfList *DNetQdiscIfFind(const BiDirList *head, int32_t ifIdx)
{
    DNetIfList *pos = NULL;

    BIDIR_LIST_FOR_EACH_ENTRY(pos, head, list) {
        if (pos->ifIdx == ifIdx) {
            return pos;
        }
    }
    return NULL;
}

static DNetIfList *DNetQdiscIfNew(int32_t ifIdx)
{
    DNetIfList *pos = (DNetIfList *)malloc(sizeof(DNetIfList));
    if (pos == NULL) {
        DNET_LOGE("alloc fail");
        return NULL;
    }
    BiDirListInitHead(&(pos->list));
    pos->ifIdx = ifIdx;

    return pos;
}

static void DNetQdiscIfListClear(BiDirList *head)
{
    DNetIfList *pos = NULL;
    DNetIfList *n = NULL;

    BIDIR_LIST_FOR_EACH_ENTRY_SAFE(pos, n, head, list) {
        BiDirListDel(&(pos->list));
        free(pos);
    }
    BiDirListInitHead(head);
}

static int32_t DNetQdiscInfoMatch(const struct nlmsghdr *n, void *arg)
{
    BiDirList *ifListHead = (BiDirList *)arg;
    struct tcmsg *t = NLMSG_DATA(n);
    int32_t len = (int32_t)n->nlmsg_len;
    struct rtattr *tb[TCA_MAX + 1] = {NULL};
    char *qdiscName = NULL;
    size_t qdiscNameLen;

    if (n->nlmsg_type != RTM_NEWQDISC) {
        return DNET_OK;
    }
    len -= NLMSG_LENGTH(sizeof(struct tcmsg));
    if (len < 0) {
        DNET_LOGE("wrong len %d", len);
        return DNET_FAILED;
    }
    DNetNetlinkParseRtattrFlags(tb, TCA_MAX, TCA_RTA(t), len, NLA_F_NESTED);
    if (tb[TCA_KIND] == NULL) {
        DNET_LOGE("nul qdisc kind");
        return DNET_FAILED;
    }

    if (t->tcm_handle != DNET_QDISC_ROOT_HANDLE) {
        return DNET_OK;
    }
    qdiscName = (char *)RTA_DATA(tb[TCA_KIND]);
    qdiscNameLen = strnlen(qdiscName, DNET_MAX_QDISC_NAME_LEN);
    if (qdiscNameLen != strlen(ROOT_QDISC_NAME)) {
        return DNET_OK;
    }
    if (memcmp(qdiscName, ROOT_QDISC_NAME, qdiscNameLen) != 0) {
        return DNET_OK;
    }
    if (DNetQdiscIfFind(ifListHead, t->tcm_ifindex) != NULL) {
        return DNET_OK;
    }
    DNetIfList *ifNode = DNetQdiscIfNew(t->tcm_ifindex);
    if (ifNode == NULL) {
        DNET_LOGE("nul ifNode");
        return DNET_FAILED;
    }
    BiDirListAddTail(&(ifNode->list), ifListHead);
    return DNET_OK;
}

static void DNetQdiscIfListDelRoot(DNetNetlink *netlink, const BiDirList *ifListHead)
{
    DNetIfList *pos = NULL;
    char ifName[IF_NAMESIZE] = {0};
    size_t len;
    DNetQdiscDef qdiscDef = {
        .basic.cmd = DNET_QDISC_CMD_DELETE,
        .basic.parent = TC_H_ROOT,
    };

    BIDIR_LIST_FOR_EACH_ENTRY(pos, ifListHead, list) {
        if (if_indextoname((unsigned int)pos->ifIdx, ifName) == NULL) {
            DNET_LOGE("ifIdx %d to name fail", pos->ifIdx);
            continue;
        }
        DNET_LOGI("qdisc del dev %s root", ifName);
        len = strnlen(ifName, IF_NAMESIZE);
        if ((len == 0) || (len == IF_NAMESIZE)) {
            DNET_LOGE("invalid ifName len %zd", len);
            continue;
        }
        (void)strcpy_s(qdiscDef.basic.ifName, IF_NAMESIZE, ifName);
        if (DNetQdiscRunCmdDef(netlink, &qdiscDef) == DNET_OK) {
            DNET_LOGI("qdisc del dev %s root succ", ifName);
        } else {
            DNET_LOGE("qdisc del dev %s root fail", ifName);
        }
    }
}

void DNetQdiscCmdReset(void)
{
    DNetNetlink netlink;
    BIDIR_LIST_HEAD(ifListHead);
    DNetNetlinkCbArgs cbArgs = {
        .cb = DNetQdiscInfoMatch,
        .arg = &ifListHead,
    };
    struct DNetQdiscListReq req = {
        .n.nlmsg_type = RTM_GETQDISC,
        .n.nlmsg_flags = NLM_F_DUMP | NLM_F_REQUEST,
        .n.nlmsg_len = NLMSG_LENGTH(sizeof(struct tcmsg)),
        .t.tcm_family = AF_UNSPEC,
    };

    if (DNetNetlinkOpen(&netlink, NETLINK_ROUTE) != DNET_OK) {
        DNET_LOGE("netlink open fail");
        return;
    }

    (void)DNetNetlinkSendAndRecv(&netlink, &req.n, &cbArgs);
    DNetQdiscIfListDelRoot(&netlink, &ifListHead);
    DNetQdiscIfListClear(&ifListHead);
    DNetNetlinkClose(&netlink);
}

