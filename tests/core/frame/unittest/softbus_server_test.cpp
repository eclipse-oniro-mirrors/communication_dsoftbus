/*
 * Copyright (c) 2024-2026 Huawei Device Co., Ltd.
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

#include "iservice_registry.h"
#include "softbus_common.h"
#include "softbus_error_code.h"
#include "softbus_server.h"
#include "softbus_server_test_mock.h"
#include "system_ability_definition.h"
#include <gtest/gtest.h>
#include "softbus_server.cpp"

using namespace testing;
using namespace testing::ext;

namespace OHOS {

#define TEST_SESSION_NAME_SIZE_MAX 256

static int32_t TestGeneralGetPeerDeviceId(uint32_t handle, char *deviceId, uint32_t length, uint32_t tokenId,
    int32_t pid)
{
    return SOFTBUS_INVALID_PARAM;
}

static int32_t TestGeneralConnect(const GeneralConnectionParam *param, const char *addr)
{
    return SOFTBUS_CONN_GENERAL_CREATE_CLIENT_MAX;
}

static int32_t TestGeneralSend(uint32_t generalHandle, const uint8_t *data, uint32_t dataLen, int32_t pid)
{
    return SOFTBUS_INVALID_PARAM;
}

static void TestGeneralDisconnect(uint32_t generalHandle, int32_t pid) {}

static GeneralConnectionManager *GetTestGeneralConnectionManager()
{
    static GeneralConnectionManager manager = {};
    manager.getPeerDeviceId = TestGeneralGetPeerDeviceId;
    manager.connect = TestGeneralConnect;
    manager.send = TestGeneralSend;
    manager.disconnect = TestGeneralDisconnect;
    return &manager;
}

class SoftbusServerTest : public testing::Test {
public:
    SoftbusServerTest()
    {}
    ~SoftbusServerTest()
    {}
    static void SetUpTestCase()
    {}
    static void TearDownTestCase()
    {}
    void SetUp() override
    {}
    void TearDown() override
    {}
};

static sptr<IRemoteObject> GenerateRemoteObject(void)
{
    auto samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (samgr != nullptr) {
        return samgr->GetSystemAbility(SOFTBUS_SERVER_SA_ID);
    }
    return nullptr;
}

/*
 * @tc.name: SoftbusServerTest001
 * @tc.desc: Verify the SoftbusRegisterService function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest001, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);

    int32_t ret = softBusServer->SoftbusRegisterService("test", nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    sptr<IRemoteObject> obj = GenerateRemoteObject();

    ret = softBusServer->SoftbusRegisterService("test", obj, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = softBusServer->SoftbusRegisterService("test", obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SoftbusServerTest002
 * @tc.desc: Verify the OpenAuthSession function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest002, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);
    ConnectionAddr addr;
    addr.type = CONNECTION_ADDR_MAX;

    int32_t ret = softBusServer->OpenAuthSession("test", nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = softBusServer->OpenAuthSession("test", &addr);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CONNECT_TYPE, ret);
}

/*
 * @tc.name: SoftbusServerTest003
 * @tc.desc: Verify the Dump function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest003, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);
    int32_t fd = -1;
    std::vector<std::u16string> args;

    int32_t ret = softBusServer->Dump(fd, args);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    fd = 0;
    ret = softBusServer->Dump(fd, args);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SoftbusServerTest004
 * @tc.desc: Verify the GetSoftbusSpecObject function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest004, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);
    sptr<IRemoteObject> object = nullptr;
    int32_t ret = softBusServer->GetSoftbusSpecObject(object);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusServerTest005
 * @tc.desc: Verify the GetBusCenterExObj function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest005, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);
    sptr<IRemoteObject> object = nullptr;
    int32_t ret = softBusServer->GetBusCenterExObj(object);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusServerTest006
 * @tc.desc: Verify the EvaluateQos function
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest006, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(nullptr, softBusServer);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;
    char networkId[NETWORK_ID_BUF_LEN] = "test";
    TransDataType dataType = DATA_TYPE_BYTES;

    EXPECT_CALL(softbusServerMock, IsValidStringSafe(_, _))
        .WillRepeatedly(Return(false));
    int32_t ret = softBusServer->EvaluateQos(networkId, dataType, nullptr, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    EXPECT_CALL(softbusServerMock, IsValidStringSafe(_, _))
        .WillRepeatedly(Return(true));
    ret = softBusServer->EvaluateQos(networkId, dataType, nullptr, 0);
    EXPECT_EQ(SOFTBUS_NETWORK_NODE_OFFLINE, ret);
}

/*
 * @tc.name: SoftbusServerTest007
 * @tc.desc: ConvertConnectType api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest007, TestSize.Level1)
{
    int ret = ConvertConnectType(CONNECTION_ADDR_BR);
    EXPECT_EQ(ret, CONNECT_BR);
    ret = ConvertConnectType(CONNECTION_ADDR_BLE);
    EXPECT_EQ(ret, CONNECT_BLE);
    ret = ConvertConnectType(CONNECTION_ADDR_ETH);
    EXPECT_EQ(ret, CONNECT_TCP);
    ret = ConvertConnectType(CONNECTION_ADDR_WLAN);
    EXPECT_EQ(ret, CONNECT_TCP);
    ret = ConvertConnectType(CONNECTION_ADDR_NCM);
    EXPECT_EQ(ret, CONNECT_TCP);
    ret = ConvertConnectType(CONNECTION_ADDR_RAW_BLE_DIRECT);
    EXPECT_EQ(ret, CONNECT_RAW_BLE_DIRECT);
}

/*
 * @tc.name: SoftbusServerTest008
 * @tc.desc: SoftbusRegisterService api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest008, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> obj = GenerateRemoteObject();
    EXPECT_NE(obj, nullptr);

    int32_t ret = softBusServer->SoftbusRegisterService("test008", obj, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->SoftbusRegisterService("test008", obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusServerTest009
 * @tc.desc: OpenAuthSession api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest009, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);

    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;
    EXPECT_CALL(softbusServerMock, IsValidStringSafe(_, _))
        .WillRepeatedly(Return(true));

    ConnectionAddr addr1;
    addr1.type = CONNECTION_ADDR_WLAN;
    int32_t ret = softBusServer->OpenAuthSession("test", &addr1);
    EXPECT_EQ(ret, -1);
    addr1.type = CONNECTION_ADDR_BR;
    ret = softBusServer->OpenAuthSession("test", &addr1);
    EXPECT_EQ(ret, -1);
    addr1.type = CONNECTION_ADDR_BLE;
    ret = softBusServer->OpenAuthSession("test", &addr1);
    EXPECT_EQ(ret, -1);
    addr1.type = CONNECTION_ADDR_ETH;
    ret = softBusServer->OpenAuthSession("test", &addr1);
    EXPECT_EQ(ret, -1);
    addr1.type = CONNECTION_ADDR_RAW_BLE_DIRECT;
    ret = softBusServer->OpenAuthSession("test", &addr1);
    EXPECT_EQ(ret, -1);
}

/*
 * @tc.name: SoftbusServerTest010
 * @tc.desc: adapter func test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest010, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);

    int32_t ret = softBusServer->UnregDataLevelChangeCb(nullptr);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = softBusServer->StopRangeForMsdp(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->SyncTrustedRelationShip(nullptr, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = softBusServer->ProcessInnerEvent(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->PrivilegeCloseChannel(0, 0, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->PrivilegeCloseChannel(0, 0, "test");
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusServerTest011
 * @tc.desc: adapter func test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest011, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);

    int32_t ret = softBusServer->OpenBrProxy(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->CloseBrProxy(0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_SESSION_SERVER_NOINIT);
    ret = softBusServer->SendBrProxyData(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = softBusServer->SetListenerState(0, 0, false);
    EXPECT_EQ(ret, SOFTBUS_TRANS_SESSION_SERVER_NOINIT);
    ret = softBusServer->IsProxyChannelEnabled(0);
    EXPECT_EQ(ret, 1);
}

/*
 * @tc.name: SoftbusServerTest012
 * @tc.desc: ConvertTransType api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest012, TestSize.Level1)
{
    LaneTransType ret;
    TransDataType dataType = DATA_TYPE_MESSAGE;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_MSG);
    dataType = DATA_TYPE_BYTES;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_BYTE);
    dataType = DATA_TYPE_FILE;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_FILE);
    dataType = DATA_TYPE_RAW_STREAM;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_RAW_STREAM);
    dataType = DATA_TYPE_VIDEO_STREAM;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_COMMON_VIDEO);
    dataType = DATA_TYPE_AUDIO_STREAM;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_COMMON_VOICE);
    dataType = DATA_TYPE_SLICE_STREAM;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_RAW_STREAM);
    dataType = DATA_TYPE_RAW_STREAM_ENCRYPED;
    ret = ConvertTransType(dataType);
    EXPECT_EQ(ret, LANE_T_BUTT);
}

/*
 * @tc.name: SoftbusServerTest013
 * @tc.desc: ConnGetPeerDeviceId api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest013, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;

    EXPECT_CALL(softbusServerMock, GetGeneralConnectionManager())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Return(GetTestGeneralConnectionManager()));

    int32_t ret = softBusServer->ConnGetPeerDeviceId(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = softBusServer->ConnGetPeerDeviceId(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SoftbusServerTest014
 * @tc.desc: Connect api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest014, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;

    EXPECT_CALL(softbusServerMock, GetGeneralConnectionManager())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Return(GetTestGeneralConnectionManager()));

    int32_t ret = softBusServer->Connect(nullptr, nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = softBusServer->Connect(nullptr, nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);

    ret = softBusServer->Connect(nullptr, "test", nullptr);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
}

/*
 * @tc.name: SoftbusServerTest015
 * @tc.desc: Disconnect api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest015, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;

    EXPECT_CALL(softbusServerMock, GetGeneralConnectionManager())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Return(GetTestGeneralConnectionManager()));

    int32_t ret = softBusServer->Disconnect(0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = softBusServer->Disconnect(0);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusServerTest016
 * @tc.desc: Send api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest016, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;

    EXPECT_CALL(softbusServerMock, GetGeneralConnectionManager())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Return(GetTestGeneralConnectionManager()));

    int32_t ret = softBusServer->Send(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = softBusServer->Send(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SoftbusServerTest017
 * @tc.desc: Send api test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest017, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;

    EXPECT_CALL(softbusServerMock, GetGeneralConnectionManager())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Return(GetTestGeneralConnectionManager()));

    int32_t ret = softBusServer->ConnGetPeerDeviceId(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = softBusServer->ConnGetPeerDeviceId(0, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest018
 * @tc.desc: OpenSession api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest018, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);

    int32_t ret = softBusServer->OpenSession(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest019
 * @tc.desc: HandleTcpConnect api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest019, TestSize.Level1)
{
    ConnectionAddr addrInfo;
    ConnectOption connOpt;
    memset_s(&addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t ret = HandleTcpConnect(nullptr, &connOpt);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleTcpConnect(&addrInfo, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleTcpConnect(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest020
 * @tc.desc: HandleBleConnect api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest020, TestSize.Level1)
{
    ConnectionAddr addrInfo;
    ConnectOption connOpt;
    ConnectParam param;
    memset_s(&addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    memset_s(&param, sizeof(ConnectParam), 0, sizeof(ConnectParam));
    int32_t ret = HandleBleConnect(nullptr, &connOpt, &param);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBleConnect(&addrInfo, nullptr, &param);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBleConnect(&addrInfo, &connOpt, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBleConnect(nullptr, nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest021
 * @tc.desc: HandleBrConnect api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest021, TestSize.Level1)
{
    ConnectionAddr addrInfo;
    ConnectOption connOpt;
    memset_s(&addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t ret = HandleBrConnect(nullptr, &connOpt);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBrConnect(&addrInfo, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBrConnect(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest022
 * @tc.desc: HandleBleDirectConnect api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest022, TestSize.Level1)
{
    ConnectionAddr addrInfo;
    ConnectOption connOpt;
    memset_s(&addrInfo, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t ret = HandleBleDirectConnect(nullptr, &connOpt);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBleDirectConnect(&addrInfo, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = HandleBleDirectConnect(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: SoftbusServerTest023
 * @tc.desc: NotifyAuthSuccess api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest023, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    int32_t channelId = 0;
    int32_t ret = softBusServer->NotifyAuthSuccess(channelId, CHANNEL_TYPE_UNDEFINED);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_TYPE);
}

/**
 * @tc.name: SoftbusServerTest024
 * @tc.desc: ConvertQosInfo api param is null test.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest024, TestSize.Level1)
{
    QosTV qos;
    uint32_t qosCount = 1;
    QosInfo qosInfo;
    memset_s(&qos, sizeof(QosTV), 0, sizeof(QosTV));
    memset_s(&qosInfo, sizeof(QosInfo), 0, sizeof(QosInfo));
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(nullptr, 0, &qosInfo));
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, 0, &qosInfo));
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, qosCount, &qosInfo));
    qos.qos = QOS_TYPE_MIN_BW;
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, qosCount, &qosInfo));
    qos.qos = QOS_TYPE_MAX_LATENCY;
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, qosCount, &qosInfo));
    qos.qos = QOS_TYPE_MIN_LATENCY;
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, qosCount, &qosInfo));
    qos.qos = QOS_TYPE_BUTT;
    EXPECT_NO_FATAL_FAILURE(ConvertQosInfo(&qos, qosCount, &qosInfo));
}

/**
 * @tc.name: SoftbusServerTest025
 * @tc.desc: Dump api test with args.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest025, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    int32_t fd = 0;
    std::vector<std::u16string> args;
    args.emplace_back(u"testArg");
    EXPECT_NO_FATAL_FAILURE(softBusServer->Dump(fd, args));
}

/**
 * @tc.name: SoftbusServerTest026
 * @tc.desc: SoftbusRegisterService api test with duplicate pkgName.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest026, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> obj = GenerateRemoteObject();
    ASSERT_NE(obj, nullptr);

    int32_t ret = softBusServer->SoftbusRegisterService("test026", obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = softBusServer->SoftbusRegisterService("test026", obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: SoftbusServerTest027
 * @tc.desc: OpenAuthSession api test with ncm addr type.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest027, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);

    NiceMock<SoftbusServerTestInterfaceMock> softbusServerMock;
    EXPECT_CALL(softbusServerMock, IsValidStringSafe(_, _))
        .WillRepeatedly(Return(true));

    ConnectionAddr addr;
    (void)memset_s(&addr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    addr.type = CONNECTION_ADDR_NCM;
    EXPECT_CALL(softbusServerMock, IsValidStringSafe(_, _))
        .WillRepeatedly(Return(false));
    int32_t ret = softBusServer->OpenAuthSession("test", &addr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = ConvertConnectType(CONNECTION_ADDR_MAX);
    EXPECT_EQ(ret, CONNECT_TYPE_MAX);
}

/*
 * @tc.name: SoftbusServerTest028
 * @tc.desc: SoftbusRegisterService api test with reserved pkgname PUSH_SERVICE.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest028, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> obj = GenerateRemoteObject();
    ASSERT_NE(obj, nullptr);

    int32_t ret = softBusServer->SoftbusRegisterService(COMM_PKGNAME_PUSH, obj,
        OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    int32_t callingPid = (int32_t)IPCSkeleton::GetCallingPid();
    EXPECT_TRUE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(COMM_PKGNAME_PUSH, callingPid));

    ret = softBusServer->SoftbusRegisterService("test.push.normal", obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);

    SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(COMM_PKGNAME_PUSH, callingPid);
    SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid("test.push.normal", callingPid);
}

class TestDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    void OnRemoteDied(const wptr<IRemoteObject> &object) override
    {
        (void)object;
    }
};

/*
 * @tc.name: SoftbusServerTest029
 * @tc.desc: PushRegisterHook api test with non push service caller and certified pid dispatch.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest029, TestSize.Level1)
{
#define TEST_PUSH_SERVICE_PID 999999
#define TEST_FAKE_PUSH_PID 888888
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> fakeObj = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(fakeObj, nullptr);
    sptr<IRemoteObject> pushObj = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(pushObj, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);

    int32_t ret = softBusServer->PushRegisterHook();
    EXPECT_EQ(ret, SOFTBUS_TRANS_BR_PROXY_CALLER_RESTRICTED);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), -1);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(COMM_PKGNAME_PUSH, fakeObj,
        deathRecipient, TEST_FAKE_PUSH_PID, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(COMM_PKGNAME_PUSH, pushObj,
        deathRecipient, TEST_PUSH_SERVICE_PID, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftbusClientInfoManager::GetInstance().SetCertifiedPushPid(TEST_PUSH_SERVICE_PID);

    sptr<IRemoteObject> clientObject = SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(
        COMM_PKGNAME_PUSH, SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid());
    EXPECT_EQ(clientObject.GetRefPtr(), pushObj.GetRefPtr());
    EXPECT_NE(clientObject.GetRefPtr(), fakeObj.GetRefPtr());

    ret = softBusServer->PushRegisterHook();
    EXPECT_EQ(ret, SOFTBUS_TRANS_BR_PROXY_CALLER_RESTRICTED);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), TEST_PUSH_SERVICE_PID);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(COMM_PKGNAME_PUSH,
        TEST_FAKE_PUSH_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), TEST_PUSH_SERVICE_PID);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(COMM_PKGNAME_PUSH,
        TEST_PUSH_SERVICE_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), -1);
}

/*
 * @tc.name: SoftbusServerTest030
 * @tc.desc: Certified push pid lifecycle test with death recipient removal.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest030, TestSize.Level1)
{
#define TEST_PUSH_CERTIFIED_PID 777777
#define TEST_PUSH_FAKE_PID 666666
    sptr<IRemoteObject> fakeObj = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(fakeObj, nullptr);
    sptr<IRemoteObject> pushObj = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    ASSERT_NE(pushObj, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(COMM_PKGNAME_PUSH, fakeObj,
        deathRecipient, TEST_PUSH_FAKE_PID, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(COMM_PKGNAME_PUSH, pushObj,
        deathRecipient, TEST_PUSH_CERTIFIED_PID, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftbusClientInfoManager::GetInstance().SetCertifiedPushPid(TEST_PUSH_CERTIFIED_PID);

    std::string pkgName;
    int32_t pid = 0;
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(fakeObj, pkgName, &pid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(pkgName, COMM_PKGNAME_PUSH);
    EXPECT_EQ(pid, TEST_PUSH_FAKE_PID);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), TEST_PUSH_CERTIFIED_PID);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(pushObj, pkgName, &pid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(pid, TEST_PUSH_CERTIFIED_PID);
    EXPECT_EQ(SoftbusClientInfoManager::GetInstance().GetCertifiedPushPid(), -1);
}

/**
 * @tc.name: SoftbusServerTest031
 * @tc.desc: SoftbusRegisterService with the same (pkgName, pid) under a different permission scope must not
 *           suppress the new scope's permission observer.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest031, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> obj = GenerateRemoteObject();
    ASSERT_NE(obj, nullptr);
    const char *pkgName = "test031";
    int32_t callingPid = (int32_t)IPCSkeleton::GetCallingPid();

    int32_t ret = softBusServer->SoftbusRegisterService(pkgName, obj, OHOS_PERMISSION_DISTRIBUTED_DATASYNC);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_TRUE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, callingPid));
    EXPECT_TRUE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, callingPid, OHOS_PERMISSION_DISTRIBUTED_DATASYNC));
    EXPECT_FALSE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, callingPid, OHOS_PERMISSION_ACCESS_BLUETOOTH));

    ret = softBusServer->SoftbusRegisterService(pkgName, obj, OHOS_PERMISSION_ACCESS_BLUETOOTH);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_TRUE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, callingPid, OHOS_PERMISSION_ACCESS_BLUETOOTH));
    EXPECT_TRUE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, callingPid, OHOS_PERMISSION_DISTRIBUTED_DATASYNC));

    SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, callingPid);
    SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, callingPid);
    EXPECT_FALSE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, callingPid));
}

/**
 * @tc.name: SoftbusServerTest032
 * @tc.desc: SoftbusRegisterService with the same permission scope stays idempotent.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusServerTest, SoftbusServerTest032, TestSize.Level1)
{
    sptr<OHOS::SoftBusServer> softBusServer = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    EXPECT_NE(softBusServer, nullptr);
    sptr<IRemoteObject> obj = GenerateRemoteObject();
    ASSERT_NE(obj, nullptr);
    const char *pkgName = "test032";
    int32_t callingPid = (int32_t)IPCSkeleton::GetCallingPid();

    int32_t ret = softBusServer->SoftbusRegisterService(pkgName, obj, OHOS_PERMISSION_ACCESS_BLUETOOTH);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = softBusServer->SoftbusRegisterService(pkgName, obj, OHOS_PERMISSION_ACCESS_BLUETOOTH);
    EXPECT_EQ(ret, SOFTBUS_OK);

    SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, callingPid);
    EXPECT_FALSE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, callingPid));
    EXPECT_FALSE(SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, callingPid, OHOS_PERMISSION_ACCESS_BLUETOOTH));
}
}
