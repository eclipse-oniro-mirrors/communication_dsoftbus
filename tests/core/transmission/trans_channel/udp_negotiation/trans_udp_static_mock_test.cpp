/*
 * Copyright (c) 2025-2026 Huawei Device Co., Ltd.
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

#include "gtest/gtest.h"
#include <securec.h>

#include "softbus_adapter_mem.h"
#include "softbus_app_info.h"
#include "softbus_proxychannel_manager.c"
#include "trans_channel_callback.h"
#include "trans_udp_nego_static_test_mock.h"
#include "trans_udp_negotiation.c"

using namespace testing;
using namespace testing::ext;

namespace OHOS {

static int32_t TransGetRemoteUuidByAuthHandle(AuthHandle authHandle, char *peerUuid)
{
    int32_t ret = SOFTBUS_OK;
    if (authHandle.type == AUTH_LINK_TYPE_BLE) {
        AuthHandle authHandleTmp = { 0 };
        ret = TransProxyGetAuthId(authHandle.authId, &authHandleTmp);
        if (ret == SOFTBUS_TRANS_NODE_NOT_FOUND) {
            authHandleTmp.authId = authHandle.authId;
        }
        ret = AuthGetDeviceUuid(authHandleTmp.authId, peerUuid, UUID_BUF_LEN);
    } else {
        ret = AuthGetDeviceUuid(authHandle.authId, peerUuid, UUID_BUF_LEN);
    }
    if (ret != SOFTBUS_OK) {
        return ret;
    }
    return SOFTBUS_OK;
}
static int32_t DefaultOnChannelOpened(
    const char *pkgName, int32_t pid, const char *sessionName, const ChannelInfo *channel)
{
    (void)pkgName;
    (void)pid;
    (void)sessionName;
    (void)channel;
    return SOFTBUS_OK;
}

static int32_t DefaultOnChannelClosed(
    const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType, int32_t messageType)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)messageType;
    return SOFTBUS_OK;
}

static int32_t DefaultOnChannelOpenFailed(
    const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType, int32_t errCode)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)errCode;
    return SOFTBUS_OK;
}

static int32_t DefaultOnDataReceived(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType,
    TransReceiveData* receiveData)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    (void)receiveData;
    return SOFTBUS_OK;
}

static int32_t DefaultOnQosEvent(const char *pkgName, const QosParam *param)
{
    (void)pkgName;
    (void)param;
    return SOFTBUS_OK;
}

static int32_t DefaultGetPkgNameBySessionName(const char *sessionName, char *pkgName, uint16_t len)
{
    (void)sessionName;
    (void)pkgName;
    (void)len;
    return SOFTBUS_OK;
}

static int32_t DefaultGetUidAndPidBySessionName(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    (void)uid;
    (void)pid;
    return SOFTBUS_OK;
}

static int32_t DefaultOnChannelBind(const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType)
{
    (void)pkgName;
    (void)pid;
    (void)channelId;
    (void)channelType;
    return SOFTBUS_OK;
}

IServerChannelCallBack g_callbacks = {
    .OnChannelOpened = DefaultOnChannelOpened,
    .OnChannelClosed = DefaultOnChannelClosed,
    .OnChannelOpenFailed = DefaultOnChannelOpenFailed,
    .OnDataReceived = DefaultOnDataReceived,
    .OnQosEvent = DefaultOnQosEvent,
    .GetPkgNameBySessionName = DefaultGetPkgNameBySessionName,
    .GetUidAndPidBySessionName = DefaultGetUidAndPidBySessionName,
    .OnChannelBind = DefaultOnChannelBind
};

static int32_t GetLocalIpByRemoteIpTrue(const char *remoteIp, char *localIp, int32_t localIpSize)
{
    GTEST_LOG_(INFO) << "GetLocalIpByRemoteIpTrue enter";
    (void)remoteIp;
    (void)localIpSize;
    (void)strcpy_s(localIp, IP_LEN, "43.28.11.425");
    return SOFTBUS_OK;
}

static int32_t GetLocalIpByRemoteIpFalse(const char *remoteIp, char *localIp, int32_t localIpSize)
{
    GTEST_LOG_(INFO) << "GetLocalIpByRemoteIpFalse enter";
    (void)remoteIp;
    (void)localIp;
    (void)localIpSize;
    return SOFTBUS_CONN_GET_LOCAL_IP_BY_REMOTE_IP_FAILED;
}

static struct WifiDirectManager g_manager1 = {
    .getLocalIpByRemoteIp = GetLocalIpByRemoteIpTrue,
};

static struct WifiDirectManager g_manager2 = {
    .getLocalIpByRemoteIp = GetLocalIpByRemoteIpFalse,
};

static struct WifiDirectManager g_manager3 = {
    .getLocalIpByRemoteIp = nullptr,
};


class TransUdpStaticMockTest : public testing::Test {
public:
    TransUdpStaticMockTest()
    {}
    ~TransUdpStaticMockTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransUdpStaticMockTest::SetUpTestCase(void) { }

void TransUdpStaticMockTest::TearDownTestCase(void) { }


/**
 * @tc.name: AppendIpv6WithIfnameTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, AppendIpv6WithIfnameTest001, TestSize.Level1)
{
    int32_t ret = 0;
    char ip[] = "1234567890:1234567890:1234567890:1234567890:1234567890";
    int32_t ifIdx = 0;
    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = AppendIpv6WithIfname(ip, ifIdx);
    EXPECT_EQ(SOFTBUS_NETWORK_GET_NODE_INFO_ERR, ret);

    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_OK));
    ret = AppendIpv6WithIfname(ip, ifIdx);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    char newIp[] = "192.168.1,1";
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_OK));
    ret = AppendIpv6WithIfname(newIp, ifIdx);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: SetChannelInfoBySideTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, SetChannelInfoBySideTest001, TestSize.Level1)
{
    int32_t ret = 0;
    ChannelInfo *info = reinterpret_cast<ChannelInfo*>(SoftBusCalloc(sizeof(ChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    bool isServerSide = false;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    ret = SetChannelInfoBySide(nullptr, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    ret = SetChannelInfoBySide(info, isServerSide, nullptr);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    SoftBusFree(info);
    SoftBusFree(appInfo);
}

/**
 * @tc.name: SetChannelInfoBySideTest002
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, SetChannelInfoBySideTest002, TestSize.Level1)
{
    int32_t ret = 0;
    ChannelInfo *info = reinterpret_cast<ChannelInfo*>(SoftBusCalloc(sizeof(ChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    bool isServerSide = false;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    char ip[] = "192.168.1,1";

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillRepeatedly(Return(SOFTBUS_ERR));

    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    appInfo->routeType = WIFI_USB;
    (void)strcpy_s(info->peerIp, sizeof(info->peerIp), ip);
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_NETWORK_GET_NODE_INFO_ERR, ret);

    appInfo->udpConnType = UDP_CONN_TYPE_WIFI;
    appInfo->routeType = WIFI_USB;
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    appInfo->routeType = WIFI_P2P;
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(info);
    SoftBusFree(appInfo);
}

/**
 * @tc.name: SetChannelInfoBySideTest003
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, SetChannelInfoBySideTest003, TestSize.Level1)
{
    int32_t ret = 0;
    ChannelInfo *info = reinterpret_cast<ChannelInfo*>(SoftBusCalloc(sizeof(ChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    bool isServerSide = true;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    char ip[] = "192.168.1,1";

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillRepeatedly(Return(SOFTBUS_ERR));

    appInfo->myData.tokenType = ACEESS_TOKEN_TYPE_INVALID;
    appInfo->udpConnType = UDP_CONN_TYPE_WIFI;
    appInfo->routeType = WIFI_P2P;
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    appInfo->myData.tokenType = ACEESS_TOKEN_TYPE_INVALID;
    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    appInfo->routeType = WIFI_P2P;
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    appInfo->myData.tokenType = ACEESS_TOKEN_TYPE_INVALID;
    appInfo->udpConnType = UDP_CONN_TYPE_WIFI;
    appInfo->routeType = WIFI_USB;
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    appInfo->myData.tokenType = ACCESS_TOKEN_TYPE_SHELL;
    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    appInfo->routeType = WIFI_USB;
    (void)strcpy_s(info->myIp, sizeof(info->myIp), ip);
    ret = SetChannelInfoBySide(info, isServerSide, appInfo);
    EXPECT_EQ(SOFTBUS_NETWORK_GET_NODE_INFO_ERR, ret);

    SoftBusFree(info);
    SoftBusFree(appInfo);
}

/**
 * @tc.name: NotifyWifiByAddScenarioTest001
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyWifiByAddScenarioTest001, TestSize.Level1)
{
    int32_t pid = 0;
    StreamType streamType = COMMON_AUDIO_STREAM;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;

    EXPECT_CALL(TransUdpStaticMock, AddScenario).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    NotifyWifiByAddScenario(streamType, pid);
    EXPECT_EQ(SOFTBUS_OK, pid);

    EXPECT_CALL(TransUdpStaticMock, AddScenario).WillOnce(Return(SOFTBUS_OK));
    streamType = COMMON_VIDEO_STREAM;
    NotifyWifiByAddScenario(streamType, pid);
    EXPECT_EQ(SOFTBUS_OK, pid);
}

/**
 * @tc.name: ParseRequestAppInfoTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest001, TestSize.Level1)
{
    int32_t ret = 0;
    AuthHandle *authHandle = reinterpret_cast<AuthHandle*>(SoftBusCalloc(sizeof(AuthHandle)));
    ASSERT_TRUE(authHandle != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    (void)TransUdpChannelInit(&g_callbacks);
    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked).WillRepeatedly(
        Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillRepeatedly(Return(SOFTBUS_OK));

    appInfo->callingTokenId = 1;
    (void)strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), "123");
    (void)strcpy_s(appInfo->peerData.sessionName, sizeof(appInfo->peerData.sessionName), "");
    appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
    ret = ParseRequestAppInfo(*authHandle, nullptr, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    appInfo->callingTokenId = TOKENID_NOT_SET;
    authHandle->type = AUTH_LINK_TYPE_P2P;
    appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo->udpConnType = UDP_CONN_TYPE_WIFI;
    ret = ParseRequestAppInfo(*authHandle, nullptr, appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    ret = ParseRequestAppInfo(*authHandle, nullptr, appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    SoftBusFree(authHandle);
    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: ParseRequestAppInfoTest002
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest002, TestSize.Level1)
{
    (void)TransUdpChannelInit(&g_callbacks);
    AuthHandle authHandle = {
        .authId = 6859453
    };
    cJSON *cJson = cJSON_CreateObject();
    ASSERT_TRUE(cJson != nullptr);
    AppInfo appInfo = {
        .udpChannelOptType = TYPE_INVALID_CHANNEL
    };

    (void)TransUdpChannelInit(&g_callbacks);
    int32_t ret = ParseRequestAppInfo(authHandle, cJson, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_AUTH_NOT_FOUND));
    ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_PEER_PROC_ERR);

    int32_t osType = OTHER_OS_TYPE;
    char peerUuid[UUID_BUF_LEN] = "test.peer.uid123";
    (void)strcpy_s(appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "7645723048r4h20test");
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid)
        .WillOnce(DoAll(SetArrayArgument<1>(peerUuid, peerUuid + 32), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(osType), Return(SOFTBUS_OK)));
    bool tmp = AddNumberToJsonObject(cJson, "CHANNEL_TYPE", appInfo.udpChannelOptType);
    EXPECT_EQ(tmp, true);

    ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_TYPE);

    TransUdpChannelDeinit();
    cJSON_Delete(cJson);
}

/**
 * @tc.name: TransOnExchangeUdpInfoReplyTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransOnExchangeUdpInfoReplyTest001, TestSize.Level1)
{
    int64_t seq = 0;
    AuthHandle *authHandle = reinterpret_cast<AuthHandle*>(SoftBusCalloc(sizeof(AuthHandle)));
    ASSERT_TRUE(authHandle != nullptr);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransSetUdpChannelStatus).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelBySeq).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    TransOnExchangeUdpInfoReply(*authHandle, seq, nullptr);

    EXPECT_CALL(TransUdpStaticMock, TransSetUdpChannelStatus).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    TransOnExchangeUdpInfoReply(*authHandle, seq, nullptr);

    SoftBusFree(authHandle);
}

/**
 * @tc.name: ReportUdpRequestHandShakeStartEventTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ReportUdpRequestHandShakeStartEventTest001, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    NodeInfo *nodeInfo = reinterpret_cast<NodeInfo*>(SoftBusCalloc(sizeof(NodeInfo)));
    ASSERT_TRUE(nodeInfo != nullptr);
    TransEventExtra *extra = reinterpret_cast<TransEventExtra*>(SoftBusCalloc(sizeof(TransEventExtra)));
    ASSERT_TRUE(extra != nullptr);
    int64_t authId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    info->udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    EXPECT_CALL(TransUdpStaticMock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    ReportUdpRequestHandShakeStartEvent(info, nodeInfo, extra, authId);

    SoftBusFree(info);
    SoftBusFree(nodeInfo);
    SoftBusFree(extra);
}

/**
 * @tc.name: UdpOpenAuthConnTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest001, TestSize.Level1)
{
    int32_t ret = 0;
    const char *peerUdid = "1234";
    uint32_t requestId = 0;
    bool isMeta = true;
    int32_t linkType = LANE_USB;
    bool isClient = true;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetUsbConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_TRANS_UDP_GET_CHANNEL_FAILED, ret);
}

/**
 * @tc.name: TransDealUdpCheckCollabResultTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpCheckCollabResultTest001, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t checkResult = 0;
    pid_t callingPid = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = TransDealUdpCheckCollabResult(channelId, checkResult, callingPid);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/**
 * @tc.name: NotifyUdpChannelOpenedTest001
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenedTest001, TestSize.Level1)
{
    int32_t ret = 0;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    bool isServerSide = false;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetLaneIdByChannelId).WillOnce(Return(SOFTBUS_OK));
    ret = NotifyUdpChannelOpened(appInfo, isServerSide);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyUdpChannelOpenedTest002
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenedTest002, TestSize.Level1)
{
    int32_t ret = 0;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    bool isServerSide = false;
    IServerChannelCallBack temCallbacks = g_callbacks;
    temCallbacks.GetPkgNameBySessionName = [](const char *sessionName, char *pkgName, uint16_t len) -> int32_t {
        return SOFTBUS_INVALID_PARAM;
    };
    (void)TransUdpChannelInit(&temCallbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetLaneIdByChannelId).WillOnce(Return(SOFTBUS_OK));
    ret = NotifyUdpChannelOpened(appInfo, isServerSide);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_ERR));
    appInfo->udpConnType = UDP_CONN_TYPE_USB;
    appInfo->routeType = WIFI_USB;
    ret = NotifyUdpChannelOpened(appInfo, isServerSide);
    EXPECT_EQ(SOFTBUS_NETWORK_GET_NODE_INFO_ERR, ret);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyUdpChannelBindTest001
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelBindTest001, TestSize.Level1)
{
    int32_t ret = 0;
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    (void)TransUdpChannelInit(&g_callbacks);

    ret = NotifyUdpChannelBind(info);
    EXPECT_EQ(SOFTBUS_OK, ret);

    SoftBusFree(info);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyUdpChannelOpenFailedTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenFailedTest001, TestSize.Level1)
{
    int32_t ret = 0;
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    int32_t errCode = 0;
    IServerChannelCallBack temCallbacks = g_callbacks;
    temCallbacks.OnChannelOpenFailed = [](
        const char *pkgName, int32_t pid, int32_t channelId, int32_t channelType, int32_t errCode) -> int32_t {
            return SOFTBUS_INVALID_PARAM;
        };
    (void)TransUdpChannelInit(&temCallbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetDeviceState).WillOnce(Return(DEVICE_STATE_BUTT));
    info->isClient = true;
    ret = NotifyUdpChannelOpenFailed(info, errCode);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    SoftBusFree(info);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: AcceptUdpChannelAsServerTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, AcceptUdpChannelAsServerTest001, TestSize.Level1)
{
    int32_t ret = 0;
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    AuthHandle *authHandle = reinterpret_cast<AuthHandle*>(SoftBusCalloc(sizeof(AuthHandle)));
    ASSERT_TRUE(authHandle != nullptr);
    int64_t seq = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    g_channelIdFlagBitsMap = 0xFFFFFFFFFFFFFFFF;
    ret = AcceptUdpChannelAsServer(appInfo, authHandle, seq);
    EXPECT_EQ(SOFTBUS_TRANS_UDP_INVALID_CHANNEL_ID, ret);
    g_channelIdFlagBitsMap = 0;

    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    appInfo->channelCapability = 0xFFFFFFFF;
    ret = AcceptUdpChannelAsServer(appInfo, authHandle, seq);
    EXPECT_EQ(SOFTBUS_OK, ret);
    appInfo->channelCapability = 0;

    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransAddUdpChannel).WillOnce(Return(SOFTBUS_ERR));
    ret = AcceptUdpChannelAsServer(appInfo, authHandle, seq);
    EXPECT_EQ(SOFTBUS_TRANS_UDP_SERVER_ADD_CHANNEL_FAILED, ret);

    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK)).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransAddUdpChannel).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, CheckCollabRelation).WillOnce(Return(SOFTBUS_TRANS_NOT_NEED_CHECK_RELATION));
    ret = AcceptUdpChannelAsServer(appInfo, authHandle, seq);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    
    SoftBusFree(appInfo);
    SoftBusFree(authHandle);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyWifiByDelScenarioTest001
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyWifiByDelScenarioTest001, TestSize.Level1)
{
    int32_t pid = 0;
    StreamType streamType = COMMON_VIDEO_STREAM;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, DelScenario).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    NotifyWifiByDelScenario(streamType, pid);
    EXPECT_EQ(SOFTBUS_OK, pid);

    EXPECT_CALL(TransUdpStaticMock, DelScenario).WillOnce(Return(SOFTBUS_OK));
    streamType = COMMON_VIDEO_STREAM;
    NotifyWifiByDelScenario(streamType, pid);
}

/**
 * @tc.name: UdpModuleCbTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpModuleCbTest001, TestSize.Level1)
{
    AuthHandle authHandle = {0};
    authHandle.type = 0;
    AuthTransData *data = reinterpret_cast<AuthTransData*>(SoftBusCalloc(sizeof(AuthTransData)));
    ASSERT_TRUE(data != nullptr);
    data->data = (const uint8_t *)"{\"name\":\"John\", \"age\":30}";
    data->len = 24;
    UdpModuleCb(authHandle, data);

    authHandle.type = 16;
    UdpModuleCb(authHandle, data);
    SoftBusFree(data);
}


/**
 * @tc.name: UdpModuleCbTest002
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpModuleCbTest002, TestSize.Level1)
{
    AuthHandle authHandle = {0};
    authHandle.type = AUTH_LINK_TYPE_P2P;
    const char *temStr = "{\"key1\": \"value1\", \"key2\": 12345}";
    const uint8_t *str = (const uint8_t *)temStr;

    AuthTransData *data = reinterpret_cast<AuthTransData*>(SoftBusCalloc(sizeof(AuthTransData)));
    ASSERT_TRUE(data != nullptr);
    data->data = str;
    data->len = strlen(temStr);
    data->flag = 1;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransSetUdpChannelStatus).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    UdpModuleCb(authHandle, data);

    data->flag = 0;
    g_channelCb = &g_callbacks;
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    UdpModuleCb(authHandle, data);
    g_channelCb = nullptr;

    SoftBusFree(data);
}

/**
 * @tc.name: TransProcessAsyncOpenUdpChannelSuccessTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransProcessAsyncOpenUdpChannelSuccessTest001, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    UdpChannelInfo *channel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(channel != nullptr);
    channel->info.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetDeviceState).WillOnce(Return(DEVICE_STATE_BUTT));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).WillOnce(Return(SOFTBUS_OK));
    ret = TransProcessAsyncOpenUdpChannelSuccess(channel, channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    SoftBusFree(channel);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: HandleUdpGenUkResultTest001
 * @tc.desc: use nomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, HandleUdpGenUkResultTest001, TestSize.Level1)
{
    uint32_t requestId = 0;
    int32_t ukId = 0;
    int32_t reason = SOFTBUS_OK;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestGetRequestInfoByRequestId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestDeleteItem).WillRepeatedly(Return(SOFTBUS_OK));
    HandleUdpGenUkResult(requestId, ukId, reason);
    EXPECT_EQ(SOFTBUS_OK, reason);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: HandleUdpGenUkResultTest002
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, HandleUdpGenUkResultTest002, TestSize.Level1)
{
    uint32_t requestId = 0;
    int32_t ukId = 0;
    int32_t reason = SOFTBUS_OK;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestGetRequestInfoByRequestId).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestDeleteItem).WillRepeatedly(Return(SOFTBUS_OK));
    HandleUdpGenUkResult(requestId, ukId, reason);

    EXPECT_CALL(TransUdpStaticMock, TransUkRequestGetRequestInfoByRequestId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById).WillOnce(Return(SOFTBUS_ERR));
    HandleUdpGenUkResult(requestId, ukId, reason);
    EXPECT_EQ(SOFTBUS_OK, reason);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest001
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest001, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    AccessInfo *accessInfo = reinterpret_cast<AccessInfo*>(SoftBusCalloc(sizeof(AccessInfo)));
    ASSERT_TRUE(accessInfo != nullptr);
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, accessInfo, callingPid);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest002
 * @tc.desc: use abnomal parameter
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest002, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_INVALID_PARAM;
    int32_t udpPort = 0;
    AccessInfo *accessInfo = reinterpret_cast<AccessInfo*>(SoftBusCalloc(sizeof(AccessInfo)));
    ASSERT_TRUE(accessInfo != nullptr);
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, accessInfo, callingPid);
    EXPECT_EQ(SOFTBUS_OK, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransGetRemoteUuidByAuthHandle001
 * @tc.desc: TransGetRemoteUuidByAuthHandle test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransGetRemoteUuidByAuthHandle001, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 4848448,
        .type = AUTH_LINK_TYPE_BLE
    };
    char peerUid[UUID_BUF_LEN];

    g_proxyChannelList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyChannelList != nullptr);

    ProxyChannelInfo *proxyChannelInfo = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(proxyChannelInfo != nullptr);
    proxyChannelInfo->authHandle = authHandle;
    proxyChannelInfo->channelId = 1234;
    ListAdd(&(g_proxyChannelList->list), &(proxyChannelInfo->node));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_NOT_FIND));
    int32_t ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUid);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUid);
    EXPECT_EQ(ret, SOFTBUS_OK);

    authHandle.type = AUTH_LINK_TYPE_WIFI;
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_NOT_FIND));
    ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUid);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUid);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ListDelete(&(proxyChannelInfo->node));
    SoftBusFree(proxyChannelInfo);
    DestroySoftBusList(g_proxyChannelList);
    g_proxyChannelList = nullptr;
}

/**
 * @tc.name: TransGetRemoteUuidByAuthHandle002
 * @tc.desc: TransGetRemoteUuidByAuthHandle test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransGetRemoteUuidByAuthHandle002, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 6666,
        .type = AUTH_LINK_TYPE_BLE
    };
    char peerUid[UUID_BUF_LEN];

    g_proxyChannelList = CreateSoftBusList();
    ASSERT_TRUE(g_proxyChannelList != nullptr);

    ProxyChannelInfo *proxyChannelInfo = static_cast<ProxyChannelInfo *>(SoftBusCalloc(sizeof(ProxyChannelInfo)));
    ASSERT_TRUE(proxyChannelInfo != nullptr);
    proxyChannelInfo->authHandle = authHandle;
    proxyChannelInfo->channelId = 6666;
    ListAdd(&(g_proxyChannelList->list), &(proxyChannelInfo->node));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = TransGetRemoteUuidByAuthHandle(authHandle, peerUid);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ListDelete(&(proxyChannelInfo->node));
    SoftBusFree(proxyChannelInfo);
    DestroySoftBusList(g_proxyChannelList);
    g_proxyChannelList = nullptr;
}

/**
 * @tc.name: TransGetUdpChannelLocalIp001
 * @tc.desc: TransGetUdpChannelLocalIp test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransGetUdpChannelLocalIp001, TestSize.Level1)
{
    AuthHandle authHandle = {
        .type = AUTH_LINK_TYPE_ENHANCED_P2P
    };
    AppInfo appInfo = {
        .osType = OTHER_OS_TYPE,
        .routeType = WIFI_P2P,
        .metaType = META_HA
    };

    int32_t ret = TransGetUdpChannelLocalIp(authHandle, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetLocalIpByMetaNodeIdPacked)
        .WillOnce(Return(SOFTBUS_TRANS_GET_LOCAL_IP_FAILED));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_LANE_GET_LEDGER_INFO_ERR);

    char localIp[IP_LEN] = "00.11.22.34";
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetLocalIpByMetaNodeIdPacked)
        .WillOnce(DoAll(SetArrayArgument<1>(localIp, localIp + 15), Return(SOFTBUS_OK)));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: TransGetUdpChannelLocalIp002
 * @tc.desc: TransGetUdpChannelLocalIp test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransGetUdpChannelLocalIp002, TestSize.Level1)
{
    AppInfo appInfo = {
        .osType = OH_OS_TYPE,
        .udpConnType = UDP_CONN_TYPE_WIFI,
        .routeType = WIFI_P2P
    };
    AuthHandle authHandle;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    int32_t ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    char localIp[IP_LEN] = "44.33.22.11";
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx)
        .WillOnce(DoAll(SetArrayArgument<1>(localIp, localIp + 15), Return(SOFTBUS_OK)));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    appInfo.udpConnType = UDP_CONN_TYPE_USB;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx)
        .WillOnce(DoAll(SetArrayArgument<1>(localIp, localIp + 15), Return(SOFTBUS_OK)));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    appInfo.udpConnType = UDP_CONN_TYPE_P2P;
    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(nullptr));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_INIT_FAILED);

    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager3));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_INIT_FAILED);

    (void)strcpy_s(appInfo.peerData.addr, IP_LEN, "77.48.52.11");
    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager2));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_CONN_GET_LOCAL_IP_BY_REMOTE_IP_FAILED);

    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager1));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/**
 * @tc.name: BuildUdpReplyExtra001
 * @tc.desc: BuildUdpReplyExtra test
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, BuildUdpReplyExtra001, TestSize.Level1)
{
    int64_t authId = 123456789;
    int64_t channelId = 987654321;

    TransEventExtra extra = BuildUdpReplyExtra(authId, channelId);
    EXPECT_EQ(extra.socketName, nullptr);
    EXPECT_EQ(extra.peerNetworkId, nullptr);
    EXPECT_EQ(extra.calleePkg, nullptr);
    EXPECT_EQ(extra.callerPkg, nullptr);
    EXPECT_EQ(extra.channelId, (int32_t)channelId);
    EXPECT_EQ(extra.authId, (int32_t)authId);
    EXPECT_EQ(extra.result, EVENT_STAGE_RESULT_OK);

    authId = -123456789;
    channelId = -987654321;
    extra = BuildUdpReplyExtra(authId, channelId);
    EXPECT_EQ(extra.socketName, nullptr);
    EXPECT_EQ(extra.peerNetworkId, nullptr);
    EXPECT_EQ(extra.calleePkg, nullptr);
    EXPECT_EQ(extra.callerPkg, nullptr);
    EXPECT_EQ(extra.channelId, (int32_t)channelId);
    EXPECT_EQ(extra.authId, (int32_t)authId);
    EXPECT_EQ(extra.result, EVENT_STAGE_RESULT_OK);
}

/**
 * @tc.name: ParseRequestAppInfoTest003
 * @tc.desc: Should return SOFTBUS_TRANS_TCP_GET_AUTHID_FAILED when AuthMetaGetPidByAuthIdPacked fails
 *           and isMeta is true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest003, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 12345
    };
    cJSON *cJson = cJSON_CreateObject();
    ASSERT_TRUE(cJson != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo.callingTokenId = 1;
    (void)strcpy_s(appInfo.myData.sessionName, sizeof(appInfo.myData.sessionName), "test.session");
    (void)strcpy_s(appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "testDeviceId");
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    int32_t ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransUdpChannelDeinit();
    cJSON_Delete(cJson);
}

/**
 * @tc.name: ParseRequestAppInfoTest004
 * @tc.desc: Should return SOFTBUS_TRANS_QUERY_PERMISSION_FAILED when authMeta pid does not match local pid
 *           and isMeta is true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest004, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 12345
    };
    cJSON *cJson = cJSON_CreateObject();
    ASSERT_TRUE(cJson != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo.callingTokenId = 1;
    appInfo.myData.uid = 1026;
    appInfo.myData.pid = 100;
    (void)strcpy_s(appInfo.myData.sessionName, sizeof(appInfo.myData.sessionName), "test.session");
    (void)strcpy_s(appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "testDeviceId");
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(200), Return(SOFTBUS_OK)));
    int32_t ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_QUERY_PERMISSION_FAILED);

    TransUdpChannelDeinit();
    cJSON_Delete(cJson);
}

/**
 * @tc.name: ParseRequestAppInfoTest005
 * @tc.desc: Should pass pid check when authMeta pid matches local pid and isMeta is true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest005, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 12345,
        .type = AUTH_LINK_TYPE_P2P
    };
    cJSON *cJson = cJSON_CreateObject();
    ASSERT_TRUE(cJson != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo.callingTokenId = 1;
    appInfo.myData.uid = 1026;
    appInfo.myData.pid = 100;
    (void)strcpy_s(appInfo.myData.sessionName, sizeof(appInfo.myData.sessionName), "test.session");
    (void)strcpy_s(appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "testDeviceId");
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked)
        .WillOnce(DoAll(SetArgPointee<1>(100), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx)
        .WillRepeatedly(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    int32_t ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_GET_NODE_INFO_ERR);

    TransUdpChannelDeinit();
    cJSON_Delete(cJson);
}

/**
 * @tc.name: ParseRequestAppInfoTest006
 * @tc.desc: Should skip pid check when isMeta is false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoTest006, TestSize.Level1)
{
    AuthHandle authHandle = {
        .authId = 12345,
        .type = AUTH_LINK_TYPE_WIFI
    };
    cJSON *cJson = cJSON_CreateObject();
    ASSERT_TRUE(cJson != nullptr);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo.callingTokenId = 1;
    (void)strcpy_s(appInfo.myData.sessionName, sizeof(appInfo.myData.sessionName), "test.session");
    (void)strcpy_s(appInfo.peerData.deviceId, DEVICE_ID_SIZE_MAX, "testDeviceId");
    (void)TransUdpChannelInit(&g_callbacks);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx)
        .WillRepeatedly(Return(SOFTBUS_NETWORK_GET_NODE_INFO_ERR));
    int32_t ret = ParseRequestAppInfo(authHandle, cJson, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_GET_NODE_INFO_ERR);

    TransUdpChannelDeinit();
    cJSON_Delete(cJson);
}

/**
 * @tc.name: TransUdpChannelInitNullCbTest
 * @tc.desc: TransUdpChannelInit with NULL callback returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransUdpChannelInitNullCbTest, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/**
 * @tc.name: NotifyUdpChannelOpenedCbNullTest
 * @tc.desc: NotifyUdpChannelOpened with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenedCbNullTest, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = NotifyUdpChannelOpened(appInfo, false);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
    SoftBusFree(appInfo);
}

/**
 * @tc.name: NotifyUdpChannelClosedCbNullTest
 * @tc.desc: NotifyUdpChannelClosed with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelClosedCbNullTest, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    int32_t ret = NotifyUdpChannelClosed(info, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
    SoftBusFree(info);
}

/**
 * @tc.name: NotifyUdpChannelBindCbNullTest
 * @tc.desc: NotifyUdpChannelBind with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelBindCbNullTest, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    int32_t ret = NotifyUdpChannelBind(info);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
    SoftBusFree(info);
}

/**
 * @tc.name: NotifyUdpChannelOpenFailedCbNullTest
 * @tc.desc: NotifyUdpChannelOpenFailed with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenFailedCbNullTest, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    int32_t ret = NotifyUdpChannelOpenFailed(info, 0);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
    SoftBusFree(info);
}

/**
 * @tc.name: NotifyUdpQosEventCbNullTest
 * @tc.desc: NotifyUdpQosEvent with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpQosEventCbNullTest, TestSize.Level1)
{
    int32_t ret = NotifyUdpQosEvent(nullptr, 0, 0, nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
}

/**
 * @tc.name: ParseRequestAppInfoCbNullTest
 * @tc.desc: ParseRequestAppInfo with g_channelCb NULL returns SOFTBUS_TRANS_INIT_FAILED
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ParseRequestAppInfoCbNullTest, TestSize.Level1)
{
    AuthHandle authHandle = {0};
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = ParseRequestAppInfo(authHandle, nullptr, appInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INIT_FAILED);
    SoftBusFree(appInfo);
}

/**
 * @tc.name: HandleUdpGenUkResultTest003
 * @tc.desc: HandleUdpGenUkResult with reason not SOFTBUS_OK, process abnormal channel state
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, HandleUdpGenUkResultTest003, TestSize.Level1)
{
    uint32_t requestId = 0;
    int32_t ukId = 0;
    int32_t reason = SOFTBUS_ERR;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    channel.info.udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestGetRequestInfoByRequestId).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetDeviceState).WillRepeatedly(Return(DEVICE_STATE_BUTT));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUkRequestDeleteItem).WillOnce(Return(SOFTBUS_OK));
    HandleUdpGenUkResult(requestId, ukId, reason);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransProcessUdpCapabilityTest001
 * @tc.desc: other os meta sdk without permission, disable cancel encryption bit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransProcessUdpCapabilityTest001, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->osType = OTHER_OS_TYPE;
    appInfo->metaType = META_SDK;
    appInfo->myData.uid = 1;
    appInfo->udpConnType = UDP_CONN_TYPE_WIFI;
    appInfo->businessType = BUSINESS_TYPE_STREAM;
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION);
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_MULTIPATH_OFFSET);

    TransProcessUdpCapability(appInfo);
    EXPECT_EQ(GetCapabilityBit(appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION), false);
    EXPECT_EQ(appInfo->enableMultipath, true);

    SoftBusFree(appInfo);
}

/**
 * @tc.name: TransProcessUdpCapabilityTest002
 * @tc.desc: other os meta sdk with permission, keep cancel encryption bit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransProcessUdpCapabilityTest002, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->osType = OTHER_OS_TYPE;
    appInfo->metaType = META_SDK;
    appInfo->myData.uid = COLLABORATION_FWK_UID;
    appInfo->udpConnType = UDP_CONN_TYPE_P2P;
    appInfo->businessType = BUSINESS_TYPE_FILE;
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION);

    TransProcessUdpCapability(appInfo);
    EXPECT_EQ(GetCapabilityBit(appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION), true);

    SoftBusFree(appInfo);
}

/**
 * @tc.name: TransProcessUdpCapabilityTest003
 * @tc.desc: not other os and businessType not file, disable cancel encryption bit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransProcessUdpCapabilityTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->osType = OH_OS_TYPE;
    appInfo->businessType = BUSINESS_TYPE_STREAM;
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION);

    TransProcessUdpCapability(appInfo);
    EXPECT_EQ(GetCapabilityBit(appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION), false);

    SoftBusFree(appInfo);
}

/**
 * @tc.name: TransProcessUdpCapabilityTest004
 * @tc.desc: cancel encryption bit not set, keep capability and parse multipath bits
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransProcessUdpCapabilityTest004, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->osType = OH_OS_TYPE;
    appInfo->businessType = BUSINESS_TYPE_STREAM;
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_MULTIPATH_OFFSET);
    EnableCapabilityBit(&appInfo->udpChannelCapability, CHANNEL_ISMULTINEG_OFFSET);

    TransProcessUdpCapability(appInfo);
    EXPECT_EQ(appInfo->enableMultipath, true);
    EXPECT_EQ(appInfo->isMultiNeg, true);
    EXPECT_EQ(GetCapabilityBit(appInfo->udpChannelCapability, UDP_CHANNEL_CANCEL_ENCRYPTION), false);

    SoftBusFree(appInfo);
}

/**
 * @tc.name: UdpOpenAuthConnTest002
 * @tc.desc: peerUdid null and get all auth conn info failed, return fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest002, TestSize.Level1)
{
    int32_t ret = 0;
    uint32_t requestId = 0;
    bool isMeta = true;
    int32_t linkType = LANE_P2P;
    bool isClient = true;

    ret = UdpOpenAuthConn(nullptr, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    const char *peerUdid = "1234";
    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthGetConnInfoBySide).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthGetPreferConnInfo).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_ERR));
    ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/**
 * @tc.name: UdpOpenAuthConnTest003
 * @tc.desc: retry get prefer auth conn info success but open auth conn failed, return fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest003, TestSize.Level1)
{
    int32_t ret = 0;
    const char *peerUdid = "1234";
    uint32_t requestId = 0;
    bool isMeta = false;
    int32_t linkType = LANE_P2P;
    bool isClient = true;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthGetPreferConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthOpenConn).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_ERR));
    ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/**
 * @tc.name: UdpOpenAuthConnTest004
 * @tc.desc: get hml auth conn info and open auth conn success, return ok
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest004, TestSize.Level1)
{
    int32_t ret = 0;
    const char *peerUdid = "1234";
    uint32_t requestId = 0;
    bool isMeta = false;
    int32_t linkType = LANE_HML;
    bool isClient = true;

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetHmlConnInfo).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: NotifyWifiByAddScenarioTest002
 * @tc.desc: streamType not audio or video, AddScenario not called
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyWifiByAddScenarioTest002, TestSize.Level1)
{
    int32_t pid = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AddScenario).Times(0);
    NotifyWifiByAddScenario(RAW_STREAM, pid);
    NotifyWifiByAddScenario(VIDEO_SLICE_STREAM, pid);
}

/**
 * @tc.name: NotifyWifiByDelScenarioTest002
 * @tc.desc: cover audio stream branch and non av stream not call DelScenario
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyWifiByDelScenarioTest002, TestSize.Level1)
{
    int32_t pid = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, DelScenario).WillOnce(Return(SOFTBUS_OK));
    NotifyWifiByDelScenario(COMMON_AUDIO_STREAM, pid);

    EXPECT_CALL(TransUdpStaticMock, DelScenario).Times(0);
    NotifyWifiByDelScenario(RAW_STREAM, pid);
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest003
 * @tc.desc: callingPid not match channel pid, return check pid error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest003, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    AccessInfo *accessInfo = reinterpret_cast<AccessInfo*>(SoftBusCalloc(sizeof(AccessInfo)));
    ASSERT_TRUE(accessInfo != nullptr);
    pid_t callingPid = 1;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    channel.info.myData.pid = callingPid + 1;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, accessInfo, callingPid);
    EXPECT_EQ(SOFTBUS_TRANS_CHECK_PID_ERROR, ret);

    SoftBusFree(accessInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest004
 * @tc.desc: sink generate key with invalid userId, disable encrypt bit and process success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest004, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    AccessInfo *accessInfo = reinterpret_cast<AccessInfo*>(SoftBusCalloc(sizeof(AccessInfo)));
    ASSERT_TRUE(accessInfo != nullptr);
    accessInfo->userId = INVALID_USER_ID;
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    channel.info.myData.tokenType = ACCESS_TOKEN_TYPE_SHELL;
    EnableCapabilityBit(&channel.info.channelCapability, TRANS_CHANNEL_SINK_GENERATE_KEY_OFFSET);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillRepeatedly(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, accessInfo, callingPid);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, ret);

    SoftBusFree(accessInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransGetUdpChannelLocalIp003
 * @tc.desc: get udp channel local ip when osType is OTHER_OS_TYPE and metaType is not META_HA,
 *           covers the non-meta branch (udpConnType switch) for other os type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransGetUdpChannelLocalIp003, TestSize.Level1)
{
    AuthHandle authHandle = { .authId = 100, .type = AUTH_LINK_TYPE_WIFI };
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo.osType = OTHER_OS_TYPE;
    appInfo.metaType = META_SDK;
    appInfo.udpConnType = UDP_CONN_TYPE_WIFI;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_ERR));
    int32_t ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(WIFI_STA, appInfo.routeType);

    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_OK));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(WIFI_STA, appInfo.routeType);

    appInfo.udpConnType = UDP_CONN_TYPE_P2P;
    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager3));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_WIFI_DIRECT_INIT_FAILED, ret);
    EXPECT_EQ(WIFI_P2P, appInfo.routeType);

    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager2));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_CONN_GET_LOCAL_IP_BY_REMOTE_IP_FAILED, ret);

    EXPECT_CALL(TransUdpStaticMock, GetWifiDirectManager).WillOnce(Return(&g_manager1));
    ret = TransGetUdpChannelLocalIp(authHandle, &appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(WIFI_P2P, appInfo.routeType);
}

/**
 * @tc.name: TransOnExchangeUdpInfoRequestTest001
 * @tc.desc: linkedChannelId >= 0 but linked channel not found, then GetTokenTypeBySessionName
 *           failed and SendReplyErrInfo failed, covers error exit branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransOnExchangeUdpInfoRequestTest001, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    int64_t authId = 100;
    int64_t seq = 1;
    AuthHandle authHandle = { .authId = authId, .type = 100 };
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo)
        .WillOnce(Invoke([](const cJSON *json, AppInfo *appInfo) {
            (void)json;
            (void)strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                "com.test.session");
            appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
            appInfo->linkedChannelId = 1000;
            appInfo->callingTokenId = TOKENID_NOT_SET;
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    TransOnExchangeUdpInfoRequest(authHandle, seq, msg);

    TransUdpChannelDeinit();
    cJSON_Delete(msg);
}

/**
 * @tc.name: TransOnExchangeUdpInfoRequestTest002
 * @tc.desc: linkedChannelId < 0, covers skip of TransGetUdpChannelByPeerId branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransOnExchangeUdpInfoRequestTest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    int64_t authId = 100;
    int64_t seq = 1;
    AuthHandle authHandle = { .authId = authId, .type = 100 };
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo)
        .WillOnce(Invoke([](const cJSON *json, AppInfo *appInfo) {
            (void)json;
            (void)strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                "com.test.session");
            appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
            appInfo->linkedChannelId = -1;
            appInfo->callingTokenId = TOKENID_NOT_SET;
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    TransOnExchangeUdpInfoRequest(authHandle, seq, msg);

    TransUdpChannelDeinit();
    cJSON_Delete(msg);
}

/**
 * @tc.name: TransOnExchangeUdpInfoRequestTest003
 * @tc.desc: linkedChannelId >= 0 and linked channel found in channel manager,
 *           covers TransGetUdpChannelByPeerId success branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransOnExchangeUdpInfoRequestTest003, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    int64_t authId = 100;
    int64_t seq = 1;
    AuthHandle authHandle = { .authId = authId, .type = 100 };
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    UdpChannelInfo *linkedChannel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(linkedChannel != nullptr);
    linkedChannel->info.myData.channelId = 1001;
    linkedChannel->info.peerData.channelId = 1000;
    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListAdd(&(GetUdpChannelMgrHead()->list), &linkedChannel->node);
    (void)ReleaseUdpChannelLock();

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPeerMetaNodeIdByPeerAuthIdPacked)
        .WillOnce(Return(SOFTBUS_NOT_FIND));
    EXPECT_CALL(TransUdpStaticMock, AuthGetDeviceUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUnpackRequestUdpInfo)
        .WillOnce(Invoke([](const cJSON *json, AppInfo *appInfo) {
            (void)json;
            (void)strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName),
                "com.test.session");
            appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
            appInfo->linkedChannelId = 1000;
            appInfo->callingTokenId = TOKENID_NOT_SET;
            return SOFTBUS_OK;
        }));
    EXPECT_CALL(TransUdpStaticMock, AuthMetaGetPidByAuthIdPacked).WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    TransOnExchangeUdpInfoRequest(authHandle, seq, msg);

    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListDelete(&linkedChannel->node);
    (void)ReleaseUdpChannelLock();
    SoftBusFree(linkedChannel);
    TransUdpChannelDeinit();
    cJSON_Delete(msg);
}

/**
 * @tc.name: PrepareAppInfoForUdpOpenTest001
 * @tc.desc: CONNECT_TCP with LNN_PROTOCOL_USB, covers SoftBusGenerateSessionKey failed branch
 *           and get local ip by USB_IF failed/success branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, PrepareAppInfoForUdpOpenTest001, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_USB;
    int32_t channelId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_ERR));
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_ERR));
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(UDP_CONN_TYPE_USB, appInfo->udpConnType);
    EXPECT_EQ(WIFI_USB, appInfo->routeType);

    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_OK));
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_GE(channelId, 0);
    ReleaseUdpChannelId(channelId);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: PrepareAppInfoForUdpOpenTest002
 * @tc.desc: CONNECT_TCP with LNN_PROTOCOL_IP, covers get local ip by WLAN_IF
 *           failed/success branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, PrepareAppInfoForUdpOpenTest002, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    connOpt.type = CONNECT_TCP;
    connOpt.socketOption.protocol = LNN_PROTOCOL_IP;
    int32_t channelId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_ERR));
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_ERR, ret);
    EXPECT_EQ(UDP_CONN_TYPE_WIFI, appInfo->udpConnType);
    EXPECT_EQ(WIFI_STA, appInfo->routeType);

    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).WillOnce(Return(SOFTBUS_OK));
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_GE(channelId, 0);
    ReleaseUdpChannelId(channelId);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: PrepareAppInfoForUdpOpenTest003
 * @tc.desc: CONNECT_P2P, CONNECT_P2P_REUSE and CONNECT_HML, covers p2p branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, PrepareAppInfoForUdpOpenTest003, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t channelId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfoByIfnameIdx).Times(0);

    connOpt.type = CONNECT_P2P;
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(UDP_CONN_TYPE_P2P, appInfo->udpConnType);
    EXPECT_EQ(WIFI_P2P, appInfo->routeType);
    EXPECT_GE(channelId, 0);
    ReleaseUdpChannelId(channelId);

    connOpt.type = CONNECT_P2P_REUSE;
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(UDP_CONN_TYPE_P2P, appInfo->udpConnType);
    EXPECT_EQ(WIFI_P2P, appInfo->routeType);
    EXPECT_GE(channelId, 0);
    ReleaseUdpChannelId(channelId);

    connOpt.type = CONNECT_HML;
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(UDP_CONN_TYPE_P2P, appInfo->udpConnType);
    EXPECT_EQ(WIFI_P2P, appInfo->routeType);
    EXPECT_GE(channelId, 0);
    ReleaseUdpChannelId(channelId);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: PrepareAppInfoForUdpOpenTest004
 * @tc.desc: invalid connect type and udp channel id exhausted, covers default branch
 *           and GenerateUdpChannelId failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, PrepareAppInfoForUdpOpenTest004, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ConnectOption connOpt;
    (void)memset_s(&connOpt, sizeof(ConnectOption), 0, sizeof(ConnectOption));
    int32_t channelId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillRepeatedly(Return(SOFTBUS_OK));

    connOpt.type = CONNECT_TYPE_MAX;
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_CONN_INVALID_CONN_TYPE, ret);

    uint64_t oldFlagBitsMap = g_channelIdFlagBitsMap;
    g_channelIdFlagBitsMap = 0xFFFFFFFFFFFFFFFF;
    connOpt.type = CONNECT_P2P;
    ret = PrepareAppInfoForUdpOpen(&connOpt, appInfo, &channelId);
    EXPECT_EQ(SOFTBUS_TRANS_UDP_INVALID_CHANNEL_ID, ret);
    g_channelIdFlagBitsMap = oldFlagBitsMap;

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: UdpOpenAuthConnTest005
 * @tc.desc: OTHER_OS_TYPE branch, AuthGetConnInfoBySide and AuthGetPreferConnInfo all failed,
 *           covers other os type fallback branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest005, TestSize.Level1)
{
    const char *peerUdid = "1234";
    uint32_t requestId = 0;
    bool isMeta = true;
    int32_t linkType = LANE_P2P;
    bool isClient = true;
    int32_t osType = OTHER_OS_TYPE;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(osType), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, AuthGetConnInfoBySide).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthGetPreferConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_ERR));
    int32_t ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_ERR, ret);
}

/**
 * @tc.name: UdpOpenAuthConnTest006
 * @tc.desc: not OTHER_OS_TYPE and isMeta is true, AuthGetConnInfoBySide success and open auth
 *           success, covers isMeta fallback branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, UdpOpenAuthConnTest006, TestSize.Level1)
{
    const char *peerUdid = "1234";
    uint32_t requestId = 0;
    bool isMeta = true;
    int32_t linkType = LANE_P2P;
    bool isClient = true;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthGetConnInfoBySide).WillOnce(Return(SOFTBUS_OK));
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    EXPECT_CALL(TransUdpStaticMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    int32_t ret = UdpOpenAuthConn(peerUdid, requestId, isMeta, linkType, isClient);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/**
 * @tc.name: OpenAuthConnForUdpNegotiationTest001
 * @tc.desc: invalid param, channel not found and KEY_TYPE_META success path
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, OpenAuthConnForUdpNegotiationTest001, TestSize.Level1)
{
    int32_t ret = OpenAuthConnForUdpNegotiation(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;

    UdpChannelInfo *channel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(channel != nullptr);
    channel->info.myData.channelId = 500;
    ret = OpenAuthConnForUdpNegotiation(channel);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    channel->info.keyType = KEY_TYPE_META;
    channel->info.linkType = LANE_P2P;
    channel->info.isClient = true;
    (void)strcpy_s(channel->info.peerNetWorkId, sizeof(channel->info.peerNetWorkId), "peerNet");
    (void)strcpy_s(channel->info.peerData.deviceId, sizeof(channel->info.peerData.deviceId), "udid123");
    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListAdd(&(GetUdpChannelMgrHead()->list), &channel->node);
    (void)ReleaseUdpChannelLock();

    UdpChannelInfo getChannel;
    (void)memset_s(&getChannel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthGetConnInfoBySide).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, AuthOpenConn).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId)
        .WillOnce(DoAll(SetArgPointee<1>(getChannel), Return(SOFTBUS_OK)));
    ret = OpenAuthConnForUdpNegotiation(channel);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    UdpChannelInfo *obj = TransGetChannelObj(500);
    ASSERT_TRUE(obj != nullptr);
    EXPECT_EQ(UDP_CHANNEL_STATUS_OPEN_AUTH, obj->status);
    EXPECT_NE(0u, obj->requestId);
    ListDelete(&channel->node);
    (void)ReleaseUdpChannelLock();
    SoftBusFree(channel);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: OpenAuthConnForUdpNegotiationTest002
 * @tc.desc: KEY_TYPE_DEFAULT goes through TransUdpGetAuthType and UdpOpenAuthConn failed,
 *           covers key type write back and open auth failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, OpenAuthConnForUdpNegotiationTest002, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;

    UdpChannelInfo *channel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(channel != nullptr);
    channel->info.myData.channelId = 501;
    channel->info.keyType = KEY_TYPE_DEFAULT;
    channel->info.linkType = LANE_P2P;
    channel->info.isClient = true;
    (void)strcpy_s(channel->info.peerNetWorkId, sizeof(channel->info.peerNetWorkId), "peerNet");
    (void)strcpy_s(channel->info.peerData.deviceId, sizeof(channel->info.peerData.deviceId), "udid123");
    (void)strcpy_s(channel->info.myData.sessionName, sizeof(channel->info.myData.sessionName),
        "com.test.session");
    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListAdd(&(GetUdpChannelMgrHead()->list), &channel->node);
    (void)ReleaseUdpChannelLock();

    EXPECT_CALL(TransUdpStaticMock, TransGetAuthTypeByNetWorkId).WillOnce(Return(false));
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthGetPreferConnInfo).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_ERR));
    ret = OpenAuthConnForUdpNegotiation(channel);
    EXPECT_EQ(SOFTBUS_TRANS_OPEN_AUTH_CHANNEL_FAILED, ret);

    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    UdpChannelInfo *obj = TransGetChannelObj(501);
    ASSERT_TRUE(obj != nullptr);
    EXPECT_EQ(KEY_TYPE_NORMAL, obj->info.keyType);
    ListDelete(&channel->node);
    (void)ReleaseUdpChannelLock();
    SoftBusFree(channel);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: AcceptUdpChannelAsServerTest002
 * @tc.desc: sink session key generate failed, covers CheckAndGenerateSinkSessionKey failed branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, AcceptUdpChannelAsServerTest002, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    AuthHandle *authHandle = reinterpret_cast<AuthHandle*>(SoftBusCalloc(sizeof(AuthHandle)));
    ASSERT_TRUE(authHandle != nullptr);
    int64_t seq = 0;
    appInfo->osType = OH_OS_TYPE;
    EnableCapabilityBit(&appInfo->channelCapability, TRANS_CHANNEL_SINK_GENERATE_KEY_OFFSET);
    int32_t osType = OH_OS_TYPE;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId)
        .WillOnce(DoAll(SetArgPointee<1>(osType), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, SoftBusGenerateSessionKey).WillOnce(Return(SOFTBUS_ERR));
    ret = AcceptUdpChannelAsServer(appInfo, authHandle, seq);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    SoftBusFree(appInfo);
    SoftBusFree(authHandle);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyUdpChannelOpenedTest003
 * @tc.desc: osType is OTHER_OS_TYPE with multipath enabled and OnChannelOpened failed,
 *           then LnnGetNetworkIdByUuid failed, covers these branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelOpenedTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    bool isServerSide = false;
    IServerChannelCallBack temCallbacks = g_callbacks;
    temCallbacks.OnChannelOpened = [](const char *pkgName, int32_t pid, const char *sessionName,
        const ChannelInfo *channel) -> int32_t {
        (void)pkgName;
        (void)pid;
        (void)sessionName;
        (void)channel;
        return SOFTBUS_ERR;
    };
    int32_t ret = TransUdpChannelInit(&temCallbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    appInfo->osType = OTHER_OS_TYPE;
    (void)strcpy_s(appInfo->peerData.deviceId, sizeof(appInfo->peerData.deviceId), "peerDeviceId");
    EnableCapabilityBit(&appInfo->udpChannelCapability, UDP_CHANNEL_MULTIPATH_OFFSET);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    ret = NotifyUdpChannelOpened(appInfo, isServerSide);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    appInfo->osType = OH_OS_TYPE;
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_ERR));
    ret = NotifyUdpChannelOpened(appInfo, isServerSide);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: NotifyUdpChannelClosedTest001
 * @tc.desc: OnChannelClosed callback failed, covers return error branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, NotifyUdpChannelClosedTest001, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    IServerChannelCallBack temCallbacks = g_callbacks;
    temCallbacks.OnChannelClosed = [](const char *pkgName, int32_t pid, int32_t channelId,
        int32_t channelType, int32_t messageType) -> int32_t {
        (void)pkgName;
        (void)pid;
        (void)channelId;
        (void)channelType;
        (void)messageType;
        return SOFTBUS_ERR;
    };
    int32_t ret = TransUdpChannelInit(&temCallbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    (void)strcpy_s(info->myData.pkgName, sizeof(info->myData.pkgName), "com.test.pkg");
    ret = NotifyUdpChannelClosed(info, MESSAGE_TYPE_NOMAL);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    SoftBusFree(info);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransUdpDeathCallbackTest001
 * @tc.desc: pkgName and pid matched, covers destroy list process and inner
 *           OpenAuthConnForUdpNegotiation failed branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransUdpDeathCallbackTest001, TestSize.Level1)
{
    const char *pkgName = "com.test.udpdeath";
    int32_t pid = 10086;
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);

    UdpChannelInfo *channel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(channel != nullptr);
    channel->info.myData.channelId = 300;
    channel->info.myData.pid = pid;
    (void)strcpy_s(channel->info.myData.pkgName, sizeof(channel->info.myData.pkgName), pkgName);
    (void)strcpy_s(channel->info.peerNetWorkId, sizeof(channel->info.peerNetWorkId), "peerNet");
    channel->info.keyType = KEY_TYPE_NORMAL;
    channel->info.linkType = LANE_P2P;
    channel->info.streamType = RAW_STREAM;
    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListAdd(&(GetUdpChannelMgrHead()->list), &channel->node);
    (void)ReleaseUdpChannelLock();

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, AuthGetP2pConnInfo).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetOsTypeByNetworkId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetNetworkIdByUuid).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, AuthGetPreferConnInfo).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelByRequestId).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, DelScenario).Times(0);
    TransUdpDeathCallback(pkgName, pid);

    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    UdpChannelInfo *obj = TransGetChannelObj(300);
    ASSERT_TRUE(obj != nullptr);
    EXPECT_EQ(TYPE_UDP_CHANNEL_CLOSE, obj->info.udpChannelOptType);
    ListDelete(&channel->node);
    (void)ReleaseUdpChannelLock();
    SoftBusFree(channel);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpCheckCollabResultTest002
 * @tc.desc: TransUdpUpdateReplyCnt failed, covers error exit branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpCheckCollabResultTest002, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 400;
    int32_t checkResult = SOFTBUS_OK;
    pid_t callingPid = 0;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpCheckCollabResult(channelId, checkResult, callingPid);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpCheckCollabResultTest003
 * @tc.desc: checkResult is not SOFTBUS_OK, covers error exit branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpCheckCollabResultTest003, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 400;
    int32_t checkResult = SOFTBUS_ERR;
    pid_t callingPid = 0;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpCheckCollabResult(channelId, checkResult, callingPid);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpCheckCollabResultTest004
 * @tc.desc: TransUdpResetReplyCnt failed when channel not in channel manager,
 *           covers error exit branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpCheckCollabResultTest004, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 400;
    int32_t checkResult = SOFTBUS_OK;
    pid_t callingPid = 0;
    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    channel.info.myData.channelId = channelId;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpCheckCollabResult(channelId, checkResult, callingPid);
    EXPECT_EQ(SOFTBUS_NOT_FIND, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpCheckCollabResultTest005
 * @tc.desc: all success path, covers TransUdpResetReplyCnt and NotifyUdpChannelOpened
 *           success branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpCheckCollabResultTest005, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    int32_t channelId = 400;
    int32_t checkResult = SOFTBUS_OK;
    pid_t callingPid = 0;

    UdpChannelInfo *realChannel = reinterpret_cast<UdpChannelInfo*>(SoftBusCalloc(sizeof(UdpChannelInfo)));
    ASSERT_TRUE(realChannel != nullptr);
    realChannel->info.myData.channelId = channelId;
    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListAdd(&(GetUdpChannelMgrHead()->list), &realChannel->node);
    (void)ReleaseUdpChannelLock();

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));
    channel.info.myData.channelId = channelId;
    channel.info.osType = OTHER_OS_TYPE;
    (void)strcpy_s(channel.info.peerData.deviceId, sizeof(channel.info.peerData.deviceId), "peerDevice");

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).Times(0);
    ret = TransDealUdpCheckCollabResult(channelId, checkResult, callingPid);
    EXPECT_EQ(SOFTBUS_OK, ret);

    EXPECT_EQ(SOFTBUS_OK, GetUdpChannelLock());
    ListDelete(&realChannel->node);
    (void)ReleaseUdpChannelLock();
    SoftBusFree(realChannel);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest005
 * @tc.desc: TransUdpUpdateUdpPort failed, covers return error branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest005, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).Times(0);
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, nullptr, callingPid);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest006
 * @tc.desc: TransUdpUpdateReplyCnt failed, covers return error branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest006, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_ERR));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, nullptr, callingPid);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: TransDealUdpChannelOpenResultTest007
 * @tc.desc: second TransGetUdpChannelById failed, covers return error branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, TransDealUdpChannelOpenResultTest007, TestSize.Level1)
{
    int32_t ret = 0;
    int32_t channelId = 0;
    int32_t openResult = SOFTBUS_OK;
    int32_t udpPort = 0;
    pid_t callingPid = 0;
    (void)TransUdpChannelInit(&g_callbacks);

    UdpChannelInfo channel;
    (void)memset_s(&channel, sizeof(UdpChannelInfo), 0, sizeof(UdpChannelInfo));

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransGetUdpChannelById)
        .WillOnce(DoAll(SetArgPointee<1>(channel), Return(SOFTBUS_OK)))
        .WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateUdpPort).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(TransUdpStaticMock, TransUdpUpdateReplyCnt).WillOnce(Return(SOFTBUS_OK));
    ret = TransDealUdpChannelOpenResult(channelId, openResult, udpPort, nullptr, callingPid);
    EXPECT_EQ(SOFTBUS_ERR, ret);

    TransUdpChannelDeinit();
}

/**
 * @tc.name: ProcessAbnormalUdpChannelStateTest001
 * @tc.desc: errCode is SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED with needClose and
 *           udpChannelOptType is TYPE_UDP_CHANNEL_OPEN, covers these branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ProcessAbnormalUdpChannelStateTest001, TestSize.Level1)
{
    int32_t ret = TransUdpChannelInit(&g_callbacks);
    EXPECT_EQ(SOFTBUS_OK, ret);
    AppInfo *appInfo = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    EXPECT_CALL(TransUdpStaticMock, TransDelUdpChannel).Times(2).WillRepeatedly(Return(SOFTBUS_OK));

    appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
    ProcessAbnormalUdpChannelState(appInfo, SOFTBUS_TRANS_PEER_SESSION_NOT_CREATED, true);

    appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    appInfo->isClient = false;
    ProcessAbnormalUdpChannelState(appInfo, SOFTBUS_ERR, false);

    appInfo->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
    ProcessAbnormalUdpChannelState(appInfo, SOFTBUS_ERR, false);

    SoftBusFree(appInfo);
    TransUdpChannelDeinit();
}

/**
 * @tc.name: ReportUdpRequestHandShakeStartEventTest002
 * @tc.desc: udpChannelOptType is not TYPE_UDP_CHANNEL_OPEN covers early return branch,
 *           then LnnGetRemoteNodeInfoById and LnnGetLocalStrInfo failed branches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransUdpStaticMockTest, ReportUdpRequestHandShakeStartEventTest002, TestSize.Level1)
{
    AppInfo *info = reinterpret_cast<AppInfo*>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(info != nullptr);
    NodeInfo *nodeInfo = reinterpret_cast<NodeInfo*>(SoftBusCalloc(sizeof(NodeInfo)));
    ASSERT_TRUE(nodeInfo != nullptr);
    TransEventExtra *extra = reinterpret_cast<TransEventExtra*>(SoftBusCalloc(sizeof(TransEventExtra)));
    ASSERT_TRUE(extra != nullptr);
    int64_t authId = 0;

    NiceMock<TransUdpNegoStaticInterfaceMock> TransUdpStaticMock;
    info->udpChannelOptType = TYPE_UDP_CHANNEL_CLOSE;
    EXPECT_CALL(TransUdpStaticMock, LnnGetRemoteNodeInfoById).Times(0);
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).Times(0);
    ReportUdpRequestHandShakeStartEvent(info, nodeInfo, extra, authId);

    info->udpChannelOptType = TYPE_UDP_CHANNEL_OPEN;
    EXPECT_CALL(TransUdpStaticMock, LnnGetRemoteNodeInfoById).WillOnce(Return(SOFTBUS_ERR));
    EXPECT_CALL(TransUdpStaticMock, LnnGetLocalStrInfo).WillOnce(Return(SOFTBUS_ERR));
    ReportUdpRequestHandShakeStartEvent(info, nodeInfo, extra, authId);

    SoftBusFree(info);
    SoftBusFree(nodeInfo);
    SoftBusFree(extra);
}
}
