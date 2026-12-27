/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <gtest/gtest.h>

#include "auth_identity_service_adapter_mock.h"
#include "auth_identity_service_adapter.c"
#include "auth_identity_service_adapter.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;
const uint32_t TEST_DATA_LEN = 64;
const char *TEST_CRED_LIST = "TestCredList";
int32_t g_ret = SOFTBUS_OK;

class AuthIdentityServiceAdapterTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void AuthIdentityServiceAdapterTest::SetUpTestCase() { }

void AuthIdentityServiceAdapterTest::TearDownTestCase() { }

void AuthIdentityServiceAdapterTest::SetUp() { }

void AuthIdentityServiceAdapterTest::TearDown() { }

int32_t QueryCredentialByParams(int32_t osAccountId, const char *requestParams, char **returnData)
{
    (void)osAccountId;
    (void)requestParams;
    (void)returnData;
    AUTH_LOGI(AUTH_TEST, "QueryCredentialByParams test");
    return g_ret;
}

void DestroyInfo(char **returnData)
{
    (void)returnData;
    AUTH_LOGI(AUTH_TEST, "DestroyInfo test");
}

int32_t QueryCredentialByParamsSucc(int32_t osAccountId, const char *requestParams, char **returnData)
{
    (void)osAccountId;
    (void)requestParams;
    AUTH_LOGI(AUTH_TEST, "QueryCredentialByParamsSucc test");

    *returnData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    return g_ret;
}
void DestroyInfoSucc(char **returnData)
{
    if (returnData != nullptr && *returnData != nullptr) {
        SoftBusFree(*returnData);
        *returnData = nullptr;
    }
    AUTH_LOGI(AUTH_TEST, "DestroyInfoSucc test");
}
int32_t QueryCredInfoByCredIdSucc(int32_t osAccountId, const char *credId, char **returnCredInfo)
{
    (void)osAccountId;
    (void)credId;
    (void)returnCredInfo;
    AUTH_LOGI(AUTH_TEST, "QueryCredInfoByCredIdSucc test");
    return g_ret;
}

struct QueryCredTestBuffers {
    CredManager *manager;
    cJSON *msg;
    cJSON *msg1;
    cJSON *msg2;
    cJSON *credId;
    char *testData;
    char *testData1;
    char *testData2;
    char *credList;
};

static bool CreateQueryCredTestBuffers(QueryCredTestBuffers *buf)
{
    buf->manager = (CredManager *)SoftBusCalloc(sizeof(CredManager));
    buf->msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    buf->msg1 = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    buf->msg2 = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    buf->credId = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    buf->testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    buf->testData1 = (char *)SoftBusCalloc(TEST_DATA_LEN);
    buf->testData2 = (char *)SoftBusCalloc(TEST_DATA_LEN);
    buf->credList = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (buf->manager == nullptr || buf->msg == nullptr || buf->msg1 == nullptr || buf->msg2 == nullptr ||
        buf->credId == nullptr || buf->testData == nullptr || buf->testData1 == nullptr ||
        buf->testData2 == nullptr || buf->credList == nullptr) {
        SoftBusFree(buf->manager);
        SoftBusFree(buf->msg);
        SoftBusFree(buf->msg1);
        SoftBusFree(buf->msg2);
        SoftBusFree(buf->credId);
        SoftBusFree(buf->testData);
        SoftBusFree(buf->testData1);
        SoftBusFree(buf->testData2);
        SoftBusFree(buf->credList);
        return false;
    }
    return true;
}

