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
#include <securec.h>
#include <gtest/gtest.h>

#include "softbus_adapter_mem.h"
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
class SoftbusClientFrameManagerTest : public testing::Test {
public:
    SoftbusClientFrameManagerTest()
    {}
    ~SoftbusClientFrameManagerTest()
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {}
    void TearDown() override
    {}
};

void SoftbusClientFrameManagerTest::SetUpTestCase(void)
{
    (void)SoftBusMutexInit(&g_pkgNameLock, NULL);
    (void)SoftBusMutexInit(&g_isInitedLock, NULL);
}

void SoftbusClientFrameManagerTest::TearDownTestCase(void)
{
    g_isInited = false;
    FreeClientPkgName();
}

/**
 * @tc.name: AddClientPkgNameDuplicateTest001
 * @tc.desc: AddClientPkgName, CheckPkgNameInfo returns false when the pkgName already exists.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientFrameManagerTest, AddClientPkgNameDuplicateTest001, TestSize.Level1)
{
    FreeClientPkgName();
    const char *pkgName = "dupPkgName";
    int32_t ret = AddClientPkgName(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = AddClientPkgName(pkgName);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
    FreeClientPkgName();
}

/**
 * @tc.name: AddClientPkgNameExceedMaxTest001
 * @tc.desc: AddClientPkgName, CheckPkgNameInfo returns false when the pkgName number exceeds maximum.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientFrameManagerTest, AddClientPkgNameExceedMaxTest001, TestSize.Level1)
{
    FreeClientPkgName();
    const char *pkgNames[SOFTBUS_PKGNAME_MAX_NUM] = { "framePkg0", "framePkg1", "framePkg2", "framePkg3", "framePkg4" };
    for (uint32_t i = 0; i < SOFTBUS_PKGNAME_MAX_NUM; i++) {
        int32_t ret = AddClientPkgName(pkgNames[i]);
        EXPECT_EQ(SOFTBUS_OK, ret);
    }
    int32_t ret = AddClientPkgName("framePkg5");
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
    FreeClientPkgName();
}

/**
 * @tc.name: InitSoftBusFailRollbackTest001
 * @tc.desc: InitSoftBus, rollback when sub init fails, the pkgName is freed and g_isInited keeps false.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientFrameManagerTest, InitSoftBusFailRollbackTest001, TestSize.Level1)
{
    g_isInited = false;
    FreeClientPkgName();
    const char *pkgName = "rollbackPkg";
    int32_t ret = InitSoftBus(pkgName);
    EXPECT_EQ(SOFTBUS_NO_INIT, ret);
    EXPECT_FALSE(g_isInited);

    ret = CheckPackageName(pkgName);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);
    FreeClientPkgName();
}

/**
 * @tc.name: InitSoftBusRepeatRegisterNewPkgTest001
 * @tc.desc: InitSoftBus, when g_isInited is true only register the new pkgName and return SOFTBUS_OK,
 *           the pkgName is removed when ClientRegisterService fails.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientFrameManagerTest, InitSoftBusRepeatRegisterNewPkgTest001, TestSize.Level1)
{
    /* make sure g_pkgNameLock and g_isInitedLock have been inited */
    (void)InitSoftBus("initLockPkg");
    FreeClientPkgName();

    g_isInited = true;
    const char *pkgName = "repeatNewPkg";
    int32_t ret = InitSoftBus(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = CheckPackageName(pkgName);
    EXPECT_EQ(SOFTBUS_INVALID_PKGNAME, ret);

    g_isInited = false;
    FreeClientPkgName();
}

/**
 * @tc.name: InitSoftBusRepeatRegisterExistPkgTest001
 * @tc.desc: InitSoftBus, when g_isInited is true and the pkgName already registered,
 *           ClientRegisterPkgName fails inside AddClientPkgName and InitSoftBus still returns SOFTBUS_OK.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(SoftbusClientFrameManagerTest, InitSoftBusRepeatRegisterExistPkgTest001, TestSize.Level1)
{
    /* make sure g_pkgNameLock and g_isInitedLock have been inited */
    (void)InitSoftBus("initLockPkg");
    FreeClientPkgName();

    g_isInited = true;
    const char *pkgName = "repeatExistPkg";
    int32_t ret = AddClientPkgName(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = InitSoftBus(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = CheckPackageName(pkgName);
    EXPECT_EQ(SOFTBUS_OK, ret);

    g_isInited = false;
    FreeClientPkgName();
}
} // OHOS
