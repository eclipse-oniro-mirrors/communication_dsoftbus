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
#include "trans_tcp_direct_sessionconn.h"

#include <cstring>
#include <unistd.h>
#include <securec.h>
#include <gtest/gtest.h>

#include "auth_interface_struct.h"
#include "lnn_lane_interface_struct.h"
#include "softbus_access_token_adapter.h"
#include "softbus_adapter_mem.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "trans_channel_manager.h"
#include "trans_session_service.h"
#include "trans_tcp_direct_manager.h"
#include "trans_tcp_direct_sessionconn_mock.h"

using namespace testing::ext;

namespace OHOS {

#define PID 2024
#define PKG_NAME_SIZE_MAX_LEN 65
#define INVALID_VALUE 0
#define TEST_CHANNEL_ID 1

static const char *g_pkgName = "dms";
static const char *g_myIp = "192.168.8.1";
static const char *g_peerIp = "192.168.8.2";
static int32_t g_netWorkId = 100;
static TcpChannelInfo g_testTcpChannelInfoRes = {
    .channelId = TEST_CHANNEL_ID,
    .myIp = "192.168.8.1",
    .pkgName = "dms",
    .pid = PID,
    .peerIp = "192.168.8.2",
    .needFastWakeUp = false,
};
static TcpChannelInfo g_testNullTcpChannelInfo = {};

static TcpChannelInfo g_testTcpChannelInfo;
static char g_testUuid[UUID_BUF_LEN];
static bool g_testNeedFastWakeUp;

class TransTcpDirectSessionConnTest : public testing::Test {
public:
    TransTcpDirectSessionConnTest()
    {}
    ~TransTcpDirectSessionConnTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransTcpDirectSessionConnTest::SetUpTestCase(void)
{
}

void TransTcpDirectSessionConnTest::TearDownTestCase(void)
{
}

struct TransGetTdcChannelByIdTestParam {
    int32_t channelId;
    TcpChannelInfo *channel;
    bool listInited;
    TcpChannelInfo *testChannelInfo;
    int32_t res;
    TcpChannelInfo channelRes;
};

class TransGetTdcChannelByIdTest : public testing::TestWithParam<TransGetTdcChannelByIdTestParam> {
public:
    TransGetTdcChannelByIdTest() { };
    ~TransGetTdcChannelByIdTest() { };
    void SetUp() override
    {
        memset_s(&g_testTcpChannelInfo, sizeof(TcpChannelInfo), 0, sizeof(TcpChannelInfo));
    }
    void TearDown() override { }
};

struct TransTdcGetWakeUpInfoTestParam {
    int32_t channelId;
    char *uuid;
    int32_t uuidLen;
    bool *needFastWakeUp;
    int32_t transGetTdcChannelByIdMockRes;
    TcpChannelInfo *channelInfoMockRes;
    int32_t lnnGetRemoteStrInfoMockRes;
    int32_t res;
};

class TransTdcGetWakeUpInfoTest : public testing::TestWithParam<TransTdcGetWakeUpInfoTestParam> {
public:
    TransTdcGetWakeUpInfoTest() { };
    ~TransTdcGetWakeUpInfoTest() { };
    void SetUp() override
    {
        memset_s(&g_testUuid, UUID_BUF_LEN, 0, UUID_BUF_LEN);
        g_testNeedFastWakeUp = false;
    }
    void TearDown() override { }
};

struct TransTdcSetWakeUpInfoTestParam {
    int32_t channelId;
    bool needFastWakeUp;
    bool listInited;
    TcpChannelInfo *testChannelInfo;
    int32_t res;
};

class TransTdcSetWakeUpInfoTest : public testing::TestWithParam<TransTdcSetWakeUpInfoTestParam> {
public:
    TransTdcSetWakeUpInfoTest() { };
    ~TransTdcSetWakeUpInfoTest() { };
};

SessionConn *TestSetSessionConn()
{
    SessionConn *conn = (SessionConn*)SoftBusCalloc(sizeof(SessionConn));
    if (conn == nullptr) {
        return nullptr;
    }
    conn->serverSide = true;
    conn->channelId = 1;
    conn->status = TCP_DIRECT_CHANNEL_STATUS_INIT;
    conn->timeout = 0;
    conn->req = INVALID_VALUE;
    conn->authHandle.authId = 1;
    conn->requestId = 1;
    conn->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    conn->appInfo.myData.pid = 1;
    conn->appInfo.fd = g_netWorkId;
    (void)memcpy_s(conn->appInfo.myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName)+1));
    return conn;
}

AppInfo *TestSetAppInfo()
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        return nullptr;
    }
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->appType = APP_TYPE_NORMAL;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->encrypt = APP_INFO_FILE_FEATURES_SUPPORT;
    appInfo->algorithm = APP_INFO_ALGORITHM_AES_GCM_256;
    appInfo->crc = APP_INFO_FILE_FEATURES_SUPPORT;
    return appInfo;
}

