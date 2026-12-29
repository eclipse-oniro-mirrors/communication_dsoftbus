/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include "softbus_server_test_mock.h"

#include <dlfcn.h>

using namespace testing;
using namespace testing::ext;

namespace OHOS {

static void *g_softbusServerInterface = nullptr;

SoftbusServerTestInterfaceMock::SoftbusServerTestInterfaceMock()
{
    g_softbusServerInterface = reinterpret_cast<void *>(this);
}

SoftbusServerTestInterfaceMock::~SoftbusServerTestInterfaceMock()
{
    g_softbusServerInterface = nullptr;
}

static SoftbusServerTestInterface *GetSoftbusServerTestInterface()
{
    return reinterpret_cast<SoftbusServerTestInterface *>(g_softbusServerInterface);
}

static bool InvokeRealIsValidString(const char *input, uint32_t maxLen)
{
    using RealFunc = bool (*)(const char *, uint32_t);
    static RealFunc realFunc = reinterpret_cast<RealFunc>(dlsym(RTLD_NEXT, "IsValidString"));
    return realFunc != nullptr ? realFunc(input, maxLen) : false;
}

static bool InvokeRealIsValidStringSafe(const char *input, uint32_t maxLen)
{
    using RealFunc = bool (*)(const char *, uint32_t);
    static RealFunc realFunc = reinterpret_cast<RealFunc>(dlsym(RTLD_NEXT, "IsValidStringSafe"));
    return realFunc != nullptr ? realFunc(input, maxLen) : false;
}

static GeneralConnectionManager *InvokeRealGetGeneralConnectionManager(void)
{
    using RealFunc = GeneralConnectionManager *(*)(void);
    static RealFunc realFunc = reinterpret_cast<RealFunc>(dlsym(RTLD_NEXT, "GetGeneralConnectionManager"));
    return realFunc != nullptr ? realFunc() : nullptr;
}

extern "C" {
bool IsValidString(const char *input, uint32_t maxLen)
{
    SoftbusServerTestInterface *interface = GetSoftbusServerTestInterface();
    if (interface != nullptr) {
        return interface->IsValidString(input, maxLen);
    }
    return InvokeRealIsValidString(input, maxLen);
}

bool IsValidStringSafe(const char *input, uint32_t maxLen)
{
    SoftbusServerTestInterface *interface = GetSoftbusServerTestInterface();
    if (interface != nullptr) {
        return interface->IsValidStringSafe(input, maxLen);
    }
    return InvokeRealIsValidStringSafe(input, maxLen);
}

GeneralConnectionManager *GetGeneralConnectionManager(void)
{
    SoftbusServerTestInterface *interface = GetSoftbusServerTestInterface();
    if (interface != nullptr) {
        return interface->GetGeneralConnectionManager();
    }
    return InvokeRealGetGeneralConnectionManager();
}
}
}