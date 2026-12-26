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

#include "softbus_utils.h"
#include "softbus_feature_config.h"
#include "softbus_adapter_mem.h"

#include "message_handler.h"
#include "softbus_proxychannel_common.h"
#include "softbus_proxychannel_manager.h"
#include "softbus_proxychannel_manager.c"
#include "softbus_proxychannel_transceiver.h"
#include "softbus_proxychannel_transceiver.c"
#include "trans_channel_manager.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
#define TEST_VALID_CHANNEL_ID 1
#define TEST_INVALID_CHANNEL_ID (-1)
#define TEST_VALID_CONN_ID 1
#define TEST_INVALID_CONN_ID (-1)
#define TEST_VALID_SEQ 1
#define TEST_INVALID_SEQ (-1)
#define TEST_VALID_REQ 1
#define TEST_INVALID_REQ (-1)
#define TEST_VALID_AUTH_ID 1
#define TEST_INVALID_AUTH_ID (-1)
#define TEST_TIMEOUT 5
#define TEST_SLEEP_TIME 5000
#define TEST_ARR_INIT 0
#define TEST_FAST_DATA_SIZE 10
#define TEST_CHANNEL_ID 1024
#define TEST_USER_ID 100
#define TEST_TOKEN_ID 1111111
#define TEST_CALLING_PID 1234

static bool g_testProxyChannelOpenSuccessFlag = false;
static bool g_testProxyChannelOpenFailFlag = false;
static bool g_testProxyChannelClosedFlag = false;
static bool g_testProxyChannelReceiveFlag = false;

class SoftbusProxyChannelManagerExtTest : public testing::Test {
public:
    SoftbusProxyChannelManagerExtTest()
    {}
    ~SoftbusProxyChannelManagerExtTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp(void) override
    {}
    void TearDown(void) override
    {}
};

int32_t TestOnDataReceived(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType,
    TransReceiveData* receiveData)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)receiveData;
    g_testProxyChannelReceiveFlag = true;
    return SOFTBUS_OK;
}

int32_t TestOnChannelOpened(const char *pkgName, int32_t pid, const char *sessionName, const ChannelInfo *channel)
{
    (void)pkgName;
    (void)sessionName;
    (void)channel;
    (void)pid;
    g_testProxyChannelOpenSuccessFlag = true;
    return SOFTBUS_OK;
}

int32_t TestOnChannelClosed(const char *pkgName, int32_t pid,
    int32_t channelId, int32_t channelType, int32_t messageType)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)messageType;
    g_testProxyChannelClosedFlag = true;
    return SOFTBUS_OK;
}

int32_t TestOnChannelOpenFailed(const char *pkgName, int32_t pid, int32_t channelId,
    int32_t channelType, int32_t errCode)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)errCode;
    g_testProxyChannelOpenFailFlag = true;
    return SOFTBUS_OK;
}

int32_t TestGetUidAndPidBySessionName(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    (void)uid;
    (void)pid;
    return SOFTBUS_OK;
}

extern "C" {
int32_t TestGetPkgNameBySessionName(const char *sessionName, char *pkgName, uint16_t len)
{
    (void)sessionName;
    (void)pkgName;
    (void)len;
    return SOFTBUS_OK;
}
}

void SoftbusProxyChannelManagerExtTest::SetUpTestCase(void)
{
    SoftbusConfigInit();
    ASSERT_EQ(SOFTBUS_OK, LooperInit());
    ASSERT_EQ(SOFTBUS_OK, SoftBusTimerInit());

    IServerChannelCallBack callBack;
    callBack.OnChannelOpened = TestOnChannelOpened;
    callBack.OnChannelClosed = TestOnChannelClosed;
    callBack.OnChannelOpenFailed = TestOnChannelOpenFailed;
    callBack.OnDataReceived = TestOnDataReceived;
    callBack.OnQosEvent = nullptr;
    callBack.GetPkgNameBySessionName = TestGetPkgNameBySessionName;
    callBack.GetUidAndPidBySessionName = TestGetUidAndPidBySessionName;
    ASSERT_EQ(SOFTBUS_OK, TransProxyManagerInitInner(&callBack));
    ASSERT_EQ(SOFTBUS_OK, TransChannelResultLoopInit());
    // 初始化 trans 默认 loop，避免 PostOpenFailMsgToLoop 走空 looper
    ASSERT_EQ(SOFTBUS_OK, TransProxyLoopInit());
}

void SoftbusProxyChannelManagerExtTest::TearDownTestCase(void)
{
    TransProxyManagerDeinit();
}

static ProxyChannelInfo *BuildProxyChannelInfo(int32_t channelId, const char *identity, ProxyChannelStatus status)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    if (chan == nullptr) {
        return nullptr;
    }
    chan->authHandle.authId = channelId;
    chan->connId = channelId;
    chan->myId = channelId;
    chan->peerId = channelId;
    chan->reqId = channelId;
    chan->channelId = channelId;
    chan->seq = channelId;
    (void)strcpy_s(chan->identity, TEST_CHANNEL_IDENTITY_LEN, identity);
    chan->status = status;
    return chan;
}