/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_001
 * @tc.desc: Verify that IdServiceGenerateQueryParamByCredType returns nullptr when
 *           cJSON_CreateObject fails during query parameter generation.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_001, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    SoftbusCredType credType = ACCOUNT_RELATED;
    AuthIdentityServiceAdapterInterfaceMock mock;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(nullptr));
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, NULL);
    EXPECT_EQ(data, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_002
 * @tc.desc: Verify that IdServiceGenerateQueryParamByCredType returns nullptr when
 *           AddStringToJsonObject fails during query parameter generation.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_002, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    SoftbusCredType credType = ACCOUNT_RELATED;
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(msg, nullptr);
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillOnce(Return(false));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, NULL);
    EXPECT_EQ(data, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_003
 * @tc.desc: Verify that IdServiceGenerateQueryParamByCredType returns nullptr when
 *           cJSON_PrintUnformatted fails due to an invalid parameter.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_003, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    SoftbusCredType credType = ACCOUNT_RELATED;
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(msg, nullptr);
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(nullptr));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, NULL);
    EXPECT_EQ(data, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_004
 * @tc.desc: Verify that IdServiceGenerateQueryParamByCredType successfully generates query
 *           parameters when cJSON_PrintUnformatted succeeds.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_004, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    SoftbusCredType credType = ACCOUNT_RELATED;
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(msg, nullptr);
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    char *testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (testData == nullptr) {
        SoftBusFree(msg);
    }
    ASSERT_NE(testData, nullptr);
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(testData));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, NULL);
    EXPECT_NE(data, nullptr);
    SoftBusFree(data);
}

