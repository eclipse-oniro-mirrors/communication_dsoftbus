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

#include <securec.h>
#include <unistd.h>

#include "lnn_lane_interface.h"
#include "gtest/gtest.h"
#include "softbus_error_code.h"
#include "softbus_protocol_def.h"
#include "softbus_proxy_network_mock_test.h"
#include "softbus_proxychannel_callback.h"
#include "softbus_proxychannel_listener.h"
#include "softbus_proxychannel_network.c"
#include "softbus_transmission_interface.h"

using namespace testing;
using namespace testing::ext;
using namespace std;

namespace OHOS {

#define TEST_VALID_SESSIONNAME "com.test.sessionname"
#define TEST_VALID_PEER_NETWORKID "12345678"
#define TEST_NUMBER_256 256
#define TEST_CHANNEL_ID 1314
#define TEST_UID_VALUE 100
#define TEST_PID_VALUE 200
#define TEST_PKGNAME_LEN 64

class SoftbusProxyNetworkTest : public testing::Test {
public:
    SoftbusProxyNetworkTest()
    {}
    ~SoftbusProxyNetworkTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}

    static int32_t TestOnNetworkChannelOpened(int32_t channelId, const char *uuid, unsigned char isServer);
    static void TestOnNetworkChannelOpenFailed(int32_t channelId, const char *uuid);
    static void TestOnNetworkChannelClosed(int32_t channelId);
    static void TestOnNetworkMessageReceived(int32_t channelId, const char *data, uint32_t len);
    static void TestRegisterNetworkingChannelListener(void);

    static bool m_channelOpenFailedFlag;
    static bool m_channelClosedFlag;
    static bool m_messageReceivedFlag;
};

bool SoftbusProxyNetworkTest::m_channelClosedFlag = false;
bool SoftbusProxyNetworkTest::m_channelOpenFailedFlag = false;
bool SoftbusProxyNetworkTest::m_messageReceivedFlag = false;

int32_t TestNormalChannelOpened(const char *pkgName, int32_t pid, const char *sessionName, const ChannelInfo *channel)
{
    (void)pkgName;
    (void)pid;
    (void)sessionName;
    (void)channel;
    return SOFTBUS_OK;
}

int32_t TestChannelDataReceived(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType,
    TransReceiveData* receiveData)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)receiveData;
    return SOFTBUS_OK;
}

void SoftbusProxyNetworkTest::SetUpTestCase(void)
{
    IServerChannelCallBack cb;
    cb.OnChannelOpened = TestNormalChannelOpened;
    cb.OnDataReceived = TestChannelDataReceived;
    ASSERT_EQ(SOFTBUS_OK, TransProxySetCallBack(&cb));
}

void SoftbusProxyNetworkTest::TearDownTestCase(void)
{
}

int32_t SoftbusProxyNetworkTest::TestOnNetworkChannelOpened(int32_t channelId, const char *uuid, unsigned char isServer)
{
    (void)channelId;
    (void)uuid;
    (void)isServer;
    return SOFTBUS_OK;
}

void SoftbusProxyNetworkTest::TestOnNetworkChannelOpenFailed(int32_t channelId, const char *uuid)
{
    (void)channelId;
    (void)uuid;
    SoftbusProxyNetworkTest::m_channelOpenFailedFlag = true;
}

void SoftbusProxyNetworkTest::TestOnNetworkChannelClosed(int32_t channelId)
{
    (void)channelId;
    SoftbusProxyNetworkTest::m_channelClosedFlag = true;
}

void SoftbusProxyNetworkTest::TestOnNetworkMessageReceived(int32_t channelId, const char *data, uint32_t len)
{
    (void)channelId;
    (void)data;
    (void)len;
    SoftbusProxyNetworkTest::m_messageReceivedFlag = true;
}

void SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener(void)
{
    INetworkingListener listener;
    char sessionName[TEST_NUMBER_256] = {0};
    strcpy_s(sessionName, TEST_NUMBER_256, TEST_VALID_SESSIONNAME);
    listener.onChannelClosed = SoftbusProxyNetworkTest::TestOnNetworkChannelClosed;
    listener.onChannelOpened = SoftbusProxyNetworkTest::TestOnNetworkChannelOpened;
    listener.onChannelOpenFailed = SoftbusProxyNetworkTest::TestOnNetworkChannelOpenFailed;
    listener.onMessageReceived = SoftbusProxyNetworkTest::TestOnNetworkMessageReceived;
    int32_t ret = TransRegisterNetworkingChannelListener(sessionName, &listener);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: TransNoRegisterListenerTest001
 * @tc.desc: test callback after no register networking channel listener.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransNoRegisterListenerTest001, TestSize.Level1)
{
    SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener();
    char sessionName[TEST_NUMBER_256] = {0};
    strcpy_s(sessionName, TEST_NUMBER_256, TEST_VALID_SESSIONNAME);
    int32_t ret = NotifyNetworkingChannelOpened(sessionName, 1, nullptr, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    NotifyNetworkingChannelOpenFailed(sessionName, 1, nullptr);
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_channelOpenFailedFlag);
    NotifyNetworkingChannelClosed(sessionName, 1);
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_channelClosedFlag);
    NotifyNetworkingMsgReceived(sessionName, 1, nullptr, 0);
    EXPECT_EQ(false, SoftbusProxyNetworkTest::m_messageReceivedFlag);
}

/**
 * @tc.name: TransRegisterListenerTest001
 * @tc.desc: test callback after register networking channel listener.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransRegisterListenerTest001, TestSize.Level1)
{
    char sessionName[TEST_NUMBER_256] = {0};
    strcpy_s(sessionName, TEST_NUMBER_256, TEST_VALID_SESSIONNAME);
    SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener();

    int32_t ret = NotifyNetworkingChannelOpened(sessionName, 1, nullptr, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    NotifyNetworkingChannelOpenFailed(sessionName, 1, nullptr);
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_channelOpenFailedFlag);
    NotifyNetworkingChannelClosed(sessionName, 1);
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_channelClosedFlag);
    NotifyNetworkingMsgReceived(sessionName, 1, nullptr, 0);
    EXPECT_EQ(false, SoftbusProxyNetworkTest::m_messageReceivedFlag);
}

/**
  * @tc.name: TransNotifyNetworkingChannelOpenedTest001
  * @tc.desc: test proxy channel opened with wrong param.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyNetworkingChannelOpenedTest001, TestSize.Level1)
{
    int32_t channelId = -1;
    AppInfo appInfo;
    unsigned char isServer = '0';
    /* test app info is null */
    int32_t ret = OnProxyChannelOpened(channelId, nullptr, isServer);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is other */
    appInfo.appType = APP_TYPE_NOT_CARE;
    ret = OnProxyChannelOpened(channelId, &appInfo, isServer);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is normal and get network id fail */
    appInfo.appType = APP_TYPE_NORMAL;
#ifdef DSOFTBUS_FEATURE_PROXY_CHANNEL
    ret = OnProxyChannelOpened(channelId, &appInfo, isServer);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = OnProxyChannelOpened(channelId, &appInfo, isServer);
    EXPECT_NE(SOFTBUS_OK, ret);
#endif
    /* test app type is inner */
    appInfo.appType = APP_TYPE_INNER;
    ret = OnProxyChannelOpened(channelId, &appInfo, isServer);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/**
  * @tc.name: TransOnProxyChannelOpenFailedTest001
  * @tc.desc: test proxy channel open failed with wrong param.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransOnProxyChannelOpenFailedTest001, TestSize.Level1)
{
    int32_t channelId = -1;
    AppInfo appInfo;
    int32_t errCode = SOFTBUS_INVALID_PARAM;
    /* test app info is null */
    int32_t ret = OnProxyChannelOpenFailed(channelId, nullptr, errCode);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is other */
    appInfo.appType = APP_TYPE_NOT_CARE;
    ret = OnProxyChannelOpenFailed(channelId, &appInfo, errCode);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/**
  * @tc.name: TransOnProxyChannelClosedTest001
  * @tc.desc: test proxy channel closed with wrong param.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransOnProxyChannelClosedTest001, TestSize.Level1)
{
    int32_t ret = SOFTBUS_OK;
    int32_t channelId = -1;
    AppInfo appInfo;
    /* test app info is null */
    ret = OnProxyChannelClosed(channelId, nullptr);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is other */
    appInfo.appType = APP_TYPE_NOT_CARE;
    ret = OnProxyChannelClosed(channelId, &appInfo);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is inner */
    appInfo.appType = APP_TYPE_INNER;
    ret = OnProxyChannelClosed(channelId, &appInfo);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_ERROR_APP_TYPE, ret);
}

