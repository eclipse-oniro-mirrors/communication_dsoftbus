/*
 * Copyright (c) 2021-2023 Huawei Device Co., Ltd.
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

#include <gmock/gmock.h>
#include <securec.h>

#include "cJSON.h"
#include "lnn_lane_link.h"
#include "message_handler.h"
#include "session.h"
#include "softbus_adapter_mem.h"
#include "softbus_conn_manager.h"
#include "softbus_error_code.h"
#include "softbus_feature_config.h"
#include "softbus_json_utils.h"
#include "softbus_protocol_def.h"
#include "softbus_proxychannel_common.h"
#include "softbus_proxychannel_control.h"
#include "softbus_proxychannel_message.h"
#include "softbus_proxychannel_pipeline.c"
#include "softbus_proxychannel_session.h"
#include "softbus_proxychannel_transceiver.h"
#include "softbus_transmission_interface.h"
#include "softbus_utils.h"
#include "trans_channel_callback.h"
#include "trans_channel_manager.h"
#include "trans_log.h"

using namespace testing;
using namespace testing::ext;
using namespace std;

class SoftbusTransProxyPipelineInterface {
public:

    virtual cJSON *cJSON_CreateObject(void) = 0;
};

class SoftbusTransProxyPipelineMock : public SoftbusTransProxyPipelineInterface {
public:
    static SoftbusTransProxyPipelineMock &GetMockObj(void)
    {
        return *gmock_;
    }
    SoftbusTransProxyPipelineMock();
    ~SoftbusTransProxyPipelineMock();

    MOCK_METHOD(cJSON *, cJSON_CreateObject, (), (override));

private:
    static SoftbusTransProxyPipelineMock *gmock_;
};

SoftbusTransProxyPipelineMock *SoftbusTransProxyPipelineMock::gmock_;

SoftbusTransProxyPipelineMock::SoftbusTransProxyPipelineMock()
{
    gmock_ = this;
}

SoftbusTransProxyPipelineMock::~SoftbusTransProxyPipelineMock()
{
    gmock_ = nullptr;
}

cJSON *cJSON_CreateObject()
{
    return SoftbusTransProxyPipelineMock::GetMockObj().cJSON_CreateObject();
}

namespace OHOS {

#define TEST_CHANNEL_ID 1124
#define SLEEP_TIME 5

class SoftbusProxyChannelPipelineTest : public testing::Test {
public:
    SoftbusProxyChannelPipelineTest()
    {}
    ~SoftbusProxyChannelPipelineTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

static void OnDataReceived(int32_t channelId, const char *data, uint32_t len)
{
    (void)channelId;
    (void)data;
    (void)len;
}

static void OnDisconnected(int32_t channelId)
{
    (void)channelId;
}

void SoftbusProxyChannelPipelineTest::SetUpTestCase(void)
{
    LooperInit();
    TransProxyPipelineInit();
    ITransProxyPipelineListener listener = {
        .onDataReceived = OnDataReceived,
        .onDisconnected = OnDisconnected,
    };
    int32_t ret = TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, &listener);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

void SoftbusProxyChannelPipelineTest::TearDownTestCase(void) {}

static void testFunc(SoftBusMessage *msg)
{
    (void)msg;
}

static void OnProxyChannelOpened(int32_t channelRequestId, int32_t channelId)
{
    TRANS_LOGI(TRANS_TEST, "channelRequestId=%{public}d, channelId=%{public}d", channelRequestId, channelId);
    (void)channelRequestId;
    (void)channelId;
}

static void OnProxyChannelOpenFailed(int32_t channelRequestId, int32_t reason)
{
    (void)channelRequestId;
    (void)reason;
}

/**@
 * @tc.name: TransProxyPipelineGetChannelIdByNetworkIdTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null networkId.
 * @tc.desc: Should return INVALID_CHANNEL_ID when given invalid networkId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineGetChannelIdByNetworkIdTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    int32_t ret = TransProxyPipelineGetChannelIdByNetworkId(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineGetChannelIdByNetworkId(networkId);
    EXPECT_EQ(INVALID_CHANNEL_ID, ret);
}

/**
 * @tc.name: TransProxyPipelineGetUuidByChannelIdTest001
 * @tc.desc: test trans proxy pipeline get uuid by channelid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineGetUuidByChannelIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_TWO;
    char uuid[SESSIONKEYSIZE] = {0};
    int32_t ret = TransProxyPipelineGetUuidByChannelId(channelId, uuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/**
 * @tc.name: TransProxyPipelineCloseChannelTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null parameters.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineCloseChannelTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = false,
    };
    ITransProxyPipelineCallback channelCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };
    int32_t ret = TransProxyPipelineOpenChannel(TEST_NUMBER_THREE, nullptr, &option, &channelCallback);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineOpenChannel(TEST_NUMBER_THREE, networkId, nullptr, &channelCallback);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineOpenChannel(TEST_NUMBER_THREE, networkId, &option, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyPipelineCloseChannel(TEST_NUMBER_THREE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: TransProxyGetSessionKeyByChanIdTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null uuid.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyGetSessionKeyByChanIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_TEN;
    char uuid[SESSIONKEYSIZE] = {0};
    strcpy_s(uuid, SESSIONKEYSIZE, TEST_STRING_ELEVEN);

    int32_t ret = InnerSaveChannel(channelId, uuid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = InnerSaveChannel(channelId, nullptr);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_UUID, ret);
}

/**
  * @tc.name: TransProxyPipelineOnChannelOpenedTest001
  * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null uuid.
  * @tc.desc: Should return SOFTBUS_OK when given valid parameters.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelOpenedTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_TEN;
    char uuid[SESSIONKEYSIZE] = {0};
    strcpy_s(uuid, SESSIONKEYSIZE, TEST_STRING_ELEVEN);
    unsigned char isServer = 0;

    channelId = TEST_MESSAGE_CHANNEL_ID;
    int32_t ret = TransProxyPipelineOnChannelOpened(channelId, nullptr, isServer);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_UUID, ret);
}

/**
  * @tc.name: TransProxyPipelineOnChannelClosed001
  * @tc.desc: test proxy get appinfo by chanid.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelClosed001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_25;
    char uuid[SESSIONKEYSIZE] = {0};
    strcpy_s(uuid, SESSIONKEYSIZE, TEST_STRING_ELEVEN);
    char data[SESSIONKEYSIZE] = {0};
    strcpy_s(data, SESSIONKEYSIZE, TEST_STRING_ELEVEN);

    int32_t ret = InnerSaveChannel(channelId, uuid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransProxyPipelineOnMessageReceived(channelId, data, TEST_PKG_NAME_LEN);
    TransProxyPipelineOnChannelClosed(channelId);
}

/**
  * @tc.name: TransProxyReuseByChannelIdTest001
  * @tc.desc: Should return SOFTBUS_NOT_FIND when given invalid channelId.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyReuseByChannelIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_25;
    int32_t ret = TransProxyReuseByChannelId(channelId);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/**
  * @tc.name: TransProxyPipelineGenRequestIdTest001
  * @tc.desc: test generate a new requestid.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineGenRequestIdTest001, TestSize.Level1)
{
    int32_t ret = TransProxyPipelineGenRequestId();
    EXPECT_TRUE(ret);
}

/**
  * @tc.name: TransProxyPipelineSendMessageTest001
  * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given invalid data or msgType.
  * @tc.desc: Should return SOFTBUS_TRANS_PROXY_INVALID_CHANNEL_ID when given invalid parameters.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineSendMessageTest001, TestSize.Level1)
{
    int32_t channelId = 1;
    uint8_t data = 1;
    uint32_t dataLen = 9;
    TransProxyPipelineMsgType type = MSG_TYPE_CNT;
    int32_t ret = TransProxyPipelineSendMessage(channelId, nullptr, dataLen, type);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineSendMessage(channelId, &data, dataLen, type);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    type = MSG_TYPE_P2P_NEGO;
    ret = TransProxyPipelineSendMessage(channelId, &data, dataLen, type);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_INVALID_CHANNEL_ID, ret);
}

/**
  * @tc.name: TransProxyPipelineCloseChannelDelayTest001
  * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given invalid channelId.
  * @tc.desc: Should return SOFTBUS_OK when given valid channelId.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineCloseChannelDelayTest001, TestSize.Level1)
{
    int32_t channelId = INVALID_CHANNEL_ID;
    int32_t ret = TransProxyPipelineCloseChannelDelay(channelId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    channelId = TEST_CHANNEL_ID;
    ret = TransProxyPipelineCloseChannelDelay(channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
  * @tc.name: InnerOnChannelOpenedTest001
  * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given invalid channelId.
  * @tc.desc: Should return SOFTBUS_OK when given valid channelId.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, InnerOnChannelOpenedTest001, TestSize.Level1)
{
    int32_t channelId = INVALID_CHANNEL_ID;
    int32_t ret = TransProxyPipelineCloseChannelDelay(channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**
  * @tc.name: CompareByRequestIdTest001
  * @tc.desc: CompareByRequestId function test
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, CompareByRequestIdTest001, TestSize.Level1)
{
    struct PipelineChannelItem *item =
        static_cast<struct PipelineChannelItem *>(SoftBusCalloc(sizeof(struct PipelineChannelItem)));
    EXPECT_NE(item, nullptr);

    int32_t param = 1;
    item->requestId = 1;

    bool flag = CompareByRequestId(static_cast<const struct PipelineChannelItem *>(item), &param);
    EXPECT_EQ(flag, true);

    flag = CompareByUuid(static_cast<const struct PipelineChannelItem *>(item), &param);
    EXPECT_EQ(flag, false);
    SoftBusFree(item);
}

/**
  * @tc.name: TransProxyPipelineHandleMessageTest001
  * @tc.desc: TransProxyPipelineHandleMessage function test
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineHandleMessageTest001, TestSize.Level1)
{
    SoftBusMessage msg;
    (void)memset_s(&msg, sizeof(SoftBusMessage), 0, sizeof(SoftBusMessage));
    msg.FreeMessage = testFunc;
    msg.what = LOOPER_MSG_TYPE_OPEN_CHANNEL;
    msg.arg1 = 1;
    char *clone = static_cast<char *>(SoftBusCalloc(UUID_BUF_LEN));
    EXPECT_NE(clone, nullptr);
    const char *uid = "111"; // test value
    (void)strcpy_s(clone, UUID_BUF_LEN, uid);
    msg.obj = clone;
    TransProxyPipelineHandleMessage(&msg);

    msg.what = LOOPER_MSG_TYPE_CLOSE_CHANNEL_DELAY;
    TransProxyPipelineHandleMessage(&msg);

    msg.what = LOOPER_MSG_TYPE_ON_CHANNEL_OPEN_FAILED;
    TransProxyPipelineHandleMessage(&msg);

    msg.what = LOOPER_MSG_TYPE_ON_CHANNEL_OPENED;
    TransProxyPipelineHandleMessage(&msg);

    msg.what = static_cast<PipelineLooperMsgType>(5); // test value
    TransProxyPipelineHandleMessage(&msg);
}

/**
  * @tc.name: TransProxyPipelineOnChannelOpenedTest002
  * @tc.desc: TransProxyPipelineOnChannelOpened function test
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelOpenedTest002, TestSize.Level1)
{
    const char *uuid = "111111111"; // test value
    int32_t channelId = TEST_CHANNEL_ID;
    unsigned char isServer = 1;
    int32_t ret = TransProxyPipelineOnChannelOpened(channelId, uuid, isServer);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
  * @tc.name: TransProxyPipelineCloseChannelTest002
  * @tc.desc: TransProxyPipelineCloseChannel function test
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineCloseChannelTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    PipelineChannelItem item;
    (void)memset_s(&item, sizeof(PipelineChannelItem), 0, sizeof(PipelineChannelItem));
    item.requestId = 1;
    const char *uuid = "1111111111"; // test value

    int32_t ret = InnerSaveChannel(channelId, uuid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransProxyPipelineCloseChannel(channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/**
  * @tc.name: TransProxyPipelineOpenChannelTest002
  * @tc.desc: TransProxyPipelineOpenChannel function test
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOpenChannelTest002, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = false,
    };

    ITransProxyPipelineCallback channelCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };

    int32_t ret = TransProxyPipelineOpenChannel(TEST_NUMBER_THREE, networkId, &option, &channelCallback);
    EXPECT_EQ(ret, SOFTBUS_OK);
    sleep(SLEEP_TIME);
}

/**
  * @tc.name: TransProxyPipelineOnChannelOpenFailedTest001
  * @tc.desc: TransProxyPipelineOnChannelOpenFailed
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelOpenFailedTest001, TestSize.Level1)
{
    const char *uuid = "nfnwo385487wnfo2901";
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnChannelOpenFailed(3088, uuid));
}

/**
  * @tc.name: TransProxyPackHandshakeMsgTest001
  * @tc.desc: TransProxyPackHandshakeMsg
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPackHandshakeMsgTest001, TestSize.Level1)
{
    SoftbusTransProxyPipelineMock networkObj;
    EXPECT_CALL(networkObj, cJSON_CreateObject).WillOnce(Return(nullptr));

    char *ret = TransProxyPackHandshakeErrMsg(SOFTBUS_OK);
    EXPECT_EQ(ret, nullptr);
}

static bool g_pipelineDataFlag = false;
static int32_t g_pipelineOpenFailedReason = SOFTBUS_OK;

static void OnPipelineTestDataReceived(int32_t channelId, const char *data, uint32_t len)
{
    (void)channelId;
    (void)data;
    (void)len;
    g_pipelineDataFlag = true;
}

static void OnPipelineTestDisconnected(int32_t channelId)
{
    (void)channelId;
}

static void OnPipelineTestChannelOpened(int32_t channelRequestId, int32_t channelId)
{
    (void)channelRequestId;
    (void)channelId;
}

static void OnPipelineTestChannelOpenFailed(int32_t channelRequestId, int32_t reason)
{
    (void)channelRequestId;
    g_pipelineOpenFailedReason = reason;
}

/**
 * @tc.name: TransProxyPipelineRegisterListenerInvalidTest001
 * @tc.desc: Verify TransProxyPipelineRegisterListener rejects invalid type, null listener and null members.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineRegisterListenerInvalidTest001, TestSize.Level1)
{
    ITransProxyPipelineListener listener = {
        .onDataReceived = OnPipelineTestDataReceived,
        .onDisconnected = OnPipelineTestDisconnected,
    };
    int32_t ret = TransProxyPipelineRegisterListener(MSG_TYPE_INVALID, &listener);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_CNT, &listener);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_IP_PORT_EXCHANGE, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ITransProxyPipelineListener nullDataListener = {
        .onDataReceived = nullptr,
        .onDisconnected = OnPipelineTestDisconnected,
    };
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_IP_PORT_EXCHANGE, &nullDataListener);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ITransProxyPipelineListener nullDisListener = {
        .onDataReceived = OnPipelineTestDataReceived,
        .onDisconnected = nullptr,
    };
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_IP_PORT_EXCHANGE, &nullDisListener);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**
 * @tc.name: TransProxyPipelineRegisterListenerRepeatTest001
 * @tc.desc: Verify TransProxyPipelineRegisterListener covers repeat-overwrite and second free slot branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineRegisterListenerRepeatTest001, TestSize.Level1)
{
    ITransProxyPipelineListener listener = {
        .onDataReceived = OnPipelineTestDataReceived,
        .onDisconnected = OnPipelineTestDisconnected,
    };
    int32_t ret = TransProxyPipelineRegisterListener(MSG_TYPE_IP_PORT_EXCHANGE, &listener);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_IP_PORT_EXCHANGE, &listener);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ITransProxyPipelineListener originListener = {
        .onDataReceived = OnDataReceived,
        .onDisconnected = OnDisconnected,
    };
    ret = TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, &originListener);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: TransProxyPipelineOnMessageReceivedInvalidTest001
 * @tc.desc: Verify TransProxyPipelineOnMessageReceived returns early for null data, short len and unknown type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnMessageReceivedInvalidTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnMessageReceived(TEST_CHANNEL_ID, nullptr, TEST_PKG_NAME_LEN));

    uint32_t shortData = 0;
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnMessageReceived(
        TEST_CHANNEL_ID, reinterpret_cast<const char *>(&shortData), sizeof(uint32_t)));

    uint32_t unknownData[TEST_NUMBER_TWO] = { SoftBusHtoLl(MSG_TYPE_CNT), 0 };
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnMessageReceived(
        TEST_CHANNEL_ID, reinterpret_cast<const char *>(unknownData), sizeof(unknownData)));
}

/**
 * @tc.name: TransProxyPipelineOnMessageReceivedHitTest001
 * @tc.desc: Verify TransProxyPipelineOnMessageReceived dispatches data to matched listener.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnMessageReceivedHitTest001, TestSize.Level1)
{
    uint32_t data[TEST_NUMBER_TWO] = { SoftBusHtoLl(MSG_TYPE_IP_PORT_EXCHANGE), 0 };
    g_pipelineDataFlag = false;
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnMessageReceived(
        TEST_CHANNEL_ID, reinterpret_cast<const char *>(data), sizeof(data)));
    EXPECT_TRUE(g_pipelineDataFlag);
}

/**
 * @tc.name: TransProxyPipelineOpenChannelBleDirectTest001
 * @tc.desc: Verify TransProxyPipelineOpenChannel bleDirect branch depends on ConnBleDirectIsEnablePacked.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOpenChannelBleDirectTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = true,
    };
    ITransProxyPipelineCallback channelCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };
    int32_t ret = TransProxyPipelineOpenChannel(TEST_NUMBER_26, networkId, &option, &channelCallback);
    if (ConnBleDirectIsEnablePacked(BLE_COC)) {
        EXPECT_EQ(SOFTBUS_OK, ret);
    } else {
        EXPECT_EQ(SOFTBUS_FUNC_NOT_SUPPORT, ret);
    }
}

/**
 * @tc.name: TransProxyPipelineOpenChannelInvalidCbTest001
 * @tc.desc: Verify TransProxyPipelineOpenChannel rejects null callback members.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOpenChannelInvalidCbTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = false,
    };
    ITransProxyPipelineCallback nullOpenedCallback = {
        .onChannelOpened = nullptr,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };
    int32_t ret = TransProxyPipelineOpenChannel(TEST_NUMBER_26, networkId, &option, &nullOpenedCallback);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ITransProxyPipelineCallback nullFailedCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = nullptr,
    };
    ret = TransProxyPipelineOpenChannel(TEST_NUMBER_26, networkId, &option, &nullFailedCallback);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**
 * @tc.name: TransProxyPipelineOpenChannelNoInitTest001
 * @tc.desc: Verify TransProxyPipelineOpenChannel returns SOFTBUS_NO_INIT when manager is not inited.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOpenChannelNoInitTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = false,
    };
    ITransProxyPipelineCallback channelCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };
    atomic_store_explicit(&(g_manager.inited), false, std::memory_order_release);
    int32_t ret = TransProxyPipelineOpenChannel(TEST_NUMBER_26, networkId, &option, &channelCallback);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    atomic_store_explicit(&(g_manager.inited), true, std::memory_order_release);
}

/**
 * @tc.name: CreatePipeLineChannelItemTest001
 * @tc.desc: Verify CreatePipeLineChannelItem rejects null params and fills fields on success.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, CreatePipeLineChannelItemTest001, TestSize.Level1)
{
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    TransProxyPipelineChannelOption option = {
        .bleDirect = false,
    };
    ITransProxyPipelineCallback channelCallback = {
        .onChannelOpened = OnProxyChannelOpened,
        .onChannelOpenFailed = OnProxyChannelOpenFailed,
    };
    struct PipelineChannelItem *item = CreatePipeLineChannelItem(TEST_NUMBER_26, nullptr, &option, &channelCallback);
    EXPECT_EQ(nullptr, item);
    item = CreatePipeLineChannelItem(TEST_NUMBER_26, networkId, nullptr, &channelCallback);
    EXPECT_EQ(nullptr, item);
    item = CreatePipeLineChannelItem(TEST_NUMBER_26, networkId, &option, nullptr);
    EXPECT_EQ(nullptr, item);

    item = CreatePipeLineChannelItem(TEST_NUMBER_26, networkId, &option, &channelCallback);
    ASSERT_NE(nullptr, item);
    EXPECT_EQ(TEST_NUMBER_26, item->requestId);
    EXPECT_EQ(INVALID_CHANNEL_ID, item->channelId);
    EXPECT_STREQ(networkId, item->networkId);
    SoftBusFree(item);
}

/**
 * @tc.name: CreateOpenChannelMessageTest001
 * @tc.desc: Verify CreateOpenChannelMessage fills message fields correctly.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, CreateOpenChannelMessageTest001, TestSize.Level1)
{
    SoftBusMessage *msg = CreateOpenChannelMessage(TEST_NUMBER_26);
    ASSERT_NE(nullptr, msg);
    EXPECT_EQ(LOOPER_MSG_TYPE_OPEN_CHANNEL, msg->what);
    EXPECT_EQ((uint64_t)TEST_NUMBER_26, msg->arg1);
    EXPECT_EQ(&g_manager.handler, msg->handler);
    EXPECT_TRUE(msg->FreeMessage == TransProxyPipelineFreeMessage);
    TransProxyPipelineFreeMessage(msg);
}

/**
 * @tc.name: TransProxyPipelineFreeMessageTest001
 * @tc.desc: Verify TransProxyPipelineFreeMessage covers null msg, null obj and non-null obj branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineFreeMessageTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineFreeMessage(nullptr));

    SoftBusMessage *msg = (SoftBusMessage *)SoftBusCalloc(sizeof(SoftBusMessage));
    ASSERT_NE(nullptr, msg);
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineFreeMessage(msg));

    msg = (SoftBusMessage *)SoftBusCalloc(sizeof(SoftBusMessage));
    ASSERT_NE(nullptr, msg);
    msg->obj = SoftBusCalloc(UUID_BUF_LEN);
    ASSERT_NE(nullptr, msg->obj);
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineFreeMessage(msg));
}

/**
 * @tc.name: TransProxyPipelineReuseAndCloseChannelTest001
 * @tc.desc: Verify TransProxyReuseByChannelId and TransProxyPipelineCloseChannel ref count branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineReuseAndCloseChannelTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000;
    char uuid[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(uuid, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    int32_t ret = InnerSaveChannel(channelId, uuid);
    EXPECT_EQ(SOFTBUS_OK, ret);

    struct PipelineChannelItem item;
    (void)memset_s(&item, sizeof(struct PipelineChannelItem), 0, sizeof(struct PipelineChannelItem));
    item.channelId = channelId;
    EXPECT_TRUE(CompareByChannelId(&item, &channelId));
    int32_t otherId = channelId + 1;
    EXPECT_FALSE(CompareByChannelId(&item, &otherId));

    ret = TransProxyReuseByChannelId(channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransProxyReuseByChannelId(channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);

    char getUuid[SESSIONKEYSIZE] = {0};
    ret = TransProxyPipelineGetUuidByChannelId(channelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ(uuid, getUuid);

    ret = TransProxyPipelineCloseChannel(channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    (void)memset_s(getUuid, SESSIONKEYSIZE, 0, SESSIONKEYSIZE);
    ret = TransProxyPipelineGetUuidByChannelId(channelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyPipelineCloseChannel(channelId);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyPipelineGetUuidByChannelId(channelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/**
 * @tc.name: TransProxyInnerOpenProxyChannelBleDirectTest001
 * @tc.desc: Verify InnerOpenProxyChannel bleDirect branch deletes item and reports failure when open failed.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOpenProxyChannelBleDirectTest001, TestSize.Level1)
{
    struct PipelineChannelItem *item =
        (struct PipelineChannelItem *)SoftBusCalloc(sizeof(struct PipelineChannelItem));
    ASSERT_NE(nullptr, item);
    item->requestId = TEST_NUMBER_5000;
    (void)strcpy_s(item->networkId, NETWORK_ID_BUF_LEN, TEST_CHANNEL_INDENTITY);
    item->option.bleDirect = true;
    item->callback.onChannelOpened = OnPipelineTestChannelOpened;
    item->callback.onChannelOpenFailed = OnPipelineTestChannelOpenFailed;
    item->channelId = INVALID_CHANNEL_ID;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_manager.channels->lock));
    ListAdd(&g_manager.channels->list, &item->node);
    g_manager.channels->cnt++;
    (void)SoftBusMutexUnlock(&g_manager.channels->lock);

    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(InnerOpenProxyChannel(TEST_NUMBER_5000));
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_ID, g_pipelineOpenFailedReason);
}

static int32_t g_pipelineOpenedChannelId = INVALID_CHANNEL_ID;
static int32_t g_pipelineOpenedRequestId = INVALID_CHANNEL_ID;

static void OnPipelineTestChannelOpenedRecord(int32_t channelRequestId, int32_t channelId)
{
    g_pipelineOpenedRequestId = channelRequestId;
    g_pipelineOpenedChannelId = channelId;
}

/**
 * @tc.name: TransProxyInnerOnChannelOpenedServerTest001
 * @tc.desc: test InnerOnChannelOpened server side branch, save success and save fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOnChannelOpenedServerTest001, TestSize.Level1)
{
    int32_t channelId = 60101;
    char uuid[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(uuid, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpened(channelId, uuid, 1));

    char getUuid[SESSIONKEYSIZE] = {0};
    int32_t ret = TransProxyPipelineGetUuidByChannelId(channelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_STREQ(uuid, getUuid);
    (void)TransProxyPipelineCloseChannel(channelId);

    char longUuid[UUID_BUF_LEN * TEST_NUMBER_TWO] = {0};
    (void)memset_s(longUuid, sizeof(longUuid), 'a', sizeof(longUuid) - 1);
    int32_t failChannelId = 60102;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpened(failChannelId, longUuid, 1));
    ret = TransProxyPipelineGetUuidByChannelId(failChannelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/**
 * @tc.name: TransProxyInnerOnChannelOpenedClientTest001
 * @tc.desc: test InnerOnChannelOpened client side branch, target found and not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOnChannelOpenedClientTest001, TestSize.Level1)
{
    int32_t channelId = 60103;
    struct PipelineChannelItem *item =
        (struct PipelineChannelItem *)SoftBusCalloc(sizeof(struct PipelineChannelItem));
    ASSERT_NE(nullptr, item);
    item->requestId = channelId;
    item->callback.onChannelOpened = OnPipelineTestChannelOpenedRecord;
    item->callback.onChannelOpenFailed = OnPipelineTestChannelOpenFailed;
    item->channelId = channelId;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_manager.channels->lock));
    ListAdd(&g_manager.channels->list, &item->node);
    g_manager.channels->cnt++;
    (void)SoftBusMutexUnlock(&g_manager.channels->lock);

    char uuid[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(uuid, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    g_pipelineOpenedRequestId = INVALID_CHANNEL_ID;
    g_pipelineOpenedChannelId = INVALID_CHANNEL_ID;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpened(channelId, uuid, 0));
    EXPECT_EQ(channelId, g_pipelineOpenedRequestId);
    EXPECT_EQ(channelId, g_pipelineOpenedChannelId);
    (void)TransProxyPipelineCloseChannel(channelId);

    int32_t unknownChannelId = 60104;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpened(unknownChannelId, uuid, 0));
}

/**
 * @tc.name: TransProxyInnerOnChannelOpenedStrcpyErrTest001
 * @tc.desc: test InnerOnChannelOpened client side branch, strcpy uuid failed.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOnChannelOpenedStrcpyErrTest001, TestSize.Level1)
{
    int32_t channelId = 60105;
    struct PipelineChannelItem *item =
        (struct PipelineChannelItem *)SoftBusCalloc(sizeof(struct PipelineChannelItem));
    ASSERT_NE(nullptr, item);
    item->requestId = channelId;
    item->callback.onChannelOpened = OnPipelineTestChannelOpened;
    item->callback.onChannelOpenFailed = OnPipelineTestChannelOpenFailed;
    item->channelId = channelId;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_manager.channels->lock));
    ListAdd(&g_manager.channels->list, &item->node);
    g_manager.channels->cnt++;
    (void)SoftBusMutexUnlock(&g_manager.channels->lock);

    char longUuid[UUID_BUF_LEN * TEST_NUMBER_TWO] = {0};
    (void)memset_s(longUuid, sizeof(longUuid), 'b', sizeof(longUuid) - 1);
    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpened(channelId, longUuid, 0));
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, g_pipelineOpenFailedReason);

    char getUuid[SESSIONKEYSIZE] = {0};
    int32_t ret = TransProxyPipelineGetUuidByChannelId(channelId, getUuid, SESSIONKEYSIZE);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);
}

/**
 * @tc.name: TransProxyInnerOnChannelOpenFailedTest001
 * @tc.desc: test InnerOnChannelOpenFailed branch, target found and not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOnChannelOpenFailedTest001, TestSize.Level1)
{
    int32_t channelId = 60106;
    struct PipelineChannelItem *item =
        (struct PipelineChannelItem *)SoftBusCalloc(sizeof(struct PipelineChannelItem));
    ASSERT_NE(nullptr, item);
    item->requestId = channelId;
    item->callback.onChannelOpened = OnPipelineTestChannelOpened;
    item->callback.onChannelOpenFailed = OnPipelineTestChannelOpenFailed;
    item->channelId = channelId;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_manager.channels->lock));
    ListAdd(&g_manager.channels->list, &item->node);
    g_manager.channels->cnt++;
    (void)SoftBusMutexUnlock(&g_manager.channels->lock);

    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpenFailed(channelId));
    EXPECT_EQ(SOFTBUS_TRANS_CHANNEL_OPEN_FAILED, g_pipelineOpenFailedReason);

    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(InnerOnChannelOpenFailed(channelId));
    EXPECT_EQ(SOFTBUS_OK, g_pipelineOpenFailedReason);
}

/**
 * @tc.name: TransProxyOpenNetWorkingChannelTest001
 * @tc.desc: test OpenNetWorkingChannel branch, target not found and invalid channelId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyOpenNetWorkingChannelTest001, TestSize.Level1)
{
    int32_t requestId = 60107;
    char networkId[SESSIONKEYSIZE] = {0};
    (void)strcpy_s(networkId, SESSIONKEYSIZE, TEST_CHANNEL_INDENTITY);
    LanePreferredLinkList preferred;
    (void)memset_s(&preferred, sizeof(LanePreferredLinkList), 0, sizeof(LanePreferredLinkList));
    ITransProxyPipelineCallback callback = {
        .onChannelOpened = OnPipelineTestChannelOpened,
        .onChannelOpenFailed = OnPipelineTestChannelOpenFailed,
    };
    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(OpenNetWorkingChannel(requestId, &callback, &preferred, networkId, NULL));
    EXPECT_EQ(SOFTBUS_OK, g_pipelineOpenFailedReason);

    struct PipelineChannelItem *item =
        (struct PipelineChannelItem *)SoftBusCalloc(sizeof(struct PipelineChannelItem));
    ASSERT_NE(nullptr, item);
    item->requestId = requestId;
    item->callback.onChannelOpened = OnPipelineTestChannelOpened;
    item->callback.onChannelOpenFailed = OnPipelineTestChannelOpenFailed;
    item->channelId = INVALID_CHANNEL_ID;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_manager.channels->lock));
    ListAdd(&g_manager.channels->list, &item->node);
    g_manager.channels->cnt++;
    (void)SoftBusMutexUnlock(&g_manager.channels->lock);

    g_pipelineOpenFailedReason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(OpenNetWorkingChannel(requestId, &callback, &preferred, networkId, NULL));
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_ID, g_pipelineOpenFailedReason);
}

/**
 * @tc.name: TransProxyPipelineInitRepeatTest001
 * @tc.desc: test TransProxyPipelineInit repeat init branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineInitRepeatTest001, TestSize.Level1)
{
    int32_t ret = TransProxyPipelineInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: TransProxyPipelineOnChannelClosedTest002
 * @tc.desc: test TransProxyPipelineOnChannelClosed branch, target channel not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelClosedTest002, TestSize.Level1)
{
    int32_t unknownChannelId = 60200; // test value
    EXPECT_NO_FATAL_FAILURE(TransProxyPipelineOnChannelClosed(unknownChannelId));
}

/**
 * @tc.name: CompareByUuidTest001
 * @tc.desc: CompareByUuid true and false branch, CompareByRequestId false branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, CompareByUuidTest001, TestSize.Level1)
{
    struct PipelineChannelItem *item =
        static_cast<struct PipelineChannelItem *>(SoftBusCalloc(sizeof(struct PipelineChannelItem)));
    ASSERT_NE(item, nullptr);
    const char *uuid = "testCompareUuid";
    (void)strcpy_s(item->uuid, UUID_BUF_LEN, uuid);
    EXPECT_TRUE(CompareByUuid(item, uuid));
    const char *otherUuid = "testCompareUuidOther";
    EXPECT_FALSE(CompareByUuid(item, otherUuid));
    (void)memset_s(item->uuid, UUID_BUF_LEN, 0, UUID_BUF_LEN);
    EXPECT_FALSE(CompareByUuid(item, uuid));

    int32_t param = 1;
    item->requestId = TEST_NUMBER_TWO;
    EXPECT_FALSE(CompareByRequestId(item, &param));
    SoftBusFree(item);
}

/**
 * @tc.name: TransProxyPipelineOnChannelOpenedTest003
 * @tc.desc: test TransProxyPipelineOnChannelOpened branch, copy uuid failed with overlong uuid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyPipelineOnChannelOpenedTest003, TestSize.Level1)
{
    int32_t channelId = 60201; // test value
    char longUuid[UUID_BUF_LEN * TEST_NUMBER_TWO] = {0};
    (void)memset_s(longUuid, sizeof(longUuid), 'c', sizeof(longUuid) - 1);
    int32_t ret = TransProxyPipelineOnChannelOpened(channelId, longUuid, 0);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
}

/**
 * @tc.name: TransProxyInnerOpenProxyChannelNotFoundTest001
 * @tc.desc: test InnerOpenProxyChannel branch, requestId not found early return.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelPipelineTest, TransProxyInnerOpenProxyChannelNotFoundTest001, TestSize.Level1)
{
    int32_t unknownRequestId = 60202; // test value
    EXPECT_NO_FATAL_FAILURE(InnerOpenProxyChannel(unknownRequestId));
}
} // namespace OHOS