/*
 * @tc.name: IS_INVALID_CRED_LIST_TEST_001
 * @tc.desc: Verify that IsInvalidCredList returns true when provided with a null credential list.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, IS_INVALID_CRED_LIST_TEST_001, TestSize.Level1)
{
    bool ret = IsInvalidCredList(nullptr);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: IS_INVALID_CRED_LIST_TEST_002
 * @tc.desc: Verify that IsInvalidCredList returns true when CreateJsonObjectFromString fails to
 *           parse the credential list.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, IS_INVALID_CRED_LIST_TEST_002, TestSize.Level1)
{
    AuthIdentityServiceAdapterInterfaceMock mock;
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(nullptr));
    bool ret = IsInvalidCredList(TEST_CRED_LIST);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: IS_INVALID_CRED_LIST_TEST_003
 * @tc.desc: Verify that IsInvalidCredList returns true when GetArrayItemNum returns 0, indicating
 *           an empty credential list.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, IS_INVALID_CRED_LIST_TEST_003, TestSize.Level1)
{
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *credIdJson = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(credIdJson, nullptr);
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(credIdJson));
    EXPECT_CALL(mock, GetArrayItemNum).WillOnce(Return(0));
    bool ret = IsInvalidCredList(TEST_CRED_LIST);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: IS_INVALID_CRED_LIST_TEST_004
 * @tc.desc: Verify that IsInvalidCredList returns false when GetArrayItemNum returns 1, indicating
 *           a valid credential list.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, IS_INVALID_CRED_LIST_TEST_004, TestSize.Level1)
{
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *credIdJson = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(credIdJson, nullptr);
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(credIdJson));
    EXPECT_CALL(mock, GetArrayItemNum).WillOnce(Return(1));
    bool ret = IsInvalidCredList(TEST_CRED_LIST);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_001
 * @tc.desc: Verify that AuthIdServiceQueryCredential returns an invalid parameter error when
 *           provided with null UDID hash, account hash, or credential list pointers.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_001, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = true;
    char *credList = nullptr;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, nullptr, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = AuthIdServiceQueryCredential(peerUserId, udidHash, nullptr, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_002
 * @tc.desc: Verify that AuthIdServiceQueryCredential returns an error when InitDeviceAuthService
 *           fails during credential query.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_002, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = true;
    char *credList = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    EXPECT_CALL(mock, InitDeviceAuthService).WillOnce(Return(HC_ERROR));
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_AUTH_GET_CRED_INSTANCE_FAIL);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_003
 * @tc.desc: Verify that AuthIdServiceQueryCredential returns an error when GetCredMgrInstance
 *           returns nullptr during credential query.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_003, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = true;
    char *credList = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    EXPECT_CALL(mock, InitDeviceAuthService).WillOnce(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillOnce(Return(nullptr));
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_AUTH_GET_CRED_INSTANCE_FAIL);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_004
 * @tc.desc: Verify that AuthIdServiceQueryCredential successfully queries credentials when
 *           GetCredMgrInstance returns a valid manager and other operations succeed.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_004, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = true;
    char *credList = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager *manager = (CredManager *)SoftBusCalloc(sizeof(CredManager));
    ASSERT_NE(manager, nullptr);
    manager->queryCredentialByParams = QueryCredentialByParams;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    EXPECT_CALL(mock, InitDeviceAuthService).WillOnce(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillOnce(Return(manager));
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(0));
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    if (msg == nullptr) {
        SoftBusFree(manager);
    }
    ASSERT_NE(msg, nullptr);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    char *testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (testData == nullptr) {
        SoftBusFree(msg);
        SoftBusFree(manager);
    }
    ASSERT_NE(testData, nullptr);
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(testData));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(manager);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_005
 * @tc.desc: Verify that AuthIdServiceQueryCredential successfully queries credentials when
 *           GetCredMgrInstance returns a valid manager and other operations succeed, even if
 *           GetCredAuthInstance returns nullptr.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_005, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = false;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager *manager = (CredManager *)SoftBusCalloc(sizeof(CredManager));
    ASSERT_NE(manager, nullptr);
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON *credId = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON *credId1 = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    char *testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    char *credList = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (msg == nullptr || credId == nullptr || credId1 == nullptr || testData == nullptr || credList == nullptr) {
        SoftBusFree(manager);
        SoftBusFree(msg);
        SoftBusFree(credId);
        SoftBusFree(credId1);
        SoftBusFree(testData);
        SoftBusFree(credList);
    }
    ASSERT_NE(msg, nullptr);
    ASSERT_NE(credId, nullptr);
    ASSERT_NE(credId1, nullptr);
    ASSERT_NE(testData, nullptr);
    ASSERT_NE(credList, nullptr);
    manager->queryCredentialByParams = QueryCredentialByParams;
    manager->destroyInfo = DestroyInfo;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(manager));
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(0));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(testData));
    EXPECT_CALL(mock, GetArrayItemNum).WillOnce(Return(1)).WillOnce(Return(1));
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(credId)).WillOnce(Return(credId1));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(credList);
    SoftBusFree(manager);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_006
 * @tc.desc: Verify that AuthIdServiceQueryCredential successfully queries credentials when
 *           GetCredMgrInstance returns a valid manager and other operations succeed, even if
 *           GetCredAuthInstance returns nullptr, and handles empty array item numbers.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_006, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN] = {0};
    char accountHash[SHA_256_HEX_HASH_LEN] = {0};
    bool isSameAccount = false;
    AuthIdentityServiceAdapterInterfaceMock mock;
    QueryCredTestBuffers buf = {};
    ASSERT_TRUE(CreateQueryCredTestBuffers(&buf));
    buf.manager->queryCredentialByParams = QueryCredentialByParams;
    buf.manager->destroyInfo = DestroyInfo;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(buf.manager));
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(0));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(buf.msg)).WillOnce(Return(buf.msg1))
        .WillOnce(Return(buf.msg2));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted)
        .WillOnce(Return(buf.testData)).WillOnce(Return(buf.testData1)).WillOnce(Return(buf.testData2));
    EXPECT_CALL(mock, GetArrayItemNum).WillOnce(Return(0));
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(buf.credId));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &buf.credList);
    EXPECT_EQ(ret, SOFTBUS_OK);
    SoftBusFree(buf.credList);
    SoftBusFree(buf.manager);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_007
 * @tc.desc: Verify that AuthIdServiceQueryCredential returns an error when
 *           GetSoftbusHichainAuthErrorCode indicates a failure during credential query.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_007, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN];
    char accountHash[SHA_256_HEX_HASH_LEN];
    bool isSameAccount = true;
    char *credList = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager *manager = (CredManager *)SoftBusCalloc(sizeof(CredManager));
    ASSERT_NE(manager, nullptr);
    manager->queryCredentialByParams = QueryCredentialByParams;
    (void)memset_s(udidHash, UDID_HASH_LEN, 0, UDID_HASH_LEN);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 0, SHA_256_HEX_HASH_LEN);
    EXPECT_CALL(mock, InitDeviceAuthService).WillOnce(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillOnce(Return(manager));
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(0));
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    if (msg == nullptr) {
        SoftBusFree(manager);
    }
    ASSERT_NE(msg, nullptr);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    char *testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (testData == nullptr) {
        SoftBusFree(msg);
        SoftBusFree(manager);
    }
    ASSERT_NE(testData, nullptr);
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(testData));
    EXPECT_CALL(mock, GetSoftbusHichainAuthErrorCode).WillOnce(DoAll(SetArgPointee<1>(HC_ERROR), Return()));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    g_ret = HC_ERROR;
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, isSameAccount, &credList);
    EXPECT_EQ(ret, HC_ERROR);
    SoftBusFree(manager);
}

/*
 * @tc.name: AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_008
 * @tc.desc: Verify that AuthIdServiceQueryCredential returns an error when
 *           GetSoftbusHichainAuthErrorCode indicates a failure during credential query, even
 *           with valid manager and successful operations.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, AUTH_ID_SERVICE_QUERY_CREDENTIAL_TEST_008, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN] = {0};
    char accountHash[SHA_256_HEX_HASH_LEN] = {0};
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager *manager = (CredManager *)SoftBusCalloc(sizeof(CredManager));
    ASSERT_NE(manager, nullptr);
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON *msg1 = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON *msg2 = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    char *testData = (char *)SoftBusCalloc(TEST_DATA_LEN);
    char *testData1 = (char *)SoftBusCalloc(TEST_DATA_LEN);
    char *testData2 = (char *)SoftBusCalloc(TEST_DATA_LEN);
    char *credList = (char *)SoftBusCalloc(TEST_DATA_LEN);
    if (msg == nullptr || msg1 == nullptr || msg2 == nullptr || testData == nullptr || testData1 == nullptr ||
        testData2 == nullptr || credList == nullptr) {
        SoftBusFree(manager);
        SoftBusFree(msg);
        SoftBusFree(msg1);
        SoftBusFree(msg2);
        SoftBusFree(testData);
        SoftBusFree(testData1);
        SoftBusFree(testData2);
        SoftBusFree(credList);
    }
    ASSERT_NE(msg, nullptr);
    ASSERT_NE(msg1, nullptr);
    ASSERT_NE(msg2, nullptr);
    ASSERT_NE(testData, nullptr);
    ASSERT_NE(testData1, nullptr);
    ASSERT_NE(testData2, nullptr);
    ASSERT_NE(credList, nullptr);
    manager->queryCredentialByParams = QueryCredentialByParams;
    manager->destroyInfo = DestroyInfo;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(manager));
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(0));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg)).WillOnce(Return(msg1)).WillOnce(Return(msg2));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted)
        .WillOnce(Return(testData)).WillOnce(Return(testData1)).WillOnce(Return(testData2));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    EXPECT_CALL(mock, GetSoftbusHichainAuthErrorCode).WillOnce(DoAll(SetArgPointee<1>(HC_ERROR), Return()));
    int32_t ret = AuthIdServiceQueryCredential(peerUserId, udidHash, accountHash, false, &credList);
    EXPECT_EQ(ret, HC_ERROR);
    SoftBusFree(credList);
    SoftBusFree(manager);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_001
 * @tc.desc: IdServiceGetCredIdByCredType invalid param
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_001, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;

    char *ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, nullptr, nullptr);
    EXPECT_EQ(ret, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_002
 * @tc.desc: IdServiceGetCredIdByCredType get credMgr fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_002, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;
    char udidHash[UDID_HASH_LEN] = {0};
    char *ret = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    EXPECT_CALL(mock, InitDeviceAuthService).WillOnce(Return(HC_ERROR)).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillOnce(Return(nullptr));
    // Service not init
    ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, nullptr);
    EXPECT_EQ(ret, nullptr);
    // get instance fail
    ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, nullptr);
    EXPECT_EQ(ret, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_003
 * @tc.desc: IdServiceGetCredIdByCredType gen authParam fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_003, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;
    char udidHash[UDID_HASH_LEN] = {0};
    char *ret = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager manager = {0};
    manager.queryCredentialByParams = QueryCredentialByParams;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(&manager));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(nullptr));
    // gen authParam fail
    ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, nullptr);
    EXPECT_EQ(ret, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_004
 * @tc.desc: IdServiceGetCredIdByCredType query credId fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_004, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;
    char udidHash[UDID_HASH_LEN] = {0};
    char *ret = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager manager = {0};
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    char *authParams = reinterpret_cast<char *>(SoftBusCalloc(1));
    if (msg == nullptr || authParams == nullptr) {
        SoftBusFree(msg);
        SoftBusFree(authParams);
        FAIL() << "memory allocation failed";
    }
    manager.queryCredentialByParams = QueryCredentialByParams;
    manager.destroyInfo = DestroyInfo;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(&manager));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillOnce(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillOnce(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(authParams));
    EXPECT_CALL(mock, GetSoftbusHichainAuthErrorCode).WillOnce(DoAll(SetArgPointee<1>(HC_ERROR), Return()));
    // query fail
    g_ret = HC_ERROR;
    ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, nullptr);
    EXPECT_EQ(ret, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_005
 * @tc.desc: IdServiceGetCredIdByCredType query credId succ
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_005, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;
    char udidHash[UDID_HASH_LEN] = {0};
    char *ret = nullptr;
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager manager = {0};
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    char *authParams = reinterpret_cast<char *>(SoftBusCalloc(1));
    cJSON *credIdArrJson = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON *credInfoJson = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    cJSON item = {0};
    char credIdTmp[8] = "credId";
    if (msg == nullptr || authParams == nullptr || credIdArrJson == nullptr || credInfoJson == nullptr) {
        SoftBusFree(msg);
        SoftBusFree(authParams);
        SoftBusFree(credIdArrJson);
        SoftBusFree(credInfoJson);
        FAIL() << "memory allocation failed";
    }
    manager.queryCredentialByParams = QueryCredentialByParamsSucc;
    manager.destroyInfo = DestroyInfoSucc;
    manager.queryCredInfoByCredId = QueryCredInfoByCredIdSucc;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(&manager));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillOnce(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillOnce(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(authParams));
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(credIdArrJson)).WillOnce(Return(credInfoJson));
    EXPECT_CALL(mock, GetArrayItemNum).WillOnce(Return(1));
    EXPECT_CALL(mock, GetArrayItemFromArray).WillOnce(Return(&item));
    EXPECT_CALL(mock, cJSON_GetStringValue).WillOnce(Return(credIdTmp));
    EXPECT_CALL(mock, GetJsonObjectInt32Item).WillOnce(DoAll(SetArgPointee<2>(ACCOUNT_RELATED), Return(true)));
    // query succ
    g_ret = HC_SUCCESS;
    ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, nullptr);
    EXPECT_NE(ret, nullptr);
    EXPECT_TRUE(memcmp(ret, credIdTmp, strlen(credIdTmp)) == 0);
    SoftBusFree(ret);
}

/*
 * @tc.name: QUERY_CREDENTIAL_FAILED_LOG_TEST_001
 * @tc.desc: QueryCredentialFailedLog succ and fail
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, QUERY_CREDENTIAL_FAILED_LOG_TEST_001, TestSize.Level1)
{
    int32_t errorRet = HC_ERR_INVALID_PARAMS;
    AuthIdentityServiceAdapterInterfaceMock mock;
    
    EXPECT_NO_FATAL_FAILURE(QueryCredentialFailedLog(errorRet));
}

/*
 * @tc.name: ID_SERVICE_GENERATE_AUTH_PARAM_TEST_001
 * @tc.desc: Verify that IdServiceGenerateAuthParam returns nullptr when provided with a null
 *           HiChainParam.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_AUTH_PARAM_TEST_001, TestSize.Level1)
{
    char *param = IdServiceGenerateAuthParam(nullptr);
    EXPECT_EQ(param, nullptr);
}
/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_005
 * @tc.desc: peerAccountId non-null, TryAddPeerAccountId success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_005, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN] = {0};
    SoftbusCredType credType = ACCOUNT_RELATED;
    const char *peerAccountId = "testAccountId";
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *msg = static_cast<cJSON *>(SoftBusCalloc(sizeof(cJSON)));
    ASSERT_NE(msg, nullptr);
    char *testData = static_cast<char *>(SoftBusCalloc(TEST_DATA_LEN));
    if (testData == nullptr) {
        SoftBusFree(msg);
    }
    ASSERT_NE(testData, nullptr);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(testData));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, peerAccountId);
    EXPECT_NE(data, nullptr);
    SoftBusFree(data);
}

/*
 * @tc.name: ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_006
 * @tc.desc: peerAccountId non-null, TryAddPeerAccountId fail (AddStringToJsonObject return false)
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GENERATE_QUERY_PARAM_BY_CRED_TYPE_TEST_006, TestSize.Level1)
{
    int32_t peerUserId = 0;
    char udidHash[UDID_HASH_LEN] = {0};
    SoftbusCredType credType = ACCOUNT_UNRELATED;
    const char *peerAccountId = "testAccountId";
    AuthIdentityServiceAdapterInterfaceMock mock;
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    ASSERT_NE(msg, nullptr);
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    // first AddStringToJsonObject for FIELD_DEVICE_ID_HASH succeeds,
    // second for FIELD_PEER_USER_SPACE_ID succeeds,
    // third for FIELD_USER_ID (TryAddPeerAccountId) fails
    EXPECT_CALL(mock, AddStringToJsonObject).WillOnce(Return(true)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    char *data = IdServiceGenerateQueryParamByCredType(peerUserId, udidHash, credType, peerAccountId);
    EXPECT_EQ(data, nullptr);
}

/*
 * @tc.name: ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_006
 * @tc.desc: IdServiceGetCredIdByCredType with non-null peerAccountId, query success
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthIdentityServiceAdapterTest, ID_SERVICE_GET_CREDID_BY_CREDTYPE_TEST_006, TestSize.Level1)
{
    int32_t localUserId = 1;
    int32_t peerUserId = 2;
    int32_t credType = ACCOUNT_RELATED;
    char udidHash[UDID_HASH_LEN] = {0};
    const char *peerAccountId = "testAccountId";
    AuthIdentityServiceAdapterInterfaceMock mock;
    CredManager manager = {0};
    cJSON *msg = (cJSON *)SoftBusCalloc(sizeof(cJSON));
    char *authParams = reinterpret_cast<char *>(SoftBusCalloc(1));
    if (msg == nullptr || authParams == nullptr) {
        SoftBusFree(msg);
        SoftBusFree(authParams);
        FAIL() << "memory allocation failed";
    }
    manager.queryCredentialByParams = QueryCredentialByParamsSucc;
    manager.destroyInfo = DestroyInfoSucc;
    manager.queryCredInfoByCredId = QueryCredInfoByCredIdSucc;
    EXPECT_CALL(mock, InitDeviceAuthService).WillRepeatedly(Return(HC_SUCCESS));
    EXPECT_CALL(mock, GetCredMgrInstance).WillRepeatedly(Return(&manager));
    EXPECT_CALL(mock, cJSON_CreateObject).WillOnce(Return(msg));
    EXPECT_CALL(mock, AddStringToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, AddNumberToJsonObject).WillRepeatedly(Return(true));
    EXPECT_CALL(mock, cJSON_PrintUnformatted).WillOnce(Return(authParams));
    EXPECT_CALL(mock, CreateJsonObjectFromString).WillOnce(Return(nullptr));
    EXPECT_CALL(mock, cJSON_Delete).WillRepeatedly(Return());
    // query succ
    g_ret = HC_SUCCESS;
    char *ret = IdServiceGetCredIdByCredType(localUserId, peerUserId, credType, udidHash, peerAccountId);
    EXPECT_EQ(ret, nullptr);
}
}
