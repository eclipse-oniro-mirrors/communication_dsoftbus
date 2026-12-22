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
#include "securec.h"

#include "softbus_adapter_socket.h"
#include "softbus_common.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_feature_config.h"
#include "trans_inner.h"
#include "trans_inner_test_mock.h"

using namespace testing;
using namespace testing::ext;

const char *NETWORK_ID_PART2 = "ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF00ABCDEF0";
const char *SESSION_KEY_PART2 = "test_session_key";

#define TRANS_TEST_CHANNEL_ID 2048
#define TRANS_TEST_FD 100
#define TEST_DATA_LEN 40

namespace OHOS {
class TransInnerPart2Test : public testing::Test {
public:
    TransInnerPart2Test()
    {}
    ~TransInnerPart2Test()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransInnerPart2Test::SetUpTestCase(void)
{
    SoftbusConfigInit();
}

void TransInnerPart2Test::TearDownTestCase(void)
{
}

static int32_t TestInnerPart2MessageHandler(int32_t sessionId, const void *data, uint32_t dataLen)
{
    (void)sessionId;
    (void)data;
    (void)dataLen;
    return SOFTBUS_OK;
}

/*
 * @tc.name: ClientTransInnerProxyFirstSliceProcessTest001
 * @tc.desc: first slice of sub packets with valid session returns SOFTBUS_OK and caches slice data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransInnerPart2Test, ClientTransInnerProxyFirstSliceProcessTest001, TestSize.Level1)
{
    SessionInnerCallback Innerlistener = { 0 };
    Innerlistener.func = TestInnerPart2MessageHandler;
    InnerSessionInfo innerInfo = {
        .fd = TRANS_TEST_FD,
        .channelId = TRANS_TEST_CHANNEL_ID,
        .channelType = CHANNEL_TYPE_PROXY,
        .supportTlv = false,
        .listener = &Innerlistener,
    };
    InnerListInit();
    (void)memcpy_s(innerInfo.peerNetworkId, NETWORK_ID_BUF_LEN, NETWORK_ID_PART2, NETWORK_ID_BUF_LEN);
    (void)memcpy_s(innerInfo.sessionKey, SESSION_KEY_LENGTH, SESSION_KEY_PART2, SESSION_KEY_LENGTH);
    EXPECT_EQ(SOFTBUS_OK, InnerAddSession(&innerInfo));
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memcpy_s(appInfo.sessionKey, SESSION_KEY_LENGTH, SESSION_KEY_PART2, SESSION_KEY_LENGTH);
    NiceMock<TransInnerInterfaceMock> TransInnerMock;
    EXPECT_CALL(TransInnerMock, TransProxyGetAppInfoByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(appInfo), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransInnerMock, TransLaneMgrDelLane).WillRepeatedly(Return(SOFTBUS_OK));
    struct {
        SliceHead head;
        char data[TEST_DATA_LEN];
    } buf = { { 0 }, { 0 } };
    buf.head.priority = static_cast<int32_t>(SoftBusHtoLl(PROXY_CHANNEL_PRIORITY_MESSAGE));
    buf.head.sliceNum = static_cast<int32_t>(SoftBusHtoLl(2));
    buf.head.sliceSeq = static_cast<int32_t>(SoftBusHtoLl(0));
    int32_t ret = ProxyDataRecvHandler(TRANS_TEST_CHANNEL_ID, reinterpret_cast<const char *>(&buf), sizeof(buf));
    EXPECT_EQ(SOFTBUS_OK, ret);
    CloseSessionInner(TRANS_TEST_CHANNEL_ID);
    InnerListDeinit();
}

/*
 * @tc.name: ClientTransInnerProxyFirstSliceProcessTest002
 * @tc.desc: first slice of sub packets with sliceNum exceed max returns SOFTBUS_INVALID_DATA_HEAD
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransInnerPart2Test, ClientTransInnerProxyFirstSliceProcessTest002, TestSize.Level1)
{
    SessionInnerCallback Innerlistener = { 0 };
    Innerlistener.func = TestInnerPart2MessageHandler;
    InnerSessionInfo innerInfo = {
        .fd = TRANS_TEST_FD,
        .channelId = TRANS_TEST_CHANNEL_ID,
        .channelType = CHANNEL_TYPE_PROXY,
        .supportTlv = false,
        .listener = &Innerlistener,
    };
    InnerListInit();
    (void)memcpy_s(innerInfo.peerNetworkId, NETWORK_ID_BUF_LEN, NETWORK_ID_PART2, NETWORK_ID_BUF_LEN);
    (void)memcpy_s(innerInfo.sessionKey, SESSION_KEY_LENGTH, SESSION_KEY_PART2, SESSION_KEY_LENGTH);
    EXPECT_EQ(SOFTBUS_OK, InnerAddSession(&innerInfo));
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    (void)memcpy_s(appInfo.sessionKey, SESSION_KEY_LENGTH, SESSION_KEY_PART2, SESSION_KEY_LENGTH);
    NiceMock<TransInnerInterfaceMock> TransInnerMock;
    EXPECT_CALL(TransInnerMock, TransProxyGetAppInfoByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(appInfo), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransInnerMock, TransLaneMgrDelLane).WillRepeatedly(Return(SOFTBUS_OK));
    struct {
        SliceHead head;
        char data[TEST_DATA_LEN];
    } buf = { { 0 }, { 0 } };
    buf.head.priority = static_cast<int32_t>(SoftBusHtoLl(PROXY_CHANNEL_PRIORITY_MESSAGE));
    buf.head.sliceNum = static_cast<int32_t>(SoftBusHtoLl(INT32_MAX));
    buf.head.sliceSeq = static_cast<int32_t>(SoftBusHtoLl(0));
    int32_t ret = ProxyDataRecvHandler(TRANS_TEST_CHANNEL_ID, reinterpret_cast<const char *>(&buf), sizeof(buf));
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
    CloseSessionInner(TRANS_TEST_CHANNEL_ID);
    InnerListDeinit();
}

/*
 * @tc.name: TransInnerAddDataBufNodeTest004
 * @tc.desc: tcp_direct channel type inserts node successfully and duplicated channelId also succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransInnerPart2Test, TransInnerAddDataBufNodeTest004, TestSize.Level1)
{
    InnerListInit();
    int32_t ret = TransInnerAddDataBufNode(TRANS_TEST_CHANNEL_ID, TRANS_TEST_FD, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransInnerAddDataBufNode(TRANS_TEST_CHANNEL_ID, TRANS_TEST_FD, CHANNEL_TYPE_TCP_DIRECT);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ClientTransInnerDataBufDeinit();
    InnerListDeinit();
}

/*
 * @tc.name: TransInnerAddDataBufNodeTest005
 * @tc.desc: non tcp_direct channel types return ok without inserting, and batch inserts all succeed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransInnerPart2Test, TransInnerAddDataBufNodeTest005, TestSize.Level1)
{
    InnerListInit();
    int32_t ret = TransInnerAddDataBufNode(TRANS_TEST_CHANNEL_ID, TRANS_TEST_FD, CHANNEL_TYPE_AUTH);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransInnerAddDataBufNode(TRANS_TEST_CHANNEL_ID, TRANS_TEST_FD, CHANNEL_TYPE_UDP);
    EXPECT_EQ(SOFTBUS_OK, ret);
    const int32_t insertCount = 5;
    for (int32_t i = 0; i < insertCount; i++) {
        ret = TransInnerAddDataBufNode(TRANS_TEST_CHANNEL_ID + i, TRANS_TEST_FD, CHANNEL_TYPE_TCP_DIRECT);
        EXPECT_EQ(SOFTBUS_OK, ret);
    }
    ClientTransInnerDataBufDeinit();
    InnerListDeinit();
}

}
