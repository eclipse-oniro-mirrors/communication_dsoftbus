/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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

#include "if_system_ability_manager.h"
#include "iservice_registry.h"
#include "softbus_adapter_mem.h"
#include "softbus_def.h"
#include "trans_client_proxy_standard.h"
#include "trans_type.h"

using namespace std;
using namespace testing::ext;

#define TEST_TMP_DATE 1
#define TEST_ERRTMP_DATE (-1)
#define SOFTBUS_SA_ID 4700

namespace OHOS {
class TransClientProxyStandardTest : public testing::Test {
public:
    TransClientProxyStandardTest() {}
    ~TransClientProxyStandardTest() {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override {}
    void TearDown() override {}
};

void TransClientProxyStandardTest::SetUpTestCase(void) {}
void TransClientProxyStandardTest::TearDownTestCase(void) {}

/*
 * @tc.name: InformPermissionChangeTest001
 * @tc.desc: trans client proxy standard test, use the normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest001, TestSize.Level1)
{
    #define TEST_INVALID 0

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t tmp = TEST_INVALID;

    void *addr = nullptr;
    uint32_t addrTypeLen = TEST_INVALID;
    void *metaInfo = nullptr;
    uint32_t infoLen = TEST_INVALID;
    const char *networkId = nullptr;
    int32_t ret = clientProxy->OnJoinLNNResult(addr, addrTypeLen, networkId, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = clientProxy->OnJoinMetaNodeResult(addr, addrTypeLen, metaInfo, infoLen, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = clientProxy->OnLeaveLNNResult(networkId, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = clientProxy->OnLeaveMetaNodeResult(networkId, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    bool isOnline = false;
    ret = clientProxy->OnNodeOnlineStateChanged("test", isOnline, addr, addrTypeLen);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = clientProxy->OnNodeBasicInfoChanged("test", addr, addrTypeLen, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = clientProxy->OnTimeSyncResult(addr, addrTypeLen, tmp);
    EXPECT_EQ(SOFTBUS_OK, ret);

    clientProxy->OnPublishLNNResult(tmp, tmp);

    clientProxy->OnRefreshLNNResult(tmp, tmp);

    clientProxy->OnRefreshDeviceFound(addr, addrTypeLen);
}

/*
 * @tc.name: InformPermissionChangeTest002
 * @tc.desc: trans client proxy standard test, use the normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest002, TestSize.Level1)
{
    const char *pkgName = "dms";
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t ret = clientProxy->OnChannelLinkDown(nullptr, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnClientPermissionChange(nullptr, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    
    ret = clientProxy->OnClientPermissionChange(pkgName, TEST_ERRTMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnCheckCollabRelation001
 * @tc.desc: trans client proxy standard test, use the normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest003, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t ret = clientProxy->OnCheckCollabRelation(nullptr, false, nullptr, 1, 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    CollabInfo sourceInfo = {};
    CollabInfo sinkInfo = {};

    ret = clientProxy->OnCheckCollabRelation(&sourceInfo, false, nullptr, 1, 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnCheckCollabRelation(&sourceInfo, false, &sinkInfo, 1, 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED, ret);
}

/*
 * @tc.name: OnChannelOpened001
 * @tc.desc: trans client proxy standard test, use the normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest004, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    int32_t ret = clientProxy->OnChannelOpened(nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnChannelOpened(sessionName, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_IPC_ERR, ret);
    channel.isServer = true;
    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_IPC_ERR, ret);
}

/*
 * @tc.name: SetChannelInfo001
 * @tc.desc: trans client proxy standard test, use the normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest005, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    const char *sessionName = "testSessionName";
    int32_t ret = clientProxy->SetChannelInfo(sessionName, 1, 1, 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SEND_REQUEST_FAILED, ret);

    ret = clientProxy->SetChannelInfo(nullptr, 1, 1, 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: OnClientChannelOnQos001
 * @tc.desc: OnClientChannelOnQos test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest006, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t channelId = 1;
    int32_t channelType = 1;
    QoSEvent event = QOS_SATISFIED;
    const QosTV *qos = nullptr;
    uint32_t count = 1;

    int32_t ret = clientProxy->OnClientChannelOnQos(channelId, channelType, event, qos, count);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnBrProxyOpenedQos001
 * @tc.desc: OnBrProxyOpened test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest007, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t channelId = 1;
    int32_t reason = 1;

    int32_t ret = clientProxy->OnBrProxyOpened(channelId, nullptr, nullptr, reason);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    const char *brMac = "11:22:33"; // test value
    const char *uuid = "111111"; // test value
    ret = clientProxy->OnBrProxyOpened(channelId, brMac, uuid, reason);
    EXPECT_NE(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: OnBrProxyDataRecv001
 * @tc.desc: OnBrProxyDataRecv test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest008, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t channelId = 1;
    int32_t len = 1;

    int32_t ret = clientProxy->OnBrProxyDataRecv(channelId, nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    uint8_t data = 1;
    ret = clientProxy->OnBrProxyDataRecv(channelId, &data, len);
    EXPECT_NE(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: OnBrProxyStateChanged001
 * @tc.desc: OnBrProxyStateChanged test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest009, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    int32_t channelId = 1;
    int32_t channelState = 1;

    int32_t ret = clientProxy->OnBrProxyStateChanged(channelId, channelState);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnBrProxyQueryPermission001
 * @tc.desc: OnBrProxyQueryPermission test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest010, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    const char *bundleName = "testName";
    bool isEmpowered = true;

    int32_t ret = clientProxy->OnBrProxyQueryPermission(bundleName, &isEmpowered);
    EXPECT_NE(SOFTBUS_OK, ret);

    clientProxy->OnDataLevelChanged(nullptr, nullptr);
    clientProxy->OnMsdpRangeResult(nullptr);
}

/*
 * @tc.name: OnChannelMsgReceived001
 * @tc.desc: OnChannelMsgReceived test with null remote, null dataInfo and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest011, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    uint8_t dataInfo = 1;
    uint32_t len = 1;
    int32_t ret = nullProxy->OnChannelMsgReceived(TEST_TMP_DATE, TEST_TMP_DATE, &dataInfo, len, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelMsgReceived(TEST_TMP_DATE, TEST_TMP_DATE, nullptr, len, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_READRAWDATA_FAILED, ret);

    ret = clientProxy->OnChannelMsgReceived(TEST_TMP_DATE, TEST_TMP_DATE, &dataInfo, len, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelQosEvent001
 * @tc.desc: OnChannelQosEvent test with null remote, null tvList and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest012, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    QosTv tvList[1] = {};
    int32_t ret = nullProxy->OnChannelQosEvent(TEST_TMP_DATE, TEST_TMP_DATE, TEST_TMP_DATE, 1, tvList);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelQosEvent(TEST_TMP_DATE, TEST_TMP_DATE, TEST_TMP_DATE, 1, nullptr);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED, ret);

    ret = clientProxy->OnChannelQosEvent(TEST_TMP_DATE, TEST_TMP_DATE, TEST_TMP_DATE, 1, tvList);
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelBind001
 * @tc.desc: OnChannelBind test with null remote and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest013, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    int32_t ret = nullProxy->OnChannelBind(TEST_TMP_DATE, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelBind(TEST_TMP_DATE, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelOpenFailed001
 * @tc.desc: OnChannelOpenFailed test with null remote and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest014, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    int32_t ret = nullProxy->OnChannelOpenFailed(TEST_TMP_DATE, TEST_TMP_DATE, TEST_ERRTMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelOpenFailed(TEST_TMP_DATE, TEST_TMP_DATE, TEST_ERRTMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelClosed001
 * @tc.desc: OnChannelClosed test with null remote and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest015, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    int32_t ret = nullProxy->OnChannelClosed(TEST_TMP_DATE, TEST_TMP_DATE, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelClosed(TEST_TMP_DATE, TEST_TMP_DATE, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnClientTransLimitChange001
 * @tc.desc: OnClientTransLimitChange test with null remote and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest016, TestSize.Level1)
{
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    uint8_t tos = 1;
    int32_t ret = nullProxy->OnClientTransLimitChange(TEST_TMP_DATE, tos);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnClientTransLimitChange(TEST_TMP_DATE, tos);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelLinkDown001
 * @tc.desc: OnChannelLinkDown test with null remote and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest017, TestSize.Level1)
{
    const char *networkId = "testNetworkId";
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    int32_t ret = nullProxy->OnChannelLinkDown(networkId, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnChannelLinkDown(networkId, TEST_TMP_DATE);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelOpened002
 * @tc.desc: OnChannelOpened with d2d channel and null pagingNonce returns write raw data failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest018, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    char peerDeviceId[] = "testPeerDeviceId";
    char peerSessionName[] = "testPeerSessionName";
    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    channel.channelType = CHANNEL_TYPE_PROXY;
    channel.peerDeviceId = peerDeviceId;
    channel.peerSessionName = peerSessionName;
    channel.isD2D = true;
    channel.pagingNonce = nullptr;

    int32_t ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED, ret);
}

/*
 * @tc.name: OnChannelOpened003
 * @tc.desc: OnChannelOpened with d2d channel covers extraData null and valid branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest019, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    char peerDeviceId[] = "testPeerDeviceId";
    char peerSessionName[] = "testPeerSessionName";
    char pagingNonce[64] = {0};
    char pagingSessionkey[64] = {0};
    char extraData[EXTRA_DATA_MAX_LEN] = {0};
    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    channel.channelType = CHANNEL_TYPE_PROXY;
    channel.peerDeviceId = peerDeviceId;
    channel.peerSessionName = peerSessionName;
    channel.isD2D = true;
    channel.pagingNonce = pagingNonce;
    channel.pagingSessionkey = pagingSessionkey;
    channel.dataLen = EXTRA_DATA_MAX_LEN;
    channel.extraData = nullptr;

    int32_t ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED, ret);

    channel.extraData = extraData;
    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelOpened004
 * @tc.desc: OnChannelOpened with d2d channel covers isServer branch with null and valid account id
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest020, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    char peerDeviceId[] = "testPeerDeviceId";
    char peerSessionName[] = "testPeerSessionName";
    char pagingNonce[64] = {0};
    char pagingSessionkey[64] = {0};
    char pagingAccountId[] = "testAccountId";
    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    channel.channelType = CHANNEL_TYPE_PROXY;
    channel.peerDeviceId = peerDeviceId;
    channel.peerSessionName = peerSessionName;
    channel.isD2D = true;
    channel.isServer = true;
    channel.pagingNonce = pagingNonce;
    channel.pagingSessionkey = pagingSessionkey;
    channel.pagingAccountId = nullptr;

    int32_t ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_IPC_ERR, ret);

    channel.pagingAccountId = pagingAccountId;
    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelOpened005
 * @tc.desc: OnChannelOpened with token type greater than hap covers peer extra access info branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest021, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    char peerDeviceId[] = "testPeerDeviceId";
    char peerSessionName[] = "testPeerSessionName";
    char peerExtraAccessInfo[] = "{}";
    char sessionKey[64] = {0};
    char groupId[] = "testGroupId";
    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    channel.channelType = CHANNEL_TYPE_PROXY;
    channel.peerDeviceId = peerDeviceId;
    channel.peerSessionName = peerSessionName;
    channel.isServer = true;
    channel.tokenType = 1; // test value greater than ACCESS_TOKEN_TYPE_HAP
    channel.peerExtraAccessInfo = nullptr;

    int32_t ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_IPC_ERR, ret);

    channel.peerExtraAccessInfo = peerExtraAccessInfo;
    channel.sessionKey = sessionKey;
    channel.keyLen = TEST_TMP_DATE;
    channel.groupId = groupId;
    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnChannelOpened006
 * @tc.desc: OnChannelOpened with invalid keyLen and null sessionKey returns write raw data failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest022, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    char peerDeviceId[] = "testPeerDeviceId";
    char peerSessionName[] = "testPeerSessionName";
    ChannelInfo channel = {0};
    const char *sessionName = "testSessionName";
    channel.channelType = CHANNEL_TYPE_PROXY;
    channel.peerDeviceId = peerDeviceId;
    channel.peerSessionName = peerSessionName;
    channel.keyLen = SESSION_KEY_LENGTH + 1;

    int32_t ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED, ret);

    channel.keyLen = TEST_TMP_DATE;
    channel.sessionKey = nullptr;
    ret = clientProxy->OnChannelOpened(sessionName, &channel);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_WRITERAWDATA_FAILED, ret);
}

/*
 * @tc.name: OnClientChannelOnQos002
 * @tc.desc: OnClientChannelOnQos test with normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest023, TestSize.Level1)
{
    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    QosTV qos[1] = {};
    int32_t ret = clientProxy->OnClientChannelOnQos(TEST_TMP_DATE, TEST_TMP_DATE, QOS_SATISFIED, qos, 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: OnProfileDeleted001
 * @tc.desc: OnProfileDeleted test with null remote, invalid and normal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientProxyStandardTest, TransClientProxyStandardTest024, TestSize.Level1)
{
    int64_t serviceIds[] = {TEST_TMP_DATE};
    sptr<TransClientProxy> nullProxy = new (std::nothrow) TransClientProxy(nullptr);
    ASSERT_TRUE(nullProxy != nullptr);
    int32_t ret = nullProxy->OnProfileDeleted(serviceIds, 1);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_REMOTE_NULL, ret);

    sptr<ISystemAbilityManager> saManager = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    sptr<IRemoteObject> remoteObject = saManager->GetSystemAbility(SOFTBUS_SA_ID);
    ASSERT_TRUE(remoteObject != nullptr);
    sptr<TransClientProxy> clientProxy = new (std::nothrow) TransClientProxy(remoteObject);
    ASSERT_TRUE(clientProxy != nullptr);

    ret = clientProxy->OnProfileDeleted(nullptr, 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnProfileDeleted(serviceIds, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = clientProxy->OnProfileDeleted(serviceIds, 1);
    EXPECT_EQ(SOFTBUS_OK, ret);
}
} // namespace OHOS