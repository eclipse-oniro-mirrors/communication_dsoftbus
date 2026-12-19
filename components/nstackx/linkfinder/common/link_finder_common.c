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

#include "link_finder_common.h"
#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_adapter_crypto.h"
#include "link_finder_adapter_anonymizer.h"
#include "link_finder_inner.h"

static bool g_lFinderIsInited = false;

bool LFinderIsRpaAddr(const uint8_t *addr)
{
    if (addr == NULL) {
        LFLOGE("addr input is null");
        return false;
    }
    return !(((addr)[0] & (LFINDER_BLE_RESOLVE_ADDR_MASK)) ^ (LFINDER_BLE_RESOLVE_ADDR_MSB));
}

int32_t LFinderInit(const LFinderFuncRegister *reg)
{
    LFLOGI("LFinderInit enter");
    if (reg == NULL || reg->userLogCallback == NULL || reg->crypto.encrypt == NULL ||
        reg->crypto.genRandomArray == NULL || reg->anonymizer.anonymize == NULL ||
        reg->anonymizer.anonymizeFree == NULL) {
        LFLOGE("register param is null");
        return NSTACKX_EINVAL;
    }
    int32_t ret;
#ifdef ENABLE_USER_LOG
    ret = SetLogCallback(reg->userLogCallback);
    if (ret != NSTACKX_EOK) {
        LFLOGE("register user log callback fail");
        return ret;
    }
#endif
    ret = LFinderRpaMgrInit(reg->maxOnlineDevices);
    if (ret != NSTACKX_EOK) {
        LFLOGE("rpa mgr init fail");
        return ret;
    }
    LFinderAdapterCryptoInit(&reg->crypto);
    LFinderAdapterAnonymizerInit(&reg->anonymizer);

    g_lFinderIsInited = true;
#ifdef ENABLE_USER_LOG
    LFinderSetLogLevel(reg->logLevel);
#else
    SetLogLevel(reg->logLevel);
#endif
    LFLOGI("LFinderInit success");
    return NSTACKX_EOK;
}

void LFinderDeInit(void)
{
    LFLOGI("LFinderDeInit enter");
    if (LFinderRpaMgrDeInit() != NSTACKX_EOK) {
        LFLOGE("LFinderDeInit fail");
        return;
    }
    LFinderAdapterCryptoDeInit();
    LFinderAdapterAnonymizerDeInit();
    g_lFinderIsInited = false;
    return;
}

void LFinderSetLogLevel(uint32_t logLevel)
{
    if (!g_lFinderIsInited) {
        return;
    }
    return LFinderInnerSetLogLevel(logLevel);
}

bool LFinderIsInited(void)
{
    return g_lFinderIsInited;
}
