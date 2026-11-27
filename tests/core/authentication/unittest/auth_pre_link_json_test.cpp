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

#include <gtest/gtest.h>
#include <securec.h>

#include "auth_session_json.c"
#include "auth_pre_link_json_mock.h"
#include "softbus_adapter_errcode.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;
constexpr int32_t TEST_FD = 123;
constexpr uint32_t TEST_REQUEST_ID = 555;
constexpr int64_t TEST_AUTH_SEQ = 1;

class AuthPreLinkJsonTest : public testing::Test {
};

static void SetSessionInfo(AuthSessionInfo *info, AuthLinkType type, bool isServer, bool isConnectServer)
{
    info->connInfo.type = type;
    info->isServer = isServer;
    info->isConnectServer = isConnectServer;
    info->requestId = TEST_REQUEST_ID;
}

static void UnpackPreLinkNodeJson(const char *cmd, bool withPreLinkNode, AuthSessionInfo *info)
{
    JsonObj *obj = JSON_CreateObject();
    ASSERT_NE(obj, nullptr);
    EXPECT_TRUE(JSON_AddStringToObject(obj, CMD_TAG, cmd));
    EXPECT_TRUE(JSON_AddStringToObject(obj, DATA_TAG, "uuidtest"));
    EXPECT_TRUE(JSON_AddStringToObject(obj, DEVICE_ID_TAG, "udidtest"));
    EXPECT_TRUE(JSON_AddInt32ToObject(obj, DATA_BUF_SIZE_TAG, PACKET_SIZE));
    EXPECT_TRUE(JSON_AddInt32ToObject(obj, EXCHANGE_ID_TYPE, EXCHANGE_UDID));
    if (withPreLinkNode) {
        EXPECT_TRUE(JSON_AddBoolToObject(obj, AUTH_PRELINK_NODE, true));
    }
    char *msg = JSON_PrintUnformatted(obj);
    JSON_Delete(obj);
    ASSERT_NE(msg, nullptr);
    EXPECT_EQ(UnpackDeviceIdJson(msg, strlen(msg), info, TEST_AUTH_SEQ), SOFTBUS_OK);
    JSON_Free(msg);
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_001
 * @tc.desc: UnPackAuthPreLinkNode rejects prelink flag when connType is not SESSION_KEY.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_001, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_WIFI, true, true));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_GET_AUTH_INFO, true, &info));
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_002
 * @tc.desc: UnPackAuthPreLinkNode rejects prelink flag when isConnectServer is false, regardless of isServer.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_002, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_SESSION_KEY, true, false));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_RET_AUTH_INFO, true, &info));
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_003
 * @tc.desc: UnPackAuthPreLinkNode rejects prelink flag when fd is invalid.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_003, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_SESSION_KEY, true, true));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(-1));
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_GET_AUTH_INFO, true, &info));
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_004
 * @tc.desc: UnPackAuthPreLinkNode adds prelink node on valid SESSION_KEY when isConnectServer is true,
 *           even if isServer is false.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_004, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_SESSION_KEY, false, true));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(TEST_FD));
    EXPECT_CALL(mock, AddToAuthPreLinkList(TEST_REQUEST_ID, TEST_FD, nullptr)).WillOnce(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_GET_AUTH_INFO, true, &info));
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_005
 * @tc.desc: UnPackAuthPreLinkNode handles AddToAuthPreLinkList failure gracefully.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_005, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_SESSION_KEY, true, true));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(TEST_FD));
    EXPECT_CALL(mock, AddToAuthPreLinkList(TEST_REQUEST_ID, TEST_FD, nullptr))
        .WillOnce(Return(SOFTBUS_AUTH_PRE_LINK_INSTANCE_FULL));
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_GET_AUTH_INFO, true, &info));
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_006
 * @tc.desc: UnPackAuthPreLinkNode skips prelink handling when AUTH_PRELINK_NODE flag is absent.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_006, TestSize.Level1)
{
    AuthSessionInfo info;
    (void)memset_s(&info, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    EXPECT_NO_FATAL_FAILURE(SetSessionInfo(&info, AUTH_LINK_TYPE_SESSION_KEY, true, true));
    StrictMock<AuthPreLinkJsonInterfaceMock> mock;
    EXPECT_NO_FATAL_FAILURE(UnpackPreLinkNodeJson(CMD_GET_AUTH_INFO, false, &info));
}
} // namespace OHOS
