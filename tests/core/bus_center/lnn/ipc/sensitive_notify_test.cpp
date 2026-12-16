/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include <atomic>
#include <string>

#include "bus_center_client_proxy.h"
#include "ipc_skeleton.h"
#include "iservice_registry.h"
#include "softbus_access_token_adapter.h"
#include "softbus_client_info_manager.h"
#include "softbus_error_code.h"
#include "system_ability_definition.h"

namespace {
const char *TARGET_PKG_NAME = "ohos.distributedhardware.devicemanager";
const char *TARGET_PROCESS_NAME = "device_manager";
std::atomic<int32_t> g_nativeQueryCount = 0;
int32_t g_mockQueryRet = SOFTBUS_PERMISSION_DENIED;
std::string g_mockProcessName;
} // namespace

extern "C" int32_t SoftBusGetNativeProcessName(uint64_t tokenId, char *processName, int32_t processNameLen)
{
    (void)tokenId;
    g_nativeQueryCount++;
    if (g_mockQueryRet != SOFTBUS_OK) {
        return g_mockQueryRet;
    }
    if (processName == nullptr || processNameLen <= 0 || g_mockProcessName.empty()) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (strcpy_s(processName, processNameLen, g_mockProcessName.c_str()) != EOK) {
        return SOFTBUS_STRCPY_ERR;
    }
    return SOFTBUS_OK;
}

namespace OHOS {
using namespace testing::ext;

class ProofDeathRecipient : public IRemoteObject::DeathRecipient {
public:
    void OnRemoteDied(const wptr<IRemoteObject> &object) override
    {
        (void)object;
    }
};

static sptr<IRemoteObject> GenerateRemoteObject(void)
{
    auto samgr = SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    if (samgr != nullptr) {
        return samgr->GetSystemAbility(SOFTBUS_SERVER_SA_ID);
    }
    return nullptr;
}

static bool RegisterClient(const std::string &pkgName, int32_t pid, sptr<IRemoteObject> &object)
{
    object = GenerateRemoteObject();
    if (object == nullptr) {
        return false;
    }
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new ProofDeathRecipient();
    if (deathRecipient == nullptr) {
        return false;
    }
    return SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, pid, "ohos.permission.DISTRIBUTED_DATASYNC") == SOFTBUS_OK;
}

static void RemoveClient(const sptr<IRemoteObject> &object)
{
    std::string pkgName;
    int32_t pid = 0;
    (void)SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(object, pkgName, &pid);
}

class SensitiveNotifyTest : public testing::Test {
public:
    static void SetUpTestCase()
    {
    }
    static void TearDownTestCase()
    {
    }
    void SetUp() override
    {
        g_nativeQueryCount = 0;
        g_mockQueryRet = SOFTBUS_PERMISSION_DENIED;
        g_mockProcessName.clear();
    }
    void TearDown() override
    {
    }
};

/*
 * @tc.name: SensitiveNotifyTest001
 * @tc.desc: native process query fails (non-native token), notification is skipped and
 *           only target entries are queried
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest001, TestSize.Level1)
{
    sptr<IRemoteObject> targetObject;
    sptr<IRemoteObject> otherObject;
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 100, targetObject));
    ASSERT_TRUE(RegisterClient("hichain.proof.other.pkg", 101, otherObject));

    g_mockQueryRet = SOFTBUS_PERMISSION_DENIED;
    uint8_t proof[] = "proofdata";
    int32_t ret = ClientNotifyHichainProofException(reinterpret_cast<const char *>(proof), sizeof(proof), 1, 2);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    RemoveClient(targetObject);
    RemoveClient(otherObject);
}

/*
 * @tc.name: SensitiveNotifyTest002
 * @tc.desc: resolved process name is not the expected native service, notification is skipped
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest002, TestSize.Level1)
{
    sptr<IRemoteObject> targetObject;
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 100, targetObject));

    g_mockQueryRet = SOFTBUS_OK;
    g_mockProcessName = "not_dm_service";
    uint8_t proof[] = "proofdata";
    int32_t ret = ClientNotifyHichainProofException(reinterpret_cast<const char *>(proof), sizeof(proof), 1, 2);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    RemoveClient(targetObject);
}

/*
 * @tc.name: SensitiveNotifyTest003
 * @tc.desc: resolved process name is the expected native service, delivery is executed
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest003, TestSize.Level1)
{
    sptr<IRemoteObject> targetObject;
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 100, targetObject));

    g_mockQueryRet = SOFTBUS_OK;
    g_mockProcessName = TARGET_PROCESS_NAME;
    uint8_t proof[] = "proofdata";
    int32_t ret = ClientNotifyHichainProofException(reinterpret_cast<const char *>(proof), sizeof(proof), 1, 2);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    RemoveClient(targetObject);
}

/*
 * @tc.name: SensitiveNotifyTest004
 * @tc.desc: no target entry registered, no identity query happens
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest004, TestSize.Level1)
{
    sptr<IRemoteObject> otherObject;
    ASSERT_TRUE(RegisterClient("hichain.proof.other.pkg", 101, otherObject));

    g_mockQueryRet = SOFTBUS_OK;
    g_mockProcessName = TARGET_PROCESS_NAME;
    uint8_t proof[] = "proofdata";
    int32_t ret = ClientNotifyHichainProofException(reinterpret_cast<const char *>(proof), sizeof(proof), 1, 2);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 0);

    RemoveClient(otherObject);
}
/*
 * @tc.name: SensitiveNotifyTest005
 * @tc.desc: multiple entries under the target pkgName are all queried independently
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest005, TestSize.Level1)
{
    sptr<IRemoteObject> targetObject;
    sptr<IRemoteObject> fakeObject;
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 100, targetObject));
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 101, fakeObject));

    g_mockQueryRet = SOFTBUS_PERMISSION_DENIED;
    uint8_t proof[] = "proofdata";
    int32_t ret = ClientNotifyHichainProofException(reinterpret_cast<const char *>(proof), sizeof(proof), 1, 2);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 2);

    RemoveClient(targetObject);
    RemoveClient(fakeObject);
}
/*
 * @tc.name: SensitiveNotifyTest006
 * @tc.desc: device trusted change notification applies the same identity verification
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SensitiveNotifyTest, SensitiveNotifyTest006, TestSize.Level1)
{
    sptr<IRemoteObject> targetObject;
    ASSERT_TRUE(RegisterClient(TARGET_PKG_NAME, 100, targetObject));

    g_mockQueryRet = SOFTBUS_PERMISSION_DENIED;
    int32_t ret = ClinetNotifyDeviceTrustedChange(1, "trustmsg", strlen("trustmsg"));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    g_nativeQueryCount = 0;
    g_mockQueryRet = SOFTBUS_OK;
    g_mockProcessName = "not_dm_service";
    ret = ClinetNotifyDeviceTrustedChange(1, "trustmsg", strlen("trustmsg"));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    g_nativeQueryCount = 0;
    g_mockProcessName = TARGET_PROCESS_NAME;
    ret = ClinetNotifyDeviceTrustedChange(1, "trustmsg", strlen("trustmsg"));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(g_nativeQueryCount.load(), 1);

    RemoveClient(targetObject);
}
} // namespace OHOS
