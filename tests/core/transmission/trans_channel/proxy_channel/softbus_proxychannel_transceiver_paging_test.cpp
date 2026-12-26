/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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
#include "softbus_proxychannel_transceiver.h"
#include "softbus_proxychannel_transceiver.c"
#include "softbus_proxychannel_transceiver_paging_test_mock.h"

using namespace testing;
using namespace testing::ext;

#define TEST_CHANNEL_ID    1058
#define TEST_KEY_LEN       14
#define TEST_LEN           10
#define TEST_CONNECTION_ID 65542
#define TEST_SEQ           64
#define TEST_FOR_NUM       51
static const char *TEST_AUTH_KEY = "TEST_AUTH_KEY";

namespace OHOS {

class SoftbusProxyChannelTransceiverPagingTest : public testing::Test {
public:
    SoftbusProxyChannelTransceiverPagingTest()
    {}
    ~SoftbusProxyChannelTransceiverPagingTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void SoftbusProxyChannelTransceiverPagingTest::SetUpTestCase(void)
{
    ASSERT_EQ(SOFTBUS_OK, LooperInit());
    ASSERT_EQ(SOFTBUS_OK, TransProxyLoopInit());
    g_proxyPagingWaitList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyPagingWaitList != nullptr);
}

void SoftbusProxyChannelTransceiverPagingTest::TearDownTestCase(void)
{
}

/**@
 * @tc.name: TransProxyPagingHandshakeMsgToLoopTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyPagingHandshakeMsgToLoopTest001, TestSize.Level1)
{
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    uint8_t *authKey = static_cast<uint8_t *>(SoftBusCalloc(TEST_KEY_LEN));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_PAGINGHANDSHAKE_MSG;
    msg->arg1 = TEST_CHANNEL_ID;
    msg->arg2 = 0;
    msg->obj = static_cast<void *>(const_cast<char *>(TEST_AUTH_KEY));
    (void)memcpy_s(static_cast<void *>(authKey), TEST_KEY_LEN, TEST_AUTH_KEY, TEST_KEY_LEN);
    TransProxyLoopMsgHandler(msg);
    SoftBusFree(msg);
    TransProxyPagingHandshakeMsgToLoop(TEST_CHANNEL_ID, nullptr, 0);
    TransProxyPagingHandshakeMsgToLoop(TEST_CHANNEL_ID, authKey, 0);
}

/**@
 * @tc.name: TransProxyParseMsgTypeTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyParseMsgTypeTest001, TestSize.Level1)
{
    uint8_t type = (PROXYCHANNEL_MSG_TYPE_MAX & FOUR_BIT_MASK) | (VERSION_SHIFT << VERSION_SHIFT);
    int32_t len = TEST_LEN;
    char *data = reinterpret_cast<char *>(&type);
    uint32_t connectionId = TEST_CONNECTION_ID;
    ConnModule moduleId = MODULE_PAGING_CONN;
    int64_t seq = TEST_SEQ;
    TransProxyOnDataReceived(connectionId, moduleId, seq, nullptr, len);
    TransProxyOnDataReceived(connectionId, moduleId, seq, data, len);
    moduleId = MODULE_PROXY_CHANNEL;
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransParseMessageHeadType).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    TransProxyOnDataReceived(connectionId, moduleId, seq, data, len);
    EXPECT_CALL(PagingMock, TransParseMessageHeadType).WillRepeatedly(Return(SOFTBUS_OK));
    TransProxyOnDataReceived(connectionId, moduleId, seq, data, len);
}

/**@
 * @tc.name: TransPagingWaitListenStatusTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransPagingWaitListenStatusTest001, TestSize.Level1)
{
    PagingWaitListenStatus status = PAGING_WAIT_LISTEN_LOAD_SA_FAIL;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransPagingWaitListenStatus(false, status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    status = PAGING_WAIT_LISTEN_DONE;
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    status = (PagingWaitListenStatus)-1;
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    status = (PagingWaitListenStatus)5;
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = DelWaitListenByFlag(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**@
 * @tc.name: CheckListenResultTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckListenResultTest001, TestSize.Level1)
{
    PagingWaitListenStatus status = PAGING_WAIT_LISTEN_DONE;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t num = TEST_FOR_NUM;
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = AddWaitListInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    PagingListenCheckInfo checkInfo1 = {
        .businessFlag = false,
        .channelId = TEST_CHANNEL_ID
    };
    CheckResultType res = CheckListenResult(&checkInfo1);
    EXPECT_EQ(WAIT_LISTEN_CHECK_INVALID, res);
    res = CheckListenResult(nullptr);
    EXPECT_EQ(WAIT_LISTEN_CHECK_INVALID, res);
    res = CheckListenResult(&checkInfo);
    EXPECT_EQ(WAIT_LISTEN_CHECK_RETRY, res);
    for (int i = 0; i <= num; i++) {
        (void)CheckListenResult(&checkInfo);
    }
    res = CheckListenResult(&checkInfo);
    EXPECT_EQ(WAIT_LISTEN_CHECK_TIMEOUT, res);
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    res = CheckListenResult(&checkInfo);
    EXPECT_EQ(WAIT_LISTEN_CHECK_SUCCESS, res);
    ret = DelWaitListenByFlag(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**@
 * @tc.name: CheckPagingListenTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckPagingListenTest001, TestSize.Level1)
{
    PagingListenCheckInfo *tmp = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmp != nullptr);
    tmp->businessFlag = false;
    tmp->channelId = TEST_CHANNEL_ID;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    CheckPagingListen(nullptr);
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransProxyGetChannelByCheckInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(PagingMock, TransPagingHasListenAndGetInfoPacked).WillRepeatedly(Return(true));
    EXPECT_CALL(PagingMock, TransProxyPagingChannelOpened).WillRepeatedly(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmp));
}

/**@
 * @tc.name: CheckPagingListenTest002
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckPagingListenTest002, TestSize.Level1)
{
    PagingListenCheckInfo *tmp = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmp != nullptr);
    tmp->businessFlag = true;
    tmp->channelId = TEST_CHANNEL_ID;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, LnnAsyncCallbackDelayHelper).WillOnce(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmp));
    PagingListenCheckInfo *tmpTest = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmpTest != nullptr);
    tmpTest->businessFlag = true;
    tmpTest->channelId = TEST_CHANNEL_ID;
    EXPECT_CALL(PagingMock, LnnAsyncCallbackDelayHelper).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(PagingMock, TransProxyGetChannelByCheckInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(PagingMock, TransPagingHasListenAndGetInfoPacked).WillRepeatedly(Return(true));
    EXPECT_CALL(PagingMock, TransProxyPagingChannelOpened).WillRepeatedly(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmpTest));
}

/**@
 * @tc.name: CheckPagingListenTest003
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckPagingListenTest003, TestSize.Level1)
{
    PagingWaitListenStatus status = PAGING_WAIT_LISTEN_DONE;
    PagingListenCheckInfo *tmp = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmp != nullptr);
    tmp->businessFlag = true;
    tmp->channelId = TEST_CHANNEL_ID;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransPagingWaitListenStatus(true, status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransProxyGetChannelByCheckInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(PagingMock, TransPagingHasListenAndGetInfoPacked).WillRepeatedly(Return(true));
    EXPECT_CALL(PagingMock, TransProxyPagingChannelOpened).WillRepeatedly(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmp));
}


/**@
 * @tc.name: CheckPagingListenTest004
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckPagingListenTest004, TestSize.Level1)
{
    PagingListenCheckInfo *tmp = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmp != nullptr);
    tmp->businessFlag = true;
    tmp->channelId = TEST_CHANNEL_ID;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransPagingWaitListenStatus(true, PAGING_WAIT_LISTEN_LOAD_SA_FAIL);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransProxyGetChannelByCheckInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(PagingMock, TransPagingHasListenAndGetInfoPacked).WillRepeatedly(Return(true));
    EXPECT_CALL(PagingMock, TransProxyPagingChannelOpened).WillRepeatedly(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmp));
}

/**@
 * @tc.name: CheckPagingListenTest005
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckPagingListenTest005, TestSize.Level1)
{
    PagingListenCheckInfo *tmp = static_cast<PagingListenCheckInfo *>(SoftBusCalloc(sizeof(PagingListenCheckInfo)));
    ASSERT_TRUE(tmp != nullptr);
    tmp->businessFlag = true;
    tmp->channelId = TEST_CHANNEL_ID;
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    int32_t ret = AddWaitListInfo(&checkInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t num = TEST_FOR_NUM;
    for (int i = 0; i <= num; i++) {
        (void)CheckListenResult(&checkInfo);
    }
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransProxyGetChannelByCheckInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(PagingMock, TransPagingHasListenAndGetInfoPacked).WillRepeatedly(Return(true));
    EXPECT_CALL(PagingMock, TransProxyPagingChannelOpened).WillRepeatedly(Return(SOFTBUS_OK));
    CheckPagingListen(static_cast<void *>(tmp));
}

/**@
 * @tc.name: TransCheckPagingListenStateTest001
 * @tc.desc: test proxy open proxy channel, use wrong param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransCheckPagingListenStateTest001, TestSize.Level1)
{
    PagingListenCheckInfo info = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, LnnAsyncCallbackDelayHelper).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransCheckPagingListenState(&info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_CALL(PagingMock, LnnAsyncCallbackDelayHelper).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = TransCheckPagingListenState(&info);
    EXPECT_EQ(SOFTBUS_TRANS_PAGING_ASYNC_FAIL, ret);
    ret = TransCheckPagingListenState(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**
 * @tc.name: TransProxyLoopMsgHandlerExTest001
 * @tc.desc: Verify TransProxyLoopMsgHandler default and Ex branches for invalid what and null authKey.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerExTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(nullptr));

    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = 0xFF;
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));

    msg->what = LOOP_PAGINGHANDSHAKE_MSG;
    msg->arg1 = TEST_CHANNEL_ID;
    msg->arg2 = TEST_KEY_LEN;
    msg->obj = nullptr;
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(msg);
}

/**
 * @tc.name: TransProxyLoopMsgHandlerNullObjTest001
 * @tc.desc: Verify TransProxyLoopMsgHandler returns early when chan obj is null for chan based messages.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerNullObjTest001, TestSize.Level1)
{
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    int32_t msgTypes[] = {
        LOOP_DISCONNECT_MSG, LOOP_OPENFAIL_MSG, LOOP_OPENCLOSE_MSG, LOOP_KEEPALIVE_MSG, LOOP_RESETPEER_MSG,
    };
    for (uint32_t i = 0; i < sizeof(msgTypes) / sizeof(msgTypes[0]); i++) {
        msg->what = msgTypes[i];
        msg->arg1 = 0;
        msg->arg2 = 0;
        msg->obj = nullptr;
        EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    }
    msg->what = LOOP_AUTHSTATECHECK_MSG;
    msg->arg1 = 0;
    msg->arg2 = 0;
    msg->obj = nullptr;
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(msg);
}

/**
 * @tc.name: TransProxyLoopMsgHandlerHandshakeTest001
 * @tc.desc: Verify TransProxyLoopMsgHandler LOOP_HANDSHAKE_MSG branch with unknown channelId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerHandshakeTest001, TestSize.Level1)
{
    int32_t *chanIdMsg = static_cast<int32_t *>(SoftBusCalloc(sizeof(int32_t)));
    ASSERT_TRUE(chanIdMsg != nullptr);
    *chanIdMsg = TEST_CHANNEL_ID;
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_HANDSHAKE_MSG;
    msg->obj = static_cast<void *>(chanIdMsg);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chanIdMsg);
    SoftBusFree(msg);
}

/**
 * @tc.name: TransProxyLoopMsgHandlerDisconnectTest001
 * @tc.desc: Verify TransProxyLoopMsgHandler LOOP_DISCONNECT_MSG branch with empty connection list.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerDisconnectTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_DISCONNECT_MSG;
    msg->arg1 = 0;
    msg->arg2 = 0;
    msg->obj = static_cast<void *>(chan);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chan);
    SoftBusFree(msg);
}

/**
 * @tc.name: TransProxyLoopMsgHandlerResetPeerTest001
 * @tc.desc: Verify TransProxyLoopMsgHandler LOOP_RESETPEER_MSG branch with non ble conn type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerResetPeerTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_RESETPEER_MSG;
    msg->obj = static_cast<void *>(chan);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chan);
    SoftBusFree(msg);
}

/**
 * @tc.name: TransProxyFreeLoopMsgTest001
 * @tc.desc: Verify TransProxyFreeLoopMsg covers null msg, null obj and non-null obj branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyFreeLoopMsgTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyFreeLoopMsg(nullptr));

    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    EXPECT_NO_FATAL_FAILURE(TransProxyFreeLoopMsg(msg));

    msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->obj = SoftBusCalloc(TEST_KEY_LEN);
    ASSERT_TRUE(msg->obj != nullptr);
    EXPECT_NO_FATAL_FAILURE(TransProxyFreeLoopMsg(msg));
}

/**
 * @tc.name: TransProxyCreateLoopMsgTest001
 * @tc.desc: Verify TransProxyCreateLoopMsg fills message fields correctly.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyCreateLoopMsgTest001, TestSize.Level1)
{
    char *data = static_cast<char *>(SoftBusCalloc(TEST_KEY_LEN));
    ASSERT_TRUE(data != nullptr);
    SoftBusMessage *msg = TransProxyCreateLoopMsg(LOOP_DISCONNECT_MSG, TEST_LEN, TEST_CONNECTION_ID, data);
    ASSERT_TRUE(msg != nullptr);
    EXPECT_EQ(LOOP_DISCONNECT_MSG, msg->what);
    EXPECT_EQ((uint64_t)TEST_LEN, msg->arg1);
    EXPECT_EQ((uint64_t)TEST_CONNECTION_ID, msg->arg2);
    EXPECT_EQ(&g_transLoopHandler, msg->handler);
    EXPECT_TRUE(msg->FreeMessage == TransProxyFreeLoopMsg);
    EXPECT_EQ(static_cast<void *>(data), msg->obj);
    TransProxyFreeLoopMsg(msg);
}

/**
 * @tc.name: TransProxyPostHandshakeMsgToLoopTest001
 * @tc.desc: Verify TransProxyPostHandshakeMsgToLoop posts handshake message successfully.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyPostHandshakeMsgToLoopTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyPostHandshakeMsgToLoop(TEST_CHANNEL_ID));
}

/**
 * @tc.name: TransProxyPostMsgToLoopNullParamTest001
 * @tc.desc: Verify post message functions cover null chan branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyPostMsgToLoopNullParamTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyPostKeepAliveMsgToLoop(nullptr));
    EXPECT_NO_FATAL_FAILURE(TransProxyPostOpenFailMsgToLoop(nullptr, SOFTBUS_INVALID_PARAM));
    EXPECT_NO_FATAL_FAILURE(TransProxyPostOpenClosedMsgToLoop(nullptr));
    EXPECT_NO_FATAL_FAILURE(TransProxyPostResetPeerMsgToLoop(nullptr));
    EXPECT_NO_FATAL_FAILURE(TransProxyPostDisConnectMsgToLoop(TEST_CONNECTION_ID, true, nullptr));
}

/**
 * @tc.name: TransProxyTransSendMsgFailTest001
 * @tc.desc: Verify TransProxyTransSendMsg returns error when connection is invalid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyTransSendMsgFailTest001, TestSize.Level1)
{
    /* ConnPostBytes 错误路径会接管并释放 buf，必须传堆内存，传栈数组会被 free 掉导致堆破坏 */
    uint8_t *buf = static_cast<uint8_t *>(SoftBusCalloc(TEST_LEN));
    ASSERT_TRUE(buf != nullptr);
    int32_t ret = TransProxyTransSendMsg(TEST_CONNECTION_ID, buf, TEST_LEN, 0, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = TransProxyTransSendMsg(TEST_CONNECTION_ID, nullptr, TEST_LEN, 0, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/**
 * @tc.name: TransProxyOnConnectEventTest001
 * @tc.desc: Verify TransProxyOnConnected and TransProxyOnDisConnect with null connInfo.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOnConnectEventTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyOnConnected(TEST_CONNECTION_ID, nullptr));
    EXPECT_NO_FATAL_FAILURE(TransProxyOnDisConnect(TEST_CONNECTION_ID, nullptr));
}

static void ResetConnectOptionPair(ConnectOption *itemOpt, ConnectOption *connOpt)
{
    (void)memset_s(itemOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)memset_s(connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
}

/**
 * @tc.name: CompareConnectOptionPagingTcpTest001
 * @tc.desc: Verify CompareConnectOption covers tcp and br branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CompareConnectOptionPagingTcpTest001, TestSize.Level1)
{
    ConnectOption itemOpt;
    ConnectOption connOpt;
    ResetConnectOptionPair(&itemOpt, &connOpt);

    itemOpt.type = CONNECT_TCP;
    connOpt.type = CONNECT_TCP;
    (void)strcpy_s(itemOpt.socketOption.addr, IP_LEN, "127.0.0.1");
    (void)strcpy_s(connOpt.socketOption.addr, IP_LEN, "127.0.0.1");
    itemOpt.socketOption.port = TEST_LEN;
    connOpt.socketOption.port = TEST_LEN;
    EXPECT_TRUE(CompareConnectOption(&itemOpt, &connOpt));
    connOpt.socketOption.port = TEST_LEN + 1;
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));
    connOpt.socketOption.port = TEST_LEN;
    (void)strcpy_s(connOpt.socketOption.addr, IP_LEN, "127.0.0.2");
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));

    ResetConnectOptionPair(&itemOpt, &connOpt);
    itemOpt.type = CONNECT_BR;
    connOpt.type = CONNECT_BR;
    (void)strcpy_s(itemOpt.brOption.brMac, BT_MAC_LEN, "11:22:33:44:55:66");
    (void)strcpy_s(connOpt.brOption.brMac, BT_MAC_LEN, "11:22:33:44:55:66");
    EXPECT_TRUE(CompareConnectOption(&itemOpt, &connOpt));
    (void)strcpy_s(connOpt.brOption.brMac, BT_MAC_LEN, "11:22:33:44:55:77");
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));
}

/**
 * @tc.name: CompareConnectOptionPagingBleTest001
 * @tc.desc: Verify CompareConnectOption covers ble and ble direct branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CompareConnectOptionPagingBleTest001, TestSize.Level1)
{
    ConnectOption itemOpt;
    ConnectOption connOpt;
    ResetConnectOptionPair(&itemOpt, &connOpt);

    itemOpt.type = CONNECT_BLE;
    connOpt.type = CONNECT_BLE;
    (void)strcpy_s(itemOpt.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    (void)strcpy_s(connOpt.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    itemOpt.bleOption.psm = TEST_LEN;
    connOpt.bleOption.psm = TEST_LEN;
    EXPECT_TRUE(CompareConnectOption(&itemOpt, &connOpt));
    connOpt.bleOption.psm = TEST_LEN + 1;
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));
    connOpt.bleOption.psm = TEST_LEN;
    (void)strcpy_s(connOpt.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:77");
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));

    ResetConnectOptionPair(&itemOpt, &connOpt);
    itemOpt.type = CONNECT_BLE_DIRECT;
    connOpt.type = CONNECT_BLE_DIRECT;
    (void)strcpy_s(itemOpt.bleDirectOption.networkId, NETWORK_ID_BUF_LEN, "testNetworkId");
    (void)strcpy_s(connOpt.bleDirectOption.networkId, NETWORK_ID_BUF_LEN, "testNetworkId");
    EXPECT_TRUE(CompareConnectOption(&itemOpt, &connOpt));
    (void)strcpy_s(connOpt.bleDirectOption.networkId, NETWORK_ID_BUF_LEN, "otherNetworkId");
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));
}

/**
 * @tc.name: CompareConnectOptionPagingSleTest001
 * @tc.desc: Verify CompareConnectOption covers sle direct and default branches.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CompareConnectOptionPagingSleTest001, TestSize.Level1)
{
    ConnectOption itemOpt;
    ConnectOption connOpt;
    ResetConnectOptionPair(&itemOpt, &connOpt);

    itemOpt.type = CONNECT_SLE_DIRECT;
    connOpt.type = CONNECT_SLE_DIRECT;
    (void)strcpy_s(itemOpt.sleDirectOption.networkId, NETWORK_ID_BUF_LEN, "testNetworkId");
    (void)strcpy_s(connOpt.sleDirectOption.networkId, NETWORK_ID_BUF_LEN, "testNetworkId");
    EXPECT_TRUE(CompareConnectOption(&itemOpt, &connOpt));
    (void)strcpy_s(connOpt.sleDirectOption.networkId, NETWORK_ID_BUF_LEN, "otherNetworkId");
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));

    ResetConnectOptionPair(&itemOpt, &connOpt);
    EXPECT_FALSE(CompareConnectOption(&itemOpt, &connOpt));
}

/**@
 * @tc.name: TransProxyOnDataReceivedD2dTest001
 * @tc.desc: test TransProxyOnDataReceived dispatch d2d message branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOnDataReceivedD2dTest001, TestSize.Level1)
{
    char data[TEST_LEN] = {0};
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransParseMessageHeadType)
        .WillOnce(Invoke([](char *buf, int32_t bufLen, ProxyMessage *msg) {
            (void)buf;
            (void)bufLen;
            msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_D2D;
            return SOFTBUS_OK;
        }));
    EXPECT_NO_FATAL_FAILURE(TransProxyOnDataReceived(
        TEST_CONNECTION_ID, MODULE_PROXY_CHANNEL, TEST_SEQ, data, TEST_LEN));
}

/**@
 * @tc.name: TransProxyOnDataReceivedPagingTest001
 * @tc.desc: test TransProxyOnDataReceived dispatch paging message branch, parse success and fail.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOnDataReceivedPagingTest001, TestSize.Level1)
{
    char data[TEST_LEN] = {0};
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, TransParseMessageHeadType)
        .WillRepeatedly(Invoke([](char *buf, int32_t bufLen, ProxyMessage *msg) {
            (void)buf;
            (void)bufLen;
            msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_PAGING_HANDSHAKE;
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(PagingMock, TransPagingParseMessage).WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(TransProxyOnDataReceived(
        TEST_CONNECTION_ID, MODULE_PROXY_CHANNEL, TEST_SEQ, data, TEST_LEN));
    EXPECT_CALL(PagingMock, TransPagingParseMessage).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_NO_FATAL_FAILURE(TransProxyOnDataReceived(
        TEST_CONNECTION_ID, MODULE_PROXY_CHANNEL, TEST_SEQ, data, TEST_LEN));
}

/**@
 * @tc.name: TransProxyLoopMsgHandlerOpenFailTest001
 * @tc.desc: test TransProxyLoopMsgHandler LOOP_OPENFAIL_MSG branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerOpenFailTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_CHANNEL_ID;
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_OPENFAIL_MSG;
    msg->arg1 = SOFTBUS_TRANS_CHANNEL_OPEN_FAILED;
    msg->obj = static_cast<void *>(chan);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chan);
    SoftBusFree(msg);
}

/**@
 * @tc.name: TransProxyLoopMsgHandlerOpenCloseTest001
 * @tc.desc: test TransProxyLoopMsgHandler LOOP_OPENCLOSE_MSG branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerOpenCloseTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_CHANNEL_ID;
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_OPENCLOSE_MSG;
    msg->obj = static_cast<void *>(chan);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chan);
    SoftBusFree(msg);
}

/**@
 * @tc.name: TransProxyLoopMsgHandlerKeepaliveTest001
 * @tc.desc: test TransProxyLoopMsgHandler LOOP_KEEPALIVE_MSG branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerKeepaliveTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_CHANNEL_ID;
    chan->connId = TEST_CONNECTION_ID;
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_KEEPALIVE_MSG;
    msg->obj = static_cast<void *>(chan);
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(chan);
    SoftBusFree(msg);
}

/**@
 * @tc.name: TransProxyLoopMsgHandlerAuthStateCheckTest001
 * @tc.desc: test TransProxyLoopMsgHandler LOOP_AUTHSTATECHECK_MSG branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(
    SoftbusProxyChannelTransceiverPagingTest, TransProxyLoopMsgHandlerAuthStateCheckTest001, TestSize.Level1)
{
    SoftBusMessage *msg = static_cast<SoftBusMessage *>(SoftBusCalloc(sizeof(SoftBusMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->what = LOOP_AUTHSTATECHECK_MSG;
    msg->arg1 = 1;
    msg->arg2 = TEST_CHANNEL_ID;
    EXPECT_NO_FATAL_FAILURE(TransProxyLoopMsgHandler(msg));
    SoftBusFree(msg);
}

/**@
 * @tc.name: TransProxyConnExistProcLockFailTest001
 * @tc.desc: test TransProxyConnExistProc get proxy channel lock fail branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyConnExistProcLockFailTest001, TestSize.Level1)
{
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_TCP;
    int32_t ret = TransProxyConnExistProc(false, TEST_CHANNEL_ID, &connInfo);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/**@
 * @tc.name: TransProxyOpenNewConnChannelRepeatTest001
 * @tc.desc: test TransProxyOpenNewConnChannel tcp moduleId set and add conn item repeat branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOpenNewConnChannelRepeatTest001, TestSize.Level1)
{
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_TCP;
    (void)strcpy_s(connInfo.socketOption.addr, IP_LEN, "127.0.0.1");
    connInfo.socketOption.port = TEST_LEN;
    int32_t ret = TransProxyOpenNewConnChannel(PROXY, &connInfo, TEST_CHANNEL_ID);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CONN_REPEAT, ret);
}

/**@
 * @tc.name: TransProxyGetConnOptionByChanIdInvalidTest001
 * @tc.desc: test TransProxyGetConnOptionByChanId invalid param and get channel info fail branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(
    SoftbusProxyChannelTransceiverPagingTest, TransProxyGetConnOptionByChanIdInvalidTest001, TestSize.Level1)
{
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t ret = TransProxyGetConnOptionByChanId(TEST_CHANNEL_ID, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyGetConnOptionByChanId(TEST_CHANNEL_ID, &connOpt);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/**@
 * @tc.name: TransProxyNegoSessionKeyFailNoChanTest001
 * @tc.desc: test TransProxyNegoSessionKeyFail get channel fail branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyNegoSessionKeyFailNoChanTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyNegoSessionKeyFail(TEST_CHANNEL_ID, SOFTBUS_INVALID_PARAM));
}

/**@
 * @tc.name: TransProxyNegoSessionKeySuccNoChanTest001
 * @tc.desc: test TransProxyNegoSessionKeySucc get channel fail branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyNegoSessionKeySuccNoChanTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransProxyNegoSessionKeySucc(TEST_CHANNEL_ID));
}

/**@
 * @tc.name: TransProxyResetAndCloseConnForceFailTest001
 * @tc.desc: test TransProxyResetAndCloseConn ble force disconnect, get conn info fail fallback branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(
    SoftbusProxyChannelTransceiverPagingTest, TransProxyResetAndCloseConnForceFailTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->type = CONNECT_BLE;
    chan->appInfo.disconnectPolicy = DISCONNECT_POLICY_FORCE;
    chan->connId = TEST_CONNECTION_ID;
    EXPECT_NO_FATAL_FAILURE(TransProxyResetAndCloseConn(chan));
    SoftBusFree(chan);
}

/**@
 * @tc.name: CheckIsProxyAuthChannelPagingTest001
 * @tc.desc: test CheckIsProxyAuthChannel invalid param and list null branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelPagingTest001, TestSize.Level1)
{
    int32_t ret = CheckIsProxyAuthChannel(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/**@
 * @tc.name: CheckIsProxyAuthChannelListTest001
 * @tc.desc: test CheckIsProxyAuthChannel ble mac match and no match branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelListTest001, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *item = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(item != nullptr);
    (void)memset_s(&item->connInfo, sizeof(ConnectOption), 1, sizeof(ConnectOption));
    (void)strcpy_s(item->connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &item->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    int32_t ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND, ret);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListDelete(&item->node);
    g_proxyConnectionList->cnt--;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);
    SoftBusFree(item);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}

/**@
 * @tc.name: CheckIsProxyAuthChannelListTest002
 * @tc.desc: test CheckIsProxyAuthChannel deviceIdHash match branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelListTest002, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *item = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(item != nullptr);
    (void)memset_s(&item->connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(item->connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    (void)memset_s(item->connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &item->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    (void)memset_s(connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);
    int32_t ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListDelete(&item->node);
    g_proxyConnectionList->cnt--;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);
    SoftBusFree(item);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}

/**@
 * @tc.name: CheckIsProxyAuthChannelListTest003
 * @tc.desc: test CheckIsProxyAuthChannel sle address match branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelListTest003, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *item = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(item != nullptr);
    (void)memset_s(&item->connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(item->connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    (void)memset_s(item->connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);
    (void)strcpy_s(item->connInfo.sleOption.address, BT_MAC_LEN, "AA:BB:CC:DD:EE:FF");
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &item->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    (void)strcpy_s(connInfo.sleOption.address, BT_MAC_LEN, "AA:BB:CC:DD:EE:FF");
    int32_t ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListDelete(&item->node);
    g_proxyConnectionList->cnt--;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);
    SoftBusFree(item);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}

/**@
 * @tc.name: CheckIsProxyAuthChannelListTest004
 * @tc.desc: test CheckIsProxyAuthChannel multi peer item traversal branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelListTest004, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *itemFirst = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(itemFirst != nullptr);
    (void)memset_s(&itemFirst->connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(itemFirst->connInfo.bleOption.bleMac, BT_MAC_LEN, "33:44:55:66:77:88");
    (void)memset_s(itemFirst->connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, TEST_FOR_NUM, UDID_HASH_LEN);
    (void)strcpy_s(itemFirst->connInfo.sleOption.address, BT_MAC_LEN, "11:11:11:11:11:11");
    ProxyConnInfo *itemSecond = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(itemSecond != nullptr);
    (void)memset_s(&itemSecond->connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(itemSecond->connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    ListInit(&itemFirst->node);
    ListInit(&itemSecond->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &itemFirst->node);
    g_proxyConnectionList->cnt++;
    ListAdd(&g_proxyConnectionList->list, &itemSecond->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    int32_t ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListDelete(&itemFirst->node);
    g_proxyConnectionList->cnt--;
    ListDelete(&itemSecond->node);
    g_proxyConnectionList->cnt--;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);
    SoftBusFree(itemFirst);
    SoftBusFree(itemSecond);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}

/**@
 * @tc.name: CheckIsProxyAuthChannelListTest005
 * @tc.desc: test CheckIsProxyAuthChannel returns not found when ble mac, deviceIdHash
 *           and sle address all mismatch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CheckIsProxyAuthChannelListTest005, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *item = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(item != nullptr);
    (void)memset_s(&item->connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(item->connInfo.bleOption.bleMac, BT_MAC_LEN, "11:22:33:44:55:66");
    (void)memset_s(item->connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, 1, UDID_HASH_LEN);
    (void)strcpy_s(item->connInfo.sleOption.address, BT_MAC_LEN, "AA:BB:CC:DD:EE:FF");
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &item->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    (void)memset_s(connInfo.bleOption.deviceIdHash, UDID_HASH_LEN, TEST_FOR_NUM, UDID_HASH_LEN);
    (void)strcpy_s(connInfo.sleOption.address, BT_MAC_LEN, "11:11:11:11:11:11");
    int32_t ret = CheckIsProxyAuthChannel(&connInfo);
    EXPECT_EQ(SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND, ret);

    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListDelete(&item->node);
    g_proxyConnectionList->cnt--;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);
    SoftBusFree(item);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}

/**
 * @tc.name: CompareConnectOptionProtocolTest001
 * @tc.desc: Verify CompareConnectOption returns false when only protocol differs for tcp and ble.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, CompareConnectOptionProtocolTest001, TestSize.Level1)
{
    ConnectOption itemConnInfo;
    (void)memset_s(&itemConnInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));

    itemConnInfo.type = CONNECT_TCP;
    connInfo.type = CONNECT_TCP;
    (void)strcpy_s(itemConnInfo.socketOption.addr, IP_LEN, "127.0.0.1");
    (void)strcpy_s(connInfo.socketOption.addr, IP_LEN, "127.0.0.1");
    itemConnInfo.socketOption.port = TEST_LEN;
    connInfo.socketOption.port = TEST_LEN;
    itemConnInfo.socketOption.protocol = LNN_PROTOCOL_IP;
    connInfo.socketOption.protocol = LNN_PROTOCOL_BR;
    EXPECT_EQ(false, CompareConnectOption(&itemConnInfo, &connInfo));

    (void)memset_s(&itemConnInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    itemConnInfo.type = CONNECT_BLE;
    connInfo.type = CONNECT_BLE;
    (void)strcpy_s(itemConnInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    (void)strcpy_s(connInfo.bleOption.bleMac, BT_MAC_LEN, "22:33:44:55:66:77");
    itemConnInfo.bleOption.psm = TEST_LEN;
    connInfo.bleOption.psm = TEST_LEN;
    itemConnInfo.bleOption.protocol = BLE_GATT;
    connInfo.bleOption.protocol = BLE_COC;
    EXPECT_EQ(false, CompareConnectOption(&itemConnInfo, &connInfo));
}

/**
 * @tc.name: DelWaitListenByFlagNotFoundTest001
 * @tc.desc: Verify DelWaitListenByFlag returns not found when no matching check info exists.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, DelWaitListenByFlagNotFoundTest001, TestSize.Level1)
{
    PagingListenCheckInfo checkInfo = {
        .businessFlag = true,
        .channelId = TEST_CHANNEL_ID
    };
    /* 前序 CheckPagingListen 系列用例会残留同 key 的等待监听项，先全部清掉 */
    while (DelWaitListenByFlag(&checkInfo) == SOFTBUS_OK) {
    }
    int32_t ret = DelWaitListenByFlag(&checkInfo);
    EXPECT_EQ(SOFTBUS_TRANS_PAGING_WAIT_LISTEN_NOT_FOUND, ret);
}

/**
 * @tc.name: TransProxyOpenConnChannelInvalidIdTest001
 * @tc.desc: Verify TransProxyOpenConnChannel returns invalid channel id when id generate is exhausted.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOpenConnChannelInvalidIdTest001, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_TCP;
    int32_t channelId = INVALID_CHANNEL_ID;
    NiceMock<SoftbusProxychannelTransceiverPagingInterfaceMock> PagingMock;
    EXPECT_CALL(PagingMock, GenerateChannelId).WillOnce(Return(INVALID_CHANNEL_ID));
    int32_t ret = TransProxyOpenConnChannel(&appInfo, &connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_ID, ret);
}

/**
 * @tc.name: TransProxyOpenConnChannelCreateChanInfoFailTest001
 * @tc.desc: Verify TransProxyOpenConnChannel cleans up when TransProxyCreateChanInfo fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyOpenConnChannelCreateChanInfoFailTest001,
    TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ConnectOption connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connInfo.type = CONNECT_TCP;
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t ret = TransProxyOpenConnChannel(&appInfo, &connInfo, &channelId);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CREATE_CHANNEL_FAILED, ret);
}

/**
 * @tc.name: TransProxyResetAndCloseConnAuthSessionTest001
 * @tc.desc: Verify TransProxyResetAndCloseConn disconnects conn for IFusionCommAuthSession channel.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelTransceiverPagingTest, TransProxyResetAndCloseConnAuthSessionTest001, TestSize.Level1)
{
    g_proxyConnectionList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyConnectionList != nullptr);
    ProxyConnInfo *item = static_cast<ProxyConnInfo *>(SoftBusCalloc(sizeof(ProxyConnInfo)));
    ASSERT_TRUE(item != nullptr);
    item->connId = TEST_CONNECTION_ID;
    item->isServerSide = true;
    item->ref = 1;
    ListInit(&item->node);
    ASSERT_EQ(SOFTBUS_OK, SoftBusMutexLock(&g_proxyConnectionList->lock));
    ListAdd(&g_proxyConnectionList->list, &item->node);
    g_proxyConnectionList->cnt++;
    (void)SoftBusMutexUnlock(&g_proxyConnectionList->lock);

    ProxyChannelInfo *chan = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->type = CONNECT_TCP;
    chan->connId = TEST_CONNECTION_ID;
    chan->isServer = true;
    chan->isD2D = false;
    chan->deviceTypeIsWinpc = false;
    (void)strcpy_s(chan->appInfo.myData.sessionName,
        sizeof(chan->appInfo.myData.sessionName), "IFusionCommAuthSession");
    EXPECT_NO_FATAL_FAILURE(TransProxyResetAndCloseConn(chan));

    SoftBusFree(chan);
    DestroySoftBusList(g_proxyConnectionList);
    g_proxyConnectionList = NULL;
}
} // namespace OHOS

