/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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
#include <securec.h>
#include <gtest/gtest.h>

#include "softbus_adapter_mem.h"
#include "softbus_client_event_manager.c"
#include "softbus_client_frame_manager.h"
#include "softbus_error_code.h"

#define protected public
#define private public
#include "softbus_client_frame_manager.c"
#undef private
#undef protected

using namespace std;
using namespace testing::ext;

namespace OHOS {
#define FRAME_HEADER_LEN 4

class SoftbusClientEventManagerTest : public testing::Test {
public:
    SoftbusClientEventManagerTest()
    {}
    ~SoftbusClientEventManagerTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    static int32_t OnEventCallback(void *arg, unsigned int argLen, void *userData)
    {
        return 0;
    }
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void SoftbusClientEventManagerTest::SetUpTestCase(void)
{}

void SoftbusClientEventManagerTest::TearDownTestCase(void)
{}

/**
 * @tc.name: EventClientInit001
 * @tc.desc: EventClientInit, use the wrong parameter.
 * @tc.desc: EventClientDeinit, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, EventClientInit001, TestSize.Level1)
{
    EventClientDeinit();
    int32_t ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    EventClientDeinit();
}

/**
 * @tc.name: EventClientInit002
 * @tc.desc: EventClientInit, use the wrong parameter.
 * @tc.desc: EventClientDeinit, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, EventClientInit002, TestSize.Level1)
{
    int32_t ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = EventClientInit(); // test is inited
    EXPECT_EQ(SOFTBUS_OK, ret);

    EventClientDeinit();
}

/**
 * @tc.name: EventClientInit003
 * @tc.desc: EventClientInit, use the wrong parameter.
 * @tc.desc: EventClientDeinit, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, EventClientInit003, TestSize.Level1)
{
    ASSERT_TRUE(nullptr == g_observerList);
    g_observerList = CreateSoftBusList();
    int32_t ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    EventClientDeinit();
}

/**
 * @tc.name: RegisterEventCallback001
 * @tc.desc: RegisterEventCallback, use the wrong parameter.
 * @tc.desc: CLIENT_NotifyObserver, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, RegisterEventCallback001, TestSize.Level1)
{
    EventCallback *cb =
        (EventCallback *)SoftBusCalloc(sizeof(EventCallback));
    ASSERT_TRUE(cb != nullptr);

    std::unique_ptr<char[]> data = nullptr;
    ssize_t len = 2;
    data = std::make_unique<char[]>(len + FRAME_HEADER_LEN);

    int32_t res = -1;
    int32_t ret = RegisterEventCallback((enum SoftBusEvent)res, *cb, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    res = 4;
    ret = RegisterEventCallback((enum SoftBusEvent)res, *cb, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    res = 1;
    ret = RegisterEventCallback(EVENT_SERVER_DEATH, nullptr, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);


    ret = RegisterEventCallback((enum SoftBusEvent)res, *cb, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    unsigned int argLen = 2;
    CLIENT_NotifyObserver((enum SoftBusEvent)res, data.get() + FRAME_HEADER_LEN, argLen);

    CLIENT_NotifyObserver(EVENT_SERVER_DEATH, data.get() + FRAME_HEADER_LEN, argLen);

    enum SoftBusEvent event = SoftBusEvent::EVENT_SERVER_DEATH;
    CLIENT_NotifyObserver(event, data.get() + FRAME_HEADER_LEN, argLen);

    ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    CLIENT_NotifyObserver(event, data.get() + FRAME_HEADER_LEN, argLen);

    event = SoftBusEvent::EVENT_BUTT;
    CLIENT_NotifyObserver(event, data.get() + FRAME_HEADER_LEN, argLen);

    if (cb != nullptr) {
        SoftBusFree(cb);
    }
}

/**
 * @tc.name: RegisterEventCallback002
 * @tc.desc: RegisterEventCallback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, RegisterEventCallback002, TestSize.Level1)
{
    EventCallback cb = SoftbusClientEventManagerTest::OnEventCallback;

    enum SoftBusEvent event = EVENT_SERVER_RECOVERY;
    const ssize_t len = 2;
    std::unique_ptr<char[]> data = std::make_unique<char[]>(len + FRAME_HEADER_LEN);
    ASSERT_TRUE(data != nullptr);

    EventClientDeinit();
    int32_t ret = RegisterEventCallback(event, cb, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = RegisterEventCallback(event, cb, data.get());
    EXPECT_EQ(SOFTBUS_OK, ret);

    unsigned int argLen = 2;
    CLIENT_NotifyObserver(event, data.get() + FRAME_HEADER_LEN, argLen);
}

/**
 * @tc.name: RegisterEventCallback003
 * @tc.desc: RegisterEventCallback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, RegisterEventCallback003, TestSize.Level1)
{
    EventCallback cb = SoftbusClientEventManagerTest::OnEventCallback;

    enum SoftBusEvent event = EVENT_SERVER_RECOVERY;
    const ssize_t len = 2;
    std::unique_ptr<char[]> data = std::make_unique<char[]>(len + FRAME_HEADER_LEN);
    ASSERT_TRUE(data != nullptr);

    EventClientDeinit();
    int32_t ret = RegisterEventCallback(event, cb, data.get() + FRAME_HEADER_LEN);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = RegisterEventCallback(event, cb, data.get());
    EXPECT_EQ(SOFTBUS_OK, ret);

    g_observerList->cnt = MAX_OBSERVER_CNT;
    ret = RegisterEventCallback(event, cb, data.get());
    EXPECT_EQ(SOFTBUS_TRANS_OBSERVER_EXCEED_LIMIT, ret);
}

/**
 * @tc.name: DelClientPkgName001
 * @tc.desc: DelClientPkgName, use the wrong parameter.
 * @tc.desc: EventClientDeinit, use the wrong parameter.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, DelClientPkgName001, TestSize.Level1)
{
    const char *pkgName = "000";
    int32_t ret = InitSoftBus(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);

    ret = InitSoftBus(pkgName);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);

    char *clientName[SOFTBUS_PKGNAME_MAX_NUM] = {0};
    uint32_t clientNameNum = GetSoftBusClientNameList(nullptr, SOFTBUS_PKGNAME_MAX_NUM);
    EXPECT_EQ(0, clientNameNum);
    clientNameNum = GetSoftBusClientNameList(clientName, 0);
    EXPECT_EQ(0, clientNameNum);

    clientNameNum = GetSoftBusClientNameList(clientName, SOFTBUS_PKGNAME_MAX_NUM);
    EXPECT_EQ(0, clientNameNum);
}

/**
 * @tc.name: CheckPackageName001
 * @tc.desc: CheckPackageName, use the wrong parameter.
 * @tc.desc: EventClientDeinit, use the wrong parameter.
 * @tc.desc: AddClientPkgName, number of pkgName exceeds maximum.
 * @tc.desc: DelClientPkgName
 * @tc.desc: FreeClientPkgName
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, CheckPackageName001, TestSize.Level1)
{
    const char *pkgName = "000";

    const char *tmpPkgName = "000111";
    int32_t ret = CheckPackageName(tmpPkgName);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);

    FreeClientPkgName();
    ret = AddClientPkgName(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);
    ret = AddClientPkgName(pkgName);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);

    DelClientPkgName(pkgName);
    FreeClientPkgName();
}

/**
 * @tc.name: ConnClientDeinitTest001
 * @tc.desc: ClientModuleDeinit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, ConnClientDeinitTest001, TestSize.Level1)
{
    ConnClientDeinit();
    ClientModuleDeinit();
    EXPECT_TRUE(1);
}

/**
 * @tc.name: InitSoftBusInvalidPkgName002
 * @tc.desc: InitSoftBus, pkgName is empty or too long.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, InitSoftBusInvalidPkgName002, TestSize.Level1)
{
    std::string longPkgName(PKG_NAME_SIZE_MAX + 8, 'a');
    int32_t ret = InitSoftBus(longPkgName.c_str());
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);

    ret = InitSoftBus("");
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
}

/**
 * @tc.name: AddClientPkgNameExceedLimit001
 * @tc.desc: AddClientPkgName, number of pkgName exceeds maximum.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, AddClientPkgNameExceedLimit001, TestSize.Level1)
{
    FreeClientPkgName();
    const char *pkgNames[SOFTBUS_PKGNAME_MAX_NUM] = { "pkg0", "pkg1", "pkg2", "pkg3", "pkg4" };
    for (uint32_t i = 0; i < SOFTBUS_PKGNAME_MAX_NUM; i++) {
        int32_t ret = AddClientPkgName(pkgNames[i]);
        EXPECT_EQ(SOFTBUS_OK, ret);
    }
    int32_t ret = AddClientPkgName("pkg5");
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
    FreeClientPkgName();
}

/**
 * @tc.name: AddClientPkgNameTooLong001
 * @tc.desc: AddClientPkgName, pkgName is too long for strcpy_s.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, AddClientPkgNameTooLong001, TestSize.Level1)
{
    FreeClientPkgName();
    std::string longName(PKG_NAME_SIZE_MAX * 2, 'b');
    int32_t ret = AddClientPkgName(longName.c_str());
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);

    char *clientName[1] = { 0 };
    uint32_t clientNameNum = GetSoftBusClientNameList(clientName, 1);
    EXPECT_EQ(0u, clientNameNum);
    FreeClientPkgName();
}

/**
 * @tc.name: CheckPackageNameExist001
 * @tc.desc: CheckPackageName, pkgName exists and not exists.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, CheckPackageNameExist001, TestSize.Level1)
{
    FreeClientPkgName();
    int32_t ret = AddClientPkgName("existPkg");
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = CheckPackageName("existPkg");
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = CheckPackageName("notExistPkg");
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
    FreeClientPkgName();
}

/**
 * @tc.name: GetSoftBusClientNameListLimit001
 * @tc.desc: GetSoftBusClientNameList, len is less than the number of pkgName.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, GetSoftBusClientNameListLimit001, TestSize.Level1)
{
    FreeClientPkgName();
    EXPECT_EQ(SOFTBUS_OK, AddClientPkgName("listPkg0"));
    EXPECT_EQ(SOFTBUS_OK, AddClientPkgName("listPkg1"));

    char *clientName[SOFTBUS_PKGNAME_MAX_NUM] = { 0 };
    uint32_t clientNameNum = GetSoftBusClientNameList(clientName, 1);
    EXPECT_EQ(1u, clientNameNum);
    for (uint32_t i = 0; i < clientNameNum; i++) {
        SoftBusFree(clientName[i]);
        clientName[i] = NULL;
    }

    clientNameNum = GetSoftBusClientNameList(clientName, SOFTBUS_PKGNAME_MAX_NUM);
    EXPECT_EQ(2u, clientNameNum);
    for (uint32_t i = 0; i < clientNameNum; i++) {
        SoftBusFree(clientName[i]);
        clientName[i] = NULL;
    }
    FreeClientPkgName();
}

/**
 * @tc.name: DelClientPkgNameNotExist001
 * @tc.desc: DelClientPkgName, pkgName is not in the list.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, DelClientPkgNameNotExist001, TestSize.Level1)
{
    FreeClientPkgName();
    EXPECT_EQ(SOFTBUS_OK, AddClientPkgName("delPkg"));

    DelClientPkgName("otherPkg");
    DelClientPkgName("delPkg");
    DelClientPkgName("delPkg");

    char *clientName[1] = { nullptr };
    uint32_t clientNameNum = GetSoftBusClientNameList(clientName, 1);
    EXPECT_EQ(0u, clientNameNum);
    FreeClientPkgName();
}

/**
 * @tc.name: NotifyObserverCallbackFail001
 * @tc.desc: CLIENT_NotifyObserver, the registered callback returns error.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, NotifyObserverCallbackFail001, TestSize.Level1)
{
    static EventCallback failCallback = [](void *arg, unsigned int argLen, void *userData) -> int32_t {
        (void)arg;
        (void)argLen;
        (void)userData;
        return SOFTBUS_ERR;
    };

    EventClientDeinit();
    int32_t ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    char data[FRAME_HEADER_LEN] = { 0 };
    ret = RegisterEventCallback(EVENT_SERVER_RECOVERY, failCallback, data);
    EXPECT_EQ(SOFTBUS_OK, ret);

    CLIENT_NotifyObserver(EVENT_SERVER_RECOVERY, data, sizeof(data));
    EventClientDeinit();
}

/**
 * @tc.name: EventClientDeinitNullList001
 * @tc.desc: EventClientDeinit, the observer list has been released before deinit.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientEventManagerTest, EventClientDeinitNullList001, TestSize.Level1)
{
    EventClientDeinit();
    int32_t ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);

    g_observerList = NULL;
    EventClientDeinit();

    ret = EventClientInit();
    EXPECT_EQ(SOFTBUS_OK, ret);
    EventClientDeinit();
}
} // OHOS