/*
 * @tc.name: TransTdcUpdateEdcaParamTest002
 * @tc.desc: g_tcpChannelInfoList not initialized returns SOFTBUS_NO_INIT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcUpdateEdcaParamTest002, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransTdcUpdateEdcaParam(TEST_CHANNEL_ID, &edca);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: TransTdcGetChannelEdcaInfoTest002
 * @tc.desc: g_tcpChannelInfoList not initialized returns SOFTBUS_NO_INIT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetChannelEdcaInfoTest002, TestSize.Level1)
{
    EdcaParam edca;
    int32_t linkType = 0;
    int32_t ret = TransTdcGetChannelEdcaInfo(TEST_CHANNEL_ID, &edca, &linkType);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
}

/*
 * @tc.name: TransTdcClearEdcaParamTest001
 * @tc.desc: g_sessionConnList not initialized returns SOFTBUS_LOCK_ERR (GetSessionConnLock fails).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcClearEdcaParamTest001, TestSize.Level1)
{
    int32_t ret = TransTdcClearEdcaParam(TEST_CHANNEL_ID);
    EXPECT_EQ(SOFTBUS_LOCK_ERR, ret);
}

/*
 * @tc.name: GetTcpChannelInfoLock
 * @tc.desc: Verify whether the behavior of acquiring the TCP channel information lock meets expectations
 *           in both cases where the TCP channel information list is uninitialized and initialized
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetTcpChannelInfoLock001, TestSize.Level1)
{
    int32_t ret = GetTcpChannelInfoLock();
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = GetTcpChannelInfoLock();
    EXPECT_EQ(ret, SOFTBUS_OK);
    ReleaseTcpChannelInfoLock();
}

/*
 * @tc.name: GetSessionConnByRequestId
 * @tc.desc: Verify whether the GetSessionConnByRequestId function correctly returns a null pointer
 *           when the request ID is invalid or no corresponding session connection is found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByRequestId001, TestSize.Level1)
{
    uint32_t requestId = 1;
    SessionConn *conn = GetSessionConnByRequestId(requestId);
    EXPECT_EQ(conn, nullptr);
}

/*
 * @tc.name: GetSessionConnByReq
 * @tc.desc: Verify whether the GetSessionConnByReq function correctly returns a null pointer
 *           when the request ID is invalid or no corresponding session connection is found
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByReq001, TestSize.Level1)
{
    int64_t req = 1;
    SessionConn *conn = GetSessionConnByReq(req);
    EXPECT_EQ(conn, nullptr);
}

/*
 * @tc.name: SetAppInfoById
 * @tc.desc: Verify that when calling the SetAppInfoById interface, the interface can correctly return
 *           the expected error code when a lock error SOFTBUS_LOCK_ERR occurs
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetAppInfoById001, TestSize.Level1)
{
    int32_t channelId = 1;
    AppInfo *info = TestSetAppInfo();
    int32_t ret = SetAppInfoById(channelId, info);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    SoftBusFree(info);
}

/*
 * @tc.name: SetAppInfoById002
 * @tc.desc: Verify that SetAppInfoById returns SOFTBUS_INVALID_PARAM when appInfo is NULL
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetAppInfoById002, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = SetAppInfoById(channelId, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    channelId = -1;
    ret = SetAppInfoById(channelId, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: UpdateAccessInfoById
 * @tc.desc: Ensure that the UpdateAccessInfoById function correctly returns the SOFTBUS_INVALID_PARAM error code
 *           when an empty pointer or incomplete parameters are passed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, UpdateAccessInfoById001, TestSize.Level1)
{
    int32_t channelId = 1;
    AccessInfo *accessInfo = (AccessInfo *)SoftBusCalloc(sizeof(AccessInfo));
    ASSERT_TRUE(accessInfo != nullptr);
    int32_t ret = UpdateAccessInfoById(channelId, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    accessInfo->localTokenId = 0;
    ret = UpdateAccessInfoById(channelId, accessInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(accessInfo);
}

/*
 * @tc.name: GetAuthIdByChanId
 * @tc.desc: Verify the correctness of the GetAuthIdByChanId function
 *           under different scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetAuthIdByChanId001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = GetAuthIdByChanId(channelId);
    EXPECT_EQ(ret, AUTH_INVALID_ID);

    ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = GetAuthIdByChanId(channelId);
    EXPECT_EQ(ret, AUTH_INVALID_ID);

    SessionConn *conn = TestSetSessionConn();
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = GetAuthIdByChanId(channelId);
    EXPECT_EQ(ret, conn->authHandle.authId);
    (void)TransDelSessionConnById(channelId);
}

/*
 * @tc.name: GetAuthHandleByChanId
 * @tc.desc: Test whether the GetAuthHandleByChanId function returns the expected values
 *           under different input conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetAuthHandleByChanId001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = GetAuthHandleByChanId(channelId, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    AuthHandle authHandle = { .authId = 1, .type = 1 };
    ret = GetAuthHandleByChanId(channelId, &authHandle);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_AUTH_HANDLE_FAILED);
}

/*
 * @tc.name: CreateTcpChannelInfo
 * @tc.desc: Test the behavior of the Create TcpChannelInfo function under different input conditions, specifically
 *           verifying whether it returns nullptr when the input parameters are incomplete or invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, CreateTcpChannelInfo001, TestSize.Level1)
{
    TcpChannelInfo *info = CreateTcpChannelInfo(NULL);
    EXPECT_EQ(info, nullptr);

    ChannelInfo *channel = (ChannelInfo *)SoftBusCalloc(sizeof(ChannelInfo));
    channel->channelId = 1;
    channel->businessType = BUSINESS_TYPE_BYTE;
    channel->connectType = CONNECT_HML;
    channel->isServer = false;
    channel->channelType = 0;
    channel->timeStart = 12345;
    channel->linkType = 0;
    (void)memcpy_s(channel->myIp, IP_LEN, g_myIp, strlen(g_myIp));
    info = CreateTcpChannelInfo(channel);
    EXPECT_EQ(info, nullptr);
    (void)memcpy_s(channel->peerSessionName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, strlen(g_pkgName)+1);
    EXPECT_EQ(info, nullptr);
    (void)memcpy_s(channel->peerDeviceId, PKG_NAME_SIZE_MAX_LEN, "123456", strlen("123456"));
    EXPECT_EQ(info, nullptr);
    (void)memcpy_s(channel->peerIp, IP_LEN, g_peerIp, strlen(g_peerIp));
    info = CreateTcpChannelInfo(channel);
    EXPECT_EQ(info, nullptr);
    SoftBusFree(channel);
}

/*
 * @tc.name: CreateTcpChannelInfo002
 * @tc.desc: Test CreateTcpChannelInfo saves the local session name of the session conn into mySessionName
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, CreateTcpChannelInfo002, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 100;
    (void)strcpy_s(conn->appInfo.myData.sessionName, SESSION_NAME_SIZE_MAX, "testMySessionName");
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    char myIp[IP_LEN] = "192.168.8.1";
    char peerSessionName[SESSION_NAME_SIZE_MAX] = "testPeerSessionName";
    char peerDeviceId[DEVICE_ID_SIZE_MAX] = "123456";
    char peerIp[IP_LEN] = "192.168.8.2";
    ChannelInfo *channel = (ChannelInfo *)SoftBusCalloc(sizeof(ChannelInfo));
    ASSERT_NE(channel, nullptr);
    channel->channelId = conn->channelId;
    channel->businessType = BUSINESS_TYPE_BYTE;
    channel->connectType = CONNECT_HML;
    channel->isServer = true;
    channel->channelType = 0;
    channel->timeStart = 12345;
    channel->linkType = 0;
    channel->myIp = myIp;
    channel->peerSessionName = peerSessionName;
    channel->peerDeviceId = peerDeviceId;
    channel->peerIp = peerIp;

    TcpChannelInfo *info = CreateTcpChannelInfo(channel);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(0, strcmp(info->mySessionName, "testMySessionName"));

    SoftBusFree(info);
    SoftBusFree(channel);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: TransTdcGetIpAndConnectTypeById
 * @tc.desc: Verify whether the function can correctly return the error code SOFTBUS_INVALID_PARAM
 *           when invalid parameters are passed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetIpAndConnectTypeById001, TestSize.Level1)
{
    int32_t channelId = 1;
    char localIp[IP_LEN] = { 0 };
    char remoteIp[IP_LEN] = { 0 };
    int32_t connectType = CONNECT_HML;
    int32_t ret = TransTdcGetIpAndConnectTypeById(channelId, NULL, remoteIp, IP_LEN, &connectType);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransTdcGetIpAndConnectTypeById(channelId, localIp, NULL, IP_LEN, &connectType);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransTdcGetIpAndConnectTypeById(channelId, localIp, remoteIp, IP_LEN - 1, &connectType);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransTdcGetIpAndConnectTypeById(channelId, localIp, remoteIp, IP_LEN, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransTdcGetIpAndConnectTypeById
 * @tc.desc: Test the function of obtaining IP addresses and connection types through channel IDs, and verify
 *           the correctness of adding, querying, and deleting TCP channel information
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetIpAndConnectTypeById002, TestSize.Level1)
{
    int32_t channelId = 1;
    char localIp[IP_LEN] = { 0 };
    char remoteIp[IP_LEN] = { 0 };
    int32_t connectType = CONNECT_HML;
    (void)memcpy_s(localIp, IP_LEN, g_myIp, strlen(g_myIp));
    (void)memcpy_s(remoteIp, IP_LEN, g_peerIp, strlen(g_peerIp));
    int32_t ret = TransTdcGetIpAndConnectTypeById(channelId, localIp, remoteIp, IP_LEN, &connectType);
    EXPECT_EQ(ret, SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND);

    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 1;
    info->businessType = BUSINESS_TYPE_BYTE;
    info->connectType = CONNECT_HML;
    (void)memcpy_s(info->myIp, IP_LEN, g_myIp, strlen(g_myIp));
    (void)memcpy_s(info->peerIp, IP_LEN, g_peerIp, strlen(g_peerIp));
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ASSERT_FALSE(IsTdcRecoveryTransLimit());
    ret = TransTdcGetIpAndConnectTypeById(channelId, localIp, remoteIp, IP_LEN, &connectType);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SetSessionConnStatusById
 * @tc.desc: Verify whether the behavior of the SetSessionConnStatusById function meets expectations
 *           under different scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetSessionConnStatusById001, TestSize.Level1)
{
    int32_t channelId = 1;
    uint32_t status = TCP_DIRECT_CHANNEL_STATUS_CONNECTED;
    int32_t ret = SetSessionConnStatusById(channelId, status);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    SessionConn *conn = TestSetSessionConn();
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = SetSessionConnStatusById(channelId, status);
    EXPECT_EQ(ret, SOFTBUS_OK);

    channelId = 0;
    ret = SetSessionConnStatusById(channelId, status);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: IsTdcRecoveryTransLimit
 * @tc.desc: Verify whether the return value of the IsTdcRecoveryTransLimit function meets expectations
 *           under different TCP channel information management scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, IsTdcRecoveryTransLimit001, TestSize.Level1)
{
    bool res = IsTdcRecoveryTransLimit();
    EXPECT_EQ(res, true);

    int32_t ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    res = IsTdcRecoveryTransLimit();
    EXPECT_EQ(res, true);

    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 1;
    info->businessType = BUSINESS_TYPE_BYTE;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    res = IsTdcRecoveryTransLimit();
    EXPECT_EQ(res, false);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: GetChannelIdsByAuthIdAndStatus
 * @tc.desc: Verify the correctness of the GetChannelIdsByAuthIdAndStatus function
 *           under various boundary conditions and normal conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetChannelIdsByAuthIdAndStatus001, TestSize.Level1)
{
    int32_t count = 0;
    AuthHandle authHandle = {
        .type = 1,
        .authId = 1,
    };
    int32_t *channelId = GetChannelIdsByAuthIdAndStatus(NULL, &authHandle, TCP_DIRECT_CHANNEL_STATUS_VERIFY_P2P);
    EXPECT_EQ(channelId, nullptr);

    channelId = GetChannelIdsByAuthIdAndStatus(&count, NULL, TCP_DIRECT_CHANNEL_STATUS_VERIFY_P2P);
    EXPECT_EQ(channelId, nullptr);

    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    SessionConn *conn = TestSetSessionConn();
    conn->status = TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL;
    conn->authHandle.type = 1;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    channelId = GetChannelIdsByAuthIdAndStatus(&count, &authHandle, TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL);
    EXPECT_NE(channelId, nullptr);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: TransGetPidByChanId
 * @tc.desc: Test the function of obtaining process IDs through channel IDs to verify
 *           whether the returned values meet expectations under different scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPidByChanId001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t channelType = 0;
    int32_t pid = 0;
    int32_t ret = TransGetPidByChanId(channelId, channelType, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = TransGetPidByChanId(channelId, channelType, &pid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);

    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 1;
    info->businessType = BUSINESS_TYPE_BYTE;
    info->channelType = 0;
    info->pid = PID;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransGetPidByChanId(channelId, channelType, &pid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetPidByChanId
 * @tc.desc: Verify whether the TransGetPidByChanId function can correctly return the error code
 *           SOFTBUS_TRANS_INVALID_CHANNEL_ID when an invalid channel ID is passed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPidByChanId002, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t channelType = 0;
    int32_t pid = 0;
    int32_t ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 2;
    info->businessType = BUSINESS_TYPE_BYTE;
    info->channelType = 0;
    info->pid = PID;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransGetPidByChanId(channelId, channelType, &pid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetPidByChanId
 * @tc.desc: Verify that the TransGetPidByChanId function can correctly return the error code
 *           SOFTBUS_TRANS_INVALID_CHANNEL_ID when an invalid channel ID is passed in the scenario of a direct
 *           TCP session connection
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPidByChanId003, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t channelType = 0;
    int32_t pid = 0;
    int32_t ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 1;
    info->businessType = BUSINESS_TYPE_BYTE;
    info->channelType = 1;
    info->pid = PID;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransGetPidByChanId(channelId, channelType, &pid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetPkgNameByChanId
 * @tc.desc: Test the function of obtaining the package name through the channel ID to verify
 *           whether the returned results meet expectations in different scenarios
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPkgNameByChanId001, TestSize.Level1)
{
    int32_t channelId = 2;
    int32_t ret = TransGetPkgNameByChanId(channelId, NULL);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = TransGetPkgNameByChanId(channelId, pkgName);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 2;
    (void)memcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName)+1));
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransGetPkgNameByChanId(channelId, pkgName);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
}


/*
 * @tc.name: TransTdcUpdateReplyCnt
 * @tc.desc: Verify whether calling the TransTdcUpdateReplyCnt function returns the expected error code
 *           SOFTBUS_NOT_FIND when the session connection is in the authentication channel state
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcUpdateReplyCnt001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    conn->status = TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL;
    conn->authHandle.type = 1;
    ret = TransTdcUpdateReplyCnt(channelId);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: TransTdcUpdateReplyCnt
 * @tc.desc: Verify whether calling the TransTdcUpdateReplyCnt function can correctly update the reply counter
 *           under a specific session connection state, and ensure the correctness of the entire process
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcUpdateReplyCnt002, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    conn->status = TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL;
    conn->authHandle.type = 1;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransTdcUpdateReplyCnt(channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: TransTdcResetReplyCnt
 * @tc.desc: Verify whether the reply counter for a specified channel can be correctly reset
 *           when the TransTdcResetReplyCnt function is called in a TCP direct session connection, and ensure
 *           the correctness and stability of the entire process
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcResetReplyCnt001, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    conn->status = TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL;
    conn->authHandle.type = 1;
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransTdcResetReplyCnt(channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: TransTdcResetReplyCnt
 * @tc.desc: Test whether the function of resetting the reply counter in a TCP direct session connection returns
 *           the expected error code under specific conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcResetReplyCnt002, TestSize.Level1)
{
    int32_t channelId = 1;
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(ret, SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    conn->status = TCP_DIRECT_CHANNEL_STATUS_AUTH_CHANNEL;
    conn->authHandle.type = 1;
    ret = TransTdcResetReplyCnt(channelId);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: TransTcpGetPrivilegeCloseList
 * @tc.desc: Verify whether the TransTcpGetPrivilegeCloseList function can correctly
 *           return the list of TCP connections that meet the criteria when given a tokenId and pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTcpGetPrivilegeCloseList001, TestSize.Level1)
{
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = 1;
    info->businessType = BUSINESS_TYPE_BYTE;
    info->pid = 1;
    info->callingTokenId = 1;
    int32_t ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    uint64_t tokenId = 1;
    int32_t pid = 1;
    ListNode privilegeCloseList;
    ListInit(&privilegeCloseList);
    ret = TransTcpGetPrivilegeCloseList(&privilegeCloseList, tokenId, pid);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTcpGetPrivilegeCloseList
 * @tc.desc: Verify that the TransTcpGetPrivilegeCloseList function correctly returns the expected result
 *           SOFTBUS_OK when given the tokenId and pid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTcpGetPrivilegeCloseList002, TestSize.Level1)
{
    uint64_t tokenId = 1;
    int32_t pid = 1;
    ListNode privilegeCloseList;
    ListInit(&privilegeCloseList);
    int32_t ret = TransTcpGetPrivilegeCloseList(&privilegeCloseList, tokenId, pid);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTdcUpdateEdcaParamTest001
 * @tc.desc: NULL edcaParam returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcUpdateEdcaParamTest001, TestSize.Level1)
{
    int32_t ret = TransTdcUpdateEdcaParam(TEST_CHANNEL_ID, NULL);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcUpdateEdcaParamTest003
 * @tc.desc: channel found updates edcaParam returns SOFTBUS_OK; channel not found returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcUpdateEdcaParamTest003, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = TEST_CHANNEL_ID;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_FULL };
    ret = TransTdcUpdateEdcaParam(TEST_CHANNEL_ID, &edca);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransTdcUpdateEdcaParam(999, &edca);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND, ret);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTdcGetChannelEdcaInfoTest001
 * @tc.desc: NULL edcaParam or linkType returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetChannelEdcaInfoTest001, TestSize.Level1)
{
    int32_t linkType = 0;
    int32_t ret = TransTdcGetChannelEdcaInfo(TEST_CHANNEL_ID, NULL, &linkType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    EdcaParam edca;
    ret = TransTdcGetChannelEdcaInfo(TEST_CHANNEL_ID, &edca, NULL);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcGetChannelEdcaInfoTest003
 * @tc.desc: channel found returns SOFTBUS_OK with correct values; channel not found returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetChannelEdcaInfoTest003, TestSize.Level1)
{
    int32_t ret = CreateTcpChannelInfoList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_TRUE(info != nullptr);
    info->channelId = TEST_CHANNEL_ID;
    info->linkType = LANE_HML;
    info->edcaParam.scene = EDCA_SCENE_DATA_CLONE;
    info->edcaParam.level = EDCA_LEVEL_SEMI;
    ret = TransAddTcpChannelInfo(info);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EdcaParam edca;
    int32_t linkType = 0;
    ret = TransTdcGetChannelEdcaInfo(TEST_CHANNEL_ID, &edca, &linkType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(LANE_HML, linkType);
    EXPECT_EQ(EDCA_LEVEL_SEMI, edca.level);
    ret = TransTdcGetChannelEdcaInfo(999, &edca, &linkType);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND, ret);
    ret = TransDelTcpChannelInfoByChannelId(info->channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTdcClearEdcaParamTest002
 * @tc.desc: channel found clears edcaParam returns SOFTBUS_OK; channel not found returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcClearEdcaParamTest002, TestSize.Level1)
{
    int32_t ret = CreatSessionConnList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    SessionConn *conn = TestSetSessionConn();
    ret = TransTdcAddSessionConn(conn);
    EXPECT_EQ(SOFTBUS_OK, ret);
    conn->appInfo.edcaParam.level = EDCA_LEVEL_FULL;
    ret = TransTdcClearEdcaParam(conn->channelId);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = TransTdcClearEdcaParam(999);
    EXPECT_EQ(SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND, ret);
    (void)TransDelSessionConnById(conn->channelId);
}

/*
 * @tc.name: TransGetTdcChannelByIdTest
 * @tc.desc: test TransGetTdcChannelById in different case
 *           It tests the behavior of obtaining TCP channel information
 *           under different scenarios through parameterized testing
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_P(TransGetTdcChannelByIdTest, TransGetTdcChannelByIdTest, TestSize.Level1)
{
    TransGetTdcChannelByIdTestParam testParam = GetParam();
    int32_t ret = SOFTBUS_OK;
    TcpChannelInfo *tcpInfoNode = NULL;
    if (!testParam.listInited) {
        goto PROCESS;
    }

    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(SOFTBUS_OK, ret);

    if (testParam.testChannelInfo == nullptr) {
        goto PROCESS;
    }
    tcpInfoNode = new TcpChannelInfo(); // release in TransDelTcpChannelInfoByChannelId
    (void)memcpy_s(tcpInfoNode, sizeof(TcpChannelInfo), testParam.testChannelInfo, sizeof(TcpChannelInfo));
    ret = TransAddTcpChannelInfo(tcpInfoNode);
    EXPECT_EQ(SOFTBUS_OK, ret);

PROCESS:
    ret = TransGetTdcChannelById(testParam.channelId, testParam.channel);
    EXPECT_EQ(testParam.res, ret);
    if (testParam.listInited) {
        if (testParam.channel != nullptr) {
            EXPECT_EQ(testParam.channel->pid, testParam.channelRes.pid);
        }
        if (tcpInfoNode != nullptr) {
            ret = TransDelTcpChannelInfoByChannelId(tcpInfoNode->channelId);
            EXPECT_EQ(SOFTBUS_OK, ret);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(TransGetTdcChannelByIdTest, TransGetTdcChannelByIdTest, testing::Values(
    // @tc.desc: test TransGetTdcChannelByIdTest ok.
    TransGetTdcChannelByIdTestParam {TEST_CHANNEL_ID, &g_testTcpChannelInfo, true,
        &g_testTcpChannelInfoRes, SOFTBUS_OK, g_testTcpChannelInfoRes},
    // @tc.desc: test TransGetTdcChannelByIdTest invalid param.
    TransGetTdcChannelByIdTestParam {TEST_CHANNEL_ID, nullptr, true,
        &g_testTcpChannelInfoRes, SOFTBUS_INVALID_PARAM, g_testNullTcpChannelInfo},
    // @tc.desc: test TransGetTdcChannelByIdTest channelId not found.
    TransGetTdcChannelByIdTestParam {-1, &g_testTcpChannelInfo, true,
        &g_testTcpChannelInfoRes, SOFTBUS_NOT_FIND, g_testNullTcpChannelInfo},
    // @tc.desc: test TransGetTdcChannelByIdTest node not register.
    TransGetTdcChannelByIdTestParam {TEST_CHANNEL_ID, &g_testTcpChannelInfo, true,
        nullptr, SOFTBUS_NOT_FIND, g_testNullTcpChannelInfo}
));

/*
 * @tc.name: TransTdcGetWakeUpInfoTest
 * @tc.desc: Used to verify the correctness of the TransTdcGetWakeUpInfo function during development, ensuring it
 *           works as expected under various input conditions
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_P(TransTdcGetWakeUpInfoTest, TransTdcGetWakeUpInfoTest, TestSize.Level1)
{
    TransTdcGetWakeUpInfoTestParam testParam = GetParam();
    int32_t ret = SOFTBUS_OK;
    TcpChannelInfo *tcpInfoNode = NULL;
    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(SOFTBUS_OK, ret);
    tcpInfoNode = new TcpChannelInfo(); // release in TransDelTcpChannelInfoByChannelId
    (void)memcpy_s(tcpInfoNode, sizeof(TcpChannelInfo), testParam.channelInfoMockRes, sizeof(TcpChannelInfo));
    tcpInfoNode->connectType = CONNECT_HML;
    ret = TransAddTcpChannelInfo(tcpInfoNode);
    EXPECT_EQ(SOFTBUS_OK, ret);
    testing::NiceMock<TransTcpDirectSessionConnMock> sessionconnMock;
    if (testParam.uuid != nullptr && testParam.channelId == TEST_CHANNEL_ID) {
        EXPECT_CALL(sessionconnMock, LnnGetRemoteStrInfo(testing::_, testing::_, testParam.uuid, testParam.uuidLen))
            .WillOnce(testing::Return(testParam.lnnGetRemoteStrInfoMockRes));
    }

    ret = TransTdcGetWakeUpInfo(testParam.channelId, testParam.uuid, testParam.uuidLen, testParam.needFastWakeUp);
    EXPECT_EQ(testParam.res, ret);
    if (testParam.needFastWakeUp != nullptr) {
        EXPECT_EQ(tcpInfoNode->needFastWakeUp, *testParam.needFastWakeUp);
    }
    if (tcpInfoNode != nullptr) {
        ret = TransDelTcpChannelInfoByChannelId(tcpInfoNode->channelId);
        EXPECT_EQ(SOFTBUS_OK, ret);
    }
}

INSTANTIATE_TEST_SUITE_P(TransTdcGetWakeUpInfoTest, TransTdcGetWakeUpInfoTest, testing::Values(
    // @tc.desc: test TransTdcGetWakeUpInfoTest ok.
    TransTdcGetWakeUpInfoTestParam {TEST_CHANNEL_ID, g_testUuid, UUID_BUF_LEN, &g_testNeedFastWakeUp,
        SOFTBUS_OK, &g_testTcpChannelInfoRes, SOFTBUS_OK, SOFTBUS_OK},
    // @tc.desc: test TransTdcGetWakeUpInfoTest TransGetTdcChannelById fail.
    TransTdcGetWakeUpInfoTestParam {-1, g_testUuid, UUID_BUF_LEN, &g_testNeedFastWakeUp,
        SOFTBUS_NOT_FIND, &g_testTcpChannelInfoRes, SOFTBUS_OK, SOFTBUS_NOT_FIND},
    // @tc.desc: test TransTdcGetWakeUpInfoTest uuid is null.
    TransTdcGetWakeUpInfoTestParam {TEST_CHANNEL_ID, nullptr, UUID_BUF_LEN, &g_testNeedFastWakeUp,
        SOFTBUS_OK, &g_testTcpChannelInfoRes, SOFTBUS_OK, SOFTBUS_OK},
    // @tc.desc: test TransTdcGetWakeUpInfoTest LnnGetRemoteStrInfo fail.
    TransTdcGetWakeUpInfoTestParam {TEST_CHANNEL_ID, g_testUuid, UUID_BUF_LEN, &g_testNeedFastWakeUp,
        SOFTBUS_OK, &g_testTcpChannelInfoRes, SOFTBUS_INVALID_PARAM, SOFTBUS_INVALID_PARAM}
));

/*
 * @tc.name: TransTdcSetWakeUpInfoTest
 * @tc.desc: Used to test the functionality of the TransTdcSetWakeUpInfo function. The main purpose of this function
 *           is to set the wake-up information for the TCP channel, including whether fast wake-up is required
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_P(TransTdcSetWakeUpInfoTest, TransTdcSetWakeUpInfoTest, TestSize.Level1)
{
    TransTdcSetWakeUpInfoTestParam testParam = GetParam();
    int32_t ret = SOFTBUS_OK;
    TcpChannelInfo *tcpInfoNode;
    if (!testParam.listInited) {
        goto PROCESS;
    }

    ret = CreateTcpChannelInfoList();
    EXPECT_EQ(SOFTBUS_OK, ret);

    if (testParam.testChannelInfo == nullptr) {
        goto PROCESS;
    }

    tcpInfoNode = new TcpChannelInfo();
    memcpy_s(tcpInfoNode, sizeof(TcpChannelInfo), testParam.testChannelInfo, sizeof(TcpChannelInfo));
    ret = TransAddTcpChannelInfo(tcpInfoNode);
    EXPECT_EQ(SOFTBUS_OK, ret);

PROCESS:
    ret = TransTdcSetWakeUpInfo(testParam.channelId, testParam.needFastWakeUp);
    EXPECT_EQ(testParam.res, ret);
    if (testParam.listInited) {
        if (testParam.testChannelInfo != nullptr) {
            EXPECT_EQ(testParam.needFastWakeUp, tcpInfoNode->needFastWakeUp);
            ret = TransDelTcpChannelInfoByChannelId(testParam.testChannelInfo->channelId);
            EXPECT_EQ(SOFTBUS_OK, ret);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(TransTdcSetWakeUpInfoTest, TransTdcSetWakeUpInfoTest, testing::Values(
    // @tc.desc: test TransTdcSetWakeUpInfoTest true ok.
    TransTdcSetWakeUpInfoTestParam {TEST_CHANNEL_ID, true, true, &g_testTcpChannelInfoRes, SOFTBUS_OK},
    // @tc.desc: test TransTdcSetWakeUpInfoTest false ok.
    TransTdcSetWakeUpInfoTestParam {TEST_CHANNEL_ID, false, true, &g_testTcpChannelInfoRes, SOFTBUS_OK},
    // @tc.desc: test TransTdcSetWakeUpInfoTest node not found.
    TransTdcSetWakeUpInfoTestParam {TEST_CHANNEL_ID, true, false, nullptr, SOFTBUS_TRANS_INVALID_CHANNEL_ID}
));

/*
 * @tc.name: TransGetTcpChannelByPeerIdFoundTest001
 * @tc.desc: test TransGetTcpChannelByPeerId returns local channelId when peerChannelId matches
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetTcpChannelByPeerIdFoundTest001, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    (void)memset_s(info, sizeof(TcpChannelInfo), 0, sizeof(TcpChannelInfo));
    info->channelId = 200;
    info->peerChannelId = 100;
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    int32_t localChannelId = INVALID_CHANNEL_ID;
    EXPECT_EQ(TransGetTcpChannelByPeerId(100, &localChannelId), SOFTBUS_OK);
    EXPECT_EQ(localChannelId, 200);

    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(200), SOFTBUS_OK);
}

/*
 * @tc.name: TransGetTcpChannelByPeerIdNotFoundTest001
 * @tc.desc: test TransGetTcpChannelByPeerId returns SOFTBUS_NOT_FIND when peerChannelId not matched
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetTcpChannelByPeerIdNotFoundTest001, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    int32_t localChannelId = INVALID_CHANNEL_ID;
    EXPECT_EQ(TransGetTcpChannelByPeerId(999, &localChannelId), SOFTBUS_NOT_FIND);
    EXPECT_EQ(localChannelId, INVALID_CHANNEL_ID);
}

/*
 * @tc.name: TransSetTcpChannelPeerIdSuccessTest001
 * @tc.desc: test TransSetTcpChannelPeerId sets peerChannelId on matching channel
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransSetTcpChannelPeerIdSuccessTest001, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    (void)memset_s(info, sizeof(TcpChannelInfo), 0, sizeof(TcpChannelInfo));
    info->channelId = 300;
    info->peerChannelId = INVALID_CHANNEL_ID;
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    EXPECT_EQ(TransSetTcpChannelPeerId(300, 555), SOFTBUS_OK);
    EXPECT_EQ(info->peerChannelId, 555);

    int32_t localChannelId = INVALID_CHANNEL_ID;
    EXPECT_EQ(TransGetTcpChannelByPeerId(555, &localChannelId), SOFTBUS_OK);
    EXPECT_EQ(localChannelId, 300);

    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(300), SOFTBUS_OK);
}

/*
 * @tc.name: TransSetTcpChannelPeerIdNotFoundTest001
 * @tc.desc: test TransSetTcpChannelPeerId returns SOFTBUS_NOT_FIND when channelId not matched
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransSetTcpChannelPeerIdNotFoundTest001, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    EXPECT_EQ(TransSetTcpChannelPeerId(999, 555), SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: TransTdcChannelInfoDeathCallbackTest001
 * @tc.desc: test TransTdcChannelInfoDeathCallback with null pkgName and non-matching pid or pkgName
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcChannelInfoDeathCallbackTest001, TestSize.Level1)
{
    // pkgName == NULL, early return
    TransTdcChannelInfoDeathCallback(nullptr, PID);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    (void)memset_s(info, sizeof(TcpChannelInfo), 0, sizeof(TcpChannelInfo));
    info->channelId = TEST_CHANNEL_ID;
    info->pid = PID;
    (void)strcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName);
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    // pid not matched, item is not deleted
    TransTdcChannelInfoDeathCallback(g_pkgName, PID + 1);
    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    EXPECT_EQ(TransGetPkgNameByChanId(TEST_CHANNEL_ID, pkgName), SOFTBUS_OK);

    // pkgName not matched, item is not deleted
    (void)memset_s(pkgName, PKG_NAME_SIZE_MAX_LEN, 0, PKG_NAME_SIZE_MAX_LEN);
    TransTdcChannelInfoDeathCallback("invalid_pkg_name", PID);
    EXPECT_EQ(TransGetPkgNameByChanId(TEST_CHANNEL_ID, pkgName), SOFTBUS_OK);
    EXPECT_STREQ(pkgName, g_pkgName);

    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(TEST_CHANNEL_ID), SOFTBUS_OK);
}

/*
 * @tc.name: TransTdcChannelInfoDeathCallbackTest002
 * @tc.desc: test TransTdcChannelInfoDeathCallback deletes channel info when pkgName and pid match
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcChannelInfoDeathCallbackTest002, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    (void)memset_s(info, sizeof(TcpChannelInfo), 0, sizeof(TcpChannelInfo));
    info->channelId = TEST_CHANNEL_ID;
    info->pid = PID;
    info->fdProtocol = LNN_PROTOCOL_DETTP;
    info->isServer = false;
    (void)strcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName);
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    // pkgName and pid matched, item is deleted
    TransTdcChannelInfoDeathCallback(g_pkgName, PID);
    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    EXPECT_EQ(TransGetPkgNameByChanId(TEST_CHANNEL_ID, pkgName), SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: TransCheckTdcChannelOpenStatusTest001
 * @tc.desc: test TransCheckTdcChannelOpenStatus returns SOFTBUS_NOT_FIND when channel not exists
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransCheckTdcChannelOpenStatusTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    int32_t curCount = 0;
    EXPECT_EQ(TransCheckTdcChannelOpenStatus(TEST_CHANNEL_ID, &curCount), SOFTBUS_NOT_FIND);
    EXPECT_EQ(curCount, 0);
}

/*
 * @tc.name: TransCheckTdcChannelOpenStatusTest002
 * @tc.desc: test TransCheckTdcChannelOpenStatus increases waitOpenReplyCnt when channel not opened
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransCheckTdcChannelOpenStatusTest002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->appInfo.waitOpenReplyCnt = 0;
    int32_t channelId = conn->channelId;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    int32_t curCount = 0;
    EXPECT_EQ(TransCheckTdcChannelOpenStatus(channelId, &curCount), SOFTBUS_OK);
    EXPECT_EQ(curCount, 1);
    EXPECT_EQ(conn->appInfo.waitOpenReplyCnt, 1);

    // count is increased again on the next check
    EXPECT_EQ(TransCheckTdcChannelOpenStatus(channelId, &curCount), SOFTBUS_OK);
    EXPECT_EQ(curCount, 2);

    TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransCheckTdcChannelOpenStatusTest003
 * @tc.desc: test TransCheckTdcChannelOpenStatus does not increase cnt when channel open success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransCheckTdcChannelOpenStatusTest003, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->appInfo.waitOpenReplyCnt = CHANNEL_OPEN_SUCCESS;
    int32_t channelId = conn->channelId;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    int32_t curCount = 0;
    EXPECT_EQ(TransCheckTdcChannelOpenStatus(channelId, &curCount), SOFTBUS_OK);
    EXPECT_EQ(curCount, CHANNEL_OPEN_SUCCESS);
    EXPECT_EQ(conn->appInfo.waitOpenReplyCnt, CHANNEL_OPEN_SUCCESS);

    TransDelSessionConnById(channelId);
}

/*
 * @tc.name: TransDelTcpChannelInfoByChannelIdTest001
 * @tc.desc: test TransDelTcpChannelInfoByChannelId returns SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransDelTcpChannelInfoByChannelIdTest001, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(TEST_CHANNEL_ID), SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND);
}

/*
 * @tc.name: TcpTranGetAppInfobyChannelIdTest001
 * @tc.desc: test TcpTranGetAppInfobyChannelId returns SOFTBUS_NOT_FIND when channel not exists
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TcpTranGetAppInfobyChannelIdTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    EXPECT_EQ(TcpTranGetAppInfobyChannelId(TEST_CHANNEL_ID, &appInfo), SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: TcpTranGetAppInfobyChannelIdTest002
 * @tc.desc: test TcpTranGetAppInfobyChannelId copies appInfo when channel exists
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TcpTranGetAppInfobyChannelIdTest002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    int32_t channelId = conn->channelId;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    EXPECT_EQ(TcpTranGetAppInfobyChannelId(channelId, &appInfo), SOFTBUS_OK);
    EXPECT_EQ(appInfo.myData.channelId, conn->appInfo.myData.channelId);
    EXPECT_STREQ(appInfo.myData.pkgName, conn->appInfo.myData.pkgName);

    TransDelSessionConnById(channelId);
}

/*
 * @tc.name: GetSessionConnByRequestId002
 * @tc.desc: test GetSessionConnByRequestId hit path returns the matched session conn
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByRequestId002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 90;
    conn->requestId = 90;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    SessionConn *found = GetSessionConnByRequestId(90);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->channelId, 90);
    EXPECT_EQ(GetSessionConnByRequestId(91), nullptr);

    TransDelSessionConnById(90);
}

/*
 * @tc.name: GetSessionConnByReq002
 * @tc.desc: test GetSessionConnByReq hit path returns the matched session conn
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByReq002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 92;
    conn->req = 92;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    SessionConn *found = GetSessionConnByReq(92);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->channelId, 92);
    EXPECT_EQ(GetSessionConnByReq(93), nullptr);

    TransDelSessionConnById(92);
}

/*
 * @tc.name: GetSessionConnByFd001
 * @tc.desc: test GetSessionConnByFd miss and hit paths
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByFd001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn conn;
    (void)memset_s(&conn, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnByFd(g_netWorkId + 94, &conn), SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);

    SessionConn *newConn = TestSetSessionConn();
    ASSERT_NE(newConn, nullptr);
    newConn->channelId = 94;
    newConn->appInfo.fd = g_netWorkId + 94;
    ASSERT_EQ(TransTdcAddSessionConn(newConn), SOFTBUS_OK);

    EXPECT_EQ(GetSessionConnByFd(g_netWorkId + 94, &conn), SOFTBUS_OK);
    EXPECT_EQ(conn.channelId, 94);
    EXPECT_EQ(GetSessionConnByFd(g_netWorkId + 94, nullptr), SOFTBUS_OK);

    TransDelSessionConnById(94);
}

/*
 * @tc.name: SetSessionKeyByChanId001
 * @tc.desc: test SetSessionKeyByChanId invalid param, not found and found paths
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetSessionKeyByChanId001, TestSize.Level1)
{
    char sessionKey[SESSION_KEY_LENGTH + 1] = "0123456789abcdef0123456789abcdef";
    SetSessionKeyByChanId(95, nullptr, SESSION_KEY_LENGTH);
    SetSessionKeyByChanId(95, sessionKey, 0);

    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 95;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    SetSessionKeyByChanId(96, sessionKey, SESSION_KEY_LENGTH);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ASSERT_EQ(TcpTranGetAppInfobyChannelId(95, &appInfo), SOFTBUS_OK);
    EXPECT_NE(memcmp(appInfo.sessionKey, sessionKey, SESSION_KEY_LENGTH), 0);

    SetSessionKeyByChanId(95, sessionKey, SESSION_KEY_LENGTH);
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ASSERT_EQ(TcpTranGetAppInfobyChannelId(95, &appInfo), SOFTBUS_OK);
    EXPECT_EQ(memcmp(appInfo.sessionKey, sessionKey, SESSION_KEY_LENGTH), 0);

    TransDelSessionConnById(95);
}

/*
 * @tc.name: TransDelSessionConnByIdTest001
 * @tc.desc: test TransDelSessionConnById not found and AuthCloseConn hit branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransDelSessionConnByIdTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(97), SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND);

    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 97;
    conn->serverSide = false;
    conn->listenMod = DIRECT_CHANNEL_SERVER_P2P;
    conn->authHandle.authId = 1;
    conn->requestId = 1;
    conn->appInfo.routeType = WIFI_P2P;
    conn->appInfo.fastTransData = (uint8_t *)SoftBusCalloc(sizeof(uint8_t) * SESSION_KEY_LENGTH);
    ASSERT_NE(conn->appInfo.fastTransData, nullptr);
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    EXPECT_EQ(TransDelSessionConnById(97), SOFTBUS_OK);
    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnById(97, &check), SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
}

/*
 * @tc.name: TransTdcChannelInfoDeathCallbackTest003
 * @tc.desc: test TransTdcChannelInfoDeathCallback deletes all matched nodes in traversal
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcChannelInfoDeathCallbackTest003, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);

    TcpChannelInfo *info1 = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info1, nullptr);
    info1->channelId = 98;
    info1->pid = PID;
    (void)memcpy_s(info1->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info1), SOFTBUS_OK);

    TcpChannelInfo *info2 = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info2, nullptr);
    info2->channelId = 99;
    info2->pid = PID;
    (void)memcpy_s(info2->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info2), SOFTBUS_OK);

    TcpChannelInfo *info3 = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info3, nullptr);
    info3->channelId = 100;
    info3->pid = PID;
    (void)memcpy_s(info3->pkgName, PKG_NAME_SIZE_MAX_LEN, "other", (strlen("other") + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info3), SOFTBUS_OK);

    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    TransTdcChannelInfoDeathCallback(g_pkgName, PID);
    EXPECT_EQ(TransGetPkgNameByChanId(98, pkgName), SOFTBUS_NOT_FIND);
    EXPECT_EQ(TransGetPkgNameByChanId(99, pkgName), SOFTBUS_NOT_FIND);
    EXPECT_EQ(TransGetPkgNameByChanId(100, pkgName), SOFTBUS_OK);

    TransDelTcpChannelInfoByChannelId(100);
}

/*
 * @tc.name: TransTdcGetNewSeqIdTest001
 * @tc.desc: test TransTdcGetNewSeqId increases by TRANS_SEQ_STEP after list inited
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetNewSeqIdTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    uint64_t seqFirst = TransTdcGetNewSeqId();
    EXPECT_NE(seqFirst, (uint64_t)INVALID_SEQ_ID);
    uint64_t seqSecond = TransTdcGetNewSeqId();
    EXPECT_NE(seqSecond, (uint64_t)INVALID_SEQ_ID);
    EXPECT_EQ(seqSecond - seqFirst, (uint64_t)2); // TRANS_SEQ_STEP in sessionconn.c
}

/*
 * @tc.name: GetSessionConnListTest001
 * @tc.desc: test GetSessionConnList and GetTcpChannelInfoList return inited lists
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnListTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    EXPECT_NE(GetSessionConnList(), nullptr);
    /* create again hits the already-inited branch */
    EXPECT_EQ(CreatSessionConnList(), SOFTBUS_OK);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    EXPECT_NE(GetTcpChannelInfoList(), nullptr);
    EXPECT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
}

