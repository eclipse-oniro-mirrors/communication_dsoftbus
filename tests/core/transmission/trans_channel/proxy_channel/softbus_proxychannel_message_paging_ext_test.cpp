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

#include <gtest/gtest.h>
#include <securec.h>

#include "gmock/gmock.h"
#include "message_handler.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"
#include "softbus_json_utils.h"
#include "softbus_proxychannel_common.h"
#include "softbus_proxychannel_message.h"
#include "softbus_proxychannel_message.c"
#include "softbus_proxychannel_message_paging_test_mock.h"

using namespace testing;
using namespace testing::ext;

#define TEST_LEN 10
#define DATA_LEN 5
#define TEST_CHANNEL_ID 1058
#ifdef DSOFTBUS_FEATURE_PROXY_CHANNEL
static const char *TEST_DATA = "TEST_";
#endif

namespace OHOS {

class SoftbusProxyChannelMessagePagingExtTest : public testing::Test {
public:
    SoftbusProxyChannelMessagePagingExtTest()
    {}
    ~SoftbusProxyChannelMessagePagingExtTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void SoftbusProxyChannelMessagePagingExtTest::SetUpTestCase(void)
{
}

void SoftbusProxyChannelMessagePagingExtTest::TearDownTestCase(void)
{
}

#ifdef DSOFTBUS_FEATURE_PROXY_CHANNEL
/*
 * @tc.name: SelectAuthTypeTest001
 * @tc.desc: test SelectAuthType with all supported connection types
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, SelectAuthTypeTest001, TestSize.Level1)
{
    const char *ip = "192.168.1.1";
    const char *brMac = "11:22:33:44:55:66";
    const char *bleMac = "66:55:44:33:22:11";
    const char *sleMac = "AA:BB:CC:DD:EE:FF";
    const char *networkId = "testNetworkId";
    AuthConnInfo connInfo;
    ConnectionInfo info;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));

    info.type = CONNECT_TCP;
    ASSERT_EQ(EOK, strcpy_s(info.socketInfo.addr, IP_LEN, ip));
    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_WIFI, connInfo.type);
    EXPECT_STREQ(ip, connInfo.info.ipInfo.ip);

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BR;
    ASSERT_EQ(EOK, strcpy_s(info.brInfo.brMac, BT_MAC_LEN, brMac));
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_BR, connInfo.type);
    EXPECT_STREQ(brMac, connInfo.info.brInfo.brMac);

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BLE;
    ASSERT_EQ(EOK, strcpy_s(info.bleInfo.bleMac, BT_MAC_LEN, bleMac));
    info.bleInfo.protocol = (BleProtocolType)1;
    info.bleInfo.psm = 1;
    (void)memset_s(info.bleInfo.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_BLE, connInfo.type);
    EXPECT_STREQ(bleMac, connInfo.info.bleInfo.bleMac);
    EXPECT_EQ((int32_t)info.bleInfo.protocol, (int32_t)connInfo.info.bleInfo.protocol);
    EXPECT_EQ((int32_t)info.bleInfo.psm, connInfo.info.bleInfo.psm);
    EXPECT_EQ(0, memcmp(info.bleInfo.deviceIdHash, connInfo.info.bleInfo.deviceIdHash, UDID_HASH_LEN));

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_SLE;
    ASSERT_EQ(EOK, strcpy_s(info.sleInfo.address, BT_MAC_LEN, sleMac));
    ASSERT_EQ(EOK, strcpy_s(info.sleInfo.networkId, NETWORK_ID_BUF_LEN, networkId));
    info.sleInfo.protocol = (SleProtocolType)1;
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_SLE, connInfo.type);
    EXPECT_STREQ(sleMac, connInfo.info.sleInfo.sleMac);
    EXPECT_STREQ(networkId, connInfo.info.sleInfo.networkId);
    EXPECT_EQ((int32_t)info.sleInfo.protocol, (int32_t)connInfo.info.sleInfo.protocol);
}

/*
 * @tc.name: SelectAuthTypeTest002
 * @tc.desc: test SelectAuthType with string copy failure and unexpected connection type
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, SelectAuthTypeTest002, TestSize.Level1)
{
    AuthConnInfo connInfo;
    ConnectionInfo info;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));

    info.type = CONNECT_TCP;
    (void)memset_s(info.socketInfo.addr, IP_LEN, 'A', IP_LEN);
    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BR;
    (void)memset_s(info.brInfo.brMac, BT_MAC_LEN, 'A', BT_MAC_LEN);
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BLE;
    (void)memset_s(info.bleInfo.bleMac, BT_MAC_LEN, 'A', BT_MAC_LEN);
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);

    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_TYPE_MAX;
    ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_TRANS_UNEXPECTED_CONN_TYPE, ret);
}

/*
 * @tc.name: TransProxyPackHandshakeMsgEncodeFailTest001
 * @tc.desc: test TransProxyPackHandshakeMsg with base64 encode failure and success for normal app type
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeMsgEncodeFailTest001, TestSize.Level1)
{
    ProxyChannelInfo *info = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.appType = APP_TYPE_NORMAL;
    ASSERT_EQ(EOK, strcpy_s(info->identity, sizeof(info->identity), "12345678"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.deviceId, sizeof(info->appInfo.myData.deviceId), "testDeviceId"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.sessionName,
        sizeof(info->appInfo.myData.sessionName), "testSessionName"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.peerData.sessionName,
        sizeof(info->appInfo.peerData.sessionName), "testPeerSession"));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    char *buf = TransProxyPackHandshakeMsg(info);
    EXPECT_EQ(nullptr, buf);

    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_OK));
    buf = TransProxyPackHandshakeMsg(info);
    EXPECT_NE(nullptr, buf);
    cJSON_free(buf);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyPackHandshakeInnerEncodeFailTest001
 * @tc.desc: test TransProxyPackHandshakeMsg with base64 encode failure and success for inner app type
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeInnerEncodeFailTest001, TestSize.Level1)
{
    ProxyChannelInfo *info = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.appType = APP_TYPE_INNER;
    ASSERT_EQ(EOK, strcpy_s(info->identity, sizeof(info->identity), "12345678"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.deviceId, sizeof(info->appInfo.myData.deviceId), "testDeviceId"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.sessionName,
        sizeof(info->appInfo.myData.sessionName), "testSessionName"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.peerData.sessionName,
        sizeof(info->appInfo.peerData.sessionName), "testPeerSession"));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    char *buf = TransProxyPackHandshakeMsg(info);
    EXPECT_EQ(nullptr, buf);

    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_OK));
    buf = TransProxyPackHandshakeMsg(info);
    EXPECT_NE(nullptr, buf);
    cJSON_free(buf);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyPackExternalDeviceHandshakeMsgTest001
 * @tc.desc: test TransProxyPackExternalDeviceHandshakeMsg with invalid param and encode failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackExternalDeviceHandshakeMsgTest001, TestSize.Level1)
{
    char *buf = TransProxyPackExternalDeviceHandshakeMsg(nullptr);
    EXPECT_EQ(nullptr, buf);

    ProxyChannelInfo *info = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    buf = TransProxyPackExternalDeviceHandshakeMsg(info);
    EXPECT_EQ(nullptr, buf);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyPackExternalDeviceHandshakeMsgTest002
 * @tc.desc: test TransProxyPackExternalDeviceHandshakeMsg success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackExternalDeviceHandshakeMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo *info = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.appType = APP_TYPE_NORMAL;
    ASSERT_EQ(EOK, strcpy_s(info->identity, sizeof(info->identity), "12345678"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.deviceId, sizeof(info->appInfo.myData.deviceId), "testDeviceId"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.sessionName,
        sizeof(info->appInfo.myData.sessionName), "testSessionName"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.peerData.sessionName,
        sizeof(info->appInfo.peerData.sessionName), "testPeerSession"));
    ASSERT_EQ(EOK, strcpy_s(info->appInfo.myData.pkgName, sizeof(info->appInfo.myData.pkgName), "testPkgName"));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Encode).WillOnce(Return(SOFTBUS_OK));
    char *buf = TransProxyPackExternalDeviceHandshakeMsg(info);
    ASSERT_TRUE(buf != nullptr);
    cJSON *parsed = cJSON_Parse(buf);
    ASSERT_TRUE(parsed != nullptr);
    EXPECT_TRUE(cJSON_GetObjectItem(parsed, JSON_KEY_TYPE) != nullptr);
    EXPECT_TRUE(cJSON_GetObjectItem(parsed, JSON_KEY_IDENTITY) != nullptr);
    EXPECT_TRUE(cJSON_GetObjectItem(parsed, JSON_KEY_SESSION_KEY) != nullptr);
    cJSON_Delete(parsed);
    cJSON_free(buf);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeMsgTest001
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeMsg with invalid param and parse failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeMsgTest001, TestSize.Level1)
{
    const char *msg = "testMsg";
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransProxyUnpackExternalDeviceHandshakeMsg(nullptr, &chan, strlen(msg)));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransProxyUnpackExternalDeviceHandshakeMsg(msg, nullptr, strlen(msg)));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(nullptr));
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, TransProxyUnpackExternalDeviceHandshakeMsg(msg, &chan, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeMsgTest002
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeMsg with get json object failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeMsgTest002, TestSize.Level1)
{
    const char *msg = "testMsg";
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddStringToJsonObject(root, JSON_KEY_IDENTITY, "12345678");
    EXPECT_TRUE(ret);

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, TransProxyUnpackExternalDeviceHandshakeMsg(msg, &chan, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeMsgTest003
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeMsg with session key decode failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeMsgTest003, TestSize.Level1)
{
    const char *msg = "testMsg";
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    ret = ret && AddStringToJsonObject(root, JSON_KEY_IDENTITY, "12345678");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSessionName");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testPeerSession");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_SESSION_KEY, "dGVzdA==");
    EXPECT_TRUE(ret);

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, TransProxyUnpackExternalDeviceHandshakeMsg(msg, &chan, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeMsgTest004
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeMsg success without session key
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeMsgTest004, TestSize.Level1)
{
    const char *msg = "testMsg";
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    ret = ret && AddStringToJsonObject(root, JSON_KEY_IDENTITY, "12345678");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSessionName");
    ret = ret && AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testPeerSession");
    EXPECT_TRUE(ret);

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    EXPECT_EQ(SOFTBUS_OK, TransProxyUnpackExternalDeviceHandshakeMsg(msg, &chan, strlen(msg)));
    EXPECT_EQ(APP_TYPE_NORMAL, chan.appInfo.appType);
    EXPECT_STREQ("12345678", chan.identity);
    EXPECT_STREQ("testDeviceId", chan.appInfo.peerData.deviceId);
    EXPECT_STREQ("testSessionName", chan.appInfo.peerData.sessionName);
    EXPECT_STREQ("testPeerSession", chan.appInfo.myData.sessionName);
    EXPECT_EQ(BUSINESS_TYPE_NOT_CARE, chan.appInfo.businessType);
}

/*
 * @tc.name: TransProxyPackExternalDeviceHandshakeAckMsgTest001
 * @tc.desc: test TransProxyPackExternalDeviceHandshakeAckMsg with invalid param and different dataConfig
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackExternalDeviceHandshakeAckMsgTest001, TestSize.Level1)
{
    char *buf = TransProxyPackExternalDeviceHandshakeAckMsg(nullptr);
    EXPECT_EQ(nullptr, buf);

    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ASSERT_EQ(EOK, strcpy_s(chan.identity, sizeof(chan.identity), "12345678"));
    ASSERT_EQ(EOK, strcpy_s(chan.appInfo.myData.deviceId, sizeof(chan.appInfo.myData.deviceId), "testDeviceId"));
    ASSERT_EQ(EOK, strcpy_s(chan.appInfo.myData.pkgName, sizeof(chan.appInfo.myData.pkgName), "testPkgName"));
    ASSERT_EQ(EOK, strcpy_s(chan.appInfo.myData.sessionName,
        sizeof(chan.appInfo.myData.sessionName), "testSessionName"));
    ASSERT_EQ(EOK, strcpy_s(chan.appInfo.peerData.sessionName,
        sizeof(chan.appInfo.peerData.sessionName), "testPeerSession"));

    chan.appInfo.myData.dataConfig = 0;
    buf = TransProxyPackExternalDeviceHandshakeAckMsg(&chan);
    ASSERT_TRUE(buf != nullptr);
    cJSON *parsed = cJSON_Parse(buf);
    ASSERT_TRUE(parsed != nullptr);
    EXPECT_TRUE(cJSON_GetObjectItem(parsed, JSON_KEY_MTU_SIZE) == nullptr);
    cJSON_Delete(parsed);
    cJSON_free(buf);

    chan.appInfo.myData.dataConfig = 1;
    buf = TransProxyPackExternalDeviceHandshakeAckMsg(&chan);
    ASSERT_TRUE(buf != nullptr);
    parsed = cJSON_Parse(buf);
    ASSERT_TRUE(parsed != nullptr);
    EXPECT_TRUE(cJSON_GetObjectItem(parsed, JSON_KEY_MTU_SIZE) != nullptr);
    cJSON_Delete(parsed);
    cJSON_free(buf);
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeAckMsgTest001
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeAckMsg with invalid param and parse failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeAckMsgTest001, TestSize.Level1)
{
    const char *msg = "testMsg";
    ProxyChannelInfo chanInfo;
    (void)memset_s(&chanInfo, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransProxyUnpackExternalDeviceHandshakeAckMsg(nullptr, &chanInfo, strlen(msg)));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransProxyUnpackExternalDeviceHandshakeAckMsg(msg, nullptr, strlen(msg)));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(nullptr));
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, TransProxyUnpackExternalDeviceHandshakeAckMsg(msg, &chanInfo, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnpackExternalDeviceHandshakeAckMsgTest002
 * @tc.desc: test TransProxyUnpackExternalDeviceHandshakeAckMsg with missing identity and app type failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackExternalDeviceHandshakeAckMsgTest002, TestSize.Level1)
{
    const char *msg = "testMsg";
    ProxyChannelInfo chanInfo;
    (void)memset_s(&chanInfo, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    chanInfo.myId = TEST_CHANNEL_ID;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    EXPECT_TRUE(ret);
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, TransProxyUnpackExternalDeviceHandshakeAckMsg(msg, &chanInfo, strlen(msg)));

    cJSON *rootValid = cJSON_CreateObject();
    ASSERT_TRUE(rootValid != nullptr);
    ret = AddStringToJsonObject(rootValid, JSON_KEY_IDENTITY, "12345678");
    ret = ret && AddStringToJsonObject(rootValid, JSON_KEY_DEVICE_ID, "testDeviceId");
    EXPECT_TRUE(ret);
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(rootValid));
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE,
        TransProxyUnpackExternalDeviceHandshakeAckMsg(msg, &chanInfo, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnPackRestErrMsgTest001
 * @tc.desc: test TransProxyUnPackRestErrMsg with invalid param and parse failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnPackRestErrMsgTest001, TestSize.Level1)
{
    const char *msg = "errMsg";
    int32_t errCode = 0;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, TransProxyUnPackRestErrMsg(msg, nullptr, strlen(msg)));

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(nullptr));
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, TransProxyUnPackRestErrMsg(msg, &errCode, strlen(msg)));
}

/*
 * @tc.name: TransProxyUnPackRestErrMsgTest002
 * @tc.desc: test TransProxyUnPackRestErrMsg with different errCode keys
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnPackRestErrMsgTest002, TestSize.Level1)
{
    const char *msg = "errMsg";
    int32_t errCode = 0;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddNumberToJsonObject(root, ERR_CODE, TEST_NUMBER_ONE);
    EXPECT_TRUE(ret);
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_EQ(SOFTBUS_OK, TransProxyUnPackRestErrMsg(msg, &errCode, strlen(msg)));
    EXPECT_EQ(TEST_NUMBER_ONE, errCode);

    cJSON *rootErrorCode = cJSON_CreateObject();
    ASSERT_TRUE(rootErrorCode != nullptr);
    ret = AddNumberToJsonObject(rootErrorCode, "ERROR_CODE", TEST_NUMBER_TWO);
    EXPECT_TRUE(ret);
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(rootErrorCode));
    EXPECT_EQ(SOFTBUS_OK, TransProxyUnPackRestErrMsg(msg, &errCode, strlen(msg)));
    EXPECT_EQ(TEST_NUMBER_TWO, errCode);

    cJSON *rootEmpty = cJSON_CreateObject();
    ASSERT_TRUE(rootEmpty != nullptr);
    ret = AddNumberToJsonObject(rootEmpty, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    EXPECT_TRUE(ret);
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(rootEmpty));
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, TransProxyUnPackRestErrMsg(msg, &errCode, strlen(msg)));
}

/*
 * @tc.name: PackEncryptedExternalMessageTest001
 * @tc.desc: test PackEncryptedExternalMessage with invalid params
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, PackEncryptedExternalMessageTest001, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    uint8_t inData[4] = { 0 };
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = inData;
    dataInfo.inLen = sizeof(inData);
    AuthHandle authHandle;
    (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    authHandle.authId = 1000000; // nonexistent authId

    EXPECT_EQ(SOFTBUS_INVALID_PARAM, PackEncryptedExternalMessage(nullptr, authHandle, &dataInfo));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, PackEncryptedExternalMessage(&msg, authHandle, nullptr));

    ProxyDataInfo nullDataInfo;
    (void)memset_s(&nullDataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    nullDataInfo.inLen = sizeof(inData);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, PackEncryptedExternalMessage(&msg, authHandle, &nullDataInfo));

    ProxyDataInfo zeroLenInfo;
    (void)memset_s(&zeroLenInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    zeroLenInfo.inData = inData;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, PackEncryptedExternalMessage(&msg, authHandle, &zeroLenInfo));

    AuthHandle invalidHandle;
    (void)memset_s(&invalidHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    invalidHandle.authId = AUTH_INVALID_ID;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, PackEncryptedExternalMessage(&msg, invalidHandle, &dataInfo));
}

/*
 * @tc.name: PackEncryptedExternalMessageTest002
 * @tc.desc: test PackEncryptedExternalMessage with encrypt failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, PackEncryptedExternalMessageTest002, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    uint8_t inData[4] = { 1, 2, 3, 4 };
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = inData;
    dataInfo.inLen = sizeof(inData);
    AuthHandle authHandle;
    (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    authHandle.authId = 1000000; // nonexistent authId

    int32_t ret = PackEncryptedExternalMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
    EXPECT_EQ(nullptr, dataInfo.outData);
}

/*
 * @tc.name: PackPlaintextExternalMessageTest001
 * @tc.desc: test PackPlaintextExternalMessage success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, PackPlaintextExternalMessageTest001, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    msg.myId = TEST_CHANNEL_ID;
    msg.peerId = TEST_CHANNEL_ID;
    uint8_t inData[4] = { 1, 2, 3, 4 };
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = inData;
    dataInfo.inLen = sizeof(inData);

    int32_t ret = PackPlaintextExternalMessage(&msg, &dataInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(dataInfo.outData != nullptr);
    EXPECT_TRUE(dataInfo.outLen > PROXY_CHANNEL_EXTERNAL_HEAD_LEN);
    SoftBusFree(dataInfo.outData);
}

/*
 * @tc.name: TransPagingPackMessageTest002
 * @tc.desc: test TransPagingPackMessage success with and without hash
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingPackMessageTest002, TestSize.Level1)
{
    PagingProxyMessage msg;
    (void)memset_s(&msg, sizeof(PagingProxyMessage), 0, sizeof(PagingProxyMessage));
    msg.msgHead.channelId = TEST_CHANNEL_ID;
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    uint8_t inData[4] = { 1, 2, 3, 4 };

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusEncryptData).WillRepeatedly(Return(SOFTBUS_OK));

    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = inData;
    dataInfo.inLen = sizeof(inData);
    int32_t ret = TransPagingPackMessage(&msg, &dataInfo, &chan, true);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(dataInfo.outData != nullptr);
    SoftBusFree(dataInfo.outData);

    ProxyDataInfo dataInfoNoHash;
    (void)memset_s(&dataInfoNoHash, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfoNoHash.inData = inData;
    dataInfoNoHash.inLen = sizeof(inData);
    ret = TransPagingPackMessage(&msg, &dataInfoNoHash, &chan, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(dataInfoNoHash.outData != nullptr);
    SoftBusFree(dataInfoNoHash.outData);
}

/*
 * @tc.name: TransPagingPackMessageTest003
 * @tc.desc: test TransPagingPackMessage with encrypt failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingPackMessageTest003, TestSize.Level1)
{
    PagingProxyMessage msg;
    (void)memset_s(&msg, sizeof(PagingProxyMessage), 0, sizeof(PagingProxyMessage));
    msg.msgHead.channelId = TEST_CHANNEL_ID;
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    uint8_t inData[4] = { 1, 2, 3, 4 };
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = inData;
    dataInfo.inLen = sizeof(inData);

    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusEncryptData).WillOnce(Return(SOFTBUS_ENCRYPT_ERR));
    int32_t ret = TransPagingPackMessage(&msg, &dataInfo, &chan, true);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
    EXPECT_EQ(nullptr, dataInfo.outData);
}

/*
 * @tc.name: TransPagingProcessResetMsgTest001
 * @tc.desc: test TransPagingProcessResetMsg with unpack failure and get appInfo failure
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingProcessResetMsgTest001, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.connId = 99;
    msg.data = data;
    msg.dataLen = strlen(data);

    {
        NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
        EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(nullptr));
        TransPagingProcessResetMsg(&msg);
    }

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, 40000); // int16 overflow
    EXPECT_TRUE(ret);
    {
        NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
        EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
        TransPagingProcessResetMsg(&msg);
        cJSON_Delete(root);
    }

    cJSON *rootValid = cJSON_CreateObject();
    ASSERT_TRUE(rootValid != nullptr);
    ret = AddNumberToJsonObject(rootValid, JSON_KEY_PAGING_SINK_CHANNEL_ID, TEST_CHANNEL_ID);
    EXPECT_TRUE(ret);
    {
        NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
        EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(rootValid));
        EXPECT_CALL(ProxyPagingMock, TransProxyGetAppInfoById).WillOnce(Return(SOFTBUS_INVALID_PARAM));
        TransPagingProcessResetMsg(&msg);
    }
}

/*
 * @tc.name: TransPagingProcessResetMsgTest002
 * @tc.desc: test TransPagingProcessResetMsg process success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingProcessResetMsgTest002, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.connId = 99;
    msg.data = data;
    msg.dataLen = strlen(data);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    bool ret = AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, TEST_CHANNEL_ID);
    EXPECT_TRUE(ret);
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, TransProxyGetAppInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, TransPagingResetChan).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, OnProxyChannelClosed).Times(1);
    TransPagingProcessResetMsg(&msg);
}

/**@
 * @tc.name: TransProxyParseMessageHeadTest001
 * @tc.desc: TransProxyParseMessageHead len check and happy path.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyParseMessageHeadTest001, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[PROXY_CHANNEL_HEAD_LEN + 1] = { 0 };
    data[0] = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    data[1] = 0;

    int32_t ret = TransProxyParseMessageHead(data, PROXY_CHANNEL_HEAD_LEN - 1, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyParseMessageHead(data, sizeof(data), &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
    // 产品实现不解析 type 字段（type 由 TransParseMessageHeadType 单独解析），校验实际解析的 cipher
    EXPECT_EQ(0, msg.msgHead.cipher);
    EXPECT_EQ((int64_t)AUTH_INVALID_ID, msg.authHandle.authId);
    EXPECT_EQ(data + sizeof(ProxyMessageHead), msg.data);
    EXPECT_EQ((int32_t)(sizeof(data) - sizeof(ProxyMessageHead)), msg.dataLen);
}

/**@
 * @tc.name: TransProxyGetJsonObjectTest001
 * @tc.desc: TransProxyGetJsonObject fails when required json items are missing.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyGetJsonObjectTest001, TestSize.Level1)
{
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);

    int32_t ret = TransProxyGetJsonObject(root, chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(root);
    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyGetJsonObjectTest002
 * @tc.desc: TransProxyGetJsonObject success with complete json items.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyGetJsonObjectTest002, TestSize.Level1)
{
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);

    AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_AUTH);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testDstBusName");

    int32_t ret = TransProxyGetJsonObject(root, chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(APP_TYPE_AUTH, chan->appInfo.appType);
    EXPECT_STREQ("testIdentity", chan->identity);
    EXPECT_STREQ("testSrcBusName", chan->appInfo.peerData.sessionName);
    EXPECT_STREQ("testDstBusName", chan->appInfo.myData.sessionName);

    cJSON_Delete(root);
    SoftBusFree(chan);
}

/**@
 * @tc.name: GetAuthIdByHandshakeMsgTest001
 * @tc.desc: GetAuthIdByHandshakeMsg fails when connection info is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, GetAuthIdByHandshakeMsgTest001, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    int32_t ret = GetAuthIdByHandshakeMsg(TEST_CHANNEL_ID, ENCRYPTED, &authHandle, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = GetAuthIdByHandshakeMsg(TEST_CHANNEL_ID, ENCRYPTED | USE_BLE_CIPHER, &authHandle, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/**@
 * @tc.name: TransProxyParseMessageTest001
 * @tc.desc: TransProxyParseMessage fails when data length is too short.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyParseMessageTest001, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    AuthHandle auth = { .authId = AUTH_INVALID_ID };
    char data[PROXY_CHANNEL_HEAD_LEN] = { 0 };
    int32_t ret = TransProxyParseMessage(data, PROXY_CHANNEL_HEAD_LEN, &msg, &auth, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**@
 * @tc.name: TransProxyParseMessageTest002
 * @tc.desc: TransProxyParseMessage success without decrypt.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyParseMessageTest002, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    AuthHandle auth = { .authId = AUTH_INVALID_ID };
    char data[PROXY_CHANNEL_HEAD_LEN + DATA_LEN] = { 0 };
    data[0] = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    data[1] = 0; // unencrypted
    int32_t ret = TransProxyParseMessage(data, sizeof(data), &msg, &auth, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(msg.data != nullptr);
    EXPECT_EQ(DATA_LEN, msg.dataLen);
    SoftBusFree(msg.data);
}

/**@
 * @tc.name: TransProxyParseMessageTest003
 * @tc.desc: TransProxyParseMessage encrypted handshake fails when auth is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyParseMessageTest003, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    AuthHandle auth = { .authId = AUTH_INVALID_ID };
    char data[PROXY_CHANNEL_HEAD_LEN + sizeof(uint32_t) + OVERHEAD_LEN] = { 0 };
    data[0] = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    data[1] = ENCRYPTED;
    int32_t ret = TransProxyParseMessage(data, sizeof(data), &msg, &auth, false);
    EXPECT_EQ(SOFTBUS_AUTH_NOT_FOUND, ret);
}

/**@
 * @tc.name: TransProxyPackHandshakeAckMsgTest001
 * @tc.desc: TransProxyPackHandshakeAckMsg APP_TYPE_NORMAL success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeAckMsgTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_NORMAL;
    (void)strcpy_s(chan->identity, sizeof(chan->identity), "testIdentity");
    (void)strcpy_s(chan->appInfo.myData.deviceId, sizeof(chan->appInfo.myData.deviceId), "testDeviceId");
    (void)strcpy_s(chan->appInfo.myData.sessionName, sizeof(chan->appInfo.myData.sessionName), "testSrcBusName");
    (void)strcpy_s(chan->appInfo.peerData.sessionName, sizeof(chan->appInfo.peerData.sessionName), "testDstBusName");

    char *buf = TransProxyPackHandshakeAckMsg(chan);
    ASSERT_TRUE(buf != nullptr);

    cJSON *root = cJSON_Parse(buf);
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_IDENTITY));
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_UID));
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_PID));

    cJSON_Delete(root);
    cJSON_free(buf);
    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyPackHandshakeAckMsgTest002
 * @tc.desc: TransProxyPackHandshakeAckMsg APP_TYPE_INNER success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeAckMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_INNER;
    (void)strcpy_s(chan->identity, sizeof(chan->identity), "testIdentity");
    (void)strcpy_s(chan->appInfo.myData.deviceId, sizeof(chan->appInfo.myData.deviceId), "testDeviceId");

    char *buf = TransProxyPackHandshakeAckMsg(chan);
    ASSERT_TRUE(buf != nullptr);

    cJSON *root = cJSON_Parse(buf);
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_IDENTITY));
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_DEVICE_ID));

    cJSON_Delete(root);
    cJSON_free(buf);
    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyPackHandshakeAckMsgTest003
 * @tc.desc: TransProxyPackHandshakeAckMsg APP_TYPE_AUTH success with pkgName.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeAckMsgTest003, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    (void)strcpy_s(chan->identity, sizeof(chan->identity), "testIdentity");
    (void)strcpy_s(chan->appInfo.myData.deviceId, sizeof(chan->appInfo.myData.deviceId), "testDeviceId");
    (void)strcpy_s(chan->appInfo.myData.pkgName, sizeof(chan->appInfo.myData.pkgName), "testPkgName");

    char *buf = TransProxyPackHandshakeAckMsg(chan);
    ASSERT_TRUE(buf != nullptr);

    cJSON *root = cJSON_Parse(buf);
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(cJSON_HasObjectItem(root, JSON_KEY_PKG_NAME));

    cJSON_Delete(root);
    cJSON_free(buf);
    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyPackHandshakeAckMsgTest004
 * @tc.desc: TransProxyPackHandshakeAckMsg fails with invalid appType APP_TYPE_NOT_CARE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPackHandshakeAckMsgTest004, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_NOT_CARE;

    char *buf = TransProxyPackHandshakeAckMsg(chan);
    EXPECT_EQ(nullptr, buf);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeMsgTest001
 * @tc.desc: TransProxyUnpackHandshakeMsg invalid param and parse fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeMsgTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);

    int32_t ret = TransProxyUnpackHandshakeMsg(nullptr, chan, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    const char *msg = "test";
    ret = TransProxyUnpackHandshakeMsg(msg, chan, strlen(msg) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeMsgTest002
 * @tc.desc: TransProxyUnpackHandshakeMsg auth type missing requestId and full success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    const char *msg = "test";
    int32_t len = strlen(msg) + 1;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_AUTH);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_REQUEST_FAILED, ret);

    cJSON *testRoot = cJSON_CreateObject();
    ASSERT_TRUE(testRoot != nullptr);
    AddNumberToJsonObject(testRoot, JSON_KEY_TYPE, APP_TYPE_AUTH);
    AddStringToJsonObject(testRoot, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(testRoot, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(testRoot, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(testRoot, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    AddStringToJsonObject(testRoot, JSON_KEY_REQUEST_ID, "testReqId");
    AddStringToJsonObject(testRoot, JSON_KEY_PKG_NAME, "testPkgName");
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(testRoot));
    ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ("testReqId", chan->appInfo.reqId);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeMsgTest003
 * @tc.desc: TransProxyUnpackHandshakeMsg inner type missing sessionKey and decode fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeMsgTest003, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    const char *msg = "test";
    int32_t len = strlen(msg) + 1;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_INNER);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_SESSIONKEY_FAILED, ret);

    cJSON *testRoot = cJSON_CreateObject();
    ASSERT_TRUE(testRoot != nullptr);
    AddNumberToJsonObject(testRoot, JSON_KEY_TYPE, APP_TYPE_INNER);
    AddStringToJsonObject(testRoot, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(testRoot, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(testRoot, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(testRoot, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    AddStringToJsonObject(testRoot, JSON_KEY_SESSION_KEY, "sessionKey");
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(testRoot));
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeMsgTest004
 * @tc.desc: TransProxyUnpackHandshakeMsg inner type decode sessionKey success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeMsgTest004, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    const char *msg = "test";
    int32_t len = strlen(msg) + 1;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_INNER);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    AddStringToJsonObject(root, JSON_KEY_SESSION_KEY, "sessionKey");
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode)
        .WillOnce(DoAll(SetArgPointee<2>(sizeof(chan->appInfo.sessionKey)), Return(SOFTBUS_OK)));
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeMsgTest005
 * @tc.desc: TransProxyUnpackHandshakeMsg normal type missing uid and decode fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeMsgTest005, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    const char *msg = "test";
    int32_t len = strlen(msg) + 1;

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON *testRoot = cJSON_CreateObject();
    ASSERT_TRUE(testRoot != nullptr);
    AddNumberToJsonObject(testRoot, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    AddStringToJsonObject(testRoot, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(testRoot, JSON_KEY_DEVICE_ID, "testDeviceId");
    AddStringToJsonObject(testRoot, JSON_KEY_SRC_BUS_NAME, "testSrcBusName");
    AddStringToJsonObject(testRoot, JSON_KEY_DST_BUS_NAME, "testDstBusName");
    AddNumberToJsonObject(testRoot, JSON_KEY_UID, TEST_LEN);
    AddNumberToJsonObject(testRoot, JSON_KEY_PID, TEST_LEN);
    AddStringToJsonObject(testRoot, JSON_KEY_PKG_NAME, "testPkgName");
    AddStringToJsonObject(testRoot, JSON_KEY_SESSION_KEY, "sessionKey");
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(testRoot));
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = TransProxyUnpackHandshakeMsg(msg, chan, len);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeAckMsgTest001
 * @tc.desc: TransProxyUnpackHandshakeAckMsg invalid param and parse fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeAckMsgTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);

    int32_t ret = TransProxyUnpackHandshakeAckMsg(nullptr, chan, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    const char *msg = "test";
    ret = TransProxyUnpackHandshakeAckMsg(msg, chan, strlen(msg) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    SoftBusFree(chan);
}

/**@
 * @tc.name: TransProxyUnpackHandshakeAckMsgTest002
 * @tc.desc: TransProxyUnpackHandshakeAckMsg fails when appType is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyUnpackHandshakeAckMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    AddStringToJsonObject(root, JSON_KEY_IDENTITY, "testIdentity");
    AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "testDeviceId");
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    const char *msg = "test";
    int32_t ret = TransProxyUnpackHandshakeAckMsg(msg, chan, strlen(msg) + 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);

    SoftBusFree(chan);
}

/*
 * @tc.name: TransPagingUnPackHandshakeMsgTest007
 * @tc.desc: missing PAGING_DATA_LEN returns parse error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackHandshakeMsgTest007, TestSize.Level1)
{
    ProxyMessage msg;
    AppInfo appInfo;
    uint32_t capability = 0;
    char *data = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_PAGING_EXT_DATA, data));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransPagingUnPackHandshakeMsg(&msg, &appInfo, &capability);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: TransPagingUnPackHandshakeMsgTest008
 * @tc.desc: dataLen exceeds EXTRA_DATA_MAX_LEN falls back to zero and success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackHandshakeMsgTest008, TestSize.Level1)
{
    ProxyMessage msg;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    uint32_t capability = 0;
    char *data = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, EXTRA_DATA_MAX_LEN + 1));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_D2D_CHANNEL_CAPABILITY, TEST_LEN));
    EXPECT_TRUE(AddBoolToJsonObject(root, JSON_KEY_D2D_SUPPORT_NEW_HEAD, true));
    // cJSON_CreateBool 不设置 valueint，而产品侧 GetJsonObjectBoolItem 按 valueint 读取，需手动补齐
    cJSON *boolItem = cJSON_GetObjectItemCaseSensitive(root, JSON_KEY_D2D_SUPPORT_NEW_HEAD);
    ASSERT_TRUE(boolItem != nullptr);
    boolItem->valueint = 1;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, ConvertHexStringToBytes).Times(0);
    int32_t ret = TransPagingUnPackHandshakeMsg(&msg, &appInfo, &capability);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(0, appInfo.peerData.dataLen);
    EXPECT_EQ((uint32_t)TEST_LEN, capability);
    EXPECT_TRUE(appInfo.isSupportNewHead);
}

/*
 * @tc.name: TransPagingUnPackHandshakeMsgTest009
 * @tc.desc: dataLen in range but PAGING_EXT_DATA missing returns parse error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackHandshakeMsgTest009, TestSize.Level1)
{
    ProxyMessage msg;
    AppInfo appInfo;
    uint32_t capability = 0;
    char *data = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, DATA_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransPagingUnPackHandshakeMsg(&msg, &appInfo, &capability);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: TransPagingUnPackHandshakeMsgTest010
 * @tc.desc: dataLen zero without optional d2d keys success and channelCap zero.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackHandshakeMsgTest010, TestSize.Level1)
{
    ProxyMessage msg;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    uint32_t capability = TEST_LEN;
    char *data = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, ConvertHexStringToBytes).Times(0);
    int32_t ret = TransPagingUnPackHandshakeMsg(&msg, &appInfo, &capability);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(0, appInfo.peerData.dataLen);
    EXPECT_EQ(0, capability);
}

/*
 * @tc.name: TransPagingUnPackHandshakeAckMsgTest005
 * @tc.desc: valid base64 decode success returns ok.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackHandshakeAckMsgTest005, TestSize.Level1)
{
    ProxyMessage msg;
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    uint32_t channelCap = 0;
    char *data = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, TEST_CHANNEL_ID));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_SESSION_KEY, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_PAGING_NONCE, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_DEVICETYPE_ID, TEST_CHANNEL_ID));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode)
        .WillOnce(DoAll(SetArgPointee<2>(sizeof(appInfo.pagingSessionkey)), Return(SOFTBUS_OK)))
        .WillOnce(DoAll(SetArgPointee<2>(sizeof(appInfo.pagingNonce)), Return(SOFTBUS_OK)));
    int32_t ret = TransPagingUnPackHandshakeAckMsg(&msg, &appInfo, &channelCap);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_CHANNEL_ID, (int32_t)appInfo.peerData.channelId);
}

/*
 * @tc.name: TransPagingHandshakeAckBase64Decode002
 * @tc.desc: empty sessionKey and nonce skip decode and return ok.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingHandshakeAckBase64Decode002, TestSize.Level1)
{
    char sessionKey[ORIGIN_LEN_16_BASE64_LENGTH] = { 0 };
    char nonce[ORIGIN_LEN_16_BASE64_LENGTH] = { 0 };
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode).Times(0);
    int32_t ret = TransPagingHandshakeAckBase64Decode(sessionKey, nonce, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransPagingHandshakeAckBase64Decode003
 * @tc.desc: decode length mismatch returns decrypt err.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingHandshakeAckBase64Decode003, TestSize.Level1)
{
    char sessionKey[ORIGIN_LEN_16_BASE64_LENGTH] = "QUJD";
    char nonce[ORIGIN_LEN_16_BASE64_LENGTH] = { 0 };
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode)
        .WillOnce(DoAll(SetArgPointee<2>(sizeof(appInfo.pagingSessionkey) - 1), Return(SOFTBUS_OK)));
    int32_t ret = TransPagingHandshakeAckBase64Decode(sessionKey, nonce, &appInfo);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
}

/*
 * @tc.name: TransPagingHandshakeAckBase64Decode004
 * @tc.desc: sessionKey decode ok but nonce decode fail returns decrypt err.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingHandshakeAckBase64Decode004, TestSize.Level1)
{
    char sessionKey[ORIGIN_LEN_16_BASE64_LENGTH] = "QUJD";
    char nonce[ORIGIN_LEN_16_BASE64_LENGTH] = "QUJD";
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, SoftBusBase64Decode)
        .WillOnce(DoAll(SetArgPointee<2>(sizeof(appInfo.pagingSessionkey)), Return(SOFTBUS_OK)))
        .WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransPagingHandshakeAckBase64Decode(sessionKey, nonce, &appInfo);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
}

/*
 * @tc.name: TransPagingUnPackResetMsgTest002
 * @tc.desc: sinkChannelId below INT16_MIN returns invalid channel id.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingUnPackResetMsgTest002, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.data = data;
    msg.dataLen = strlen(data);
    int16_t peerId = 0;
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, -40000));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    int32_t ret = TransPagingUnPackResetMsg(&msg, &peerId);
    /* GetJsonObjectNumberItem 拒绝负数，产品走解析失败分支且已在该分支释放 root，不能再 Delete */
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: TransPagingProcessResetMsgTest003
 * @tc.desc: reset chan failure skips on channel closed callback.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingProcessResetMsgTest003, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.connId = 1;
    msg.data = data;
    msg.dataLen = strlen(data);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, TEST_CHANNEL_ID));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, TransProxyGetAppInfoById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, TransPagingResetChan).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, OnProxyChannelClosed).Times(0);
    TransPagingProcessResetMsg(&msg);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest006
 * @tc.desc: caller account mismatch with auth account returns invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest006, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>("OTHER_ACCOUNT");
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).Times(0);
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest007
 * @tc.desc: generate session key failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest007, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateRandomArray).Times(0);
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest008
 * @tc.desc: generate random array failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest008, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateRandomArray).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, LnnGetLocalStrInfo).Times(0);
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest009
 * @tc.desc: add number to socket name failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest009, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateRandomArray).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AddNumberToSocketName).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, GenerateChannelId).Times(0);
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest010
 * @tc.desc: fill local info str hash failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest010, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateRandomArray).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AddNumberToSocketName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, GenerateChannelId).WillOnce(Return(TEST_CHANNEL_ID));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateStrHash).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, ConvertHexStringToBytes).Times(0);
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyFillPagingChannelInfoTest011
 * @tc.desc: caller hash hex to bytes failure returns hex str error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingChannelInfoTest011, TestSize.Level1)
{
    ProxyMessage msg;
    ProxyChannelInfo chan;
    char *data = const_cast<char *>(TEST_DATA);
    uint8_t *accountHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    uint8_t *udidHash = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_DATA));
    char *authAccountHash = const_cast<char *>(TEST_DATA);
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLER_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_CALLEE_ACCOUNT_ID, data));
    EXPECT_TRUE(AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, data));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_DATA_LEN, 0));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_BUSINESS_FLAG, TEST_LEN));
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_BUSINESS_TYPE, TEST_LEN));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateRandomArray).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AddNumberToSocketName).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, GenerateChannelId).WillOnce(Return(TEST_CHANNEL_ID));
    EXPECT_CALL(ProxyPagingMock, SoftBusGenerateStrHash).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, ConvertHexStringToBytes).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransProxyFillPagingChannelInfo(&msg, &chan, accountHash, udidHash, authAccountHash);
    EXPECT_EQ(SOFTBUS_TRANS_HEX_STR_TO_BYTES_FAIL, ret);
}

