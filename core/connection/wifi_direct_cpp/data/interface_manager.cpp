/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include "interface_manager.h"

#include "adapter/p2p_adapter.h"
#include "conn_log.h"
#include "utils/wifi_direct_anonymous.h"
#include "utils/wifi_direct_utils.h"
#include "wifi_direct_manager.h"

namespace OHOS::SoftBus {
SOFTBUS_DEFAULT_USED_EXPORT InterfaceManager& InterfaceManager::GetInstance()
{
    static InterfaceManager instance;
    return instance;
}

SOFTBUS_DEFAULT_USED_EXPORT
int InterfaceManager::UpdateInterface(InterfaceInfo::InterfaceType type, const Updater &updater)
{
    std::unique_lock lock(lock_);
    return updater(interfaces_[static_cast<int>(type)]);
}

SOFTBUS_DEFAULT_USED_EXPORT int InterfaceManager::ReadInterface(InterfaceInfo::InterfaceType type, const Reader &reader)
{
    std::shared_lock lock(lock_);
    return reader(interfaces_[static_cast<int>(type)]);
}

void InterfaceManager::RefreshAddress(InterfaceInfo::InterfaceType type)
{
    std::unique_lock lock(lock_);
    if (type == InterfaceInfo::InterfaceType::P2P) {
        interfaces_[type].SetBaseMac(P2pAdapter::GetMacAddress());
    }
    if (type == InterfaceInfo::InterfaceType::HML) {
        interfaces_[type].SetBaseMac(
            WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr(IF_NAME_HML)));
    }
}

SOFTBUS_DEFAULT_USED_EXPORT
bool InterfaceManager::IsInterfaceAvailable(InterfaceInfo::InterfaceType type, bool forShare) const
{
    std::shared_lock lock(lock_);
    auto info = interfaces_[static_cast<int>(type)];
    if (!info.IsEnable()) {
        CONN_LOGW(CONN_WIFI_DIRECT, "isEnable=0, interface type=%{public}d", static_cast<int>(type));
        return false;
    }

    if (info.GetRole() == LinkInfo::LinkMode::GC) {
        CONN_LOGW(CONN_WIFI_DIRECT, "already gc");
        return false;
    }

    (void)forShare;
    return true;
}

SOFTBUS_DEFAULT_USED_EXPORT
void InterfaceManager::LockInterface(InterfaceInfo::InterfaceType type, const std::string &owner)
{
    // ATTENTION: MUST NOT access interface lock under interface manager lock, otherwise deadlock will happen
    CONN_LOGI(CONN_WIFI_DIRECT, "current owner=%{public}s",
        WifiDirectAnonymizeDeviceId(exclusives_[static_cast<int>(type)].owner_).c_str());
    exclusives_[static_cast<int>(type)].lock_.lock();
    exclusives_[static_cast<int>(type)].owner_ = owner;
    CONN_LOGI(CONN_WIFI_DIRECT, "success owner=%{public}s",
        WifiDirectAnonymizeDeviceId(exclusives_[static_cast<int>(type)].owner_).c_str());
}

SOFTBUS_DEFAULT_USED_EXPORT void InterfaceManager::UnlockInterface(InterfaceInfo::InterfaceType type)
{
    CONN_LOGI(CONN_WIFI_DIRECT, "current owner=%{public}s",
        WifiDirectAnonymizeDeviceId(exclusives_[static_cast<int>(type)].owner_).c_str());
    // ATTENTION: MUST NOT access interface lock under interface manager lock, otherwise deadlock will happen
    exclusives_[static_cast<int>(type)].lock_.unlock();
    exclusives_[static_cast<int>(type)].owner_ = "";
}

void InterfaceManager::RefreshP2pInterfaceByExistedGroup()
{
    P2pAdapter::WifiDirectP2pGroupInfo groupInfo {};
    auto ret = P2pAdapter::GetGroupInfo(groupInfo);
    if (ret != SOFTBUS_OK || groupInfo.interface.empty()) {
        CONN_LOGI(CONN_WIFI_DIRECT, "no existed group, ret=%{public}d", ret);
        return;
    }
    bool isGroupOwner = groupInfo.isGroupOwner;
    int32_t clientSize = static_cast<int32_t>(groupInfo.clientDevices.size());
    CONN_LOGI(CONN_WIFI_DIRECT, "existed group, isGO=%{public}d, clientSize=%{public}zu",
        isGroupOwner, groupInfo.clientDevices.size());

    std::string groupConfig;
    if (isGroupOwner) {
        ret = P2pAdapter::GetGroupConfig(groupConfig);
        CONN_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, CONN_WIFI_DIRECT, "get group config fail, ret=%{public}d", ret);
    }

    std::string dynamicMac;
    ret = P2pAdapter::GetDynamicMacAddress(dynamicMac);
    CONN_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, CONN_WIFI_DIRECT, "get dynamic mac fail, ret=%{public}d", ret);

    std::string ip;
    (void)P2pAdapter::GetIpAddress(ip);
    LinkInfo::LinkMode role = isGroupOwner ? LinkInfo::LinkMode::GO : LinkInfo::LinkMode::GC;

    (void)UpdateInterface(InterfaceInfo::InterfaceType::P2P, [&](InterfaceInfo &interface) {
        if (!ip.empty()) {
            interface.SetIpString(Ipv4Info(ip));
        }
        interface.SetDynamicMac(dynamicMac);
        interface.SetConnectedDeviceCount(clientSize);
        interface.SetRole(role);
        if (isGroupOwner) {
            interface.SetP2pGroupConfig(groupConfig);
        }
        return SOFTBUS_OK;
    });
}

SOFTBUS_DEFAULT_USED_EXPORT void InterfaceManager::InitInterface(InterfaceInfo::InterfaceType type)
{
    std::string name;
    int32_t capability = 0;
    if (type == InterfaceInfo::InterfaceType::P2P) {
        name = IF_NAME_P2P;
        capability = static_cast<int32_t>(LinkInfo::LinkMode::GO) | static_cast<uint32_t>(LinkInfo::LinkMode::GC);
        interfaces_[type].SetIsEnable(P2pAdapter::IsWifiP2pEnabled());
    }
    if (type == InterfaceInfo::InterfaceType::HML) {
        name = IF_NAME_HML;
        capability = static_cast<int32_t>(LinkInfo::LinkMode::HML);
        auto state = (GetWifiDirectManager()->getHmlCapabilityCode() == CONN_HML_SUPPORT) &&
            P2pAdapter::IsWifiP2pEnabled();
        CONN_LOGI(CONN_WIFI_DIRECT, "init hml, state=%{public}d", state);
        interfaces_[type].SetIsEnable(state);
    }
    interfaces_[type].SetRole(LinkInfo::LinkMode::NONE);
    interfaces_[type].SetName(name);
    interfaces_[type].SetBaseMac(WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr(name)));
    interfaces_[type].SetCapability(capability);
    if (type == InterfaceInfo::InterfaceType::P2P) {
        RefreshP2pInterfaceByExistedGroup();
    }
}

SOFTBUS_DEFAULT_USED_EXPORT void InterfaceManager::Init()
{
    GetInstance().InitInterface(InterfaceInfo::InterfaceType::P2P);
    GetInstance().InitInterface(InterfaceInfo::InterfaceType::HML);
}

void InterfaceManager::Dump(std::list<std::shared_ptr<InterfaceSnapshot>> &snapshots)
{
    std::shared_lock lock(lock_);
    for (const auto &interface : interfaces_) {
        snapshots.push_back(std::make_shared<InterfaceSnapshot>(interface));
    }
}
} // namespace OHOS::SoftBus