/*
 * @tc.name: GetSessionConnByIdTest001
 * @tc.desc: test GetSessionConnById hit path with null out param and miss path
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetSessionConnByIdTest001, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 110;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnById(110, &check), SOFTBUS_OK);
    EXPECT_EQ(check.channelId, 110);
    /* null out param only searches */
    EXPECT_EQ(GetSessionConnById(110, nullptr), SOFTBUS_OK);
    EXPECT_EQ(GetSessionConnById(111, &check), SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);

    TransDelSessionConnById(110);
}

/*
 * @tc.name: SetAppInfoById003
 * @tc.desc: test SetAppInfoById found path with fastTransData malloc, memcpy and old-data free branches
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetAppInfoById003, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 112;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_NE(appInfo, nullptr);
    uint8_t fastData[4] = { 1, 2, 3, 4 };
    appInfo->fastTransData = fastData;
    appInfo->fastTransDataSize = sizeof(fastData);
    ASSERT_EQ(SetAppInfoById(112, appInfo), SOFTBUS_OK);

    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(GetSessionConnById(112, &check), SOFTBUS_OK);
    ASSERT_NE(check.appInfo.fastTransData, nullptr);
    EXPECT_EQ(check.appInfo.fastTransDataSize, sizeof(fastData));
    EXPECT_EQ(memcmp(check.appInfo.fastTransData, fastData, sizeof(fastData)), 0);

    /* set again without fastTransData, the old buffer is freed */
    appInfo->fastTransData = NULL;
    appInfo->fastTransDataSize = 0;
    ASSERT_EQ(SetAppInfoById(112, appInfo), SOFTBUS_OK);
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(GetSessionConnById(112, &check), SOFTBUS_OK);
    EXPECT_EQ(check.appInfo.fastTransData, nullptr);
    EXPECT_EQ(check.appInfo.fastTransDataSize, 0);

    SoftBusFree(appInfo);
    TransDelSessionConnById(112);
}

