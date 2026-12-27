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

#include "device.h"
#include <netlink/genl/genl.h>
#include "device_common.h"
#include "device_qcom.h"
#include "dlog.h"
#include "helper.h"
#include "securec.h"

typedef struct {
    DNetChannel *channel;
    uint32_t channelNum;
    uint32_t location;
} AllChannelArgs;

#define WORKING_CHANNEL_DELAY 3000
#define DNET_MSEC_PER_SEC 1000

Device *CreateDevice(DNetDeviceType type, const DNetOpenDeviceArgs *args, Worker *worker)
{
    DNET_LOGD("Call");
    DeviceOpt *opt = NULL;
    switch (type) {
        case DNET_DEVICE_HISI:
            opt = GetHisiOpt();
            break;
        case DNET_DEVICE_MTK:
            opt = GetMtkOpt();
            break;
        case DNET_DEVICE_QCOM:
            opt = GetQcomOpt();
            break;
        default:
            DNET_LOGE("Unsupported device");
            return NULL;
    }

    return opt->create(opt, args, worker);
}

void DestroyDevice(Device *device)
{
    DNET_LOGD("Call");
    device->opt->close(device);
    free(device);
}

bool OpenDevice(Device *device, const char *ifName, Worker *worker)
{
    DNET_LOGD("Call");
    device->workingTimer = NULL;
    device->worker = worker;
    device->channelHandler = NULL;
    device->channelHandlerObj = NULL;
    device->errorHandler = NULL;
    device->errorHandlerObj = NULL;
    device->workingChannel.freq = 0;
    device->workingChannel.chload = 0;
    device->workingChannel.noise = 0;
    device->workingChannel.isWorkingChannel = 1;
    device->workingFreqReady = false;
    device->workingChloadReady = false;
    device->notifyedError = DNET_OK;
    if (strcpy_s(device->ifName, sizeof(device->ifName), ifName) != EOK) {
        DNET_LOGE("strcpy_s failed");
        return false;
    }

    if (!GetIfIndex(device->ifName, &device->ifIndex)) {
        return false;
    }

    device->nlSocket = CreateNlSocket(&device->nlId);
    if (!device->nlSocket) {
        return false;
    }

    if (pthread_mutex_init(&device->handlerMutex, NULL) != 0) {
        DNET_LOGE("Init handler mutex failed");
        goto BAD_HANDLER_MUTEX;
    }

    return true;

BAD_HANDLER_MUTEX:
    nl_close(device->nlSocket);
    nl_socket_free(device->nlSocket);
    device->nlSocket = NULL;
    return false;
}

void CloseDevice(Device *device)
{
    DNET_LOGD("Call");
    (void)pthread_mutex_destroy(&device->handlerMutex);

    if (device->nlSocket) {
        DNET_LOGD("Close nl socket");
        nl_close(device->nlSocket);
        nl_socket_free(device->nlSocket);
        device->nlSocket = NULL;
    }

    if (device->workingTimer) {
        DNET_LOGD("Delete timer");
        DnetTimerDelete(device->workingTimer);
        device->workingTimer = NULL;
    }
}

void SetChannelHandler(Device *device, const DNetChannelHandler handler, void *obj)
{
    (void)pthread_mutex_lock(&device->handlerMutex);
    device->channelHandler = handler;
    device->channelHandlerObj = obj;
    (void)pthread_mutex_unlock(&device->handlerMutex);
}

void SetErrorHandler(Device *device, const DNetErrorHandler handler, void *obj)
{
    (void)pthread_mutex_lock(&device->handlerMutex);
    device->errorHandler = handler;
    device->errorHandlerObj = obj;
    (void)pthread_mutex_unlock(&device->handlerMutex);
}

