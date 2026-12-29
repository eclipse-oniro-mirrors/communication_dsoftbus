/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "lnn_netlink_monitor_mock.h"

namespace OHOS {
void *g_netlinkMonitorInterface = nullptr;
LnnNetlinkMonitorInterfaceMock::LnnNetlinkMonitorInterfaceMock()
{
    g_netlinkMonitorInterface = reinterpret_cast<void *>(this);
}

LnnNetlinkMonitorInterfaceMock::~LnnNetlinkMonitorInterfaceMock()
{
    g_netlinkMonitorInterface = nullptr;
}

static LnnNetlinkMonitorInterface *GetNetlinkMonitorInterface()
{
    return reinterpret_cast<LnnNetlinkMonitorInterface *>(g_netlinkMonitorInterface);
}
} // namespace OHOS

extern "C" {
int32_t StartBaseClient(ListenerModule module, const SoftbusBaseListener *listener)
{
    return OHOS::GetNetlinkMonitorInterface()->StartBaseClient(module, listener);
}

int32_t AddTrigger(ListenerModule module, int32_t fd, TriggerType trigger)
{
    return OHOS::GetNetlinkMonitorInterface()->AddTrigger(module, fd, trigger);
}

int32_t SoftBusSocketCreate(int32_t domain, int32_t type, int32_t protocol, int32_t *socketFd)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusSocketCreate(domain, type, protocol, socketFd);
}

int32_t SoftBusSocketSetOpt(int32_t socketFd, int32_t level, int32_t optName, const void *optVal, int32_t optLen)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusSocketSetOpt(socketFd, level, optName, optVal, optLen);
}

int32_t SoftBusSocketBind(int32_t socketFd, SoftBusSockAddr *addr, int32_t addrLen)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusSocketBind(socketFd, addr, addrLen);
}

int32_t SoftBusSocketClose(int32_t socketFd)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusSocketClose(socketFd);
}

int32_t SoftBusSocketRecv(int32_t socketFd, void *buf, uint32_t len, int32_t flags)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusSocketRecv(socketFd, buf, len, flags);
}

void LnnNotifyNetlinkStateChangeEvent(NetManagerIfNameState state, const char *ifName)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnNotifyNetlinkStateChangeEvent(state, ifName);
}

void LnnNotifyAddressChangedEvent(const char *ifName)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnNotifyAddressChangedEvent(ifName);
}

int32_t LnnGetNetIfTypeByName(const char *ifName, LnnNetIfType *type)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnGetNetIfTypeByName(ifName, type);
}

int32_t LnnSetNetCapability(uint32_t *capability, NetCapability type)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnSetNetCapability(capability, type);
}

int32_t LnnSetLocalByteInfo(InfoKey key, const uint8_t *info, uint32_t len)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnSetLocalByteInfo(key, info, len);
}

SoftBusBand SoftBusGetLinkBand(void)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusGetLinkBand();
}

void *SoftBusCalloc(unsigned int size)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusCalloc(size);
}

void SoftBusFree(void *pt)
{
    return OHOS::GetNetlinkMonitorInterface()->SoftBusFree(pt);
}

void LnnInitModuleStatusSet(uint32_t module, InitDepsStatus status)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnInitModuleStatusSet(module, status);
}

void LnnInitModuleReturnSet(uint32_t module, int32_t ret)
{
    return OHOS::GetNetlinkMonitorInterface()->LnnInitModuleReturnSet(module, ret);
}
}