/*
 * @tc.name: UpdateAccessInfoById002
 * @tc.desc: test UpdateAccessInfoById hit path with tokenType above HAP and miss path
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, UpdateAccessInfoById002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 113;
    conn->appInfo.myData.tokenType = ACCESS_TOKEN_TYPE_NATIVE;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    AccessInfo accessInfo;
    (void)memset_s(&accessInfo, sizeof(AccessInfo), 0, sizeof(AccessInfo));
    accessInfo.localTokenId = 100;
    accessInfo.userId = 10;
    EXPECT_EQ(UpdateAccessInfoById(113, &accessInfo), SOFTBUS_OK);

    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(GetSessionConnById(113, &check), SOFTBUS_OK);
    EXPECT_EQ(check.appInfo.myData.userId, 10);
    EXPECT_EQ(check.appInfo.myData.tokenId, (uint64_t)100);

    /* channel not found */
    EXPECT_EQ(UpdateAccessInfoById(114, &accessInfo), SOFTBUS_TRANS_SET_APP_INFO_FAILED);

    TransDelSessionConnById(113);
}

/*
 * @tc.name: SetAuthHandleByChanId002
 * @tc.desc: test SetAuthHandleByChanId found and not-found paths
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetAuthHandleByChanId002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 115;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    AuthHandle authHandle = { .authId = 55, .type = 1 };
    EXPECT_EQ(SetAuthHandleByChanId(115, &authHandle), SOFTBUS_OK);
    AuthHandle outHandle = { .authId = AUTH_INVALID_ID, .type = 0 };
    ASSERT_EQ(GetAuthHandleByChanId(115, &outHandle), SOFTBUS_OK);
    EXPECT_EQ(outHandle.authId, (int64_t)55);

    EXPECT_EQ(SetAuthHandleByChanId(116, &authHandle), SOFTBUS_TRANS_SET_AUTH_HANDLE_FAILED);

    TransDelSessionConnById(115);
}

/*
 * @tc.name: GetAuthIdByChanId002
 * @tc.desc: test GetAuthIdByChanId returns the stored authId when channel found
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, GetAuthIdByChanId002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 117;
    conn->authHandle.authId = 66;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    EXPECT_EQ(GetAuthIdByChanId(117), (int64_t)66);
    EXPECT_EQ(GetAuthIdByChanId(118), AUTH_INVALID_ID);

    TransDelSessionConnById(117);
}

/*
 * @tc.name: TransDelSessionConnByIdTest002
 * @tc.desc: test TransDelSessionConnById skips AuthCloseConn when serverSide, reuse route,
 *           invalid authId or invalid requestId
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransDelSessionConnByIdTest002, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);

    /* serverSide conn skips AuthCloseConn */
    SessionConn *connServer = TestSetSessionConn();
    ASSERT_NE(connServer, nullptr);
    connServer->channelId = 119;
    connServer->serverSide = true;
    connServer->listenMod = DIRECT_CHANNEL_SERVER_P2P;
    connServer->authHandle.authId = 1;
    connServer->requestId = 1;
    connServer->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(TransTdcAddSessionConn(connServer), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(119), SOFTBUS_OK);

    /* WIFI_P2P_REUSE routeType skips AuthCloseConn */
    SessionConn *connReuse = TestSetSessionConn();
    ASSERT_NE(connReuse, nullptr);
    connReuse->channelId = 120;
    connReuse->serverSide = false;
    connReuse->listenMod = DIRECT_CHANNEL_SERVER_P2P;
    connReuse->authHandle.authId = 1;
    connReuse->requestId = 1;
    connReuse->appInfo.routeType = WIFI_P2P_REUSE;
    ASSERT_EQ(TransTdcAddSessionConn(connReuse), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(120), SOFTBUS_OK);

    /* invalid authId skips AuthCloseConn */
    SessionConn *connNoAuth = TestSetSessionConn();
    ASSERT_NE(connNoAuth, nullptr);
    connNoAuth->channelId = 121;
    connNoAuth->serverSide = false;
    connNoAuth->listenMod = DIRECT_CHANNEL_SERVER_HML_START;
    connNoAuth->authHandle.authId = AUTH_INVALID_ID;
    connNoAuth->requestId = 1;
    connNoAuth->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(TransTdcAddSessionConn(connNoAuth), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(121), SOFTBUS_OK);

    /* invalid requestId skips AuthCloseConn */
    SessionConn *connNoReq = TestSetSessionConn();
    ASSERT_NE(connNoReq, nullptr);
    connNoReq->channelId = 122;
    connNoReq->serverSide = false;
    connNoReq->listenMod = DIRECT_CHANNEL_SERVER_HML_END;
    connNoReq->authHandle.authId = 1;
    connNoReq->requestId = REQUEST_INVALID;
    connNoReq->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(TransTdcAddSessionConn(connNoReq), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(122), SOFTBUS_OK);
}