/**
  * @tc.name: TransOnProxyChannelMsgReceivedTest001
  * @tc.desc: test proxy channel msg received.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransOnProxyChannelMsgReceivedTest001, TestSize.Level1)
{
    int32_t channelId = -1;
    AppInfo appInfo;
    const char *data = "test data";
    uint32_t len = strlen(data) + 1;

    /* test invalid param */
    int32_t ret = OnProxyChannelMsgReceived(channelId, nullptr, data, len);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, nullptr, len);
    EXPECT_NE(SOFTBUS_OK, ret);
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, data, 0);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is other */
    appInfo.appType = APP_TYPE_NOT_CARE;
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, data, len);
    EXPECT_NE(SOFTBUS_OK, ret);
    /* test app type is inner */
    appInfo.appType = APP_TYPE_INNER;
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, data, len);
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* test app type is auth */
    appInfo.appType = APP_TYPE_AUTH;
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, data, len);
    EXPECT_EQ(SOFTBUS_OK, ret);
    /* test app type is normal and return err */
    appInfo.appType = APP_TYPE_NORMAL;
    ret = OnProxyChannelMsgReceived(channelId, &appInfo, data, 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
  * @tc.name: TransOpenNetWorkingChannelTest001
  * @tc.desc: test proxy open networking channel with wrong param.
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransOpenNetWorkingChannelTest001, TestSize.Level1)
{
    LanePreferredLinkList preferred = {
        .linkTypeNum = 1,
        .linkType[0] = LANE_COC_DIRECT,
     };
    char sessionName[TEST_NUMBER_256] = {0};
    strcpy_s(sessionName, TEST_NUMBER_256, TEST_VALID_SESSIONNAME);
    int32_t ret = SOFTBUS_OK;
    ret = TransOpenNetWorkingChannel(sessionName, nullptr, &preferred);
    EXPECT_EQ(INVALID_CHANNEL_ID, ret);
    ret = TransOpenNetWorkingChannel(sessionName, nullptr, &preferred);
    EXPECT_EQ(INVALID_CHANNEL_ID, ret);
}

