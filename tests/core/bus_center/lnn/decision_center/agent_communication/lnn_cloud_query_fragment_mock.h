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

#ifndef LNN_CLOUD_QUERY_FRAGMENT_MOCK_H
#define LNN_CLOUD_QUERY_FRAGMENT_MOCK_H

#include <gmock/gmock.h>
#include <cstdint>
#include <cstddef>

#include "softbus_adapter_thread.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_timer.h"
#include "softbus_adapter_crypto.h"
#include "lnn_event.h"

namespace OHOS {

class LnnCloudQueryFragmentInterface {
public:
    virtual ~LnnCloudQueryFragmentInterface() = default;
    virtual int32_t SoftBusMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr) = 0;
    virtual int32_t SoftBusMutexDestroy(SoftBusMutex *mutex) = 0;
    virtual int32_t SoftBusMutexLockInner(SoftBusMutex *mutex) = 0;
    virtual int32_t SoftBusMutexUnlockInner(SoftBusMutex *mutex) = 0;
    virtual void *SoftBusCalloc(unsigned int size) = 0;
    virtual void SoftBusFree(void *pt) = 0;
    virtual uint64_t SoftBusGetSysTimeMs() = 0;
    virtual uint32_t SoftBusCryptoRand() = 0;
    virtual int32_t LnnSendAgentDataPacked(const char *udid, const char *data, uint32_t length,
        LnnEventExtra *extra, bool isAckMsg) = 0;
};

class LnnCloudQueryFragmentMock : public LnnCloudQueryFragmentInterface {
public:
    LnnCloudQueryFragmentMock();
    ~LnnCloudQueryFragmentMock() override;
    MOCK_METHOD2(SoftBusMutexInit, int32_t(SoftBusMutex *, SoftBusMutexAttr *));
    MOCK_METHOD1(SoftBusMutexDestroy, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusMutexLockInner, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusMutexUnlockInner, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusCalloc, void *(unsigned int));
    MOCK_METHOD1(SoftBusFree, void(void *));
    MOCK_METHOD0(SoftBusGetSysTimeMs, uint64_t());
    MOCK_METHOD0(SoftBusCryptoRand, uint32_t());
    MOCK_METHOD5(LnnSendAgentDataPacked, int32_t(const char *, const char *, uint32_t, LnnEventExtra *, bool));
};

extern LnnCloudQueryFragmentMock *g_cloudQueryFragmentMock;

} // namespace OHOS

#endif // LNN_CLOUD_QUERY_FRAGMENT_MOCK_H
