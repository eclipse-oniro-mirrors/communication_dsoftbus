/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include <securec.h>
#include "gtest/gtest.h"
#include "message_handler.h"
#include "softbus_adapter_mem.h"
#include "softbus_conn_manager.h"
#include "softbus_error_code.h"
#include "softbus_feature_config.h"
#include "softbus_json_utils.h"
#include "softbus_protocol_def.h"
#include "softbus_proxychannel_callback.h"
#include "softbus_proxychannel_control.h"
#include "softbus_proxychannel_manager.h"
#include "softbus_proxychannel_message.h"
#include "softbus_proxychannel_message.c"
#include "softbus_transmission_interface.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
#define TEST_DATA_LEN 64
#define FAST_TRANS_DATASIZE 256
#define FAST_ARRAY_SIZE 1024
#define TEST_AUTH_DECRYPT_SIZE 35
#define TEST_CHANNEL_IDENTITY_LEN 33
#define TEST_BASE_ENCODE_LEN 32
#define TEST_INIT_OUTLEN 0
#define TEST_INVALID_HEAD_VERSION 2
#define TEST_MESSAGE_CHANNEL_ID 44
#define TEST_NUMBER_FIVE 5
#define TEST_NUMBER_SIX 6
#define TEST_NUMBER_SEVEN 7
#define TEST_NUMBER_EIGHT 8
#define TEST_PARSE_MESSAGE_CHANNEL 45
#define TEST_UID 892
#define TEST_PID 800
#define TEST_PKGNAME "test pkgname"
#define TEST_REQUEST_ID "test request id"
#define TEST_FAST_TRANS_DATA "test fast Trans Data"
#define TEST_SESSION_KEY "test fast Trans Data"

class SoftbusProxyChannelMessageTest : public testing::Test {
public:
    SoftbusProxyChannelMessageTest()
    {}
    ~SoftbusProxyChannelMessageTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp(void) override
    {}
    void TearDown(void) override
    {}
};

void SoftbusProxyChannelMessageTest::SetUpTestCase(void)
{
    SoftbusConfigInit();
    ASSERT_EQ(SOFTBUS_OK, LooperInit());
    ASSERT_EQ(SOFTBUS_OK, SoftBusTimerInit());
}

void SoftbusProxyChannelMessageTest::TearDownTestCase(void)
{
    TransProxyManagerDeinit();
}

void TestMessageAddProxyChannel(int32_t channelId, AppType appType, const char *identity, ProxyChannelStatus status)
{
    AppInfo appInfo;
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->authHandle.authId = channelId;
    chan->connId = channelId;
    chan->myId = channelId;
    chan->peerId = channelId;
    chan->reqId = channelId;
    chan->channelId = channelId;
    chan->seq = channelId;
    (void)strcpy_s(chan->identity, TEST_CHANNEL_IDENTITY_LEN, identity);
    chan->status = status;
    appInfo.appType = appType;
    int32_t ret = TransProxyCreateChanInfo(chan, chan->channelId, &appInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(chan);
}

int32_t TestGetUidAndPidSuccess(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    (void)uid;
    (void)pid;
    return SOFTBUS_OK;
}

int32_t TestGetUidAndPidFail(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    (void)uid;
    (void)pid;
    return SOFTBUS_INVALID_PARAM;
}

void TestCallbackSuccess(void)
{
    IServerChannelCallBack cb;
    cb.GetUidAndPidBySessionName = TestGetUidAndPidSuccess;
    int32_t ret = TransProxySetCallBack(&cb);
    ASSERT_EQ(SOFTBUS_OK, ret);
}

void TestCallbackFail(void)
{
    IServerChannelCallBack cb;
    cb.GetUidAndPidBySessionName = TestGetUidAndPidFail;
    int32_t ret = TransProxySetCallBack(&cb);
    ASSERT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyHandshakeErrMsgTest001
 * @tc.desc: test pack or unpack handshake err message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeErrMsgTest001, TestSize.Level1)
{
    char* msg = TransProxyPackHandshakeErrMsg(SOFTBUS_INVALID_PARAM);
    ASSERT_TRUE(msg != nullptr);

    int32_t ret = TransProxyUnPackHandshakeErrMsg(msg, nullptr, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    int32_t errCode = SOFTBUS_OK;
    ret = TransProxyUnPackHandshakeErrMsg(msg, &errCode, sizeof(msg));
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);
    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyHandshakeAckMsgTest001
 * @tc.desc: test pack or unpack handshake ack message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeAckMsgTest001, TestSize.Level1)
{
    int32_t ret = SOFTBUS_OK;

    ProxyChannelInfo chan;
    ProxyChannelInfo outChannel;
    chan.appInfo.appType = APP_TYPE_NOT_CARE;
    char *msg = TransProxyPackHandshakeAckMsg(&chan);
    EXPECT_EQ(nullptr, msg);

    chan.appInfo.appType = APP_TYPE_AUTH;
    chan.channelId = -1;
    msg = TransProxyPackHandshakeAckMsg(&chan);
    ASSERT_TRUE(msg != nullptr);
    ret = TransProxyUnpackHandshakeAckMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    chan.channelId = TEST_MESSAGE_CHANNEL_ID;
    TestMessageAddProxyChannel(chan.channelId, APP_TYPE_AUTH, "44", PROXY_CHANNEL_STATUS_COMPLETED);
    msg = TransProxyPackHandshakeAckMsg(&chan);
    ASSERT_TRUE(msg != nullptr);
    outChannel.myId = chan.channelId;
    ret = TransProxyUnpackHandshakeAckMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);
    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyHandshakeAckMsgTest002
 * @tc.desc: test pack or unpack handshake ack message, test normal app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeAckMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo chan;
    ProxyChannelInfo outChannel;

    chan.appInfo.appType = APP_TYPE_NORMAL;
    chan.channelId = TEST_MESSAGE_CHANNEL_ID;
    char *msg = TransProxyPackHandshakeAckMsg(&chan);
    ASSERT_TRUE(msg != nullptr);

    int32_t ret = TransProxyUnpackHandshakeAckMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);
    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyHandshakeMsgTest001
 * @tc.desc: test pack or unpack handshake normal message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeMsgTest001, TestSize.Level1)
{
    ProxyChannelInfo info;
    ProxyChannelInfo outChannel;

    info.appInfo.appType = APP_TYPE_NORMAL;
    char *msg = TransProxyPackHandshakeMsg(&info);
    EXPECT_NE(nullptr, msg);
    msg = TransProxyPackHandshakeMsg(&info);
    ASSERT_TRUE(msg != nullptr);

    TestCallbackFail();
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    TestCallbackSuccess();
    ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyHandshakeMsgTest002
 * @tc.desc: test pack or unpack handshake auth message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeMsgTest002, TestSize.Level1)
{
    ProxyChannelInfo info;
    info.appInfo.appType = APP_TYPE_AUTH;
    char *msg = TransProxyPackHandshakeMsg(&info);
    EXPECT_NE(nullptr, msg);
    msg = TransProxyPackHandshakeMsg(&info);
    ASSERT_TRUE(msg != nullptr);

    ProxyChannelInfo outChannel;
    TestCallbackFail();
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    TestCallbackSuccess();
    ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyHandshakeMsgTest003
 * @tc.desc: test pack or unpack handshake inner message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeMsgTest003, TestSize.Level1)
{
    ProxyChannelInfo info;
    info.appInfo.appType = APP_TYPE_INNER;
    char *msg = TransProxyPackHandshakeMsg(&info);
    EXPECT_NE(nullptr, msg);
    msg = TransProxyPackHandshakeMsg(&info);
    ASSERT_TRUE(msg != nullptr);

    ProxyChannelInfo outChannel;
    int32_t ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyUnpackHandshakeMsg(msg, &outChannel, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);

    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyIdentityMsgTest001
 * @tc.desc: test pack or unpack identity message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyIdentityMsgTest001, TestSize.Level1)
{
    char identity[TEST_CHANNEL_IDENTITY_LEN] = "test identity";
    char *msg = TransProxyPackIdentity(nullptr);
    EXPECT_EQ(nullptr, msg);
    msg = TransProxyPackIdentity(identity);
    EXPECT_NE(nullptr, msg);

    int32_t ret = TransProxyUnpackIdentity(msg, identity, TEST_CHANNEL_IDENTITY_LEN, sizeof(msg));
    EXPECT_NE(SOFTBUS_OK, ret);
    cJSON_free(msg);
}