/**
  * @tc.name: TransNotifyDecryptNetworkingMsg001
  * @tc.desc: TransNotifyDecryptNetworkingMsg
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyDecryptNetworkingMsg001, TestSize.Level1)
{
    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId).WillOnce(Return(SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND));

    int32_t ret = TransNotifyDecryptNetworkingMsg(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr, TEST_NUMBER_256);
    EXPECT_EQ(ret, SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND);
}

/**
  * @tc.name: TransNotifyDecryptNetworkingMsg002
  * @tc.desc: TransNotifyDecryptNetworkingMsg
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyDecryptNetworkingMsg002, TestSize.Level1)
{
    char sessionKey[SESSION_KEY_LENGTH] = "njfejfjpfjewpfqpFHEQWP";

    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(*sessionKey), Return(SOFTBUS_OK)));

    EXPECT_CALL(networkObj, SoftBusDecryptData).WillOnce(Return(SOFTBUS_DECRYPT_ERR));

    int32_t ret = TransNotifyDecryptNetworkingMsg(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr, TEST_NUMBER_256);
    EXPECT_EQ(ret, SOFTBUS_DECRYPT_ERR);
}

/**
  * @tc.name: TransNotifyDecryptNetworkingMsg003
  * @tc.desc: TransNotifyDecryptNetworkingMsg
  * @tc.type: FUNC
  * @tc.require:
  */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyDecryptNetworkingMsg003, TestSize.Level1)
{
    char sessionKey[SESSION_KEY_LENGTH] = "njfejfjpfjewpfqpFHEQWP";

    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(*sessionKey), Return(SOFTBUS_OK)));

    EXPECT_CALL(networkObj, SoftBusDecryptData).WillOnce(Return(SOFTBUS_OK));

    SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener();
    int32_t ret = TransNotifyDecryptNetworkingMsg("test.com.session", TEST_CHANNEL_ID, nullptr, TEST_NUMBER_256);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/**
 * @tc.name: TransNotifyDecryptNetworkingMsg004
 * @tc.desc: TransNotifyDecryptNetworkingMsg
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyDecryptNetworkingMsg004, TestSize.Level1)
{
    char sessionKey[SESSION_KEY_LENGTH] = "njfejfjpfjewpfqpFHEQWP";

    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(*sessionKey), Return(SOFTBUS_OK)));

    EXPECT_CALL(networkObj, SoftBusDecryptData).WillOnce(Return(SOFTBUS_OK));

    SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener();
    int32_t ret = TransNotifyDecryptNetworkingMsg(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr, TEST_NUMBER_256);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: NotifyNetworkingMsgReceived001
 * @tc.desc: NotifyNetworkingMsgReceived
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingMsgReceived001, TestSize.Level1)
{
    const char *data = "njfejfjpfjewpfqpFHEQWP";
    uint32_t channelCapability = 3u;

    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(channelCapability), Return(SOFTBUS_OK)));
    EXPECT_CALL(networkObj, TransProxyGetChannelCapaByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(0u), Return(SOFTBUS_OK)));

    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, 1024, data, 256));
    // 等待异步回调在 mock 存活期内完成，避免 mock 析构后迟到回调空指针
    usleep(10000);
}

int32_t TestChannelClosedCb(const char *pkgName, int32_t pid, int32_t channelId,
    int32_t channelType, int32_t messageType)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)messageType;
    return SOFTBUS_OK;
}

int32_t TestChannelOpenFailedCb(const char *pkgName, int32_t pid, int32_t channelId,
    int32_t channelType, int32_t errCode)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)errCode;
    return SOFTBUS_OK;
}

int32_t TestChannelBindCb(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    return SOFTBUS_OK;
}

int32_t TestGetPkgNameCb(const char *sessionName, char *pkgName, uint16_t len)
{
    (void)sessionName;
    (void)len;
    if (pkgName != nullptr) {
        pkgName[0] = '\0';
    }
    return SOFTBUS_OK;
}

int32_t TestGetUidAndPidCb(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    if (uid != nullptr) {
        *uid = TEST_UID_VALUE;
    }
    if (pid != nullptr) {
        *pid = TEST_PID_VALUE;
    }
    return SOFTBUS_OK;
}

static void SetupFullCallBack(void)
{
    IServerChannelCallBack cb = {};
    cb.OnChannelOpened = TestNormalChannelOpened;
    cb.OnChannelClosed = TestChannelClosedCb;
    cb.OnChannelOpenFailed = TestChannelOpenFailedCb;
    cb.OnChannelBind = TestChannelBindCb;
    cb.OnDataReceived = TestChannelDataReceived;
    cb.GetPkgNameBySessionName = TestGetPkgNameCb;
    cb.GetUidAndPidBySessionName = TestGetUidAndPidCb;
    (void)TransProxySetCallBack(&cb);
}

/**
 * @tc.name: TransProxyCallbackForwardTest001
 * @tc.desc: Verify all callback pass-through functions forward to the registered callbacks.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransProxyCallbackForwardTest001, TestSize.Level1)
{
    SetupFullCallBack();
    EXPECT_EQ(TransProxyOnChannelOpened("pkg", 0, "session", nullptr), SOFTBUS_OK);
    EXPECT_EQ(TransProxyOnChannelClosed("pkg", 0, 1), SOFTBUS_OK);
    EXPECT_EQ(TransProxyOnChannelBind("pkg", 0, 1), SOFTBUS_OK);
    EXPECT_EQ(TransProxyOnChannelOpenFailed("pkg", 0, 1, SOFTBUS_OK), SOFTBUS_OK);
    TransReceiveData data = {};
    EXPECT_EQ(TransProxyOnMsgReceived("pkg", 0, 1, &data), SOFTBUS_OK);
    char pkgName[TEST_PKGNAME_LEN] = {0};
    EXPECT_EQ(TransProxyGetPkgName("session", pkgName, sizeof(pkgName)), SOFTBUS_OK);
    int32_t uid = 0;
    int32_t pid = 0;
    EXPECT_EQ(TransProxyGetUidAndPidBySessionName("session", &uid, &pid), SOFTBUS_OK);
}

/**
 * @tc.name: TransProxySetCallBackNullTest001
 * @tc.desc: Verify TransProxySetCallBack rejects NULL callback and leaves existing state intact.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransProxySetCallBackNullTest001, TestSize.Level1)
{
    SetupFullCallBack();
    int32_t ret = TransProxySetCallBack(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    // Verify the existing callback still works after the NULL rejection.
    ret = TransProxyOnChannelClosed("pkg", 0, 1);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: NotifyNetworkingChannelOpenedValidTest001
 * @tc.desc: Verify NotifyNetworkingChannelOpened succeeds with a registered listener and valid AppInfo.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingChannelOpenedValidTest001, TestSize.Level1)
{
    char sessionName[TEST_NUMBER_256] = {0};
    strcpy_s(sessionName, TEST_NUMBER_256, TEST_VALID_SESSIONNAME);
    SoftbusProxyNetworkTest::TestRegisterNetworkingChannelListener();
    AppInfo appInfo = {};
    int32_t ret = NotifyNetworkingChannelOpened(sessionName, TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: NotifyNetworkingUnregisteredTest001
 * @tc.desc: Verify NotifyNetworking functions handle an unregistered session name gracefully.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingUnregisteredTest001, TestSize.Level1)
{
    AppInfo appInfo = {};
    const char *unreg = "unregistered_net_session";
    int32_t ret = NotifyNetworkingChannelOpened(unreg, TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelOpenFailed(unreg, TEST_CHANNEL_ID, nullptr));
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelClosed(unreg, TEST_CHANNEL_ID));
}

/**
 * @tc.name: TransNotifyDecryptNetworkingMsgLenInvalidTest001
 * @tc.desc: Verify TransNotifyDecryptNetworkingMsg returns INVALID_DATA_LENGTH when len <= OVERHEAD_LEN.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransNotifyDecryptNetworkingMsgLenInvalidTest001, TestSize.Level1)
{
    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId).WillRepeatedly(Return(SOFTBUS_OK));
    // len=1 is <= OVERHEAD_LEN, so the function returns after getting the key successfully.
    int32_t ret = TransNotifyDecryptNetworkingMsg(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_DATA_LENGTH);
}

/**
 * @tc.name: NotifyNetworkingMsgReceivedNullParamTest001
 * @tc.desc: Verify NotifyNetworkingMsgReceived returns early when sessionName, data, or len is invalid.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingMsgReceivedNullParamTest001, TestSize.Level1)
{
    const char *data = "test_data";
    uint32_t len = strlen(data) + 1;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(nullptr, 1, data, len));
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, 1, nullptr, len));
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, 1, data, 0));
}

/**
 * @tc.name: TransRegisterNetworkingListenerErrorTest001
 * @tc.desc: Verify TransRegisterNetworkingChannelListener rejects NULL sessionName and over-limit listeners.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, TransRegisterNetworkingListenerErrorTest001, TestSize.Level1)
{
    INetworkingListener listener = {};
    int32_t ret = TransRegisterNetworkingChannelListener(nullptr, &listener);
    EXPECT_EQ(ret, SOFTBUS_STRCPY_ERR);
    TransRegisterNetworkingChannelListener("max_exceed_second", &listener);
    ret = TransRegisterNetworkingChannelListener("max_exceed_third", &listener);
    EXPECT_EQ(ret, SOFTBUS_TRANS_REGISTER_LISTENER_FAILED);
}

static int32_t TestFailNetworkChannelOpened(int32_t channelId, const char *uuid, unsigned char isServer)
{
    (void)channelId;
    (void)uuid;
    (void)isServer;
    return SOFTBUS_TRANS_CHANNEL_OPEN_FAILED;
}

/**
 * @tc.name: NotifyNetworkingChannelOpenedInvalidParamTest001
 * @tc.desc: Verify NotifyNetworkingChannelOpened rejects null params and unregistered sessionName.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingChannelOpenedInvalidParamTest001, TestSize.Level1)
{
    AppInfo appInfo = {};
    int32_t ret = NotifyNetworkingChannelOpened(nullptr, TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = NotifyNetworkingChannelOpened(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = NotifyNetworkingChannelOpened("unregistered_net_session", TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
}

/**
 * @tc.name: NotifyNetworkingChannelOpenedCbFailTest001
 * @tc.desc: Verify NotifyNetworkingChannelOpened returns error when onChannelOpened is null or fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingChannelOpenedCbFailTest001, TestSize.Level1)
{
    AppInfo appInfo = {};
    INetworkingListenerEntry backup = g_listeners[0];
    g_listeners[0].listener.onChannelOpened = nullptr;
    int32_t ret = NotifyNetworkingChannelOpened(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    g_listeners[0].listener.onChannelOpened = TestFailNetworkChannelOpened;
    ret = NotifyNetworkingChannelOpened(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, &appInfo, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHANNEL_OPEN_FAILED);
    g_listeners[0] = backup;
}

/**
 * @tc.name: NotifyNetworkingChannelOpenFailedNullCbTest001
 * @tc.desc: Verify NotifyNetworkingChannelOpenFailed returns early when entry missing or callback is null.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingChannelOpenFailedNullCbTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelOpenFailed("unregistered_net_session", TEST_CHANNEL_ID, nullptr));
    INetworkingListenerEntry backup = g_listeners[0];
    g_listeners[0].listener.onChannelOpenFailed = nullptr;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelOpenFailed(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, nullptr));
    g_listeners[0] = backup;
}

/**
 * @tc.name: NotifyNetworkingChannelClosedNullCbTest001
 * @tc.desc: Verify NotifyNetworkingChannelClosed returns early when entry missing or callback is null.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingChannelClosedNullCbTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelClosed("unregistered_net_session", TEST_CHANNEL_ID));
    INetworkingListenerEntry backup = g_listeners[0];
    g_listeners[0].listener.onChannelClosed = nullptr;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingChannelClosed(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID));
    g_listeners[0] = backup;
}

/**
 * @tc.name: NotifyNetworkingMsgReceivedPlainTest001
 * @tc.desc: Verify NotifyNetworkingMsgReceived dispatches plain message directly without inner encrypt.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingMsgReceivedPlainTest001, TestSize.Level1)
{
    const char *data = "plain_network_data";
    uint32_t len = static_cast<uint32_t>(strlen(data)) + 1;
    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetChannelCapaByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(0u), Return(SOFTBUS_OK)));

    SoftbusProxyNetworkTest::m_messageReceivedFlag = false;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, data, len));
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_messageReceivedFlag);

    SoftbusProxyNetworkTest::m_messageReceivedFlag = false;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived("unregistered_net_session", TEST_CHANNEL_ID, data, len));
    EXPECT_EQ(false, SoftbusProxyNetworkTest::m_messageReceivedFlag);
}

/**
 * @tc.name: NotifyNetworkingMsgReceivedDecryptFailTest001
 * @tc.desc: Verify NotifyNetworkingMsgReceived drops message when session key query fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingMsgReceivedDecryptFailTest001, TestSize.Level1)
{
    const char *data = "encrypted_network_data_with_enough_length_overhead_check_padding";
    uint32_t len = static_cast<uint32_t>(strlen(data)) + 1;
    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetChannelCapaByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(TRANS_CHANNEL_INNER_ENCRYPT), Return(SOFTBUS_OK)));
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));

    SoftbusProxyNetworkTest::m_messageReceivedFlag = false;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, data, len));
    EXPECT_EQ(false, SoftbusProxyNetworkTest::m_messageReceivedFlag);
}

/**
 * @tc.name: NotifyNetworkingMsgReceivedDecryptOkTest001
 * @tc.desc: Verify NotifyNetworkingMsgReceived decrypts and dispatches message when decryption succeeds.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusProxyNetworkTest, NotifyNetworkingMsgReceivedDecryptOkTest001, TestSize.Level1)
{
    const char *data = "encrypted_network_data_with_enough_length_overhead_check_padding";
    uint32_t len = static_cast<uint32_t>(strlen(data)) + 1;
    SoftbusTransProxyNetworkMock networkObj;
    EXPECT_CALL(networkObj, TransProxyGetChannelCapaByChanId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(TRANS_CHANNEL_INNER_ENCRYPT), Return(SOFTBUS_OK)));
    EXPECT_CALL(networkObj, TransProxyGetSessionKeyByChanId)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(networkObj, SoftBusDecryptData)
        .WillRepeatedly(DoAll(SetArgPointee<4>(TEST_NUMBER_256), Return(SOFTBUS_OK)));

    SoftbusProxyNetworkTest::m_messageReceivedFlag = false;
    EXPECT_NO_FATAL_FAILURE(NotifyNetworkingMsgReceived(TEST_VALID_SESSIONNAME, TEST_CHANNEL_ID, data, len));
    EXPECT_EQ(true, SoftbusProxyNetworkTest::m_messageReceivedFlag);
}
} // namespace OHOS
