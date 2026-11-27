/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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
#include "g_enhance_disc_func.h"

#include <dlfcn.h>
#include <stddef.h>

#include "comm_log.h"
#include "disc_coap_capability_public.h"
#include "disc_log.h"
#include "softbus_broadcast_manager.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_init_common.h"

static int32_t BleStartActivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStartPassivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStopActivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStopPassivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStartActiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStartPassiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStopPassiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t BleStopActiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static void BleLinkStatusChanged(LinkStatus status, int32_t ifnameIdx)
{
    (void)status;
    (void)ifnameIdx;
}

static void BleUpdateLocalDeviceInfo(InfoTypeChanged type)
{
    (void)type;
}

static bool BleIsConcern(uint32_t capability)
{
    (void)capability;
    return false;
}

static DiscoveryFuncInterface g_discVirtualFuncInterface = { .Publish = BleStartActivePublish,
    .StartScan = BleStartPassivePublish,
    .Unpublish = BleStopActivePublish,
    .StopScan = BleStopPassivePublish,
    .StartAdvertise = BleStartActiveDiscovery,
    .Subscribe = BleStartPassiveDiscovery,
    .Unsubscribe = BleStopPassiveDiscovery,
    .StopAdvertise = BleStopActiveDiscovery,
    .LinkStatusChanged = BleLinkStatusChanged,
    .UpdateLocalDeviceInfo = BleUpdateLocalDeviceInfo };

static DiscoveryBleDispatcherInterface g_virtualBleInterface = {
    .IsConcern = BleIsConcern,
    .mediumInterface = &g_discVirtualFuncInterface,
};

static int32_t UsbDiscStartActivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UsbDiscStartPassivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UsbDiscStopActivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UsbDiscStopPassivePublish(const PublishOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UsbDiscStartActiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static int32_t UsbDiscStartPassiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_OK;
}

static int32_t UsbDiscStopPassiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_OK;
}

static int32_t UsbDiscStopActiveDiscovery(const SubscribeOption *option)
{
    (void)option;
    return SOFTBUS_NOT_IMPLEMENT;
}

static void UsbDiscLinkStatusChanged(LinkStatus status, int32_t ifnameIdx)
{
    (void)status;
    (void)ifnameIdx;
}

static void UsbDiscUpdateLocalDeviceInfo(InfoTypeChanged type)
{
    (void)type;
}

static bool UsbDiscIsConcern(uint32_t capability)
{
    (void)capability;
    return false;
}

static DiscoveryFuncInterface g_discUsbFuncInterface = { .Publish = UsbDiscStartActivePublish,
    .StartScan = UsbDiscStartPassivePublish,
    .Unpublish = UsbDiscStopActivePublish,
    .StopScan = UsbDiscStopPassivePublish,
    .StartAdvertise = UsbDiscStartActiveDiscovery,
    .Subscribe = UsbDiscStartPassiveDiscovery,
    .Unsubscribe = UsbDiscStopPassiveDiscovery,
    .StopAdvertise = UsbDiscStopActiveDiscovery,
    .LinkStatusChanged = UsbDiscLinkStatusChanged,
    .UpdateLocalDeviceInfo = UsbDiscUpdateLocalDeviceInfo
};

static DiscoveryUsbDispatcherInterface g_usbDiscInterface = {
    .IsConcern = UsbDiscIsConcern,
    .mediumInterface = &g_discUsbFuncInterface,
};


DiscEnhanceFuncList g_discEnhanceFuncList = { NULL };

DiscEnhanceFuncList *DiscEnhanceFuncListGet(void)
{
    return &g_discEnhanceFuncList;
}

/* Wrapper bodies are generated from g_enhance_disc_func_table.h; MANUAL rows
 * get no generated body, theirs (when present) is hand-written below. */
#define DISC_ENHANCE_FUNC(member, sym, ret, params, args, fb)                                  \
    SOFTBUS_VISIBILITY ret sym##Packed params                                                  \
    {                                                                                          \
        DiscEnhanceFuncList *pfnDiscEnhanceFuncList = DiscEnhanceFuncListGet();                \
        if (pfnDiscEnhanceFuncList == NULL) {                                                  \
            return fb;                                                                         \
        }                                                                                      \
        if (SoftBusCheckFuncPointer((void *)(pfnDiscEnhanceFuncList->member)) != SOFTBUS_OK) { \
            COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);           \
            return fb;                                                                         \
        }                                                                                      \
        return (pfnDiscEnhanceFuncList->member)args;                                           \
    }
#define DISC_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb)
#include "g_enhance_disc_func_table.h"
#undef DISC_ENHANCE_FUNC_MANUAL
#undef DISC_ENHANCE_FUNC
#undef G_ENHANCE_DISC_FUNC_TABLE_H

/* Hand-written wrappers for MANUAL rows (conditional compile or
 * non-conventional wrapper name); registration still comes from the table. */
#if !defined(__G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL)
SOFTBUS_VISIBILITY int32_t DiscCoapAssembleBdataPacked(
    const unsigned char *capabilityData, uint32_t dataLen, char *businessData, uint32_t businessDataLen)
{
#ifdef DSOFTBUS_FEATURE_DISC_COAP_CUSTDATA
    return DiscCoapAssembleBdata(capabilityData, dataLen, businessData, businessDataLen);
#else
    DiscEnhanceFuncList *pfnDiscEnhanceFuncList = DiscEnhanceFuncListGet();
    int32_t ret = SoftBusCheckFuncPointer((void *)pfnDiscEnhanceFuncList->discCoapAssembleBdata);
    DISC_CHECK_AND_RETURN_RET_LOGD(ret == SOFTBUS_OK, SOFTBUS_OK, DISC_COAP, "not find DiscCoapAssembleBdata");
    return pfnDiscEnhanceFuncList->discCoapAssembleBdata(capabilityData, dataLen, businessData, businessDataLen);
#endif
}
#endif

/* Registration is unrolled from g_enhance_disc_func_table.h (MANUAL rows
 * register the same way): one dlsym assignment per row. */
SOFTBUS_SYMBOL_EXPORT int32_t DiscRegisterEnhanceFunc(void *soHandle)
{
#define DISC_ENHANCE_FUNC(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_discEnhanceFuncList + offsetof(DiscEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#define DISC_ENHANCE_FUNC_MANUAL(member, sym, ret, params, args, fb) \
    *(void **)((char *)&g_discEnhanceFuncList + offsetof(DiscEnhanceFuncList, member)) = dlsym(soHandle, #sym);
#include "g_enhance_disc_func_table.h"
#undef DISC_ENHANCE_FUNC_MANUAL
#undef DISC_ENHANCE_FUNC
#undef G_ENHANCE_DISC_FUNC_TABLE_H
    return SOFTBUS_OK;
}