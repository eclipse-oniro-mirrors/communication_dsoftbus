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

#include "disc_server_mock.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
static void *g_discServerMock;
DiscServerInterfaceMock::DiscServerInterfaceMock()
{
    g_discServerMock = reinterpret_cast<void *>(this);
}

DiscServerInterfaceMock::~DiscServerInterfaceMock()
{
    g_discServerMock = nullptr;
}

static DiscServerInterface *GetDiscServerInterface()
{
    return reinterpret_cast<DiscServerInterface *>(g_discServerMock);
}

extern "C" {
int32_t SoftBusDlsym(const void *dllHandle, const char *funcName, void **funcHandle)
{
    return GetDiscServerInterface()->SoftBusDlsym(dllHandle, funcName, funcHandle);
}

int32_t DiscMgrInit(void)
{
    return GetDiscServerInterface()->DiscMgrInit();
}

void DiscMgrDeinit(void)
{
    GetDiscServerInterface()->DiscMgrDeinit();
}

void DiscMgrDeathCallback(const char *pkgName, int32_t pid)
{
    GetDiscServerInterface()->DiscMgrDeathCallback(pkgName, pid);
}
}
}
