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

#ifndef LNN_NETLINK_MONITOR_MOCK_H
#define LNN_NETLINK_MONITOR_MOCK_H

#include <gmock/gmock.h>
#include <mutex>

#include "bus_center_event.h"
#include "bus_center_manager.h"
#include "lnn_init_monitor.h"
#include "lnn_net_capability.h"
#include "lnn_network_manager.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_socket.h"
#include "softbus_base_listener.h"
#include "softbus_wifi_api_adapter.h"

namespace OHOS {
class LnnNetlinkMonitorInterface {
public:
    LnnNetlinkMonitorInterface() {};
    virtual ~LnnNetlinkMonitorInterface() {};

    virtual int32_t StartBaseClient(ListenerModule module, const SoftbusBaseListener *listener) = 0;
    virtual int32_t AddTrigger(ListenerModule module, int32_t fd, TriggerType trigger) = 0;
    virtual int32_t SoftBusSocketCreate(int32_t domain, int32_t type, int32_t protocol, int32_t *socketFd) = 0;
    virtual int32_t SoftBusSocketSetOpt(int32_t socketFd, int32_t level, int32_t optName, const void *optVal,
        int32_t optLen) = 0;
    virtual int32_t SoftBusSocketBind(int32_t socketFd, SoftBusSockAddr *addr, int32_t addrLen) = 0;
    virtual int32_t SoftBusSocketClose(int32_t socketFd) = 0;
    virtual int32_t SoftBusSocketRecv(int32_t socketFd, void *buf, uint32_t len, int32_t flags) = 0;
    virtual void LnnNotifyNetlinkStateChangeEvent(NetManagerIfNameState state, const char *ifName) = 0;
    virtual void LnnNotifyAddressChangedEvent(const char *ifName) = 0;
    virtual int32_t LnnGetNetIfTypeByName(const char *ifName, LnnNetIfType *type) = 0;
    virtual int32_t LnnSetNetCapability(uint32_t *capability, NetCapability type) = 0;
    virtual int32_t LnnSetLocalByteInfo(InfoKey key, const uint8_t *info, uint32_t len) = 0;
    virtual SoftBusBand SoftBusGetLinkBand(void) = 0;
    virtual void *SoftBusCalloc(unsigned int size) = 0;
    virtual void SoftBusFree(void *pt) = 0;
    virtual void LnnInitModuleStatusSet(uint32_t module, InitDepsStatus status) = 0;
    virtual void LnnInitModuleReturnSet(uint32_t module, int32_t ret) = 0;
};

class LnnNetlinkMonitorInterfaceMock : public LnnNetlinkMonitorInterface {
public:
    LnnNetlinkMonitorInterfaceMock();
    ~LnnNetlinkMonitorInterfaceMock() override;

    MOCK_METHOD2(StartBaseClient, int32_t(ListenerModule, const SoftbusBaseListener *));
    MOCK_METHOD3(AddTrigger, int32_t(ListenerModule, int32_t, TriggerType));
    MOCK_METHOD4(SoftBusSocketCreate, int32_t(int32_t, int32_t, int32_t, int32_t *));
    MOCK_METHOD5(SoftBusSocketSetOpt, int32_t(int32_t, int32_t, int32_t, const void *, int32_t));
    MOCK_METHOD3(SoftBusSocketBind, int32_t(int32_t, SoftBusSockAddr *, int32_t));
    MOCK_METHOD1(SoftBusSocketClose, int32_t(int32_t));
    MOCK_METHOD4(SoftBusSocketRecv, int32_t(int32_t, void *, uint32_t, int32_t));
    MOCK_METHOD2(LnnNotifyNetlinkStateChangeEvent, void(NetManagerIfNameState, const char *));
    MOCK_METHOD1(LnnNotifyAddressChangedEvent, void(const char *));
    MOCK_METHOD2(LnnGetNetIfTypeByName, int32_t(const char *, LnnNetIfType *));
    MOCK_METHOD2(LnnSetNetCapability, int32_t(uint32_t *, NetCapability));
    MOCK_METHOD3(LnnSetLocalByteInfo, int32_t(InfoKey, const uint8_t *, uint32_t));
    MOCK_METHOD0(SoftBusGetLinkBand, SoftBusBand(void));
    MOCK_METHOD1(SoftBusCalloc, void *(unsigned int));
    MOCK_METHOD1(SoftBusFree, void(void *));
    MOCK_METHOD2(LnnInitModuleStatusSet, void(uint32_t, InitDepsStatus));
    MOCK_METHOD2(LnnInitModuleReturnSet, void(uint32_t, int32_t));
};
} // namespace OHOS
#endif // LNN_NETLINK_MONITOR_MOCK_H