/*
 * @tc.name: TransTdcAddSessionConnTest001
 * @tc.desc: test TransTdcAddSessionConn with null conn returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcAddSessionConnTest001, TestSize.Level1)
{
    EXPECT_EQ(TransTdcAddSessionConn(nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransAddTcpChannelInfoTest001
 * @tc.desc: test TransAddTcpChannelInfo with null info returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransAddTcpChannelInfoTest001, TestSize.Level1)
{
    EXPECT_EQ(TransAddTcpChannelInfo(nullptr), SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransDelTcpChannelInfoByChannelIdTest002
 * @tc.desc: test TransDelTcpChannelInfoByChannelId hits DETTP stop-time-sync and
 *           OTHER_OS_TYPE stop-p2p-listener branches
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransDelTcpChannelInfoByChannelIdTest002, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);

    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 123;
    info->pid = PID;
    info->fdProtocol = LNN_PROTOCOL_DETTP;
    info->isServer = false;
    info->osType = OTHER_OS_TYPE;
    (void)memcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    (void)memcpy_s(info->peerDeviceId, DEVICE_ID_SIZE_MAX, "peerDeviceId001", (strlen("peerDeviceId001") + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(123), SOFTBUS_OK);
    EXPECT_EQ(TransDelTcpChannelInfoByChannelId(123), SOFTBUS_TRANS_TDC_CHANNEL_NOT_FOUND);
}

/*
 * @tc.name: TransTdcChannelInfoDeathCallbackTest004
 * @tc.desc: test TransTdcChannelInfoDeathCallback null pkgName and DETTP stop-time-sync branch
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcChannelInfoDeathCallbackTest004, TestSize.Level1)
{
    TransTdcChannelInfoDeathCallback(nullptr, PID);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 124;
    info->pid = PID;
    info->fdProtocol = LNN_PROTOCOL_DETTP;
    info->isServer = false;
    (void)memcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    (void)memcpy_s(info->peerDeviceId, DEVICE_ID_SIZE_MAX, "peerDeviceId002", (strlen("peerDeviceId002") + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    TransTdcChannelInfoDeathCallback(g_pkgName, PID);
    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    EXPECT_EQ(TransGetPkgNameByChanId(124, pkgName), SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: SetSessionKeyByChanId002
 * @tc.desc: test SetSessionKeyByChanId with non-positive keyLen and over-length key
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetSessionKeyByChanId002, TestSize.Level1)
{
    char sessionKey[SESSION_KEY_LENGTH] = "0123456789abcdef0123456789abcde";
    SetSessionKeyByChanId(125, sessionKey, 0);
    SetSessionKeyByChanId(125, sessionKey, -1);

    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 125;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    /* keyLen larger than sessionKey buffer makes memcpy_s fail */
    SetSessionKeyByChanId(125, sessionKey, SESSION_KEY_LENGTH + 1);
    AppInfo appInfo;
    (void)memset_s(&appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ASSERT_EQ(TcpTranGetAppInfobyChannelId(125, &appInfo), SOFTBUS_OK);
    EXPECT_NE(memcmp(appInfo.sessionKey, sessionKey, SESSION_KEY_LENGTH), 0);

    TransDelSessionConnById(125);
}

