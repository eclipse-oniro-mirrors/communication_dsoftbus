/*
 * Copyright (c) 2025-2026 Huawei Device Co., Ltd.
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

#include "ipc_skeleton.h"
#include "iservice_registry.h"
#include "softbus_client_info_manager.h"
#include "softbus_error_code.h"
#include "system_ability_definition.h"

#define TEST_PID 100

using namespace testing::ext;

namespace OHOS {
/* Forward declaration: the implementation lives in softbus_client_info_manager.cpp and is not
 * declared in the manager header. */
extern "C" {
int32_t SoftbusAddServiceInnerForEnhance(const char *pkgName, ISessionListenerInner *listener, int32_t pid);
}

class SoftbusClientInfoManagerTest : public testing::Test {
public:
    SoftbusClientInfoManagerTest()
    {}
    ~SoftbusClientInfoManagerTest()
    {}
    static void SetUpTestCase()
    {}
    static void TearDownTestCase()
    {}
    void SetUp() override
    {}
    void TearDown() override
    {}
};

class TestDeathRecipient : public IRemoteObject::DeathRecipient {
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

/*
 * @tc.name: SoftbusClientInfoManagerTest001
 * @tc.desc: SoftbusAddService function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest001, TestSize.Level1)
{
    int32_t pidTest = TEST_PID;
    std::string pkgName = "testPkgName";
    std::string permissionName = "";
    const sptr<IRemoteObject> object = nullptr;
    const sptr<IRemoteObject::DeathRecipient> abilityDeath = nullptr;
    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, abilityDeath, pidTest, permissionName);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    permissionName = "testPermissionName";
    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, abilityDeath, pidTest, permissionName);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddServiceInner(pkgName,
        nullptr, pidTest);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest002
 * @tc.desc: SoftbusRemoveServiceInner function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest002, TestSize.Level1)
{
    std::string pkgName;
    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceInner(pkgName);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    const char *sessionName = "ohos.distributedschedule.dms.test";
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceInner(sessionName);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest003
 * @tc.desc: SoftbusRemoveService function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest003, TestSize.Level1)
{
    std::string pkgName;
    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(
        nullptr, pkgName, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest004
 * @tc.desc: GetSoftbusInnerObject function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest004, TestSize.Level1)
{
    std::string pkgName;
    int32_t ret = SoftbusClientInfoManager::GetInstance().GetSoftbusInnerObject(
        pkgName, nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ISessionListenerInner object;
    const char *sessionName = "ohos.distributedschedule.dms.test";
    ret = SoftbusClientInfoManager::GetInstance().GetSoftbusInnerObject(
        sessionName, &object);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest005
 * @tc.desc: GetSoftbusClientProxy function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest005, TestSize.Level1)
{
    const char *sessionName = "ohos.distributedschedule.dms.test";
    sptr<IRemoteObject> clientObject =
        SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(sessionName);
    EXPECT_EQ(clientObject, nullptr);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest006
 * @tc.desc: SoftbusAddService and SoftbusRemoveService success path test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest006, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test006";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);

    sptr<IRemoteObject> clientObject = SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(pkgName);
    EXPECT_EQ(clientObject, object);
    clientObject = SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(pkgName, TEST_PID);
    EXPECT_EQ(clientObject, object);
    clientObject = SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(pkgName, TEST_PID + 1);
    EXPECT_EQ(clientObject, nullptr);

    bool isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, true);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID + 1);
    EXPECT_EQ(isExist, false);

    std::multimap<std::string, sptr<IRemoteObject>> clientMap;
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxyMap(clientMap);
    EXPECT_GE(clientMap.count(pkgName), 1);

    std::string removedPkgName;
    int32_t removedPid = 0;
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(object, removedPkgName, &removedPid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(removedPkgName, pkgName);
    EXPECT_EQ(removedPid, TEST_PID);
    clientObject = SoftbusClientInfoManager::GetInstance().GetSoftbusClientProxy(pkgName);
    EXPECT_EQ(clientObject, nullptr);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest007
 * @tc.desc: SoftbusRemoveServiceWithPid success path test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest007, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test007";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, TEST_PID + 1);
    EXPECT_EQ(ret, SOFTBUS_OK);
    bool isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, true);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, false);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest008
 * @tc.desc: SoftbusAddServiceInner and GetSoftbusInnerObject success path test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest008, TestSize.Level1)
{
    std::string pkgName = "softbus.client.info.test008";
    ISessionListenerInner listener;
    (void)memset_s(&listener, sizeof(ISessionListenerInner), 0, sizeof(ISessionListenerInner));

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddServiceInner(pkgName, &listener, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ISessionListenerInner getListener;
    (void)memset_s(&getListener, sizeof(ISessionListenerInner), 0, sizeof(ISessionListenerInner));
    ret = SoftbusClientInfoManager::GetInstance().GetSoftbusInnerObject(pkgName, &getListener);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceInner(pkgName);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = SoftbusClientInfoManager::GetInstance().GetSoftbusInnerObject(pkgName, &getListener);
    EXPECT_EQ(ret, SOFTBUS_NOT_FIND);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest009
 * @tc.desc: SoftbusAddServiceInnerForEnhance function test
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest009, TestSize.Level1)
{
    const char *pkgName = "softbus.client.info.test009";
    ISessionListenerInner listener;
    (void)memset_s(&listener, sizeof(ISessionListenerInner), 0, sizeof(ISessionListenerInner));

    int32_t ret = SoftbusAddServiceInnerForEnhance(pkgName, &listener, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = SoftbusAddServiceInnerForEnhance(pkgName, nullptr, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceInner(pkgName);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest010
 * @tc.desc: SoftbusAddService records the registration token, GetSoftbusClientTokenList returns the pair
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest010, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test010";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);

    std::vector<std::pair<sptr<IRemoteObject>, uint64_t>> clientList;
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgName, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(1));
    if (clientList.size() == 1) {
        EXPECT_EQ(clientList[0].first, object);
        EXPECT_EQ(clientList[0].second, static_cast<uint64_t>(IPCSkeleton::GetCallingTokenID()));
    }

    std::string removedPkgName;
    int32_t removedPid = 0;
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(object, removedPkgName, &removedPid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest011
 * @tc.desc: SoftbusRemoveService erases the token record in pair with the entry
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest011, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test011";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);
    std::vector<std::pair<sptr<IRemoteObject>, uint64_t>> clientList;
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgName, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(1));

    std::string removedPkgName;
    int32_t removedPid = 0;
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(object, removedPkgName, &removedPid);
    EXPECT_EQ(ret, SOFTBUS_OK);

    clientList.clear();
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgName, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(0));
}

/*
 * @tc.name: SoftbusClientInfoManagerTest012
 * @tc.desc: SoftbusRemoveServiceWithPid erases the token record in pair with the entry
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest012, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test012";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);

    std::vector<std::pair<sptr<IRemoteObject>, uint64_t>> clientList;
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgName, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(0));
}

/*
 * @tc.name: SoftbusClientInfoManagerTest013
 * @tc.desc: composite key isolation: removing one entry of the same pid keeps the other entry's token
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest013, TestSize.Level1)
{
    sptr<IRemoteObject> objectA = GenerateRemoteObject();
    ASSERT_NE(objectA, nullptr);
    sptr<IRemoteObject> objectB = GenerateRemoteObject();
    ASSERT_NE(objectB, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgNameA = "softbus.client.info.test013a";
    std::string pkgNameB = "softbus.client.info.test013b";
    std::string permissionName = "ohos.permission.DISTRIBUTED_DATASYNC";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgNameA, objectA, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgNameB, objectB, deathRecipient, TEST_PID, permissionName);
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* remove only entry B (same pid as entry A) */
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgNameB, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);

    /* entry A's token record survives */
    std::vector<std::pair<sptr<IRemoteObject>, uint64_t>> clientList;
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgNameA, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(1));
    if (clientList.size() == 1) {
        EXPECT_EQ(clientList[0].first, objectA);
    }
    clientList.clear();
    SoftbusClientInfoManager::GetInstance().GetSoftbusClientTokenList(pkgNameB, clientList);
    EXPECT_EQ(clientList.size(), static_cast<size_t>(0));

    std::string removedPkgName;
    int32_t removedPid = 0;
    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveService(objectA, removedPkgName, &removedPid);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: SoftbusClientInfoManagerTest014
 * @tc.desc: SoftbusClientIsExist is permission-scope aware and both scopes can be removed independently
 * @tc.type: FUNC
 * @tc.level: Level1
 * @tc.require:
 */