void NotifyChannel(Device *device)
{
    device->notifyedError = DNET_OK;
    (void)pthread_mutex_lock(&device->handlerMutex);
    if (device->channelHandler) {
        DNET_LOGD("freq=%u, chload=%u", device->workingChannel.freq, device->workingChannel.chload);
        device->channelHandler(device->channelHandlerObj, &device->workingChannel, 1);
    }
    (void)pthread_mutex_unlock(&device->handlerMutex);
}

void NotifyError(Device *device, int error)
{
    if (device->notifyedError == error) {
        return;
    }

    (void)pthread_mutex_lock(&device->handlerMutex);
    if (device->errorHandler) {
        DNET_LOGW("error=%d", error);
        device->errorHandler(device->errorHandlerObj, error);
        device->notifyedError = error;
    }
    (void)pthread_mutex_unlock(&device->handlerMutex);
}

bool GetWorkingChannel(const Device *device, DNetChannel *channel)
{
    DNET_LOGD("Call");
    if (device->workingFreqReady && device->workingChloadReady) {
        channel->freq = device->workingChannel.freq;
        channel->chload = device->workingChannel.chload;
        channel->noise = device->workingChannel.noise;
        channel->isWorkingChannel = device->workingChannel.isWorkingChannel;
        return true;
    }

    DNET_LOGE("No working chload");
    return false;
}

void SetWorkingChannleFreq(Device *device, uint32_t freq)
{
    DNET_LOGD("freq=%u", freq);
    device->workingChannel.freq = freq;
    device->workingFreqReady = true;
}

uint32_t GetWorkingChannleFreq(const Device *device)
{
    return device->workingChannel.freq;
}

void SetWorkingChannleChload(Device *device, uint32_t chload)
{
    DNET_LOGD("chload=%u", chload);
    device->workingChannel.chload = chload;
    device->workingChloadReady = true;
}

static void WorkingTimeoutHandle(void *data)
{
    Device *device = (Device *)data;
    device->opt->getWorkingInfo(device);
    (void)DnetTimerSetTimeout(device->workingTimer, WORKING_CHANNEL_DELAY);
}

bool CreateWorkingTimer(Device *device)
{
    device->workingTimer = DnetTimerStart(device->worker->epollFD, 0, WorkingTimeoutHandle, device);
    return (device->workingTimer != NULL);
}

void StartWorkingTimer(Device *device)
{
    device->opt->clearWorkingInfo(device);
    device->opt->getWorkingInfo(device);
    (void)DnetTimerSetTimeout(device->workingTimer, WORKING_CHANNEL_DELAY);
}

void StopWorkingTimer(Device *device)
{
    (void)DnetTimerSetTimeout(device->workingTimer, 0);
    device->opt->clearWorkingInfo(device);
}

