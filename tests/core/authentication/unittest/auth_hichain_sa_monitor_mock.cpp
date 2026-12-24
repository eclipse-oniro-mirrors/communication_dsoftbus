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

#include "auth_hichain_sa_monitor_mock.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
void *g_saMonitorMockInterface;

AuthHichainSaMonitorInterfaceMock::AuthHichainSaMonitorInterfaceMock()
{
    g_saMonitorMockInterface = reinterpret_cast<void *>(this);
}

AuthHichainSaMonitorInterfaceMock::~AuthHichainSaMonitorInterfaceMock()
{
    g_saMonitorMockInterface = nullptr;
}

static AuthHichainSaMonitorInterface *GetAuthHichainSaMonitorInterfaceMock()
{
    return reinterpret_cast<AuthHichainSaMonitorInterfaceMock *>(g_saMonitorMockInterface);
}

extern "C" {
int32_t RegTrustListenerOnHichainSaStart(void)
{
    return GetAuthHichainSaMonitorInterfaceMock()->RegTrustListenerOnHichainSaStart();
}

int32_t IdServiceRegCredMgr(void)
{
    return GetAuthHichainSaMonitorInterfaceMock()->IdServiceRegCredMgr();
}

int32_t LnnAsyncCallbackDelayHelper(
    SoftBusLooper *looper, LnnAsyncCallbackFunc callback, void *para, uint64_t delayMillis)
{
    return GetAuthHichainSaMonitorInterfaceMock()->LnnAsyncCallbackDelayHelper(looper, callback, para, delayMillis);
}

SoftBusLooper *GetLooper(int type)
{
    return GetAuthHichainSaMonitorInterfaceMock()->GetLooper(type);
}
} // extern "C"
} // namespace OHOS
