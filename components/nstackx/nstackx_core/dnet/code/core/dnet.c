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

#include "dnet.h"
#include "device.h"
#include "dlog.h"
#include "worker.h"

#define GET_WORKING_CHANNEL_DELAY 50000 /* us */
#define DNET_PAUSE_TIME 100

static bool g_dNetInited = false;
static Worker *g_worker = NULL;

static volatile int g_initLock = 0;
static uint32_t g_initCnt = 0;

typedef struct {
    Device *device;
    DNetChannel *channel;
    uint32_t *channelNum;
} GetAllChannelArgs;

typedef struct {
    Device *device;
    DNetChannel *channel;
    int ret;
} GetWorkingChannelArgs;

static inline void DNetSpinLock(volatile int *spinlock)
{
    while (!__sync_bool_compare_and_swap(spinlock, 0, 1)) {
        (void)usleep(DNET_PAUSE_TIME);
    }
}

static inline void DNetSpinUnlock(volatile int *spinlock)
{
    __sync_lock_release(spinlock);
}

int DNetInit(const DNetInitArgs *args)
{
    (void)args;

    DNetSpinLock(&g_initLock);
    if (g_dNetInited) {
        g_initCnt++;
        DNetSpinUnlock(&g_initLock);
        return DNET_ALREADY_INITED;
    }

    DNET_LOGI("Call");
    g_worker = CreateWorker();
    if (!g_worker) {
        DNetSpinUnlock(&g_initLock);
        return DNET_FAILED;
    }

    g_dNetInited = true;
    g_initCnt = 1;
    DNetSpinUnlock(&g_initLock);
    return DNET_OK;
}

int DNetDeinit(void)
{
    DNET_LOGI("Call");
    DNetSpinLock(&g_initLock);
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        DNetSpinUnlock(&g_initLock);
        return DNET_UNINIT;
    }
    g_initCnt--;
    if (g_initCnt != 0) {
        DNET_LOGI("initCnt %u", g_initCnt);
        DNetSpinUnlock(&g_initLock);
        return DNET_OK;
    }

    StopWorker(g_worker);
    DestroyWorker(g_worker);
    g_worker = NULL;

    LogReset();
    g_dNetInited = false;
    DNetSpinUnlock(&g_initLock);
    return DNET_OK;
}

int DNetSetLogLevel(DNetLogLevel level)
{
    DLogLevel dlogLevel[DNET_LOG_DEBUG + 1] = {
        DLOG_OFF,
        DLOG_FATAL,
        DLOG_ERROR,
        DLOG_WARNING,
        DLOG_INFO,
        DLOG_DEBUG,
    };
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if ((level < DNET_LOG_OFF) || (level > DNET_LOG_DEBUG)) {
        DNET_LOGE("Invalid argument %d", level);
        return DNET_INVALID_ARGUMENT;
    }

    DnetSetLogLevel(dlogLevel[level]);
    return DNET_OK;
}

int DNetLogInit(const DNetLogPrint handler)
{
    return DLogInit(handler);
}

static bool DNetCheckIfName(const char *ifName)
{
    if (!ifName) {
        return false;
    }

    if (strlen(ifName) >= IF_NAMESIZE) {
        return false;
    }

    return true;
}

int DNetOpenDevice(const DNetOpenDeviceArgs *args, void **device)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!args || !device) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    switch (args->type) {
        case DNET_DEVICE_HISI:
            if (!DNetCheckIfName(args->hisiArgs.ifName)) {
                DNET_LOGE("Invalid argument");
                return DNET_INVALID_ARGUMENT;
            }
            break;
        case DNET_DEVICE_MTK:
            if (!DNetCheckIfName(args->mtkArgs.ifName)) {
                DNET_LOGE("Invalid argument");
                return DNET_INVALID_ARGUMENT;
            }
            break;
        case DNET_DEVICE_QCOM:
            if (!DNetCheckIfName(args->qcomArgs.ifName)) {
                DNET_LOGE("Invalid argument");
                return DNET_INVALID_ARGUMENT;
            }
            break;
        default:
            DNET_LOGE("Unsupported device");
            return DNET_UNSUPPORT;
    }

    Device *pDevice = CreateDevice(args->type, args, g_worker);
    if (!pDevice) {
        return DNET_FAILED;
    }

    *device = pDevice;
    return DNET_OK;
}

