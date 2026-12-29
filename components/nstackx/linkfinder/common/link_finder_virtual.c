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

#include "link_finder_ble_disc.h"
#include "link_finder_rpa_mgr.h"
#include "nstackx_error.h"

int32_t LFinderStartAdv(int32_t *advId, const LFinderBleAdvData *data, const LFinderBleAdvParams *param)
{
    (void)advId;
    (void)data;
    (void)param;
    return NSTACKX_NOTSUPPORT;
}

int32_t LFinderGenRpa(const LFinderGenRpaParam *genRpaParam, LFinderBtAddr *rpaOutput)
{
    (void)genRpaParam;
    (void)rpaOutput;
    return NSTACKX_NOTSUPPORT;
}

int32_t LFinderInit(const LFinderFuncRegister *reg)
{
    (void)reg;
    return NSTACKX_NOTSUPPORT;
}

void LFinderDeInit(void) {}

void LFinderSetLogLevel(uint32_t logLevel)
{
    (void)logLevel;
}

int32_t LFinderQueryTrustedDevByRpa(LFinderRpaInfo *rpa, const LFinderBtAddr *btAddr)
{
    (void)rpa;
    (void)btAddr;
    return NSTACKX_NOTSUPPORT;
}

int32_t LFinderUpdateAllRpaInfo(const LFinderRpaInfo *rpaList, uint32_t count)
{
    (void)rpaList;
    (void)count;
    return NSTACKX_NOTSUPPORT;
}

int32_t LFinderRemoveRpaInfo(const LFinderDevKey *devKey)
{
    (void)devKey;
    return NSTACKX_NOTSUPPORT;
}

int32_t LFinderInsertRpaInfo(const LFinderRpaInfo *rpa)
{
    (void)rpa;
    return NSTACKX_NOTSUPPORT;
}
