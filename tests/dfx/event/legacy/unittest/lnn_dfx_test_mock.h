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

#ifndef LNN_DFX_TEST_MOCK_H
#define LNN_DFX_TEST_MOCK_H

#include <gmock/gmock.h>
#include <mutex>

#include "legacy/softbus_adapter_hisysevent.h"
#include "legacy/softbus_hisysevt_common.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_thread.h"
#include "softbus_adapter_timer.h"

namespace OHOS {
class LnnDfxInterface {
public:
    LnnDfxInterface() {};
    virtual ~LnnDfxInterface() {};

    virtual int32_t SoftBusMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr) = 0;
    virtual int32_t SoftBusMutexDestroy(SoftBusMutex *mutex) = 0;
    virtual int32_t SoftBusMutexLockInner(SoftBusMutex *mutex) = 0;
    virtual int32_t SoftBusMutexUnlockInner(SoftBusMutex *mutex) = 0;
    virtual void *SoftBusCalloc(unsigned int size) = 0;
    virtual void SoftBusFree(void *pt) = 0;
    virtual int32_t SoftBusGetTime(SoftBusSysTime *sysTime) = 0;
    virtual SoftBusEvtReportMsg *SoftbusCreateEvtReportMsg(int32_t paramNum) = 0;
    virtual void SoftbusFreeEvtReportMsg(SoftBusEvtReportMsg *msg) = 0;
    virtual int32_t SoftbusWriteHisEvt(SoftBusEvtReportMsg *msg) = 0;
    virtual int32_t SetStatisticEvtReportFunc(StatisticEvtType type, StatisticEvtReportFunc func) = 0;
};

class LnnDfxInterfaceMock : public LnnDfxInterface {
public:
    LnnDfxInterfaceMock();
    ~LnnDfxInterfaceMock() override;

    MOCK_METHOD2(SoftBusMutexInit, int32_t(SoftBusMutex *, SoftBusMutexAttr *));
    MOCK_METHOD1(SoftBusMutexDestroy, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusMutexLockInner, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusMutexUnlockInner, int32_t(SoftBusMutex *));
    MOCK_METHOD1(SoftBusCalloc, void *(unsigned int));
    MOCK_METHOD1(SoftBusFree, void(void *));
    MOCK_METHOD1(SoftBusGetTime, int32_t(SoftBusSysTime *));
    MOCK_METHOD1(SoftbusCreateEvtReportMsg, SoftBusEvtReportMsg *(int32_t));
    MOCK_METHOD1(SoftbusFreeEvtReportMsg, void(SoftBusEvtReportMsg *));
    MOCK_METHOD1(SoftbusWriteHisEvt, int32_t(SoftBusEvtReportMsg *));
    MOCK_METHOD2(SetStatisticEvtReportFunc, int32_t(StatisticEvtType, StatisticEvtReportFunc));
};
} // namespace OHOS
#endif // LNN_DFX_TEST_MOCK_H