HWTEST_F(SoftbusClientInfoManagerTest, SoftbusClientInfoManagerTest014, TestSize.Level1)
{
    sptr<IRemoteObject> object = GenerateRemoteObject();
    ASSERT_NE(object, nullptr);
    sptr<IRemoteObject::DeathRecipient> deathRecipient = new TestDeathRecipient();
    ASSERT_NE(deathRecipient, nullptr);
    std::string pkgName = "softbus.client.info.test014";
    std::string datasyncPermission = "ohos.permission.DISTRIBUTED_DATASYNC";
    std::string btPermission = "ohos.permission.ACCESS_BLUETOOTH";

    int32_t ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, datasyncPermission);
    EXPECT_EQ(ret, SOFTBUS_OK);

    bool isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, true);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID, datasyncPermission);
    EXPECT_EQ(isExist, true);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID, btPermission);
    EXPECT_EQ(isExist, false);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(
        pkgName, TEST_PID + 1, datasyncPermission);
    EXPECT_EQ(isExist, false);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusAddService(
        pkgName, object, deathRecipient, TEST_PID, btPermission);
    EXPECT_EQ(ret, SOFTBUS_OK);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID, btPermission);
    EXPECT_EQ(isExist, true);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID, datasyncPermission);
    EXPECT_EQ(isExist, true);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, true);

    ret = SoftbusClientInfoManager::GetInstance().SoftbusRemoveServiceWithPid(pkgName, TEST_PID);
    EXPECT_EQ(ret, SOFTBUS_OK);
    isExist = SoftbusClientInfoManager::GetInstance().SoftbusClientIsExist(pkgName, TEST_PID);
    EXPECT_EQ(isExist, false);
}
}