/*
 * @tc.name: TransProxyFillPagingLocalInfoTest001
 * @tc.desc: get local udid failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyFillPagingLocalInfoTest001, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransProxyFillPagingLocalInfo(&chan);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyPagingChannelOpenedTest002
 * @tc.desc: get pid success with zero pid returns ok and skips update.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransProxyPagingChannelOpenedTest002, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransPagingGetPidAndDataByFlgPacked)
        .WillOnce(DoAll(SetArgPointee<2>(0), Return(SOFTBUS_OK)));
    EXPECT_CALL(ProxyPagingMock, TransPagingUpdatePidAndData).Times(0);
    int32_t ret = TransProxyPagingChannelOpened(&chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest010
 * @tc.desc: handshake type with too small len returns invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest010, TestSize.Level1)
{
    char data[DATA_LEN] = { 0 };
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_HANDSHAKE;
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HANDSHAKE_HEAD_LEN, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_RESET;
    ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest011
 * @tc.desc: non handshake type with get channel failure returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest011, TestSize.Level1)
{
    char data[DATA_LEN] = { 0 };
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_RESET;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransProxyGetChanByChanId).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).Times(0);
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest012
 * @tc.desc: decrypt fail of non handshake type returns decrypt err without bad key send.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest012, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_RESET;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.msgHead.peerId = TEST_CHANNEL_ID;
    msg.data = data;
    msg.dataLen = TEST_LEN;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransProxyGetChanByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AuthFindApplyKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusDecryptData).WillOnce(Return(SOFTBUS_DECRYPT_ERR));
    EXPECT_CALL(ProxyPagingMock, TransProxyTransSendMsg).Times(0);
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN + OVERHEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest013
 * @tc.desc: auth key fail of handshake type sends bad key message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest013, TestSize.Level1)
{
    char data[PAGING_CHANNEL_HANDSHAKE_HEAD_LEN + OVERHEAD_LEN + 1] = { 0 };
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_HANDSHAKE;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.msgHead.peerId = TEST_CHANNEL_ID;
    msg.connId = 1;
    msg.data = data;
    msg.dataLen = OVERHEAD_LEN + 1;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AuthFindApplyKey).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(ProxyPagingMock, TransProxyTransSendMsg).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusDecryptData).Times(0);
    int32_t ret = TransPagingParseMessage(data, sizeof(data), &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest014
 * @tc.desc: decrypt success with bad key type triggers bad key retry.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest014, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_BADKEY;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.msgHead.peerId = TEST_CHANNEL_ID;
    msg.data = data;
    msg.dataLen = TEST_LEN;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransProxyGetChanByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AuthFindApplyKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusDecryptData)
        .WillOnce(DoAll(SetArgPointee<4>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(ProxyPagingMock, TransPagingBadKeyRetry).Times(1);
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN + OVERHEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest015
 * @tc.desc: decrypt success with reset type dispatches process reset msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest015, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_RESET;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.msgHead.peerId = TEST_CHANNEL_ID;
    msg.connId = 1;
    msg.data = data;
    msg.dataLen = TEST_LEN;
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    EXPECT_TRUE(AddNumberToJsonObject(root, JSON_KEY_PAGING_SINK_CHANNEL_ID, TEST_CHANNEL_ID));
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransProxyGetChanByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AuthFindApplyKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusDecryptData)
        .WillOnce(DoAll(SetArgPointee<4>(1), Return(SOFTBUS_OK)));
    EXPECT_CALL(ProxyPagingMock, cJSON_ParseWithLength).WillOnce(Return(root));
    EXPECT_CALL(ProxyPagingMock, TransProxyGetAppInfoById).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN + OVERHEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransPagingParseMessageTest016
 * @tc.desc: decrypt success with normal type hits default dispatch and returns ok.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessagePagingExtTest, TransPagingParseMessageTest016, TestSize.Level1)
{
    char *data = const_cast<char *>(TEST_DATA);
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_NORMAL;
    msg.msgHead.myId = TEST_CHANNEL_ID;
    msg.msgHead.peerId = TEST_CHANNEL_ID;
    msg.data = data;
    msg.dataLen = TEST_LEN;
    NiceMock<SoftbusProxychannelMessagePagingInterfaceMock> ProxyPagingMock;
    EXPECT_CALL(ProxyPagingMock, TransProxyGetChanByChanId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, ConvertBytesToHexString).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, AuthFindApplyKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(ProxyPagingMock, SoftBusDecryptData)
        .WillOnce(DoAll(SetArgPointee<4>(1), Return(SOFTBUS_OK)));
    int32_t ret = TransPagingParseMessage(data, PAGING_CHANNEL_HEAD_LEN + OVERHEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
}
#endif
} // namespace OHOS
