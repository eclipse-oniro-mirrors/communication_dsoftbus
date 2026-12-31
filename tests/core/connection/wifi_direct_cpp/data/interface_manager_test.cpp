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
#define private   public
#define protected public

#include <securec.h>
#include <gtest/gtest.h>
#include "adapter/p2p_adapter.h"
#include "wifi_direct_manager.h"
#include "utils/wifi_direct_utils.h"
#include "wifi_direct_mock.h"
#include "data/interface_info.h"
#include "data/interface_manager.h"
#include "dfx/interface_snapshot.h"

using namespace testing::ext;
using namespace testing;

namespace OHOS::SoftBus {
class InterfaceManagerTest : public testing::Test {
public:
    static void SetUpTestCase() { }

    static void TearDownTestCase() { }

    void SetUp() override { }

    void TearDown() override { }
};

static bool g_enabledFlag = false;

static int32_t updateInterfaceInfoTrue(InterfaceInfo &info)
{
    info.SetIsEnable(true);
    return SOFTBUS_OK;
}

static int32_t updateInterfaceInfoFalse(InterfaceInfo &info)
{
    info.SetIsEnable(false);
    return SOFTBUS_OK;
}

static int32_t readInterfaceInfo(InterfaceInfo &info)
{
    g_enabledFlag = info.IsEnable();
    return SOFTBUS_OK;
}

/*
 * @tc.name: InitInterfaceManagerTest
 * @tc.desc: Test manager
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, InitInterfaceManagerTest, TestSize.Level1)
{
    WifiDirectInterfaceMock wifiDirectInterfaceMock;
    EXPECT_CALL(wifiDirectInterfaceMock, Hid2dGetChannelListFor5G).WillRepeatedly(Return(WIFI_SUCCESS));
    EXPECT_CALL(wifiDirectInterfaceMock, GetP2pEnableStatus).WillRepeatedly(Return(WIFI_SUCCESS));

    InterfaceManager interfaceManager;
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::HML);
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::P2P);
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, updateInterfaceInfoTrue);
    int32_t hmlResult = interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, readInterfaceInfo);
    EXPECT_EQ(hmlResult, SOFTBUS_OK);
    EXPECT_EQ(g_enabledFlag, true);

    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, updateInterfaceInfoFalse);
    int32_t p2pResult = interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, readInterfaceInfo);
    EXPECT_EQ(p2pResult, SOFTBUS_OK);
    EXPECT_EQ(g_enabledFlag, false);
}

/*
 * @tc.name: IsInterfaceAvailableTest
 * @tc.desc: Test manager
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, IsInterfaceAvailableTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    InterfaceInfo::InterfaceType type = InterfaceInfo::InterfaceType::HML;
    bool forShare = true;
    InterfaceInfo info;
    info.SetIsEnable(false);
    bool result = interfaceManager.IsInterfaceAvailable(type, forShare);
    EXPECT_FALSE(result);

    info.SetIsEnable(true);
    info.SetRole(LinkInfo::LinkMode::GC);
    result = interfaceManager.IsInterfaceAvailable(type, forShare);
    EXPECT_FALSE(result);

    info.SetRole(LinkInfo::LinkMode::HML);
    result = interfaceManager.IsInterfaceAvailable(type, forShare);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: LockTest
 * @tc.desc: Test lock
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, LockTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    std::string owner = "owner";
    InterfaceInfo::InterfaceType type = InterfaceInfo::InterfaceType::HML;

    interfaceManager.LockInterface(type, owner);
    interfaceManager.UnlockInterface(type);
    EXPECT_EQ(interfaceManager.exclusives_[static_cast<int>(type)].owner_, "");
}

/*
 * @tc.name: ReadInterfaceTest
 * @tc.desc: test read interface
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, ReadInterfaceTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [](InterfaceInfo &info) {
        info.SetName(IF_NAME_P2P);
        info.SetRole(LinkInfo::LinkMode::NONE);
        return SOFTBUS_OK;
    });
    int32_t result = interfaceManager.ReadInterface(
        InterfaceInfo::InterfaceType::P2P, [](const InterfaceInfo &info) {
            EXPECT_EQ(info.GetName(), IF_NAME_P2P);
            return SOFTBUS_OK;
        });
    EXPECT_EQ(result, SOFTBUS_OK);
}

/*
 * @tc.name: UpdateInterfaceFailureTest
 * @tc.desc: test update interface with failure callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, UpdateInterfaceFailureTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    int32_t result = interfaceManager.UpdateInterface(
        InterfaceInfo::InterfaceType::HML, [](InterfaceInfo &info) {
            return SOFTBUS_ERR;
        });
    EXPECT_EQ(result, SOFTBUS_ERR);
}

/*
 * @tc.name: ReadInterfaceFailureTest
 * @tc.desc: test read interface with failure callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, ReadInterfaceFailureTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    int32_t result = interfaceManager.ReadInterface(
        InterfaceInfo::InterfaceType::P2P, [](const InterfaceInfo &info) {
            return SOFTBUS_ERR;
        });
    EXPECT_EQ(result, SOFTBUS_ERR);
}

/*
 * @tc.name: LockUnlockDifferentTypesTest
 * @tc.desc: test lock/unlock with different interface types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, LockUnlockDifferentTypesTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;

    interfaceManager.LockInterface(InterfaceInfo::InterfaceType::P2P, "p2p_owner");
    EXPECT_EQ(interfaceManager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::P2P)].owner_, "p2p_owner");
    interfaceManager.UnlockInterface(InterfaceInfo::InterfaceType::P2P);
    EXPECT_EQ(interfaceManager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::P2P)].owner_, "");

    interfaceManager.LockInterface(InterfaceInfo::InterfaceType::HML, "hml_owner");
    EXPECT_EQ(interfaceManager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::HML)].owner_, "hml_owner");
    interfaceManager.UnlockInterface(InterfaceInfo::InterfaceType::HML);
    EXPECT_EQ(interfaceManager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::HML)].owner_, "");
}

/*
 * @tc.name: IsInterfaceAvailableForNotShareTest
 * @tc.desc: test interface availability for non-share scenario
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, IsInterfaceAvailableForNotShareTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    InterfaceInfo::InterfaceType type = InterfaceInfo::InterfaceType::HML;
    bool forShare = false;

    interfaceManager.UpdateInterface(type, [](InterfaceInfo &info) {
        info.SetIsEnable(false);
        return SOFTBUS_OK;
    });
    bool result = interfaceManager.IsInterfaceAvailable(type, forShare);
    EXPECT_FALSE(result);

    interfaceManager.UpdateInterface(type, [](InterfaceInfo &info) {
        info.SetIsEnable(true);
        info.SetRole(LinkInfo::LinkMode::GO);
        return SOFTBUS_OK;
    });
    result = interfaceManager.IsInterfaceAvailable(type, forShare);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: UpdateInterfaceWithRoleChangeTest
 * @tc.desc: test update interface with role change
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, UpdateInterfaceWithRoleChangeTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, [](InterfaceInfo &info) {
        info.SetRole(LinkInfo::LinkMode::GO);
        return SOFTBUS_OK;
    });

    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, [](InterfaceInfo &info) {
        EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GO);
        return SOFTBUS_OK;
    });
}

/*
 * @tc.name: UpdateInterfaceWithMacChangeTest
 * @tc.desc: test update interface with MAC address change
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, UpdateInterfaceWithMacChangeTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    std::string testMac = "AA:BB:CC:DD:EE:FF";
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [testMac](InterfaceInfo &info) {
        info.SetBaseMac(testMac);
        return SOFTBUS_OK;
    });

    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [testMac](InterfaceInfo &info) {
        EXPECT_EQ(info.GetBaseMac(), testMac);
        return SOFTBUS_OK;
    });
}

/*
 * @tc.name: InterfaceTypeMaxTest
 * @tc.desc: test interface type MAX boundary
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, InterfaceTypeMaxTest, TestSize.Level1)
{
    EXPECT_EQ(InterfaceInfo::InterfaceType::P2P, 0);
    EXPECT_EQ(InterfaceInfo::InterfaceType::HML, 1);
    EXPECT_EQ(InterfaceInfo::InterfaceType::MAX, 2);
}

/*
 * @tc.name: UpdateInterfaceWithIpChangeTest
 * @tc.desc: test update interface with IP change
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, UpdateInterfaceWithIpChangeTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    Ipv4Info testIp("192.168.1.100");
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, [&testIp](InterfaceInfo &info) {
        info.SetIpString(testIp);
        return SOFTBUS_OK;
    });

    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::HML, [&testIp](InterfaceInfo &info) {
        EXPECT_EQ(info.GetIpString(), testIp);
        return SOFTBUS_OK;
    });
}

/*
 * @tc.name: ReadInterfaceWhenDisabledTest
 * @tc.desc: test read interface when disabled
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(InterfaceManagerTest, ReadInterfaceWhenDisabledTest, TestSize.Level1)
{
    InterfaceManager interfaceManager;
    interfaceManager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [](InterfaceInfo &info) {
        info.SetIsEnable(false);
        return SOFTBUS_OK;
    });

    bool isEnabled = true;
    interfaceManager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [&isEnabled](const InterfaceInfo &info) {
        isEnabled = info.IsEnable();
        return SOFTBUS_OK;
    });
    EXPECT_FALSE(isEnabled);
}

static WifiP2pGroupInfo MakeP2pGroupInfo(bool isGo, const std::string &interfaceName, int clientCount)
{
    WifiP2pGroupInfo groupInfo {};
    groupInfo.isP2pGroupOwner = isGo ? 1 : 0;
    groupInfo.frequency = 5180;
    groupInfo.clientDevicesSize = clientCount;
    (void)strcpy_s(groupInfo.interface, sizeof(groupInfo.interface), interfaceName.c_str());
    (void)strcpy_s(groupInfo.groupName, sizeof(groupInfo.groupName), "DIRECT-ut-group");
    (void)strcpy_s(groupInfo.passphrase, sizeof(groupInfo.passphrase), "12345678");
    return groupInfo;
}

static void RefreshP2pInterface(InterfaceInfo &info)
{
    auto &manager = InterfaceManager::GetInstance();
    manager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [&info](InterfaceInfo &p2pInfo) {
        p2pInfo = info;
        return SOFTBUS_OK;
    });
    manager.RefreshP2pInterfaceByExistedGroup();
    manager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [&info](const InterfaceInfo &p2pInfo) {
        info = p2pInfo;
        return SOFTBUS_OK;
    });
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGetGroupInfoFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GC);
    info.SetDynamicMac("AA:BB:CC:DD:EE:FF");
    info.SetConnectedDeviceCount(7);

    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).WillOnce(Return(ERROR_WIFI_UNKNOWN));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetDynamicMac(), "AA:BB:CC:DD:EE:FF");
    EXPECT_EQ(info.GetConnectedDeviceCount(), 7);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceEmptyInterfaceNameTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GC);

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "", 1);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(1)
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGoGetGroupConfigFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GC);
    info.SetDynamicMac("AA:BB:CC:DD:EE:FF");
    const std::string oldConfig = "oldSsid\nAA:BB:CC:DD:EE:FF\noldKey\n2412\n0";
    info.SetP2pGroupConfig(oldConfig);

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "lo", 1);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(2)
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(Return(ERROR_WIFI_UNKNOWN));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetDynamicMac(), "AA:BB:CC:DD:EE:FF");
    EXPECT_EQ(info.GetP2pGroupConfig(), oldConfig);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGetDynamicMacFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GC);
    info.SetConnectedDeviceCount(99);
    info.SetDynamicMac("");

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "lo", 2);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(Return(ERROR_WIFI_UNKNOWN));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetConnectedDeviceCount(), 99);
    EXPECT_TRUE(info.GetDynamicMac().empty());
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGcGetInterfaceIpFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GO);
    info.SetIpString(Ipv4Info("192.168.10.5"));
    info.SetDynamicMac("AA:BB:CC:DD:EE:FF");
    info.SetConnectedDeviceCount(99);
    const std::string oldConfig = "oldSsid\nAA:BB:CC:DD:EE:FF\noldKey\n2412\n0";
    info.SetP2pGroupConfig(oldConfig);

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(false, "p2p_ut_none", 0);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetIpString().ToIpString(), "192.168.10.5");
    EXPECT_TRUE(info.GetDynamicMac().empty());
    EXPECT_EQ(info.GetConnectedDeviceCount(), 0);
    EXPECT_EQ(info.GetP2pGroupConfig(), oldConfig);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGcGetIpCallFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GO);
    info.SetIpString(Ipv4Info("192.168.10.5"));

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(false, "lo", 1);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(Return(ERROR_WIFI_UNKNOWN));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetIpString().ToIpString(), "192.168.10.5");
    EXPECT_EQ(info.GetConnectedDeviceCount(), 1);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGcSuccessTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GO);
    info.SetIpString(Ipv4Info("192.168.10.5"));
    info.SetConnectedDeviceCount(99);
    const std::string oldConfig = "oldSsid\nAA:BB:CC:DD:EE:FF\noldKey\n2412\n0";
    info.SetP2pGroupConfig(oldConfig);

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(false, "lo", 3);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetIpString().ToIpString(), "127.0.0.1");
    EXPECT_FALSE(info.GetDynamicMac().empty());
    EXPECT_EQ(info.GetConnectedDeviceCount(), 3);
    EXPECT_EQ(info.GetP2pGroupConfig(), oldConfig);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGoSuccessTest, TestSize.Level1)
{
    InterfaceInfo info;
    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "lo", 2);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(4)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);

    std::string expectedMac = WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr("lo"));
    std::string expectedConfig = "DIRECT-ut-group\n" + expectedMac + "\n12345678\n5180";
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GO);
    EXPECT_EQ(info.GetIpString().ToIpString(), "127.0.0.1");
    EXPECT_EQ(info.GetConnectedDeviceCount(), 2);
    EXPECT_EQ(info.GetDynamicMac(), expectedMac);
    EXPECT_EQ(info.GetP2pGroupConfig(), expectedConfig);
    EXPECT_EQ(info.GetSsid(), "DIRECT-ut-group");
    EXPECT_EQ(info.GetPsk(), "12345678");
    EXPECT_EQ(info.GetCenter20M(), 5180);
}

HWTEST_F(InterfaceManagerTest, InitInterfaceP2pRefreshSuccessTest, TestSize.Level1)
{
    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "lo", 1);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetP2pEnableStatus(_))
        .WillRepeatedly(DoAll(SetArgPointee<0>(P2P_STATE_STARTED), Return(WIFI_SUCCESS)));
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(4)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    InterfaceManager interfaceManager;
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::P2P);
    interfaceManager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [](const InterfaceInfo &info) {
        EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GO);
        EXPECT_EQ(info.GetName(), IF_NAME_P2P);
        EXPECT_EQ(info.GetIpString().ToIpString(), "127.0.0.1");
        EXPECT_EQ(info.GetSsid(), "DIRECT-ut-group");
        return SOFTBUS_OK;
    });
}

HWTEST_F(InterfaceManagerTest, InitInterfaceP2pNoExistedGroupTest, TestSize.Level1)
{
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetP2pEnableStatus(_))
        .WillRepeatedly(DoAll(SetArgPointee<0>(P2P_STATE_STARTED), Return(WIFI_SUCCESS)));
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(1).WillOnce(Return(ERROR_WIFI_UNKNOWN));

    InterfaceManager interfaceManager;
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::P2P);
    interfaceManager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [](const InterfaceInfo &info) {
        EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::NONE);
        EXPECT_EQ(info.GetName(), IF_NAME_P2P);
        return SOFTBUS_OK;
    });
}

HWTEST_F(InterfaceManagerTest, InitInterfaceHmlSkipP2pRefreshTest, TestSize.Level1)
{
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetP2pEnableStatus(_))
        .WillRepeatedly(DoAll(SetArgPointee<0>(P2P_STATE_STARTED), Return(WIFI_SUCCESS)));
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(0);

    InterfaceManager interfaceManager;
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::HML);
    interfaceManager.ReadInterface(InterfaceInfo::InterfaceType::HML, [](const InterfaceInfo &info) {
        EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::NONE);
        EXPECT_EQ(info.GetName(), IF_NAME_HML);
        return SOFTBUS_OK;
    });
}

HWTEST_F(InterfaceManagerTest, UpdateInterfaceCustomErrorTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    int ret = manager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [](InterfaceInfo &info) {
        info.SetReuseCount(7);
        return SOFTBUS_CONN_FAIL;
    });
    EXPECT_EQ(ret, SOFTBUS_CONN_FAIL);
    int reuseCount = 0;
    manager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [&reuseCount](const InterfaceInfo &info) {
        reuseCount = info.GetReuseCount();
        return SOFTBUS_OK;
    });
    EXPECT_EQ(reuseCount, 7);
}

HWTEST_F(InterfaceManagerTest, ReadInterfaceCustomErrorTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    int ret = manager.ReadInterface(InterfaceInfo::InterfaceType::HML, [](const InterfaceInfo &info) {
        EXPECT_EQ(info.GetName(), IF_NAME_HML);
        return SOFTBUS_ERR;
    });
    EXPECT_EQ(ret, SOFTBUS_ERR);
}

HWTEST_F(InterfaceManagerTest, RefreshAddressHmlBaseMacTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    manager.RefreshAddress(InterfaceInfo::InterfaceType::HML);
    std::string mac;
    manager.ReadInterface(InterfaceInfo::InterfaceType::HML, [&mac](const InterfaceInfo &info) {
        mac = info.GetBaseMac();
        return SOFTBUS_OK;
    });
    EXPECT_EQ(mac, WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr(IF_NAME_HML)));
}

HWTEST_F(InterfaceManagerTest, RefreshAddressP2pBaseMacTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    manager.RefreshAddress(InterfaceInfo::InterfaceType::P2P);
    std::string mac;
    manager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [&mac](const InterfaceInfo &info) {
        mac = info.GetBaseMac();
        return SOFTBUS_OK;
    });
    EXPECT_EQ(mac, P2pAdapter::GetMacAddress());
}

HWTEST_F(InterfaceManagerTest, LockAndUnlockInterfaceTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    manager.LockInterface(InterfaceInfo::InterfaceType::HML, "ut_owner");
    EXPECT_EQ(manager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::HML)].owner_, "ut_owner");
    manager.UnlockInterface(InterfaceInfo::InterfaceType::HML);
    EXPECT_TRUE(manager.exclusives_[static_cast<int>(InterfaceInfo::InterfaceType::HML)].owner_.empty());
}

HWTEST_F(InterfaceManagerTest, DumpInterfacesSnapshotTest, TestSize.Level1)
{
    auto &manager = InterfaceManager::GetInstance();
    manager.UpdateInterface(InterfaceInfo::InterfaceType::P2P, [](InterfaceInfo &info) {
        info.SetIsEnable(true);
        info.SetSsid("DIRECT-DUMP");
        info.SetP2pListenPort(38901);
        return SOFTBUS_OK;
    });
    std::list<std::shared_ptr<InterfaceSnapshot>> snapshots;
    manager.Dump(snapshots);
    EXPECT_GE(snapshots.size(), static_cast<size_t>(InterfaceInfo::MAX));
    bool foundP2p = false;
    for (const auto &snapshot : snapshots) {
        nlohmann::json output;
        snapshot->Marshalling(output);
        if (output.contains("name") && output["name"] == IF_NAME_P2P) {
            foundP2p = true;
            EXPECT_EQ(output["ssid"], "DIRECT-DUMP");
        }
    }
    EXPECT_TRUE(foundP2p);
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGoEmptyPassphraseTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GC);
    info.SetDynamicMac("AA:BB:CC:DD:EE:FF");
    const std::string oldConfig = "oldSsid\nAA:BB:CC:DD:EE:FF\noldKey\n2412\n0";
    info.SetP2pGroupConfig(oldConfig);

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(true, "lo", 1);
    groupInfo.passphrase[0] = '\0';
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(4)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);
    std::string expectedMac = WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr("lo"));
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GO);
    EXPECT_EQ(info.GetConnectedDeviceCount(), 1);
    EXPECT_EQ(info.GetDynamicMac(), expectedMac);
    EXPECT_EQ(info.GetP2pGroupConfig(), "DIRECT-ut-group\n" + expectedMac + "\n\n5180");
    EXPECT_EQ(info.GetPsk(), "");
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGcZeroClientsTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GO);
    info.SetConnectedDeviceCount(5);
    info.SetP2pGroupConfig("oldSsid\nAA:BB:CC:DD:EE:FF\noldKey\n2412\n0");

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(false, "lo", 0);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillRepeatedly(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetConnectedDeviceCount(), 0);
    EXPECT_EQ(info.GetIpString().ToIpString(), "127.0.0.1");
    EXPECT_EQ(info.GetDynamicMac(), WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr("lo")));
}

HWTEST_F(InterfaceManagerTest, RefreshP2pInterfaceGcThirdCallFailTest, TestSize.Level1)
{
    InterfaceInfo info;
    info.SetRole(LinkInfo::LinkMode::GO);
    info.SetConnectedDeviceCount(8);
    info.SetDynamicMac("");

    WifiP2pGroupInfo groupInfo = MakeP2pGroupInfo(false, "lo", 2);
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(3)
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(DoAll(SetArgPointee<0>(groupInfo), Return(WIFI_SUCCESS)))
        .WillOnce(Return(ERROR_WIFI_UNKNOWN));

    RefreshP2pInterface(info);
    EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::GC);
    EXPECT_EQ(info.GetConnectedDeviceCount(), 2);
    EXPECT_EQ(info.GetDynamicMac(), WifiDirectUtils::MacArrayToString(WifiDirectUtils::GetInterfaceMacAddr("lo")));
    EXPECT_TRUE(info.GetIpString().ToIpString().empty());
}

HWTEST_F(InterfaceManagerTest, InitInterfaceP2pDisabledNoRefreshTest, TestSize.Level1)
{
    NiceMock<WifiDirectInterfaceMock> mock;
    EXPECT_CALL(mock, GetP2pEnableStatus(_))
        .WillRepeatedly(DoAll(SetArgPointee<0>(P2P_STATE_CLOSED), Return(WIFI_SUCCESS)));
    EXPECT_CALL(mock, GetCurrentGroup(_)).Times(0);

    InterfaceManager interfaceManager;
    interfaceManager.InitInterface(InterfaceInfo::InterfaceType::P2P);
    interfaceManager.ReadInterface(InterfaceInfo::InterfaceType::P2P, [](const InterfaceInfo &info) {
        EXPECT_FALSE(info.IsEnable());
        EXPECT_EQ(info.GetRole(), LinkInfo::LinkMode::NONE);
        EXPECT_EQ(info.GetName(), IF_NAME_P2P);
        return SOFTBUS_OK;
    });
}

} // namespace OHOS::SoftBus
