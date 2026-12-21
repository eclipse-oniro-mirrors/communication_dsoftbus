/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "softbus_adapter_mem.h"
#include "softbus_json_utils.h"
// This file needs to be placed after gtest.h (atomic), otherwise will compile error (stdatomic.h)
#include "softbus_message_open_channel.c"
#include "trans_auth_message.h"

using namespace testing::ext;
namespace OHOS {
#define SESSION_NAME_MAX_LEN 256
#define PKG_NAME_SIZE_MAX_LEN 65
#define TEST_SESSION_KEY "session key"

const char *g_sessionKey = "www.test.com";
const char *g_groupid = "TEST_GROUP_ID";
static const char *g_sessionName = "com.test.trans.auth.demo";
static const char *g_pkgName = "dms";
constexpr uint16_t fastTransDataSize = 64;

class SoftBusMessageOpenChannelTest : public testing::Test {
public:
    SoftBusMessageOpenChannelTest()
    {}
    ~SoftBusMessageOpenChannelTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void SoftBusMessageOpenChannelTest::SetUpTestCase(void)
{}

void SoftBusMessageOpenChannelTest::TearDownTestCase(void)
{}

char *TestGetMsgPack(ApiVersion apiVersion)
{
    cJSON *msg = cJSON_CreateObject();
    if (msg == nullptr) {
        cJSON_Delete(msg);
        return nullptr;
    }
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    if (appInfo == nullptr) {
        cJSON_Delete(msg);
        return nullptr;
    }
    appInfo->appType = APP_TYPE_NOT_CARE;
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->myData.channelId = 1;
    appInfo->myData.apiVersion = apiVersion;
    appInfo->peerData.apiVersion = apiVersion;
    (void)memcpy_s(appInfo->myData.sessionName, SESSION_NAME_MAX_LEN, g_sessionName, (strlen(g_sessionName)+1));
    (void)memcpy_s(appInfo->myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName)+1));
    if (TransAuthChannelMsgPack(msg, appInfo) != SOFTBUS_OK) {
        cJSON_Delete(msg);
        return nullptr;
    }
    if (!AddStringToJsonObject(msg, AUTH_STATE, g_sessionKey)) {
        cJSON_Delete(msg);
        return nullptr;
    }
    char *data = cJSON_PrintUnformatted(msg);
    cJSON_Delete(msg);

    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
    return data;
}

