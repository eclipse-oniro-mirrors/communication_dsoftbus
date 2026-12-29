/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef DNET_DEVICE_QCOM_H
#define DNET_DEVICE_QCOM_H
#include "device.h"

typedef struct {
    uint32_t centerFreq;
    uint64_t onTime;
    uint64_t busyTime;
    uint64_t txTime;
    uint64_t rxTime;
} QcomLLStat;

typedef struct {
    Device device;
    uint32_t wlan0IfIndex;
    QcomLLStat stat;
    bool isFirstGetWorkingChload;
    uint32_t reqId;
} DeviceQcom;

DeviceOpt *GetQcomOpt(void);

#endif