int DNetCloseDevice(void *device)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    PostSyncJob(g_worker, (JobHandle)DestroyDevice, device);
    return DNET_OK;
}

static void FirstGetWorkingInfo(GetWorkingChannelArgs *args)
{
    if (!GetWorkingChannel(args->device, args->channel)) {
        args->device->opt->getWorkingInfo(args->device);
        if (!GetWorkingChannel(args->device, args->channel)) {
            args->ret = DNET_NO_WORKING_CHLOAD;
            return;
        }
    }

    args->ret = DNET_OK;

    /* In order to get the latest value next time, need clear old value */
    if (!IsTimerEnable(args->device->workingTimer)) {
        args->device->opt->clearWorkingInfo(args->device);
    }
}

static void GetWorkingInfoAgain(GetWorkingChannelArgs *args)
{
    args->device->opt->getWorkingInfo(args->device);
    if (GetWorkingChannel(args->device, args->channel)) {
        args->ret = DNET_OK;

        /* In order to get the latest value next time, need clear old value */
        if (!IsTimerEnable(args->device->workingTimer)) {
            args->device->opt->clearWorkingInfo(args->device);
        }
    } else {
        args->ret = DNET_NO_WORKING_CHLOAD;
    }
}

static void StartGetWorkingChannel(void *device)
{
    StartWorkingTimer(device);
}

int DNetStartGetWorkingChannel(void *device)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    PostSyncJob(g_worker, (JobHandle)StartGetWorkingChannel, device);
    return DNET_OK;
}

static void StopGetWorkingChannel(void *device)
{
    StopWorkingTimer(device);
}

int DNetStopGetWorkingChannel(void *device)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    PostSyncJob(g_worker, (JobHandle)StopGetWorkingChannel, device);
    return DNET_OK;
}

int DNetGetWorkingChannel(void *device, DNetChannel *channel)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device || !channel) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    GetWorkingChannelArgs args;
    args.device = (Device *)device;
    args.channel = channel;
    args.ret = DNET_OK;
    PostSyncJob(g_worker, (JobHandle)FirstGetWorkingInfo, &args);
    if (args.ret == DNET_OK) {
        return DNET_OK;
    }

    (void)usleep(GET_WORKING_CHANNEL_DELAY);
    PostSyncJob(g_worker, (JobHandle)GetWorkingInfoAgain, &args);
    return args.ret;
}

static void GetAllChannel(GetAllChannelArgs *args)
{
    args->device->opt->getAllChannel(args->device, args->channel, args->channelNum);
}

int DNetGetAllChannel(void *device, DNetChannel *channel, uint32_t *channelNum)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device || !channel || !channelNum || *channelNum == 0) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    GetAllChannelArgs args;
    args.device = (Device *)device;
    args.channel = channel;
    args.channelNum = channelNum;
    PostSyncJob(g_worker, (JobHandle)GetAllChannel, &args);
    if (*channelNum == 0) {
        return DNET_FAILED;
    }

    return DNET_OK;
}

int DNetSetChannelHandler(void *device, const DNetChannelHandler handler, void *obj)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device || !handler) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    Device *pDevice = (Device *)device;
    SetChannelHandler(pDevice, handler, obj);
    return DNET_OK;
}

int DNetSetErrorHandler(void *device, const DNetErrorHandler handler, void *obj)
{
    DNET_LOGI("Call");
    if (!g_dNetInited) {
        DNET_LOGE("Should init");
        return DNET_UNINIT;
    }

    if (!device || !handler) {
        DNET_LOGE("Invalid argument");
        return DNET_INVALID_ARGUMENT;
    }

    Device *pDevice = (Device *)device;
    SetErrorHandler(pDevice, handler, obj);
    return DNET_OK;
}
