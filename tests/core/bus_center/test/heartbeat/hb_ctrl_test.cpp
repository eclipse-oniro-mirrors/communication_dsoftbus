/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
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

#include <cstring>
#include <gtest/gtest.h>
#include <securec.h>

#include "bus_center_event_struct.h"
#include "softbus_adapter_mem.h"
#include "bus_center_manager.h"
#include "distribute_net_ledger_mock.h"
#include "hb_ctrl_deps_mock.h"
#include "hb_fsm_mock.h"
#include "hb_strategy_mock.h"
#include "lnn_heartbeat_ctrl.h"
#include "lnn_heartbeat_utils.h"
#include "lnn_ip_network_impl_mock.h"
#include "lnn_state_machine.h"
#include "message_handler.h"
#include "softbus_adapter_bt_common.h"
#include "softbus_common.h"
#include "softbus_adapter_range.h"
#include "softbus_def.h"
#include "softbus_error_code.h"

namespace {
static SoftBusRangeCallback g_capturedRangeCallback = { nullptr };
static bool g_rangeResultCalled = false;

} // namespace

extern "C" void TestOnRangeResult(const RangeResultInnerInfo *info)
{
    (void)info;
    g_rangeResultCalled = true;
}

extern "C" {
int32_t SoftBusRegRangeCbPacked(SoftBusRangeModule module, const SoftBusRangeCallback *callback)
{
    (void)module;
    if (callback != nullptr) {
        g_capturedRangeCallback = *callback;
    }
    return SOFTBUS_OK;
}

void SoftBusUnregRangeCbPacked(SoftBusRangeModule module)
{
    (void)module;
    g_capturedRangeCallback.onRangeResult = nullptr;
}
} // extern "C"

