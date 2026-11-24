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

#include <cstdint>
#include <string>

#include "napi/native_api.h"
#include "br_proxy_error_code.h"
#include "gtest/gtest.h"

// API entry points under test, provided by br_proxy_module_virtual.c which is
// compiled into this test target with DSOFTBUS_EMULATOR_ADAPT defined.
extern "C" {
napi_value NapiOpenProxyChannel(napi_env env, napi_callback_info info);
napi_value NapiCloseProxyChannel(napi_env env, napi_callback_info info);
napi_value SendDataAsync(napi_env env, napi_callback_info info);
}

namespace {
struct NapiThrowRecord {
    int32_t count;
    std::string code;
    std::string msg;
};

NapiThrowRecord g_throwRecord = { 0, "", "" };
napi_env g_fakeEnv = reinterpret_cast<napi_env>(0x1);
napi_callback_info g_fakeInfo = reinterpret_cast<napi_callback_info>(0x2);

void ResetNapiThrowRecord(void)
{
    g_throwRecord.count = 0;
    g_throwRecord.code.clear();
    g_throwRecord.msg.clear();
}
} // namespace

// Replace the napi interfaces used by br_proxy_module_virtual.c so the emulator
// branches can run without a JS environment. These definitions shadow the
// libace_napi exports inside this test binary.
extern "C" {
napi_status napi_throw_error(napi_env env, const char* code, const char* msg)
{
    (void)env;
    g_throwRecord.count++;
    g_throwRecord.code = (code == nullptr) ? "" : code;
    g_throwRecord.msg = (msg == nullptr) ? "" : msg;
    return napi_ok;
}

napi_status napi_create_function(napi_env env, const char* utf8name, size_t length, napi_callback cb,
    void* data, napi_value* result)
{
    (void)env;
    (void)utf8name;
    (void)length;
    (void)cb;
    (void)data;
    if (result != nullptr) {
        *result = reinterpret_cast<napi_value>(0x3);
    }
    return napi_ok;
}

napi_status napi_set_named_property(napi_env env, napi_value object, const char* utf8name, napi_value value)
{
    (void)env;
    (void)object;
    (void)utf8name;
    (void)value;
    return napi_ok;
}

void napi_module_register(napi_module* mod)
{
    (void)mod;
}
} // extern "C"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
class BrProxyModuleEmulatorTest : public testing::Test {
public:
    BrProxyModuleEmulatorTest() { }
    ~BrProxyModuleEmulatorTest() { }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override { ResetNapiThrowRecord(); }
    void TearDown() override { }
};

void BrProxyModuleEmulatorTest::SetUpTestCase(void) { }
void BrProxyModuleEmulatorTest::TearDownTestCase(void) { }

/**
 * @tc.name: NapiOpenProxyChannelEmulator001
 * @tc.desc: NapiOpenProxyChannelEmulator001, emulator form should throw 804 and return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(BrProxyModuleEmulatorTest, NapiOpenProxyChannelEmulator001, TestSize.Level1)
{
    napi_value ret = NapiOpenProxyChannel(g_fakeEnv, g_fakeInfo);
    EXPECT_EQ(ret, nullptr);
    EXPECT_EQ(g_throwRecord.count, 1);
    EXPECT_EQ(g_throwRecord.code, std::to_string(NAPI_SOFTBUS_EMULATOR_NOT_SUPPORT));
    EXPECT_EQ(g_throwRecord.msg, "not supported on emulator");
}

/**
 * @tc.name: NapiCloseProxyChannelEmulator001
 * @tc.desc: NapiCloseProxyChannelEmulator001, emulator form should throw 804 and return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(BrProxyModuleEmulatorTest, NapiCloseProxyChannelEmulator001, TestSize.Level1)
{
    napi_value ret = NapiCloseProxyChannel(g_fakeEnv, g_fakeInfo);
    EXPECT_EQ(ret, nullptr);
    EXPECT_EQ(g_throwRecord.count, 1);
    EXPECT_EQ(g_throwRecord.code, std::to_string(NAPI_SOFTBUS_EMULATOR_NOT_SUPPORT));
    EXPECT_EQ(g_throwRecord.msg, "not supported on emulator");
}

/**
 * @tc.name: SendDataAsyncEmulator001
 * @tc.desc: SendDataAsyncEmulator001, emulator form should throw 804 and return nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(BrProxyModuleEmulatorTest, SendDataAsyncEmulator001, TestSize.Level1)
{
    napi_value ret = SendDataAsync(g_fakeEnv, g_fakeInfo);
    EXPECT_EQ(ret, nullptr);
    EXPECT_EQ(g_throwRecord.count, 1);
    EXPECT_EQ(g_throwRecord.code, std::to_string(NAPI_SOFTBUS_EMULATOR_NOT_SUPPORT));
    EXPECT_EQ(g_throwRecord.msg, "not supported on emulator");
}
} // namespace OHOS
