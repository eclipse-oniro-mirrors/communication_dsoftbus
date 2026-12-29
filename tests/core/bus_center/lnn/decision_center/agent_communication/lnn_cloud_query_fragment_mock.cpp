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

#include "lnn_cloud_query_fragment_mock.h"

#include <cerrno>
#include <cstdlib>
#include <securec.h>

namespace OHOS {
LnnCloudQueryFragmentMock *g_cloudQueryFragmentMock = nullptr;

LnnCloudQueryFragmentMock::LnnCloudQueryFragmentMock() {}
LnnCloudQueryFragmentMock::~LnnCloudQueryFragmentMock() {}
} // namespace OHOS

extern "C" {
int32_t SoftBusMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusMutexInit(mutex, mutexAttr);
    }
    if (mutex != nullptr) {
        mutex->mutex = 1;
        mutex->holder = 0;
    }
    return SOFTBUS_OK;
}

int32_t SoftBusMutexDestroy(SoftBusMutex *mutex)
{
    (void)mutex;
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusMutexDestroy(mutex);
    }
    return SOFTBUS_OK;
}

int32_t SoftBusMutexLockInner(SoftBusMutex *mutex)
{
    (void)mutex;
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusMutexLockInner(mutex);
    }
    return SOFTBUS_OK;
}

int32_t SoftBusMutexUnlockInner(SoftBusMutex *mutex)
{
    (void)mutex;
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusMutexUnlockInner(mutex);
    }
    return SOFTBUS_OK;
}

void *SoftBusCalloc(unsigned int size)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusCalloc(size);
    }
    void *ptr = calloc(1u, size);
    if (ptr == nullptr) {
        return nullptr;
    }
    return ptr;
}

void SoftBusFree(void *pt)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        OHOS::g_cloudQueryFragmentMock->SoftBusFree(pt);
        return;
    }
    free(pt);
}

uint64_t SoftBusGetSysTimeMs(void)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusGetSysTimeMs();
    }
    return 0;
}

uint32_t SoftBusCryptoRand(void)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->SoftBusCryptoRand();
    }
    return 0;
}

int32_t LnnSendAgentDataPacked(const char *udid, const char *data, uint32_t length,
    LnnEventExtra *extra, bool isAckMsg)
{
    if (OHOS::g_cloudQueryFragmentMock != nullptr) {
        return OHOS::g_cloudQueryFragmentMock->LnnSendAgentDataPacked(udid, data, length, extra, isAckMsg);
    }
    return SOFTBUS_OK;
}
} // extern "C"