/*
 * @tc.name: TransGetPidByChanId004
 * @tc.desc: test TransGetPidByChanId null pid and found paths
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPidByChanId004, TestSize.Level1)
{
    EXPECT_EQ(TransGetPidByChanId(126, 0, nullptr), SOFTBUS_INVALID_PARAM);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 126;
    info->channelType = 1;
    info->pid = PID;
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    int32_t pid = 0;
    EXPECT_EQ(TransGetPidByChanId(126, 1, &pid), SOFTBUS_OK);
    EXPECT_EQ(pid, PID);

    TransDelTcpChannelInfoByChannelId(126);
}

/*
 * @tc.name: TransGetPkgNameByChanId002
 * @tc.desc: test TransGetPkgNameByChanId null pkgName and found paths
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransGetPkgNameByChanId002, TestSize.Level1)
{
    EXPECT_EQ(TransGetPkgNameByChanId(127, nullptr), SOFTBUS_INVALID_PARAM);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 127;
    (void)memcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    char pkgName[PKG_NAME_SIZE_MAX_LEN] = { 0 };
    EXPECT_EQ(TransGetPkgNameByChanId(127, pkgName), SOFTBUS_OK);
    EXPECT_STREQ(pkgName, g_pkgName);

    TransDelTcpChannelInfoByChannelId(127);
}

/*
 * @tc.name: TransTcpGetPrivilegeCloseList003
 * @tc.desc: test TransTcpGetPrivilegeCloseList null list and tokenId matched item added
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTcpGetPrivilegeCloseList003, TestSize.Level1)
{
    EXPECT_EQ(TransTcpGetPrivilegeCloseList(nullptr, 1, PID), SOFTBUS_INVALID_PARAM);

    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 128;
    info->callingTokenId = 999;
    info->pid = PID;
    (void)memcpy_s(info->pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName) + 1));
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    ListNode privilegeCloseList;
    ListInit(&privilegeCloseList);
    EXPECT_EQ(TransTcpGetPrivilegeCloseList(&privilegeCloseList, 999, PID), SOFTBUS_OK);
    EXPECT_FALSE(IsListEmpty(&privilegeCloseList));

    TransDelTcpChannelInfoByChannelId(128);
}

/*
 * @tc.name: TransTdcGetWakeUpInfoTest005
 * @tc.desc: test TransTdcGetWakeUpInfo returns fail when connectType is not CONNECT_HML
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransTdcGetWakeUpInfoTest005, TestSize.Level1)
{
    ASSERT_EQ(CreateTcpChannelInfoList(), SOFTBUS_OK);
    TcpChannelInfo *info = (TcpChannelInfo *)SoftBusCalloc(sizeof(TcpChannelInfo));
    ASSERT_NE(info, nullptr);
    info->channelId = 129;
    info->connectType = CONNECT_TCP;
    ASSERT_EQ(TransAddTcpChannelInfo(info), SOFTBUS_OK);

    char uuid[UUID_BUF_LEN] = { 0 };
    bool needFastWakeUp = false;
    EXPECT_EQ(TransTdcGetWakeUpInfo(129, uuid, UUID_BUF_LEN, &needFastWakeUp),
        SOFTBUS_TRANS_FAST_WAKE_UP_FAIL);

    TransDelTcpChannelInfoByChannelId(129);
}

/*
 * @tc.name: TransDelSessionConnByIdTest003
 * @tc.desc: test TransDelSessionConnById AuthCloseConn branch with listenMod in HML range and
 *           skipped when listenMod is neither P2P nor HML
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, TransDelSessionConnByIdTest003, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);

    /* listenMod in HML range with all other conditions true hits AuthCloseConn */
    SessionConn *connHml = TestSetSessionConn();
    ASSERT_NE(connHml, nullptr);
    connHml->channelId = 130;
    connHml->serverSide = false;
    connHml->listenMod = DIRECT_CHANNEL_SERVER_HML_START;
    connHml->authHandle.authId = 1;
    connHml->requestId = 1;
    connHml->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(TransTdcAddSessionConn(connHml), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(130), SOFTBUS_OK);
    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnById(130, &check), SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);

    /* listenMod is neither P2P nor HML, AuthCloseConn is skipped */
    SessionConn *connWifi = TestSetSessionConn();
    ASSERT_NE(connWifi, nullptr);
    connWifi->channelId = 131;
    connWifi->serverSide = false;
    connWifi->listenMod = DIRECT_CHANNEL_SERVER_WIFI;
    connWifi->authHandle.authId = 1;
    connWifi->requestId = 1;
    connWifi->appInfo.routeType = WIFI_P2P;
    ASSERT_EQ(TransTdcAddSessionConn(connWifi), SOFTBUS_OK);
    EXPECT_EQ(TransDelSessionConnById(131), SOFTBUS_OK);
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    EXPECT_EQ(GetSessionConnById(131, &check), SOFTBUS_TRANS_GET_SESSION_CONN_FAILED);
}

