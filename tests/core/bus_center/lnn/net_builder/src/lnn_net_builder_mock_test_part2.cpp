/*
 * Copyright (c) 2022-2025 Huawei Device Co., Ltd.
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

#include <gtest/gtest.h>
#include <securec.h>

#include "lnn_net_builder.h"
#include "lnn_net_builder_deps_mock.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

namespace OHOS {
using namespace testing::ext;
using namespace testing;

#define PROOF_INFO_MAX_BUFFER_LEN (2 * 1024)

constexpr int32_t LOCAL_WEIGHT = 10;
constexpr char NODE_UDID[] = "123456ABCDEF";
constexpr char NODE_NETWORK_ID[] = "235689BNHFCF";
constexpr char NODE1_NETWORK_ID[] = "345678BNHFCF";
constexpr char INVALID_UDID[] = "ASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJK\
    LPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJ\
    KLPASDFGHJKLPASDFGHJKLPASDFGHJKLPASDFGHJKLP";
constexpr int64_t AUTH_ID = 10;
constexpr char NODE1_BR_MAC[] = "12345TTU";
constexpr uint32_t REQUEST_ID = 1;
constexpr uint16_t FSM_ID = 1;

class LNNNetBuilderMockPart2Test : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void LNNNetBuilderMockPart2Test::SetUpTestCase() { }

void LNNNetBuilderMockPart2Test::TearDownTestCase() { }

void LNNNetBuilderMockPart2Test::SetUp() { }

void LNNNetBuilderMockPart2Test::TearDown() { }

static void ClearNetBuilderFsmList()
{
    NetBuilder *netBuilder = LnnGetNetBuilder();
    if (netBuilder == nullptr) {
        return;
    }
    LnnConnectionFsm *item = nullptr;
    LnnConnectionFsm *next = nullptr;
    LIST_FOR_EACH_ENTRY_SAFE (item, next, &netBuilder->fsmList, LnnConnectionFsm, node) {
        ListDelete(&item->node);
        SoftBusFree(item);
        --netBuilder->connCount;
    }
}

static SoftBusLooper g_netBuilderTestLooper;

static void NetBuilderTestPostMessage(const SoftBusLooper *looper, SoftBusMessage *msg)
{
    (void)looper;
    if (msg != nullptr) {
        SoftBusFree(msg);
    }
}

static SoftBusLooper *EnableNetBuilderMessagePost(void)
{
    g_netBuilderTestLooper.PostMessage = NetBuilderTestPostMessage;
    SoftBusLooper *oldLooper = LnnGetNetBuilder()->looper;
    LnnGetNetBuilder()->looper = &g_netBuilderTestLooper;
    return oldLooper;
}

static void RestoreNetBuilderMessagePost(SoftBusLooper *oldLooper)
{
    LnnGetNetBuilder()->looper = oldLooper;
}

static void ClearNetBuilderPendingList(void)
{
    PendingJoinRequestNode *item = nullptr;
    PendingJoinRequestNode *next = nullptr;
    LIST_FOR_EACH_ENTRY_SAFE (item, next, &LnnGetNetBuilder()->pendingList, PendingJoinRequestNode, node) {
        ListDelete(&item->node);
        SoftBusFree(item);
    }
}

/*
 * @tc.name: LNN_GET_VERIFY_CALLBACK_TEST_001
 * @tc.desc: LnnGetVerifyCallback and verify callback process test
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_GET_VERIFY_CALLBACK_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    EXPECT_CALL(NetBuilderMock, LnnNotifyDeviceVerified(_)).WillRepeatedly(Return());
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    AuthVerifyCallback *callback = LnnGetVerifyCallback();
    EXPECT_TRUE(callback != nullptr);
    EXPECT_TRUE(callback->onVerifyPassed != nullptr);
    EXPECT_TRUE(callback->onVerifyFailed != nullptr);
    callback->onVerifyFailed(REQUEST_ID, SOFTBUS_INVALID_PARAM);
    NodeInfo info;
    (void)memset_s(&info, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    AuthHandle authHandle = {
        .authId = AUTH_ID,
        .type = AUTH_LINK_TYPE_WIFI,
    };
    callback->onVerifyPassed(REQUEST_ID, authHandle, &info);
    RestoreNetBuilderMessagePost(oldLooper);
}

/*
 * @tc.name: UPDATE_LOCAL_NET_CAPABILITY_TEST_001
 * @tc.desc: UpdateLocalNetCapability test with different bt state
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, UPDATE_LOCAL_NET_CAPABILITY_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    EXPECT_CALL(NetBuilderMock, SoftBusGetBtState())
        .WillOnce(Return(BLE_ENABLE))
        .WillOnce(Return(BLE_DISABLE))
        .WillRepeatedly(Return(-1));
    EXPECT_CALL(NetBuilderMock, SoftBusGetBrState())
        .WillOnce(Return(BR_ENABLE))
        .WillOnce(Return(BR_DISABLE))
        .WillRepeatedly(Return(-1));
    EXPECT_CALL(NetBuilderMock, LnnSetNetCapability(_, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(NetBuilderMock, LnnSetLocalByteInfo(_, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    UpdateLocalNetCapability();
    UpdateLocalNetCapability();
    UpdateLocalNetCapability();
}

/*
 * @tc.name: LNN_NOTIFY_NODE_STATE_CHANGED_TEST_001
 * @tc.desc: LnnNotifyNodeStateChanged test with no init and null addr
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_NOTIFY_NODE_STATE_CHANGED_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    ConnectionAddr addr;
    (void)memset_s(&addr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addr.type = CONNECTION_ADDR_BLE;
    (void)strcpy_s(addr.info.ble.bleMac, BT_MAC_LEN, NODE1_BR_MAC);

    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnNotifyNodeStateChanged(&addr), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnNotifyNodeStateChanged(nullptr), SOFTBUS_MALLOC_ERR);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnNotifyNodeStateChanged(&addr), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_NOTIFY_MASTER_ELECT_TEST_001
 * @tc.desc: LnnNotifyMasterElect test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_NOTIFY_MASTER_ELECT_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnNotifyMasterElect(NODE_NETWORK_ID, NODE_UDID, LOCAL_WEIGHT), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnNotifyMasterElect(nullptr, NODE_UDID, LOCAL_WEIGHT), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnNotifyMasterElect(NODE_NETWORK_ID, nullptr, LOCAL_WEIGHT), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnNotifyMasterElect(INVALID_UDID, NODE_UDID, LOCAL_WEIGHT), SOFTBUS_STRCPY_ERR);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnNotifyMasterElect(NODE_NETWORK_ID, NODE_UDID, LOCAL_WEIGHT), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_REQUEST_LEAVE_BY_ADDR_TYPE_TEST_001
 * @tc.desc: LnnRequestLeaveByAddrType test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_REQUEST_LEAVE_BY_ADDR_TYPE_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool addrType[CONNECTION_ADDR_MAX] = { false };
    addrType[CONNECTION_ADDR_BLE] = true;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    EXPECT_EQ(LnnRequestLeaveByAddrType(nullptr, CONNECTION_ADDR_MAX, false), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnRequestLeaveByAddrType(addrType, CONNECTION_ADDR_MAX - 1, false), SOFTBUS_INVALID_PARAM);
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnRequestLeaveByAddrType(addrType, CONNECTION_ADDR_MAX, false), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnRequestLeaveByAddrType(addrType, CONNECTION_ADDR_MAX, true), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_REQUEST_LEAVE_SPECIFIC_TEST_001
 * @tc.desc: LnnRequestLeaveSpecific test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_REQUEST_LEAVE_SPECIFIC_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnRequestLeaveSpecific(NODE_NETWORK_ID, CONNECTION_ADDR_BLE, DEVICE_LEAVE_REASON_DEFAULT),
        SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnRequestLeaveSpecific(nullptr, CONNECTION_ADDR_BLE, DEVICE_LEAVE_REASON_DEFAULT),
        SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnRequestLeaveSpecific(INVALID_UDID, CONNECTION_ADDR_BLE, DEVICE_LEAVE_REASON_DEFAULT),
        SOFTBUS_STRCPY_ERR);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnRequestLeaveSpecific(NODE_NETWORK_ID, CONNECTION_ADDR_BLE, DEVICE_LEAVE_REASON_DEFAULT), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_REQUEST_CLEAN_CONN_FSM_TEST_001
 * @tc.desc: LnnRequestCleanConnFsm and LnnSetReSyncDeviceName test
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_REQUEST_CLEAN_CONN_FSM_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnRequestCleanConnFsm(FSM_ID), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnRequestCleanConnFsm(FSM_ID), SOFTBUS_OK);
    EXPECT_EQ(LnnSetReSyncDeviceName(), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_SYNC_OFFLINE_COMPLETE_TEST_001
 * @tc.desc: LnnSyncOfflineComplete test with no init and null networkId
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_SYNC_OFFLINE_COMPLETE_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    LnnSyncOfflineComplete(LNN_INFO_TYPE_MASTER_ELECT, NODE_NETWORK_ID, nullptr, 0);
    LnnGetNetBuilder()->isInit = true;
    LnnSyncOfflineComplete(LNN_INFO_TYPE_MASTER_ELECT, nullptr, nullptr, 0);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    LnnSyncOfflineComplete(LNN_INFO_TYPE_MASTER_ELECT, NODE_NETWORK_ID, nullptr, 0);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
    EXPECT_TRUE(true);
}

/*
 * @tc.name: LNN_NOTIFY_DISCOVERY_DEVICE_TEST_001
 * @tc.desc: LnnNotifyDiscoveryDevice test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_NOTIFY_DISCOVERY_DEVICE_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    ConnectionAddr addr;
    (void)memset_s(&addr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addr.type = CONNECTION_ADDR_BLE;
    (void)strcpy_s(addr.info.ble.bleMac, BT_MAC_LEN, NODE1_BR_MAC);
    LnnDfxDeviceInfoReport infoReport;
    (void)memset_s(&infoReport, sizeof(LnnDfxDeviceInfoReport), 0, sizeof(LnnDfxDeviceInfoReport));
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    EXPECT_EQ(LnnNotifyDiscoveryDevice(nullptr, &infoReport, true, 0, 0), SOFTBUS_INVALID_PARAM);
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnNotifyDiscoveryDevice(&addr, &infoReport, true, 0, 0), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnNotifyDiscoveryDevice(&addr, nullptr, true, 0, 0), SOFTBUS_INVALID_PARAM);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnNotifyDiscoveryDevice(&addr, &infoReport, false, 0, 0), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_REQUEST_LEAVE_INVALID_CONN_TEST_001
 * @tc.desc: LnnRequestLeaveInvalidConn test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_REQUEST_LEAVE_INVALID_CONN_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnRequestLeaveInvalidConn(NODE_NETWORK_ID, CONNECTION_ADDR_BLE, NODE1_NETWORK_ID), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnRequestLeaveInvalidConn(INVALID_UDID, CONNECTION_ADDR_BLE, NODE_NETWORK_ID), SOFTBUS_MALLOC_ERR);
    EXPECT_EQ(LnnRequestLeaveInvalidConn(NODE_NETWORK_ID, CONNECTION_ADDR_BLE, INVALID_UDID), SOFTBUS_MALLOC_ERR);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnRequestLeaveInvalidConn(NODE_NETWORK_ID, CONNECTION_ADDR_BLE, NODE1_NETWORK_ID), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: LNN_SERVER_JOIN_EXT_TEST_001
 * @tc.desc: LnnServerJoinExt test with invalid param and get connId fail
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_SERVER_JOIN_EXT_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    const int32_t connId = 1;
    LnnServerJoinExtCallBack callback;
    (void)memset_s(&callback, sizeof(LnnServerJoinExtCallBack), 0, sizeof(LnnServerJoinExtCallBack));
    ConnectionAddr addr;
    (void)memset_s(&addr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addr.type = CONNECTION_ADDR_SESSION;
    addr.info.session.channelId = 1;
    ConnectionAddr brAddr;
    (void)memset_s(&brAddr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    brAddr.type = CONNECTION_ADDR_BR;
    bool oldIsInit = LnnGetNetBuilder()->isInit;

    EXPECT_EQ(LnnServerJoinExt(&addr, nullptr), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnServerJoinExt(nullptr, &callback), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnServerJoinExt(&brAddr, &callback), SOFTBUS_INVALID_PARAM);
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnServerJoinExt(&addr, &callback), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_CALL(NetBuilderMock, TransAuthGetConnIdByChanId(_, _))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillRepeatedly(DoAll(SetArgPointee<1>(connId), Return(SOFTBUS_OK)));
    EXPECT_CALL(NetBuilderMock, TransAuthGetPeerUdidByChanId(_, _, _))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_EQ(LnnServerJoinExt(&addr, &callback), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnServerJoinExt(&addr, &callback), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(LnnServerJoinExt(&addr, &callback), SOFTBUS_FUNC_NOT_SUPPORT);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: JOIN_LNN_WITH_NODE_INFO_TEST_001
 * @tc.desc: JoinLnnWithNodeInfo test with invalid param and success
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, JOIN_LNN_WITH_NODE_INFO_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    ConnectionAddr addr;
    (void)memset_s(&addr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addr.type = CONNECTION_ADDR_BLE;
    (void)strcpy_s(addr.info.ble.bleMac, BT_MAC_LEN, NODE1_BR_MAC);
    NodeInfo info;
    (void)memset_s(&info, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    EXPECT_EQ(JoinLnnWithNodeInfo(nullptr, &info, false), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(JoinLnnWithNodeInfo(&addr, nullptr, false), SOFTBUS_INVALID_PARAM);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(JoinLnnWithNodeInfo(&addr, &info, true), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
}

/*
 * @tc.name: LNN_SERVER_LEAVE_TEST_001
 * @tc.desc: LnnServerLeave test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_SERVER_LEAVE_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    bool oldIsInit = LnnGetNetBuilder()->isInit;
    LnnGetNetBuilder()->isInit = false;
    EXPECT_EQ(LnnServerLeave(NODE_NETWORK_ID, nullptr), SOFTBUS_NO_INIT);
    LnnGetNetBuilder()->isInit = true;
    EXPECT_EQ(LnnServerLeave(nullptr, nullptr), SOFTBUS_MALLOC_ERR);
    EXPECT_EQ(LnnServerLeave(INVALID_UDID, nullptr), SOFTBUS_MALLOC_ERR);
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    EXPECT_EQ(LnnServerLeave(NODE_NETWORK_ID, nullptr), SOFTBUS_OK);
    RestoreNetBuilderMessagePost(oldLooper);
    LnnGetNetBuilder()->isInit = oldIsInit;
}

/*
 * @tc.name: SELECT_USE_UDID_TEST_001
 * @tc.desc: SelectUseUdid test with peer online, lower online and offline
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, SELECT_USE_UDID_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    EXPECT_CALL(NetBuilderMock, LnnGetOnlineStateById(_, _))
        .WillOnce(Return(true))
        .WillOnce(Return(false))
        .WillOnce(Return(true))
        .WillRepeatedly(Return(false));
    const char *useUdid = SelectUseUdid(NODE_UDID, NODE_NETWORK_ID);
    EXPECT_STREQ(useUdid, NODE_UDID);
    useUdid = SelectUseUdid(NODE_UDID, NODE_NETWORK_ID);
    EXPECT_STREQ(useUdid, NODE_NETWORK_ID);
    useUdid = SelectUseUdid(NODE_UDID, NODE_NETWORK_ID);
    EXPECT_TRUE(useUdid == nullptr);
}

/*
 * @tc.name: AUTH_FAIL_NOTIFY_PROOF_INFO_TEST_001
 * @tc.desc: AuthFailNotifyProofInfo test with invalid param
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, AUTH_FAIL_NOTIFY_PROOF_INFO_TEST_001, TestSize.Level1)
{
    EXPECT_EQ(AuthFailNotifyProofInfo(0, nullptr, 10), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthFailNotifyProofInfo(0, "err", 1), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthFailNotifyProofInfo(0, "err", PROOF_INFO_MAX_BUFFER_LEN), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: NOTIFY_FOREGROUND_USERID_CHANGE_TEST_001
 * @tc.desc: NotifyForegroundUseridChange test with add json fail and success
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, NOTIFY_FOREGROUND_USERID_CHANGE_TEST_001, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    char networkId[] = "testNetworkId";
    EXPECT_CALL(NetBuilderMock, LnnNotifyDeviceTrustedChange(_, _, _)).WillRepeatedly(Return());
    EXPECT_CALL(NetBuilderMock, AddStringToJsonObject(_, _, _))
        .WillOnce(Return(false))
        .WillRepeatedly(Return(true));
    EXPECT_CALL(NetBuilderMock, AddNumberToJsonObject(_, _, _))
        .WillOnce(Return(false))
        .WillRepeatedly(Return(true));
    NotifyForegroundUseridChange(networkId, DISCOVERY_TYPE_WIFI, true);
    NotifyForegroundUseridChange(networkId, DISCOVERY_TYPE_WIFI, true);
    NotifyForegroundUseridChange(networkId, DISCOVERY_TYPE_WIFI, true);
}

/*
 * @tc.name: TRY_PENDING_JOIN_REQUEST_TEST_001
 * @tc.desc: TryPendingJoinRequest test with invalid param and pending list
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, TRY_PENDING_JOIN_REQUEST_TEST_001, TestSize.Level1)
{
    ClearNetBuilderPendingList();
    ClearNetBuilderFsmList();
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    JoinLnnMsgPara para;
    (void)memset_s(&para, sizeof(JoinLnnMsgPara), 0, sizeof(JoinLnnMsgPara));
    para.isNeedConnect = true;
    para.addr.type = CONNECTION_ADDR_BLE;
    (void)strcpy_s(para.addr.info.ble.bleMac, BT_MAC_LEN, NODE1_BR_MAC);
    JoinLnnMsgPara noConnectPara;
    (void)memset_s(&noConnectPara, sizeof(JoinLnnMsgPara), 0, sizeof(JoinLnnMsgPara));
    noConnectPara.isNeedConnect = false;

    LnnGetNetBuilder()->maxConcurrentCount = 0;
    EXPECT_FALSE(TryPendingJoinRequest(nullptr, false));
    EXPECT_FALSE(TryPendingJoinRequest(&para, false));
    EXPECT_FALSE(TryPendingJoinRequest(&noConnectPara, true));

    LnnConnectionFsm *connFsm = reinterpret_cast<LnnConnectionFsm *>(SoftBusCalloc(sizeof(LnnConnectionFsm)));
    EXPECT_TRUE(connFsm != nullptr);
    ListInit(&connFsm->node);
    connFsm->isDead = false;
    connFsm->connInfo.flag = 0;
    ListAdd(&LnnGetNetBuilder()->fsmList, &connFsm->node);
    LnnGetNetBuilder()->maxConcurrentCount = 1;
    EXPECT_CALL(NetBuilderMock, LnnIsSameConnectionAddr(_, _, _)).WillRepeatedly(Return(false));
    EXPECT_TRUE(TryPendingJoinRequest(&para, false));
    EXPECT_CALL(NetBuilderMock, LnnIsSameConnectionAddr(_, _, _)).WillRepeatedly(Return(true));
    EXPECT_TRUE(TryPendingJoinRequest(&para, false));
    ClearNetBuilderPendingList();
    ClearNetBuilderFsmList();
    LnnGetNetBuilder()->maxConcurrentCount = 0;
}

/*
 * @tc.name: REMOVE_PENDING_REQUEST_BY_ADDR_TYPE_TEST_001
 * @tc.desc: RemovePendingRequestByAddrType test with matched addr type
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, REMOVE_PENDING_REQUEST_BY_ADDR_TYPE_TEST_001, TestSize.Level1)
{
    ClearNetBuilderPendingList();
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    EXPECT_CALL(NetBuilderMock, LnnPrintConnectionAddr(_)).WillRepeatedly(Return("testAddr"));
    PendingJoinRequestNode *request =
        reinterpret_cast<PendingJoinRequestNode *>(SoftBusCalloc(sizeof(PendingJoinRequestNode)));
    EXPECT_TRUE(request != nullptr);
    ListInit(&request->node);
    request->addr.type = CONNECTION_ADDR_BLE;
    ListTailInsert(&LnnGetNetBuilder()->pendingList, &request->node);
    PendingJoinRequestNode *request1 =
        reinterpret_cast<PendingJoinRequestNode *>(SoftBusCalloc(sizeof(PendingJoinRequestNode)));
    EXPECT_TRUE(request1 != nullptr);
    ListInit(&request1->node);
    request1->addr.type = CONNECTION_ADDR_BR;
    ListTailInsert(&LnnGetNetBuilder()->pendingList, &request1->node);
    bool addrType[CONNECTION_ADDR_MAX] = { false };
    addrType[CONNECTION_ADDR_BLE] = true;
    RemovePendingRequestByAddrType(addrType, CONNECTION_ADDR_MAX);
    EXPECT_FALSE(IsListEmpty(&LnnGetNetBuilder()->pendingList));
    ClearNetBuilderPendingList();
    EXPECT_TRUE(IsListEmpty(&LnnGetNetBuilder()->pendingList));
}

/*
 * @tc.name: LNN_REQUEST_LEAVE_ALL_ONLINE_NODES_TEST_002
 * @tc.desc: LnnRequestLeaveAllOnlineNodes test with none online and valid online node
 * @tc.type: FUNC
 * @tc.require:
 * @tc.level: Level1
 */
