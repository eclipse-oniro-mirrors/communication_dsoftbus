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

#include "gtest/gtest.h"
#include <chrono>
#include <thread>

#include "auth_channel_mock.h"
#include "auth_interface.h"
#include "bus_center_manager.h"
#include "disc_event_manager.h"
#include "message_handler.h"
#include "session_set_timer.h"
#include "softbus_app_info.h"
#include "softbus_common.h"
#include "softbus_conn_interface.h"
#include "softbus_feature_config.h"
#include "trans_auth_manager.c"
#include "trans_session_service.h"

/* 设备系统库 libsoftbus_adapter.z.so 为旧版本，未导出上游新符号
 * SoftBusUnRegisterPermissionScope（frame 层 SoftbusRemoveService 路径引用），
 * 这里定义同名空实现，使符号在二进制内部解析，避免真机动态重定位失败 */
extern "C" void SoftBusUnRegisterPermissionScope(int32_t pid, const char *pkgName, const char *permissionName)
{
    (void)pid;
    (void)pkgName;
    (void)permissionName;
}

using namespace testing;
using namespace testing::ext;

namespace OHOS {

#define TEST_SESSION_NAME "com.softbus.transmission.test"
#define TEST_CONN_IP "192.168.8.1"
#define TEST_AUTH_PORT 6000
#define TEST_AUTH_DATA "test auth message data"

#define TRANS_TEST_SESSION_ID 10
#define TRANS_TEST_PID 0
#define TRANS_TEST_UID 0
#define TRANS_TEST_AUTH_ID 1000
#define TRANS_TEST_INVALID_AUTH_ID (-1)
#define TRANS_TEST_INVALID_PID (-1)
#define TRANS_TEST_INVALID_UID (-1)
#define TRANS_TEST_CHANNEL_ID 1000

const char *g_pkgName = "dms";
const char *g_sessionKey = "www.test.com";
const char *g_sessionName = "ohos.distributedschedule.dms.test";
const char *g_authSessionName = "com.test.devicegroupmanage";
const char *g_deviceId = "ABCDEF00ABCDEF00ABCDEF00";
const char *g_groupid = "TEST_GROUP_ID";
static IServerChannelCallBack *callback = nullptr;
class TransAuthChannelTest : public testing::Test {
public:
    TransAuthChannelTest(void)
    {}
    ~TransAuthChannelTest(void)
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransAuthChannelTest::SetUpTestCase(void)
{
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    SoftbusConfigInit();
    LooperInit();
    ConnServerInit();
    AuthInit();
    BusCenterServerInit();
    TransServerInit();
    DiscEventManagerInit();
    callback = TransServerGetChannelCb();
}

constexpr int32_t TEARDOWN_WAIT_TASK_FINISH_MS = 600;

void TransAuthChannelTest::TearDownTestCase(void)
{
    // 等待可能残留的延迟打开检查任务跑完一轮，再置空全局列表，
    // 避免 LooperDeinit 销毁 looper 时异步任务访问已释放内存导致段错误
    std::this_thread::sleep_for(std::chrono::milliseconds(TEARDOWN_WAIT_TASK_FINISH_MS));
    TransAuthDeinit();
    LooperDeinit();
    ConnServerDeinit();
    AuthDeinit();
    TransServerDeinit();
    DiscEventManagerDeinit();
}

static int32_t TestGenerateAppInfo(AppInfo *appInfo)
{
    if (appInfo == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }

    if (strcpy_s(appInfo->sessionKey, sizeof(appInfo->sessionKey), g_sessionKey) != EOK ||
        strcpy_s(appInfo->myData.addr, sizeof(appInfo->myData.addr), TEST_CONN_IP) != EOK ||
        strcpy_s(appInfo->peerData.addr, sizeof(appInfo->peerData.addr), TEST_CONN_IP) != EOK ||
        strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), g_sessionName) != EOK ||
        strcpy_s(appInfo->peerData.sessionName, sizeof(appInfo->peerData.sessionName), g_sessionName) != EOK ||
        strcpy_s(appInfo->myData.pkgName, sizeof(appInfo->myData.pkgName), g_pkgName) != EOK ||
        strcpy_s(appInfo->peerData.pkgName, sizeof(appInfo->peerData.pkgName), g_pkgName) != EOK ||
        strcpy_s(appInfo->groupId, sizeof(appInfo->groupId), g_groupid) != EOK ||
        strcpy_s(appInfo->myData.deviceId, sizeof(appInfo->myData.deviceId), g_deviceId) != EOK) {
        return SOFTBUS_MEM_ERR;
    }

