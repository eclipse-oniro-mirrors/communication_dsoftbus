/*
 * Copyright (c) 2020~2026 Huawei Device Co., Ltd.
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

#include "nstackx_congestion.h"

#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_util.h"
#include "securec.h"

#include <wlanapi.h>

#define TAG "nStackXCongestion"

#define WIFI_BITRATE_ACCURACY 1000
#define WIFI_SIGNAL_MINIMUM (-100)
#define WIFI_QDISC_LENGTH 1000
#define WIFI_FREQUENCE_ACCURACY 1000

#define MALLOC_MAX_SIZE     (64 * 1024 * 1024) // 100MB

HANDLE g_handle;
GUID g_guid;

int32_t CongModuleInit(void)
{
    DWORD version;
    DWORD err;
    PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
    PWLAN_INTERFACE_INFO pIfInfo;

    err = WlanOpenHandle(WLAN_API_VERSION, NULL, &version, &g_handle);
    if (err != ERROR_SUCCESS) {
        LOGE(TAG, "WlanOpenHandle failed %u", err);
        return NSTACKX_EFAILED;
    }

    err = WlanEnumInterfaces(g_handle, NULL, &pIfList);
    if (err != ERROR_SUCCESS) {
        LOGE(TAG, "WlanEnumInterfaces failed %u", err);
        WlanCloseHandle(g_handle, NULL);
        return NSTACKX_EFAILED;
    }
    for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++) {
        pIfInfo = &pIfList->InterfaceInfo[i];
        if (pIfInfo->isState == wlan_interface_state_connected) {
            (void)memcpy_s(&g_guid, sizeof(GUID), &pIfInfo->InterfaceGuid, sizeof(GUID));
            break;
        }
    }
    WlanFreeMemory(pIfList);
    return NSTACKX_EOK;
}

void CongModuleClean(void)
{
    WlanCloseHandle(g_handle, NULL);
}

int32_t GetWifiInfo(const char *devName, WifiStationInfo *info)
{
    DWORD err;
    PWLAN_CONNECTION_ATTRIBUTES pAttr = NULL;
    PWLAN_BSS_LIST pList = NULL;
    DWORD sz = sizeof(WLAN_CONNECTION_ATTRIBUTES);

    err = WlanQueryInterface(g_handle, &g_guid, wlan_intf_opcode_current_connection, NULL, &sz, &pAttr, NULL);
    if (err != ERROR_SUCCESS) {
        LOGE(TAG, "WlanQueryInterfaces failed %u", err);
        return NSTACKX_EFAILED;
    }
    info->rxRate = pAttr->wlanAssociationAttributes.ulRxRate / WIFI_BITRATE_ACCURACY;
    info->txRate = pAttr->wlanAssociationAttributes.ulTxRate / WIFI_BITRATE_ACCURACY;
    info->signal = (pAttr->wlanAssociationAttributes.wlanSignalQuality >> 1) + WIFI_SIGNAL_MINIMUM;
    err = WlanGetNetworkBssList(g_handle, &g_guid,
                                NULL, dot11_BSS_type_infrastructure,
                                FALSE, NULL, &pList);
    if (err != ERROR_SUCCESS) {
        LOGE(TAG, "WlanGetNetworkBssList failed %u", err);
        WlanFreeMemory(pAttr);
        return NSTACKX_EFAILED;
    }
    for (DWORD i = 0; i < pList->dwNumberOfItems; i++) {
        WLAN_BSS_ENTRY *pEntry = &pList->wlanBssEntries[i];
        if (memcmp(pEntry->dot11Bssid, pAttr->wlanAssociationAttributes.dot11Bssid, sizeof(DOT11_MAC_ADDRESS)) == 0) {
            info->freq = pEntry->ulChCenterFrequency / WIFI_FREQUENCE_ACCURACY;
            break;
        }
    }
    WlanFreeMemory(pList);
    WlanFreeMemory(pAttr);
    return NSTACKX_EOK;
}

int32_t CongestionInitGetWifiHook(GetWifiInfoHook getWifiInfoHook)
{
    (void) getWifiInfoHook;
    return NSTACKX_EOK;
}

int32_t GetQdiscLen(const char *devName, int32_t protocol, uint32_t *len)
{
    (void)devName;
    (void)protocol;
    if (len != NULL) {
        *len = WIFI_QDISC_LENGTH;
    } else {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t GetUsedQdiscLen(const char *devName, int32_t protocol, int32_t *len)
{
    (void)devName;
    (void)protocol;
    if (len != NULL) {
        *len = 0;
    } else {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t GetTotalQdiscLen(const char *devName)
{
    (void)devName;

    return WIFI_QDISC_LENGTH;
}

static int32_t GetEthInfoInner(const char *devName, EthInfo *info, IP_ADAPTER_ADDRESSES *pAddresses)
{
    (void)devName;
    while (pAddresses != NULL) {
        if (pAddresses->OperStatus != IfOperStatusUp) {
            goto L_CONT;
        }
        if (pAddresses->IfType == IF_TYPE_ETHERNET_CSMACD) {
            info->txRate = pAddresses->TransmitLinkSpeed;
            info->rxRate = pAddresses->ReceiveLinkSpeed;
            return;
        }
L_CONT:
        pAddresses = pAddresses->Next;
    }
}

int32_t GetEthInfo(const char *devName, EthInfo *info)
{
    ULONG size = 0;
    IP_ADAPTER_ADDRESSES *pAddresses = NULL;
    IP_ADAPTER_ADDRESSES *current = NULL;
    DWORD retVal;

    (void)devName;
    retVal = GetAdaptersAddresses(AF_UNSPEC, 0, NULL, NULL, &size);
    if (retVal == ERROR_BUFFER_OVERFLOW) {
        if (size > MALLOC_MAX_SIZE) {
            LOGE(TAG, "size is too big");
            return NSTACKX_EFAILED;
        }
        pAddresses = (IP_ADAPTER_ADDRESSES *)malloc(size);
        if (pAddresses == NULL) {
            LOGE(TAG, "malloc failed");
            return NSTACKX_EFAILED;
        }
    }

    retVal = GetAdaptersAddresses(AF_UNSPEC, 0, NULL, pAddresses, &size);
    if (retVal != NO_ERROR) {
        free(pAddresses);
        LOGE(TAG, "GetAdaptersAddresses failed %d", retVal);
        return NSTACKX_EFAILED;
    }

    retVal = GetEthInfoInner(devName, info, pAddresses);
    free(pAddresses);
    return retVal;
}
