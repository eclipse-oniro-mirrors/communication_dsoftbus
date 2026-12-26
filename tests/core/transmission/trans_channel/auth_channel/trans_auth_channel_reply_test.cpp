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

const char *TEST_PKG_NAME = "dms";
const char *TEST_SESSION_KEY = "www.test.com";
const char *TEST_DMS_SESSION_NAME = "ohos.distributedschedule.dms.test";
const char *TEST_AUTH_SESSION_NAME = "com.test.devicegroupmanage";
const char *TEST_DEVICE_ID = "ABCDEF00ABCDEF00ABCDEF00";
const char *TEST_GROUP_ID = "TEST_GROUP_ID";
const char *TEST_ERR_MSG = "error";
static IServerChannelCallBack *callback = nullptr;
static constexpr char TEST_SHARE_SESSION[] = "IShareEcologyAuthSession";
class TransAuthChannelReplyTest : public testing::Test {
public:
    TransAuthChannelReplyTest(void)
    {}
    ~TransAuthChannelReplyTest(void)
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void TransAuthChannelReplyTest::SetUpTestCase(void)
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
constexpr int32_t WAIT_ASYNC_TASK_FINISH_MS = 500;

void TransAuthChannelReplyTest::TearDownTestCase(void)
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

    if (strcpy_s(appInfo->sessionKey, sizeof(appInfo->sessionKey), TEST_SESSION_KEY) != EOK ||
        strcpy_s(appInfo->myData.addr, sizeof(appInfo->myData.addr), TEST_CONN_IP) != EOK ||
        strcpy_s(appInfo->peerData.addr, sizeof(appInfo->peerData.addr), TEST_CONN_IP) != EOK ||
        strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), TEST_DMS_SESSION_NAME) != EOK ||
        strcpy_s(appInfo->peerData.sessionName, sizeof(appInfo->peerData.sessionName), TEST_DMS_SESSION_NAME) != EOK ||
        strcpy_s(appInfo->myData.pkgName, sizeof(appInfo->myData.pkgName), TEST_PKG_NAME) != EOK ||
        strcpy_s(appInfo->peerData.pkgName, sizeof(appInfo->peerData.pkgName), TEST_PKG_NAME) != EOK ||
        strcpy_s(appInfo->groupId, sizeof(appInfo->groupId), TEST_GROUP_ID) != EOK ||
        strcpy_s(appInfo->myData.deviceId, sizeof(appInfo->myData.deviceId), TEST_DEVICE_ID) != EOK) {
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
    ret = TransCreateSessionServer(TEST_PKG_NAME, TEST_DMS_SESSION_NAME, TRANS_TEST_INVALID_UID,
        TRANS_TEST_INVALID_PID);
    if (ret != SOFTBUS_OK) {
        return ret;
    }
    return ret;
}

