/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "gtest/gtest.h"

#include "trans_channel_manager.h"
#include "trans_link_listener.c"
#include "trans_manager_mock.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {

constexpr uint32_t TEST_NETWORK_ID_COUNT = 2;

class TransLinkListenerTest : public testing::Test {
public:
    TransLinkListenerTest() { }
    ~TransLinkListenerTest() { }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override { }
    void TearDown() override { }
};

void TransLinkListenerTest::SetUpTestCase(void) { }

void TransLinkListenerTest::TearDownTestCase(void) { }

/**
 * @tc.name: ClearIpInfo Test
 * @tc.desc: ClearIpInfo001, void return
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, ClearIpInfo001, TestSize.Level1)
{
    int32_t ret = TransChannelInit();
    const char *peerUuid = "11223344";
    ClearIpInfo(peerUuid);
    EXPECT_NE(SOFTBUS_OK, ret);
    TransChannelDeinit();
}

/*
 * @tc.name: OnWifiDirectDeviceOffline001
 * @tc.desc: OnWifiDirectDeviceOffline test, void return
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectDeviceOffline001, TestSize.Level1)
{
    const char *peerMac = "11:33:44:22:33:56";
    const char *localIp = "172.30.";
    const char *peerIp = "192.168.11.33";
    const char *peerUuid = "11223344";
    TransManagerInterfaceMock mock;
    int32_t ret = TransChannelInit();
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_OK));
    OnWifiDirectDeviceOffline(peerMac, peerIp, peerUuid, localIp);
    EXPECT_NE(SOFTBUS_OK, ret);
    TransChannelDeinit();
}

/*
 * @tc.name: OnWifiDirectDeviceOffline002
 * @tc.desc: OnWifiDirectDeviceOffline test, void return
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectDeviceOffline002, TestSize.Level1)
{
    const char *peerMac = "11:33:44:22:33:56";
    const char *peerIp = "192.168.11.33";
    const char *peerUuid = "11223344";
    TransManagerInterfaceMock mock;
    int32_t ret = TransChannelInit();
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_OK));
    OnWifiDirectDeviceOffline(peerMac, peerIp, peerUuid, peerIp);
    EXPECT_NE(SOFTBUS_OK, ret);
    TransChannelDeinit();

    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(mock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_NO_FATAL_FAILURE(OnWifiDirectDeviceOffline(peerMac, peerIp, peerUuid, peerIp));
}

static int32_t ActionOfGetTwoNetworkIds(const char *udid, char **networkIds, uint32_t *networkIdCount)
{
    uint32_t count = TEST_NETWORK_ID_COUNT;
    char *buf = (char *)SoftBusCalloc(count * NETWORK_ID_BUF_LEN);
    if (buf == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    (void)strcpy_s(buf, NETWORK_ID_BUF_LEN, "networkId1");
    (void)strcpy_s(buf + NETWORK_ID_BUF_LEN, NETWORK_ID_BUF_LEN, "networkId2");
    *networkIds = buf;
    *networkIdCount = count;
    return SOFTBUS_OK;
}

/*
 * @tc.name: OnWifiDirectDeviceOffline003
 * @tc.desc: OnWifiDirectDeviceOffline as meta node with real uuid, link down all networkIds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectDeviceOffline003, TestSize.Level1)
{
    const char *peerMac = "11:33:44:22:33:56";
    const char *localIp = "172.30.1.5";
    const char *peerIp = "192.168.11.33";
    const char *peerUuid = "11223344";
    TransManagerInterfaceMock mock;

    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId)
        .WillOnce(Return(SOFTBUS_NOT_FIND))
        .WillOnce(DoAll(SetArgPointee<1>(OTHER_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, AuthGetAllNetworkId).WillOnce(Invoke(ActionOfGetTwoNetworkIds));
    EXPECT_NO_FATAL_FAILURE(OnWifiDirectDeviceOffline(peerMac, peerIp, peerUuid, localIp));
}

/*
 * @tc.name: OnWifiDirectDeviceOffline004
 * @tc.desc: OnWifiDirectDeviceOffline as meta node, get all networkId fail, fallback link down
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectDeviceOffline004, TestSize.Level1)
{
    const char *peerMac = "11:33:44:22:33:56";
    const char *localIp = "172.30.1.5";
    const char *peerIp = "192.168.11.33";
    const char *peerUuid = "11223344";
    TransManagerInterfaceMock mock;

    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId).WillOnce(DoAll(SetArgPointee<1>(OTHER_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, AuthGetAllNetworkId).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_NO_FATAL_FAILURE(OnWifiDirectDeviceOffline(peerMac, peerIp, peerUuid, localIp));
}

/**
 * @tc.name: OnWifiDirectRoleChange Test
 * @tc.desc: OnWifiDirectRoleChange, void return
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectRoleChange001, TestSize.Level1)
{
    int32_t ret = P2pDirectChannelInit();
    OnWifiDirectRoleChange(WIFI_DIRECT_ROLE_NONE, WIFI_DIRECT_ROLE_NONE);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnWifiDirectDeviceOnline001
 * @tc.desc: OnWifiDirectDeviceOnline test, void return
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, OnWifiDirectDeviceOnline001, TestSize.Level1)
{
    const char *peerMac = "11:33:44:22:33:56";
    const char *peerIp = "192.168.11.33";
    const char *peerUuid = "11223344";
    bool isSource = false;
    TransManagerInterfaceMock mock;
    int32_t ret = TransChannelInit();
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    OnWifiDirectDeviceOnline(peerMac, peerIp, peerUuid, isSource);
    EXPECT_NE(SOFTBUS_OK, ret);
    TransChannelDeinit();
}

/**
 * @tc.name: FillNodeInfoAsMeta001
 * @tc.desc: FillNodeInfoAsMetaTest
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, FillNodeInfoAsMeta001, TestSize.Level1)
{
    NodeInfo nodeInfo;
    int32_t ret = FillNodeInfoAsMeta(nullptr, &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = FillNodeInfoAsMeta("666", nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransManagerInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId).WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(mock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_NOT_FIND));
    ret = FillNodeInfoAsMeta("4546", &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    int32_t osType = OH_OS_TYPE;
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId).WillOnce(DoAll(SetArgPointee<1>(osType), Return(SOFTBUS_OK)));
    ret = FillNodeInfoAsMeta("1230", &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    osType = OTHER_OS_TYPE;
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId).WillOnce(DoAll(SetArgPointee<1>(osType), Return(SOFTBUS_OK)));
    ret = FillNodeInfoAsMeta("1230", &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: FillNodeInfoAsMeta002
 * @tc.desc: FillNodeInfoAsMeta with real uuid, retry get osType by networkId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransLinkListenerTest, FillNodeInfoAsMeta002, TestSize.Level1)
{
    NodeInfo nodeInfo;
    (void)memset_s(&nodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    TransManagerInterfaceMock mock;

    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId)
        .WillOnce(Return(SOFTBUS_NOT_FIND))
        .WillOnce(DoAll(SetArgPointee<1>(OTHER_OS_TYPE), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = FillNodeInfoAsMeta("4546", &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(strcmp(nodeInfo.networkId, "4546"), 0);
    EXPECT_EQ(strcmp(nodeInfo.uuid, "4546"), 0);
    EXPECT_EQ(strcmp(nodeInfo.masterUdid, "4546"), 0);

    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId)
        .WillOnce(Return(SOFTBUS_NOT_FIND))
        .WillOnce(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    EXPECT_CALL(mock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    ret = FillNodeInfoAsMeta("4546", &nodeInfo);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_GET_NODE_INFO_ERR);
}
} // namespace OHOS
