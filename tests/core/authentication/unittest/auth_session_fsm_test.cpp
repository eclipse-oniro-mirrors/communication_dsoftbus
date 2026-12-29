/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <cinttypes>
#include <gtest/gtest.h>
#include <securec.h>
#include <sys/time.h>

#include "auth_request.h"
#include "auth_session_fsm.c"
#include "auth_session_fsm.h"
#include "auth_session_fsm_mock.h"
#include "softbus_adapter_mem.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;
constexpr int64_t AUTH_SEQ = 1;
constexpr int64_t AUTH_SEQ_1 = 2;
constexpr uint64_t CONN_ID = 10;
constexpr uint64_t CONN_ID_1 = 11;
constexpr int32_t DEVICE_ID_HASH_LEN = 9;
constexpr uint32_t REQUEST_ID = 1000;
constexpr uint32_t REQUEST_ID_1 = 1001;
constexpr int32_t TMP_DATA_LEN = 10;
constexpr int32_t TEST_REQUEST_ID = 123;
constexpr char UDID_HASH[UDID_HASH_LEN] = "9ada389cd0898797";
constexpr char UDID_TEST[UDID_BUF_LEN] = "123456789udidtest";
constexpr char INVALID_UDID_TEST[UDID_BUF_LEN] = "nullptr";
constexpr char BR_MAC[BT_MAC_LEN] = "00:15:5d:de:d4:23";
constexpr char BLE_MAC[BT_MAC_LEN] = "00:15:5d:de:d4:23";
constexpr char SLE_MAC[BT_MAC_LEN] = "00:15:5d:de:d4:23";
constexpr uint8_t DEVICE_ID_HASH[UDID_HASH_LEN] = "123456789";
constexpr uint8_t TMP_IN_DATA[TMP_DATA_LEN] = "tmpInData";
constexpr int32_t TEST_USER_ID = 100;

class AuthSessionFsmTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void AuthSessionFsmTest::SetUpTestCase()
{
    GTEST_LOG_(INFO) << "AuthSessionFsmTest start";
    AuthCommonInit();
}

void AuthSessionFsmTest::TearDownTestCase()
{
    AuthCommonDeinit();
    GTEST_LOG_(INFO) << "AuthSessionFsmTest end";
}

void AuthSessionFsmTest::SetUp() { }

void AuthSessionFsmTest::TearDown() { }