HWTEST_F(LNNNetBuilderMockPart2Test, LNN_REQUEST_LEAVE_ALL_ONLINE_NODES_TEST_002, TestSize.Level1)
{
    NiceMock<NetBuilderDepsInterfaceMock> NetBuilderMock;
    NodeBasicInfo *nullInfo = nullptr;
    EXPECT_CALL(NetBuilderMock, LnnGetAllOnlineNodeInfo(_, _))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillOnce(DoAll(SetArgPointee<0>(nullInfo), SetArgPointee<1>(0),
            Return(SOFTBUS_OK)));
    LnnRequestLeaveAllOnlineNodes();
    LnnRequestLeaveAllOnlineNodes();

    NodeBasicInfo *onlineInfo = reinterpret_cast<NodeBasicInfo *>(SoftBusCalloc(sizeof(NodeBasicInfo)));
    EXPECT_TRUE(onlineInfo != nullptr);
    (void)strcpy_s(onlineInfo->networkId, NETWORK_ID_BUF_LEN, NODE_NETWORK_ID);
    EXPECT_CALL(NetBuilderMock, LnnGetAllOnlineNodeInfo(_, _))
        .WillOnce(DoAll(SetArgPointee<0>(onlineInfo), SetArgPointee<1>(1), Return(SOFTBUS_OK)));
    SoftBusLooper *oldLooper = EnableNetBuilderMessagePost();
    LnnRequestLeaveAllOnlineNodes();
    RestoreNetBuilderMessagePost(oldLooper);
}

} // namespace OHOS