static int GetAllSurveyResult(struct nl_msg *msg, void *arg)
{
    struct nlattr *tb[NL80211_ATTR_MAX + 1] = {NULL};
    struct genlmsghdr *hdr = (struct genlmsghdr *)nlmsg_data(nlmsg_hdr(msg));
    struct nlattr *sInfo[NL80211_SURVEY_INFO_MAX + 1] = {NULL};
    static struct nla_policy surveyPolicy[NL80211_SURVEY_INFO_MAX + 1] = {
        [NL80211_SURVEY_INFO_FREQUENCY] = { .type = NLA_U32 },
        [NL80211_SURVEY_INFO_NOISE] = { .type = NLA_U8 },
        [NL80211_SURVEY_INFO_CHANNEL_TIME] = { .type = NLA_U64 },
        [NL80211_SURVEY_INFO_CHANNEL_TIME_BUSY] = { .type = NLA_U64 },
    };
    (void)nla_parse(tb, NL80211_ATTR_MAX, genlmsg_attrdata(hdr, 0), genlmsg_attrlen(hdr, 0), NULL);
    if (!tb[NL80211_ATTR_SURVEY_INFO]) {
        DNET_LOGD("NL80211_ATTR_SURVEY_INFO missing");
        return NL_SKIP;
    }
    if (nla_parse_nested(sInfo, NL80211_SURVEY_INFO_MAX, tb[NL80211_ATTR_SURVEY_INFO], surveyPolicy)) {
        return NL_SKIP;
    }

    AllChannelArgs *allChannel = (AllChannelArgs *)arg;
    uint64_t activeTime, busyTime;
    if (allChannel->location > allChannel->channelNum - 1) {
        return NL_SKIP;
    }
    if (sInfo[NL80211_SURVEY_INFO_FREQUENCY] && sInfo[NL80211_SURVEY_INFO_CHANNEL_TIME] &&
        sInfo[NL80211_SURVEY_INFO_CHANNEL_TIME_BUSY]) {
        busyTime = nla_get_u64(sInfo[NL80211_SURVEY_INFO_CHANNEL_TIME_BUSY]);
        activeTime = nla_get_u64(sInfo[NL80211_SURVEY_INFO_CHANNEL_TIME]);
        if (activeTime > 0 && activeTime < DNET_MSEC_PER_SEC && busyTime <= activeTime) {
            DNetChannel *p = &allChannel->channel[allChannel->location];
            p->freq = nla_get_u32(sInfo[NL80211_SURVEY_INFO_FREQUENCY]);
            p->chload = (uint32_t)(DNET_MAX_CHLOAD * busyTime / activeTime);
            if (sInfo[NL80211_SURVEY_INFO_NOISE]) {
                p->noise = (int8_t)nla_get_u8(sInfo[NL80211_SURVEY_INFO_NOISE]);
            } else {
                p->noise = 0;
            }
            if (sInfo[NL80211_SURVEY_INFO_IN_USE]) {
                p->isWorkingChannel = true;
            } else {
                p->isWorkingChannel = false;
            }
            allChannel->location++;
            DNET_LOGD("%uth channel: freq=%u, active_time=%llu, busy_time=%llu, chload=%u",
                allChannel->location, p->freq, activeTime, busyTime, p->chload);
        }
    }
    return NL_SKIP;
}

static void FillWorkingChannel(const Device *device, AllChannelArgs *allChannel)
{
    uint32_t i;
    if (device->workingFreqReady) {
        for (i = 0; i < allChannel->location; i++) {
            if (allChannel->channel[i].freq == device->workingChannel.freq) {
                allChannel->channel[i].isWorkingChannel = true;
                break;
            }
        }
        if (device->workingChloadReady) {
            if (i < allChannel->location) {
                allChannel->channel[i].chload = device->workingChannel.chload;
            } else if (allChannel->location < allChannel->channelNum) {
                allChannel->channel[allChannel->location].freq = device->workingChannel.freq;
                allChannel->channel[allChannel->location].chload = device->workingChannel.chload;
                allChannel->channel[allChannel->location].isWorkingChannel = device->workingChannel.isWorkingChannel;
                allChannel->channel[allChannel->location].noise = device->workingChannel.noise;
                allChannel->location++;
            }
    }
    }
}

void GetAllChannelInner(Device *device, DNetChannel *channel, uint32_t *channelNum)
{
    DNET_LOGD("Call");
    if (channel == NULL || channelNum == NULL || *channelNum == 0) {
        DNET_LOGE("para invalid");
        return;
    }
    struct nl_msg *msg = CreateNlMsg(device->nlId, device->ifIndex, NLM_F_DUMP, NL80211_CMD_GET_SURVEY);
    if (!msg) {
        goto FAILED;
    }

    AllChannelArgs args;
    args.channel = channel;
    args.channelNum = *channelNum;
    args.location = 0;
    if (NlSendAndRecv(device->nlSocket, msg, GetAllSurveyResult, &args) == 0) {
        FillWorkingChannel(device, &args);
        *channelNum = args.location;
        return;
    }

FAILED:
    DNET_LOGD("Failed");
    *channelNum = 0;
}

void ClearWorkingInfo(Device *device)
{
    DNET_LOGD("Call");
    device->workingFreqReady = false;
    device->workingChloadReady = false;
}
