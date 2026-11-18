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
#include <securec.h>

#include "auth_session_json.c"
#include "auth_pre_link_json_mock.h"
#include "softbus_adapter_errcode.h"

namespace OHOS {
using namespace testing;
using namespace testing::ext;
constexpr int32_t TEST_FD = 123;

class AuthPreLinkJsonTest : public testing::Test {
};

static JsonObj *CreatePreLinkNodeJson()
{
    JsonObj *obj = JSON_CreateObject();
    if (obj == nullptr) {
        return nullptr;
    }
    EXPECT_TRUE(JSON_AddStringToObject(obj, CMD_TAG, CMD_GET_AUTH_INFO));
    EXPECT_TRUE(JSON_AddStringToObject(obj, DATA_TAG, "uuidtest"));
    EXPECT_TRUE(JSON_AddStringToObject(obj, DEVICE_ID_TAG, "udidtest"));
    EXPECT_TRUE(JSON_AddInt32ToObject(obj, DATA_BUF_SIZE_TAG, PACKET_SIZE));
    EXPECT_TRUE(JSON_AddInt32ToObject(obj, EXCHANGE_ID_TYPE, EXCHANGE_UDID));
    EXPECT_TRUE(JSON_AddBoolToObject(obj, AUTH_PRELINK_NODE, true));
    return obj;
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
    int64_t authSeq = 1;
    AuthSessionInfo info = {};
    info.connInfo.type = AUTH_LINK_TYPE_WIFI;
    info.isServer = true;
    info.isConnectServer = true;
    info.requestId = 555;
    JsonObj *obj = CreatePreLinkNodeJson();
    ASSERT_NE(obj, nullptr);
    char *msg = JSON_PrintUnformatted(obj);
    ASSERT_NE(msg, nullptr);
    AuthPreLinkJsonInterfaceMock mock;
    EXPECT_CALL(mock, GetFd(_)).Times(0);
    EXPECT_CALL(mock, AddToAuthPreLinkList(_, _, _)).Times(0);
    int32_t ret = UnpackDeviceIdJson(msg, strlen(msg), &info, authSeq);
    EXPECT_EQ(ret, SOFTBUS_OK);
    JSON_Free(msg);
    JSON_Delete(obj);
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_002
 * @tc.desc: UnPackAuthPreLinkNode rejects prelink flag when session is not server side.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_002, TestSize.Level1)
{
    int64_t authSeq = 1;
    AuthSessionInfo info = {};
    info.connInfo.type = AUTH_LINK_TYPE_SESSION_KEY;
    info.isServer = false;
    info.isConnectServer = true;
    info.requestId = 555;
    JsonObj *obj = CreatePreLinkNodeJson();
    ASSERT_NE(obj, nullptr);
    char *msg = JSON_PrintUnformatted(obj);
    ASSERT_NE(msg, nullptr);
    AuthPreLinkJsonInterfaceMock mock;
    EXPECT_CALL(mock, GetFd(_)).Times(0);
    EXPECT_CALL(mock, AddToAuthPreLinkList(_, _, _)).Times(0);
    int32_t ret = UnpackDeviceIdJson(msg, strlen(msg), &info, authSeq);
    EXPECT_EQ(ret, SOFTBUS_OK);
    JSON_Free(msg);
    JSON_Delete(obj);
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
    int64_t authSeq = 1;
    AuthSessionInfo info = {};
    info.connInfo.type = AUTH_LINK_TYPE_SESSION_KEY;
    info.isServer = true;
    info.isConnectServer = true;
    info.requestId = 555;
    JsonObj *obj = CreatePreLinkNodeJson();
    ASSERT_NE(obj, nullptr);
    char *msg = JSON_PrintUnformatted(obj);
    ASSERT_NE(msg, nullptr);
    AuthPreLinkJsonInterfaceMock mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(-1));
    EXPECT_CALL(mock, AddToAuthPreLinkList(_, _, _)).Times(0);
    int32_t ret = UnpackDeviceIdJson(msg, strlen(msg), &info, authSeq);
    EXPECT_EQ(ret, SOFTBUS_OK);
    JSON_Free(msg);
    JSON_Delete(obj);
}

/*
 * @tc.name: UNPACK_AUTH_PRE_LINK_NODE_TEST_004
 * @tc.desc: UnPackAuthPreLinkNode adds prelink node on valid SESSION_KEY server side.
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(AuthPreLinkJsonTest, UNPACK_AUTH_PRE_LINK_NODE_TEST_004, TestSize.Level1)
{
    int64_t authSeq = 1;
    AuthSessionInfo info = {};
    info.connInfo.type = AUTH_LINK_TYPE_SESSION_KEY;
    info.isServer = true;
    info.isConnectServer = true;
    info.requestId = 555;
    JsonObj *obj = CreatePreLinkNodeJson();
    ASSERT_NE(obj, nullptr);
    char *msg = JSON_PrintUnformatted(obj);
    ASSERT_NE(msg, nullptr);
    AuthPreLinkJsonInterfaceMock mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(TEST_FD));
    EXPECT_CALL(mock, AddToAuthPreLinkList(555, TEST_FD, nullptr)).WillOnce(Return(SOFTBUS_OK));
    int32_t ret = UnpackDeviceIdJson(msg, strlen(msg), &info, authSeq);
    EXPECT_EQ(ret, SOFTBUS_OK);
    JSON_Free(msg);
    JSON_Delete(obj);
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
    int64_t authSeq = 1;
    AuthSessionInfo info = {};
    info.connInfo.type = AUTH_LINK_TYPE_SESSION_KEY;
    info.isServer = true;
    info.isConnectServer = true;
    info.requestId = 555;
    JsonObj *obj = CreatePreLinkNodeJson();
    ASSERT_NE(obj, nullptr);
    char *msg = JSON_PrintUnformatted(obj);
    ASSERT_NE(msg, nullptr);
    AuthPreLinkJsonInterfaceMock mock;
    EXPECT_CALL(mock, GetFd(_)).WillOnce(Return(TEST_FD));
    EXPECT_CALL(mock, AddToAuthPreLinkList(555, TEST_FD, nullptr))
        .WillOnce(Return(SOFTBUS_AUTH_PRE_LINK_INSTANCE_FULL));
    int32_t ret = UnpackDeviceIdJson(msg, strlen(msg), &info, authSeq);
    EXPECT_EQ(ret, SOFTBUS_OK);
    JSON_Free(msg);
    JSON_Delete(obj);
}
} // namespace OHOS
