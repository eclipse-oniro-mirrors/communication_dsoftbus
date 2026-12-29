/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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

int DNetInit(const DNetInitArgs *args)
{
    (void)args;
    return DNET_UNSUPPORT;
}

int DNetDeinit(void)
{
    return DNET_UNSUPPORT;
}

int DNetSetLogLevel(DNetLogLevel level)
{
    (void)level;
    return DNET_UNSUPPORT;
}

int DNetOpenDevice(const DNetOpenDeviceArgs *args, void **device)
{
    (void)args;
    (void)device;
    return DNET_UNSUPPORT;
}

int DNetCloseDevice(void *device)
{
    (void)device;
    return DNET_UNSUPPORT;
}

int DNetStartGetWorkingChannel(void *device)
{
    (void)device;
    return DNET_UNSUPPORT;
}

int DNetStopGetWorkingChannel(void *device)
{
    (void)device;
    return DNET_UNSUPPORT;
}

int DNetGetWorkingChannel(void *device, DNetChannel *channel)
{
    (void)device;
    (void)channel;
    return DNET_UNSUPPORT;
}

int DNetGetAllChannel(void *device, DNetChannel *channel, uint32_t *channelNum)
{
    (void)device;
    (void)channel;
    (void)channelNum;
    return DNET_UNSUPPORT;
}

int DNetSetChannelHandler(void *device, const DNetChannelHandler handler, void *obj)
{
    (void)device;
    (void)handler;
    (void)obj;
    return DNET_UNSUPPORT;
}

int DNetSetErrorHandler(void *device, const DNetErrorHandler handler, void *obj)
{
    (void)device;
    (void)handler;
    (void)obj;
    return DNET_UNSUPPORT;
}

int DNetLogInit(const DNetLogPrint handler)
{
    (void)handler;
    return DNET_UNSUPPORT;
}

int32_t DNetInitPolicy(const DNetPolicyInitArgs *args)
{
    (void)args;
    return DNET_UNSUPPORT;
}

void DNetDeinitPolicy(void)
{
    return;
}

int32_t DNetCreatePolicy(const DNetPolicyArgs *args, void **policy)
{
    (void)args;
    (void)policy;
    return DNET_UNSUPPORT;
}

int32_t DNetUpdatePolicy(void *policy, const DNetPolicyInput *input)
{
    (void)policy;
    (void)input;
    return DNET_UNSUPPORT;
}

int32_t DNetPolicyResult(void *policy, int32_t retCode, const uint8_t *data, uint32_t dataLen)
{
    (void)policy;
    (void)retCode;
    (void)data;
    (void)dataLen;
    return DNET_UNSUPPORT;
}

void DNetDestroyPolicy(void *policy)
{
    (void)policy;
}

int32_t DNetCmdInit(DNetCmdComplete completeCb, DNetCmdEvent evtCb)
{
    (void)completeCb;
    (void)evtCb;
    return DNET_UNSUPPORT;
}

void DNetCmdDeinit(void)
{
    return;
}

int32_t DNetCmdHandler(int32_t seq, const uint8_t *data, uint32_t dataLen)
{
    (void)seq;
    (void)data;
    (void)dataLen;
    return DNET_UNSUPPORT;
}