/*
 * @tc.name: TransProxyPackMessageTest001
 * @tc.desc: TransProxyPackMessageTest001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackMessageTest001, TestSize.Level1)
{
    ProxyMessageHead msg;
    ProxyDataInfo dataInfo;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    int32_t ret = TransProxyPackMessage(nullptr, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    ret = TransProxyPackMessage(&msg, authHandle, nullptr);
    EXPECT_NE(SOFTBUS_OK, ret);

    dataInfo.inData = nullptr;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    dataInfo.inData = 0;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    msg.cipher = 0;
    msg.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    dataInfo.inData = reinterpret_cast<uint8_t *>(const_cast<char *>("1"));
    dataInfo.inLen = strlen("1");
    msg.cipher |= ENCRYPTED;
    msg.type = PROXYCHANNEL_MSG_TYPE_NORMAL;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyPackMessageTest002
 * @tc.desc: TransProxyPackMessageTest002, use normal param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackMessageTest002, TestSize.Level1)
{
    ProxyMessageHead msg;
    ProxyDataInfo dataInfo;

    dataInfo.inData = reinterpret_cast<uint8_t *>(const_cast<char *>("12345"));
    dataInfo.inLen = strlen("12345");

    msg.cipher = 0;
    msg.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    int32_t ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    msg.cipher |= ENCRYPTED;
    msg.type = PROXYCHANNEL_MSG_TYPE_NORMAL;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    authHandle.authId = 1;
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest001
 * @tc.desc: test proxy parse message with invalid len.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest001, TestSize.Level1)
{
    ProxyMessage msg;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    int32_t ret = TransProxyParseMessage(buf, PROXY_CHANNEL_HEAD_LEN, &msg, &authHandle, false);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest002
 * @tc.desc: test proxy parse message with invalid head version.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest002, TestSize.Level1)
{
    ProxyMessage msg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_MAX & FOUR_BIT_MASK) | (TEST_INVALID_HEAD_VERSION << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &msg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest003
 * @tc.desc: test proxy parse message with invalid head type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest003, TestSize.Level1)
{
    ProxyMessage msg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_MAX & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &msg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest004
 * @tc.desc: test proxy parse message with no encryption.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest004, TestSize.Level1)
{
    ProxyMessage msg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_NORMAL & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    msg.msgHead.cipher = 0;
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &msg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest005
 * @tc.desc: test proxy parse message with encrypted normal message and channel not exist.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest005, TestSize.Level1)
{
    ProxyMessage msg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_NORMAL & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = -1;
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &msg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest006
 * @tc.desc: test proxy parse normal encrypted message with channel exist.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest006, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);
    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    TestMessageAddProxyChannel(TEST_PARSE_MESSAGE_CHANNEL, APP_TYPE_AUTH, "44", PROXY_CHANNEL_STATUS_COMPLETED);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_NORMAL & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest007
 * @tc.desc: test proxy parse normal encrypted message repeated.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest007, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);
    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    TestMessageAddProxyChannel(TEST_PARSE_MESSAGE_CHANNEL, APP_TYPE_AUTH, "44", PROXY_CHANNEL_STATUS_COMPLETED);

    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_NORMAL & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));
    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest008
 * @tc.desc: test proxy parse handshake message with auth conn info error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest008, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_HANDSHAKE & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));

    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest009
 * @tc.desc: test proxy parse handshake message with invalid auth conn type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest009, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_HANDSHAKE & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));

    ConnectionInfo errInfo;
    errInfo.type = CONNECT_TYPE_MAX;

    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest010
 * @tc.desc: test proxy parse handshake message with tcp conn type and isBr false.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest010, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.cipher = 1;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_HANDSHAKE & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));

    ConnectionInfo tcpInfo;
    tcpInfo.type = CONNECT_TCP;

    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest011
 * @tc.desc: test proxy parse handshake message with tcp conn type and isBr true.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest011, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.cipher = 1 | USE_BLE_CIPHER;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_HANDSHAKE & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));

    ConnectionInfo tcpInfo;
    tcpInfo.type = CONNECT_TCP;

    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest012
 * @tc.desc: test proxy parse handshake message with br conn type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest012, TestSize.Level1)
{
    ProxyMessage msg, outMsg;
    int32_t len = sizeof(ProxyMessage);
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID };
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);

    msg.msgHead.cipher = 1 | USE_BLE_CIPHER;
    msg.msgHead.peerId = TEST_PARSE_MESSAGE_CHANNEL;
    msg.msgHead.type = (PROXYCHANNEL_MSG_TYPE_HANDSHAKE & FOUR_BIT_MASK) | (1 << VERSION_SHIFT);
    EXPECT_EQ(EOK, memcpy_s(buf, len, &msg, len));

    ConnectionInfo brInfo;
    brInfo.type = CONNECT_BR;

    int32_t ret = TransProxyParseMessage(buf, len, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyParseMessageTest013
 * @tc.desc: test proxy parse keepalive message.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest013, TestSize.Level1)
{
    AuthHandle auth;
    char data[TEST_DATA_LEN] = { 0x11, 0x22, 0x33, 0x44 };
    ProxyMessage msg = {
        .connId = 101032,
        .msgHead.type = PROXYCHANNEL_MSG_TYPE_KEEPALIVE,
        .msgHead.cipher = 0x3
    };

    int32_t ret = TransProxyParseMessage(data, 24, &msg, &auth, false);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransProxyHandshakeTest001
 * @tc.desc: test proxy handshake with invalid channel and app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeTest001, TestSize.Level1)
{
    ProxyChannelInfo channelInfo;
    channelInfo.channelId = -1;
    channelInfo.appInfo.appType = APP_TYPE_INNER;

    int32_t ret = TransProxyHandshake(&channelInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    ProxyChannelInfo *info = nullptr;
    ret = TransProxyHandshake(info);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyHandshakeTest002
 * @tc.desc: test proxy handshake with valid params, multiple attempts.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyHandshakeTest002, TestSize.Level1)
{
    ProxyChannelInfo info;
    AuthConnInfo wifiInfo, bleInfo;
    wifiInfo.type = AUTH_LINK_TYPE_WIFI;
    bleInfo.type = AUTH_LINK_TYPE_BLE;
    info.channelId = TEST_PARSE_MESSAGE_CHANNEL;
    info.appInfo.appType = APP_TYPE_INNER;
    int32_t ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyHandshake(&info);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyAckHandshakeTest001
 * @tc.desc: test proxy ack handshake with null channel info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyAckHandshakeTest001, TestSize.Level1)
{
    int32_t retCode = -1;
    uint32_t connId = -1;
    ProxyChannelInfo *channelInfo = nullptr;
    int32_t ret = TransProxyAckHandshake(connId, channelInfo, retCode);
    EXPECT_NE(SOFTBUS_OK, ret);
    EXPECT_EQ(nullptr, channelInfo);
}

/*
 * @tc.name: TransProxyAckHandshakeTest002
 * @tc.desc: test proxy ack handshake with not care app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyAckHandshakeTest002, TestSize.Level1)
{
    uint32_t connId = -1;
    ProxyChannelInfo channelInfo;
    channelInfo.appInfo.appType = APP_TYPE_NOT_CARE;
    int32_t ret = TransProxyAckHandshake(connId, &channelInfo, SOFTBUS_OK);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyAckHandshakeTest003
 * @tc.desc: test proxy ack handshake with invalid ret code and send fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyAckHandshakeTest003, TestSize.Level1)
{
    uint32_t connId = -1;
    ProxyChannelInfo channelInfo;
    int32_t retCode = SOFTBUS_INVALID_PARAM;
    int32_t ret = TransProxyAckHandshake(connId, &channelInfo, retCode);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyAckHandshake(connId, &channelInfo, retCode);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyAckHandshake(connId, &channelInfo, retCode);
    EXPECT_NE(SOFTBUS_OK, ret);
}

#ifdef DSOFTBUS_FEATURE_PROXY_CHANNEL
/*
 * @tc.name: TransProxyKeepaliveTest001
 * @tc.desc: test proxy keepalive with inner app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyKeepaliveTest001, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    uint32_t connId = -1;
    chanInfo.appInfo.appType = APP_TYPE_INNER;
    TransProxyKeepalive(connId, &chanInfo);
    TransProxyKeepalive(connId, &chanInfo);

    ProxyChannelInfo *info = nullptr;
    EXPECT_NO_FATAL_FAILURE(TransProxyKeepalive(connId, info));
}

/*
 * @tc.name: TransProxyKeepaliveTest002
 * @tc.desc: test proxy keepalive with auth app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyKeepaliveTest002, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    uint32_t connId = -1;
    chanInfo.appInfo.appType = APP_TYPE_AUTH;
    EXPECT_EQ(APP_TYPE_AUTH, chanInfo.appInfo.appType);
    TransProxyKeepalive(connId, &chanInfo);
}

/*
 * @tc.name: TransProxyAckKeepaliveTest001
 * @tc.desc: test proxy ack keepalive with inner app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyAckKeepaliveTest001, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    chanInfo.appInfo.appType = APP_TYPE_INNER;
    int32_t ret = TransProxyAckKeepalive(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyAckKeepalive(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    ProxyChannelInfo *info = nullptr;
    ret = TransProxyAckKeepalive(info);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyAckKeepaliveTest002
 * @tc.desc: test proxy ack keepalive with auth app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyAckKeepaliveTest002, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    chanInfo.appInfo.appType = APP_TYPE_AUTH;
    EXPECT_EQ(APP_TYPE_AUTH, chanInfo.appInfo.appType);
    int32_t ret = TransProxyAckKeepalive(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}
#endif

/*
 * @tc.name: TransProxyResetPeerTest001
 * @tc.desc: test proxy reset peer with inner app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyResetPeerTest001, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    chanInfo.appInfo.appType = APP_TYPE_INNER;
    int32_t ret = TransProxyResetPeer(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyResetPeer(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);

    ProxyChannelInfo *info = nullptr;
    ret = TransProxyResetPeer(info);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyResetPeerTest002
 * @tc.desc: test proxy reset peer with auth app type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyResetPeerTest002, TestSize.Level1)
{
    ProxyChannelInfo chanInfo;
    chanInfo.appInfo.appType = APP_TYPE_AUTH;
    EXPECT_EQ(APP_TYPE_AUTH, chanInfo.appInfo.appType);
    int32_t ret = TransProxyResetPeer(&chanInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyParseMessageHeadTest001
 * @tc.desc: test proxy parse message head
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageHeadTest001, TestSize.Level1)
{
    ProxyMessage msg;
    int32_t len = sizeof(ProxyMessage);
    char *buf = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(buf != nullptr);
    int32_t ret = TransProxyParseMessageHead(buf, len, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);

    char *bufHead = reinterpret_cast<char *>(SoftBusCalloc(sizeof(ProxyMessage) + 2));
    ASSERT_TRUE(bufHead != nullptr);
    ret = TransProxyParseMessageHead(bufHead, len, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransProxyPackMessageHead(nullptr, nullptr, 0);
    SoftBusFree(buf);
    SoftBusFree(bufHead);
    ret = TransProxyUnPackRestErrMsg(nullptr, nullptr, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyParseMessageHeadTest002
 * @tc.desc: TransProxyParseMessageHead
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageHeadTest002, TestSize.Level1)
{
    char data[TEST_DATA_LEN] = { 0x11, 0x22, 0x33, 0x44 };
    ProxyMessage msg;
    msg.msgHead.type = PROXYCHANNEL_MSG_TYPE_KEEPALIVE;

    int32_t ret = TransProxyParseMessageHead(data, TEST_DATA_LEN, &msg);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransProxyGetRemoteTest001
 * @tc.desc: test proxy get remote udid by bt mac.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyGetRemoteTest001, TestSize.Level1)
{
    char brMac[BT_MAC_LEN] = {0};
    char udid[UDID_BUF_LEN] = {0};
    int32_t ret = GetRemoteUdidByBtMac(brMac, udid, UDID_BUF_LEN);
    EXPECT_NE(SOFTBUS_OK, ret);

    uint8_t deviceIdHash[UDID_HASH_LEN] = {0};
    ret = GetRemoteBtMacByUdidHash(deviceIdHash, UDID_HASH_LEN, brMac, BT_MAC_LEN);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyGetAuthConnInfoTest001
 * @tc.desc: test proxy get auth conn info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyGetAuthConnInfoTest001, TestSize.Level1)
{
    ProxyMessage msg;
    AuthConnInfo connInfo;
    msg.connId = 1;
    int32_t ret = TransProxyGetAuthConnInfo(msg.connId, &connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyConvertBrConnInfoTest001
 * @tc.desc: test proxy convert br conn info to ble.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyConvertBrConnInfoTest001, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    int32_t ret = ConvertBrConnInfo2BleConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    connInfo.type = AUTH_LINK_TYPE_BR;
    ret = ConvertBrConnInfo2BleConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyConvertBleConnInfoTest001
 * @tc.desc: test proxy convert ble conn info to br.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyConvertBleConnInfoTest001, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    int32_t ret = ConvertBleConnInfo2BrConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    connInfo.type = AUTH_LINK_TYPE_BLE;
    ret = ConvertBleConnInfo2BrConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyGetAuthIdTest001
 * @tc.desc: test proxy get auth id by handshake msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyGetAuthIdTest001, TestSize.Level1)
{
    ProxyMessage msg;
    msg.connId = 1;
    msg.msgHead.cipher = 1;
    AuthHandle authHandle = { 0 };
    int32_t index = 1;
    int32_t ret = GetAuthIdByHandshakeMsg(msg.connId, msg.msgHead.cipher, &authHandle, index);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyUnpackInnerHandshakeMsgTest001
 * @tc.desc: test trans proxy unpack inner handshakemsg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackInnerHandshakeMsgTest001, TestSize.Level1)
{
    char msg[FAST_TRANS_DATASIZE] = {
        "{\
            \"ESSION_KEY\": \"sdadad\",\
            \"ENCRYPT\": 30,\
            \"MY_HANDLE_ID\": 22,\
            \"PEER_HANDLE_ID\": 25,\
        }"
    };
    cJSON *root = cJSON_ParseWithLength(msg, FAST_TRANS_DATASIZE);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    int32_t ret = TransProxyUnpackInnerHandshakeMsg(root, appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest001
 * @tc.desc: test trans proxy unpack inner handshakemsg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest001, TestSize.Level1)
{
    char msg[FAST_ARRAY_SIZE] = {
        "{\
            \"SESSION_KEY\": \"sdadad\",\
            \"PKG_NAME\": \"fdfdf\",\
            \"ENCRYPT\": 30,\
            \"MY_HANDLE_ID\": 55,\
            \"PEER_HANDLE_ID\": 69,\
            \"UID\": 111,\
            \"PID\": 5331,\
            \"ALGORITHM\": 66,\
            \"CRC\": 58,\
            \"BUSINESS_TYPE\": 4,\
            \"GROUP_ID\": \"10.11.11.11\",\
        }"
    };
    cJSON *root = cJSON_ParseWithLength(msg, FAST_TRANS_DATASIZE);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(root, appInfo, sessionKey, BASE64KEY);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: UnpackPackHandshakeMsgForFastDataTest001
 * @tc.desc: test unpack pack handshakemsg for fastdata.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, UnpackPackHandshakeMsgForFastDataTest001, TestSize.Level1)
{
    char msg[FAST_TRANS_DATASIZE] = {
        "{\
            \"ROUTE_TYPE\": 2,\
            \"FIRST_DATA\": \"10.11.11.11\",\
            \"FIRST_DATA_SIZE\": 256,\
        }"
    };
    cJSON *root = cJSON_ParseWithLength(msg, FAST_TRANS_DATASIZE);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    appInfo->encrypt = APP_INFO_FILE_FEATURES_SUPPORT;
    appInfo->algorithm = APP_INFO_ALGORITHM_AES_GCM_256;
    appInfo->crc = APP_INFO_FILE_FEATURES_NO_SUPPORT;
    int32_t ret = UnpackPackHandshakeMsgForFastData(appInfo, root);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: GetBrMacFromConnInfoTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given invalid len or null mac.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, GetBrMacFromConnInfoTest001, TestSize.Level1)
{
    char brMac[BT_MAC_LEN] = "testBrMac";
    uint32_t connId = 1;
    uint32_t len = 0;
    int32_t ret = GetBrMacFromConnInfo(connId, nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = GetBrMacFromConnInfo(connId, brMac, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    len = 20;
    ret = GetBrMacFromConnInfo(connId, brMac, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetBrMacFromConnInfoTest002
 * @tc.desc: Should return SOFTBUS_CONN_MANAGER_TYPE_NOT_SUPPORT when given unsupported conn type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, GetBrMacFromConnInfoTest002, TestSize.Level1)
{
    char brMac[BT_MAC_LEN] = "testBrMac";
    uint32_t connId = 1;
    uint32_t len = 10;
    int32_t ret = GetBrMacFromConnInfo(connId, brMac, len);
    EXPECT_EQ(SOFTBUS_CONN_MANAGER_TYPE_NOT_SUPPORT, ret);
}

/*
 * @tc.name: PackPlaintextMessageTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null message or datainfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackPlaintextMessageTest001, TestSize.Level1)
{
    ProxyMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyMessageHead), 0, sizeof(ProxyMessageHead));
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inLen = FAST_TRANS_DATASIZE;
    dataInfo.inData = (uint8_t *)TEST_FAST_TRANS_DATA;
    int32_t ret = PackPlaintextMessage(nullptr, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackPlaintextMessage(&msg, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackPlaintextMessage(&msg, &dataInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: PackHandshakeMsgForFastDataTest001
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR when given invalid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackHandshakeMsgForFastDataTest001, TestSize.Level1)
{
    char msg[FAST_TRANS_DATASIZE] = {
        "{\
            \"ROUTE_TYPE\": 2,\
            \"FIRST_DATA\": \"10.11.11.11\",\
            \"FIRST_DATA_SIZE\": 256,\
        }"
    };
    cJSON *root = cJSON_ParseWithLength(msg, FAST_TRANS_DATASIZE);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.fastTransDataSize = 1;
    int32_t ret = PackHandshakeMsgForFastData(&appInfo, root);
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);
    appInfo.fastTransDataSize = 0;
    ret = PackHandshakeMsgForFastData(&appInfo, root);
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest002
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR when given msg with only UID.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest003
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR when given msg with UID and PID only.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest003, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest004
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with UID, PID, and PKG_NAME.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest004, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest005
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with UID, PID, PKG_NAME, and SESSION_KEY.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest005, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest006
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with UID, PID, PKG_NAME, SESSION_KEY, and ENCRYPT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest006, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest007
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest007, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    (void)AddNumberToJsonObject(msg, "ALGORITHM", APP_INFO_ALGORITHM_AES_GCM_256);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest008
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with all fields except CRC.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest008, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    (void)AddNumberToJsonObject(msg, "ALGORITHM", APP_INFO_ALGORITHM_AES_GCM_256);
    (void)AddNumberToJsonObject(msg, "CRC", APP_INFO_FILE_FEATURES_NO_SUPPORT);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest009
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with all fields except BUSINESS_TYPE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest009, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    (void)AddNumberToJsonObject(msg, "ALGORITHM", APP_INFO_ALGORITHM_AES_GCM_256);
    (void)AddNumberToJsonObject(msg, "CRC", APP_INFO_FILE_FEATURES_NO_SUPPORT);
    (void)AddNumberToJsonObject(msg, "BUSINESS_TYPE", BUSINESS_TYPE_NOT_CARE);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest010
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with all fields except MY_HANDLE_ID.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest010, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    (void)AddNumberToJsonObject(msg, "ALGORITHM", APP_INFO_ALGORITHM_AES_GCM_256);
    (void)AddNumberToJsonObject(msg, "CRC", APP_INFO_FILE_FEATURES_NO_SUPPORT);
    (void)AddNumberToJsonObject(msg, "BUSINESS_TYPE", BUSINESS_TYPE_NOT_CARE);
    (void)AddNumberToJsonObject(msg, "MY_HANDLE_ID", -1);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackNormalHandshakeMsgTest011
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given msg with all fields.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackNormalHandshakeMsgTest011, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddNumberToJsonObject(msg, "UID", TEST_UID);
    (void)AddNumberToJsonObject(msg, "PID", TEST_PID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    (void)AddNumberToJsonObject(msg, "ENCRYPT", APP_INFO_FILE_FEATURES_SUPPORT);
    (void)AddNumberToJsonObject(msg, "ALGORITHM", APP_INFO_ALGORITHM_AES_GCM_256);
    (void)AddNumberToJsonObject(msg, "CRC", APP_INFO_FILE_FEATURES_NO_SUPPORT);
    (void)AddNumberToJsonObject(msg, "BUSINESS_TYPE", BUSINESS_TYPE_NOT_CARE);
    (void)AddNumberToJsonObject(msg, "MY_HANDLE_ID", -1);
    (void)AddNumberToJsonObject(msg, "PEER_HANDLE_ID", -1);
    int32_t ret = TransProxyUnpackNormalHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackAuthHandshakeMsgTest001
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_REQUEST_FAILED when given null msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackAuthHandshakeMsgTest001, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    cJSON *msg = nullptr;
    int32_t ret = TransProxyUnpackAuthHandshakeMsg(msg, &appInfo);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_REQUEST_FAILED, ret);
    EXPECT_EQ(nullptr, msg);
}

/*
 * @tc.name: TransProxyUnpackAuthHandshakeMsgTest002
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_PKG_FAILED when given msg missing PKG_NAME.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackAuthHandshakeMsgTest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddStringToJsonObject(msg, "REQUEST_ID", TEST_REQUEST_ID);
    int32_t ret = TransProxyUnpackAuthHandshakeMsg(msg, &appInfo);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_PKG_FAILED, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackAuthHandshakeMsgTest003
 * @tc.desc: Should return SOFTBUS_OK when given valid msg with PKG_NAME.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackAuthHandshakeMsgTest003, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddStringToJsonObject(msg, "REQUEST_ID", TEST_REQUEST_ID);
    (void)AddStringToJsonObject(msg, "PKG_NAME", TEST_PKGNAME);
    int32_t ret = TransProxyUnpackAuthHandshakeMsg(msg, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyUnpackInnerHandshakeMsgTest002
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when given invalid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackInnerHandshakeMsgTest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    char sessionKey[FAST_TRANS_DATASIZE] = {0};
    (void)strcpy_s(sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)AddStringToJsonObject(msg, "SESSION_KEY", TEST_SESSION_KEY);
    int32_t ret = TransProxyUnpackInnerHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    (void)strcpy_s(appInfo.sessionKey, TEST_CHANNEL_IDENTITY_LEN, TEST_SESSION_KEY);
    ret = TransProxyUnpackInnerHandshakeMsg(msg, &appInfo, sessionKey, FAST_TRANS_DATASIZE);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_Delete(msg);
}

/*
 * @tc.name: TransProxyParseD2DDataTest001
 * @tc.desc: test trans proxy parse .
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseD2DDataTest001, TestSize.Level1)
{
    int32_t len = 1;
    int32_t ret = TransProxyParseD2DData(nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    char data[] = "111111111";
    ret = TransProxyParseD2DData(data, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    len = 10;
    ret = TransProxyParseD2DData(data, len);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: UnpackProxyExternalMessageHeadTest101
 * @tc.desc: test unpack proxy external message head with invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, UnpackProxyExternalMessageHeadTest101, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};

    int32_t ret = UnpackProxyExternalMessageHead(nullptr, TEST_DATA_LEN, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = UnpackProxyExternalMessageHead(data, TEST_DATA_LEN, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = UnpackProxyExternalMessageHead(data, PROXY_CHANNEL_EXTERNAL_HEAD_LEN - 1, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: UnpackProxyExternalMessageHeadTest102
 * @tc.desc: test unpack proxy external message head success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, UnpackProxyExternalMessageHeadTest102, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};
    char *ptr = data;
    *ptr = 1;
    ptr += sizeof(uint8_t);
    *ptr = 1;
    ptr += sizeof(uint8_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)5);
    ptr += sizeof(uint16_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)6);
    ptr += sizeof(uint16_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)0);
    ptr += sizeof(uint16_t);
    *(uint64_t *)ptr = SoftBusLEtoBEll((uint64_t)7);

    int32_t ret = UnpackProxyExternalMessageHead(data, PROXY_CHANNEL_EXTERNAL_HEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(1, msg.msgHead.cipher);
    EXPECT_EQ(5, msg.msgHead.peerId);
    EXPECT_EQ(6, msg.msgHead.myId);
    EXPECT_EQ(0, msg.msgHead.reserved);
    EXPECT_EQ(7, msg.authHandle.authId);
    EXPECT_EQ(1, msg.dataLen);
}

/*
 * @tc.name: TransProxyParseMessageHeadTest101
 * @tc.desc: test parse proxy message head with invalid message len.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageHeadTest101, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};

    int32_t ret = TransProxyParseMessageHead(data, PROXY_CHANNEL_HEAD_LEN - 1, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyParseMessageHeadTest102
 * @tc.desc: test parse proxy message head success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageHeadTest102, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};
    char *ptr = data;
    *ptr = 1;
    ptr += sizeof(uint8_t);
    *ptr = 1;
    ptr += sizeof(uint8_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)5);
    ptr += sizeof(uint16_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)6);
    ptr += sizeof(uint16_t);
    *(uint16_t *)ptr = SoftBusLEtoBEs((uint16_t)0);

    int32_t ret = TransProxyParseMessageHead(data, PROXY_CHANNEL_HEAD_LEN + 1, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(1, msg.msgHead.cipher);
    EXPECT_EQ(5, msg.msgHead.peerId);
    EXPECT_EQ(6, msg.msgHead.myId);
    EXPECT_EQ(0, msg.msgHead.reserved);
    EXPECT_EQ(AUTH_INVALID_ID, msg.authHandle.authId);
    EXPECT_EQ(1, msg.dataLen);
}

/*
 * @tc.name: PackProxyExternalMessageHeadTest101
 * @tc.desc: test pack proxy external message head with insufficient buffer size.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackProxyExternalMessageHeadTest101, TestSize.Level1)
{
    ProxyExternalMessageHead msgHead;
    (void)memset_s(&msgHead, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    uint8_t buf[TEST_DATA_LEN] = {0};
    msgHead.type = 1;

    PackProxyExternalMessageHead(&msgHead, buf, PROXY_CHANNEL_EXTERNAL_HEAD_LEN - 1);
    EXPECT_EQ(0, buf[0]);
}

/*
 * @tc.name: PackProxyExternalMessageHeadTest102
 * @tc.desc: test pack proxy external message head success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackProxyExternalMessageHeadTest102, TestSize.Level1)
{
    ProxyExternalMessageHead msgHead;
    (void)memset_s(&msgHead, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    msgHead.type = 1;
    msgHead.cipher = 1;
    msgHead.myId = 5;
    msgHead.peerId = 6;
    msgHead.reserved = 0;
    msgHead.authId = 7;
    uint8_t buf[TEST_DATA_LEN] = {0};

    PackProxyExternalMessageHead(&msgHead, buf, TEST_DATA_LEN);
    EXPECT_EQ(1, buf[0]);
    EXPECT_EQ(1, buf[1]);
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)5), *(uint16_t *)(buf + sizeof(uint16_t)));
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)6), *(uint16_t *)(buf + sizeof(uint16_t) * 2));
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)0), *(uint16_t *)(buf + sizeof(uint16_t) * 3));
    EXPECT_EQ((uint64_t)SoftBusLEtoBEll((uint64_t)7), *(uint64_t *)(buf + sizeof(uint64_t)));
}

/*
 * @tc.name: TransProxyPackMessageHeadTest101
 * @tc.desc: test pack proxy message head with insufficient buffer size.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackMessageHeadTest101, TestSize.Level1)
{
    ProxyMessageHead msgHead;
    (void)memset_s(&msgHead, sizeof(ProxyMessageHead), 0, sizeof(ProxyMessageHead));
    uint8_t buf[TEST_DATA_LEN] = {0};
    msgHead.type = 1;

    TransProxyPackMessageHead(&msgHead, buf, PROXY_CHANNEL_HEAD_LEN - 1);
    EXPECT_EQ(0, buf[0]);
}

/*
 * @tc.name: TransProxyPackMessageHeadTest102
 * @tc.desc: test pack proxy message head success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackMessageHeadTest102, TestSize.Level1)
{
    ProxyMessageHead msgHead;
    (void)memset_s(&msgHead, sizeof(ProxyMessageHead), 0, sizeof(ProxyMessageHead));
    msgHead.type = 1;
    msgHead.cipher = 1;
    msgHead.myId = 5;
    msgHead.peerId = 6;
    msgHead.reserved = 0;
    uint8_t buf[TEST_DATA_LEN] = {0};

    TransProxyPackMessageHead(&msgHead, buf, TEST_DATA_LEN);
    EXPECT_EQ(1, buf[0]);
    EXPECT_EQ(1, buf[1]);
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)5), *(uint16_t *)(buf + sizeof(uint16_t)));
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)6), *(uint16_t *)(buf + sizeof(uint16_t) * 2));
    EXPECT_EQ((uint16_t)SoftBusLEtoBEs((uint16_t)0), *(uint16_t *)(buf + sizeof(uint16_t) * 3));
}

/*
 * @tc.name: TransParseMessageHeadTypeTest101
 * @tc.desc: test parse proxy message head type with invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransParseMessageHeadTypeTest101, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};

    int32_t ret = TransParseMessageHeadType(nullptr, TEST_DATA_LEN, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransParseMessageHeadType(data, TEST_DATA_LEN, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransParseMessageHeadType(data, 1, &msg);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransParseMessageHeadTypeTest102
 * @tc.desc: Should return SOFTBUS_OK when given valid version and type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransParseMessageHeadTypeTest102, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_HANDSHAKE);

    int32_t ret = TransParseMessageHeadType(data, TEST_DATA_LEN, &msg);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(PROXYCHANNEL_MSG_TYPE_HANDSHAKE, msg.msgHead.type);
}

/*
 * @tc.name: TransParseMessageHeadTypeTest103
 * @tc.desc: Should return SOFTBUS_TRANS_INVALID_MESSAGE_TYPE when version or type not supported.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransParseMessageHeadTypeTest103, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};

    data[0] = (char)((TEST_INVALID_HEAD_VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_HANDSHAKE);
    int32_t ret = TransParseMessageHeadType(data, TEST_DATA_LEN, &msg);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_MESSAGE_TYPE, ret);

    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_MAX);
    ret = TransParseMessageHeadType(data, TEST_DATA_LEN, &msg);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_MESSAGE_TYPE, ret);
}

/*
 * @tc.name: TransProxyPackMessageTest003
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when input data len is zero.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackMessageTest003, TestSize.Level1)
{
    ProxyMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyMessageHead), 0, sizeof(ProxyMessageHead));
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    char data[TEST_DATA_LEN] = {0};
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    dataInfo.inData = reinterpret_cast<uint8_t *>(data);
    dataInfo.inLen = 0;

    int32_t ret = TransProxyPackMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest014
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when message len not greater than head len.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest014, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};

    int32_t ret = TransProxyParseMessage(data, PROXY_CHANNEL_HEAD_LEN, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest015
 * @tc.desc: test parse proxy message with plaintext cipher success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest015, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_NORMAL);
    data[1] = 0;

    int32_t ret = TransProxyParseMessage(data, TEST_DATA_LEN, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(outMsg.data != nullptr);
    EXPECT_EQ(TEST_DATA_LEN - (int32_t)sizeof(ProxyMessageHead), outMsg.dataLen);
    SoftBusFree(outMsg.data);
}

/*
 * @tc.name: TransProxyParseMessageTest016
 * @tc.desc: Should return SOFTBUS_TRANS_INVALID_DATA_LENGTH when encrypted data len is too small.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest016, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_HANDSHAKE);
    data[1] = ENCRYPTED;

    int32_t ret = TransProxyParseMessage(
        data, PROXY_CHANNEL_HEAD_LEN + (int32_t)sizeof(uint32_t), &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest017
 * @tc.desc: Should return SOFTBUS_AUTH_NOT_FOUND when get auth id by handshake msg fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest017, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    outMsg.connId = TEST_NUMBER_SEVEN;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_HANDSHAKE);
    data[1] = ENCRYPTED;

    int32_t ret = TransProxyParseMessage(data, TEST_DATA_LEN, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_AUTH_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest018
 * @tc.desc: Should return SOFTBUS_AUTH_NOT_FOUND when get auth id by channel id fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest018, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    outMsg.connId = TEST_NUMBER_SEVEN;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_KEEPALIVE);
    data[1] = ENCRYPTED;

    int32_t ret = TransProxyParseMessage(data, TEST_DATA_LEN, &outMsg, &authHandle, false);
    EXPECT_EQ(SOFTBUS_AUTH_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyParseMessageTest019
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when decrypt external head message fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyParseMessageTest019, TestSize.Level1)
{
    ProxyMessage outMsg;
    (void)memset_s(&outMsg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    outMsg.connId = TEST_NUMBER_SEVEN;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    char data[TEST_DATA_LEN] = {0};
    data[0] = (char)((VERSION << VERSION_SHIFT) | PROXYCHANNEL_MSG_TYPE_HANDSHAKE);
    data[1] = ENCRYPTED;
    *(uint64_t *)(data + sizeof(uint64_t)) = SoftBusLEtoBEll((uint64_t)TEST_NUMBER_SEVEN);

    int32_t ret = TransProxyParseMessage(data, TEST_DATA_LEN, &outMsg, &authHandle, true);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
}

/*
 * @tc.name: SelectAuthTypeTest101
 * @tc.desc: test select auth type with tcp connection info success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, SelectAuthTypeTest101, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_TCP;
    const char *addr = "192.168.0.1";
    (void)strcpy_s(info.socketInfo.addr, sizeof(info.socketInfo.addr), addr);

    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_WIFI, connInfo.type);
    EXPECT_STREQ(addr, connInfo.info.ipInfo.ip);
}

/*
 * @tc.name: SelectAuthTypeTest102
 * @tc.desc: test select auth type with br connection info success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, SelectAuthTypeTest102, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BR;
    const char *brMac = "aa:bb:cc:dd:ee:ff";
    (void)strcpy_s(info.brInfo.brMac, sizeof(info.brInfo.brMac), brMac);

    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_BR, connInfo.type);
    EXPECT_STREQ(brMac, connInfo.info.brInfo.brMac);
}

/*
 * @tc.name: SelectAuthTypeTest103
 * @tc.desc: test select auth type with ble connection info success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, SelectAuthTypeTest103, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_BLE;
    const char *bleMac = "aa:bb:cc:dd:ee:ff";
    (void)strcpy_s(info.bleInfo.bleMac, sizeof(info.bleInfo.bleMac), bleMac);
    (void)memset_s(info.bleInfo.deviceIdHash, sizeof(info.bleInfo.deviceIdHash), 1,
        sizeof(info.bleInfo.deviceIdHash));
    info.bleInfo.protocol = BLE_COC;
    info.bleInfo.psm = 2;

    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_BLE, connInfo.type);
    EXPECT_STREQ(bleMac, connInfo.info.bleInfo.bleMac);
    EXPECT_EQ(0, memcmp(connInfo.info.bleInfo.deviceIdHash, info.bleInfo.deviceIdHash, UDID_HASH_LEN));
    EXPECT_EQ((int32_t)info.bleInfo.psm, connInfo.info.bleInfo.psm);
}

/*
 * @tc.name: SelectAuthTypeTest104
 * @tc.desc: test select auth type with sle connection info success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, SelectAuthTypeTest104, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = CONNECT_SLE;
    info.sleInfo.protocol = SLE_PORT;

    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(AUTH_LINK_TYPE_SLE, connInfo.type);
    EXPECT_EQ((int32_t)info.sleInfo.protocol, (int32_t)connInfo.info.sleInfo.protocol);
}

/*
 * @tc.name: SelectAuthTypeTest105
 * @tc.desc: Should return SOFTBUS_TRANS_UNEXPECTED_CONN_TYPE when given invalid conn type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, SelectAuthTypeTest105, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    info.type = (ConnectType)99;

    int32_t ret = SelectAuthType(&connInfo, &info);
    EXPECT_EQ(SOFTBUS_TRANS_UNEXPECTED_CONN_TYPE, ret);
}

/*
 * @tc.name: ConvertBrConnInfo2BleConnInfoTest101
 * @tc.desc: Should return fail when get remote udid by bt mac fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, ConvertBrConnInfo2BleConnInfoTest101, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_BR;
    (void)strcpy_s(connInfo.info.brInfo.brMac, BT_MAC_LEN, "aa:bb:cc:dd:ee:ff");

    int32_t ret = ConvertBrConnInfo2BleConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: ConvertBleConnInfo2BrConnInfoTest101
 * @tc.desc: Should return fail when get remote bt mac by udid hash fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, ConvertBleConnInfo2BrConnInfoTest101, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_BLE;
    (void)memset_s(connInfo.info.bleInfo.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);

    int32_t ret = ConvertBleConnInfo2BrConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: ConvertSleConnInfo2BleConnInfoTest101
 * @tc.desc: Should return fail when get remote udid by sle networkId fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, ConvertSleConnInfo2BleConnInfoTest101, TestSize.Level1)
{
    AuthConnInfo connInfo;
    (void)memset_s(&connInfo, sizeof(AuthConnInfo), 0, sizeof(AuthConnInfo));
    connInfo.type = AUTH_LINK_TYPE_SLE;

    int32_t ret = ConvertSleConnInfo2BleConnInfo(&connInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: GetRemoteUdidByBtMacTest101
 * @tc.desc: Should return fail when get network id by bt mac fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, GetRemoteUdidByBtMacTest101, TestSize.Level1)
{
    char udid[UDID_BUF_LEN] = {0};
    int32_t ret = GetRemoteUdidByBtMac("aa:bb:cc:dd:ee:ff", udid, UDID_BUF_LEN);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: GetRemoteBtMacByUdidHashTest101
 * @tc.desc: Should return fail when get network id by udid hash fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, GetRemoteBtMacByUdidHashTest101, TestSize.Level1)
{
    uint8_t udidHash[UDID_HASH_LEN] = {0};
    char brMac[BT_MAC_LEN] = {0};
    int32_t ret = GetRemoteBtMacByUdidHash(udidHash, UDID_HASH_LEN, brMac, BT_MAC_LEN);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: GetAuthIdReDecryptTest101
 * @tc.desc: Should return fail when get auth conn info fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, GetAuthIdReDecryptTest101, TestSize.Level1)
{
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    char data[TEST_DATA_LEN] = {0};
    msg.data = data;
    msg.dataLen = TEST_DATA_LEN;
    msg.connId = TEST_NUMBER_SEVEN;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    uint8_t decData[TEST_DATA_LEN] = {0};
    uint32_t decDataLen = TEST_DATA_LEN;

    int32_t ret = GetAuthIdReDecrypt(&authHandle, &msg, decData, &decDataLen);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyGetJsonObjectTest101
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR when required item is missing.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyGetJsonObjectTest101, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);

    int32_t ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyGetJsonObjectTest102
 * @tc.desc: test trans proxy get json object success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyGetJsonObjectTest102, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    (void)AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "dstSession");
    (void)AddNumberToJsonObject(root, TRANS_CAPABILITY, 1);

    int32_t ret = TransProxyGetJsonObject(root, &chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(APP_TYPE_NORMAL, chan.appInfo.appType);
    EXPECT_STREQ("33", chan.identity);
    EXPECT_STREQ("srcSession", chan.appInfo.peerData.sessionName);
    EXPECT_STREQ("dstSession", chan.appInfo.myData.sessionName);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest101
 * @tc.desc: Should return error when unpack handshake msg with invalid param or invalid json.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest101, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));

    int32_t ret = TransProxyUnpackHandshakeMsg(nullptr, &chan, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyUnpackHandshakeMsg("invalid json", nullptr, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    char msg[TEST_DATA_LEN] = "invalid json";
    ret = TransProxyUnpackHandshakeMsg(msg, &chan, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest102
 * @tc.desc: Should return SOFTBUS_PARSE_JSON_ERR when required base item is missing.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest102, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_AUTH);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);

    int32_t ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest103
 * @tc.desc: test unpack auth type handshake msg with request id and pkg name.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest103, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_AUTH);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    (void)AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "dstSession");
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    int32_t ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_REQUEST_FAILED, ret);
    cJSON_free(str);

    (void)AddStringToJsonObject(root, JSON_KEY_REQUEST_ID, "reqId");
    str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_PKG_FAILED, ret);
    cJSON_free(str);

    (void)AddStringToJsonObject(root, JSON_KEY_PKG_NAME, "pkgName");
    str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ("pkgName", chan.appInfo.peerData.pkgName);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest104
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_SESSIONKEY_FAILED when unpack inner msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest104, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_INNER);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    (void)AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "dstSession");
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);

    int32_t ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_HANDSHAKE_GET_SESSIONKEY_FAILED, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest105
 * @tc.desc: test unpack normal handshake msg with channel auth flag success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest105, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    (void)AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "dstSession");
    (void)AddNumberToJsonObject(root, JSON_KEY_UID, TEST_UID);
    (void)AddNumberToJsonObject(root, JSON_KEY_PID, TEST_PID);
    (void)AddStringToJsonObject(root, JSON_KEY_PKG_NAME, TEST_PKGNAME);
    (void)AddNumberToJsonObject(root, JSON_KEY_TRANS_FLAGS, TRANS_FLAG_HAS_CHANNEL_AUTH);
    (void)AddNumberToJsonObject(root, JSON_KEY_AUTH_SEQ, TEST_NUMBER_FIVE);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);

    int32_t ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_NUMBER_FIVE, chan.appInfo.authSeq);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeMsgTest106
 * @tc.desc: Should return SOFTBUS_DECRYPT_ERR when normal handshake session key decode fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeMsgTest106, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, JSON_KEY_TYPE, APP_TYPE_NORMAL);
    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    (void)AddStringToJsonObject(root, JSON_KEY_SRC_BUS_NAME, "srcSession");
    (void)AddStringToJsonObject(root, JSON_KEY_DST_BUS_NAME, "dstSession");
    (void)AddNumberToJsonObject(root, JSON_KEY_UID, TEST_UID);
    (void)AddNumberToJsonObject(root, JSON_KEY_PID, TEST_PID);
    (void)AddStringToJsonObject(root, JSON_KEY_PKG_NAME, TEST_PKGNAME);
    (void)AddStringToJsonObject(root, JSON_KEY_SESSION_KEY, TEST_SESSION_KEY);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);

    int32_t ret = TransProxyUnpackHandshakeMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackHandshakeAckMsgTest101
 * @tc.desc: Should return error when unpack handshake ack msg with invalid json or unknown channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackHandshakeAckMsgTest101, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));

    int32_t ret = TransProxyUnpackHandshakeAckMsg(nullptr, &chan, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    char badJson[TEST_DATA_LEN] = "invalid json";
    ret = TransProxyUnpackHandshakeAckMsg(badJson, &chan, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnpackHandshakeAckMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_free(str);

    (void)AddStringToJsonObject(root, JSON_KEY_IDENTITY, "33");
    (void)AddStringToJsonObject(root, JSON_KEY_DEVICE_ID, "deviceId");
    str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    chan.myId = TEST_MESSAGE_CHANNEL_ID * TEST_NUMBER_EIGHT;
    ret = TransProxyUnpackHandshakeAckMsg(str, &chan, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnPackHandshakeErrMsgTest101
 * @tc.desc: test unpack handshake err message success and missing err code.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnPackHandshakeErrMsgTest101, TestSize.Level1)
{
    char *msg = TransProxyPackHandshakeErrMsg(SOFTBUS_INVALID_PARAM);
    ASSERT_TRUE(msg != nullptr);
    int32_t errCode = SOFTBUS_OK;
    int32_t ret = TransProxyUnPackHandshakeErrMsg(msg, &errCode, (int32_t)strlen(msg) + 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, errCode);
    cJSON_free(msg);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, "ERROR_CODE", SOFTBUS_MEM_ERR);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnPackHandshakeErrMsg(str, &errCode, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnPackRestErrMsgTest101
 * @tc.desc: test unpack reset err message with ERROR_CODE item.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnPackRestErrMsgTest101, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_OK;
    int32_t ret = TransProxyUnPackRestErrMsg(nullptr, nullptr, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    char badJson[TEST_DATA_LEN] = "invalid json";
    ret = TransProxyUnPackRestErrMsg(badJson, &errCode, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, "ERROR_CODE", SOFTBUS_MEM_ERR);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnPackRestErrMsg(str, &errCode, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(SOFTBUS_MEM_ERR, errCode);
    cJSON_free(str);
    cJSON_Delete(root);

    root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    (void)AddNumberToJsonObject(root, "OTHER_KEY", SOFTBUS_MEM_ERR);
    str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnPackRestErrMsg(str, &errCode, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyUnpackIdentityTest101
 * @tc.desc: test pack then unpack identity message success and parse fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyUnpackIdentityTest101, TestSize.Level1)
{
    char identity[TEST_CHANNEL_IDENTITY_LEN] = "test identity";
    char outIdentity[TEST_CHANNEL_IDENTITY_LEN] = {0};
    char *msg = TransProxyPackIdentity(identity);
    ASSERT_TRUE(msg != nullptr);
    int32_t ret = TransProxyUnpackIdentity(
        msg, outIdentity, TEST_CHANNEL_IDENTITY_LEN, (int32_t)strlen(msg) + 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ(identity, outIdentity);
    cJSON_free(msg);

    char badJson[TEST_DATA_LEN] = "invalid json";
    ret = TransProxyUnpackIdentity(badJson, outIdentity, TEST_CHANNEL_IDENTITY_LEN, TEST_DATA_LEN);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON *root = cJSON_CreateObject();
    ASSERT_TRUE(root != nullptr);
    char *str = cJSON_PrintUnformatted(root);
    ASSERT_TRUE(str != nullptr);
    ret = TransProxyUnpackIdentity(str, outIdentity, TEST_CHANNEL_IDENTITY_LEN, (int32_t)strlen(str) + 1);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_free(str);
    cJSON_Delete(root);
}

/*
 * @tc.name: TransProxyPackHandshakeAckMsgTest101
 * @tc.desc: test pack handshake ack message with not care app type and mtu config.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, TransProxyPackHandshakeAckMsgTest101, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    chan.appInfo.appType = APP_TYPE_NOT_CARE;
    char *msg = TransProxyPackHandshakeAckMsg(&chan);
    EXPECT_EQ(nullptr, msg);

    chan.appInfo.appType = APP_TYPE_AUTH;
    chan.appInfo.peerData.dataConfig = 1;
    chan.appInfo.myData.dataConfig = FAST_ARRAY_SIZE;
    (void)strcpy_s(chan.identity, sizeof(chan.identity), "33");
    (void)strcpy_s(chan.appInfo.myData.deviceId, sizeof(chan.appInfo.myData.deviceId), "deviceId");
    (void)strcpy_s(chan.appInfo.myData.pkgName, sizeof(chan.appInfo.myData.pkgName), "pkgName");
    msg = TransProxyPackHandshakeAckMsg(&chan);
    ASSERT_TRUE(msg != nullptr);

    cJSON *check = cJSON_ParseWithLength(msg, strlen(msg) + 1);
    ASSERT_TRUE(check != nullptr);
    int32_t mtu = 0;
    EXPECT_TRUE(GetJsonObjectNumberItem(check, JSON_KEY_MTU_SIZE, &mtu));
    EXPECT_EQ(FAST_ARRAY_SIZE, mtu);
    cJSON_Delete(check);
    cJSON_free(msg);
}

/*
 * @tc.name: PackPlaintextExternalMessageTest101
 * @tc.desc: test pack plaintext external message with invalid param and success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackPlaintextExternalMessageTest101, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    char data[TEST_DATA_LEN] = {0};

    int32_t ret = PackPlaintextExternalMessage(nullptr, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackPlaintextExternalMessage(&msg, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    dataInfo.inData = reinterpret_cast<uint8_t *>(data);
    dataInfo.inLen = TEST_DATA_LEN;
    ret = PackPlaintextExternalMessage(&msg, &dataInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ASSERT_TRUE(dataInfo.outData != nullptr);
    EXPECT_EQ(ConnGetHeadSize() + PROXY_CHANNEL_EXTERNAL_HEAD_LEN + TEST_DATA_LEN, dataInfo.outLen);
    SoftBusFree(dataInfo.outData);
}

/*
 * @tc.name: PackEncryptedExternalMessageTest101
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when pack encrypted external message with invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackEncryptedExternalMessageTest101, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    char data[TEST_DATA_LEN] = {0};
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };

    int32_t ret = PackEncryptedExternalMessage(nullptr, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackEncryptedExternalMessage(&msg, authHandle, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = PackEncryptedExternalMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    dataInfo.inData = reinterpret_cast<uint8_t *>(data);
    ret = PackEncryptedExternalMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    dataInfo.inLen = TEST_DATA_LEN;
    ret = PackEncryptedExternalMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: PackEncryptedExternalMessageTest102
 * @tc.desc: Should return SOFTBUS_ENCRYPT_ERR when auth encrypt fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelMessageTest, PackEncryptedExternalMessageTest102, TestSize.Level1)
{
    ProxyExternalMessageHead msg;
    (void)memset_s(&msg, sizeof(ProxyExternalMessageHead), 0, sizeof(ProxyExternalMessageHead));
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    char data[TEST_DATA_LEN] = {0};
    dataInfo.inData = reinterpret_cast<uint8_t *>(data);
    dataInfo.inLen = TEST_DATA_LEN;
    AuthHandle authHandle = { .authId = TEST_NUMBER_FIVE, .type = AUTH_LINK_TYPE_WIFI };

    int32_t ret = PackEncryptedExternalMessage(&msg, authHandle, &dataInfo);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
}
} // namespace OHOS