/*
 * @tc.name: TRANSLATE_TO_AUTH_FSM_TEST_001
 * @tc.desc: Verify that FsmMsgTypeToStr correctly translates FSM message types to strings and
 *           that CreateAuthFsm and TranslateToAuthFsm handle various input scenarios, including
 *           null parameters and unknown message types.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, TRANSLATE_TO_AUTH_FSM_TEST_001, TestSize.Level1)
{
    EXPECT_TRUE(strcmp(FsmMsgTypeToStr(-1), "UNKNOWN MSG!!") == EOK);
    EXPECT_TRUE(strcmp(FsmMsgTypeToStr(FSM_MSG_UNKNOWN), "UNKNOWN MSG!!") == EOK);
    EXPECT_TRUE(strcmp(FsmMsgTypeToStr(FSM_MSG_AUTH_FINISH), "AUTH_FINISH") == EOK);
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_BR;
    ASSERT_TRUE(memcpy_s(connInfo.info.brInfo.brMac, BT_MAC_LEN, BR_MAC, strlen(BR_MAC)) == EOK);
    AuthFsmParam authFsmParam;
    (void)memset_s(&authFsmParam, sizeof(authFsmParam), 0, sizeof(authFsmParam));
    authFsmParam.authSeq = AUTH_SEQ;
    authFsmParam.requestId = REQUEST_ID;
    authFsmParam.connId = CONN_ID;
    authFsmParam.isServer = true;
    authFsmParam.deviceKeyId.hasDeviceKeyId = false;
    authFsmParam.deviceKeyId.localDeviceKeyId = AUTH_INVALID_DEVICEKEY_ID;
    authFsmParam.deviceKeyId.remoteDeviceKeyId = AUTH_INVALID_DEVICEKEY_ID;
    AuthFsm *authFsm = CreateAuthFsm(&authFsmParam, &connInfo);
    EXPECT_TRUE(authFsm == nullptr);
    authFsm = TranslateToAuthFsm(nullptr, FSM_MSG_AUTH_TIMEOUT, nullptr);
    EXPECT_TRUE(authFsm == nullptr);
    authFsm = TranslateToAuthFsm(&authFsm->fsm, FSM_MSG_AUTH_TIMEOUT, nullptr);
    EXPECT_TRUE(authFsm == nullptr);
    authFsm = TranslateToAuthFsm(&authFsm->fsm, FSM_MSG_RECV_DEVICE_ID, nullptr);
    EXPECT_TRUE(authFsm == nullptr);
    authFsm = TranslateToAuthFsm(&authFsm->fsm, FSM_MSG_UNKNOWN, nullptr);
    EXPECT_TRUE(authFsm == nullptr);
    EXPECT_NO_FATAL_FAILURE(AuthFsmDeinitCallback(nullptr));
}

/*
 * @tc.name: PROC_AUTH_FSM_TEST_001
 * @tc.desc: Verify that ProcAuthFsm processes authentication FSM messages, including adding
 *           authentication requests, handling UDID information, and completing authentication
 *           sessions under various conditions.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROC_AUTH_FSM_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(ClearAuthRequest());
    AuthRequest request;
    (void)memset_s(&request, sizeof(AuthRequest), 0, sizeof(AuthRequest));
    request.authId = REQUEST_ID;
    request.type = REQUEST_TYPE_RECONNECT;
    EXPECT_TRUE(SoftBusGenerateStrHash(
                    DEVICE_ID_HASH, DEVICE_ID_HASH_LEN, request.connInfo.info.bleInfo.deviceIdHash) == SOFTBUS_OK);
    EXPECT_TRUE(AddAuthRequest(&request) == 0);
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_BR;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, true, &connInfo));
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    connInfo.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    connInfo.type = AUTH_LINK_TYPE_BLE;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    connInfo.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    connInfo.type = AUTH_LINK_TYPE_USB;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    connInfo.type = AUTH_LINK_TYPE_MAX;
    EXPECT_NO_FATAL_FAILURE(AddUdidInfo(REQUEST_ID, false, &connInfo));
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_BLE;
    EXPECT_NE(ProcAuthFsm(REQUEST_ID_1, true, &authFsm), SOFTBUS_OK);
    EXPECT_NE(ProcAuthFsm(REQUEST_ID, true, &authFsm), SOFTBUS_OK);
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_TRUE(ProcAuthFsm(REQUEST_ID, true, &authFsm) == SOFTBUS_OK);
    authFsm.authSeq = AUTH_SEQ_1;
    authFsm.info.isServer = false;
    authFsm.info.isSupportFastAuth = false;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_BLE;
    EXPECT_NO_FATAL_FAILURE(CompleteAuthSession(&authFsm, SOFTBUS_OK));
    authFsm.info.isSupportFastAuth = true;
    EXPECT_NO_FATAL_FAILURE(CompleteAuthSession(&authFsm, SOFTBUS_OK));
    authFsm.info.normalizedType = NORMALIZED_KEY_ERROR;
    authFsm.info.isConnectServer = true;
    authFsm.info.peerState = AUTH_STATE_ACK;
    EXPECT_NO_FATAL_FAILURE(CompleteAuthSession(&authFsm, SOFTBUS_OK));
}

/*
 * @tc.name: RECOVERY_DEVICE_KEY_TEST_001
 * @tc.desc: Verify that RecoveryFastAuthKey and HandleCommonMsg correctly handle device key
 *           recovery and common FSM messages, including device not trusted and disconnected
 *           events.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, RECOVERY_DEVICE_KEY_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.isNodeInfoReceived = true;
    authFsm.info.isCloseAckReceived = true;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_NOT_TRUSTED, nullptr));
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    authFsm.info.isCloseAckReceived = false;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    authFsm.info.isNodeInfoReceived = false;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, SOFTBUS_AUTH_INNER_ERR, nullptr));
    ASSERT_TRUE(memcpy_s(authFsm.info.udid, UDID_BUF_LEN, UDID_TEST, strlen(UDID_TEST)) == EOK);
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    EXPECT_NE(RecoveryFastAuthKey(&authFsm), SOFTBUS_OK);
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_NE(RecoveryFastAuthKey(&authFsm), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(SyncDevIdStateEnter(nullptr));
}

/*
 * @tc.name: HANDLE_COMMON_MSG_PRE_LINK_CLEAN_TEST_001
 * @tc.desc: Verify that CompleteAuthSession failure removes the pre-link node of the requestId
 *           and repeated failures keep the removal idempotent.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_COMMON_MSG_PRE_LINK_CLEAN_TEST_001, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.requestId = 666;
    EXPECT_EQ(InitAuthPreLinkList(), SOFTBUS_OK);
    int32_t ret = AddToAuthPreLinkList(authFsm.info.requestId, 1, nullptr);
    EXPECT_EQ(ret, SOFTBUS_OK);
    AuthPreLinkNode node;
    (void)memset_s(&node, sizeof(AuthPreLinkNode), 0, sizeof(AuthPreLinkNode));
    EXPECT_EQ(FindAuthPreLinkNodeById(authFsm.info.requestId, &node), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_NOT_TRUSTED, nullptr));
    EXPECT_EQ(FindAuthPreLinkNodeById(authFsm.info.requestId, &node), SOFTBUS_NOT_FIND);
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    EXPECT_EQ(FindAuthPreLinkNodeById(authFsm.info.requestId, &node), SOFTBUS_NOT_FIND);
    EXPECT_NO_FATAL_FAILURE(DeinitAuthPreLinkList());
}

/*
 * @tc.name: CLIENT_SET_EXCHANGE_ID_TYPE_TEST_001
 * @tc.desc: Verify that ClientSetExchangeIdType handles different exchange ID types and that
 *           AuditReportSetPeerDevInfo and AuditReportSetLocalDevInfo correctly report device
 *           information for auditing.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, CLIENT_SET_EXCHANGE_ID_TYPE_TEST_001, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    LnnAuditExtra *auditData = reinterpret_cast<LnnAuditExtra *>(SoftBusCalloc(sizeof(LnnAuditExtra)));
    EXPECT_TRUE(auditData != nullptr);
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    (void)memset_s(auditData, sizeof(LnnAuditExtra), 0, sizeof(LnnAuditExtra));
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(nullptr, &info));
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(auditData, nullptr));
    info.connInfo.type = AUTH_LINK_TYPE_BR;
    EXPECT_TRUE(memcpy_s(info.connInfo.info.brInfo.brMac, BT_MAC_LEN, BR_MAC, strlen(BR_MAC)) == EOK);
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(auditData, &info));
    info.connInfo.type = AUTH_LINK_TYPE_BLE;
    EXPECT_TRUE(memcpy_s(info.connInfo.info.bleInfo.bleMac, BT_MAC_LEN, BLE_MAC, strlen(BLE_MAC)) == EOK);
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(auditData, &info));
    info.connInfo.type = AUTH_LINK_TYPE_SLE;
    EXPECT_TRUE(memcpy_s(info.connInfo.info.sleInfo.sleMac, BT_MAC_LEN, SLE_MAC, strlen(SLE_MAC)) == EOK);
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(auditData, &info));
    info.connInfo.type = AUTH_LINK_TYPE_MAX;
    EXPECT_NO_FATAL_FAILURE(AuditReportSetPeerDevInfo(auditData, &info));
    EXPECT_NO_FATAL_FAILURE(AuditReportSetLocalDevInfo(nullptr));
    EXPECT_NO_FATAL_FAILURE(BuildLnnAuditEvent(nullptr, &info, SOFTBUS_OK, SOFTBUS_OK, AUDIT_EVENT_PACKETS_ERROR));
    EXPECT_NO_FATAL_FAILURE(BuildLnnAuditEvent(auditData, nullptr, SOFTBUS_OK, SOFTBUS_OK, AUDIT_EVENT_PACKETS_ERROR));
    SoftBusFree(auditData);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.idType = EXCHANGE_FAIL;
    EXPECT_NE(ClientSetExchangeIdType(&authFsm), SOFTBUS_OK);
    EXPECT_CALL(mock, PostDeviceInfoMessage)
        .WillOnce(Return(SOFTBUS_ENCRYPT_ERR));
    info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    info.isServer = true;
    EXPECT_TRUE(TrySyncDeviceInfo(AUTH_SEQ_1, &info) == SOFTBUS_OK);
    info.isServer = false;
    EXPECT_TRUE(TrySyncDeviceInfo(AUTH_SEQ_1, &info) == SOFTBUS_ENCRYPT_ERR);
    info.connInfo.type = AUTH_LINK_TYPE_MAX;
    EXPECT_NE(TrySyncDeviceInfo(AUTH_SEQ_1, &info), SOFTBUS_OK);
}

/*
 * @tc.name: GET_AUTH_FSM_TEST_001
 * @tc.desc: Verify that GetAuthFsmByAuthSeq and GetAuthFsmByConnId correctly retrieve
 *           authentication FSMs, handling cases where the FSM is not found or is marked as dead.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_AUTH_FSM_TEST_001, TestSize.Level1)
{
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    ASSERT_TRUE(memcpy_s(authFsm->info.udid, UDID_BUF_LEN, UDID_TEST, strlen(UDID_TEST)) == EOK);
    authFsm->authSeq = AUTH_SEQ;
    authFsm->info.connId = CONN_ID;
    authFsm->info.isServer = true;
    authFsm->isDead = true;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_TRUE(GetAuthFsmByAuthSeq(AUTH_SEQ) == nullptr);
    EXPECT_TRUE(GetAuthFsmByConnId(CONN_ID_1, false, false) == nullptr);
    EXPECT_TRUE(GetAuthFsmByConnId(CONN_ID, false, false) == nullptr);
    EXPECT_TRUE(GetAuthFsmByConnId(CONN_ID, true, false) == nullptr);
}

/*
 * @tc.name: AUTH_SESSION_HANDLE_TEST_001
 * @tc.desc: Verify that HandleMsgRecvDevInfoEarly, TryFinishAuthSession,
 *           AuthSessionHandleDeviceNotTrusted, and AuthSessionHandleDeviceDisconnected correctly
 *           handle various authentication session events and states.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_HANDLE_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.deviceInfoData = nullptr;
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    ASSERT_TRUE(memcpy_s(para.data, TMP_DATA_LEN, TMP_IN_DATA, TMP_DATA_LEN) == EOK);
    para.len = TMP_DATA_LEN;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDevInfoEarly(&authFsm, &para));
    authFsm.info.deviceInfoData = reinterpret_cast<uint8_t *>(SoftBusCalloc(TMP_DATA_LEN));
    EXPECT_TRUE(authFsm.info.deviceInfoData != nullptr);
    para.len = 0;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDevInfoEarly(&authFsm, &para));
    EXPECT_NO_FATAL_FAILURE(TryFinishAuthSession(&authFsm));
    authFsm.info.isNodeInfoReceived = true;
    EXPECT_NO_FATAL_FAILURE(TryFinishAuthSession(&authFsm));
    authFsm.info.isCloseAckReceived = true;
    EXPECT_NO_FATAL_FAILURE(TryFinishAuthSession(&authFsm));
    authFsm.info.isAuthFinished = true;
    EXPECT_NO_FATAL_FAILURE(TryFinishAuthSession(&authFsm));
    EXPECT_TRUE(AuthSessionHandleDeviceNotTrusted(INVALID_UDID_TEST) == SOFTBUS_OK);
    EXPECT_TRUE(AuthSessionHandleDeviceNotTrusted(UDID_TEST) == SOFTBUS_OK);
    EXPECT_TRUE(AuthSessionHandleDeviceDisconnected(CONN_ID_1, true) == SOFTBUS_OK);
    EXPECT_TRUE(AuthSessionHandleDeviceDisconnected(CONN_ID, true) == SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(AuthSessionFsmExit());
}

/*
 * @tc.name: HANDLE_CLOSE_ACK_TEST_001
 * @tc.desc: Verify that HandleCloseAckMessage correctly processes close acknowledgment messages,
 *           considering BR state, authentication link type, and UDID information.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_CLOSE_ACK_TEST_001, TestSize.Level1)
{
    AuthSessionInfo info = { 0 };
    info.nodeInfo.feature = 0xF7CA;
    AuthSessionFsmInterfaceMock mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));

    EXPECT_CALL(mock, SoftBusGetBrState())
        .WillRepeatedly(Return(BR_ENABLE));
    int32_t ret = HandleCloseAckMessage(&authFsm, &info);
    EXPECT_NE(ret, SOFTBUS_OK);

    EXPECT_CALL(mock, SoftBusGetBrState())
        .WillRepeatedly(Return(BR_DISABLE));
    ret = HandleCloseAckMessage(&authFsm, &info);
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(UpdateUdidHashIfEmpty(&authFsm, &info));
    info.connInfo.type = AUTH_LINK_TYPE_BLE;
    info.nodeInfo.feature = 0;
    ret = HandleCloseAckMessage(&authFsm, &info);
    EXPECT_NE(ret, SOFTBUS_OK);
    EXPECT_EQ(memcpy_s(info.udid, UDID_BUF_LEN, UDID_TEST, strlen(UDID_TEST)), 0);
    EXPECT_NO_FATAL_FAILURE(UpdateUdidHashIfEmpty(&authFsm, &info));
    info.nodeInfo.feature = 0x1F7CA;
    ret = HandleCloseAckMessage(&authFsm, &info);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: IS_NEED_EXCHANGE_NETWORKID_TEST_001
 * @tc.desc: IsNeedExchangeNetworkId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, IS_NEED_EXCHANGE_NETWORKID_TEST_001, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    uint32_t feature = 0;
    AuthFsm authFsm;
    AuthSessionInfo info;
    MessagePara para;
    int32_t result = 0;
    (void)memset_s(&authFsm, sizeof(authFsm), 0, sizeof(authFsm));
    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    (void)memset_s(&para, sizeof(para), 0, sizeof(para));
    info.localState = AUTH_STATE_START;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_ACK;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_WAIT;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_COMPATIBLE;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_UNKNOW;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceIdNego(&authFsm, &para));
    bool ret = IsNeedExchangeNetworkId(feature, BIT_SUPPORT_EXCHANGE_NETWORKID);
    EXPECT_TRUE(ret == false);
}

/*
 * @tc.name: ADD_CONCURRENT_AUTH_REQUEST_TEST_001
 * @tc.desc: AddConcurrentAuthRequest test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, ADD_CONCURRENT_AUTH_REQUEST_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    uint32_t ret = AddConcurrentAuthRequest(&authFsm);
    EXPECT_TRUE(ret == 0);

    EXPECT_TRUE(strcpy_s(authFsm.info.udidHash, SHA_256_HEX_HASH_LEN, UDID_HASH) == EOK);
    ret = AddConcurrentAuthRequest(&authFsm);
    EXPECT_TRUE(ret != 0);
    EXPECT_NO_FATAL_FAILURE(StopAuthFsm(&authFsm));
    EXPECT_NO_FATAL_FAILURE(SyncNegotiationEnter(nullptr));
}

/*
 * @tc.name: RECOVERY_NORMALIZED_DEVICE_KEY_TEST_001
 * @tc.desc: RecoveryNormalizedDeviceKey test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, RECOVERY_NORMALIZED_DEVICE_KEY_TEST_001, TestSize.Level1)
{
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->info.normalizedKey = nullptr;
    int32_t ret = RecoveryNormalizedDeviceKey(authFsm);
    EXPECT_NE(ret, SOFTBUS_OK);

    authFsm->info.normalizedKey = (SessionKey *)SoftBusCalloc(sizeof(SessionKey));
    if (authFsm->info.normalizedKey == nullptr) {
        SoftBusFree(authFsm);
        return;
    }
    ret = RecoveryNormalizedDeviceKey(authFsm);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);

    EXPECT_TRUE(strcpy_s(authFsm->info.udidHash, SHA_256_HEX_HASH_LEN, UDID_HASH) == EOK);
    ret = RecoveryNormalizedDeviceKey(authFsm);
    EXPECT_TRUE(ret == SOFTBUS_INVALID_PARAM);
    SoftBusFree(authFsm->info.normalizedKey);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: TRY_RECOVERY_KEY_TEST_001
 * @tc.desc: TryRecoveryKey test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, TRY_RECOVERY_KEY_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_SUPPORT;
    int32_t ret = TryRecoveryKey(&authFsm);
    EXPECT_TRUE(ret == SOFTBUS_AUTH_SYNC_DEVID_FAIL);

    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.isSupportFastAuth = true;
    ret = TryRecoveryKey(&authFsm);
    EXPECT_TRUE(ret == SOFTBUS_AUTH_SYNC_DEVID_FAIL);

    authFsm.info.isSupportFastAuth = false;
    ret = TryRecoveryKey(&authFsm);
    EXPECT_TRUE(ret == SOFTBUS_OK);
}

/*
 * @tc.name: PROCESS_CLIENT_AUTH_STATE_TEST_001
 * @tc.desc: ProcessClientAuthState test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROCESS_CLIENT_AUTH_STATE_TEST_001, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.idType = EXCHANGE_FAIL;
    int32_t ret = ProcessClientAuthState(&authFsm);
    EXPECT_TRUE(ret == SOFTBUS_OK);

    authFsm.info.idType = EXCHANGE_TYPE_MAX;
    ret = ProcessClientAuthState(&authFsm);
    EXPECT_TRUE(ret != SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(DeviceAuthStateEnter(nullptr));
    FsmStateMachine fsm;
    (void)memset_s(&fsm, sizeof(FsmStateMachine), 0, sizeof(FsmStateMachine));
    EXPECT_NO_FATAL_FAILURE(DeviceAuthStateEnter(&fsm));
}

/*
 * @tc.name: PROCESS_CLIENT_AUTH_STATE_TEST_002
 * @tc.desc: ProcessClientAuthState test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROCESS_CLIENT_AUTH_STATE_TEST_002, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo *info = &authFsm.info;
    int32_t ret = SOFTBUS_OK;
    info->authVersion = AUTH_VERSION_V2;
    info->idType = EXCHANGE_UDID;
    info->credNegoState = CRED_NEGO_STATE_FINISH;
    info->credTypeInfo = nullptr;

    ret = ProcessClientAuthState(&authFsm);
    EXPECT_EQ(ret, SOFTBUS_PARSE_JSON_ERR);
}

/*
 * @tc.name: DEVICE_AUTH_STATE_ENTER_TEST_001
 * @tc.desc: DeviceAuthStateEnter succ and fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, DEVICE_AUTH_STATE_ENTER_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    // nullptr
    EXPECT_NO_FATAL_FAILURE(DeviceAuthStateEnter(nullptr));
    // succ
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.isSupportFastAuth = false;
    authFsm.info.credId = nullptr;
    authFsm.info.authVersion = AUTH_VERSION_V1;
    EXPECT_NO_FATAL_FAILURE(DeviceAuthStateEnter(&authFsm.fsm));
}

/*
 * @tc.name: GET_CRED_TYPE_BY_CREDID_TEST_001
 * @tc.desc: GetCredTypeByCredId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_CRED_TYPE_BY_CREDID_TEST_001, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    info.authVersion = AUTH_VERSION_INVALID;
    GetCredTypeByCredId(&info);
    EXPECT_EQ(info.credId, nullptr);

    info.authVersion = AUTH_VERSION_V1;
    GetCredTypeByCredId(&info);
    EXPECT_EQ(info.credId, nullptr);

    info.authVersion = AUTH_VERSION_V2;
    GetCredTypeByCredId(&info);
    EXPECT_EQ(info.credId, nullptr);
}

/*
 * @tc.name: DEVICE_AUTH_STATE_PROCESS_TEST_001
 * @tc.desc: DeviceAuthStateProcess test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, DEVICE_AUTH_STATE_PROCESS_TEST_001, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.isDead = false;
    int32_t msgType = FSM_MSG_RECV_DEVICE_ID;
    MessagePara *para1 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para1 != nullptr);
    bool ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para1);
    EXPECT_TRUE(ret == true);

    MessagePara *para2 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para2 != nullptr);
    msgType = FSM_MSG_RECV_AUTH_DATA;
    ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para2);
    EXPECT_TRUE(ret == true);

    MessagePara *para3 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para3 != nullptr);
    msgType = FSM_MSG_SAVE_SESSION_KEY;
    ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para3);
    EXPECT_TRUE(ret == false);

    MessagePara *para4 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para4 != nullptr);
    msgType = FSM_MSG_AUTH_ERROR;
    ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para4);
    EXPECT_TRUE(ret == false);
}

/*
 * @tc.name: DEVICE_AUTH_STATE_PROCESS_TEST_002
 * @tc.desc: DeviceAuthStateProcess test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, DEVICE_AUTH_STATE_PROCESS_TEST_002, TestSize.Level1)
{
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.isDead = false;
    int32_t msgType = FSM_MSG_AUTH_FINISH;
    MessagePara *para1 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para1 != nullptr);
    bool ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para1);
    EXPECT_TRUE(ret == true);

    MessagePara *para2 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para2 != nullptr);
    msgType = FSM_MSG_UNKNOWN;
    ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para2);
    EXPECT_TRUE(ret == true);

    MessagePara *para3 = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para3 != nullptr);
    msgType = FSM_MSG_RECV_DEVICE_INFO;
    ret = DeviceAuthStateProcess(&authFsm.fsm, msgType, para3);
    EXPECT_TRUE(ret == true);
    authFsm.info.isNodeInfoReceived = true;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvCloseAck(&authFsm, para1));
}

/*
 * @tc.name: SYNC_DEV_ID_STATE_PROCESS_TEST_001
 * @tc.desc: SyncDevIdStateProcess test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, SYNC_DEV_ID_STATE_PROCESS_TEST_001, TestSize.Level1)
{
    int32_t ret;
    AuthFsm authFsm;
    AuthSessionFsmInterfaceMock mock;
    MessagePara *para = (MessagePara *)SoftBusCalloc(sizeof(MessagePara));
    ASSERT_NE(para, nullptr);
    authFsm.isDead = false;
    (void)memset_s(&authFsm, sizeof(authFsm), 0, sizeof(authFsm));
    (void)memset_s(para, sizeof(MessagePara), 0, sizeof(MessagePara));
    EXPECT_CALL(mock, PostDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ProcessDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    ret = SyncDevIdStateProcess(&(authFsm.fsm), FSM_MSG_RECV_DEVICE_ID, para);
    EXPECT_TRUE(ret);
    para = (MessagePara *)SoftBusCalloc(sizeof(MessagePara));
    ASSERT_NE(para, nullptr);
    ret = SyncDevIdStateProcess(&(authFsm.fsm), FSM_MSG_DEVICE_POST_DEVICEID, para);
    EXPECT_TRUE(ret);
    para = (MessagePara *)SoftBusCalloc(sizeof(MessagePara));
    ASSERT_NE(para, nullptr);
    ret = SyncDevIdStateProcess(&(authFsm.fsm), FSM_MSG_UNKNOWN, para);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: GET_AUTH_FSM_BY_REQUEST_ID_TEST_001
 * @tc.desc: GetAuthFsmByRequestId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_AUTH_FSM_BY_REQUEST_ID_TEST_001, TestSize.Level1)
{
    uint64_t requestId = TEST_REQUEST_ID;
    AuthFsm *fsm = GetAuthFsmByRequestId(requestId);
    EXPECT_EQ(fsm, nullptr);
}

/*
 * @tc.name: IS_PEER_SUPPORT_NEGO_AUTH_TEST_001
 * @tc.desc: IsPeerSupportNegoAuth test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, IS_PEER_SUPPORT_NEGO_AUTH_TEST_001, TestSize.Level1)
{
    AuthSessionInfo info;
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, GetUdidShortHash)
        .WillOnce(Return(false));
    bool ret = IsPeerSupportNegoAuth(&info);
    EXPECT_TRUE(ret);
    EXPECT_CALL(mock, GetUdidShortHash)
        .WillRepeatedly(Return(true));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    ret = IsPeerSupportNegoAuth(&info);
    EXPECT_TRUE(ret);
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillOnce(Return(true));
    ret = IsPeerSupportNegoAuth(&info);
    EXPECT_TRUE(ret);
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillOnce(Return(false));
    ret = IsPeerSupportNegoAuth(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: GET_FIRST_FSM_TEST_001
 * @tc.desc: GetFirstFsmState test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_FIRST_FSM_TEST_001, TestSize.Level1)
{
    AuthSessionInfo info;
    int64_t authSeq = AUTH_SEQ;
    AuthFsmStateIndex state;
    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    info.isConnectServer = true;
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, GetUdidShortHash)
        .WillRepeatedly(Return(false));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillRepeatedly(Return(true));
    int32_t ret = GetFirstFsmState(&info, authSeq, &state);
    EXPECT_EQ(ret, SOFTBUS_OK);
    info.isConnectServer = false;
    ret = GetFirstFsmState(&info, authSeq, &state);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: AUTH_SESSION_GET_CRED_ID_TEST_001
 * @tc.desc: AuthSessionGetCredId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_CRED_ID_TEST_001, TestSize.Level1)
{
    int64_t authSeq = AUTH_SEQ;
    char *credId = AuthSessionGetCredId(authSeq);
    EXPECT_EQ(credId, nullptr);
}

/*
 * @tc.name: AUTH_SESSION_GET_AUTH_VERSION_TEST_001
 * @tc.desc: AuthSessionGetAuthVersion test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_AUTH_VERSION_TEST_001, TestSize.Level1)
{
    int64_t authSeq = AUTH_SEQ;
    int32_t version = 0;
    int32_t ret = AuthSessionGetAuthVersion(authSeq, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = AuthSessionGetAuthVersion(authSeq, &version);
    EXPECT_EQ(ret, SOFTBUS_AUTH_GET_SESSION_INFO_FAIL);
}

/*
 * @tc.name: AUTH_SESSION_GET_IS_SAME_TEST_001
 * @tc.desc: AuthSessionGetIsSameAccount test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_IS_SAME_TEST_001, TestSize.Level1)
{
    int64_t authSeq = AUTH_SEQ;
    bool ret = AuthSessionGetIsSameAccount(authSeq);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: AUTH_SESSION_HANDLE_AUTH_ERROR_TEST_001
 * @tc.desc: AuthSessionHandleAuthError test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_HANDLE_AUTH_ERROR_TEST_001, TestSize.Level1)
{
    int64_t authSeq = AUTH_SEQ;
    int32_t reason = 0;
    int32_t ret = AuthSessionHandleAuthError(authSeq, reason);
    EXPECT_EQ(ret, SOFTBUS_AUTH_GET_FSM_FAIL);
}

/*
 * @tc.name: POPULATE_DEVICE_TYPE_ID_TEST_001
 * @tc.desc: PopulateDeviceTypeId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, POPULATE_DEVICE_TYPE_ID_TEST_001, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock mock;
    HiChainAuthParam authParam;
    (void)memset_s(&authParam, sizeof(HiChainAuthParam), 0, sizeof(HiChainAuthParam));
    uint32_t requestId = REQUEST_ID_1;
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoByUdidPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, GetAuthRequest)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_NO_FATAL_FAILURE(ClearAuthRequest());
    AuthRequest request;
    (void)memset_s(&request, sizeof(AuthRequest), 0, sizeof(AuthRequest));
    request.authId = REQUEST_ID;
    request.deviceTypeId = REQUEST_TYPE_RECONNECT;
    EXPECT_TRUE(AddAuthRequest(&request) == SOFTBUS_OK);
    requestId = REQUEST_ID;
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
}

/*
 * @tc.name: POPULATE_DEVICE_TYPE_ID_TEST_002
 * @tc.desc: PopulateDeviceTypeId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, POPULATE_DEVICE_TYPE_ID_TEST_002, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock mock;
    HiChainAuthParam authParam;
    (void)memset_s(&authParam, sizeof(HiChainAuthParam), 0, sizeof(HiChainAuthParam));
    uint32_t requestId = REQUEST_ID_1;
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoByUdidPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_NO_FATAL_FAILURE(ClearAuthRequest());
    AuthRequest request;
    (void)memset_s(&request, sizeof(AuthRequest), 0, sizeof(AuthRequest));
    request.authId = REQUEST_ID;
    request.deviceTypeId = TYPE_PC_ID;
    EXPECT_TRUE(AddAuthRequest(&request) == SOFTBUS_OK);
    requestId = REQUEST_ID;
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(DoAll(SetArgPointee<1>(request), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked).Times(0);
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
}

/*
 * @tc.name: POPULATE_DEVICE_TYPE_ID_TEST_003
 * @tc.desc: PopulateDeviceTypeId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, POPULATE_DEVICE_TYPE_ID_TEST_003, TestSize.Level1)
{
    HiChainAuthParam authParam;
    (void)memset_s(&authParam, sizeof(HiChainAuthParam), 0, sizeof(HiChainAuthParam));
    uint32_t requestId = 123;
    AuthRequest request;
    (void)memset_s(&request, sizeof(AuthRequest), 0, sizeof(AuthRequest));
    request.deviceTypeId = 0;
    NodeInfo infoPc;
    infoPc.deviceInfo.deviceTypeId = TYPE_PC_ID;
    NodeInfo infoOther;
    infoOther.deviceInfo.deviceTypeId = 0;
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoByUdidPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(DoAll(SetArgPointee<1>(request), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_NE(authParam.deviceTypeId, TYPE_PC_ID);
    authParam.deviceTypeId = 0;
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(DoAll(SetArgPointee<1>(request), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillOnce(DoAll(SetArgPointee<2>(infoPc), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked).Times(0);
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_EQ(authParam.deviceTypeId, TYPE_PC_ID);
    authParam.deviceTypeId = 0;
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(DoAll(SetArgPointee<1>(request), Return(SOFTBUS_NOT_FIND)));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillOnce(DoAll(SetArgPointee<2>(infoOther), Return(SOFTBUS_OK)));
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_NE(authParam.deviceTypeId, TYPE_PC_ID);
    authParam.deviceTypeId = 0;
    EXPECT_CALL(mock, GetAuthRequest)
        .WillOnce(DoAll(SetArgPointee<1>(request), Return(SOFTBUS_NOT_FIND)));
    EXPECT_CALL(mock, LnnGetRemoteNodeInfoById)
        .WillOnce(DoAll(SetArgPointee<2>(infoOther), Return(SOFTBUS_OK)));
    EXPECT_NO_FATAL_FAILURE(PopulateDeviceTypeId(&authParam, requestId));
    EXPECT_EQ(authParam.deviceTypeId, 0);
}

/*
 * @tc.name: HANDLE_MSG_RECV_DEVICE_ID_001
 * @tc.desc: test HandleMsgRecvDeviceId
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_RECV_DEVICE_ID_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    authFsm.authSeq = AUTH_SEQ_1;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_BLE;
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, ProcessDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, PostDeviceInfoMessage)
        .WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(mock, LnnIsNeedInterceptBroadcast)
        .WillOnce(Return(true))
        .WillOnce(Return(false));

    authFsm.info.isServer = true;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceId(&authFsm, &para));
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceId(&authFsm, &para));
}

/*
 * @tc.name: HANDLE_MSG_RECV_DEVICE_ID_002
 * @tc.desc: test HandleMsgRecvDeviceId client
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_RECV_DEVICE_ID_002, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    authFsm.authSeq = AUTH_SEQ_1;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_BLE;
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, ProcessDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnIsNeedInterceptBroadcast)
        .WillRepeatedly(Return(true));

    authFsm.info.isServer = false;
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.isSupportFastAuth = false;
    authFsm.info.credNegoState = CRED_NEGO_STATE_DECIDE;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceId(&authFsm, &para));
}

/*
 * @tc.name: HANDLE_MSG_RECV_DEVICE_ID_NDGO_001
 * @tc.desc: test HandleMsgRecvDeviceIdNego
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_RECV_DEVICE_ID_NDGO_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    authFsm.authSeq = AUTH_SEQ_1;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_BLE;
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, ProcessDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnIsNeedInterceptBroadcast)
        .WillOnce(Return(true))
        .WillOnce(Return(false));

    authFsm.info.isServer = true;
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceIdNego(&authFsm, &para));
    EXPECT_NO_FATAL_FAILURE(HandleMsgRecvDeviceIdNego(&authFsm, &para));
}

/*
 * @tc.name: DESTROY_AUTH_FSM_TEST_001
 * @tc.desc: test DestroyAuthFsm
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, DESTROY_AUTH_FSM_TEST_001, TestSize.Level1)
{
    AuthFsm *authFsm = static_cast<AuthFsm *>(SoftBusCalloc(sizeof(AuthFsm)));
    ASSERT_TRUE(authFsm != nullptr);
    authFsm->info.normalizedKey = static_cast<SessionKey *>(SoftBusCalloc(sizeof(SessionKey)));
    ASSERT_TRUE(authFsm->info.normalizedKey != nullptr);
    authFsm->info.deviceInfoData = static_cast<uint8_t *>(SoftBusCalloc(TMP_DATA_LEN));
    ASSERT_TRUE(authFsm->info.deviceInfoData != nullptr);
    authFsm->info.credId = static_cast<char *>(SoftBusCalloc(TMP_DATA_LEN));
    ASSERT_TRUE(authFsm->info.credId != nullptr);
    authFsm->info.credTypeInfo = cJSON_CreateArray();
    ASSERT_TRUE(authFsm->info.credTypeInfo != nullptr);
    authFsm->info.externalUserIds = cJSON_CreateArray();
    ASSERT_TRUE(authFsm->info.externalUserIds != nullptr);
    EXPECT_NO_FATAL_FAILURE(DestroyAuthFsm(authFsm));
}

/*
 * @tc.name: GET_AUTH_FSM_BY_CONN_INFO_TEST_001
 * @tc.desc: test GetAuthFsmByConnInfo
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_AUTH_FSM_BY_CONN_INFO_TEST_001, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_BR;
    ASSERT_TRUE(memcpy_s(connInfo.info.brInfo.brMac, BT_MAC_LEN, BR_MAC, strlen(BR_MAC)) == EOK);
    AuthFsm *fsm = GetAuthFsmByConnInfo(&connInfo, false);
    ASSERT_TRUE(fsm == nullptr);
}

/*
 * @tc.name: PROCESS_TIMEOUT_ERROR_CODE_TEST_001
 * @tc.desc: test ProcessTimeoutErrorCode
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROCESS_TIMEOUT_ERROR_CODE_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    int32_t result;
    authFsm.curState = STATE_SYNC_NEGOTIATION;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
    authFsm.curState = STATE_SYNC_DEVICE_ID;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
    authFsm.curState = STATE_DEVICE_AUTH;
    authFsm.info.normalizedType = NORMALIZED_SUPPORT;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
    authFsm.info.isSupportFastAuth = true;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
    authFsm.curState = STATE_SYNC_DEVICE_INFO;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
    authFsm.curState = STATE_NUM_MAX;
    EXPECT_NO_FATAL_FAILURE(ProcessTimeoutErrorCode(&authFsm, &result));
}

/*
 * @tc.name: HANDLE_MSG_POST_DEVICE_ID_TEST_001
 * @tc.desc: test HandleMsgPostDeviceId
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_POST_DEVICE_ID_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, PostDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_NO_FATAL_FAILURE(HandleMsgPostDeviceId(&authFsm, &para));
}

/*
 * @tc.name: SAVE_LAST_AUTH_SEQ_TEST_001
 * @tc.desc: test SaveLastAuthSeq
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, SAVE_LAST_AUTH_SEQ_TEST_001, TestSize.Level1)
{
    uint8_t hash[SHA_256_HASH_LEN] = { 0 };
    ASSERT_TRUE(memcpy_s(hash, SHA_256_HASH_LEN, DEVICE_ID_HASH, DEVICE_ID_HASH_LEN) == EOK);
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    EXPECT_NO_FATAL_FAILURE(SaveLastAuthSeq(hash, AUTH_SEQ));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnSaveRemoteDeviceInfoPacked)
        .WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    EXPECT_NO_FATAL_FAILURE(SaveLastAuthSeq(hash, AUTH_SEQ));
    EXPECT_CALL(mock, LnnSaveRemoteDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(SaveLastAuthSeq(hash, AUTH_SEQ));
}

/*
 * @tc.name: UPDATE_UDID_HASH_IF_EMPTY_TEST_001
 * @tc.desc: test UpdateUdidHashIfEmpty
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, UPDATE_UDID_HASH_IF_EMPTY_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    info.connInfo.type = AUTH_LINK_TYPE_BLE;
    ASSERT_TRUE(memcpy_s(info.udid, UDID_BUF_LEN, UDID_TEST, strlen(UDID_TEST)) == EOK);
    EXPECT_NO_FATAL_FAILURE(UpdateUdidHashIfEmpty(&authFsm, &info));
    info.connInfo.type = AUTH_LINK_TYPE_BLE;
    EXPECT_NO_FATAL_FAILURE(UpdateUdidHashIfEmpty(&authFsm, &info));
}

/*
 * @tc.name: PROCESS_CRED_TYPE_NEGO_UNFINISHED_TEST_001
 * @tc.desc: test ProcessCredNegoUnfinished stop
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROCESS_CRED_TYPE_NEGO_UNFINISHED_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo *info = &authFsm.info;
    int32_t ret = SOFTBUS_OK;
    // support SK
    info->credNegoState = CRED_NEGO_STATE_DECIDE;
    info->normalizedType = NORMALIZED_SUPPORT;
    info->isSupportFastAuth = false;
    EXPECT_FALSE(ProcessCredNegoUnfinished(&authFsm, info, &ret, CRED_NEGO_STATE_DECIDE));
    EXPECT_EQ(ret, SOFTBUS_OK);
    // support fastAuth
    info->credNegoState = CRED_NEGO_STATE_DECIDE;
    info->normalizedType = NORMALIZED_KEY_ERROR;
    info->isSupportFastAuth = true;
    EXPECT_FALSE(ProcessCredNegoUnfinished(&authFsm, info, &ret, CRED_NEGO_STATE_DECIDE));
    EXPECT_EQ(ret, SOFTBUS_OK);
    // not support SK and fastAuth, but not state3
    info->credNegoState = CRED_NEGO_STATE_REPLY;
    info->normalizedType = NORMALIZED_KEY_ERROR;
    info->isSupportFastAuth = false;
    EXPECT_FALSE(ProcessCredNegoUnfinished(&authFsm, info, &ret, CRED_NEGO_STATE_DECIDE));
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: PROCESS_CRED_TYPE_NEGO_UNFINISHED_TEST_002
 * @tc.desc: test ProcessCredNegoUnfinished continue
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, PROCESS_CRED_TYPE_NEGO_UNFINISHED_TEST_002, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo *info = &authFsm.info;
    int32_t ret = SOFTBUS_OK;
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, PostDeviceIdMessage).WillOnce(Return(SOFTBUS_INVALID_PARAM)).WillOnce(Return(SOFTBUS_OK));
    info->credNegoState = CRED_NEGO_STATE_DECIDE;
    info->normalizedType = NORMALIZED_KEY_ERROR;
    info->isSupportFastAuth = false;
    // Post fail
    ret = SOFTBUS_OK;
    EXPECT_TRUE(ProcessCredNegoUnfinished(&authFsm, info, &ret, CRED_NEGO_STATE_DECIDE));
    EXPECT_EQ(ret, SOFTBUS_AUTH_SYNC_DEVID_FAIL);
    // Post Succ
    ret = SOFTBUS_OK;
    EXPECT_TRUE(ProcessCredNegoUnfinished(&authFsm, info, &ret, CRED_NEGO_STATE_DECIDE));
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: LOCAL_AUTH_STATE_PROC_TEST_001
 * @tc.desc: test LocalAuthStateProc
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, LOCAL_AUTH_STATE_PROC_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    info.localState = AUTH_STATE_START;
    int32_t result = 0;
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, PostDeviceIdMessage)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_ACK;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_WAIT;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_COMPATIBLE;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
    info.localState = AUTH_STATE_UNKNOW;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
}

/*
 * @tc.name: LOCAL_AUTH_STATE_PROC_TEST_002
 * @tc.desc: test LocalAuthStateProc ACK
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, LOCAL_AUTH_STATE_PROC_TEST_002, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    int32_t result = 0;
    NiceMock<AuthSessionFsmInterfaceMock> mock;
    EXPECT_CALL(mock, PostDeviceIdMessage).WillRepeatedly(Return(SOFTBUS_OK));
    info.localState = AUTH_STATE_ACK;

    authFsm.info.isSupportFastAuth = false;
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.credNegoState = CRED_NEGO_STATE_REPLY;
    EXPECT_NO_FATAL_FAILURE(LocalAuthStateProc(&authFsm, &info, &result));
}

/*
 * @tc.name: IS_PEER_SUPPORT_NEGO_AUTH_TEST_002
 * @tc.desc: test IsPeerSupportNegoAuth
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, IS_PEER_SUPPORT_NEGO_AUTH_TEST_002, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, GetUdidShortHash)
        .WillRepeatedly(Return(true));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    bool ret = IsPeerSupportNegoAuth(&info);
    EXPECT_TRUE(ret);
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillOnce(Return(true));
    ret = IsPeerSupportNegoAuth(&info);
    EXPECT_TRUE(ret);
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillOnce(Return(false));
    ret = IsPeerSupportNegoAuth(&info);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: GET_FIRST_FSM_TEST_002
 * @tc.desc: GetFirstFsmState test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_FIRST_FSM_TEST_002, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    info.isConnectServer = true;
    int64_t authSeq = AUTH_SEQ;
    AuthFsmStateIndex state;
    int32_t ret = GetFirstFsmState(&info, authSeq, &state);
    EXPECT_EQ(ret, SOFTBUS_OK);

    info.isConnectServer = false;
    AuthSessionFsmInterfaceMock mock;
    EXPECT_CALL(mock, GetUdidShortHash)
        .WillRepeatedly(Return(true));
    EXPECT_CALL(mock, LnnRetrieveDeviceInfoPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, IsSupportFeatureByCapaBit)
        .WillRepeatedly(Return(false));
    ret = GetFirstFsmState(&info, authSeq, &state);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: AUTH_SESSION_GET_CRED_ID_TEST_002
 * @tc.desc: AuthSessionGetCredId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_CRED_ID_TEST_002, TestSize.Level1)
{
    int64_t authSeq = AUTH_SEQ;
    char *res = AuthSessionGetCredId(authSeq);
    EXPECT_EQ(res, nullptr);

    int32_t version = 0;
    int32_t ret = AuthSessionGetAuthVersion(authSeq, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = AuthSessionGetAuthVersion(authSeq, &version);
    EXPECT_EQ(ret, SOFTBUS_AUTH_GET_SESSION_INFO_FAIL);

    bool result = AuthSessionGetIsSameAccount(authSeq);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: HANDLE_MSG_SAVE_SESSION_KEY_TEST_001
 * @tc.desc: HandleMsgSaveSessionKey test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_SAVE_SESSION_KEY_TEST_001, TestSize.Level1)
{
    MessagePara *para = NewMessagePara(TMP_IN_DATA, TMP_DATA_LEN);
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    EXPECT_NO_FATAL_FAILURE(HandleMsgSaveSessionKey(&authFsm, para));
}

/*
 * @tc.name: AUTH_SESSION_GET_USER_ID_TEST_001
 * @tc.desc: AuthSessiongetUserId test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_USER_ID_TEST_001, TestSize.Level1)
{
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    int32_t userId = 0;
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    ListInit(&g_authFsmList);
    ListNodeInsert(&g_authFsmList, &authFsm.node);

    // no peerUserId
    authFsm.info.credTypeInfo = nullptr;
    authFsm.info.peerUserId = 0;
    userId = AuthSessionGetUserId(AUTH_SEQ);
    EXPECT_EQ(userId, 0);

    authFsm.info.credTypeInfo = cJSON_CreateObject();
    if (authFsm.info.credTypeInfo == nullptr ||
        !cJSON_AddNumberToObject(authFsm.info.credTypeInfo, SINK_USERID, TEST_USER_ID)) {
        cJSON_Delete(authFsm.info.credTypeInfo);
        ListInit(&g_authFsmList);
        FAIL() << "create credTypeInfo fail";
    }
    
    // valid peerUserId
    userId = AuthSessionGetUserId(AUTH_SEQ);
    EXPECT_EQ(userId, TEST_USER_ID);

    cJSON_Delete(authFsm.info.credTypeInfo);
    ListInit(&g_authFsmList);
}

/*
 * @tc.name: GET_FIRST_FSM_STATE_TEST_001
 * @tc.desc: Verify GetFirstFsmState checks params, selects first state by connect
 *           side, local state and peer nego support
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, GET_FIRST_FSM_STATE_TEST_001, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock fsmMock;
    EXPECT_CALL(fsmMock, GetUdidShortHash).WillRepeatedly(Return(true));
    EXPECT_CALL(fsmMock, LnnRetrieveDeviceInfoPacked).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(fsmMock, IsSupportFeatureByCapaBit).WillRepeatedly(Return(true));
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    AuthFsmStateIndex state = STATE_SYNC_NEGOTIATION;
    EXPECT_EQ(GetFirstFsmState(nullptr, AUTH_SEQ, &state), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(GetFirstFsmState(&info, AUTH_SEQ, nullptr), SOFTBUS_INVALID_PARAM);
    info.isConnectServer = true;
    EXPECT_EQ(GetFirstFsmState(&info, AUTH_SEQ, &state), SOFTBUS_OK);
    EXPECT_EQ(state, STATE_SYNC_NEGOTIATION);
    info.isConnectServer = false;
    info.localState = AUTH_STATE_ACK;
    EXPECT_EQ(GetFirstFsmState(&info, AUTH_SEQ, &state), SOFTBUS_OK);
    EXPECT_EQ(state, STATE_SYNC_NEGOTIATION);
    info.localState = AUTH_STATE_START;
    EXPECT_EQ(GetFirstFsmState(&info, AUTH_SEQ, &state), SOFTBUS_OK);
    EXPECT_EQ(state, STATE_SYNC_DEVICE_ID);
    EXPECT_CALL(fsmMock, IsSupportFeatureByCapaBit).WillRepeatedly(Return(false));
    info.localState = AUTH_STATE_START;
    EXPECT_EQ(GetFirstFsmState(&info, AUTH_SEQ, &state), SOFTBUS_OK);
    EXPECT_EQ(info.localState, AUTH_STATE_COMPATIBLE);
    EXPECT_EQ(state, STATE_SYNC_DEVICE_ID);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    SetAuthStartTime(&authFsm);
    EXPECT_NE(authFsm.statisticData.startAuthTime, 0U);
}

/*
 * @tc.name: AUTH_SESSION_START_AUTH_TEST_001
 * @tc.desc: Verify AuthSessionStartAuth rejects invalid params and duplicate authSeq
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_START_AUTH_TEST_001, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_WIFI;
    AuthParam authParam;
    (void)memset_s(&authParam, sizeof(AuthParam), 0, sizeof(AuthParam));
    authParam.authSeq = AUTH_SEQ;
    authParam.requestId = REQUEST_ID;
    authParam.connId = CONN_ID;
    authParam.isServer = true;
    DeviceKeyId deviceKeyId;
    (void)memset_s(&deviceKeyId, sizeof(DeviceKeyId), 0, sizeof(DeviceKeyId));
    EXPECT_EQ(AuthSessionStartAuth(&authParam, nullptr, &deviceKeyId), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionStartAuth(nullptr, &connInfo, &deviceKeyId), SOFTBUS_INVALID_PARAM);
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_EQ(AuthSessionStartAuth(&authParam, &connInfo, &deviceKeyId), SOFTBUS_MEM_ERR);
    ListDelete(&authFsm->node);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: SYNC_NEGOTIATION_ENTER_TEST_001
 * @tc.desc: Verify SyncNegotiationEnter handles null fsm, server side and
 *           client post device id fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, SYNC_NEGOTIATION_ENTER_TEST_001, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock fsmMock;
    EXPECT_NO_FATAL_FAILURE(SyncNegotiationEnter(nullptr));
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.isServer = true;
    EXPECT_NO_FATAL_FAILURE(SyncNegotiationEnter(&authFsm.fsm));
    EXPECT_EQ(authFsm.curState, STATE_SYNC_NEGOTIATION);
    authFsm.info.isServer = false;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_CALL(fsmMock, PostDeviceIdMessage).WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(SyncNegotiationEnter(&authFsm.fsm));
    EXPECT_CALL(fsmMock, PostDeviceIdMessage).WillOnce(Return(SOFTBUS_AUTH_SYNC_DEVID_FAIL));
    EXPECT_NO_FATAL_FAILURE(SyncNegotiationEnter(&authFsm.fsm));
    EXPECT_TRUE(authFsm.isDead);
}

/*
 * @tc.name: SYNC_DEVID_STATE_ENTER_TEST_001
 * @tc.desc: Verify SyncDevIdStateEnter handles null fsm, server side, concurrent
 *           request wait and client post device id fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, SYNC_DEVID_STATE_ENTER_TEST_001, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock fsmMock;
    EXPECT_NO_FATAL_FAILURE(SyncDevIdStateEnter(nullptr));
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.isServer = true;
    EXPECT_NO_FATAL_FAILURE(SyncDevIdStateEnter(&authFsm.fsm));
    EXPECT_EQ(authFsm.curState, STATE_SYNC_DEVICE_ID);
    authFsm.info.isServer = false;
    authFsm.info.localState = AUTH_STATE_START;
    (void)strcpy_s(authFsm.info.udidHash, sizeof(authFsm.info.udidHash), UDID_HASH);
    NormalizeRequest request;
    (void)memset_s(&request, sizeof(NormalizeRequest), 0, sizeof(NormalizeRequest));
    request.authSeq = AUTH_SEQ_1;
    (void)strcpy_s(request.udidHash, sizeof(request.udidHash), UDID_HASH);
    EXPECT_TRUE(AddNormalizeRequest(&request) >= 1);
    EXPECT_CALL(fsmMock, PostDeviceIdMessage).Times(0);
    EXPECT_NO_FATAL_FAILURE(SyncDevIdStateEnter(&authFsm.fsm));
    DelAuthNormalizeRequest(AUTH_SEQ_1);
    DelAuthNormalizeRequest(AUTH_SEQ);
    authFsm.info.localState = AUTH_STATE_ACK;
    EXPECT_CALL(fsmMock, PostDeviceIdMessage).WillOnce(Return(SOFTBUS_AUTH_SYNC_DEVID_FAIL));
    EXPECT_NO_FATAL_FAILURE(SyncDevIdStateEnter(&authFsm.fsm));
}

/*
 * @tc.name: AUTH_FSM_DEINIT_CALLBACK_TEST_001
 * @tc.desc: Verify AuthFsmDeinitCallback destroys auth fsm in list
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_FSM_DEINIT_CALLBACK_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(AuthFsmDeinitCallback(nullptr));
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_NO_FATAL_FAILURE(AuthFsmDeinitCallback(&authFsm->fsm));
    EXPECT_TRUE(GetAuthFsmByAuthSeq(AUTH_SEQ) == nullptr);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_ERROR_TEST_001
 * @tc.desc: Verify HandleMsgAuthError completes session and handles device not trusted
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_ERROR_TEST_001, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock fsmMock;
    EXPECT_CALL(fsmMock, GetAuthRequest).WillRepeatedly(Return(SOFTBUS_ERR));
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.isServer = true;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    MessagePara para;
    (void)memset_s(&para, sizeof(MessagePara), 0, sizeof(MessagePara));
    int32_t reason = SOFTBUS_AUTH_HICHAIN_PROCESS_FAIL;
    ASSERT_TRUE(memcpy_s(para.data, sizeof(reason), &reason, sizeof(reason)) == EOK);
    para.len = sizeof(reason);
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthError(&authFsm, &para));
    reason = HICHAIN_RETURN_NOT_TRUSTED;
    ASSERT_TRUE(memcpy_s(para.data, sizeof(reason), &reason, sizeof(reason)) == EOK);
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthError(&authFsm, &para));
    (void)strcpy_s(authFsm.info.udid, UDID_BUF_LEN, UDID_TEST);
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthError(&authFsm, &para));
}

/*
 * @tc.name: HANDLE_COMMON_MSG_TEST_002
 * @tc.desc: Verify HandleCommonMsg handles timeout, stop fsm, device disconnected
 *           and unknown message
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_COMMON_MSG_TEST_002, TestSize.Level1)
{
    AuthSessionFsmInterfaceMock fsmMock;
    EXPECT_CALL(fsmMock, GetAuthRequest).WillRepeatedly(Return(SOFTBUS_ERR));
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.isServer = true;
    authFsm.info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_AUTH_TIMEOUT, nullptr));
    EXPECT_TRUE(authFsm.isDead);
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.curState = STATE_DEVICE_AUTH;
    authFsm.info.normalizedType = NORMALIZED_SUPPORT;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_AUTH_TIMEOUT, nullptr));
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.curState = STATE_SYNC_DEVICE_INFO;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_AUTH_TIMEOUT, nullptr));
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_STOP_AUTH_FSM, nullptr));
    EXPECT_TRUE(authFsm.isDead);
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.isNodeInfoReceived = true;
    authFsm.info.isCloseAckReceived = true;
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    EXPECT_TRUE(authFsm.isDead);
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_DEVICE_DISCONNECTED, nullptr));
    EXPECT_NO_FATAL_FAILURE(HandleCommonMsg(&authFsm, FSM_MSG_UNKNOWN, nullptr));
}

/*
 * @tc.name: POST_MESSAGE_TO_AUTH_FSM_TEST_001
 * @tc.desc: Verify message post api by authSeq rejects invalid data, missing fsm,
 *           connId mismatch and fsm without looper
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, POST_MESSAGE_TO_AUTH_FSM_TEST_001, TestSize.Level1)
{
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    authFsm->info.connId = CONN_ID;
    authFsm->info.isServer = true;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_EQ(AuthSessionProcessDevIdData(AUTH_SEQ, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessAuthData(AUTH_SEQ, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionSaveSessionKey(AUTH_SEQ, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessDevInfoData(AUTH_SEQ, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByAuthSeqAndConnId(CONN_ID, AUTH_SEQ, nullptr, 0),
        SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessCloseAck(CONN_ID, AUTH_SEQ, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessDevIdData(AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessAuthData(AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionSaveSessionKey(AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionHandleAuthFinish(AUTH_SEQ_1, ACL_CAN_WRITE), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionHandleAuthError(AUTH_SEQ_1, 0), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessDevInfoData(AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByAuthSeqAndConnId(CONN_ID, AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessCloseAck(CONN_ID, AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthNotifyRequestVerify(AUTH_SEQ_1), SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionPostAuthData(AUTH_SEQ_1, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_SESSION_INFO_FAIL);
    EXPECT_EQ(AuthSessionProcessDevIdData(AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessAuthData(AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionSaveSessionKey(AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionHandleAuthFinish(AUTH_SEQ, ACL_CAN_WRITE), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionHandleAuthError(AUTH_SEQ, 0), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessDevInfoData(AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByAuthSeqAndConnId(CONN_ID_1, AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessCloseAck(CONN_ID_1, AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByAuthSeqAndConnId(CONN_ID, AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessCloseAck(CONN_ID, AUTH_SEQ, TMP_IN_DATA, TMP_DATA_LEN), SOFTBUS_AUTH_SEND_FAIL);
    ListDelete(&authFsm->node);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: POST_MESSAGE_BY_CONN_ID_TEST_001
 * @tc.desc: Verify message post api by connId rejects invalid data, missing fsm
 *           and fsm without looper
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, POST_MESSAGE_BY_CONN_ID_TEST_001, TestSize.Level1)
{
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    authFsm->info.connId = CONN_ID;
    authFsm->info.isServer = true;
    authFsm->info.isConnectServer = true;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByConnId(CONN_ID, true, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessCloseAckByConnId(CONN_ID, true, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByConnId(CONN_ID_1, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessCloseAckByConnId(CONN_ID_1, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessCancelAuthByConnId(CONN_ID_1, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_GET_FSM_FAIL);
    EXPECT_EQ(AuthSessionProcessDevInfoDataByConnId(CONN_ID, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessCloseAckByConnId(CONN_ID, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_SEND_FAIL);
    EXPECT_EQ(AuthSessionProcessCancelAuthByConnId(CONN_ID, true, TMP_IN_DATA, TMP_DATA_LEN),
        SOFTBUS_AUTH_SEND_FAIL);
    ListDelete(&authFsm->node);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: AUTH_SESSION_GET_UDID_TEST_001
 * @tc.desc: Verify AuthSessionGetUdid rejects invalid param, missing fsm and
 *           small buffer, and copies udid on success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_UDID_TEST_001, TestSize.Level1)
{
    char udid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(AuthSessionGetUdid(AUTH_SEQ, nullptr, UDID_BUF_LEN), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(AuthSessionGetUdid(AUTH_SEQ_1, udid, UDID_BUF_LEN), SOFTBUS_AUTH_GET_SESSION_INFO_FAIL);
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    ASSERT_TRUE(memcpy_s(authFsm->info.udid, UDID_BUF_LEN, UDID_TEST, strlen(UDID_TEST)) == EOK);
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_EQ(AuthSessionGetUdid(AUTH_SEQ, udid, DEVICE_ID_HASH_LEN), SOFTBUS_MEM_ERR);
    EXPECT_EQ(AuthSessionGetUdid(AUTH_SEQ, udid, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_TRUE(strcmp(udid, UDID_TEST) == EOK);
    ListDelete(&authFsm->node);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: AUTH_SESSION_GET_SOURCE_USER_ID_TEST_001
 * @tc.desc: Verify AuthSessionGetSourceUserId returns source user id from cred
 *           type info and default value in other cases
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_GET_SOURCE_USER_ID_TEST_001, TestSize.Level1)
{
    EXPECT_EQ(AuthSessionGetSourceUserId(AUTH_SEQ_1), DEFAULT_USERID);
    AuthFsm *authFsm = (AuthFsm *)SoftBusCalloc(sizeof(AuthFsm));
    ASSERT_TRUE(authFsm != nullptr);
    (void)memset_s(authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm->authSeq = AUTH_SEQ;
    authFsm->info.credNegoState = CRED_NEGO_STATE_COMPATIBLE;
    ListNodeInsert(&g_authFsmList, &authFsm->node);
    EXPECT_EQ(AuthSessionGetSourceUserId(AUTH_SEQ), DEFAULT_USERID);
    authFsm->info.credNegoState = CRED_NEGO_STATE_DECIDE;
    EXPECT_EQ(AuthSessionGetSourceUserId(AUTH_SEQ), DEFAULT_USERID);
    authFsm->info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm->info.credTypeInfo != nullptr);
    ASSERT_TRUE(cJSON_AddNumberToObject(authFsm->info.credTypeInfo, SOURCE_USERID, TEST_USER_ID) != nullptr);
    EXPECT_EQ(AuthSessionGetSourceUserId(AUTH_SEQ), TEST_USER_ID);
    cJSON_Delete(authFsm->info.credTypeInfo);
    authFsm->info.credTypeInfo = nullptr;
    ListDelete(&authFsm->node);
    SoftBusFree(authFsm);
}

/*
 * @tc.name: AUTH_SESSION_SET_RE_SYNC_DEVICE_NAME_TEST_001
 * @tc.desc: Verify AuthSessionSetReSyncDeviceName marks fsms at or after device auth state
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_SET_RE_SYNC_DEVICE_NAME_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(AuthSessionSetReSyncDeviceName());
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.curState = STATE_SYNC_DEVICE_ID;
    ListNodeInsert(&g_authFsmList, &authFsm.node);
    AuthFsm authFsmNext;
    (void)memset_s(&authFsmNext, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsmNext.authSeq = AUTH_SEQ_1;
    authFsmNext.curState = STATE_SYNC_DEVICE_INFO;
    ListNodeInsert(&g_authFsmList, &authFsmNext.node);
    EXPECT_NO_FATAL_FAILURE(AuthSessionSetReSyncDeviceName());
    EXPECT_FALSE(authFsm.info.nodeInfo.isNeedReSyncDeviceName);
    EXPECT_TRUE(authFsmNext.info.nodeInfo.isNeedReSyncDeviceName);
    ListDelete(&authFsm.node);
    ListDelete(&authFsmNext.node);
}

/*
 * @tc.name: ON_PTK_SYNC_CALL_BACK_TEST_001
 * @tc.desc: Verify OnPtkSyncCallBack and OnPtkSyncCallBackLooper handle invalid param
 *           and pre link node not found
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, ON_PTK_SYNC_CALL_BACK_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(OnPtkSyncCallBack(nullptr, SOFTBUS_OK));
    char uuid[UUID_BUF_LEN] = { 0 };
    (void)strcpy_s(uuid, sizeof(uuid), "uuid_test");
    EXPECT_NO_FATAL_FAILURE(OnPtkSyncCallBack(uuid, SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(OnPtkSyncCallBackLooper(nullptr));
    OnPtkSyncCallBackParam *param = (OnPtkSyncCallBackParam *)SoftBusCalloc(sizeof(OnPtkSyncCallBackParam));
    ASSERT_TRUE(param != nullptr);
    (void)memset_s(param, sizeof(OnPtkSyncCallBackParam), 0, sizeof(OnPtkSyncCallBackParam));
    ASSERT_TRUE(memcpy_s(param->uuid, UUID_BUF_LEN, uuid, UUID_BUF_LEN) == EOK);
    param->result = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(OnPtkSyncCallBackLooper(param));
}

/*
 * @tc.name: AUTH_DISCONNECT_SOCKET_TEST_001
 * @tc.desc: Verify AuthDisconnectSocket dispatches by connection type with invalid fd
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_DISCONNECT_SOCKET_TEST_001, TestSize.Level1)
{
    uint64_t invalidFd = 0xFFFFFFFF;
    uint64_t wifiConnId = ((uint64_t)AUTH_LINK_TYPE_WIFI << INT32_BIT_NUM) | invalidFd;
    EXPECT_NO_FATAL_FAILURE(AuthDisconnectSocket(wifiConnId));
    uint64_t usbConnId = ((uint64_t)AUTH_LINK_TYPE_USB << INT32_BIT_NUM) | invalidFd;
    EXPECT_NO_FATAL_FAILURE(AuthDisconnectSocket(usbConnId));
    uint64_t unknownConnId = ((uint64_t)0x99 << INT32_BIT_NUM) | invalidFd;
    EXPECT_NO_FATAL_FAILURE(AuthDisconnectSocket(unknownConnId));
}

/*
 * @tc.name: AUTH_SESSION_HANDLE_DEVICE_DISCONNECTED_TEST_002
 * @tc.desc: Verify AuthSessionHandleDeviceDisconnected updates fd without disconnect
 *           and handles no fsm matched
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, AUTH_SESSION_HANDLE_DEVICE_DISCONNECTED_TEST_002, TestSize.Level1)
{
    uint64_t wifiConnId = ((uint64_t)AUTH_LINK_TYPE_WIFI << INT32_BIT_NUM) | CONN_ID;
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.authSeq = AUTH_SEQ;
    authFsm.info.connId = wifiConnId;
    authFsm.info.isServer = true;
    ListNodeInsert(&g_authFsmList, &authFsm.node);
    EXPECT_EQ(AuthSessionHandleDeviceDisconnected(wifiConnId, false), SOFTBUS_OK);
    EXPECT_EQ(GetFd(authFsm.info.connId), AUTH_INVALID_FD);
    ListDelete(&authFsm.node);
    EXPECT_EQ(AuthSessionHandleDeviceDisconnected(wifiConnId, true), SOFTBUS_OK);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_FINISH_TEST_001
 * @tc.desc: Verify HandleMsgAuthFinish keeps aclState when credNego peerUserId is consistent
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_FINISH_TEST_001, TestSize.Level1)
{
    AclWriteState aclState = ACL_CAN_WRITE;
    MessagePara *para = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.isSupportFastAuth = false;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    authFsm.info.peerUserId = TEST_USER_ID;
    authFsm.info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm.info.credTypeInfo != nullptr);
    ASSERT_TRUE(cJSON_AddNumberToObject(authFsm.info.credTypeInfo, SINK_USERID, TEST_USER_ID));
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_CAN_WRITE);
    EXPECT_EQ(authFsm.info.isAuthFinished, true);
    cJSON_Delete(authFsm.info.credTypeInfo);
    FreeMessagePara(para);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_FINISH_TEST_002
 * @tc.desc: Verify HandleMsgAuthFinish forces aclState to ACL_NOT_WRITE when credNego peerUserId is inconsistent
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_FINISH_TEST_002, TestSize.Level1)
{
    AclWriteState aclState = ACL_CAN_WRITE;
    MessagePara *para = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.isSupportFastAuth = false;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    authFsm.info.peerUserId = TEST_USER_ID;
    authFsm.info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm.info.credTypeInfo != nullptr);
    ASSERT_TRUE(cJSON_AddNumberToObject(authFsm.info.credTypeInfo, SINK_USERID, TEST_USER_ID + 1));
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_NEED_DELAY_CHECK_WITH_CAR);
    cJSON_Delete(authFsm.info.credTypeInfo);
    FreeMessagePara(para);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_FINISH_TEST_003
 * @tc.desc: Verify HandleMsgAuthFinish skips check for CRED_NEGO_STATE_COMPATIBLE
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_FINISH_TEST_003, TestSize.Level1)
{
    AclWriteState aclState = ACL_CAN_WRITE;
    MessagePara *para = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.credNegoState = CRED_NEGO_STATE_COMPATIBLE;
    authFsm.info.peerUserId = TEST_USER_ID;
    authFsm.info.credTypeInfo = nullptr;
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_CAN_WRITE);
    FreeMessagePara(para);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_FINISH_TEST_004
 * @tc.desc: Verify HandleMsgAuthFinish skips check for NORMALIZED_SUPPORT and fastAuth
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_FINISH_TEST_004, TestSize.Level1)
{
    AclWriteState aclState = ACL_CAN_WRITE;
    MessagePara *para = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_SUPPORT;
    authFsm.info.isSupportFastAuth = true;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    authFsm.info.peerUserId = TEST_USER_ID;
    authFsm.info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm.info.credTypeInfo != nullptr);
    ASSERT_TRUE(cJSON_AddNumberToObject(authFsm.info.credTypeInfo, SINK_USERID, TEST_USER_ID + 1));
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_CAN_WRITE);
    cJSON_Delete(authFsm.info.credTypeInfo);
    FreeMessagePara(para);
}

/*
 * @tc.name: HANDLE_MSG_AUTH_FINISH_TEST_005
 * @tc.desc: Verify HandleMsgAuthFinish skips check when peerUserId is invalid or SINK_USERID missing
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthSessionFsmTest, HANDLE_MSG_AUTH_FINISH_TEST_005, TestSize.Level1)
{
    AclWriteState aclState = ACL_CAN_WRITE;
    MessagePara *para = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para != nullptr);
    AuthFsm authFsm;
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    authFsm.info.peerUserId = AUTH_INVALID_USER_ID;
    authFsm.info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm.info.credTypeInfo != nullptr);
    ASSERT_TRUE(cJSON_AddNumberToObject(authFsm.info.credTypeInfo, SINK_USERID, TEST_USER_ID));
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_CAN_WRITE);
    cJSON_Delete(authFsm.info.credTypeInfo);
    FreeMessagePara(para);

    MessagePara *para2 = NewMessagePara((uint8_t *)&aclState, sizeof(AclWriteState));
    ASSERT_TRUE(para2 != nullptr);
    (void)memset_s(&authFsm, sizeof(AuthFsm), 0, sizeof(AuthFsm));
    authFsm.info.normalizedType = NORMALIZED_NOT_SUPPORT;
    authFsm.info.credNegoState = CRED_NEGO_STATE_FINISH;
    authFsm.info.peerUserId = TEST_USER_ID;
    authFsm.info.credTypeInfo = cJSON_CreateObject();
    ASSERT_TRUE(authFsm.info.credTypeInfo != nullptr);
    EXPECT_NO_FATAL_FAILURE(HandleMsgAuthFinish(&authFsm, para2));
    EXPECT_EQ(authFsm.info.nodeInfo.aclState, ACL_CAN_WRITE);
    cJSON_Delete(authFsm.info.credTypeInfo);
    FreeMessagePara(para2);
}

} // namespace OHOS