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

#ifndef DNET_DEVICE_H
#define DNET_DEVICE_H
#include <net/if.h>
#include <netlink/netlink.h>
#include "dnet.h"
#include "dlog.h"
#include "worker.h"
#include "timer.h"

typedef struct DeviceS Device;
typedef struct DeviceOptS DeviceOpt;
#define DNET_MAX_CHLOAD 1000

struct DeviceOptS {
    Device *(*create)(DeviceOpt *, const DNetOpenDeviceArgs *, Worker *);
    void (*close)(Device *);
    void (*getWorkingInfo)(Device *);
    bool (*canScan)(Device *);
    void (*getAllChannel)(Device *, DNetChannel *, uint32_t *);
    void (*clearWorkingInfo)(Device *);
};

struct DeviceS {
    DeviceOpt *opt;
    Worker *worker;
    pthread_mutex_t handlerMutex;
    DNetChannelHandler channelHandler;
    void *channelHandlerObj;
    DNetErrorHandler errorHandler;
    void *errorHandlerObj;
    DNetChannel workingChannel;
    bool workingFreqReady;
    bool workingChloadReady;
    Timer *workingTimer;
    int notifyedError;
    struct nl_sock *nlSocket;
    int nlId;
    char ifName[IF_NAMESIZE];
    uint32_t ifIndex;
};

Device *CreateDevice(DNetDeviceType type, const DNetOpenDeviceArgs *args, Worker *worker);
void DestroyDevice(Device *device);
bool OpenDevice(Device *device, const char *ifName, Worker *worker);
void CloseDevice(Device *device);
void SetChannelHandler(Device *device, const DNetChannelHandler handler, void *obj);
void SetErrorHandler(Device *device, const DNetErrorHandler handler, void *obj);
void NotifyChannel(Device *device);
void NotifyError(Device *device, int error);
bool GetWorkingChannel(const Device *device, DNetChannel *channel);
void SetWorkingChannleFreq(Device *device, uint32_t freq);
uint32_t GetWorkingChannleFreq(const Device *device);
void SetWorkingChannleChload(Device *device, uint32_t chload);
bool CreateWorkingTimer(Device *device);
void StartWorkingTimer(Device *device);
void StopWorkingTimer(Device *device);
void GetAllChannelInner(Device *device, DNetChannel *channel, uint32_t *channelNum);
void ClearWorkingInfo(Device *device);

#endif