/*
 * @tc.name: TransProxyGetLocalInfoTest001
 * @tc.desc: TransProxyGetLocalInfoTest001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetLocalInfoTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    int32_t ret = TransProxyGetLocalInfo(chan);
    EXPECT_NE(SOFTBUS_OK, ret);

    chan->appInfo.appType = APP_TYPE_INNER;
    ret = TransProxyGetLocalInfo(chan);
    EXPECT_NE(SOFTBUS_OK, ret);

    int16_t newChanId = 1;
    ConnectionInfo info;
    (void)memset_s(&info, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));

    info.type = CONNECT_TCP;
    ConstructProxyChannelInfo(chan, msg, newChanId, &info);
    info.type = CONNECT_BR;
    ConstructProxyChannelInfo(chan, msg, newChanId, &info);
    info.type = CONNECT_BLE;
    ConstructProxyChannelInfo(chan, msg, newChanId, &info);
    info.type = CONNECT_BLE_DIRECT;
    ConstructProxyChannelInfo(chan, msg, newChanId, &info);
    info.type = CONNECT_RAW_BLE_DIRECT;
    ConstructProxyChannelInfo(chan, msg, newChanId, &info);

    LnnEventBasicInfo lnnInfo;
    TransNotifyOffLine(nullptr);
    TransNotifyOffLine(&lnnInfo);
}

/*
 * @tc.name: TransProxyGetAppInfoTypeTest001
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE when given invalid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetAppInfoTypeTest001, TestSize.Level1)
{
    int16_t myId = 1;
    const char *identity = "test";
    AppType appType;
    int32_t ret = TransProxyGetAppInfoType(myId, identity, &appType);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);
}

/*
 * @tc.name: TransProxyGetAppInfoTypeTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when identity or appType is null.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetAppInfoTypeTest002, TestSize.Level1)
{
    int16_t myId = 1;
    AppType appType;
    int32_t ret = TransProxyGetAppInfoType(myId, nullptr, &appType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyGetAppInfoType(myId, "test", nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyCloseChannelByRequestIdTest001
 * @tc.desc: TransProxyCloseChannelByRequestId with requestId overflow should return early without crash.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyCloseChannelByRequestIdTest001, TestSize.Level1)
{
    uint32_t overflowReqId = (uint32_t)INT32_MAX + 1;
    EXPECT_NO_FATAL_FAILURE(TransProxyCloseChannelByRequestId(overflowReqId));
}

/*
 * @tc.name: TransProxySpecialUpdateChanInfoTest001
 * @tc.desc: Should return SOFTBUS_TRANS_NODE_NOT_FOUND when given invalid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySpecialUpdateChanInfoTest001, TestSize.Level1)
{
    ProxyChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    int32_t ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    channelInfo.channelId = TEST_MESSAGE_CHANNEL_ID;
    channelInfo.reqId = -1;
    channelInfo.isServer = -1;
    channelInfo.type = CONNECT_BR;
    channelInfo.status = -1;
    channelInfo.status = PROXY_CHANNEL_STATUS_HANDSHAKEING;
    channelInfo.connId = 1;
    ret = TransProxySpecialUpdateChanInfo(&channelInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
    channelInfo.type = CONNECT_TYPE_MAX;
    ret = TransProxySpecialUpdateChanInfo(&channelInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxySpecialUpdateChanInfoTest002
 * @tc.desc: Should return SOFTBUS_TRANS_NODE_NOT_FOUND when given invalid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySpecialUpdateChanInfoTest002, TestSize.Level1)
{
    ProxyChannelInfo channelInfo;
    (void)memset_s(&channelInfo, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    int32_t ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    channelInfo.channelId = TEST_VALID_CHANNEL_ID;
    channelInfo.reqId = 1;
    channelInfo.isServer = 1;
    channelInfo.type = CONNECT_BR;
    channelInfo.status = -1;
    channelInfo.status = PROXY_CHANNEL_STATUS_HANDSHAKEING;
    channelInfo.connId = 1;
    channelInfo.type = CONNECT_TYPE_MAX;
    ret = TransProxySpecialUpdateChanInfo(&channelInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxySpecialUpdateChanInfoTest003
 * @tc.desc: Should return SOFTBUS_TRANS_NODE_NOT_FOUND when given invalid parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySpecialUpdateChanInfoTest003, TestSize.Level1)
{
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);

    int32_t ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    channelInfo->channelId = TEST_VALID_CHANNEL_ID;
    channelInfo->reqId = 1;
    channelInfo->isServer = 1;
    channelInfo->type = CONNECT_BR;
    channelInfo->status = PROXY_CHANNEL_STATUS_HANDSHAKEING;
    channelInfo->connId = 1;
    channelInfo->type = CONNECT_TYPE_MAX;
    (void)strcpy_s(channelInfo->identity, sizeof(channelInfo->identity), TEST_CHANNEL_INDENTITY);

    ret = TransProxyAddChanItem(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransProxySpecialUpdateChanInfo(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    channelInfo->status = PROXY_CHANNEL_STATUS_PYH_CONNECTING;
    TransProxyDelChanByReqId(channelInfo->reqId, 1);
}

/*
 * @tc.name: TransProxyGetChanByChanIdTest001
 * @tc.desc: Should return SOFTBUS_TRANS_NODE_NOT_FOUND when given invalid parameters.
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null channelInfo.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetChanByChanIdTest001, TestSize.Level1)
{
    ProxyChannelInfo chan;
    (void)memset_s(&chan, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    int32_t chanId = 1;
    int32_t ret = TransProxyGetChanByChanId(chanId, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyGetChanByChanId(chanId, &chan);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyProcessDataConfigTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null appInfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessDataConfigTest001, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    int32_t ret = TransProxyProcessDataConfig(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    appInfo.peerData.dataConfig = 2;
    appInfo.myData.dataConfig = 1;
    ret = TransProxyProcessDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    appInfo.peerData.dataConfig = 0;
    ret = TransProxyProcessDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyProcessDataConfigTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null appInfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessDataConfigTest002, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    appInfo.peerData.dataConfig = 2;
    appInfo.myData.dataConfig = 1;
    int32_t ret = TransProxyProcessDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyFillDataConfigTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null appInfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyFillDataConfigTest001, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.appType = APP_TYPE_AUTH;
    int32_t ret = TransProxyFillDataConfig(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    appInfo.businessType = BUSINESS_TYPE_MESSAGE;
    appInfo.peerData.dataConfig = 2;
    appInfo.myData.dataConfig = 1;
    ret = TransProxyFillDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    appInfo.peerData.dataConfig = 0;
    ret = TransProxyFillDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyFillDataConfigTest002
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null appInfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyFillDataConfigTest002, TestSize.Level1)
{
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.appType = APP_TYPE_AUTH;
    appInfo.businessType = BUSINESS_TYPE_FILE;
    appInfo.peerData.dataConfig = 2;
    appInfo.myData.dataConfig = 1;
    int32_t ret = TransProxyFillDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    appInfo.peerData.dataConfig = 0;
    int32_t errorCode = SOFTBUS_OK;
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    TransProxyReportAuditEvent(chan, AUDIT_EVENT_PACKETS_ERROR, errorCode);
    ret = TransProxyFillDataConfig(&appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

#ifdef DSOFTBUS_FEATURE_PROXY_CHANNEL
/*
 * @tc.name: TransProxyFillChannelInfoTest001
 * @tc.desc: Should return SOFTBUS_INVALID_PARAM when given null appInfo.
 * @tc.desc: Should return SOFTBUS_OK when given valid parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyFillChannelInfoTest001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    EXPECT_TRUE(msg != nullptr);
    if (msg == nullptr) {
        ReleaseChannelInfo(chan);
        return;
    }
    chan->appInfo.appType = APP_TYPE_NORMAL;
    chan->appInfo.callingTokenId = TOKENID_NOT_SET;
    msg->data = TransProxyPackHandshakeMsg(chan);
    ASSERT_TRUE(msg->data != nullptr);
    msg->dataLen = strlen(msg->data) + 1;

    int32_t ret = TransProxyFillChannelInfo(msg, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyFillChannelInfo(msg, chan);
    EXPECT_EQ(SOFTBUS_CONN_MANAGER_TYPE_NOT_SUPPORT, ret);
    msg->msgHead.type = ENCRYPTED;
    ret = TransProxyFillChannelInfo(msg, chan);
    EXPECT_EQ(SOFTBUS_CONN_MANAGER_TYPE_NOT_SUPPORT, ret);
    ReleaseChannelInfo(chan);
    SoftBusFree(msg);
}
#endif

/*
 * @tc.name: TransProxySetAuthHandleByChanId001
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND when given invalid authId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetAuthHandleByChanId001, TestSize.Level1)
{
    int32_t channelId = TEST_MESSAGE_CHANNEL_ID;
    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };

    int32_t ret = TransProxySetAuthHandleByChanId(channelId, authHandle);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxySetAuthHandleByChanId002
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND when given invalid authId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetAuthHandleByChanId002, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_MESSAGE_CHANNEL_ID;
    chan->reqId = TEST_VALID_REQ;
    chan->status = PROXY_CHANNEL_STATUS_KEEPLIVEING;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    AuthHandle authHandle = { .authId = AUTH_INVALID_ID, .type = AUTH_LINK_TYPE_WIFI };
    ret = TransProxySetAuthHandleByChanId(TEST_MESSAGE_CHANNEL_ID, authHandle);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransProxyDelChanByChanId(TEST_MESSAGE_CHANNEL_ID);
}

/*
 * @tc.name: TransProxyHandShakeUnpackErrMsg001
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND when given invalid authId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyHandShakeUnpackErrMsg001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    EXPECT_TRUE(msg != nullptr);
    if (msg == nullptr) {
        ReleaseChannelInfo(chan);
        return;
    }
    int32_t *errcode = nullptr;
    int32_t ret = TransProxyHandshakeUnpackErrMsg(chan, msg, errcode);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    chan->channelId = TEST_VALID_CHANNEL_ID;
    chan->myId = TEST_NUMBER_THREE;
    chan->peerId = TEST_NUMBER_TEN;
    msg->dataLen = TEST_NUMBER_TWENTY;
    int32_t code = SOFTBUS_OK;
    ret = TransProxyHandshakeUnpackErrMsg(chan, msg, &code);
    EXPECT_EQ(SOFTBUS_CREATE_JSON_ERR, ret);
    ReleaseChannelInfo(chan);
    SoftBusFree(msg);
}

/*
 * @tc.name: TransProxyHandShakeUnpackRightMsg001
 * @tc.desc: Should return SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND when given invalid authId.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyHandShakeUnpackRightMsg001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    EXPECT_TRUE(msg != nullptr);
    if (msg == nullptr) {
        ReleaseChannelInfo(chan);
        return;
    }

    chan->channelId = TEST_PARSE_MESSAGE_CHANNEL;
    chan->myId = TEST_NUMBER_THREE;
    chan->peerId = TEST_NUMBER_TEN;
    msg->dataLen = TEST_NUMBER_TWENTY;
    int32_t ret = TransProxyHandshakeUnpackRightMsg(chan, msg, SOFTBUS_OK);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ReleaseChannelInfo(chan);
    SoftBusFree(msg);
}

/*
 * @tc.name: TransProxyGetPrivilegeCloseList001
 * @tc.desc: TransProxyGetPrivilegeCloseList Test.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetPrivilegeCloseList001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyChannelInfo *chanTest = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chanTest != nullptr);
    chan->channelId = TEST_PARSE_MESSAGE_CHANNEL;
    chan->reqId = TEST_VALID_REQ;
    chan->status = PROXY_CHANNEL_STATUS_PYH_CONNECTING;
    chan->connId = TEST_VALID_CONN_ID;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = TEST_PARSE_MESSAGE_CHANNEL;

    uint64_t tokenId = 1;
    int32_t pid = 1;
    ListNode privilegeCloseList;
    ListInit(&privilegeCloseList);
    ret = TransProxyGetPrivilegeCloseList(nullptr, tokenId, pid);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyGetPrivilegeCloseList(&privilegeCloseList, tokenId, pid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransProxyDelByChannelId(channelId, chanTest);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(chanTest);
}

/*
 * @tc.name: TransDealProxyCheckCollabResult001
 * @tc.desc: TransDealProxyCheckCollabResult Test.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransDealProxyCheckCollabResult001, TestSize.Level1)
{
    int32_t channelId = TEST_VALID_CHANNEL_ID;
    int32_t ret = TransDealProxyCheckCollabResult(channelId, SOFTBUS_OK, TEST_CALLING_PID);
    EXPECT_EQ(SOFTBUS_TRANS_CHECK_PID_ERROR, ret);

    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyChannelInfo *chanTest = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chanTest != nullptr);
    chan->channelId = TEST_VALID_CHANNEL_ID;
    chan->reqId = TEST_VALID_REQ;
    chan->status = PROXY_CHANNEL_STATUS_PYH_CONNECTING;
    chan->connId = TEST_VALID_CONN_ID;
    ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransCheckChannelOpenToLooperDelay(channelId, CHANNEL_TYPE_PROXY, TEST_SLEEP_TIME);
    ret = TransDealProxyCheckCollabResult(channelId, SOFTBUS_OK, TEST_CALLING_PID);
    EXPECT_EQ(SOFTBUS_TRANS_CHECK_PID_ERROR, ret);

    ret = TransProxyDelByChannelId(channelId, chanTest);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(chanTest);
}

/*
 * @tc.name: TransDealProxyCheckCollabResult002
 * @tc.desc: TransDealProxyCheckCollabResult Test.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransDealProxyCheckCollabResult002, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    ProxyChannelInfo *chanTest = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chanTest != nullptr);
    chan->channelId = TEST_VALID_CHANNEL_ID;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransCheckChannelOpenToLooperDelay(TEST_VALID_CHANNEL_ID, CHANNEL_TYPE_PROXY, TEST_SLEEP_TIME);
    ret = TransDealProxyCheckCollabResult(TEST_VALID_CHANNEL_ID, SOFTBUS_TRANS_NODE_NOT_FOUND, TEST_CALLING_PID);
    EXPECT_EQ(SOFTBUS_TRANS_CHECK_PID_ERROR, ret);
    ret = TransProxyDelByChannelId(TEST_VALID_CHANNEL_ID, chanTest);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(chanTest);
}

/*
 * @tc.name: TransProxyPostResetPeerMsgToLoop001
 * @tc.desc: test TransProxyPostResetPeerMsgToLoop.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyPostResetPeerMsgToLoop001, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_VALID_CHANNEL_ID;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransProxyPostKeepAliveMsgToLoop(nullptr);
    TransProxyPostResetPeerMsgToLoop(nullptr);
    TransProxyPostOpenFailMsgToLoop(nullptr, SOFTBUS_TRANS_NODE_NOT_FOUND);

    ret = TransProxyCloseProxyChannel(TEST_VALID_CHANNEL_ID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyPostResetPeerMsgToLoop002
 * @tc.desc: test TransProxyPostResetPeerMsgToLoop.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyPostResetPeerMsgToLoop002, TestSize.Level1)
{
    ProxyChannelInfo *chan = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = TEST_VALID_CHANNEL_ID;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);
    TransProxyPostResetPeerMsgToLoop(nullptr);
    TransProxyPostOpenClosedMsgToLoop(nullptr);

    ret = TransProxyCloseProxyChannel(TEST_VALID_CHANNEL_ID);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyGetChannelCapaByChanId001
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetChannelCapaByChanId001, TestSize.Level1)
{
    int32_t channelId = 1124; // test value
    uint32_t channelCapability = 0;

    int32_t ret = TransProxyGetChannelCapaByChanId(channelId, &channelCapability);
    EXPECT_EQ(SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND, ret);

    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    channelInfo->channelId = channelId;
    channelInfo->reqId = 1;
    channelInfo->isServer = 1;
    channelInfo->status = PROXY_CHANNEL_STATUS_COMPLETED;
    channelInfo->connId = 1;
    channelInfo->type = CONNECT_TYPE_MAX;
    (void)strcpy_s(channelInfo->identity, sizeof(channelInfo->identity), TEST_CHANNEL_INDENTITY);

    ret = TransProxyAddChanItem(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyGetChannelCapaByChanId(channelId, &channelCapability);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxyDelChanByReqId(channelInfo->reqId, 1);
}

/*
 * @tc.name: TransProxySendHandShakeMsgWhenInner001
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySendHandShakeMsgWhenInner001, TestSize.Level1)
{
    uint32_t connId = 1;
    int32_t retCode = 1;

    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);

    channelInfo->appInfo.appType = APP_TYPE_AUTH;
    int32_t ret = TransProxySendHandShakeMsgWhenInner(connId, channelInfo, retCode);
    EXPECT_EQ(SOFTBUS_OK, ret);

    channelInfo->appInfo.appType = APP_TYPE_INNER;
    channelInfo->appInfo.fastTransData = static_cast<uint8_t *>(SoftBusCalloc(sizeof(uint8_t)));
    ASSERT_TRUE(channelInfo->appInfo.fastTransData != nullptr);
    channelInfo->appInfo.fastTransDataSize = 1;

    ret = TransProxySendHandShakeMsgWhenInner(connId, channelInfo, retCode);
    EXPECT_NE(SOFTBUS_OK, ret);

    SoftBusFree(static_cast<void *>(const_cast<uint8_t *>(channelInfo->appInfo.fastTransData)));
    SoftBusFree(channelInfo);
}

/*
 * @tc.name: TransServerProxyChannelOpened001
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransServerProxyChannelOpened001, TestSize.Level1)
{
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    int32_t proxyChannelId = 1111; // test value

    int32_t ret = TransServerProxyChannelOpened(channelInfo, &extra, proxyChannelId);
    EXPECT_NE(SOFTBUS_OK, ret);
    SoftBusFree(channelInfo);

    int32_t channelId = 1234; // test value
    ret = TransProxyUpdateReplyCnt(channelId);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransAsyncProxyChannelTask001
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransAsyncProxyChannelTask001, TestSize.Level1)
{
    int32_t channelId = 1124; // test value
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    int32_t ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    channelInfo->channelId = channelId;
    channelInfo->reqId = 1;
    channelInfo->isServer = 1;
    channelInfo->status = PROXY_CHANNEL_STATUS_COMPLETED;
    channelInfo->connId = 1;
    channelInfo->type = CONNECT_TYPE_MAX;
    channelInfo->appInfo.waitOpenReplyCnt = CHANNEL_OPEN_SUCCESS;
    (void)strcpy_s(channelInfo->identity, sizeof(channelInfo->identity), TEST_CHANNEL_INDENTITY);

    ret = TransProxyAddChanItem(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransAsyncProxyChannelTask(channelId);
    TransProxyDelChanByReqId(channelInfo->reqId, 1);
}

/*
 * @tc.name: TransAsyncProxyChannelTask002
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransAsyncProxyChannelTask002, TestSize.Level1)
{
    int32_t channelId = 1124; // test value
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    int32_t ret = TransProxySpecialUpdateChanInfo(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    channelInfo->channelId = channelId;
    channelInfo->reqId = 1;
    channelInfo->isServer = 1;
    channelInfo->status = PROXY_CHANNEL_STATUS_COMPLETED;
    channelInfo->connId = 1;
    channelInfo->type = CONNECT_TYPE_MAX;
    channelInfo->appInfo.waitOpenReplyCnt = LOOPER_REPLY_CNT_MAX;
    (void)strcpy_s(channelInfo->identity, sizeof(channelInfo->identity), TEST_CHANNEL_INDENTITY);
    int32_t reqId = channelInfo->reqId;

    ret = TransProxyAddChanItem(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransAsyncProxyChannelTask(channelId);
    TransProxyDelChanByReqId(reqId, 1);
}

/*
 * @tc.name: TransProxyUpdateBlePriority001
 * @tc.desc: test handshake uk msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUpdateBlePriority001, TestSize.Level1)
{
    AppInfo *appInfo = static_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    uint32_t connId = 1;
    int32_t channelId = 1111; // test value
    TransProxyUpdateBlePriority(channelId, connId, BLE_PRIORITY_HIGH);
    TransProxyUpdateBlePriority(channelId, connId, BLE_PRIORITY_LOW_POWER);
    TransProxyUpdateBlePriority(channelId, connId, BLE_PRIORITY_MAX);

    TransProxyOpenProxyChannelFail(channelId, appInfo, SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED);

    LnnEventBasicInfo info;
    info.event = LNN_EVENT_TYPE_MAX;
    TransNotifyOffLine(&info);

    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransProxyUpdateSinkAccessInfo001
 * @tc.desc: test update sink access info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUpdateSinkAccessInfo001, TestSize.Level1)
{
    AccessInfo accessInfo = {
        .userId = TEST_USER_ID,
        .localTokenId = TEST_TOKEN_ID,
        .businessAccountId = nullptr,
        .extraAccessInfo = nullptr,
    };
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t ret = TransProxyUpdateSinkAccessInfo(channelId, &accessInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransServerProxyChannelOpened002
 * @tc.desc: test trans proxy channel opened.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransServerProxyChannelOpened002, TestSize.Level1)
{
    TransEventExtra extra = { 0 };
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    int32_t channelId = TEST_SLEEP_TIME;
    channelInfo->channelId = channelId;
    channelInfo->connId = 1;

    int32_t ret = TransServerProxyChannelOpened(channelInfo, &extra, channelId);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);
    SoftBusFree(channelInfo);
}

/*
 * @tc.name: TransProxySendHandShakeMsgWhenInner002
 * @tc.desc: test trans proxy channel send handshake msg.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySendHandShakeMsgWhenInner002, TestSize.Level1)
{
    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);
    int32_t channelId = TEST_FAST_DATA_SIZE;
    channelInfo->channelId = channelId;
    channelInfo->connId = 1;

    int32_t ret = TransProxySendHandShakeMsgWhenInner(1, channelInfo, SOFTBUS_OK);
    EXPECT_EQ(SOFTBUS_OK, ret);
    channelInfo->appInfo.appType = APP_TYPE_INNER;
    ret = TransProxySendHandShakeMsgWhenInner(1, channelInfo, SOFTBUS_OK);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_PACKMSG_ERR, ret);
    SoftBusFree(channelInfo);
}

/*
 * @tc.name: TransProxyUpdateSinkAccessInfo002
 * @tc.desc: test update sink access info.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUpdateSinkAccessInfo002, TestSize.Level1)
{
    AccessInfo accessInfo = {
        .userId = 100,
        .localTokenId = TEST_TOKEN_ID,
        .businessAccountId = nullptr,
        .extraAccessInfo = nullptr,
    };

    ProxyChannelInfo *channelInfo = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(channelInfo != nullptr);

    int32_t channelId = TEST_CHANNEL_ID;
    channelInfo->channelId = channelId;
    channelInfo->reqId = 1;
    channelInfo->isServer = 1;
    channelInfo->status = PROXY_CHANNEL_STATUS_COMPLETED;
    channelInfo->connId = 1;
    channelInfo->type = CONNECT_TYPE_MAX;
    channelInfo->appInfo.myData.tokenType = ACCESS_TOKEN_TYPE_HAP;
    (void)strcpy_s(channelInfo->identity, sizeof(channelInfo->identity), TEST_CHANNEL_INDENTITY);
    int32_t ret = TransProxyAddChanItem(channelInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyUpdateSinkAccessInfo(channelId, &accessInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    channelInfo->appInfo.myData.tokenType = ACCESS_TOKEN_TYPE_NATIVE;
    ret = TransProxyUpdateSinkAccessInfo(channelId, &accessInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxyDelChanByReqId(channelInfo->reqId, 1);
}

/*
 * @tc.name: TransProxySetDisconnectPolicyTest001
 * @tc.desc: test TransProxySetDisconnectPolicy with invalid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetDisconnectPolicyTest001, TestSize.Level1)
{
    int32_t ret = TransProxySetDisconnectPolicy(-1, DISCONNECT_POLICY_DEFAULT);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransProxySetDisconnectPolicy(1, DISCONNECT_POLICY_BUTT);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransProxySetDisconnectPolicyTest002
 * @tc.desc: test TransProxySetDisconnectPolicy with channel not found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetDisconnectPolicyTest002, TestSize.Level1)
{
    int32_t ret = TransProxySetDisconnectPolicy(99999, DISCONNECT_POLICY_FORCE);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
}

/*
 * @tc.name: TransProxyProcessHandshakeAckMsgTest001
 * @tc.desc: test TransProxyProcessHandshakeAckMsg when channel is not in list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessHandshakeAckMsgTest001, TestSize.Level1)
{
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE_ACK;
    msg->msgHead.myId = TEST_RESET_MESSAGE_CHANNEL_ID + 500;
    msg->msgHead.peerId = TEST_RESET_MESSAGE_CHANNEL_ID + 501;
    g_testProxyChannelOpenFailFlag = false;
    g_testProxyChannelOpenSuccessFlag = false;

    TransProxyProcessHandshakeAckMsg(msg);
    EXPECT_FALSE(g_testProxyChannelOpenFailFlag);
    EXPECT_FALSE(g_testProxyChannelOpenSuccessFlag);
    SoftBusFree(msg);
}

/*
 * @tc.name: TransProxyProcessHandshakeAckMsgTest002
 * @tc.desc: test TransProxyProcessHandshakeAckMsg process error ack message branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessHandshakeAckMsgTest002, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 502;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE_ACK;
    msg->msgHead.myId = channelId;
    msg->msgHead.peerId = channelId;
    msg->data = TransProxyPackHandshakeErrMsg(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE);
    ASSERT_TRUE(msg->data != nullptr);
    msg->dataLen = strlen(msg->data) + 1;
    g_testProxyChannelOpenFailFlag = false;

    TransProxyProcessHandshakeAckMsg(msg);
    EXPECT_TRUE(g_testProxyChannelOpenFailFlag);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelId, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    SoftBusFree(msg->data);
    SoftBusFree(msg);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyProcessHandshakeAckMsgTest003
 * @tc.desc: test TransProxyProcessHandshakeAckMsg process right ack message branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessHandshakeAckMsgTest003, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 503;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ProxyChannelInfo *packChan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(packChan != nullptr);
    packChan->appInfo.appType = APP_TYPE_AUTH;

    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE_ACK;
    msg->msgHead.myId = channelId;
    msg->msgHead.peerId = channelId;
    msg->data = TransProxyPackHandshakeAckMsg(packChan);
    ASSERT_TRUE(msg->data != nullptr);
    msg->dataLen = strlen(msg->data) + 1;
    SoftBusFree(packChan);

    TransProxyProcessHandshakeAckMsg(msg);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelId, &info);
    ASSERT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(PROXY_CHANNEL_STATUS_COMPLETED, info.status);

    SoftBusFree(msg->data);
    SoftBusFree(msg);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyProcessHandshakeAuthMsgTest001
 * @tc.desc: test TransProxyProcessHandshakeAuthMsg when channel not found and without channel auth flag
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessHandshakeAuthMsgTest001, TestSize.Level1)
{
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE_AUTH;
    msg->msgHead.myId = TEST_RESET_MESSAGE_CHANNEL_ID + 504;
    msg->msgHead.peerId = TEST_RESET_MESSAGE_CHANNEL_ID + 504;

    // channel not in list, return directly
    TransProxyProcessHandshakeAuthMsg(msg);

    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 504;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    chan->appInfo.transFlag = 0;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    // transFlag does not contain TRANS_FLAG_HAS_CHANNEL_AUTH, return directly
    TransProxyProcessHandshakeAuthMsg(msg);

    SoftBusFree(msg);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyProcessHandshakeAuthMsgTest002
 * @tc.desc: test TransProxyProcessHandshakeAuthMsg with channel auth flag
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessHandshakeAuthMsgTest002, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 505;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    chan->appInfo.transFlag |= TRANS_FLAG_HAS_CHANNEL_AUTH;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_HANDSHAKE_AUTH;
    msg->msgHead.myId = channelId;
    msg->msgHead.peerId = channelId;

    TransProxyProcessHandshakeAuthMsg(msg);

    SoftBusFree(msg);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyProcessDataRecvTest001
 * @tc.desc: test TransProxyProcessDataRecv when channel not found and found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessDataRecvTest001, TestSize.Level1)
{
    char data[] = "testData";
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    msg->msgHead.type = PROXYCHANNEL_MSG_TYPE_NORMAL;
    msg->msgHead.myId = TEST_RESET_MESSAGE_CHANNEL_ID + 506;
    msg->msgHead.peerId = TEST_RESET_MESSAGE_CHANNEL_ID + 506;
    msg->data = data;
    msg->dataLen = strlen(data) + 1;
    g_testProxyChannelReceiveFlag = false;

    // channel not in list, return directly and do not receive data
    TransProxyProcessDataRecv(msg);
    EXPECT_FALSE(g_testProxyChannelReceiveFlag);

    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 506;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_NORMAL;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    g_testProxyChannelReceiveFlag = false;
    TransProxyProcessDataRecv(msg);
    EXPECT_TRUE(g_testProxyChannelReceiveFlag);

    SoftBusFree(msg);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyProcessErrMsgDirectTest001
 * @tc.desc: test TransProxyProcessErrMsg when channel not found and found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessErrMsgDirectTest001, TestSize.Level1)
{
    ProxyChannelInfo *info = reinterpret_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->myId = TEST_RESET_MESSAGE_CHANNEL_ID + 507;
    info->peerId = TEST_RESET_MESSAGE_CHANNEL_ID + 507;

    // channel not in list, return directly
    TransProxyProcessErrMsg(info, SOFTBUS_INVALID_PARAM);

    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 507;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    g_testProxyChannelOpenFailFlag = false;
    TransProxyProcessErrMsg(info, SOFTBUS_INVALID_PARAM);
    EXPECT_TRUE(g_testProxyChannelOpenFailFlag);

    SoftBusFree(info);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: CheckProxyChannelPermissionTest001
 * @tc.desc: test CheckProxyChannelPermission with auth invalid session name and plain normal channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, CheckProxyChannelPermissionTest001, TestSize.Level1)
{
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    ProxyChannelInfo *chan = BuildProxyChannelInfo(TEST_RESET_MESSAGE_CHANNEL_ID, TEST_STRING_TEN,
        PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);

    // auth channel with invalid session name is not allowed to open
    chan->appInfo.appType = APP_TYPE_AUTH;
    msg->msgHead.cipher = ENCRYPTED;
    int32_t ret = CheckProxyChannelPermission(msg, chan);
    EXPECT_EQ(SOFTBUS_TRANS_AUTH_NOTALLOW_OPENED, ret);

    // plain text data is not allowed on normal channel
    chan->appInfo.appType = APP_TYPE_NORMAL;
    msg->msgHead.cipher = 0;
    ret = CheckProxyChannelPermission(msg, chan);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);

    SoftBusFree(msg);
    SoftBusFree(chan);
}

/*
 * @tc.name: CheckProxyChannelPermissionTest002
 * @tc.desc: test CheckProxyChannelPermission success with white list auth channel and encrypted normal channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, CheckProxyChannelPermissionTest002, TestSize.Level1)
{
    ProxyMessage *msg = reinterpret_cast<ProxyMessage *>(SoftBusCalloc(sizeof(ProxyMessage)));
    ASSERT_TRUE(msg != nullptr);
    ProxyChannelInfo *chan = BuildProxyChannelInfo(TEST_RESET_MESSAGE_CHANNEL_ID, TEST_STRING_TEN,
        PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);

    // auth channel with white list session name
    chan->appInfo.appType = APP_TYPE_AUTH;
    (void)strcpy_s(chan->appInfo.myData.sessionName, sizeof(chan->appInfo.myData.sessionName),
        "ohos.distributedhardware.devicemanager.resident");
    msg->msgHead.cipher = ENCRYPTED;
    int32_t ret = CheckProxyChannelPermission(msg, chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    // encrypted normal channel without acl check
    (void)memset_s(&chan->appInfo, sizeof(chan->appInfo), 0, sizeof(chan->appInfo));
    chan->appInfo.appType = APP_TYPE_NORMAL;
    chan->appInfo.callingTokenId = TOKENID_NOT_SET;
    msg->msgHead.cipher = ENCRYPTED;
    ret = CheckProxyChannelPermission(msg, chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(msg);
    SoftBusFree(chan);
}

/*
 * @tc.name: TransProxySaveAndOnOpenTest001
 * @tc.desc: test TransProxySaveAndOnOpen with invalid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySaveAndOnOpenTest001, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 508;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);

    // chan and extra is null, release channel and return invalid param
    int32_t ret = TransProxySaveAndOnOpen(NULL, channelId, NULL);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxySaveAndOnOpen(chan, channelId, NULL);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxySaveAndOnOpenTest002
 * @tc.desc: test TransProxySaveAndOnOpen success with auth channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySaveAndOnOpenTest002, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 509;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = channelId;
    chan->appInfo.appType = APP_TYPE_AUTH;

    TransEventExtra *extra = reinterpret_cast<TransEventExtra *>(SoftBusCalloc(sizeof(TransEventExtra)));
    ASSERT_TRUE(extra != nullptr);

    g_testProxyChannelOpenSuccessFlag = false;
    int32_t ret = TransProxySaveAndOnOpen(chan, channelId, extra);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_TRUE(g_testProxyChannelOpenSuccessFlag);

    SoftBusFree(extra);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxySaveAndOnOpenTest003
 * @tc.desc: test TransProxySaveAndOnOpen with normal channel check collab relation fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySaveAndOnOpenTest003, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 510;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->channelId = channelId;
    chan->appInfo.appType = APP_TYPE_NORMAL;

    TransEventExtra *extra = reinterpret_cast<TransEventExtra *>(SoftBusCalloc(sizeof(TransEventExtra)));
    ASSERT_TRUE(extra != nullptr);

    // userId is not INVALID_USER_ID and collab relation table is empty, check collab relation fail
    int32_t ret = TransProxySaveAndOnOpen(chan, channelId, extra);
    EXPECT_NE(SOFTBUS_OK, ret);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelId, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    SoftBusFree(extra);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransHandleProxyChannelOpenedTest001
 * @tc.desc: test TransHandleProxyChannelOpened with ack handshake fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransHandleProxyChannelOpenedTest001, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 511;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    chan->appInfo.channelCapability = 0;

    AccessInfo accessInfo;
    (void)memset_s(&accessInfo, sizeof(AccessInfo), 0, sizeof(AccessInfo));

    // connId is invalid, ack handshake fail and channel closed
    g_testProxyChannelClosedFlag = false;
    int32_t ret = TransHandleProxyChannelOpened(channelId, chan, &accessInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    EXPECT_TRUE(g_testProxyChannelClosedFlag);

    SoftBusFree(chan);
    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyGetProxyChannelInfoByChannelIdTest001
 * @tc.desc: test TransProxyGetProxyChannelInfoByChannelId when channel not found and found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetProxyChannelInfoByChannelIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 512;
    ProxyChannelInfo chanInfo;
    (void)memset_s(&chanInfo, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));

    int32_t ret = TransProxyGetProxyChannelInfoByChannelId(channelId, &chanInfo);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_NORMAL;
    ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyGetProxyChannelInfoByChannelId(channelId, &chanInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(channelId, chanInfo.channelId);
    EXPECT_EQ(PROXY_CHANNEL_STATUS_COMPLETED, chanInfo.status);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyGetChanIdByAuthReqTest001
 * @tc.desc: test TransProxyGetProxyChannelIdByAuthReq with invalid param, not found and found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetChanIdByAuthReqTest001, TestSize.Level1)
{
    uint32_t authReqId = TEST_RESET_MESSAGE_CHANNEL_ID + 513;
    int32_t channelId = TEST_RESET_MESSAGE_CHANNEL_ID + 513;
    int32_t getChannelId = -1;

    int32_t ret = TransProxyGetProxyChannelIdByAuthReq(authReqId, NULL);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyGetProxyChannelIdByAuthReq(authReqId, &getChannelId);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);

    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chan != nullptr);
    chan->appInfo.appType = APP_TYPE_AUTH;
    chan->authReqId = authReqId;
    ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyGetProxyChannelIdByAuthReq(authReqId, &getChannelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(channelId, getChannelId);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyUnRegQosInfoTest001
 * @tc.desc: test TransProxyUnRegQosInfo with not d2d and get conn info fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUnRegQosInfoTest001, TestSize.Level1)
{
    // not d2d channel, return directly
    TransProxyUnRegQosInfo(TEST_INVALID_CONN_ID, TEST_CHANNEL_ID, false);

    // d2d channel but get conn info by connId fail, return directly
    TransProxyUnRegQosInfo(TEST_INVALID_CONN_ID, TEST_CHANNEL_ID, true);
}

/*
 * @tc.name: TransNotifyNetworkOnlineTest001
 * @tc.desc: test TransNotifyNetworkOnline with invalid event and node net type event
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransNotifyNetworkOnlineTest001, TestSize.Level1)
{
    // event info is null, return directly
    TransNotifyNetworkOnline(NULL);

    LnnNodeNetTypeInfo eventInfo;
    (void)memset_s(&eventInfo, sizeof(LnnNodeNetTypeInfo), 0, sizeof(LnnNodeNetTypeInfo));

    // event type is not LNN_EVENT_NODE_NET_TYPE, return directly
    eventInfo.basic.event = LNN_EVENT_TYPE_MAX;
    TransNotifyNetworkOnline(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));

    // event type is LNN_EVENT_NODE_NET_TYPE and addr type is not ncm
    eventInfo.basic.event = LNN_EVENT_NODE_NET_TYPE;
    eventInfo.addrType = CONNECTION_ADDR_WLAN;
    TransNotifyNetworkOnline(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));
}

/*
 * @tc.name: TransNotifyBlockModeEnableTest001
 * @tc.desc: test TransNotifyBlockModeEnable with invalid event and constraint changed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransNotifyBlockModeEnableTest001, TestSize.Level1)
{
    // event info is null, return directly
    TransNotifyBlockModeEnable(NULL);

    LnnConstraintChangeEvent eventInfo;
    (void)memset_s(&eventInfo, sizeof(LnnConstraintChangeEvent), 0, sizeof(LnnConstraintChangeEvent));

    // not in block mode, do nothing
    eventInfo.isConstraint = false;
    TransNotifyBlockModeEnable(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));

    // in block mode, link down all channel
    // UT 环境未初始化 p2p/hml 监听列表，先初始化避免产品侧 ClearP2pSessionInfo 访问空指针
    (void)P2pDirectChannelInit();
    eventInfo.isConstraint = true;
    TransNotifyBlockModeEnable(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));
}

/*
 * @tc.name: TransNotifyUserSwitchEvtTest001
 * @tc.desc: test TransNotifyUserSwitch with invalid event and user switched
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransNotifyUserSwitchEvtTest001, TestSize.Level1)
{
    // event info is null, return directly
    TransNotifyUserSwitch(NULL);

    LnnMonitorHbStateChangedEvent eventInfo;
    (void)memset_s(&eventInfo, sizeof(LnnMonitorHbStateChangedEvent), 0, sizeof(LnnMonitorHbStateChangedEvent));

    // user switch state is unknown, do nothing
    eventInfo.status = SOFTBUS_USER_SWITCH_UNKNOWN;
    TransNotifyUserSwitch(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));

    // user switched, link down all channel
    eventInfo.status = SOFTBUS_USER_SWITCHED;
    TransNotifyUserSwitch(reinterpret_cast<const LnnEventBasicInfo *>(&eventInfo));
}

/*
 * @tc.name: TransProxyTimerProcTimeoutTest001
 * @tc.desc: test TransProxyTimerProc process handshake connecting and keepalive timeout channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyTimerProcTimeoutTest001, TestSize.Level1)
{
    ProxyChannelInfo info;
    int32_t channelIdHandShake = TEST_RESET_MESSAGE_CHANNEL_ID + 514;
    int32_t channelIdConnecting = TEST_RESET_MESSAGE_CHANNEL_ID + 515;
    int32_t channelIdCompleted = TEST_RESET_MESSAGE_CHANNEL_ID + 516;

    ProxyChannelInfo *chanHandShake = BuildProxyChannelInfo(channelIdHandShake, TEST_STRING_TEN,
        PROXY_CHANNEL_STATUS_HANDSHAKEING);
    ASSERT_TRUE(chanHandShake != nullptr);
    chanHandShake->appInfo.appType = APP_TYPE_AUTH;
    chanHandShake->timeout = PROXY_CHANNEL_CONTROL_TIMEOUT - 1;
    int32_t ret = TransProxyAddChanItem(chanHandShake);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ProxyChannelInfo *chanConnecting = BuildProxyChannelInfo(channelIdConnecting, TEST_STRING_TEN,
        PROXY_CHANNEL_STATUS_PYH_CONNECTING);
    ASSERT_TRUE(chanConnecting != nullptr);
    chanConnecting->appInfo.appType = APP_TYPE_AUTH;
    chanConnecting->isD2D = true;
    chanConnecting->timeout = D2D_CHANNEL_CONTROL_TIMEOUT - 1;
    ret = TransProxyAddChanItem(chanConnecting);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ProxyChannelInfo *chanCompleted = BuildProxyChannelInfo(channelIdCompleted, TEST_STRING_TEN,
        PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chanCompleted != nullptr);
    chanCompleted->appInfo.appType = APP_TYPE_AUTH;
    ret = TransProxyAddChanItem(chanCompleted);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxyTimerProc();

    // handshake timeout channel is removed from list
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelIdHandShake, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    // d2d connecting timeout channel is removed from list
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelIdConnecting, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);

    // completed channel is not timeout and remains in list
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelIdCompleted, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(PROXY_CHANNEL_STATUS_COMPLETED, info.status);

    TransProxyDelChanByChanId(channelIdCompleted);
}

/*
 * @tc.name: SelectRouteTypeTest001
 * @tc.desc: test select route type for all supported connect types and unmapped type.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, SelectRouteTypeTest001, TestSize.Level1)
{
    RouteType routeType = WIFI_P2P;

    SelectRouteType(CONNECT_TCP, &routeType);
    EXPECT_EQ(WIFI_STA, routeType);

    SelectRouteType(CONNECT_BR, &routeType);
    EXPECT_EQ(BT_BR, routeType);

    SelectRouteType(CONNECT_BLE, &routeType);
    EXPECT_EQ(BT_BLE, routeType);

    SelectRouteType(CONNECT_SLE, &routeType);
    EXPECT_EQ(BT_SLE, routeType);

    SelectRouteType(CONNECT_BLE_DIRECT, &routeType);
    EXPECT_EQ(BT_BLE, routeType);

    SelectRouteType(CONNECT_RAW_BLE_DIRECT, &routeType);
    EXPECT_EQ(BT_BLE, routeType);

    routeType = WIFI_P2P;
    SelectRouteType(CONNECT_TYPE_MAX, &routeType);
    EXPECT_EQ(WIFI_P2P, routeType);
}

/*
 * @tc.name: TransProxyGetReqIdAndStatusTest001
 * @tc.desc: test get reqId and status when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetReqIdAndStatusTest001, TestSize.Level1)
{
    int32_t reqId = 0;
    int8_t status = 0;
    int32_t ret = TransProxyGetReqIdAndStatus(TEST_NUMBER_5000, &reqId, &status);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyGetReqIdAndStatusTest002
 * @tc.desc: test get reqId and status when channel is found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyGetReqIdAndStatusTest002, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_ONE;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    int32_t reqId = 0;
    int8_t status = 0;
    ret = TransProxyGetReqIdAndStatus(channelId, &reqId, &status);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(channelId, reqId);
    EXPECT_EQ(PROXY_CHANNEL_STATUS_COMPLETED, status);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyUpdateReplyCntTest001
 * @tc.desc: test update reply cnt when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUpdateReplyCntTest001, TestSize.Level1)
{
    int32_t ret = TransProxyUpdateReplyCnt(TEST_NUMBER_5000 + TEST_NUMBER_TWO);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyUpdateReplyCntTest002
 * @tc.desc: test update reply cnt when channel is found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyUpdateReplyCntTest002, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_THREE;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyUpdateReplyCnt(channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyResetReplyCntTest101
 * @tc.desc: test reset reply cnt when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyResetReplyCntTest101, TestSize.Level1)
{
    int32_t ret = TransProxyResetReplyCnt(TEST_NUMBER_5000 + TEST_NUMBER_ONE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyResetReplyCntTest102
 * @tc.desc: test reset reply cnt when channel is found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyResetReplyCntTest102, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_TWO;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransProxyResetReplyCnt(channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxySetKeyTypeByChanIdTest001
 * @tc.desc: test set key type when channel is found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetKeyTypeByChanIdTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_THREE;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransProxySetKeyTypeByChanId(channelId, TEST_NUMBER_ONE);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    ret = TransProxyGetChanByChanId(channelId, &info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(TEST_NUMBER_ONE, info.appInfo.keyType);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxySetKeyTypeByChanIdTest002
 * @tc.desc: test set key type when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxySetKeyTypeByChanIdTest002, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_TEN;
    TransProxySetKeyTypeByChanId(channelId, TEST_NUMBER_ONE);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    int32_t ret = TransProxyGetChanByChanId(channelId, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransDisableConnBrIdleCheckTest101
 * @tc.desc: test disable br idle check when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransDisableConnBrIdleCheckTest101, TestSize.Level1)
{
    int32_t ret = TransDisableConnBrIdleCheck(TEST_NUMBER_5000 + TEST_NUMBER_TEN);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);
}

/*
 * @tc.name: TransDisableConnBrIdleCheckTest102
 * @tc.desc: test disable br idle check when br channel is found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransDisableConnBrIdleCheckTest102, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_ELEVEN;
    ProxyChannelInfo *chan = BuildProxyChannelInfo(channelId, TEST_STRING_TEN, PROXY_CHANNEL_STATUS_COMPLETED);
    ASSERT_TRUE(chan != nullptr);
    chan->type = CONNECT_BR;
    int32_t ret = TransProxyAddChanItem(chan);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = TransDisableConnBrIdleCheck(channelId);
    EXPECT_NE(SOFTBUS_TRANS_PROXY_CHANNEL_NOT_FOUND, ret);

    TransProxyDelChanByChanId(channelId);
}

/*
 * @tc.name: TransProxyD2dGetSleMacTest001
 * @tc.desc: test d2d get sle mac with invalid param.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyD2dGetSleMacTest001, TestSize.Level1)
{
    char sleMac[MAC_LEN] = {0};
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_TWENTY;

    int32_t ret = TransProxyD2dGetSleMac(channelId, TEST_NUMBER_ONE, nullptr, MAC_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyD2dGetSleMac(channelId, TEST_NUMBER_ONE, sleMac, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransProxyD2dGetSleMac(channelId, TEST_NUMBER_ONE, sleMac, MAC_LEN + 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyD2dGetSleMacTest002
 * @tc.desc: test d2d get sle mac when channel is not found.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyD2dGetSleMacTest002, TestSize.Level1)
{
    char sleMac[MAC_LEN] = {0};
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_25;

    int32_t ret = TransProxyD2dGetSleMac(channelId, TEST_NUMBER_ONE, sleMac, MAC_LEN);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}

/*
 * @tc.name: TransProxyProcessKeepAliveAckTest001
 * @tc.desc: test process keepalive ack with invalid identity.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyChannelManagerExtTest, TransProxyProcessKeepAliveAckTest001, TestSize.Level1)
{
    int32_t channelId = TEST_NUMBER_5000 + TEST_NUMBER_26;
    char data[] = "invalid identity data";
    ProxyMessage msg;
    (void)memset_s(&msg, sizeof(ProxyMessage), 0, sizeof(ProxyMessage));
    msg.msgHead.myId = channelId;
    msg.msgHead.peerId = channelId;
    msg.data = data;
    msg.dataLen = strlen(data) + 1;

    TransProxyProcessKeepAliveAck(&msg);

    ProxyChannelInfo info;
    (void)memset_s(&info, sizeof(ProxyChannelInfo), 0, sizeof(ProxyChannelInfo));
    int32_t ret = TransProxyGetChanByChanId(channelId, &info);
    EXPECT_EQ(SOFTBUS_TRANS_NODE_NOT_FOUND, ret);
}
} // namespace OHOS
