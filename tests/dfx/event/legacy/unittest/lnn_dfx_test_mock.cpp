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

#include "lnn_dfx_test_mock.h"

namespace OHOS {
void *g_lnnDfxInterface = nullptr;
LnnDfxInterfaceMock::LnnDfxInterfaceMock()
{
    g_lnnDfxInterface = reinterpret_cast<void *>(this);
}

LnnDfxInterfaceMock::~LnnDfxInterfaceMock()
{
    g_lnnDfxInterface = nullptr;
}

static LnnDfxInterface *GetLnnDfxInterface()
{
    return reinterpret_cast<LnnDfxInterface *>(g_lnnDfxInterface);
}
} // namespace OHOS

extern "C" {
int32_t SoftBusMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr)
{
    return OHOS::GetLnnDfxInterface()->SoftBusMutexInit(mutex, mutexAttr);
}

int32_t SoftBusMutexDestroy(SoftBusMutex *mutex)
{
    return OHOS::GetLnnDfxInterface()->SoftBusMutexDestroy(mutex);
}

int32_t SoftBusMutexLockInner(SoftBusMutex *mutex)
{
    return OHOS::GetLnnDfxInterface()->SoftBusMutexLockInner(mutex);
}

int32_t SoftBusMutexUnlockInner(SoftBusMutex *mutex)
{
    return OHOS::GetLnnDfxInterface()->SoftBusMutexUnlockInner(mutex);
}

void *SoftBusCalloc(unsigned int size)
{
    return OHOS::GetLnnDfxInterface()->SoftBusCalloc(size);
}

void SoftBusFree(void *pt)
{
    return OHOS::GetLnnDfxInterface()->SoftBusFree(pt);
}

int32_t SoftBusGetTime(SoftBusSysTime *sysTime)
{
    return OHOS::GetLnnDfxInterface()->SoftBusGetTime(sysTime);
}

SoftBusEvtReportMsg *SoftbusCreateEvtReportMsg(int32_t paramNum)
{
    return OHOS::GetLnnDfxInterface()->SoftbusCreateEvtReportMsg(paramNum);
}

void SoftbusFreeEvtReportMsg(SoftBusEvtReportMsg *msg)
{
    return OHOS::GetLnnDfxInterface()->SoftbusFreeEvtReportMsg(msg);
}

int32_t SoftbusWriteHisEvt(SoftBusEvtReportMsg *msg)
{
    return OHOS::GetLnnDfxInterface()->SoftbusWriteHisEvt(msg);
}

int32_t SetStatisticEvtReportFunc(StatisticEvtType type, StatisticEvtReportFunc func)
{
    return OHOS::GetLnnDfxInterface()->SetStatisticEvtReportFunc(type, func);
}
}
