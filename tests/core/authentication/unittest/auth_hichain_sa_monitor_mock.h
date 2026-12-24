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

#ifndef AUTH_HICHAIN_SA_MONITOR_MOCK_H
#define AUTH_HICHAIN_SA_MONITOR_MOCK_H

#include <gmock/gmock.h>

#include "lnn_async_callback_utils.h"
#include "message_handler.h"

namespace OHOS {
class AuthHichainSaMonitorInterface {
public:
    AuthHichainSaMonitorInterface() {};
    virtual ~AuthHichainSaMonitorInterface() {};

    virtual int32_t RegTrustListenerOnHichainSaStart(void) = 0;
    virtual int32_t IdServiceRegCredMgr(void) = 0;
    virtual int32_t LnnAsyncCallbackDelayHelper(
        SoftBusLooper *looper, LnnAsyncCallbackFunc callback, void *para, uint64_t delayMillis) = 0;
    virtual SoftBusLooper *GetLooper(int type) = 0;
};

class AuthHichainSaMonitorInterfaceMock : public AuthHichainSaMonitorInterface {
public:
    AuthHichainSaMonitorInterfaceMock();
    ~AuthHichainSaMonitorInterfaceMock() override;

    MOCK_METHOD0(RegTrustListenerOnHichainSaStart, int32_t());
    MOCK_METHOD0(IdServiceRegCredMgr, int32_t());
    MOCK_METHOD4(LnnAsyncCallbackDelayHelper, int32_t(SoftBusLooper *, LnnAsyncCallbackFunc, void *, uint64_t));
    MOCK_METHOD1(GetLooper, SoftBusLooper *(int));
};
} // namespace OHOS
#endif // AUTH_HICHAIN_SA_MONITOR_MOCK_H