int32_t TestTransAuthChannelMsgPack(cJSON *msg, const AppInfo *appInfo)
{
    if (appInfo == nullptr || msg == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (!AddStringToJsonObject(msg, "DEVICE_ID", appInfo->myData.deviceId) ||
        !AddStringToJsonObject(msg, "PKG_NAME", appInfo->myData.pkgName) ||
        !AddStringToJsonObject(msg, "SRC_BUS_NAME", appInfo->myData.sessionName) ||
        !AddNumber16ToJsonObject(msg, "FIRST_DATA_SIZE", appInfo->fastTransDataSize) ||
        !AddStringToJsonObject(msg, "DST_BUS_NAME", appInfo->peerData.sessionName) ||
        !AddStringToJsonObject(msg, "FIRST_DATA", reinterpret_cast<const char *>(appInfo->fastTransData)) ||
        !AddNumberToJsonObject(msg, "MTU_SIZE", appInfo->myData.dataConfig)) {
        return SOFTBUS_PARSE_JSON_ERR;
    }
    return SOFTBUS_OK;
}

/*
 * @tc.name: PackError001
 * @tc.desc: PackError001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, PackError001, TestSize.Level1)
{
    int32_t errCode = SOFTBUS_INVALID_PARAM;
    char *msg = PackError(errCode, nullptr);
    EXPECT_EQ(nullptr, msg);

    errCode = CODE_OPEN_CHANNEL;
    msg = PackError(errCode, nullptr);
    EXPECT_EQ(nullptr, msg);

    const char *errDesc = "test";
    errCode = -1;
    msg = PackError(errCode, errDesc);
    EXPECT_NE(msg, nullptr);
}

/*
 * @tc.name: PackRequest001
 * @tc.desc: PackRequest001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, PackRequest001, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));

    char *msg = PackRequest(nullptr, 0);
    EXPECT_EQ(nullptr, msg);

    int32_t res = strcpy_s(appInfo->myData.pkgName, sizeof(appInfo->myData.pkgName), g_sessionName);
    EXPECT_EQ(EOK, res);
    res = strcpy_s(appInfo->myData.sessionName, sizeof(appInfo->myData.sessionName), g_sessionName);
    EXPECT_EQ(EOK, res);
    res = strcpy_s(appInfo->myData.authState, sizeof(appInfo->myData.authState), g_sessionName);
    EXPECT_EQ(EOK, res);

    msg = PackRequest(appInfo, 0);
    // return data
    EXPECT_NE(msg, nullptr);

    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
}

/*
 * @tc.name: UnpackRequest001
 * @tc.desc: UnpackRequest001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest001, TestSize.Level1)
{
    int32_t ret = UnpackRequest(nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    char *mag = TestGetMsgPack(API_V2);
    cJSON *json = cJSON_Parse(mag);
    EXPECT_NE(json, nullptr);
    ret = UnpackRequest(json, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ret = UnpackRequest(nullptr, appInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    int32_t res = strcpy_s(appInfo->groupId, sizeof(appInfo->groupId), g_groupid);
    EXPECT_EQ(EOK, res);
    ret = UnpackRequest(json, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    char *msg = TestGetMsgPack(API_V1);
    cJSON *json1 = cJSON_Parse(msg);
    EXPECT_NE(json1, nullptr);
    ret = UnpackRequest(json1, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
    cJSON_Delete(json);
    cJSON_Delete(json1);
}

/*
 * @tc.name: UnpackRequest002
 * @tc.desc: UnpackRequest001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest002, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    cJSON_AddStringToObject(msg, BUS_NAME, "BUS_NAME");
    cJSON_AddStringToObject(msg, GROUP_ID, "GROUP_ID");
    cJSON_AddStringToObject(msg, SESSION_KEY, "SESSION_KEY");
    cJSON_AddNumberToObject(msg, MTU_SIZE, 1000);
    cJSON_AddNumberToObject(msg, UID, 100);
    cJSON_AddNumberToObject(msg, PID, 200);
    cJSON_AddNumberToObject(msg, MY_HANDLE_ID, 1);
    cJSON_AddNumberToObject(msg, PEER_HANDLE_ID, 2);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(ret, SOFTBUS_PARSE_JSON_ERR);
    EXPECT_STREQ(appInfo->myData.sessionName, "BUS_NAME");
    EXPECT_STREQ(appInfo->groupId, "GROUP_ID");
    EXPECT_STREQ(appInfo->sessionKey, "");
    EXPECT_EQ(appInfo->peerData.dataConfig, 1000);
    EXPECT_EQ(appInfo->peerData.uid, 100);
    EXPECT_EQ(appInfo->peerData.pid, 200);
    EXPECT_EQ(appInfo->myHandleId, 2);
    EXPECT_EQ(appInfo->peerHandleId, 1);
    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}
/*
 * @tc.name: PackReply001
 * @tc.desc: PackReply001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, PackReply001, TestSize.Level1)
{
    char *msg = PackReply(nullptr);
    EXPECT_EQ(nullptr, msg);

    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo->myData.apiVersion = API_V1;
    appInfo->myData.uid = -1;
    appInfo->myData.pid = -1;
    msg = PackReply(appInfo);
    // return data
    EXPECT_NE(msg, nullptr);

    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    appInfo->myData.apiVersion = API_V2;
    appInfo->myData.uid = -1;
    appInfo->myData.pid = -1;
    msg = PackReply(appInfo);
    EXPECT_TRUE(msg != nullptr);

    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
}

/*
 * @tc.name: UnpackReply001
 * @tc.desc: UnpackReply001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply001, TestSize.Level1)
{
    int32_t ret = UnpackReply(nullptr, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    char *mag = TestGetMsgPack(API_V2);
    cJSON *json = cJSON_Parse(mag);
    ret = UnpackReply(json, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    (void)memset_s(appInfo, sizeof(AppInfo), 0, sizeof(AppInfo));
    ret = UnpackReply(nullptr, appInfo, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    uint16_t fastDataSize = 1;
    ret = UnpackReply(json, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_OK, ret);

    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
    cJSON_Delete(json);
}

/*
 * @tc.name: UnpackReplyErrCode001
 * @tc.desc: UnpackReplyErrCode001, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReplyErrCode001, TestSize.Level1)
{
    int32_t errCode = -12345;
    int32_t ret = UnpackReplyErrCode(nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    char *mag = TestGetMsgPack(API_V2);
    cJSON *json = cJSON_Parse(mag);
    ret = UnpackReplyErrCode(json, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = UnpackReplyErrCode(nullptr, &errCode);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    errCode = 1;
    ret = UnpackReplyErrCode(json, &errCode);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    cJSON_Delete(json);
}

/*
 * @tc.name: UnpackFirstData001
 * @tc.desc: test UnpackFirstData.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackFirstData001, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    appInfo->appType = APP_TYPE_NOT_CARE;
    appInfo->businessType = BUSINESS_TYPE_BYTE;
    appInfo->myData.channelId = 1;
    appInfo->myData.apiVersion = API_V2;
    appInfo->peerData.apiVersion = API_V2;
    appInfo->fastTransDataSize = fastTransDataSize;
    appInfo->fastTransData = (uint8_t*)"abcdef@ghabcdefghabcdefghfgdabc";

    (void)memcpy_s(appInfo->myData.sessionName, SESSION_NAME_MAX_LEN, g_sessionName, (strlen(g_sessionName)+1));
    (void)memcpy_s(appInfo->myData.pkgName, PKG_NAME_SIZE_MAX_LEN, g_pkgName, (strlen(g_pkgName)+1));
    int32_t res = TestTransAuthChannelMsgPack(msg, appInfo);
    EXPECT_EQ(SOFTBUS_OK, res);
    char *data = cJSON_PrintUnformatted(msg);
    cJSON_Delete(msg);

    cJSON *json = cJSON_Parse(data);
    EXPECT_NE(json, nullptr);

    int32_t ret = UnpackFirstData(appInfo, nullptr);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = UnpackFirstData(appInfo, json);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);

    ret = UnpackFirstData(appInfo, json);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);

    char *mag = TestGetMsgPack(API_V2);
    cJSON *json1 = cJSON_Parse(mag);
    EXPECT_NE(json, nullptr);
    ret = UnpackFirstData(appInfo, json1);
    EXPECT_EQ(SOFTBUS_OK, ret);

    if (appInfo != nullptr) {
        SoftBusFree(appInfo);
    }
    cJSON_Delete(json);
    cJSON_Delete(json1);
}

/*
 * @tc.name: TransPackMetaTypeSpecificData001
 * @tc.desc: test TransPackMetaTypeSpecificData.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, TransPackMetaTypeSpecificData001, TestSize.Level1)
{
    AppInfo appInfo = {
        .metaType = META_HA + META_SDK
    };

    int32_t ret = TransPackMetaTypeSpecificData(&appInfo, nullptr);
    EXPECT_EQ(ret, SOFTBUS_FUNC_NOT_SUPPORT);
}

/*
 * @tc.name: UnpackRequest005
 * @tc.desc: UnpackRequest005, UnpackFirstData fails on invalid base64 fast data.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest005, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddNumberToObject(msg, FIRST_DATA_SIZE, fastTransDataSize);
    cJSON_AddStringToObject(msg, FIRST_DATA, "invalid-fast-data!!!");
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    EXPECT_EQ(nullptr, appInfo->fastTransData);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest006
 * @tc.desc: UnpackRequest006, missing GROUP_ID fails in ParseMessageToAppInfo.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest006, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);
    EXPECT_STREQ("com.test.unpack.request", appInfo->myData.sessionName);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest007
 * @tc.desc: UnpackRequest007, valid session key with default API_V1 returns ok.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest007, TestSize.Level1)
{
    unsigned char keyBytes[SESSION_KEY_LENGTH] = { 0 };
    for (int32_t i = 0; i < SESSION_KEY_LENGTH; i++) {
        keyBytes[i] = static_cast<unsigned char>(i + 1);
    }
    unsigned char encodeKey[BASE64KEY] = { 0 };
    size_t keyLen = 0;
    int32_t ret = SoftBusBase64Encode(encodeKey, BASE64KEY, &keyLen, keyBytes, SESSION_KEY_LENGTH);
    ASSERT_EQ(SOFTBUS_OK, ret);

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddStringToObject(msg, SESSION_KEY, (char *)encodeKey);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(0, memcmp(appInfo->sessionKey, keyBytes, SESSION_KEY_LENGTH));
    EXPECT_STREQ("com.test.unpack.request", appInfo->myData.sessionName);
    EXPECT_STREQ(g_groupid, appInfo->groupId);
    EXPECT_EQ(API_V1, appInfo->peerData.apiVersion);
    EXPECT_EQ(-1, appInfo->myHandleId);
    EXPECT_EQ(-1, appInfo->peerHandleId);
    EXPECT_EQ(INVALID_USER_ID, appInfo->peerData.userId);
    EXPECT_EQ(-1, appInfo->peerData.uid);
    EXPECT_EQ(-1, appInfo->peerData.pid);
    EXPECT_EQ(0, appInfo->peerData.dataConfig);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest008
 * @tc.desc: UnpackRequest008, API_V2 missing PKG_NAME fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest008, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, CLIENT_BUS_NAME, g_sessionName);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest009
 * @tc.desc: UnpackRequest009, API_V2 missing CLIENT_BUS_NAME fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest009, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest010
 * @tc.desc: UnpackRequest010, API_V2 missing AUTH_STATE fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest010, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    cJSON_AddStringToObject(msg, CLIENT_BUS_NAME, g_sessionName);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest011
 * @tc.desc: UnpackRequest011, API_V2 minimal valid message uses default optional fields.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest011, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    cJSON_AddStringToObject(msg, CLIENT_BUS_NAME, g_sessionName);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(API_V2, appInfo->peerData.apiVersion);
    EXPECT_STREQ(g_pkgName, appInfo->peerData.pkgName);
    EXPECT_STREQ(g_sessionName, appInfo->peerData.sessionName);
    EXPECT_STREQ(g_sessionKey, appInfo->peerData.authState);
    EXPECT_EQ(WIFI_STA, appInfo->routeType);
    EXPECT_EQ(BUSINESS_TYPE_NOT_CARE, appInfo->businessType);
    EXPECT_EQ(TOKENID_NOT_SET, appInfo->callingTokenId);
    EXPECT_EQ(0, appInfo->channelCapability);
    EXPECT_FALSE(appInfo->isMultiNeg);
    EXPECT_EQ(0, appInfo->peerData.channelId);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackRequest012
 * @tc.desc: UnpackRequest012, API_V2 full optional fields are parsed.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackRequest012, TestSize.Level1)
{
    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, BUS_NAME, "com.test.unpack.request");
    cJSON_AddStringToObject(msg, GROUP_ID, g_groupid);
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    cJSON_AddStringToObject(msg, CLIENT_BUS_NAME, g_sessionName);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    cJSON_AddNumberToObject(msg, MSG_ROUTE_TYPE, 3);
    cJSON_AddNumberToObject(msg, BUSINESS_TYPE, 2);
    cJSON_AddNumberToObject(msg, JSON_KEY_CALLING_TOKEN_ID, 999);
    cJSON_AddNumberToObject(msg, TRANS_CAPABILITY, 8);
    cJSON_AddNumberToObject(msg, LINKED_CHANNEL_ID, 5);
    cJSON_AddNumberToObject(msg, MY_CHANNEL_ID, 77);
    cJSON_AddNumberToObject(msg, USER_ID, 101);
    cJSON_AddNumberToObject(msg, MY_HANDLE_ID, 11);
    cJSON_AddNumberToObject(msg, PEER_HANDLE_ID, 22);
    cJSON_AddNumberToObject(msg, MTU_SIZE, 2048);
    cJSON_AddNumberToObject(msg, UID, 1000);
    cJSON_AddNumberToObject(msg, PID, 2000);
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);

    int32_t ret = UnpackRequest(msg, appInfo);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(3, (int32_t)appInfo->routeType);
    EXPECT_EQ(2, (int32_t)appInfo->businessType);
    EXPECT_EQ(999, (int32_t)appInfo->callingTokenId);
    EXPECT_EQ(8 & TRANS_CHANNEL_CAPABILITY, appInfo->channelCapability);
    EXPECT_TRUE(appInfo->isMultiNeg);
    EXPECT_EQ(5, appInfo->linkedChannelId);
    EXPECT_EQ(77, appInfo->peerData.channelId);
    EXPECT_EQ(101, appInfo->peerData.userId);
    EXPECT_EQ(11, appInfo->peerHandleId);
    EXPECT_EQ(22, appInfo->myHandleId);
    EXPECT_EQ(2048, (int32_t)appInfo->peerData.dataConfig);
    EXPECT_EQ(1000, appInfo->peerData.uid);
    EXPECT_EQ(2000, appInfo->peerData.pid);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply003
 * @tc.desc: UnpackReply003, missing or mismatched DEVICE_ID fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply003, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 0;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_AddStringToObject(msg, DEVICE_ID, "otherDeviceId");
    ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_UUID, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply004
 * @tc.desc: UnpackReply004, default API_V1 with only matched DEVICE_ID returns ok.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply004, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 12345;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, DEVICE_ID, "");
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(12345, fastDataSize);
    EXPECT_EQ(API_V1, appInfo->peerData.apiVersion);
    EXPECT_EQ(-1, appInfo->myHandleId);
    EXPECT_EQ(-1, appInfo->peerHandleId);
    EXPECT_EQ(-1, appInfo->peerData.uid);
    EXPECT_EQ(-1, appInfo->peerData.pid);
    EXPECT_EQ(INVALID_USER_ID, appInfo->peerData.userId);
    EXPECT_EQ(0, appInfo->channelCapability);
    EXPECT_EQ(0, (int32_t)appInfo->peerData.dataConfig);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply005
 * @tc.desc: UnpackReply005, API_V2 missing PKG_NAME fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply005, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 0;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, DEVICE_ID, "");
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply006
 * @tc.desc: UnpackReply006, API_V2 missing AUTH_STATE fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply006, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 0;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, DEVICE_ID, "");
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_PARSE_JSON_ERR, ret);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply007
 * @tc.desc: UnpackReply007, API_V2 valid message parses channelCapability without mask.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply007, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 0;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, DEVICE_ID, "");
    cJSON_AddNumberToObject(msg, API_VERSION, API_V2);
    cJSON_AddStringToObject(msg, PKG_NAME, g_pkgName);
    cJSON_AddStringToObject(msg, AUTH_STATE, g_sessionKey);
    cJSON_AddNumberToObject(msg, TRANS_CAPABILITY, 8);
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(API_V2, appInfo->peerData.apiVersion);
    EXPECT_STREQ(g_pkgName, appInfo->peerData.pkgName);
    EXPECT_STREQ(g_sessionKey, appInfo->peerData.authState);
    EXPECT_EQ(8, appInfo->channelCapability);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}

/*
 * @tc.name: UnpackReply008
 * @tc.desc: UnpackReply008, API_V1 full optional fields are parsed.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftBusMessageOpenChannelTest, UnpackReply008, TestSize.Level1)
{
    AppInfo *appInfo = (AppInfo *)SoftBusCalloc(sizeof(AppInfo));
    ASSERT_TRUE(appInfo != nullptr);
    uint16_t fastDataSize = 0;

    cJSON *msg = cJSON_CreateObject();
    ASSERT_TRUE(msg != nullptr);
    cJSON_AddStringToObject(msg, DEVICE_ID, "");
    cJSON_AddNumberToObject(msg, FIRST_DATA_SIZE, fastTransDataSize);
    cJSON_AddNumberToObject(msg, UID, 1000);
    cJSON_AddNumberToObject(msg, PID, 2000);
    cJSON_AddNumberToObject(msg, USER_ID, 101);
    cJSON_AddNumberToObject(msg, MY_HANDLE_ID, 11);
    cJSON_AddNumberToObject(msg, PEER_HANDLE_ID, 22);
    cJSON_AddNumberToObject(msg, MTU_SIZE, 4096);
    int32_t ret = UnpackReply(msg, appInfo, &fastDataSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(fastTransDataSize, fastDataSize);
    EXPECT_EQ(1000, appInfo->peerData.uid);
    EXPECT_EQ(2000, appInfo->peerData.pid);
    EXPECT_EQ(101, appInfo->peerData.userId);
    EXPECT_EQ(11, appInfo->peerHandleId);
    EXPECT_EQ(22, appInfo->myHandleId);
    EXPECT_EQ(4096, (int32_t)appInfo->peerData.dataConfig);
    EXPECT_EQ(0, appInfo->channelCapability);

    cJSON_Delete(msg);
    SoftBusFree(appInfo);
}
} // OHOS