/*
 * @tc.name: OnRecvAuthChannelRequestTest001
 * @tc.desc: OnRecvAuthChannelRequest with null data pointer does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelRequestTest001, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    int32_t ret = TestGenerateAppInfo(appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthChannelMsgPack(msg, appInfo);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    char *data = cJSON_PrintUnformatted(msg);
    ASSERT_EQ(data, nullptr);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, nullptr, 0);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    SoftBusFree(appInfo);
    cJSON_free(data);
    cJSON_Delete(msg);
}

/*
 * @tc.name: OnRecvAuthChannelRequestTest002
 * @tc.desc: OnRecvAuthChannelRequest without session server initialization.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelRequestTest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    char cJsonStr[ERR_MSG_MAX_LEN] = {0};
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, nullptr, ERR_MSG_MAX_LEN);
    ret = TransAuthChannelErrorPack(SOFTBUS_INVALID_PARAM, TEST_ERR_MSG, cJsonStr, ERR_MSG_MAX_LEN);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, cJsonStr, strlen(cJsonStr));
    cJSON_Delete(msg);
    msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    ret = TransAuthChannelMsgPack(msg, appInfo);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    char *data = cJSON_PrintUnformatted(msg);
    ASSERT_EQ(data, nullptr);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    errno_t res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), TEST_AUTH_SESSION_NAME);
    EXPECT_EQ(res, EOK);
    cJSON_Delete(msg);
    cJSON_free(data);
    msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    ret = TransAuthChannelMsgPack(msg, appInfo);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    data = cJSON_PrintUnformatted(msg);
    ASSERT_EQ(data, nullptr);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    SoftBusFree(appInfo);
    cJSON_free(data);
    cJSON_Delete(msg);
}

/*
 * @tc.name: OnRecvAuthChannelRequestTest003
 * @tc.desc: OnRecvAuthChannelRequest with session server and existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelRequestTest003, TestSize.Level1)
{
    int32_t ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    ret = TransCreateSessionServer(TEST_PKG_NAME, TEST_AUTH_SESSION_NAME, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    cJSON *msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), TEST_AUTH_SESSION_NAME);
    ASSERT_EQ(ret, EOK);
    ret = TransAuthChannelMsgPack(msg, appInfo);
    EXPECT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    char *data = cJSON_PrintUnformatted(msg);
    ASSERT_EQ(data, nullptr);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_AUTH_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID + 1;
    info->appInfo.myData.channelId++;
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    DelAuthChannelInfoByChanId(channelId);
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, data, 0);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    cJSON_free(data);
    cJSON_Delete(msg);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest001
 * @tc.desc: OnRecvAuthChannelReply with null data, error JSON, and existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted).WillRepeatedly(Return(nullptr));
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, nullptr, DEVICE_ID_SIZE_MAX);
    cJSON *msg = cJSON_CreateObject();
    EXPECT_TRUE(msg != nullptr);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    char cJsonStr[ERR_MSG_MAX_LEN] = {0};
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, nullptr, ERR_MSG_MAX_LEN);
    ret = TransAuthChannelErrorPack(SOFTBUS_INVALID_PARAM, TEST_ERR_MSG, cJsonStr, ERR_MSG_MAX_LEN);
    ASSERT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, cJsonStr, strlen(cJsonStr));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, cJsonStr, strlen(cJsonStr));
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, cJsonStr, strlen(cJsonStr));
    ret = TransAuthChannelMsgPack(msg, appInfo);
    ASSERT_EQ(ret, SOFTBUS_CREATE_JSON_ERR);
    char *data = cJSON_PrintUnformatted(msg);
    ASSERT_EQ(data, nullptr);
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, data, 0);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    SoftBusFree(appInfo);
    cJSON_free(data);
    cJSON_Delete(msg);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransCloseAuthChannelTest001
 * @tc.desc: TransCloseAuthChannel with existing channel closes and removes channel info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransCloseAuthChannelTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_NE(ret, SOFTBUS_INVALID_PARAM);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_EQ(ret, TRANS_TEST_AUTH_ID);
    ret = TransCloseAuthChannel(channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetChannelInfoTest001
 * @tc.desc: TransAuthGetChannelInfo with two channels verifies add/get/delete lifecycle
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthGetChannelInfoTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_NE(ret, SOFTBUS_INVALID_PARAM);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    int32_t channelId = info->appInfo.myData.channelId;
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo *newInfo = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(newInfo != nullptr);
    int32_t newChannelId = newInfo->appInfo.myData.channelId;
    newInfo->authId = TRANS_TEST_AUTH_ID + 1;
    ret = AddAuthChannelInfo(newInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = GetAuthIdByChannelId(channelId);
    EXPECT_EQ(ret, TRANS_TEST_AUTH_ID);
    ret = GetAuthIdByChannelId(newChannelId);
    EXPECT_EQ(ret, TRANS_TEST_AUTH_ID + 1);
    AuthChannelInfo *destInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(destInfo != nullptr);
    ret = GetChannelInfoByAuthId(TRANS_TEST_AUTH_ID, destInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = memcmp(info, destInfo, sizeof(AuthChannelInfo));
    EXPECT_EQ(ret, EOK);
    (void)memset_s(destInfo, sizeof(AuthChannelInfo), 0, sizeof(AuthChannelInfo));
    ret = GetChannelInfoByAuthId(TRANS_TEST_AUTH_ID + 1, destInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = memcmp(newInfo, destInfo, sizeof(AuthChannelInfo));
    EXPECT_EQ(ret, 0);

    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    ret = GetAuthIdByChannelId(channelId);
    EXPECT_NE(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID + 1);
    ret = GetAuthIdByChannelId(newChannelId);
    EXPECT_NE(ret, SOFTBUS_OK);

    SoftBusFree(destInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelTest003
 * @tc.desc: TransOpenAuthMsgChannel with null isClient returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransOpenAuthMsgChannelTest003, TestSize.Level1)
{
    int32_t channelId = 0;
    ConnectOption connInfo = {
        .type = CONNECT_TCP,
        .socketOption = {
            .addr = {0},
            .port = TEST_AUTH_PORT,
            .moduleId = MODULE_MESSAGE_SERVICE,
            .protocol = LNN_PROTOCOL_IP
        }
    };
    int32_t ret = strcpy_s(connInfo.socketOption.addr, sizeof(connInfo.socketOption.addr), TEST_CONN_IP);
    ASSERT_EQ(ret, EOK);

    ret = TransSessionMgrInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthInit(callback);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCreateSessionServer(TEST_PKG_NAME, TEST_DMS_SESSION_NAME, TRANS_TEST_UID, TRANS_TEST_PID);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransOpenAuthMsgChannel(TEST_DMS_SESSION_NAME, &connInfo, &channelId, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: GetAuthChannelLockTest001
 * @tc.desc: GetAuthChannelLock without init returns SOFTBUS_NO_INIT
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, GetAuthChannelLockTest001, TestSize.Level1)
{
    int32_t ret = GetAuthChannelLock();
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    EXPECT_NO_FATAL_FAILURE(ReleaseAuthChannelLock());
    ret = GetAuthChannelLock();
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
}

/*
 * @tc.name: TransAuthFillDataConfigTest001
 * @tc.desc: TransAuthFillDataConfig with null and valid appInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthFillDataConfigTest001, TestSize.Level1)
{
    int32_t ret = TransAuthFillDataConfig(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    ret = TransAuthFillDataConfig(appInfo);
    EXPECT_NE(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransAuthFillDataConfigTest002
 * @tc.desc: TransAuthFillDataConfig with BUSINESS_TYPE_FILE returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthFillDataConfigTest002, TestSize.Level1)
{
    AppInfo appInfo = {
        .peerData.dataConfig = 4096,
        .businessType = BUSINESS_TYPE_FILE
    };
    int32_t ret = TransAuthFillDataConfig(&appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransAuthCloseChannelTest001
 * @tc.desc: TransAuthCloseChannel with different lane types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthCloseChannelTest001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransAuthCloseChannel(745321, LANE_HML_RAW, true));
    EXPECT_NO_FATAL_FAILURE(TransAuthCloseChannel(134526, LANE_HML_RAW, false));
    EXPECT_NO_FATAL_FAILURE(TransAuthCloseChannel(341255, LANE_USB, true));
    EXPECT_NO_FATAL_FAILURE(TransAuthCloseChannel(418863, LANE_SLE, true));
    if (g_authChannelList != nullptr) {
        DestroySoftBusList(g_authChannelList);
        g_authChannelList = nullptr;
    }
}

/*
 * @tc.name: TransHandleErrorAndCloseChannelTest001
 * @tc.desc: TransHandleErrorAndCloseChannel with event extra does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransHandleErrorAndCloseChannelTest001, TestSize.Level1)
{
    TransEventExtra eventExtra = {
        .connectionId = 12345,
        .businessType = 1,
        .socketName = "test_socket_name"
    };
    EXPECT_NO_FATAL_FAILURE(TransHandleErrorAndCloseChannel(&eventExtra, 123, LANE_P2P, false, SOFTBUS_OK));
    if (g_authChannelList != nullptr) {
        DestroySoftBusList(g_authChannelList);
        g_authChannelList = nullptr;
    }
}

/*
 * @tc.name: GetAuthChannelLockTest002
 * @tc.desc: GetAuthChannelLock with initialized list returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, GetAuthChannelLockTest002, TestSize.Level1)
{
    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_NE(g_authChannelList, nullptr);

    int32_t ret = GetAuthChannelLock();
    EXPECT_EQ(ret, SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(ReleaseAuthChannelLock());

    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: TransAuthProcessDataConfigTest001
 * @tc.desc: TransAuthProcessDataConfig with null and BUSINESS_TYPE_FILE returns appropriate result
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthProcessDataConfigTest001, TestSize.Level1)
{
    int32_t ret = TransAuthProcessDataConfig(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->businessType = BUSINESS_TYPE_FILE;
    ret = TransAuthProcessDataConfig(appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransAuthProcessDataConfigTest003
 * @tc.desc: TransAuthProcessDataConfig with BUSINESS_TYPE_MESSAGE and dataConfig=1 returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthProcessDataConfigTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->businessType = BUSINESS_TYPE_MESSAGE;
    appInfo->peerData.dataConfig = 1;
    int32_t ret = TransAuthProcessDataConfig(appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransAuthProcessDataConfigTest004
 * @tc.desc: TransAuthProcessDataConfig with BUSINESS_TYPE_MESSAGE and dataConfig=0 returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthProcessDataConfigTest004, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    appInfo->businessType = BUSINESS_TYPE_MESSAGE;
    appInfo->peerData.dataConfig = 0;
    int32_t ret = TransAuthProcessDataConfig(appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}


/*
 * @tc.name: TransFillAuthChannelInfoTest001
 * @tc.desc: TransFillAuthChannelInfo with null and valid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransFillAuthChannelInfoTest001, TestSize.Level1)
{
    int32_t ret = TransFillAuthChannelInfo(nullptr, nullptr, nullptr, true);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    AuthChannelInfo *channel = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(channel != nullptr);
    LaneConnInfo *connInfo = reinterpret_cast<LaneConnInfo *>(SoftBusCalloc(sizeof(LaneConnInfo)));
    ASSERT_TRUE(connInfo != nullptr);
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    ret = TransFillAuthChannelInfo(channel, connInfo, &channelId, true);
    EXPECT_NE(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(channel);
    SoftBusFree(connInfo);
}

/*
 * @tc.name: TransOpenAuthMsgChannelWithParaTest001
 * @tc.desc: TransOpenAuthMsgChannelWithPara with null params returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransOpenAuthMsgChannelWithParaTest001, TestSize.Level1)
{
    int32_t ret = TransOpenAuthMsgChannelWithPara(nullptr, nullptr, nullptr, true);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    int32_t channelId = 0;
    ret = TransOpenAuthMsgChannelWithPara(nullptr, nullptr, &channelId, true);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: CheckIsWifiAuthChannelTest003
 * @tc.desc: CheckIsWifiAuthChannel with null connInfo and uninit returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckIsWifiAuthChannelTest003, TestSize.Level1)
{
    int32_t ret = CheckIsWifiAuthChannel(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ConnectOption *connInfo = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connInfo != nullptr);
    connInfo->socketOption.moduleId = AUTH;
    ret = CheckIsWifiAuthChannel(connInfo);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    SoftBusFree(connInfo);
}


/*
 * @tc.name: FillAndReportEventTest001
 * @tc.desc: FillAndReportEventStart and FillAndReportEventEnd lifecycle does not crash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, FillAndReportEventTest001, TestSize.Level1)
{
    TransEventExtra extra;
    (void)memset_s(&extra, sizeof(TransEventExtra), 0, sizeof(TransEventExtra));
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    EXPECT_NO_FATAL_FAILURE(FillAndReportEventStart(TEST_DMS_SESSION_NAME, &channelId, 1, &extra, nullptr));
    EXPECT_NO_FATAL_FAILURE(FillAndReportEventEnd(1, &extra));
}

/*
 * @tc.name: CheckForAuthWithParamTest001
 * @tc.desc: CheckForAuthWithParam without init returns false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckForAuthWithParamTest001, TestSize.Level1)
{
    LaneConnInfo connInfo;
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    bool flag = CheckForAuthWithParam(TEST_DMS_SESSION_NAME, &connInfo, &channelId);
    EXPECT_NE(flag, true);
}

/*
 * @tc.name: CheckForAuthWithParamTest002
 * @tc.desc: CheckForAuthWithParam with LANE_HML_RAW returns true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckForAuthWithParamTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    LaneConnInfo connInfo;
    connInfo.type = LANE_HML_RAW;
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    bool flag = CheckForAuthWithParam(TEST_DMS_SESSION_NAME, &connInfo, &channelId);
    EXPECT_EQ(flag, true);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: CheckForAuthWithParamTest003
 * @tc.desc: CheckForAuthWithParam with LANE_HML returns false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckForAuthWithParamTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    LaneConnInfo connInfo;
    connInfo.type = LANE_HML;
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    bool flag = CheckForAuthWithParam(TEST_DMS_SESSION_NAME, &connInfo, &channelId);
    EXPECT_EQ(flag, false);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}


/*
 * @tc.name: TransOpenAuthMsgChannelWithParaTest002
 * @tc.desc: TransOpenAuthMsgChannelWithPara with raw wifi direct lane connection info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransOpenAuthMsgChannelWithParaTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    LaneConnInfo laneInfo;
    laneInfo.type = LANE_HML_RAW;
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    ret = TransOpenAuthMsgChannelWithPara(TEST_DMS_SESSION_NAME, &laneInfo, &channelId, true);
    EXPECT_EQ(ret, SOFTBUS_TRANS_OPEN_AUTH_CHANNEL_FAILED);

    (void)memcpy_s(laneInfo.connInfo.rawWifiDirect.localIp, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);
    (void)memcpy_s(laneInfo.connInfo.rawWifiDirect.peerIp, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);

    laneInfo.connInfo.rawWifiDirect.port = 10; // test value
    ret = TransOpenAuthMsgChannelWithPara(TEST_DMS_SESSION_NAME, &laneInfo, &channelId, true);
    EXPECT_NE(ret, SOFTBUS_OK);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetConnIdByChanIdTest001
 * @tc.desc: TransAuthGetConnIdByChanId with non-existent and existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthGetConnIdByChanIdTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    int32_t connId = 1;
    ret = TransAuthGetConnIdByChanId(channelId, &connId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111; // test value
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);

    channelId = 1111; // test value
    ret = TransAuthGetConnIdByChanId(channelId, &connId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByChanId(channelId);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetConnIdByChanIdTest002
 * @tc.desc: TransAuthGetConnIdByChanId with direct list manipulation returns correct connId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthGetConnIdByChanIdTest002, TestSize.Level1)
{
    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);
    int32_t connId = 0;

    int32_t ret = TransAuthGetConnIdByChanId(TRANS_TEST_CHANNEL_ID, &connId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *authChannelInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(authChannelInfo != nullptr);
    authChannelInfo->appInfo.myData.channelId = 1;
    authChannelInfo->authId = TRANS_TEST_AUTH_ID;
    ListAdd(&g_authChannelList->list, &authChannelInfo->node);
    ret = TransAuthGetConnIdByChanId(1, &connId);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(connId, TRANS_TEST_AUTH_ID);

    ret = TransAuthGetConnIdByChanId(2, &connId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    ListDelete(&authChannelInfo->node);
    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: CheckIsWifiAuthChannelTest001
 * @tc.desc: CheckIsWifiAuthChannel with matching port and addr returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckIsWifiAuthChannelTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ConnectOption *connInfo = reinterpret_cast<ConnectOption *>(SoftBusCalloc(sizeof(ConnectOption)));
    ASSERT_TRUE(connInfo != nullptr);
    connInfo->socketOption.moduleId = AUTH;
    connInfo->socketOption.port = 1010; // test value

    ret = CheckIsWifiAuthChannel(connInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->connOpt.socketOption.port = 1010; // test value
    (void)memcpy_s(info->connOpt.socketOption.addr, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);
    (void)memcpy_s(connInfo->socketOption.addr, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);
    info->appInfo.myData.channelId = 1111; // test value
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = CheckIsWifiAuthChannel(connInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DelAuthChannelInfoByChanId(info->appInfo.myData.channelId);
    SoftBusFree(connInfo);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: CheckIsWifiAuthChannelTest002
 * @tc.desc: CheckIsWifiAuthChannel with direct list manipulation verifies match and mismatch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, CheckIsWifiAuthChannelTest002, TestSize.Level1)
{
    ConnectOption connOption = {
        .socketOption.moduleId = AUTH,
        .socketOption.port = TEST_AUTH_PORT
    };
    (void)strcpy_s(connOption.socketOption.addr, IP_LEN, "11:22:33:55:66");
    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);
    int32_t ret = CheckIsWifiAuthChannel(&connOption);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *authChannelInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(authChannelInfo != nullptr);
    authChannelInfo->connOpt.socketOption.port = TEST_AUTH_PORT;
    (void)strcpy_s(authChannelInfo->connOpt.socketOption.addr, IP_LEN, "11:22:33:55:66");
    ListAdd(&g_authChannelList->list, &authChannelInfo->node);
    ret = CheckIsWifiAuthChannel(&connOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    connOption.socketOption.port = 2;
    ret = CheckIsWifiAuthChannel(&connOption);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    ListDelete(&authChannelInfo->node);
    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: TransSetAuthChannelReplyCntTest002
 * @tc.desc: TransSetAuthChannelReplyCnt with non-existent and existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransSetAuthChannelReplyCntTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    ret = TransSetAuthChannelReplyCnt(channelId);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111; // test value
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = TransSetAuthChannelReplyCnt(info->appInfo.myData.channelId);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DelAuthChannelInfoByChanId(info->appInfo.myData.channelId);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransSetAuthChannelReplyCntTest003
 * @tc.desc: TransSetAuthChannelReplyCnt with direct list manipulation
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransSetAuthChannelReplyCntTest003, TestSize.Level1)
{
    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);

    int32_t ret = TransSetAuthChannelReplyCnt(TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *authChannelInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(authChannelInfo != nullptr);
    authChannelInfo->appInfo.myData.channelId = 1;
    ListAdd(&g_authChannelList->list, &authChannelInfo->node);
    ret = TransSetAuthChannelReplyCnt(1);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = TransSetAuthChannelReplyCnt(2);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    ListDelete(&authChannelInfo->node);
    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

/*
 * @tc.name: TransCheckAuthChannelOpenStatusTest001
 * @tc.desc: TransCheckAuthChannelOpenStatus with non-existent and existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransCheckAuthChannelOpenStatusTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    int32_t curCount = 1;
    ret = TransCheckAuthChannelOpenStatus(channelId, &curCount);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111; // test value
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = TransCheckAuthChannelOpenStatus(info->appInfo.myData.channelId, &curCount);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DelAuthChannelInfoByChanId(info->appInfo.myData.channelId);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}


/*
 * @tc.name: TransAsyncAuthChannelTaskTest002
 * @tc.desc: TransAsyncAuthChannelTask with waitOpenReplyCnt equals CHANNEL_OPEN_SUCCESS
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAsyncAuthChannelTaskTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111;
    info->appInfo.waitOpenReplyCnt = CHANNEL_OPEN_SUCCESS;
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransAsyncAuthChannelTask(info->appInfo.myData.channelId);
    std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_ASYNC_TASK_FINISH_MS));
    DelAuthChannelInfoByChanId(info->appInfo.myData.channelId);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAsyncAuthChannelTaskTest003
 * @tc.desc: TransAsyncAuthChannelTask with waitOpenReplyCnt equals 0
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAsyncAuthChannelTaskTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111;
    info->appInfo.waitOpenReplyCnt = 0;
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    TransAsyncAuthChannelTask(info->appInfo.myData.channelId);
    std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_ASYNC_TASK_FINISH_MS));
    // 先移除 looper 中残留的延迟打开检查任务，避免 teardown 销毁 looper 时异步任务并发访问已释放的列表
    TransCheckChannelOpenRemoveFromLooper(info->appInfo.myData.channelId);
    DelAuthChannelInfoByChanId(info->appInfo.myData.channelId);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAsyncAuthChannelTaskTest004
 * @tc.desc: TransAsyncAuthChannelTask timeout deletes channel when waitOpenReplyCnt reaches LOOPER_REPLY_CNT_MAX
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAsyncAuthChannelTaskTest004, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(info != nullptr);
    info->appInfo.myData.channelId = 1111;
    info->authId = TRANS_TEST_AUTH_ID;
    info->appInfo.waitOpenReplyCnt = LOOPER_REPLY_CNT_MAX;
    ret = AddAuthChannelInfo(info);
    EXPECT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    TransAsyncAuthChannelTask(channelId);
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransGetLocalDeviceIdTest001
 * @tc.desc: TransGetLocalDeviceId with null params returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransGetLocalDeviceIdTest001, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TransGetLocalDeviceId(nullptr, appInfo);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetLocalDeviceId(TEST_SHARE_SESSION, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransGetLocalDeviceIdTest002
 * @tc.desc: TransGetLocalDeviceId with TEST_SHARE_SESSION and authSessionName returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransGetLocalDeviceIdTest002, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TransGetLocalDeviceId(TEST_SHARE_SESSION, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ret = TransGetLocalDeviceId(TEST_AUTH_SESSION_NAME, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransGetLocalConfigTest001
 * @tc.desc: TransGetLocalConfig with UDP channel type and MESSAGE business type returns SOFTBUS_INVALID_PARAM
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransGetLocalConfigTest001, TestSize.Level1)
{
    uint32_t len = 0;
    int32_t ret = TransGetLocalConfig(CHANNEL_TYPE_UDP, BUSINESS_TYPE_MESSAGE, &len);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransAuthGetRoleByAuthIdTest001
 * @tc.desc: TransAuthGetRoleByAuthId returns server role for existing channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthGetRoleByAuthIdTest001, TestSize.Level1)
{
    AuthChannelInfo *authChannelInfo = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    ASSERT_TRUE(authChannelInfo != nullptr);
    authChannelInfo->authId = TRANS_TEST_AUTH_ID;
    authChannelInfo->isClient = false;

    if (g_authChannelList == nullptr) {
        g_authChannelList = CreateSoftBusList();
    }
    ASSERT_TRUE(g_authChannelList != nullptr);

    ListAdd(&g_authChannelList->list, &authChannelInfo->node);

    bool isClient = true;
    int32_t ret = TransAuthGetRoleByAuthId(TRANS_TEST_AUTH_ID, &isClient);
    EXPECT_FALSE(isClient);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ListDelete(&authChannelInfo->node);
    DestroySoftBusList(g_authChannelList);
    g_authChannelList = nullptr;
}

static AuthChannelInfo *BuildAuthChannelInfoForOpenResult(int32_t channelId, const char *sessionName)
{
    AuthChannelInfo *info = reinterpret_cast<AuthChannelInfo *>(SoftBusCalloc(sizeof(AuthChannelInfo)));
    if (info == nullptr) {
        return nullptr;
    }
    info->authId = TRANS_TEST_AUTH_ID;
    info->isClient = true;
    info->appInfo.myData.channelId = channelId;
    info->appInfo.myData.pid = TRANS_TEST_INVALID_PID;
    if (strcpy_s(info->appInfo.myData.sessionName, sizeof(info->appInfo.myData.sessionName), sessionName) != EOK ||
        strcpy_s(info->appInfo.myData.pkgName, sizeof(info->appInfo.myData.pkgName), TEST_PKG_NAME) != EOK) {
        SoftBusFree(info);
        return nullptr;
    }
    return info;
}

/*
 * @tc.name: TransDealAuthChannelOpenResultTest001
 * @tc.desc: TransDealAuthChannelOpenResult with channel not found returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransDealAuthChannelOpenResultTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransDealAuthChannelOpenResult(TRANS_TEST_CHANNEL_ID, SOFTBUS_OK, TRANS_TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransDealAuthChannelOpenResultTest002
 * @tc.desc: TransDealAuthChannelOpenResult with unregistered sessionName returns pid error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransDealAuthChannelOpenResultTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, "com.test.unregistered.session");
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransDealAuthChannelOpenResult(TRANS_TEST_CHANNEL_ID, SOFTBUS_OK, TRANS_TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_GET_PID_FAILED);

    DelAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransDealAuthChannelOpenResultTest003
 * @tc.desc: TransDealAuthChannelOpenResult with callingPid mismatch returns check pid error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransDealAuthChannelOpenResultTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, TEST_DMS_SESSION_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    int32_t callingPid = 100; // test value, different from session pid TRANS_TEST_INVALID_PID
    ret = TransDealAuthChannelOpenResult(TRANS_TEST_CHANNEL_ID, SOFTBUS_OK, callingPid);
    EXPECT_EQ(ret, SOFTBUS_TRANS_CHECK_PID_ERROR);

    DelAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransDealAuthChannelOpenResultTest004
 * @tc.desc: TransDealAuthChannelOpenResult with open failed closes and deletes the channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransDealAuthChannelOpenResultTest004, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    NiceMock<AuthChannelInterfaceMock> authMock;

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, TEST_DMS_SESSION_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransDealAuthChannelOpenResult(TRANS_TEST_CHANNEL_ID, SOFTBUS_ERR, TRANS_TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransDealAuthChannelOpenResultTest005
 * @tc.desc: TransDealAuthChannelOpenResult with open success but post reply msg failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransDealAuthChannelOpenResultTest005, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, TEST_DMS_SESSION_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransDealAuthChannelOpenResult(TRANS_TEST_CHANNEL_ID, SOFTBUS_OK, TRANS_TEST_PID);
    EXPECT_NE(ret, SOFTBUS_OK);

    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthDeathCallbackTest001
 * @tc.desc: TransAuthDeathCallback returns directly with null list or null pkgName
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthDeathCallbackTest001, TestSize.Level1)
{
    TransAuthDeinit();
    TransAuthDeathCallback(TEST_PKG_NAME, TRANS_TEST_PID);

    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    TransAuthDeathCallback(nullptr, TRANS_TEST_PID);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthDeathCallbackTest002
 * @tc.desc: TransAuthDeathCallback destroys channel matched by pkgName and pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthDeathCallbackTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, TEST_DMS_SESSION_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    TransAuthDeathCallback(TEST_PKG_NAME, TRANS_TEST_INVALID_PID);

    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthDeathCallbackTest003
 * @tc.desc: TransAuthDeathCallback keeps channel when pkgName or pid not matched
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthDeathCallbackTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, TEST_DMS_SESSION_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);

    TransAuthDeathCallback("com.test.other.pkg", TRANS_TEST_INVALID_PID);
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    TransAuthDeathCallback(TEST_PKG_NAME, TRANS_TEST_PID);
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DelAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthDestroyChannelListTest001
 * @tc.desc: TransAuthDestroyChannelList returns directly with empty list
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthDestroyChannelListTest001, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ListNode destroyList;
    ListInit(&destroyList);
    TransAuthDestroyChannelList(&destroyList);
    EXPECT_TRUE(IsListEmpty(&destroyList));

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

static constexpr char TEST_VALID_REPLY_MSG[] = "{\"DEVICE_ID\":\"peerDeviceId\",\"PKG_NAME\":\"dms\","
    "\"SRC_BUS_NAME\":\"ohos.distributedschedule.dms.test\","
    "\"DST_BUS_NAME\":\"ohos.distributedschedule.dms.test\",\"REQ_ID\":\"1\",\"MTU_SIZE\":100}";
static constexpr char TEST_PEER_ERR_MSG[] = "{\"ERR_CODE\":-12345}";
static constexpr char TEST_INVALID_JSON_MSG[] = "invalid auth channel msg";
static constexpr char TEST_INVALID_SESSION_MSG[] = "{\"DEVICE_ID\":\"peerDeviceId\",\"PKG_NAME\":\"dms\","
    "\"SRC_BUS_NAME\":\"com.test.invalid.session.name\","
    "\"DST_BUS_NAME\":\"com.test.invalid.session.name\",\"REQ_ID\":\"1\"}";

/*
 * @tc.name: TransPostAuthChannelMsgTest004
 * @tc.desc: TransPostAuthChannelMsg with print fail and post channel data fail returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransPostAuthChannelMsgTest004, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = TestGenerateAppInfo(appInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, GenerateRandomStr).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(authMock, cJSON_PrintUnformatted)
        .WillOnce(Return(nullptr))
        .WillRepeatedly(Invoke([](const cJSON *item) -> char * {
            (void)item;
            return strdup("{}");
        }));
    ret = TransPostAuthChannelMsg(appInfo, TRANS_TEST_AUTH_ID, AUTH_CHANNEL_REQ);
    EXPECT_EQ(ret, SOFTBUS_PARSE_JSON_ERR);
    ret = TransPostAuthChannelMsg(appInfo, TRANS_TEST_AUTH_ID, AUTH_CHANNEL_REQ);
    EXPECT_NE(ret, SOFTBUS_OK);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest002
 * @tc.desc: OnRecvAuthChannelReply with channel not found and unpack fail deletes channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(
        OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_VALID_REPLY_MSG, strlen(TEST_VALID_REPLY_MSG)));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_INVALID_JSON_MSG, strlen(TEST_INVALID_JSON_MSG));
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest003
 * @tc.desc: OnRecvAuthChannelReply with peer error message deletes channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_PEER_ERR_MSG, strlen(TEST_PEER_ERR_MSG));
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest004
 * @tc.desc: OnRecvAuthChannelReply with valid reply and accountInfo false notifies open success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest004, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(
        OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_VALID_REPLY_MSG, strlen(TEST_VALID_REPLY_MSG)));
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest005
 * @tc.desc: OnRecvAuthChannelReply with accountInfo true and LnnServerJoinExt success returns directly
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest005, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, LnnServerJoinExt).WillRepeatedly(Return(SOFTBUS_OK));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    info->accountInfo = true;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_VALID_REPLY_MSG, strlen(TEST_VALID_REPLY_MSG));
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelReplyTest006
 * @tc.desc: OnRecvAuthChannelReply with accountInfo true and LnnServerJoinExt fail notifies open success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelReplyTest006, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, LnnServerJoinExt).WillRepeatedly(Return(SOFTBUS_MALLOC_ERR));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    info->accountInfo = true;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(
        OnRecvAuthChannelReply(TRANS_TEST_AUTH_ID, TEST_VALID_REPLY_MSG, strlen(TEST_VALID_REPLY_MSG)));
    DelAuthChannelInfoByAuthId(TRANS_TEST_AUTH_ID);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelRequestTest004
 * @tc.desc: OnRecvAuthChannelRequest with invalid json unpack fail closes channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelRequestTest004, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, TEST_INVALID_JSON_MSG, strlen(TEST_INVALID_JSON_MSG));
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: OnRecvAuthChannelRequestTest005
 * @tc.desc: OnRecvAuthChannelRequest with invalid sessionName closes channel
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, OnRecvAuthChannelRequestTest005, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthChannelInterfaceMock authMock;
    EXPECT_CALL(authMock, AddNumberToJsonObject).WillRepeatedly(Return(false));
    EXPECT_CALL(authMock, AddStringToJsonObject).WillRepeatedly(Return(false));
    bool isClient = true;
    AuthChannelInfo *info = CreateAuthChannelInfo(TEST_DMS_SESSION_NAME, isClient);
    ASSERT_TRUE(info != nullptr);
    info->authId = TRANS_TEST_AUTH_ID;
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    int32_t channelId = info->appInfo.myData.channelId;
    OnRecvAuthChannelRequest(TRANS_TEST_AUTH_ID, TEST_INVALID_SESSION_MSG, strlen(TEST_INVALID_SESSION_MSG));
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(channelId, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransOpenAuthMsgChannelWithParaTest003
 * @tc.desc: TransOpenAuthMsgChannelWithPara with unregistered sessionName returns create chaninfo fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransOpenAuthMsgChannelWithParaTest003, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    LaneConnInfo laneInfo;
    (void)memset_s(&laneInfo, sizeof(LaneConnInfo), 0, sizeof(LaneConnInfo));
    laneInfo.type = LANE_HML_RAW;
    (void)memcpy_s(laneInfo.connInfo.rawWifiDirect.localIp, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);
    (void)memcpy_s(laneInfo.connInfo.rawWifiDirect.peerIp, IP_STR_MAX_LEN, "1.1.1.1", strlen("1.1.1.1") + 1);
    laneInfo.connInfo.rawWifiDirect.port = 10; // test value
    int32_t channelId = TRANS_TEST_CHANNEL_ID;
    ret = TransOpenAuthMsgChannelWithPara("com.test.no.such.session", &laneInfo, &channelId, true);
    EXPECT_EQ(ret, SOFTBUS_TRANS_AUTH_CREATE_CHANINFO_FAIL);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransGetLocalDeviceIdTest003
 * @tc.desc: TransGetLocalDeviceId with ishare session returns short udid hash
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransGetLocalDeviceIdTest003, TestSize.Level1)
{
    AppInfo *appInfo = reinterpret_cast<AppInfo *>(SoftBusCalloc(sizeof(AppInfo)));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, TEST_DEVICE_ID);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransGetLocalDeviceId(TEST_SHARE_SESSION, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(strlen(appInfo->myData.deviceId), static_cast<size_t>(UDID_HASH_SHORT_LEN));
    EXPECT_STRNE(appInfo->myData.deviceId, TEST_DEVICE_ID);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ret = TransGetLocalDeviceId(TEST_DMS_SESSION_NAME, appInfo);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_STREQ(appInfo->myData.deviceId, TEST_DEVICE_ID);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: TransCloseAuthChannelTest002
 * @tc.desc: TransCloseAuthChannel with ishare and dm sessionName cleans auth manager
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransCloseAuthChannelTest002, TestSize.Level1)
{
    int32_t ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = TransCloseAuthChannel(TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    AuthChannelInfo *info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, ISHARE_AUTH_SESSION);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCloseAuthChannel(TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    AuthChannelInfo checkInfo;
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    info = BuildAuthChannelInfoForOpenResult(TRANS_TEST_CHANNEL_ID, DM_PKG_NAME);
    ASSERT_TRUE(info != nullptr);
    ret = AddAuthChannelInfo(info);
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransCloseAuthChannel(TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = GetAuthChannelInfoByChanId(TRANS_TEST_CHANNEL_ID, &checkInfo);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);

    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransSetAuthChannelReplyCntTest004
 * @tc.desc: TransSetAuthChannelReplyCnt without init returns SOFTBUS_NO_INIT
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransSetAuthChannelReplyCntTest004, TestSize.Level1)
{
    TransAuthDeinit();
    int32_t ret = TransSetAuthChannelReplyCnt(TRANS_TEST_CHANNEL_ID);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
}

/*
 * @tc.name: TransCheckAuthChannelOpenStatusTest002
 * @tc.desc: TransCheckAuthChannelOpenStatus without init and TransAsyncAuthChannelTask check fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransCheckAuthChannelOpenStatusTest002, TestSize.Level1)
{
    TransAuthDeinit();
    int32_t curCount = 0;
    int32_t ret = TransCheckAuthChannelOpenStatus(TRANS_TEST_CHANNEL_ID, &curCount);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);
    EXPECT_NO_FATAL_FAILURE(TransAsyncAuthChannelTask(TRANS_TEST_CHANNEL_ID));

    ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(TransAsyncAuthChannelTask(TRANS_TEST_CHANNEL_ID));
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthGetRoleByAuthIdTest002
 * @tc.desc: TransAuthGetRoleByAuthId without init, null param and channel not found returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthGetRoleByAuthIdTest002, TestSize.Level1)
{
    TransAuthDeinit();
    bool isClient = false;
    int32_t ret = TransAuthGetRoleByAuthId(TRANS_TEST_AUTH_ID, &isClient);
    EXPECT_EQ(ret, SOFTBUS_NO_INIT);

    ret = InitAndCreateSessionServer();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = TransAuthGetRoleByAuthId(TRANS_TEST_AUTH_ID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransAuthGetRoleByAuthId(TRANS_TEST_AUTH_ID, &isClient);
    EXPECT_EQ(ret, SOFTBUS_TRANS_NODE_NOT_FOUND);
    TransSessionMgrDeinit();
    TransAuthDeinit();
}

/*
 * @tc.name: TransAuthDestroyChannelListTest002
 * @tc.desc: TransAuthDestroyChannelList with null destroyList returns directly
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransAuthChannelReplyTest, TransAuthDestroyChannelListTest002, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(TransAuthDestroyChannelList(nullptr));
}
} // namespace OHOS
