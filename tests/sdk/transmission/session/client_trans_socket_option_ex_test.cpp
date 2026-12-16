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

#include <gtest/gtest.h>
#include <securec.h>

#include "client_trans_socket_option.c"
#include "softbus_error_code.h"

using namespace testing::ext;

namespace OHOS {
#define TEST_OPT_VALUE       100
#define TEST_MAX_IDLE_TIME   100

class TransClientSocketOptionExTest : public testing::Test {
public:
    TransClientSocketOptionExTest() {}
    ~TransClientSocketOptionExTest() {}
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
    void SetUp() override {}
    void TearDown() override {}
};

/*
 * @tc.name: TransSetEdcaTest001
 * @tc.desc: socket<=0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest001, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest002
 * @tc.desc: NULL optValue returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest002, TestSize.Level1)
{
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, NULL, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest003
 * @tc.desc: optValueSize < sizeof(EdcaParam) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest003, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, 1);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest004
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest004, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_KERNEL, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest005
 * @tc.desc: scene < EDCA_SCENE_DATA_CLONE returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest005, TestSize.Level1)
{
    EdcaParam edca = { .scene = static_cast<EdcaScene>(-1), .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest006
 * @tc.desc: scene >= EDCA_SCENE_BUTT returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest006, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_BUTT, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest007
 * @tc.desc: level < EDCA_LEVEL_DISABLE returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest007, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = static_cast<EdcaLevel>(-1) };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest008
 * @tc.desc: level >= EDCA_LEVEL_BUTT returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest008, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_BUTT };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransSetEdcaTest009
 * @tc.desc: valid params forward to ClientSetEdcaBySocket (returns error since no session).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetEdcaTest009, TestSize.Level1)
{
    EdcaParam edca = { .scene = EDCA_SCENE_DATA_CLONE, .level = EDCA_LEVEL_SEMI };
    int32_t ret = TransSetEdca(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_EDCA, &edca, sizeof(EdcaParam));
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransGetSocketMaxBufferLenTest001
 * @tc.desc: socket <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSocketMaxBufferLenTest001, TestSize.Level1)
{
    uint32_t maxBuffer = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSocketMaxBufferLen(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &maxBuffer, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetSocketMaxBufferLen(-1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &maxBuffer, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetSocketMaxBufferLenTest002
 * @tc.desc: valid socket forwards to GetMaxBufferLenBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSocketMaxBufferLenTest002, TestSize.Level1)
{
    uint32_t maxBuffer = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSocketMaxBufferLen(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &maxBuffer, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetSocketMaxIdleTimeTest001
 * @tc.desc: socket <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSocketMaxIdleTimeTest001, TestSize.Level1)
{
    uint32_t maxIdleTime = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSocketMaxIdleTime(0, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetSocketMaxIdleTime(-1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetSocketMaxIdleTimeTest002
 * @tc.desc: valid socket forwards to GetMaxIdleTimeBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSocketMaxIdleTimeTest002, TestSize.Level1)
{
    uint32_t maxIdleTime = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSocketMaxIdleTime(1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetSocketMaxIdleTimeTest001
 * @tc.desc: socket <= 0 or optValueSize < sizeof(uint32_t) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetSocketMaxIdleTimeTest001, TestSize.Level1)
{
    uint32_t maxIdleTime = TEST_MAX_IDLE_TIME;
    int32_t ret = TransSetSocketMaxIdleTime(0, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, sizeof(uint32_t));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetSocketMaxIdleTime(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetSocketMaxIdleTimeTest002
 * @tc.desc: valid params forward to SetMaxIdleTimeBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetSocketMaxIdleTimeTest002, TestSize.Level1)
{
    uint32_t maxIdleTime = TEST_MAX_IDLE_TIME;
    int32_t ret = TransSetSocketMaxIdleTime(1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_MAX_IDLE_TIMEOUT, &maxIdleTime, sizeof(uint32_t));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetSupportTlvTest001
 * @tc.desc: socket <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSupportTlvTest001, TestSize.Level1)
{
    bool supportTlv = false;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSupportTlv(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_SUPPORT_ACK, &supportTlv, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetSupportTlv(-1, OPT_LEVEL_SOFTBUS, OPT_TYPE_SUPPORT_ACK, &supportTlv, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetSupportTlvTest002
 * @tc.desc: valid socket forwards to TransGetSupportTlvBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetSupportTlvTest002, TestSize.Level1)
{
    bool supportTlv = false;
    int32_t optValueSize = 0;
    int32_t ret = TransGetSupportTlv(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_SUPPORT_ACK, &supportTlv, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetNeedAckTest001
 * @tc.desc: socket <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetNeedAckTest001, TestSize.Level1)
{
    bool needAck = true;
    int32_t ret = TransSetNeedAck(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_NEED_ACK, &needAck, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetNeedAck(-1, OPT_LEVEL_SOFTBUS, OPT_TYPE_NEED_ACK, &needAck, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetNeedAckTest002
 * @tc.desc: optValueSize != sizeof(bool) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetNeedAckTest002, TestSize.Level1)
{
    bool needAck = true;
    int32_t ret = TransSetNeedAck(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_NEED_ACK, &needAck, sizeof(bool) + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetNeedAckTest003
 * @tc.desc: valid params forward to TransSetNeedAckBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetNeedAckTest003, TestSize.Level1)
{
    bool needAck = true;
    int32_t ret = TransSetNeedAck(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_NEED_ACK, &needAck, sizeof(bool));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetLogicalBandwidthTest001
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetLogicalBandwidthTest001, TestSize.Level1)
{
    int32_t bandwidth = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetLogicalBandwidth(1, OPT_LEVEL_KERNEL, OPT_TYPE_LOGICAL_BANDWIDTH, &bandwidth, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetLogicalBandwidthTest002
 * @tc.desc: valid level forwards to GetLogicalBandwidth which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetLogicalBandwidthTest002, TestSize.Level1)
{
    int32_t bandwidth = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetLogicalBandwidth(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_LOGICAL_BANDWIDTH, &bandwidth, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetKeyTypeTest001
 * @tc.desc: socket <= 0 or optValue == NULL returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetKeyTypeTest001, TestSize.Level1)
{
    KeyType keyType = KEY_TYPE_DEFAULT;
    int32_t ret = TransSetKeyType(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, sizeof(KeyType));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, nullptr, sizeof(KeyType));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetKeyTypeTest002
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetKeyTypeTest002, TestSize.Level1)
{
    KeyType keyType = KEY_TYPE_DEFAULT;
    int32_t ret = TransSetKeyType(1, OPT_LEVEL_KERNEL, OPT_TYPE_KEY_TYPE, &keyType, sizeof(KeyType));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetKeyTypeTest003
 * @tc.desc: optValueSize != sizeof(KeyType) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetKeyTypeTest003, TestSize.Level1)
{
    KeyType keyType = KEY_TYPE_DEFAULT;
    int32_t ret = TransSetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetKeyTypeTest004
 * @tc.desc: valid params forward to ClientSetKeyTypeBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetKeyTypeTest004, TestSize.Level1)
{
    KeyType keyType = KEY_TYPE_NORMAL;
    int32_t ret = TransSetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, sizeof(KeyType));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetGroupIdTest001
 * @tc.desc: socket <= 0 or optValue == NULL returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetGroupIdTest001, TestSize.Level1)
{
    char groupId[] = "test_group";
    int32_t ret = TransSetGroupId(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_GROUP_ID, groupId, strlen(groupId) + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetGroupId(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_GROUP_ID, nullptr, sizeof(groupId));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetGroupIdTest002
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetGroupIdTest002, TestSize.Level1)
{
    char groupId[] = "test_group";
    int32_t ret = TransSetGroupId(1, OPT_LEVEL_KERNEL, OPT_TYPE_GROUP_ID, groupId, strlen(groupId) + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetGroupIdTest003
 * @tc.desc: valid params forward to ClientSetGroupIdBySocket which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetGroupIdTest003, TestSize.Level1)
{
    char groupId[] = "test_group";
    int32_t ret = TransSetGroupId(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_GROUP_ID, groupId, strlen(groupId) + 1);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransGetKeyTypeTest001
 * @tc.desc: socket <= 0 or optValue == NULL or optValueSize == NULL returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetKeyTypeTest001, TestSize.Level1)
{
    int32_t keyType = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetKeyType(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, nullptr, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransGetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetKeyTypeTest002
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetKeyTypeTest002, TestSize.Level1)
{
    int32_t keyType = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetKeyType(1, OPT_LEVEL_KERNEL, OPT_TYPE_KEY_TYPE, &keyType, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransGetKeyTypeTest003
 * @tc.desc: valid params forward to TransGetKeyTypeBySocketId which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransGetKeyTypeTest003, TestSize.Level1)
{
    int32_t keyType = 0;
    int32_t optValueSize = 0;
    int32_t ret = TransGetKeyType(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_KEY_TYPE, &keyType, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetWirelessLinkCtrlTest001
 * @tc.desc: socket <= 0 or optValue == NULL returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetWirelessLinkCtrlTest001, TestSize.Level1)
{
    bool ctrl = true;
    int32_t ret = TransSetWirelessLinkCtrl(0, OPT_LEVEL_SOFTBUS, OPT_TYPE_WIRELESS_LINK_CTRL, &ctrl, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetWirelessLinkCtrl(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_WIRELESS_LINK_CTRL, nullptr, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetWirelessLinkCtrlTest002
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetWirelessLinkCtrlTest002, TestSize.Level1)
{
    bool ctrl = true;
    int32_t ret = TransSetWirelessLinkCtrl(1, OPT_LEVEL_KERNEL, OPT_TYPE_WIRELESS_LINK_CTRL, &ctrl, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetWirelessLinkCtrlTest003
 * @tc.desc: optValueSize != sizeof(bool) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetWirelessLinkCtrlTest003, TestSize.Level1)
{
    bool ctrl = true;
    int32_t ret = TransSetWirelessLinkCtrl(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_WIRELESS_LINK_CTRL, &ctrl, sizeof(bool) + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetWirelessLinkCtrlTest004
 * @tc.desc: wireLinkCtrl == false returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetWirelessLinkCtrlTest004, TestSize.Level1)
{
    bool ctrl = false;
    int32_t ret = TransSetWirelessLinkCtrl(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_WIRELESS_LINK_CTRL, &ctrl, sizeof(bool));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetWirelessLinkCtrlTest005
 * @tc.desc: valid wireLinkCtrl forwards to TransMultipathGetEnabled which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetWirelessLinkCtrlTest005, TestSize.Level1)
{
    bool ctrl = true;
    int32_t ret = TransSetWirelessLinkCtrl(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_WIRELESS_LINK_CTRL, &ctrl, sizeof(bool));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: TransSetDisconnectPolicyTest001
 * @tc.desc: socket <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetDisconnectPolicyTest001, TestSize.Level1)
{
    DisconnectPolicy policy = DISCONNECT_POLICY_DEFAULT;
    int32_t ret = TransSetDisconnectPolicy(0, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_DISCONNECT_POLICY, &policy, sizeof(DisconnectPolicy));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = TransSetDisconnectPolicy(-1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_DISCONNECT_POLICY, &policy, sizeof(DisconnectPolicy));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetDisconnectPolicyTest002
 * @tc.desc: level != OPT_LEVEL_SOFTBUS returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetDisconnectPolicyTest002, TestSize.Level1)
{
    DisconnectPolicy policy = DISCONNECT_POLICY_DEFAULT;
    int32_t ret = TransSetDisconnectPolicy(1, OPT_LEVEL_KERNEL,
        OPT_TYPE_DISCONNECT_POLICY, &policy, sizeof(DisconnectPolicy));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetDisconnectPolicyTest003
 * @tc.desc: optValueSize != sizeof(DisconnectPolicy) returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetDisconnectPolicyTest003, TestSize.Level1)
{
    DisconnectPolicy policy = DISCONNECT_POLICY_DEFAULT;
    int32_t ret = TransSetDisconnectPolicy(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_DISCONNECT_POLICY, &policy, 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetDisconnectPolicyTest004
 * @tc.desc: policy out of range returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetDisconnectPolicyTest004, TestSize.Level1)
{
    DisconnectPolicy policyLow = static_cast<DisconnectPolicy>(-1);
    int32_t ret = TransSetDisconnectPolicy(1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_DISCONNECT_POLICY, &policyLow, sizeof(DisconnectPolicy));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    DisconnectPolicy policyHigh = DISCONNECT_POLICY_BUTT;
    ret = TransSetDisconnectPolicy(1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_DISCONNECT_POLICY, &policyHigh, sizeof(DisconnectPolicy));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: TransSetDisconnectPolicyTest005
 * @tc.desc: valid policy forwards to ClientGetChannelBySessionId which fails without a session.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, TransSetDisconnectPolicyTest005, TestSize.Level1)
{
    DisconnectPolicy policy = DISCONNECT_POLICY_FORCE;
    int32_t ret = TransSetDisconnectPolicy(1, OPT_LEVEL_SOFTBUS,
        OPT_TYPE_DISCONNECT_POLICY, &policy, sizeof(DisconnectPolicy));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: GetCommonSocketOptTest001
 * @tc.desc: optValue == NULL or optValueSize == NULL returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, GetCommonSocketOptTest001, TestSize.Level1)
{
    uint32_t value = 0;
    int32_t optValueSize = 0;
    int32_t ret = GetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, nullptr, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = GetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &value, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: GetCommonSocketOptTest002
 * @tc.desc: matching optType with non-NULL GetOpt dispatches to the handler (fails without session).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, GetCommonSocketOptTest002, TestSize.Level1)
{
    uint32_t value = 0;
    int32_t optValueSize = 0;
    int32_t ret = GetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &value, &optValueSize);
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: GetCommonSocketOptTest003
 * @tc.desc: matching optType with NULL GetOpt falls through to SOFTBUS_NOT_IMPLEMENT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, GetCommonSocketOptTest003, TestSize.Level1)
{
    uint32_t value = 0;
    int32_t optValueSize = 0;
    int32_t ret = GetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_NEED_ACK, &value, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
}

/*
 * @tc.name: GetCommonSocketOptTest004
 * @tc.desc: non-matching optType falls through to SOFTBUS_NOT_IMPLEMENT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, GetCommonSocketOptTest004, TestSize.Level1)
{
    uint32_t value = 0;
    int32_t optValueSize = 0;
    int32_t ret = GetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_END, &value, &optValueSize);
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
}

/*
 * @tc.name: SetCommonSocketOptTest001
 * @tc.desc: optValue == NULL or optValueSize <= 0 returns SOFTBUS_INVALID_PARAM.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, SetCommonSocketOptTest001, TestSize.Level1)
{
    uint32_t value = TEST_OPT_VALUE;
    int32_t ret = SetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_IDLE_TIMEOUT, nullptr, sizeof(uint32_t));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = SetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_IDLE_TIMEOUT, &value, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SetCommonSocketOptTest002
 * @tc.desc: matching optType with non-NULL SetOpt dispatches to the handler (fails without session).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, SetCommonSocketOptTest002, TestSize.Level1)
{
    uint32_t value = TEST_OPT_VALUE;
    int32_t ret = SetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_IDLE_TIMEOUT, &value, sizeof(uint32_t));
    EXPECT_NE(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SetCommonSocketOptTest003
 * @tc.desc: matching optType with NULL SetOpt falls through to SOFTBUS_NOT_IMPLEMENT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, SetCommonSocketOptTest003, TestSize.Level1)
{
    uint32_t value = TEST_OPT_VALUE;
    int32_t ret = SetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_MAX_BUFFER, &value, sizeof(uint32_t));
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
}

/*
 * @tc.name: SetCommonSocketOptTest004
 * @tc.desc: non-matching optType falls through to SOFTBUS_NOT_IMPLEMENT.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransClientSocketOptionExTest, SetCommonSocketOptTest004, TestSize.Level1)
{
    uint32_t value = TEST_OPT_VALUE;
    int32_t ret = SetCommonSocketOpt(1, OPT_LEVEL_SOFTBUS, OPT_TYPE_END, &value, sizeof(uint32_t));
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
}
}
