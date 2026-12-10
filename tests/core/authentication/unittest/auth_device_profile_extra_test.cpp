/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include <cstdint>
#include <cstring>
#include <gtest/gtest.h>
#include <securec.h>

#include "auth_device_profile_listener.h"
#include "auth_device_profile_extra_mock.h"
#include "auth_deviceprofile.cpp"
#include "auth_log.h"
#include "device_profile_listener.h"
#include "lnn_app_bind_interface.h"
#include "softbus_error_code.h"
#include "trust_device_profile.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;
const int64_t TEST_ACCOUNT_ID = 123456789;
const int32_t TEST_SESSION_KEY_ID = 1;
const int32_t TEST_LOCAL_USER_ID = 100;
const char TEST_UDID[] = "1234567890";
const int32_t TEST_SOURCE_USER_ID = 1;
const int32_t TEST_SINK_USER_ID = 2;
const int64_t TEST_SOURCE_TOKEN_ID = 3;
const int64_t TEST_SINK_TOKEN_ID = 4;
const int32_t TEST_USER_ID_ONE = 1;
const int32_t TEST_USER_ID_TWO = 2;
const int32_t TEST_USER_ID_THREE = 3;

class AuthDeviceProfileExtraTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
    int32_t SetAclInfo(AuthACLInfo *aclInfo);
    int32_t SetSoftBusAclInfo(SoftBusAclInfo *info, int32_t userId);
};

void AuthDeviceProfileExtraTest::SetUpTestCase() { }

void AuthDeviceProfileExtraTest::TearDownTestCase() { }

void AuthDeviceProfileExtraTest::SetUp() { }

void AuthDeviceProfileExtraTest::TearDown() { }