    appInfo->appType = APP_TYPE_NOT_CARE;
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->myData.channelId = TRANS_TEST_CHANNEL_ID;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->myData.pid = TRANS_TEST_PID;
    appInfo->myData.uid = TRANS_TEST_UID;

    return SOFTBUS_OK;
}

static void BuildConnectOption(ConnectOption *connInfo)
{
    connInfo->type = CONNECT_TCP;
    (void)memset_s(
        &(connInfo->socketOption.addr), sizeof(connInfo->socketOption.addr), 0, sizeof(connInfo->socketOption.addr));
    connInfo->socketOption.port = TEST_AUTH_PORT;
    connInfo->socketOption.moduleId = MODULE_MESSAGE_SERVICE;
    connInfo->socketOption.protocol = LNN_PROTOCOL_IP;
}

static int32_t InitAndCreateSessionServer(void)
{
    int32_t ret = TransSessionMgrInit();
    if (ret != SOFTBUS_OK) {
        return ret;
    }
    ret = TransAuthInit(callback);
    if (ret != SOFTBUS_OK) {
        return ret;
    }
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    if (ret != SOFTBUS_OK) {
        return ret;
    }
    return ret;
}

/*
 * @tc.name: AuthChannelGetterInvalidParamTest001
 * @tc.desc: Auth channel getter functions with null params return error codes
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AuthChannelGetterInvalidParamTest001, TestSize.Level1)
{
    int32_t ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    ret = GetAuthIdByChannelId(TRANS_TEST_CHANNEL_ID);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = GetChannelInfoByAuthId(TRANS_TEST_AUTH_ID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: GetAppInfoTest001
 * @tc.desc: GetAppInfo with null sessionName returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetAppInfoTest001, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    ret = GetAppInfo(nullptr, TRANS_TEST_CHANNEL_ID, appInfo, isClient);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetAppInfoTest002
 * @tc.desc: GetAppInfo with valid sessionName returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetAppInfoTest002, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    ret = GetAppInfo(g_sessionName, TRANS_TEST_CHANNEL_ID, appInfo, isClient);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetAppInfoTest003
 * @tc.desc: GetAppInfo after LnnSetLocalStrInfo returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetAppInfoTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, g_deviceId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    ret = GetAppInfo(g_sessionName, TRANS_TEST_CHANNEL_ID, appInfo, isClient);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthInitTest001
 * @tc.desc: TransAuthInit with nullptr callback returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthInitTest001, TestSize.Level1)
{
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);

    int32_t ret = TransAuthInit(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelTest001
 * @tc.desc: TransOpenAuthMsgChannel with null connInfo returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransOpenAuthMsgChannelTest001, TestSize.Level1)
{
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    int32_t channelId = 0;
    int32_t ret = TransOpenAuthMsgChannel(TEST_SESSION_NAME, nullptr, &channelId, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelTest004
 * @tc.desc: TransOpenAuthMsgChannel with null channelId pointer returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransOpenAuthMsgChannelTest004, TestSize.Level1)
{
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    ConnectOption connInfo;
    BuildConnectOption(&connInfo);
    if (strcpy_s(connInfo.socketOption.addr, sizeof(connInfo.socketOption.addr), TEST_CONN_IP) != EOK) {
        return;
    }
    int32_t ret = TransOpenAuthMsgChannel(TEST_SESSION_NAME, &connInfo, nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelTest005
 * @tc.desc: TransOpenAuthMsgChannel with BR type connInfo returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransOpenAuthMsgChannelTest005, TestSize.Level1)
{
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    ConnectOption connInfo;
    BuildConnectOption(&connInfo);
    if (strcpy_s(connInfo.socketOption.addr, sizeof(connInfo.socketOption.addr), TEST_CONN_IP) != EOK) {
        return;
    }
    connInfo.type = CONNECT_BR;
    int32_t channelId = 0;
    int32_t ret = TransOpenAuthMsgChannel(TEST_SESSION_NAME, &connInfo, &channelId, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelTest002
 * @tc.desc: TransOpenAuthMsgChannel without session server returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransOpenAuthMsgChannelTest002, TestSize.Level1)
{
    int32_t channelId = 0;
    ConnectOption connInfo;
    BuildConnectOption(&connInfo);
    if (strcpy_s(connInfo.socketOption.addr, sizeof(connInfo.socketOption.addr), TEST_CONN_IP) != EOK) {
        return;
    }

    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    int32_t ret = TransOpenAuthMsgChannel(TEST_SESSION_NAME, &connInfo, &channelId, nullptr);
    EXPECT_NE(ret, SOFTBUS_OK);
    TransAuthDeinit();
}

/*
 * @tc.name: TransSendAuthMsgTest001
 * @tc.desc: TransSendAuthMsg with null data and zero length returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransSendAuthMsgTest001, TestSize.Level1)
{
    const char *sessionName = "com.test.trans.auth.demo";
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    bool isClient = true;
    AuthChannelInfo *channel = CreateAuthChannelInfo(sessionName, isClient);
    if (channel == nullptr) {
        return;
    }
    channel->authId = 1;
    if (AddAuthChannelInfo(channel) != SOFTBUS_OK) {
        SoftBusFree(channel);
        return;
    }
    int32_t channelId = channel->appInfo.myData.channelId;
    const char *data = "test auth message data";
    int32_t len = strlen(data);
    int32_t ret = TransSendAuthMsg(channelId, nullptr, len);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSendAuthMsg(channelId, data, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    (void)TransCloseAuthChannel(channelId);
    TransAuthDeinit();
}

/*
 * @tc.name: TransSendAuthMsgTest002
 * @tc.desc: TransSendAuthMsg with invalid channelId returns SOFTBUS_TRANS_AUTH_CHANNEL_NOT_FOUND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransSendAuthMsgTest002, TestSize.Level1)
{
    const char *data = "test auth message data";
    int32_t len = strlen(data);
    IServerChannelCallBack cb{};
    (void)TransAuthInit(&cb);
    int32_t ret = TransSendAuthMsg(-1, data, len);
    EXPECT_EQ(ret, SOFTBUS_TRANS_AUTH_CHANNEL_NOT_FOUND);
    TransAuthDeinit();
}

/*
 * @tc.name: OnAuthChannelDataRecvTest001
 * @tc.desc: OnAuthChannelDataRecv with null data pointer and null data field does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthChannelDataRecvTest001, TestSize.Level1)
{
    int32_t authId = TRANS_TEST_AUTH_ID;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    OnAuthChannelDataRecv(authId, nullptr);
    AuthChannelData *data = reinterpret_cast<AuthChannelData *>(SoftBusCalloc(sizeof(AuthChannelData)));
    ASSERT_TRUE(data != nullptr);
    data->data = nullptr;
    OnAuthChannelDataRecv(authId, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthChannelDataRecvTest002
 * @tc.desc: OnAuthChannelDataRecv with AUTH_CHANNEL_REQ flag
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthChannelDataRecvTest002, TestSize.Level1)
{
    int32_t authId = TRANS_TEST_AUTH_ID;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    AuthChannelData *data = reinterpret_cast<AuthChannelData *>(SoftBusCalloc(sizeof(AuthChannelData)));
    ASSERT_TRUE(data != nullptr);
    data->data = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_AUTH_DATA));
    data->len = strlen(TEST_AUTH_DATA) + 1;
    data->flag = AUTH_CHANNEL_REQ;
    OnAuthChannelDataRecv(authId, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthChannelDataRecvTest003
 * @tc.desc: OnAuthChannelDataRecv with AUTH_CHANNEL_REPLY flag
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthChannelDataRecvTest003, TestSize.Level1)
{
    int32_t authId = TRANS_TEST_AUTH_ID;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    AuthChannelData *data = reinterpret_cast<AuthChannelData *>(SoftBusCalloc(sizeof(AuthChannelData)));
    ASSERT_TRUE(data != nullptr);
    data->data = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_AUTH_DATA));
    data->len = strlen(TEST_AUTH_DATA) + 1;
    data->flag = AUTH_CHANNEL_REPLY;
    OnAuthChannelDataRecv(authId, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthChannelDataRecvTest004
 * @tc.desc: OnAuthChannelDataRecv with invalid flag value
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthChannelDataRecvTest004, TestSize.Level1)
{
    int32_t authId = TRANS_TEST_AUTH_ID;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    AuthChannelData *data = reinterpret_cast<AuthChannelData *>(SoftBusCalloc(sizeof(AuthChannelData)));
    ASSERT_TRUE(data != nullptr);
    data->data = reinterpret_cast<uint8_t *>(const_cast<char *>(TEST_AUTH_DATA));
    data->len = strlen(TEST_AUTH_DATA) + 1;
    data->flag = -1;
    OnAuthChannelDataRecv(authId, data);
    SoftBusFree(data);
}

/*
 * @tc.name: OnAuthMsgDataRecvTest001
 * @tc.desc: OnAuthMsgDataRecv with null data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthMsgDataRecvTest001, TestSize.Level1)
{
    int32_t authId = -1;
    IServerChannelCallBack cb{};
    int32_t ret = TransAuthInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    OnAuthMsgDataRecv(authId, nullptr);
    TransAuthDeinit();
}

/*
 * @tc.name: OnAuthMsgDataRecvTest002
 * @tc.desc: OnAuthMsgDataRecv with null data field
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthMsgDataRecvTest002, TestSize.Level1)
{
    int32_t authId = -1;
    AuthChannelData data;
    IServerChannelCallBack cb{};
    int32_t ret = TransAuthInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    data.data = nullptr;
    OnAuthMsgDataRecv(authId, &data);
    TransAuthDeinit();
}

/*
 * @tc.name: OnAuthMsgDataRecvTest003
 * @tc.desc: OnAuthMsgDataRecv with valid data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnAuthMsgDataRecvTest003, TestSize.Level1)
{
    int32_t authId = -1;
    AuthChannelData data;
    IServerChannelCallBack cb{};
    int32_t ret = TransAuthInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    data.data = reinterpret_cast<uint8_t *>(const_cast<char *>("test data"));
    OnAuthMsgDataRecv(authId, &data);
    TransAuthDeinit();
}

/*
 * @tc.name: TransPostAuthChannelMsgTest001
 * @tc.desc: TransPostAuthChannelMsg with null appInfo returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransPostAuthChannelMsgTest001, TestSize.Level1)
{
    int32_t authId = -1;
    int32_t flag = 1;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    int32_t ret = TransPostAuthChannelMsg(nullptr, authId, flag);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransPostAuthChannelMsgTest003
 * @tc.desc: TransPostAuthChannelMsg with invalid authId returns SOFTBUS_CREATE_JSON_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransPostAuthChannelMsgTest003, TestSize.Level1)
{
    int32_t authId = -1;
    AppInfo appInfo;
    int32_t flag = 1;
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    int32_t ret = TransPostAuthChannelMsg(&appInfo, authId, flag);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
}

/*
 * @tc.name: TransPostAuthChannelErrMsgTest001
 * @tc.desc: TransPostAuthChannelErrMsg with null errMsg does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransPostAuthChannelErrMsgTest001, TestSize.Level1)
{
    int32_t authId = -1;
    int32_t errcode = 0;
    IServerChannelCallBack cb{};
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    int32_t ret = TransAuthInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(TransPostAuthChannelErrMsg(authId, errcode, nullptr));
    TransAuthDeinit();
}

/*
 * @tc.name: TransPostAuthChannelErrMsgTest002
 * @tc.desc: TransPostAuthChannelErrMsg with valid errMsg does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransPostAuthChannelErrMsgTest002, TestSize.Level1)
{
    int32_t authId = -1;
    int32_t errcode = 0;
    const char *errMsg = "test error msg.";
    IServerChannelCallBack cb{};
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    int32_t ret = TransAuthInit(&cb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(TransPostAuthChannelErrMsg(authId, errcode, errMsg));
    TransAuthDeinit();
}

/*
 * @tc.name: AddAuthChannelInfoTest001
 * @tc.desc: AddAuthChannelInfo with nullptr returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AddAuthChannelInfoTest001, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = AddAuthChannelInfo(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: AddAuthChannelInfoTest002
 * @tc.desc: AddAuthChannelInfo with valid info returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AddAuthChannelInfoTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: AddAuthChannelInfoTest003
 * @tc.desc: AddAuthChannelInfo duplicate returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AddAuthChannelInfoTest003, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = AddAuthChannelInfo(info);
    EXPECT_NE(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetAuthChannelInfoByChanIdTest002
 * @tc.desc: GetAuthChannelInfoByChanId with existing channel returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetAuthChannelInfoByChanIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *newInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(newInfo != nullptr);
    int32_t channelId = info->appInfo.myData.channelId;
    newInfo->authId = TRANS_TEST_AUTH_ID;
    ret = GetAuthChannelInfoByChanId(channelId, newInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(newInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetAuthIdByChannelIdTest002
 * @tc.desc: GetAuthIdByChannelId returns correct authId for existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetAuthIdByChannelIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_EQ(ret, TRANS_TEST_AUTH_ID);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: DelAuthChannelInfoByAuthIdTest001
 * @tc.desc: DelAuthChannelInfoByAuthId removes channel and GetAuthIdByChannelId returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, DelAuthChannelInfoByAuthIdTest001, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_INVALID_UID, TRANS_TEST_INVALID_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetChannelInfoByAuthIdTest002
 * @tc.desc: GetChannelInfoByAuthId returns SOFTBUS_OK for existing authId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, GetChannelInfoByAuthIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_SESSION_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *newInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(newInfo != nullptr);
    ret = GetChannelInfoByAuthId(TRANS_TEST_SESSION_ID, newInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_SESSION_ID);
    SoftBusFree(newInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: DelAuthChannelInfoByAuthIdTest002
 * @tc.desc: GetChannelInfoByAuthId returns not SOFTBUS_OK after DelAuthChannelInfoByAuthId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, DelAuthChannelInfoByAuthIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_SESSION_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *newInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(newInfo != nullptr);
    DelAuthChannelInfoByAuthId(TRANS_TEST_SESSION_ID);
    ret = GetChannelInfoByAuthId(TRANS_TEST_SESSION_ID, newInfo);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(newInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}
/*
 * @tc.name: NotifyOpenAuthChannelSuccessTest001
 * @tc.desc: NotifyOpenAuthChannelSuccess with valid appInfo and isServer=true returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, NotifyOpenAuthChannelSuccessTest001, TestSize.Level1)
{
    bool isServer = true;
    int32_t ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = NotifyOpenAuthChannelSuccess(appInfo, isServer);
    EXPECT_NE(ret, SOFTBUS_OK);
    TransAuthDeinit();
}

/*
 * @tc.name: NotifyOpenAuthChannelFailedTest001
 * @tc.desc: NotifyOpenAuthChannelFailed with valid params returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, NotifyOpenAuthChannelFailedTest001, TestSize.Level1)
{
    int32_t ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = NotifyOpenAuthChannelFailed(g_pkgName, TRANS_TEST_PID, TRANS_TEST_CHANNEL_ID, SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransAuthDeinit();
}

/*
 * @tc.name: NotifyCloseAuthChannelTest001
 * @tc.desc: NotifyCloseAuthChannel with valid params returns SOFTBUS_IPC_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, NotifyCloseAuthChannelTest001, TestSize.Level1)
{
    int32_t ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = NotifyCloseAuthChannel(g_pkgName, TRANS_TEST_PID, TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_IPC_ERR);
    TransAuthDeinit();
}

static int32_t GetUidAndPidBySessionNameTest(const char *sessionName, int32_t *uid, int32_t *pid)
{
    (void)sessionName;
    *uid = TRANS_TEST_UID;
    *pid = TRANS_TEST_PID;
    return SOFTBUS_OK;
}

/*
 * @tc.name: AuthGetUidAndPidBySessionNameTest001
 * @tc.desc: AuthGetUidAndPidBySessionName returns uid and pid by session name
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AuthGetUidAndPidBySessionNameTest001, TestSize.Level1)
{
    int32_t pid = 0;
    int32_t uid = 0;
    static IServerChannelCallBack cb = {
        .GetUidAndPidBySessionName = GetUidAndPidBySessionNameTest
    };
    g_cb = &cb;
    ASSERT_TRUE(g_cb != nullptr);

    int32_t ret = AuthGetUidAndPidBySessionName("test.com.sessionName", &uid, &pid);
    EXPECT_EQ(uid, TRANS_TEST_UID);
    EXPECT_EQ(pid, TRANS_TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_cb = nullptr;
}

/*
 * @tc.name: NotifyOnDataReceivedTest001
 * @tc.desc: NotifyOnDataReceived with existing authId returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, NotifyOnDataReceivedTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = NotifyOnDataReceived(TRANS_TEST_AUTH_ID, TEST_AUTH_DATA, strlen(TEST_AUTH_DATA));
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: CopyPeerAppInfoTest001
 * @tc.desc: CopyPeerAppInfo copies peer app info to channel app info returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, CopyPeerAppInfoTest001, TestSize.Level1)
{
    AppInfo *recvAppInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(recvAppInfo != nullptr);
    int32_t ret = TestGenerateAppInfo(recvAppInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *channelAppInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(channelAppInfo != nullptr);
    ret = CopyPeerAppInfo(recvAppInfo, channelAppInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(recvAppInfo);
    SoftBusFree(channelAppInfo);
}

/*
 * @tc.name: OnRequsetUpdateAuthChannelTest001
 * @tc.desc: OnRequsetUpdateAuthChannel with existing auth channel updates successfully
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnRequsetUpdateAuthChannelTest001, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *testinfo = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(testinfo != nullptr);
    testinfo->authId = TRANS_TEST_AUTH_ID + TRANS_TEST_SESSION_ID;
    ret = AddAuthChannelInfo(testinfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = OnRequsetUpdateAuthChannel(TRANS_TEST_AUTH_ID, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_SERVER_NAME_REPEATED);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = OnRequsetUpdateAuthChannel(TRANS_TEST_AUTH_ID, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    AuthChannelInfo *newinfo = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(newinfo != nullptr);
    newinfo->authId = TRANS_TEST_AUTH_ID + 1;
    newinfo->appInfo.myData.channelId++;
    ret = AddAuthChannelInfo(newinfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = OnRequsetUpdateAuthChannel(TRANS_TEST_AUTH_ID, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID + 1);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRequsetUpdateAuthChannelTest002
 * @tc.desc: OnRequsetUpdateAuthChannel with mismatched authId returns non-invalid-channel-id error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnRequsetUpdateAuthChannelTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *testinfo = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(testinfo != nullptr);
    testinfo->authId = TRANS_TEST_AUTH_ID + 1;
    ret = AddAuthChannelInfo(testinfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = OnRequsetUpdateAuthChannel(TRANS_TEST_AUTH_ID, appInfo);
    EXPECT_NE(ret, SOFTBUS_TRANS_INVALID_CHANNEL_ID);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_SERVER_NAME_REPEATED);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRequsetUpdateAuthChannelTest003
 * @tc.desc: OnRequsetUpdateAuthChannel with invalid authId returns create-chaninfo-fail error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnRequsetUpdateAuthChannelTest003, TestSize.Level1)
{
    AppInfo appInfo = {
        .myData.sessionName = { 0 }
    };
    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);

    int32_t ret = OnRequsetUpdateAuthChannel(71254645, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_AUTH_CREATE_CHANINFO_FAIL);

    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: OnDisconnectTest001
 * @tc.desc: OnDisconnect without init and with existing channel does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, OnDisconnectTest001, TestSize.Level1)
{
    OnDisconnect(TRANS_TEST_AUTH_ID);
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_authSessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_authSessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    OnDisconnect(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetNameByChanIdTest001
 * @tc.desc: TransAuthGetNameByChanId with null params and non-existent channel returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetNameByChanIdTest001, TestSize.Level1)
{
    char pkgName[PKG_NAME_SIZE_MAX] = {0};
    char sessionName[SESSION_NAME_SIZE_MAX] = {0};
    int32_t ret = TransAuthGetNameByChanId(TRANS_TEST_CHANNEL_ID, nullptr, sessionName,
                                           PKG_NAME_SIZE_MAX, SESSION_NAME_SIZE_MAX);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransAuthGetNameByChanId(TRANS_TEST_CHANNEL_ID, pkgName, nullptr,
                                   PKG_NAME_SIZE_MAX, SESSION_NAME_SIZE_MAX);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransAuthGetNameByChanId(TRANS_TEST_CHANNEL_ID, pkgName, sessionName,
                                   PKG_NAME_SIZE_MAX, SESSION_NAME_SIZE_MAX);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransAuthGetNameByChanIdTest002
 * @tc.desc: TransAuthGetNameByChanId with existing channel returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetNameByChanIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = TRANS_TEST_CHANNEL_ID;
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    char pkgName[PKG_NAME_SIZE_MAX] = {0};
    char sessionName[SESSION_NAME_SIZE_MAX] = {0};
    ret = TransAuthGetNameByChanId(TRANS_TEST_CHANNEL_ID, pkgName, sessionName,
                                   PKG_NAME_SIZE_MAX, SESSION_NAME_SIZE_MAX);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransPostAuthChannelMsgTest002
 * @tc.desc: TransPostAuthChannelMsg with valid appInfo and AUTH_CHANNEL_REQ returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransPostAuthChannelMsgTest002, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    ret = TransPostAuthChannelMsg(appInfo, TRANS_TEST_AUTH_ID, AUTH_CHANNEL_REQ);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransSendAuthMsgTest003
 * @tc.desc: TransSendAuthMsg with valid data on existing channel returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransSendAuthMsgTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = TRANS_TEST_CHANNEL_ID;
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransSendAuthMsg(TRANS_TEST_CHANNEL_ID, TEST_AUTH_DATA, strlen(TEST_AUTH_DATA));
    EXPECT_NE(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetConnOptionByChanIdTest002
 * @tc.desc: TransAuthGetConnOptionByChanId without session server and with isClient=false returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetConnOptionByChanIdTest002, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ConnectOption *connOpt = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connOpt != nullptr);
    ret = TransAuthGetConnOptionByChanId(TRANS_TEST_CHANNEL_ID, connOpt);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = TRANS_TEST_CHANNEL_ID;
    info->authId = TRANS_TEST_AUTH_ID;
    info->isClient = false;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthGetConnOptionByChanId(TRANS_TEST_CHANNEL_ID, connOpt);
    EXPECT_NE(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(connOpt);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetConnOptionByChanIdTest003
 * @tc.desc: TransAuthGetConnOptionByChanId with isClient=true returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetConnOptionByChanIdTest003, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ConnectOption *connOpt = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connOpt != nullptr);
    ret = TransCreateSessionServer(g_pkgName, g_sessionName, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = TRANS_TEST_CHANNEL_ID;
    info->authId = TRANS_TEST_AUTH_ID;
    info->isClient = true;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthGetConnOptionByChanId(TRANS_TEST_CHANNEL_ID, connOpt);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(connOpt);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetAppInfoByChanIdTest002
 * @tc.desc: TransAuthGetAppInfoByChanId with different type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetAppInfoByChanIdTest002, TestSize.Level1)
{
    int32_t ret = TransAuthGetAppInfoByChanId(TRANS_TEST_CHANNEL_ID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);

    AppInfo appInfo;
    ret = TransAuthGetAppInfoByChanId(TRANS_TEST_CHANNEL_ID, &appInfo);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);

    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: TransAuthGetAppInfoByChanIdTest003
 * @tc.desc: TransAuthGetAppInfoByChanId with existing channel returns appInfo successfully
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetAppInfoByChanIdTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, isClient);
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = TRANS_TEST_CHANNEL_ID;
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TransAuthGetAppInfoByChanId(TRANS_TEST_CHANNEL_ID, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}


/*
 * @tc.name: TransNotifyAuthDataSuccessTest001
 * @tc.desc: TransNotifyAuthDataSuccess with null and invalid connOpt returns not SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransNotifyAuthDataSuccessTest001, TestSize.Level1)
{
    int32_t ret = TransNotifyAuthDataSuccess(TRANS_TEST_CHANNEL_ID, nullptr);
    EXPECT_NE(ret, SOFTBUS_OK);
    ConnectOption *connOpt = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connOpt != nullptr);
    connOpt->type = CONNECT_TYPE_MAX;
    ret = TransNotifyAuthDataSuccess(TRANS_TEST_CHANNEL_ID, connOpt);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: TransNotifyAuthDataSuccessTest002
 * @tc.desc: TransNotifyAuthDataSuccess with valid TCP connOpt returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransNotifyAuthDataSuccessTest002, TestSize.Level1)
{
    ConnectOption *connOpt = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connOpt != nullptr);
    connOpt->socketOption.protocol = LNN_PROTOCOL_IP;
    connOpt->type = CONNECT_TCP;
    errno_t res = strncpy_s(connOpt->socketOption.addr, sizeof(connOpt->socketOption.addr),
        TEST_CONN_IP, strlen(TEST_CONN_IP));
    ASSERT_EQ(res, EOK);
    int32_t ret = TransNotifyAuthDataSuccess(TRANS_TEST_CHANNEL_ID, connOpt);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(connOpt);
}

/*
 * @tc.name: UpdateChannelInfoTest001
 * @tc.desc: UpdateChannelInfo with valid authId returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, UpdateChannelInfoTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = UpdateChannelInfo(TRANS_TEST_AUTH_ID, info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: UpdateChannelInfoTest002
 * @tc.desc: UpdateChannelInfo with invalid authId returns SOFTBUS_TRANS_NODE_NOT_FOUND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, UpdateChannelInfoTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = UpdateChannelInfo(-1, info);
    ASSERT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetPeerUdidByChanIdTest001
 * @tc.desc: TransAuthGetPeerUdidByChanId with null and invalid params returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetPeerUdidByChanIdTest001, TestSize.Level1)
{
    int32_t ret = TransAuthGetPeerUdidByChanId(TRANS_TEST_CHANNEL_ID, nullptr, DEVICE_ID_SIZE_MAX);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransAuthGetPeerUdidByChanId(TRANS_TEST_CHANNEL_ID, nullptr, DEVICE_ID_SIZE_MAX - 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransAuthGetPeerUdidByChanIdTest002
 * @tc.desc: TransAuthGetPeerUdidByChanId with valid channelId returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetPeerUdidByChanIdTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    char peerUdid[DEVICE_ID_SIZE_MAX] = {0};
    ret = TransAuthGetPeerUdidByChanId(channelId, peerUdid, DEVICE_ID_SIZE_MAX);
    ASSERT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetPeerUdidByChanIdTest003
 * @tc.desc: TransAuthGetPeerUdidByChanId with invalid channelId returns SOFTBUS_TRANS_NODE_NOT_FOUND
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, TransAuthGetPeerUdidByChanIdTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    char peerUdid[DEVICE_ID_SIZE_MAX] = {0};
    ret = TransAuthGetPeerUdidByChanId(-1, peerUdid, DEVICE_ID_SIZE_MAX);
    ASSERT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: LnnSvrJoinCallbackTest001
 * @tc.desc: LnnSvrJoinCallback with CONNECTION_ADDR_SESSION and SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, LnnSvrJoinCallbackTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ConnectionAddr connAddr;
    (void)memset_s(&connAddr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    connAddr.type = CONNECTION_ADDR_SESSION;
    connAddr.info.session.channelId = info->appInfo.myData.channelId;
    LnnSvrJoinCallback(&connAddr, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: LnnSvrJoinCallbackTest002
 * @tc.desc: LnnSvrJoinCallback with SOFTBUS_MALLOC_ERR
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, LnnSvrJoinCallbackTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo *info = CreateAuthChannelInfo(g_sessionName, true);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ConnectionAddr connAddr;
    (void)memset_s(&connAddr, sizeof(ConnectionAddr), 0, sizeof(ConnectionAddr));
    connAddr.type = CONNECTION_ADDR_SESSION;
    connAddr.info.session.channelId = info->appInfo.myData.channelId;
    LnnSvrJoinCallback(&connAddr, SOFTBUS_MALLOC_ERR);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: AdaptLnnServerJoinExtTest001
 * @tc.desc: Transmission auth manager adapt lnn server joinext with different parameters.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelTest, AdaptLnnServerJoinExtTest001, TestSize.Level1)
{
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, LnnServerJoinExt).WillRepeatedly(Return(SOFTBUS_OK));

    int32_t ret = AdaptLnnServerJoinExt(TRANS_TEST_CHANNEL_ID);
    ASSERT_EQ(ret, SOFTBUS_OK);
}

} // namespace OHOS