namespace OHOS {
constexpr char NETWORKID[] = "ABCDEFG";
constexpr char PKGNAME[] = "PKGNAME";
constexpr char CALLERID[] = "123ABCDEFG";
constexpr char TARGETNETWORKID[] = "6542316a57d";

using namespace testing::ext;
using namespace testing;

class HeartBeatCtrlTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void HeartBeatCtrlTest::SetUpTestCase()
{
    int32_t ret = LooperInit();
    EXPECT_TRUE(ret == SOFTBUS_OK);
}

void HeartBeatCtrlTest::TearDownTestCase() { }

void HeartBeatCtrlTest::SetUp() { }

void HeartBeatCtrlTest::TearDown() { }

/*
 * @tc.name: LNN_OFFLINE_TIMEING_BY_HEARTBEAT_TEST_001
 * @tc.desc: lnn offline timing by heartbeat test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_OFFLINE_TIMEING_BY_HEARTBEAT_TEST_001, TestSize.Level1)
{
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    DistributeLedgerInterfaceMock distributeNetLedgerMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;
    EXPECT_CALL(hbStrateMock, LnnStartOfflineTimingStrategy)
        .WillOnce(Return(SOFTBUS_INVALID_PARAM))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(distributeNetLedgerMock, LnnSetDLHeartbeatTimestamp).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));

    int32_t ret = LnnOfflineTimingByHeartbeat(nullptr, CONNECTION_ADDR_BLE);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    ret = LnnOfflineTimingByHeartbeat(NETWORKID, CONNECTION_ADDR_BR);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    ret = LnnOfflineTimingByHeartbeat(NETWORKID, CONNECTION_ADDR_BLE);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_HB_START_STRATEGY_FAIL);
    ret = LnnOfflineTimingByHeartbeat(NETWORKID, CONNECTION_ADDR_BLE);
    EXPECT_TRUE(ret == SOFTBUS_OK);
}

/*
 * @tc.name: LNN_SHIFT_LNN_GEAR_TEST_001
 * @tc.desc: lnn shift lnn gear test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_SHIFT_LNN_GEAR_TEST_001, TestSize.Level1)
{
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    DistributeLedgerInterfaceMock distributeNetLedgerMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    EXPECT_CALL(hbStrateMock, LnnSetGearModeBySpecificType)
        .WillOnce(Return(SOFTBUS_NETWORK_HB_INVALID_MGR))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(distributeNetLedgerMock, LnnGetOnlineStateById).WillRepeatedly(Return(true));
    EXPECT_CALL(hbCtrlDepsMock, AuthFlushDevice).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, AuthSendKeepaliveOption).WillRepeatedly(Return(SOFTBUS_OK));

    GearMode mode;
    int32_t ret = LnnShiftLNNGear(nullptr, CALLERID, TARGETNETWORKID, &mode);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    ret = LnnShiftLNNGear(PKGNAME, CALLERID, TARGETNETWORKID, nullptr);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    ret = LnnShiftLNNGear(PKGNAME, nullptr, TARGETNETWORKID, &mode);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    ret = LnnShiftLNNGear(PKGNAME, CALLERID, TARGETNETWORKID, &mode);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_HB_SET_GEAR_MODE_FAIL);
    ret = LnnShiftLNNGear(PKGNAME, CALLERID, TARGETNETWORKID, &mode);
    EXPECT_TRUE(ret == SOFTBUS_OK);
}

/*
 * @tc.name: LNN_SHIFT_LNN_GEAR_WITHOUT_PKG_NAME_TEST_001
 * @tc.desc: lnn shift lnn gear without pkgName test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_SHIFT_LNN_GEAR_WITHOUT_PKG_NAME_TEST_001, TestSize.Level1)
{
    GearMode mode;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    EXPECT_CALL(hbStrateMock, LnnSetGearModeBySpecificType)
        .WillOnce(Return(SOFTBUS_NETWORK_HB_INVALID_MGR))
        .WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret = HmosShiftLNNGear(CALLERID, nullptr, STRATEGY_HB_SEND_ADJUSTABLE_PERIOD);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM || ret == SOFTBUS_NOT_IMPLEMENT);
    ret = HmosShiftLNNGear(nullptr, &mode, STRATEGY_HB_SEND_ADJUSTABLE_PERIOD);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM || ret == SOFTBUS_NOT_IMPLEMENT);
    ret = HmosShiftLNNGear(CALLERID, &mode, STRATEGY_HB_SEND_ADJUSTABLE_PERIOD);
    EXPECT_TRUE(ret == SOFTBUS_NETWORK_HB_SET_GEAR_MODE_FAIL || ret == SOFTBUS_NOT_IMPLEMENT);
    ret = HmosShiftLNNGear(CALLERID, &mode, STRATEGY_HB_SEND_ADJUSTABLE_PERIOD);
    EXPECT_TRUE(ret == SOFTBUS_NO_ONLINE_DEVICE || ret == SOFTBUS_NOT_IMPLEMENT);
}

/*
 * @tc.name: LNN_INIT_HEARBEAT_TEST_001
 * @tc.desc: lnn init heartbeat test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_INIT_HEARBEAT_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;
    EXPECT_CALL(serviceMock, LnnRegisterEventHandler)
        .WillOnce(Return(SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnHbStrategyInit).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, IsEnableSoftBusHeartbeat).WillRepeatedly(Return(true));
    EXPECT_CALL(serviceMock, LnnGetLocalNumInfo).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = LnnInitHeartbeat();
    EXPECT_EQ(ret, SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR);
    ret = LnnInitHeartbeat();
    EXPECT_EQ(ret, SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR);
    ret = LnnInitHeartbeat();
    EXPECT_EQ(ret, SOFTBUS_OK);
}
namespace {
constexpr uint64_t MCU_FEATURE_BIT = 1ULL << 28;

void InitHeartbeatAndCaptureHandlers(LnnIpNetworkImplInterfaceMock &serviceMock,
    HeartBeatStategyInterfaceMock &hbStrateMock, HeartBeatCtrlDepsInterfaceMock &hbCtrlDepsMock)
{
    LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.clear();
    EXPECT_CALL(serviceMock, LnnRegisterEventHandler(_, _))
        .WillRepeatedly(Invoke([](LnnEventType event, LnnEventHandler handler) {
            LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers[event] = handler;
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(hbStrateMock, LnnHbStrategyInit).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbCtrlDepsMock, IsEnableSoftBusHeartbeat).WillRepeatedly(Return(true));

    int32_t ret = LnnInitHeartbeat();
    EXPECT_EQ(ret, SOFTBUS_OK);
}
} // namespace

/*
 * @tc.name: GET_SCREEN_LOCK_STATE_TEST_001
 * @tc.desc: get screen lock state test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, GET_SCREEN_LOCK_STATE_TEST_001, TestSize.Level1)
{
    SoftBusScreenLockState state = GetScreenLockState();
    EXPECT_EQ(state, SOFTBUS_SCREEN_LOCK_UNKNOWN);
}

/*
 * @tc.name: HB_ENABLE_DISCOVERY_MCU_TEST_001
 * @tc.desc: hb enable discovery with mcu feature test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_ENABLE_DISCOVERY_MCU_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    EXPECT_CALL(serviceMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<1>(MCU_FEATURE_BIT), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbStrateMock, LnnSetGearModeBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());
    EXPECT_CALL(hbCtrlDepsMock, IsEnableSoftBusHeartbeat).WillRepeatedly(Return(true));
    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));
    EXPECT_CALL(serviceMock, LnnGetLocalNumInfo).WillRepeatedly(Return(SOFTBUS_OK));

    HbEnableDiscovery();
}

/*
 * @tc.name: LNN_REQUEST_BLE_DISCOVERY_PROCESS_MCU_TEST_001
 * @tc.desc: lnn request ble discovery process with mcu feature test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_REQUEST_BLE_DISCOVERY_PROCESS_MCU_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    EXPECT_CALL(serviceMock, LnnGetLocalNumU64Info)
        .WillRepeatedly(DoAll(SetArgPointee<1>(MCU_FEATURE_BIT), Return(SOFTBUS_OK)));
    EXPECT_CALL(serviceMock, LnnRequestLeaveByAddrType).WillRepeatedly(Return(SOFTBUS_OK));
    LnnRequestBleDiscoveryProcess(SAME_ACCOUNT_REQUEST_DISABLE_BLE_DISCOVERY, 0);
}

/*
 * @tc.name: LNN_INIT_HEARTBEAT_NETWORK_EVENT_FAIL_TEST_001
 * @tc.desc: lnn init heartbeat network event register fail test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_INIT_HEARTBEAT_NETWORK_EVENT_FAIL_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    EXPECT_CALL(serviceMock, LnnRegisterEventHandler(_, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnRegisterEventHandler(Eq(LNN_EVENT_BT_STATE_CHANGED), _))
        .WillOnce(Return(SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR));
    EXPECT_CALL(hbStrateMock, LnnHbStrategyInit).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnGetLocalNumInfo)
        .WillRepeatedly(DoAll(SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbCtrlDepsMock, IsEnableSoftBusHeartbeat).WillRepeatedly(Return(true));

    int32_t ret = LnnInitHeartbeat();
    EXPECT_EQ(ret, SOFTBUS_NETWORK_REG_EVENT_HANDLER_ERR);
}

/*
 * @tc.name: HB_BT_STATE_CHANGE_BR_OFF_TEST_001
 * @tc.desc: hb bt state change br turn off test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_BT_STATE_CHANGE_BR_OFF_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_BT_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));
    EXPECT_CALL(hbStrateMock, LnnUpdateSendInfoStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(static_cast<NodeBasicInfo *>(nullptr)),
            SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy(HEARTBEAT_TYPE_BLE_V0 | HEARTBEAT_TYPE_BLE_V3, _, _))
        .WillRepeatedly(Return(SOFTBUS_OK));

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_BT_STATE_CHANGED;
    event.status = SOFTBUS_BR_TURN_OFF ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_DELAY_SET_NORMAL_SCAN_PARAM_ELSE_TEST_001
 * @tc.desc: hb delay set normal scan param else branch test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_DELAY_SET_NORMAL_SCAN_PARAM_ELSE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_BT_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));
    EXPECT_CALL(hbStrateMock, LnnUpdateSendInfoStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(static_cast<NodeBasicInfo *>(nullptr)),
            SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnSetMediumParamBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnAsyncCallbackDelayHelper(_, _, _, _))
        .WillRepeatedly(Invoke([](SoftBusLooper *looper, LnnAsyncCallbackFunc callback, void *para,
            uint64_t delayMillis) {
            (void)looper;
            (void)delayMillis;
            if (callback != nullptr) {
                callback(para);
            }
            return SOFTBUS_OK;
        }));

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_BT_STATE_CHANGED;
    event.status = SOFTBUS_BR_TURN_ON ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_IP_ADDR_CHANGE_LOOPBACK_TEST_001
 * @tc.desc: hb ip addr change loopback test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_IP_ADDR_CHANGE_LOOPBACK_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_IP_ADDR_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(serviceMock, LnnGetLocalStrInfoByIfnameIdx(STRING_KEY_IP, _, IP_LEN, WLAN_IF))
        .WillRepeatedly(Invoke([](InfoKey key, char *info, uint32_t len, int32_t ifIdx) -> int32_t {
            (void)key;
            (void)len;
            (void)ifIdx;
            if (strcpy_s(info, len, "127.0.0.1") != EOK) {
                return SOFTBUS_STRCPY_ERR;
            }
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType(HEARTBEAT_TYPE_TCP_FLUSH, _))
        .WillRepeatedly(Return(SOFTBUS_OK));

    LnnMonitorAddressChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorAddressChangedEvent), 0, sizeof(LnnMonitorAddressChangedEvent));
    event.basic.event = LNN_EVENT_IP_ADDR_CHANGED;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_SCREEN_OFF_SEND_CHECK_OFFLINE_LSA_TEST_001
 * @tc.desc: hb screen off send check offline message lsa node test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_SCREEN_OFF_SEND_CHECK_OFFLINE_LSA_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    NodeBasicInfo *info = reinterpret_cast<NodeBasicInfo *>(SoftBusCalloc(sizeof(NodeBasicInfo)));
    ASSERT_NE(info, nullptr);
    int32_t infoNum = 1;
    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(info), SetArgPointee<1>(infoNum), Return(SOFTBUS_OK)));
    EXPECT_CALL(serviceMock, LnnIsLSANode(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(hbStrateMock, LnnStopScreenChangeOfflineTiming).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartScreenChangeOfflineTiming).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartBeatAdvByTypeNow).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnSetMediumParamBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_SCREEN_STATE_CHANGED;
    event.status = SOFTBUS_SCREEN_OFF ;
    it->second((const LnnEventBasicInfo *)&event);
    SoftBusFree(info);
}

/*
 * @tc.name: HB_SCREEN_ON_BURST_FEATURE_TEST_001
 * @tc.desc: hb screen on with burst feature test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_SCREEN_ON_BURST_FEATURE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    NiceMock<HeartBeatCtrlDepsInterfaceMock> hbCtrlDepsMock;

    EXPECT_CALL(hbCtrlDepsMock, LnnIsLocalSupportBurstFeature).WillRepeatedly(Return(true));
    EXPECT_CALL(hbCtrlDepsMock, RestartCoapDiscovery).WillRepeatedly(Return());
    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    NodeBasicInfo *info = reinterpret_cast<NodeBasicInfo *>(SoftBusCalloc(sizeof(NodeBasicInfo)));
    ASSERT_NE(info, nullptr);
    int32_t infoNum = 1;
    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(info), SetArgPointee<1>(infoNum), Return(SOFTBUS_OK)));
    EXPECT_CALL(serviceMock, LnnIsLSANode(_)).WillRepeatedly(Return(true));
    EXPECT_CALL(hbStrateMock, LnnStopScreenChangeOfflineTiming).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnSetMediumParamBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_SCREEN_STATE_CHANGED;
    event.status = SOFTBUS_SCREEN_ON ;
    it->second((const LnnEventBasicInfo *)&event);
    SoftBusFree(info);
}

/*
 * @tc.name: HB_SCREEN_ON_ONCE_TRY_CLOUD_SYNC_TEST_001
 * @tc.desc: hb screen on once try cloud sync test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_SCREEN_ON_ONCE_TRY_CLOUD_SYNC_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto screenIt = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_STATE_CHANGED);
    auto lockIt = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_LOCK_CHANGED);
    auto accountIt = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_ACCOUNT_CHANGED);
    ASSERT_NE(screenIt, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());
    ASSERT_NE(lockIt, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());
    ASSERT_NE(accountIt, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(static_cast<NodeBasicInfo *>(nullptr)),
            SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbStrateMock, LnnStopScreenChangeOfflineTiming).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnSetMediumParamBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnAsyncCallbackDelayHelper(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));

    LnnMonitorHbStateChangedEvent accountEvent;
    (void)memset_s(&accountEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    accountEvent.basic.event = LNN_EVENT_ACCOUNT_CHANGED;
    accountEvent.status = SOFTBUS_ACCOUNT_LOG_IN;
    accountEvent.userId = 0 ;
    accountIt->second((const LnnEventBasicInfo *)&accountEvent);

    LnnMonitorHbStateChangedEvent lockEvent;
    (void)memset_s(&lockEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    lockEvent.basic.event = LNN_EVENT_SCREEN_LOCK_CHANGED;
    lockEvent.status = SOFTBUS_SCREEN_UNLOCK ;
    lockIt->second((const LnnEventBasicInfo *)&lockEvent);

    LnnMonitorHbStateChangedEvent screenEvent;
    (void)memset_s(&screenEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    screenEvent.basic.event = LNN_EVENT_SCREEN_STATE_CHANGED;
    screenEvent.status = SOFTBUS_SCREEN_ON ;
    screenIt->second((const LnnEventBasicInfo *)&screenEvent);
}

/*
 * @tc.name: HB_SCREEN_LOCK_CHANGE_TEST_001
 * @tc.desc: hb screen lock change test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_SCREEN_LOCK_CHANGE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    NiceMock<HeartBeatCtrlDepsInterfaceMock> hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto screenIt = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_STATE_CHANGED);
    auto lockIt = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_SCREEN_LOCK_CHANGED);
    ASSERT_NE(screenIt, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());
    ASSERT_NE(lockIt, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(static_cast<NodeBasicInfo *>(nullptr)),
            SetArgPointee<1>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(hbStrateMock, LnnStopScreenChangeOfflineTiming).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnSetMediumParamBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnAsyncCallbackDelayHelper(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));

    LnnMonitorHbStateChangedEvent screenEvent;
    (void)memset_s(&screenEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    screenEvent.basic.event = LNN_EVENT_SCREEN_STATE_CHANGED;
    screenEvent.status = SOFTBUS_SCREEN_ON ;
    screenIt->second((const LnnEventBasicInfo *)&screenEvent);

    LnnMonitorHbStateChangedEvent unlockEvent;
    (void)memset_s(&unlockEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    unlockEvent.basic.event = LNN_EVENT_SCREEN_LOCK_CHANGED;
    unlockEvent.status = SOFTBUS_SCREEN_UNLOCK ;
    lockIt->second((const LnnEventBasicInfo *)&unlockEvent);
    lockIt->second((const LnnEventBasicInfo *)&unlockEvent);

    LnnMonitorHbStateChangedEvent lockEvent;
    (void)memset_s(&lockEvent, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    lockEvent.basic.event = LNN_EVENT_SCREEN_LOCK_CHANGED;
    lockEvent.status = SOFTBUS_SCREEN_LOCK ;
    lockIt->second((const LnnEventBasicInfo *)&lockEvent);
}

/*
 * @tc.name: HB_DEVICE_RISK_STATE_CHANGE_TEST_001
 * @tc.desc: hb device risk state change test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_DEVICE_RISK_STATE_CHANGE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_DEVICE_RISK_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(serviceMock, LnnRequestLeaveByAddrType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());

    LnnDeviceRiskStateChangeEvent riskEvent;
    (void)memset_s(&riskEvent, sizeof(LnnDeviceRiskStateChangeEvent), 0, sizeof(LnnDeviceRiskStateChangeEvent));
    riskEvent.basic.event = LNN_EVENT_DEVICE_RISK_STATE_CHANGED;
    riskEvent.status = SOFTBUS_DEVICE_IS_RISK ;
    it->second((const LnnEventBasicInfo *)&riskEvent);

    riskEvent.status = SOFTBUS_DEVICE_NOT_RISK;
    it->second((const LnnEventBasicInfo *)&riskEvent);

    riskEvent.status = SOFTBUS_DEVICE_RISK_UNKNOWN;
    it->second((const LnnEventBasicInfo *)&riskEvent);
}

/*
 * @tc.name: HB_ACCOUNT_STATE_LOGOUT_TEST_001
 * @tc.desc: hb account state logout test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_ACCOUNT_STATE_LOGOUT_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_ACCOUNT_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy(HEARTBEAT_TYPE_BLE_V0 | HEARTBEAT_TYPE_BLE_V3, _, _))
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_ACCOUNT_CHANGED;
    event.status = SOFTBUS_ACCOUNT_LOG_OUT;
    event.userId = 0 ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_DIFFERENT_ACCOUNT_EVENT_TEST_001
 * @tc.desc: hb different account event test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_DIFFERENT_ACCOUNT_EVENT_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    EXPECT_CALL(hbCtrlDepsMock, RestartCoapDiscovery).WillRepeatedly(Return());
    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_DIF_ACCOUNT_DEV_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbStrateMock, LnnUpdateSendInfoStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_DIF_ACCOUNT_DEV_CHANGED;
    event.status = SOFTBUS_DIF_ACCOUNT_DEV_CHANGE ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_NIGHT_MODE_OFF_TEST_001
 * @tc.desc: hb night mode off test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_NIGHT_MODE_OFF_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_NIGHT_MODE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_NIGHT_MODE_CHANGED;
    event.status = SOFTBUS_NIGHT_MODE_OFF ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_OOBE_STATE_CHANGE_TEST_001
 * @tc.desc: hb oobe state change test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_OOBE_STATE_CHANGE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_OOBE_STATE_CHANGED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_OOBE_STATE_CHANGED;
    event.status = SOFTBUS_OOBE_RUNNING ;
    it->second((const LnnEventBasicInfo *)&event);

    event.status = SOFTBUS_FACK_OOBE_END;
    it->second((const LnnEventBasicInfo *)&event);

    event.status = SOFTBUS_OOBE_END;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_USER_SWITCHED_TEST_001
 * @tc.desc: hb user switched test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_USER_SWITCHED_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_USER_SWITCHED);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(serviceMock, LnnSetLocalNumInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnUpdateSendInfoStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());
    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));

    LnnMonitorHbStateChangedEvent event;
    (void)memset_s(&event, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));
    event.basic.event = LNN_EVENT_USER_SWITCHED;
    event.status = SOFTBUS_USER_SWITCHED ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_ACCOUNT_SWITCH_CHECK_TEST_001
 * @tc.desc: hb account switch check test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_ACCOUNT_SWITCH_CHECK_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_ACCOUNT_SWITCH_CHECK);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    it->second(nullptr);

    LnnEventBasicInfo info;
    (void)memset_s(&info, sizeof(LnnEventBasicInfo), 0, sizeof(LnnEventBasicInfo));
    info.event = LNN_EVENT_BT_STATE_CHANGED ;
    it->second(&info);

    LnnAccountSwitchCheckEvent event;
    (void)memset_s(&event, sizeof(LnnAccountSwitchCheckEvent), 0, sizeof(LnnAccountSwitchCheckEvent));
    event.basic.event = LNN_EVENT_ACCOUNT_SWITCH_CHECK;
    event.userId = 0 ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: HB_LP_EVENT_TEST_001
 * @tc.desc: hb lp event test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_LP_EVENT_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);

    auto it = LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.find(LNN_EVENT_LP_EVENT_REPORT);
    ASSERT_NE(it, LnnIpNetworkImplInterfaceMock::g_lnnevent_handlers.end());

    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy(HEARTBEAT_TYPE_BLE_V0 | HEARTBEAT_TYPE_BLE_V3, _, _))
        .WillRepeatedly(Return(SOFTBUS_OK));

    LnnLpReportEvent event;
    (void)memset_s(&event, sizeof(LnnLpReportEvent), 0, sizeof(LnnLpReportEvent));
    event.basic.event = LNN_EVENT_LP_EVENT_REPORT;
    event.type = SOFTBUS_MSDP_MOVEMENT_AND_STATIONARY ;
    it->second((const LnnEventBasicInfo *)&event);
}

/*
 * @tc.name: LNN_START_HEARTBEAT_FRAME_DELAY_TEST_001
 * @tc.desc: lnn start heartbeat frame delay test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_START_HEARTBEAT_FRAME_DELAY_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;
    DistributeLedgerInterfaceMock distributeNetLedgerMock;

    EXPECT_CALL(hbCtrlDepsMock, LnnHbMediumMgrInit).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartNewHbStrategyFsm).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHeartbeat).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnIsDefaultOhosAccount).WillRepeatedly(Return(false));
    EXPECT_CALL(serviceMock, LnnGetLocalNumInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, IsEnableSoftBusHeartbeat).WillRepeatedly(Return(true));
    EXPECT_CALL(hbStrateMock, LnnEnableHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStopHeartbeatByType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, LnnNotifyNetworkStateChanged).WillRepeatedly(Return());
    EXPECT_CALL(hbCtrlDepsMock, SoftBusGetBtState).WillRepeatedly(Return(BLE_ENABLE));

    EXPECT_CALL(hbStrateMock, LnnAsyncCallbackDelayHelper(_, _, _, _))
        .WillRepeatedly(Invoke([](SoftBusLooper *looper, LnnAsyncCallbackFunc callback, void *para,
            uint64_t delayMillis) {
            (void)looper;
            (void)delayMillis;
            static int32_t depth = 0;
            if (depth < 2 && callback != nullptr) {
                depth++;
                callback(para);
                depth--;
            }
            return SOFTBUS_OK;
        }));

    int32_t ret = LnnStartHeartbeatFrameDelay();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: HMOS_SHIFT_LNN_GEAR_TEST_001
 * @tc.desc: hmos shift lnn gear test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HMOS_SHIFT_LNN_GEAR_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    GearMode mode;
    (void)memset_s(&mode, sizeof(GearMode), 0, sizeof(GearMode));
    mode.action = FLUSH_DEVICE_LIST;

    EXPECT_CALL(hbStrateMock, LnnSetGearModeBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));

    NodeBasicInfo *info = reinterpret_cast<NodeBasicInfo *>(SoftBusCalloc(sizeof(NodeBasicInfo)));
    ASSERT_NE(info, nullptr);
    int32_t infoNum = 1;
    EXPECT_CALL(serviceMock, LnnGetAllOnlineNodeInfo)
        .WillRepeatedly(DoAll(SetArgPointee<0>(info), SetArgPointee<1>(infoNum), Return(SOFTBUS_OK)));
    NodeInfo nodeInfo;
    (void)memset_s(&nodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    EXPECT_CALL(serviceMock, LnnGetRemoteNodeInfoById)
        .WillRepeatedly(DoAll(SetArgPointee<2>(nodeInfo), Return(SOFTBUS_OK)));
    EXPECT_CALL(serviceMock, LnnHasDiscoveryType).WillRepeatedly(Return(true));
    EXPECT_CALL(serviceMock, LnnConvertDlId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, AuthFlushDevice).WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret = HmosShiftLNNGear(CALLERID, &mode, STRATEGY_HB_SEND_ADJUSTABLE_PERIOD);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(info);
}

/*
 * @tc.name: LNN_SHIFT_LNN_GEAR_TARGET_OFFLINE_TEST_001
 * @tc.desc: lnn shift lnn gear target offline test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_SHIFT_LNN_GEAR_TARGET_OFFLINE_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;
    DistributeLedgerInterfaceMock distributeNetLedgerMock;

    GearMode mode;
    (void)memset_s(&mode, sizeof(GearMode), 0, sizeof(GearMode));
    mode.action = FLUSH_DEVICE_LIST;

    EXPECT_CALL(distributeNetLedgerMock, LnnGetOnlineStateById(TARGETNETWORKID, CATEGORY_NETWORK_ID))
        .WillRepeatedly(Return(false));
    EXPECT_CALL(hbStrateMock, LnnSetGearModeBySpecificType).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbStrateMock, LnnStartHbByTypeAndStrategy).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(hbCtrlDepsMock, AuthFlushDevice).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(serviceMock, LnnConvertDlId).WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret = LnnShiftLNNGear(PKGNAME, CALLERID, TARGETNETWORKID, &mode);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LNN_UPDATE_HEARTBEAT_INFO_MCU_TEST_001
 * @tc.desc: lnn update heartbeat info mcu test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_UPDATE_HEARTBEAT_INFO_MCU_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;

    EXPECT_CALL(serviceMock, LnnIsDefaultOhosAccount).WillRepeatedly(Return(true));
    EXPECT_CALL(hbStrateMock, LnnUpdateSendInfoStrategy).WillRepeatedly(Return(SOFTBUS_OK));

    LnnUpdateHeartbeatInfo(UPDATE_HB_ACCOUNT_INFO);
}

/*
 * @tc.name: LNN_REG_DATA_LEVEL_CHANGE_CB_TEST_001
 * @tc.desc: lnn reg data level change cb test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_REG_DATA_LEVEL_CHANGE_CB_TEST_001, TestSize.Level1)
{
    IDataLevelChangeCallback callback;
    (void)memset_s(&callback, sizeof(IDataLevelChangeCallback), 0, sizeof(IDataLevelChangeCallback));
    LnnRegDataLevelChangeCb(&callback);
    LnnUnregDataLevelChangeCb();
}

/*
 * @tc.name: LNN_REG_BLE_RANGE_CB_TEST_001
 * @tc.desc: lnn reg ble range cb test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, LNN_REG_BLE_RANGE_CB_TEST_001, TestSize.Level1)
{
    LnnRegBleRangeCb(nullptr);

    IBleRangeInnerCallback callback;
    (void)memset_s(&callback, sizeof(IBleRangeInnerCallback), 0, sizeof(IBleRangeInnerCallback));
    LnnRegBleRangeCb(&callback);
    LnnUnregBleRangeCb();
}

/*
 * @tc.name: HB_RANGE_CALLBACK_TEST_001
 * @tc.desc: hb range callback test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(HeartBeatCtrlTest, HB_RANGE_CALLBACK_TEST_001, TestSize.Level1)
{
    NiceMock<LnnIpNetworkImplInterfaceMock> serviceMock;
    NiceMock<HeartBeatStategyInterfaceMock> hbStrateMock;
    HeartBeatCtrlDepsInterfaceMock hbCtrlDepsMock;

    g_capturedRangeCallback.onRangeResult = nullptr;
    g_rangeResultCalled = false;
    InitHeartbeatAndCaptureHandlers(serviceMock, hbStrateMock, hbCtrlDepsMock);
    ASSERT_NE(g_capturedRangeCallback.onRangeResult, nullptr);

    SoftBusRangeHandle handle;
    (void)memset_s(&handle, sizeof(SoftBusRangeHandle), 0, sizeof(SoftBusRangeHandle));
    handle.module = MODULE_BLE_DISCOVERY ;
    g_capturedRangeCallback.onRangeResult(handle, nullptr);

    IBleRangeInnerCallback innerCb;
    (void)memset_s(&innerCb, sizeof(IBleRangeInnerCallback), 0, sizeof(IBleRangeInnerCallback));
    innerCb.onRangeResult = TestOnRangeResult;
    LnnRegBleRangeCb(&innerCb);

    handle.module = MODULE_BLE_HEARTBEAT;
    RangeResult result;
    (void)memset_s(&result, sizeof(RangeResult), 0, sizeof(RangeResult));
    if (strcpy_s(result.networkId, NETWORK_ID_BUF_LEN, "testNetworkId") == EOK) {
        g_capturedRangeCallback.onRangeResult(handle, &result);
        EXPECT_TRUE(g_rangeResultCalled);
    }

    LnnUnregBleRangeCb();
}
} // namespace OHOS