int32_t AuthDeviceProfileExtraTest::SetAclInfo(AuthACLInfo *aclInfo)
{
    if (aclInfo == nullptr) {
        AUTH_LOGE(AUTH_TEST, "aclInfo is null.");
        return SOFTBUS_INVALID_PARAM;
    }

    aclInfo->isServer = true;
    aclInfo->sourceUserId = TEST_SOURCE_USER_ID;
    aclInfo->sinkUserId = TEST_SINK_USER_ID;
    aclInfo->sourceTokenId = TEST_SOURCE_TOKEN_ID;
    aclInfo->sinkTokenId = TEST_SINK_TOKEN_ID;
    if (strcpy_s(aclInfo->sourceUdid, UDID_BUF_LEN, "ab") != EOK) {
        AUTH_LOGE(AUTH_TEST, "set sourceUdid fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(aclInfo->sinkUdid, UDID_BUF_LEN, "cd") != EOK) {
        AUTH_LOGE(AUTH_TEST, "set sinkUdid fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(aclInfo->sourceAccountId, ACCOUNT_ID_BUF_LEN, "ef") != EOK) {
        AUTH_LOGE(AUTH_TEST, "set sourceAccountId fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(aclInfo->sinkAccountId, ACCOUNT_ID_BUF_LEN, "gh") != EOK) {
        AUTH_LOGE(AUTH_TEST, "set sinkAccountId fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

int32_t AuthDeviceProfileExtraTest::SetSoftBusAclInfo(SoftBusAclInfo *info, int32_t userId)
{
    if (info == nullptr) {
        AUTH_LOGE(AUTH_TEST, "info is null.");
        return SOFTBUS_INVALID_PARAM;
    }

    bool isLocal = true;
    std::string udid = "ab";
    std::string credId = "cd";
    std::string shareCredId = "ef";
    std::string accountUid = "gh";
    switch (userId) {
        case TEST_USER_ID_TWO:
            isLocal = false;
            udid = "12";
            credId = "34";
            shareCredId = "56";
            accountUid = "78";
            break;
        case TEST_USER_ID_THREE:
            udid = "ij";
            credId = "kl";
            shareCredId = "mn";
            accountUid = "op";
            break;
        default:
            break;
    }
    info->userId = userId;
    info->isLocal = isLocal;
    if (strcpy_s(info->udid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        AUTH_LOGE(AUTH_TEST, "set udid fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(info->credId, CRED_ID_STR_LEN, credId.c_str()) != EOK) {
        AUTH_LOGE(AUTH_TEST, "set credId fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(info->shareCredId, CRED_ID_STR_LEN, shareCredId.c_str()) != EOK) {
        AUTH_LOGE(AUTH_TEST, "set shareCredId fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    if (strcpy_s(info->accountUid, ACCOUNT_UID_STR_LEN, accountUid.c_str()) != EOK) {
        AUTH_LOGE(AUTH_TEST, "set accountUid fail.");
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

namespace {
static bool TestFilterAlwaysFalse(int32_t localUserId, const char *peerUdid, int32_t peerUserId)
{
    (void)localUserId;
    (void)peerUdid;
    (void)peerUserId;
    return false;
}

static bool TestFilterAlwaysTrue(int32_t localUserId, const char *peerUdid, int32_t peerUserId)
{
    (void)localUserId;
    (void)peerUdid;
    (void)peerUserId;
    return true;
}

static int32_t WriteFixedHexString(char *outBuf, uint32_t outBufLen, const unsigned char *inBuf, uint32_t inLen)
{
    (void)inBuf;
    (void)inLen;
    const char *fixed = "8bb0cf6eb9b17d0f";
    if (outBuf == nullptr || outBufLen <= strlen(fixed)) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (strcpy_s(outBuf, outBufLen, fixed) != EOK) {
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

static int32_t WriteAccountHexString(char *outBuf, uint32_t outBufLen, const unsigned char *inBuf, uint32_t inLen)
{
    (void)inBuf;
    (void)inLen;
    const char *fixed = "abcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890";
    if (outBuf == nullptr || outBufLen <= strlen(fixed)) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (strcpy_s(outBuf, outBufLen, fixed) != EOK) {
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

static int32_t MockGetAllForegroundAccountIds(int32_t **userIds, uint32_t *userIdsLen)
{
    if (userIds == nullptr || userIdsLen == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    int32_t *ids = reinterpret_cast<int32_t *>(SoftBusCalloc(sizeof(int32_t)));
    if (ids == nullptr) {
        return SOFTBUS_MALLOC_ERR;
    }
    ids[0] = TEST_USER_ID_ONE;
    *userIds = ids;
    *userIdsLen = 1;
    return SOFTBUS_OK;
}
} // namespace

/*
 * @tc.name: UPDATE_DP_SAME_ACCOUNT_WITHOUT_USER_KEY_TEST_001
 * @tc.desc: Verify UpdateDpSameAccountWithoutUserKey handles invalid parameters and ACL_NOT_WRITE.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_DP_SAME_ACCOUNT_WITHOUT_USER_KEY_TEST_001, TestSize.Level1)
{
    UpdateDpAclParams aclParams = {
        .accountId = TEST_ACCOUNT_ID, .deviceId = TEST_UDID, .peerUserId = TEST_USER_ID_ONE
    };
    bool isNeedUpdateAclState = false;
    UpdateDpSameAccountWithoutUserKey(nullptr, ACL_CAN_WRITE, &isNeedUpdateAclState);
    EXPECT_FALSE(isNeedUpdateAclState);

    isNeedUpdateAclState = false;
    UpdateDpSameAccountWithoutUserKey(&aclParams, ACL_CAN_WRITE, nullptr);
    EXPECT_FALSE(isNeedUpdateAclState);

    aclParams.deviceId = nullptr;
    isNeedUpdateAclState = false;
    UpdateDpSameAccountWithoutUserKey(&aclParams, ACL_CAN_WRITE, &isNeedUpdateAclState);
    EXPECT_FALSE(isNeedUpdateAclState);

    aclParams.deviceId = TEST_UDID;
    isNeedUpdateAclState = true;
    UpdateDpSameAccountWithoutUserKey(&aclParams, ACL_NOT_WRITE, &isNeedUpdateAclState);
    EXPECT_FALSE(isNeedUpdateAclState);
}

/*
 * @tc.name: UPDATE_DP_SAME_ACCOUNT_WITHOUT_USER_KEY_TEST_002
 * @tc.desc: Verify UpdateDpSameAccountWithoutUserKey proceeds when ACL_CAN_WRITE is set and
 *           tolerates DpClient / local udid failures.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_DP_SAME_ACCOUNT_WITHOUT_USER_KEY_TEST_002, TestSize.Level1)
{
    UpdateDpAclParams aclParams = { .accountId = TEST_ACCOUNT_ID,
        .deviceId = TEST_UDID,
        .peerUserId = TEST_USER_ID_ONE,
        .localUserId = TEST_LOCAL_USER_ID };
    bool isNeedUpdateAclState = false;
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_CALL(mock, LnnGetLocalNum64Info).WillRepeatedly(Return(SOFTBUS_NETWORK_NOT_FOUND));
    UpdateDpSameAccountWithoutUserKey(&aclParams, ACL_CAN_WRITE, &isNeedUpdateAclState);
    EXPECT_TRUE(isNeedUpdateAclState);
}

/*
 * @tc.name: GET_DP_POINT_TO_POINT_LOCAL_USER_ID_TEST_001
 * @tc.desc: Verify GetDpPointToPointLocalUserId and GetDpPointToPointLocalUserIdByFilter
 *           handle null input and empty ACL gracefully.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_DP_POINT_TO_POINT_LOCAL_USER_ID_TEST_001, TestSize.Level1)
{
    int32_t ret = GetDpPointToPointLocalUserId(nullptr);
    EXPECT_EQ(ret, 0);

    ret = GetDpPointToPointLocalUserIdByFilter(nullptr, TEST_USER_ID_ONE, TestFilterAlwaysTrue);
    EXPECT_EQ(ret, 0);

    ret = GetDpPointToPointLocalUserId(TEST_UDID);
    EXPECT_EQ(ret, 0);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = GetDpPointToPointLocalUserIdByFilter(TEST_UDID, TEST_USER_ID_ONE, TestFilterAlwaysTrue);
    EXPECT_EQ(ret, 0);
}

/*
 * @tc.name: GET_DP_POINT_TO_POINT_LOCAL_USER_ID_BY_FILTER_TEST_001
 * @tc.desc: Verify GetDpPointToPointLocalUserIdByFilter applies the user supplied filter.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_DP_POINT_TO_POINT_LOCAL_USER_ID_BY_FILTER_TEST_001, TestSize.Level1)
{
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Invoke(MockGetAllForegroundAccountIds));
    int32_t ret = GetDpPointToPointLocalUserIdByFilter(TEST_UDID, TEST_USER_ID_ONE, TestFilterAlwaysFalse);
    EXPECT_EQ(ret, 0);

    ret = GetDpPointToPointLocalUserIdByFilter(TEST_UDID, TEST_USER_ID_ONE, nullptr);
    EXPECT_EQ(ret, 0);
}

/*
 * @tc.name: UPDATE_GROUP_SHARE_TO_DP_TEST_001
 * @tc.desc: Verify UpdateGroupShareToDp handles null input, old peer user id and cred info failures.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_GROUP_SHARE_TO_DP_TEST_001, TestSize.Level1)
{
    SessionKey sessionKey;
    (void)memset_s(&sessionKey, sizeof(SessionKey), 0, sizeof(SessionKey));
    UpdateGroupShareToDp(nullptr, ACCOUNT_SHARED, sessionKey, false);

    SoftBusAclInfo peerAclInfo = {};
    peerAclInfo.userId = 0;
    ASSERT_GT(strlen(TEST_UDID), 0);
    ASSERT_LT(strlen(TEST_UDID), UDID_BUF_LEN);
    int32_t ret = strcpy_s(peerAclInfo.udid, UDID_BUF_LEN, TEST_UDID);
    ASSERT_EQ(ret, EOK);
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, IdServiceGetCredInfoByUdid).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    UpdateGroupShareToDp(&peerAclInfo, ACCOUNT_SHARED, sessionKey, false);
    EXPECT_EQ(peerAclInfo.userId, -1);
}

/*
 * @tc.name: UPDATE_GROUP_SHARE_TO_DP_TEST_002
 * @tc.desc: Verify UpdateGroupShareToDp returns when local udid retrieval fails during acl assembly.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_GROUP_SHARE_TO_DP_TEST_002, TestSize.Level1)
{
    SoftBusAclInfo peerAclInfo = {};
    ASSERT_GT(strlen(TEST_UDID), 0);
    ASSERT_LT(strlen(TEST_UDID), UDID_BUF_LEN);
    int32_t ret = strcpy_s(peerAclInfo.udid, UDID_BUF_LEN, TEST_UDID);
    ASSERT_EQ(ret, EOK);
    SessionKey sessionKey;
    (void)memset_s(&sessionKey, sizeof(SessionKey), 0, sizeof(SessionKey));
    AuthDeviceProfileExtraInterfaceMock mock;
    SoftBusCredInfo credInfo = {};
    credInfo.credIdType = ACCOUNT_SHARED;
    credInfo.subject = SUBJECT_ACCESSORY_DEVICE;
    EXPECT_CALL(mock, IdServiceGetCredInfoByUdid).WillRepeatedly(DoAll(SetArgPointee<1>(credInfo), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_NO_FATAL_FAILURE(UpdateGroupShareToDp(&peerAclInfo, ACCOUNT_SHARED, sessionKey, false));
}

/*
 * @tc.name: UPDATE_DP_RELATED_APP_ACL_TEST_001
 * @tc.desc: Verify UpdateDpRelatedAppAcl returns when local udid retrieval fails.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_DP_RELATED_APP_ACL_TEST_001, TestSize.Level1)
{
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetLocalStrInfo).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    EXPECT_NO_FATAL_FAILURE(UpdateDpRelatedAppAcl(TEST_UDID, TEST_USER_ID_ONE, "credId"));
}

/*
 * @tc.name: IS_EXIST_UK_IN_ACL_PROFILE_TEST_001
 * @tc.desc: Verify IsExistUkInAclProfile handles invalid parameters and empty ACL result.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_EXIST_UK_IN_ACL_PROFILE_TEST_001, TestSize.Level1)
{
    bool ret = IsExistUkInAclProfile(nullptr, TEST_UDID);
    EXPECT_FALSE(ret);
    ret = IsExistUkInAclProfile(TEST_UDID, nullptr);
    EXPECT_FALSE(ret);
    ret = IsExistUkInAclProfile(TEST_UDID, TEST_UDID);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: COMPARE_ASSET_ACL_WITH_UDID_TEST_001
 * @tc.desc: Verify CompareAssetAclWithUdid returns true when accesser and accessee match the udid.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COMPARE_ASSET_ACL_WITH_UDID_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetDeviceIdType(static_cast<uint32_t>(OHOS::DistributedDeviceProfile::DeviceIdType::UDID));
    aclProfile.SetTrustDeviceId(TEST_UDID);
    aclProfile.SetBindType(static_cast<uint32_t>(OHOS::DistributedDeviceProfile::BindType::POINT_TO_POINT));
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(TEST_UDID);
    accesser.SetAccesserSessionKeyId(DEFAULT_USER_KEY_INDEX);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(TEST_UDID);
    accessee.SetAccesseeSessionKeyId(DEFAULT_USER_KEY_INDEX);
    aclProfile.SetAccessee(accessee);
    bool ret = CompareAssetAclWithUdid(aclProfile, TEST_UDID, TEST_UDID);
    EXPECT_TRUE(ret);
}

/*
 * @tc.name: UPDATE_ASSET_SESSION_KEY_BY_ACL_TEST_001
 * @tc.desc: Verify UpdateAssetSessionKeyByAcl handles null acl info and source/sink user id paths.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, UPDATE_ASSET_SESSION_KEY_BY_ACL_TEST_001, TestSize.Level1)
{
    uint8_t keyBuf[SESSION_KEY_LENGTH] = { 0 };
    int32_t sessionKeyId = TEST_SESSION_KEY_ID;
    SessionKey sessionKey;
    (void)memset_s(&sessionKey, sizeof(SessionKey), 0, sizeof(SessionKey));
    sessionKey.len = SESSION_KEY_LENGTH;
    UpdateAssetSessionKeyByAcl(nullptr, keyBuf, SESSION_KEY_LENGTH, &sessionKeyId, true);

    AuthACLInfo aclInfo;
    int32_t result = SetAclInfo(&aclInfo);
    ASSERT_EQ(result, SOFTBUS_OK);
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, SoftBusGetSysTimeMs).WillRepeatedly(Return(12345));
    UpdateAssetSessionKeyByAcl(&aclInfo, keyBuf, SESSION_KEY_LENGTH, &sessionKeyId, true);

    aclInfo.isServer = false;
    UpdateAssetSessionKeyByAcl(&aclInfo, keyBuf, SESSION_KEY_LENGTH, &sessionKeyId, false);
    EXPECT_EQ(sessionKeyId, TEST_SESSION_KEY_ID);
}

/*
 * @tc.name: GET_ACCESS_UK_ID_BY_GROUP_SHARE_TEST_001
 * @tc.desc: Verify GetAccessUkIdByGroupShare handles invalid parameters and acl failures.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_ACCESS_UK_ID_BY_GROUP_SHARE_TEST_001, TestSize.Level1)
{
    AuthACLInfo aclInfo;
    int32_t result = SetAclInfo(&aclInfo);
    ASSERT_EQ(result, SOFTBUS_OK);
    int32_t ukId = 0;
    uint64_t time = 0;
    int32_t ret = GetAccessUkIdByGroupShare(nullptr, &ukId, &time);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetAccessUkIdByGroupShare(&aclInfo, nullptr, &time);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetAccessUkIdByGroupShare(&aclInfo, &ukId, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, CheckAclInfoIsAccesser).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
    ret = GetAccessUkIdByGroupShare(&aclInfo, &ukId, &time);
    EXPECT_EQ(ret, SOFTBUS_AUTH_ACL_NOT_FOUND);
}

/*
 * @tc.name: IS_SK_ID_INVALID_TEST_001
 * @tc.desc: Verify IsSKIdInvalid validates input parameters.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SK_ID_INVALID_TEST_001, TestSize.Level1)
{
    char accountHash[SHA_256_HEX_HASH_LEN] = { 0 };
    char udidShortHash[CUST_UDID_LEN + 1] = { 0 };
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 'a', SHA_256_HEX_HASH_LEN - 1);
    (void)memset_s(udidShortHash, CUST_UDID_LEN, 'b', CUST_UDID_LEN);
    bool ret = IsSKIdInvalid(TEST_SESSION_KEY_ID, nullptr, udidShortHash, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
    ret = IsSKIdInvalid(TEST_SESSION_KEY_ID, accountHash, nullptr, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
    udidShortHash[CUST_UDID_LEN - 1] = '\0';
    ret = IsSKIdInvalid(TEST_SESSION_KEY_ID, accountHash, udidShortHash, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
    (void)memset_s(udidShortHash, sizeof(udidShortHash), 'b', CUST_UDID_LEN);
    accountHash[0] = '\0';
    ret = IsSKIdInvalid(TEST_SESSION_KEY_ID, accountHash, udidShortHash, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
    (void)memset_s(accountHash, SHA_256_HEX_HASH_LEN, 'a', SHA_256_HEX_HASH_LEN - 1);
    ret = IsSKIdInvalid(TEST_SESSION_KEY_ID, accountHash, udidShortHash, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: LNN_NOTIFY_COMMAND_TO_DM_AUTH_PASSED_TEST_001
 * @tc.desc: Verify LnnNotifyCommandToDmAuthPassed always returns SOFTBUS_NOT_IMPLEMENT.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, LNN_NOTIFY_COMMAND_TO_DM_AUTH_PASSED_TEST_001, TestSize.Level1)
{
    int32_t ret = LnnNotifyCommandToDmAuthPassed(TEST_UDID, TEST_USER_ID_ONE, "credId");
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
}

/*
 * @tc.name: DEL_SESSION_KEY_PROFILE_TEST_001
 * @tc.desc: Verify DelSessionKeyProfile returns when user id query fails.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, DEL_SESSION_KEY_PROFILE_TEST_001, TestSize.Level1)
{
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, JudgeDeviceTypeAndGetOsAccountIds).WillOnce(Return(-1));
    EXPECT_NO_FATAL_FAILURE(DelSessionKeyProfile(TEST_SESSION_KEY_ID));
}

/*
 * @tc.name: IS_TRUSTED_DEVICE_FROM_ACCESS_TEST_004
 * @tc.desc: Verify IsTrustedDeviceFromAccess returns false when ACL query returns no data.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_TRUSTED_DEVICE_FROM_ACCESS_TEST_004, TestSize.Level1)
{
    const char *accountHash = "8bb0cf6eb9b17d0f";
    bool ret = IsTrustedDeviceFromAccess(accountHash, TEST_UDID, TEST_USER_ID_ONE);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: GET_ACCESS_UK_BY_UK_ID_TEST_002
 * @tc.desc: Verify GetAccessUkByUkId returns ACL_NOT_FOUND when no profile matches the key id.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_ACCESS_UK_BY_UK_ID_TEST_002, TestSize.Level1)
{
    uint8_t uk[SESSION_KEY_LENGTH] = { 0 };
    int32_t ret = GetAccessUkByUkId(TEST_SESSION_KEY_ID, uk, SESSION_KEY_LENGTH);
    EXPECT_EQ(ret, SOFTBUS_AUTH_ACL_NOT_FOUND);
}

/*
 * @tc.name: IS_TRUST_DEVICE_TEST_004
 * @tc.desc: Verify IsTrustDevice returns true when ACL profile matches device hash.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_TRUST_DEVICE_TEST_004, TestSize.Level1)
{
    std::vector<OHOS::DistributedDeviceProfile::AccessControlProfile> trustDevices;
    const char *deviceIdHash = "8bb0cf6eb9b17d0f";
    const char *anonyDeviceIdHash = "anonyDeviceIdHash";
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    uint32_t bindType = (uint32_t)OHOS::DistributedDeviceProfile::BindType::SHARE;
    aclProfile.SetBindType(bindType);
    uint32_t deviceIdType = (uint32_t)OHOS::DistributedDeviceProfile::DeviceIdType::UDID;
    aclProfile.SetDeviceIdType(deviceIdType);
    std::string deviceId = "1234567890";
    aclProfile.SetTrustDeviceId(deviceId);
    int32_t status = (int32_t)OHOS::DistributedDeviceProfile::Status::ACTIVE;
    aclProfile.SetStatus(status);
    int32_t userId = TEST_USER_ID_ONE;
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(deviceId);
    aclProfile.SetAccessee(accessee);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserUserId(userId);
    aclProfile.SetAccesser(accesser);
    trustDevices.push_back(aclProfile);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Invoke(MockGetAllForegroundAccountIds));
    EXPECT_CALL(mock, SoftBusGenerateStrHash).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ConvertBytesToHexString).WillRepeatedly(Invoke(WriteFixedHexString));
#ifdef DSOFTBUS_FEATURE_MULTI_FOREGROUND_USER
    EXPECT_CALL(mock, GetOsAccountUidByUserId).WillRepeatedly(Return(SOFTBUS_OK));
#endif
    bool result = IsTrustDevice(trustDevices, deviceIdHash, anonyDeviceIdHash, false);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: INSERT_USER_KEY_TO_UK_CACHE_TEST_001
 * @tc.desc: Verify InsertUserKeyToUKCache succeeds for server side ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, INSERT_USER_KEY_TO_UK_CACHE_TEST_001, TestSize.Level1)
{
    AuthACLInfo aclInfo;
    int32_t ret = SetAclInfo(&aclInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetUserKeyByUkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, AuthInsertUserKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(InsertUserKeyToUKCache(&aclInfo, TEST_SESSION_KEY_ID, 0, true, DP_BIND_TYPE_SHARE));
}

/*
 * @tc.name: INSERT_USER_KEY_TO_UK_CACHE_TEST_002
 * @tc.desc: Verify InsertUserKeyToUKCache succeeds for non-server side ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, INSERT_USER_KEY_TO_UK_CACHE_TEST_002, TestSize.Level1)
{
    AuthACLInfo aclInfo;
    int32_t ret = SetAclInfo(&aclInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    aclInfo.isServer = false;
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetUserKeyByUkId).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, AuthInsertUserKey).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(InsertUserKeyToUKCache(&aclInfo, TEST_SESSION_KEY_ID, 0, false, DP_BIND_TYPE_SHARE));
}

/*
 * @tc.name: IS_LOCAL_ACCOUNT_MATCH_ANY_FOREGROUND_USER_TEST_001
 * @tc.desc: Verify IsLocalAccountMatchAnyForegroundUser matches local account hash.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_LOCAL_ACCOUNT_MATCH_ANY_FOREGROUND_USER_TEST_001, TestSize.Level1)
{
    const char *accountId = "abcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890";
    AuthDeviceProfileExtraInterfaceMock mock;
#ifdef DSOFTBUS_FEATURE_MULTI_FOREGROUND_USER
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Invoke(MockGetAllForegroundAccountIds));
    int64_t accountIdVal = TEST_ACCOUNT_ID;
    EXPECT_CALL(mock, LnnGetAccountIdByUserId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(accountIdVal), Return(SOFTBUS_OK)));
#else
    EXPECT_CALL(mock, LnnGetLocalByteInfo).WillRepeatedly(Return(SOFTBUS_OK));
#endif
    EXPECT_CALL(mock, ConvertBytesToHexString).WillRepeatedly(Invoke(WriteAccountHexString));
    bool result = IsLocalAccountMatchAnyForegroundUser(accountId);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: IS_MATCH_ANY_FOREGROUND_USER_ID_TEST_001
 * @tc.desc: Verify IsMatchAnyForegroundUserId returns true when peer/local UDIDs and user IDs match.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_MATCH_ANY_FOREGROUND_USER_ID_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string peerUdid = "peerUdid123";
    std::string localUdid = "localUdid123";
    int32_t peerUserId = TEST_USER_ID_TWO;
    aclProfile.SetTrustDeviceId(peerUdid);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(peerUdid);
    accessee.SetAccesseeUserId(peerUserId);
    aclProfile.SetAccessee(accessee);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(localUdid);
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    aclProfile.SetAccesser(accesser);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Invoke(MockGetAllForegroundAccountIds));
    bool result = IsMatchAnyForegroundUserId(aclProfile, peerUdid, localUdid, peerUserId);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: IS_POINT_TO_POINT_ACL_MATCHED_TEST_001
 * @tc.desc: Verify IsPointToPointAclMatched returns true for a valid point-to-point ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_POINT_TO_POINT_ACL_MATCHED_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string peerUdid = "peerUdid123";
    std::string localUdid = "localUdid123";
    int32_t localUserId = TEST_USER_ID_ONE;
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::POINT_TO_POINT);
    aclProfile.SetDeviceIdType((uint32_t)OHOS::DistributedDeviceProfile::DeviceIdType::UDID);
    aclProfile.SetTrustDeviceId(peerUdid);
    aclProfile.SetStatus((uint32_t)OHOS::DistributedDeviceProfile::Status::ACTIVE);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(peerUdid);
    aclProfile.SetAccessee(accessee);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(localUdid);
    accesser.SetAccesserUserId(localUserId);
    aclProfile.SetAccesser(accesser);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, GetOsAccountUidByUserId).WillRepeatedly(Return(SOFTBUS_OK));
    bool result = IsPointToPointAclMatched(aclProfile, localUserId, peerUdid.c_str());
    EXPECT_TRUE(result);
}

/*
 * @tc.name: IS_POINT_TO_POINT_ACL_MATCHED_TEST_002
 * @tc.desc: Verify IsPointToPointAclMatched returns false for mismatched ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_POINT_TO_POINT_ACL_MATCHED_TEST_002, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::SAME_ACCOUNT);
    bool result = IsPointToPointAclMatched(aclProfile, TEST_USER_ID_ONE, TEST_UDID);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: IS_SAME_ACCOUNT_ACL_MATCHED_TEST_001
 * @tc.desc: Verify IsSameAccountAclMatched returns true for a valid same-account ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SAME_ACCOUNT_ACL_MATCHED_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string peerUdid = "peerUdid123";
    std::string localUdid = "localUdid123";
    int32_t localUserId = TEST_USER_ID_ONE;
    int32_t expectAccesseeUserId = TEST_USER_ID_TWO;
    aclProfile.SetDeviceIdType((uint32_t)OHOS::DistributedDeviceProfile::DeviceIdType::UDID);
    aclProfile.SetTrustDeviceId(peerUdid);
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::SAME_ACCOUNT);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(localUdid);
    accesser.SetAccesserUserId(localUserId);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(peerUdid);
    accessee.SetAccesseeUserId(expectAccesseeUserId);
    aclProfile.SetAccessee(accessee);

    bool result = IsSameAccountAclMatched(aclProfile, peerUdid, localUserId, localUdid, expectAccesseeUserId);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: IS_SAME_ACCOUNT_ACL_MATCHED_TEST_002
 * @tc.desc: Verify IsSameAccountAclMatched returns false for mismatched same-account ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SAME_ACCOUNT_ACL_MATCHED_TEST_002, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::POINT_TO_POINT);
    bool result = IsSameAccountAclMatched(aclProfile, TEST_UDID, TEST_USER_ID_ONE, TEST_UDID, TEST_USER_ID_TWO);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: COMPARE_ASSET_ACL_GROUP_SHARE_TEST_001
 * @tc.desc: Verify CompareAssetAclGroupShare returns true for a matching group share ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COMPARE_ASSET_ACL_GROUP_SHARE_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::SHARE);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId("ab");
    accesser.SetAccesserAccountId("ef");
    accesser.SetAccesserUserId(TEST_SOURCE_USER_ID);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId("cd");
    accessee.SetAccesseeAccountId("gh");
    accessee.SetAccesseeUserId(TEST_SINK_USER_ID);
    aclProfile.SetAccessee(accessee);

    AuthACLInfo aclInfo;
    int32_t ret = SetAclInfo(&aclInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool result = CompareAssetAclGroupShare(aclProfile, &aclInfo);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: COMPARE_ASSET_ACL_GROUP_SHARE_TEST_002
 * @tc.desc: Verify CompareAssetAclGroupShare returns false for mismatched group share ACL.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COMPARE_ASSET_ACL_GROUP_SHARE_TEST_002, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::SAME_ACCOUNT);
    AuthACLInfo aclInfo;
    int32_t ret = SetAclInfo(&aclInfo);
    ASSERT_EQ(ret, SOFTBUS_OK);
    bool result = CompareAssetAclGroupShare(aclProfile, &aclInfo);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: IS_SHARE_ACCOUNT_INFO_TEST_001
 * @tc.desc: Verify IsShareAccountInfo handles equal, default, and valid different accounts.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SHARE_ACCOUNT_INFO_TEST_001, TestSize.Level1)
{
    bool result = IsShareAccountInfo("account1", "account1");
    EXPECT_FALSE(result);
    result = IsShareAccountInfo("ohosAnonymousUid", "account2");
    EXPECT_FALSE(result);
    result = IsShareAccountInfo("account1", "ohosAnonymousUid");
    EXPECT_FALSE(result);
    result = IsShareAccountInfo("account1", "account2");
    EXPECT_TRUE(result);
}

/*
 * @tc.name: COPY_ACL_INFO_TEST_001
 * @tc.desc: Verify CopyAclInfo successfully copies ACL info.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COPY_ACL_INFO_TEST_001, TestSize.Level1)
{
    SoftBusAclInfo inBuf;
    SoftBusAclInfo outBuf;
    (void)memset_s(&inBuf, sizeof(SoftBusAclInfo), 0, sizeof(SoftBusAclInfo));
    (void)memset_s(&outBuf, sizeof(SoftBusAclInfo), 0, sizeof(SoftBusAclInfo));
    int32_t ret = strcpy_s(inBuf.udid, UDID_BUF_LEN, TEST_UDID);
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(inBuf.accountUid, ACCOUNT_UID_STR_LEN, "accountUid");
    EXPECT_EQ(ret, EOK);
    CopyAclInfo(&inBuf, &outBuf, "credId");
    EXPECT_EQ(outBuf.userId, inBuf.userId);
    EXPECT_STREQ(outBuf.udid, TEST_UDID);
}

/*
 * @tc.name: COPY_ACL_INFO_TEST_002
 * @tc.desc: Verify CopyAclInfo handles string copy failure.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COPY_ACL_INFO_TEST_002, TestSize.Level1)
{
    SoftBusAclInfo inBuf;
    SoftBusAclInfo outBuf;
    (void)memset_s(&inBuf, sizeof(SoftBusAclInfo), 0, sizeof(SoftBusAclInfo));
    (void)memset_s(&outBuf, sizeof(SoftBusAclInfo), 0, sizeof(SoftBusAclInfo));
    std::string longCredId(CRED_ID_STR_LEN + 1, 'a');
    EXPECT_NO_FATAL_FAILURE(CopyAclInfo(&inBuf, &outBuf, longCredId.c_str()));
    EXPECT_EQ(strlen(outBuf.credId), 0U);
}

/*
 * @tc.name: GET_STRING_HASH_TEST_001
 * @tc.desc: Verify GetStringHash returns error when SoftBusGenerateStrHash fails.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_STRING_HASH_TEST_001, TestSize.Level1)
{
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, SoftBusGenerateStrHash).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    char hashStrBuf[CUST_UDID_LEN + 1] = { 0 };
    int32_t ret = GetStringHash(TEST_UDID, hashStrBuf, CUST_UDID_LEN);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_GENERATE_STR_HASH_ERR);
}

/*
 * @tc.name: GET_STRING_HASH_TEST_002
 * @tc.desc: Verify GetStringHash returns error when ConvertBytesToHexString fails.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, GET_STRING_HASH_TEST_002, TestSize.Level1)
{
    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, SoftBusGenerateStrHash).WillOnce(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ConvertBytesToHexString).WillOnce(Return(SOFTBUS_INVALID_PARAM));
    char hashStrBuf[CUST_UDID_LEN + 1] = { 0 };
    int32_t ret = GetStringHash(TEST_UDID, hashStrBuf, CUST_UDID_LEN);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_BYTES_TO_HEX_STR_ERR);
}

/*
 * @tc.name: DUMP_ACCOUNT_ID_TEST_001
 * @tc.desc: Verify DumpAccountId logs account IDs without failure.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, DUMP_ACCOUNT_ID_TEST_001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(DumpAccountId(TEST_ACCOUNT_ID, TEST_ACCOUNT_ID + 1));
}

/*
 * @tc.name: COMPARE_ACL_WITH_PEER_DEVICE_INFO_TEST_003
 * @tc.desc: Verify CompareAclWithPeerDeviceInfo returns true when account and user IDs match.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, COMPARE_ACL_WITH_PEER_DEVICE_INFO_TEST_003, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string peerUdid = "peerUdid123";
    std::string localUdid = "localUdid123";
    const char *peerAccountHash = "abcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890";
    int32_t peerUserId = TEST_USER_ID_ONE;
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(localUdid);
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    accesser.SetAccesserAccountId(peerAccountHash);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(peerUdid);
    accessee.SetAccesseeUserId(peerUserId);
    accessee.SetAccesseeAccountId(peerAccountHash);
    aclProfile.SetAccessee(accessee);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetLocalStrInfo)
        .WillRepeatedly(DoAll(
            SetArrayArgument<1>(localUdid.c_str(), localUdid.c_str() + localUdid.length() + 1), Return(SOFTBUS_OK)));
    EXPECT_CALL(mock, LnnGetLocalByteInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ConvertBytesToHexString).WillRepeatedly(Invoke(WriteAccountHexString));
    EXPECT_CALL(mock, GetAllForegroundAccountIds).WillRepeatedly(Invoke(MockGetAllForegroundAccountIds));
#ifdef DSOFTBUS_FEATURE_MULTI_FOREGROUND_USER
    int64_t accountIdVal = TEST_ACCOUNT_ID;
    EXPECT_CALL(mock, LnnGetAccountIdByUserId)
        .WillRepeatedly(DoAll(SetArgPointee<1>(accountIdVal), Return(SOFTBUS_OK)));
#endif
    bool result = CompareAclWithPeerDeviceInfo(aclProfile, peerAccountHash, peerUdid.c_str(), peerUserId);
    EXPECT_TRUE(result);
}

/*
 * @tc.name: IS_SK_ID_INVALID_INNER_TEST_001
 * @tc.desc: Verify IsSKIdInvalidInner returns false when accesser session key matches.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SK_ID_INVALID_INNER_TEST_001, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string sourceDeviceId = "1234567890";
    std::string sourceAccountId = "account1";
    std::string sinkDeviceId = "0987654321";
    std::string sinkAccountId = "account2";
    int32_t sessionKeyId = TEST_SESSION_KEY_ID;
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(sourceDeviceId);
    accesser.SetAccesserAccountId(sourceAccountId);
    accesser.SetAccesserSessionKeyId(sessionKeyId);
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(sinkDeviceId);
    accessee.SetAccesseeAccountId(sinkAccountId);
    accessee.SetAccesseeUserId(TEST_USER_ID_TWO);
    aclProfile.SetAccessee(accessee);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, SoftBusGenerateStrHash).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ConvertBytesToHexString).WillRepeatedly(Invoke(WriteFixedHexString));
    bool result =
        IsSKIdInvalidInner(sessionKeyId, sinkAccountId.c_str(), "8bb0cf6eb9b17d0f", TEST_USER_ID_TWO, aclProfile);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: IS_SK_ID_INVALID_INNER_TEST_002
 * @tc.desc: Verify IsSKIdInvalidInner returns false when accessee session key matches.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, IS_SK_ID_INVALID_INNER_TEST_002, TestSize.Level1)
{
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    std::string sourceDeviceId = "1234567890";
    std::string sourceAccountId = "account1";
    std::string sinkDeviceId = "0987654321";
    std::string sinkAccountId = "account2";
    int32_t sessionKeyId = TEST_SESSION_KEY_ID;
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId(sourceDeviceId);
    accesser.SetAccesserAccountId(sourceAccountId);
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    aclProfile.SetAccesser(accesser);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(sinkDeviceId);
    accessee.SetAccesseeAccountId(sinkAccountId);
    accessee.SetAccesseeSessionKeyId(sessionKeyId);
    accessee.SetAccesseeUserId(TEST_USER_ID_TWO);
    aclProfile.SetAccessee(accessee);

    AuthDeviceProfileExtraInterfaceMock mock;
    EXPECT_CALL(mock, SoftBusGenerateStrHash).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, ConvertBytesToHexString).WillRepeatedly(Invoke(WriteFixedHexString));
    bool result =
        IsSKIdInvalidInner(sessionKeyId, sourceAccountId.c_str(), "8bb0cf6eb9b17d0f", TEST_USER_ID_ONE, aclProfile);
    EXPECT_FALSE(result);
}

/*
 * @tc.name: SELECT_ALL_ACL_COLLECT_DEVICES_TEST_001
 * @tc.desc: Verify SelectAllAclCollectDevices and g_selectAllAclFillResult collect trusted devices.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, SELECT_ALL_ACL_COLLECT_DEVICES_TEST_001, TestSize.Level1)
{
#ifndef DSOFTBUS_FEATURE_MULTI_FOREGROUND_USER
    std::vector<OHOS::DistributedDeviceProfile::AccessControlProfile> aclProfiles;
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetDeviceIdType((uint32_t)OHOS::DistributedDeviceProfile::DeviceIdType::UDID);
    aclProfile.SetTrustDeviceId(TEST_UDID);
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::POINT_TO_POINT);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(TEST_UDID);
    aclProfile.SetAccessee(accessee);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId("localUdid");
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    aclProfile.SetAccesser(accesser);
    aclProfiles.push_back(aclProfile);

    int32_t userIds[] = { TEST_USER_ID_ONE };
    std::unordered_set<std::string> deviceSet;
    SelectAllAclCollectDevices(aclProfiles, userIds, sizeof(userIds) / sizeof(userIds[0]), deviceSet);
    EXPECT_EQ(deviceSet.size(), 1U);

    TrustedInfo *trustedInfoArray = nullptr;
    uint32_t num = 0;
    int32_t ret = g_selectAllAclFillResult(deviceSet, &trustedInfoArray, &num);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(num, 1U);
    if (trustedInfoArray != nullptr) {
        SoftBusFree(trustedInfoArray);
    }
#else
    GTEST_SKIP() << "SELECT_ALL_ACL_COLLECT_DEVICES_TEST_001 skipped in multi-foreground-user build";
#endif
}

/*
 * @tc.name: SELECT_ALL_ACL_COLLECT_BY_USER_TEST_001
 * @tc.desc: Verify SelectAllAclCollectByUser, IsDeviceInList and g_selectAllAclFillResultByUser collect devices.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthDeviceProfileExtraTest, SELECT_ALL_ACL_COLLECT_BY_USER_TEST_001, TestSize.Level1)
{
#ifdef DSOFTBUS_FEATURE_MULTI_FOREGROUND_USER
    std::vector<OHOS::DistributedDeviceProfile::AccessControlProfile> aclProfiles;
    OHOS::DistributedDeviceProfile::AccessControlProfile aclProfile;
    aclProfile.SetDeviceIdType((uint32_t)OHOS::DistributedDeviceProfile::DeviceIdType::UDID);
    aclProfile.SetTrustDeviceId(TEST_UDID);
    aclProfile.SetBindType((uint32_t)OHOS::DistributedDeviceProfile::BindType::POINT_TO_POINT);
    DistributedDeviceProfile::Accessee accessee;
    accessee.SetAccesseeDeviceId(TEST_UDID);
    aclProfile.SetAccessee(accessee);
    DistributedDeviceProfile::Accesser accesser;
    accesser.SetAccesserDeviceId("localUdid");
    accesser.SetAccesserUserId(TEST_USER_ID_ONE);
    aclProfile.SetAccesser(accesser);
    aclProfiles.push_back(aclProfile);

    int32_t userIds[] = { TEST_USER_ID_ONE };
    std::vector<std::pair<std::string, int32_t>> deviceList;
    SelectAllAclCollectByUser(aclProfiles, userIds, sizeof(userIds) / sizeof(userIds[0]), deviceList);
    EXPECT_EQ(deviceList.size(), 1U);
    EXPECT_TRUE(IsDeviceInList(deviceList, TEST_UDID, TEST_USER_ID_ONE));

    TrustedInfo *trustedInfoArray = nullptr;
    uint32_t num = 0;
    int32_t ret = g_selectAllAclFillResultByUser(deviceList, &trustedInfoArray, &num);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(num, 1U);
    if (trustedInfoArray != nullptr) {
        SoftBusFree(trustedInfoArray);
    }
#else
    GTEST_SKIP() << "SELECT_ALL_ACL_COLLECT_BY_USER_TEST_001 skipped in non-multi-foreground-user build";
#endif
}

} // namespace OHOS