/*
 * @tc.name: SetAppInfoById004
 * @tc.desc: test SetAppInfoById replaces non-empty fastTransData with a new non-empty buffer and
 *           frees the old buffer when new fastTransDataSize is zero
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(TransTcpDirectSessionConnTest, SetAppInfoById004, TestSize.Level1)
{
    ASSERT_EQ(CreatSessionConnList(), SOFTBUS_OK);
    SessionConn *conn = TestSetSessionConn();
    ASSERT_NE(conn, nullptr);
    conn->channelId = 132;
    ASSERT_EQ(TransTdcAddSessionConn(conn), SOFTBUS_OK);

    AppInfo *appInfo = TestSetAppInfo();
    ASSERT_NE(appInfo, nullptr);
    uint8_t fastDataOld[4] = { 1, 2, 3, 4 };
    appInfo->fastTransData = fastDataOld;
    appInfo->fastTransDataSize = sizeof(fastDataOld);
    ASSERT_EQ(SetAppInfoById(132, appInfo), SOFTBUS_OK);

    /* replace with a new non-empty fastTransData, the old buffer is freed and copied again */
    uint8_t fastDataNew[6] = { 6, 5, 4, 3, 2, 1 };
    appInfo->fastTransData = fastDataNew;
    appInfo->fastTransDataSize = sizeof(fastDataNew);
    ASSERT_EQ(SetAppInfoById(132, appInfo), SOFTBUS_OK);
    SessionConn check;
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(GetSessionConnById(132, &check), SOFTBUS_OK);
    ASSERT_NE(check.appInfo.fastTransData, nullptr);
    EXPECT_EQ(check.appInfo.fastTransDataSize, sizeof(fastDataNew));
    EXPECT_EQ(memcmp(check.appInfo.fastTransData, fastDataNew, sizeof(fastDataNew)), 0);

    /* fastTransData non-null but size is zero, the old buffer is freed without malloc */
    appInfo->fastTransData = fastDataNew;
    appInfo->fastTransDataSize = 0;
    ASSERT_EQ(SetAppInfoById(132, appInfo), SOFTBUS_OK);
    (void)memset_s(&check, sizeof(SessionConn), 0, sizeof(SessionConn));
    ASSERT_EQ(GetSessionConnById(132, &check), SOFTBUS_OK);
    EXPECT_EQ(check.appInfo.fastTransData, nullptr);
    EXPECT_EQ(check.appInfo.fastTransDataSize, 0);

    SoftBusFree(appInfo);
    TransDelSessionConnById(132);
}
} // namespace OHOS