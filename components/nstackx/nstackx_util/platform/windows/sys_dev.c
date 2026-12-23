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

#include "nstackx_dev.h"
#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXDev"

static int32_t GetInterfaceListInner(IP_ADAPTER_INFO *pAdapter, InterfaceInfo *interfaceList, int32_t *size)
{
    while (pAdapter != NULL) {
        PIP_ADDR_STRING pIp = &pAdapter->IpAddressList;
        while (pIp != NULL) {
            if (strcpy_s(interfaceList[*size].name, sizeof(interfaceList[*size].name), pAdapter->Description) != EOK) {
                LOGE(TAG, "GetInterfaceListInner strcpy_s networkname failed");
                return NSTACKX_EFAILED;
            }
            if (strcpy_s(interfaceList[*size].guid, sizeof(interfaceList[*size].guid), pAdapter->AdapterName) != EOK) {
                LOGE(TAG, "GetInterfaceListInner strcpy_s networkguid failed");
                return NSTACKX_EFAILED;
            }
            interfaceList[*size].type = pAdapter->Type;
            inet_pton(AF_INET, pIp->IpAddress.String, &interfaceList[*size].ipAddr);
            inet_pton(AF_INET, pIp->IpMask.String, &interfaceList[*size].ipMask);
            (*size)++;

            if (*size == INTERFACE_MAX) {
                LOGD(TAG, "interface num = INTERFACE_MAX,break!");
                return NSTACKX_EOK;
            }
            pIp = pIp->Next;
        }
        pAdapter = pAdapter->Next;
    }
    return NSTACKX_EOK;
}

int32_t GetInterfaceList(InterfaceInfo *interfaceList, int32_t *size)
{
    IP_ADAPTER_INFO *pAdapterInfo = NULL;
    IP_ADAPTER_INFO *pAdapter = NULL;
    int32_t i = 0;
    ULONG err;
    ULONG adapterInfoLen = sizeof(IP_ADAPTER_INFO);
    pAdapterInfo = (IP_ADAPTER_INFO *)malloc(sizeof(IP_ADAPTER_INFO));
    if (pAdapterInfo == NULL) {
        LOGE(TAG, "pAdapterInfo malloc failed");
        return NSTACKX_ENOMEM;
    }
    err = GetAdaptersInfo(pAdapterInfo, &adapterInfoLen);
    if (err == ERROR_BUFFER_OVERFLOW) {
        free(pAdapterInfo);
        pAdapterInfo = (IP_ADAPTER_INFO *)malloc(adapterInfoLen);
        if (pAdapterInfo == NULL) {
            LOGE(TAG, "pAdapterInfo malloc failed");
            return NSTACKX_ENOMEM;
        }
        err = GetAdaptersInfo(pAdapterInfo, &adapterInfoLen);
        if (err != NO_ERROR) {
            LOGE(TAG, "GetAdaptersInfo failed with error: %d", err);
            goto L_END;
        }
    } else if (err != NO_ERROR) {
        LOGE(TAG, "GetAdaptersInfo failed with error: %d", err);
        goto L_END;
    }
    pAdapter = pAdapterInfo;
    err = GetInterfaceListInner(pAdapter, interfaceList, &i);
L_END:
    *size = i;
    free(pAdapterInfo);
    return err;
}

static void DetermineType(const InterfaceInfo *info, ConnectType *type)
{
    if (info->type == IF_TYPE_IEEE80211) {
        *type = CONNECT_TYPE_WLAN;
        if (strstr(info->name, WIFI_DIRECT_NAME) != NULL) {
            *type = CONNECT_TYPE_P2P;
        }
    } else if (info->type == MIB_IF_TYPE_ETHERNET) {
        *type = CONNECT_TYPE_P2P;
    } else {
        *type = CONNECT_TYPE_NONE;
    }
}

int32_t GetConnectionTypeByDev(const uint32_t sourceIp, ConnectType *connectType)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    for (int i = 0; i < interfaceInfoSize; i++) {
        if (sourceIp == interfaceList[i].ipAddr) {
            DetermineType(&interfaceList[i], connectType);
            return NSTACKX_EOK;
        }
    }
    LOGE(TAG, "get connect type failed");
    return NSTACKX_EFAILED;
}

int32_t GetConnectionTypeByIfIndex(uint32_t ifIdx, ConnectType *connectType)
{
    (void)ifIdx;
    *connectType = CONNECT_TYPE_NONE
    return NSTACKX_EOK;
}

static int32_t CopyInterfaceName(InterfaceInfo *info, char *interfaceName, size_t nameLen)
{
    if (info->type == IF_TYPE_IEEE80211) {
        if (strstr(info->name, WIFI_DIRECT_NAME) != NULL) {
            if (strcpy_s(interfaceName, nameLen, P2P_DEV_NAME_PRE) != EOK) {
                LOGE(TAG, "strcpy_s failed");
                return NSTACKX_EFAILED;
            }
        } else {
            if (strcpy_s(interfaceName, nameLen, WLAN_DEV_NAME_PRE) != EOK) {
                LOGE(TAG, "strcpy_s failed");
                return NSTACKX_EFAILED;
            }
        }
    } else if (info->type == MIB_IF_TYPE_ETHERNET) {
        if (strcpy_s(interfaceName, nameLen, ETH_DEV_NAME_PRE) != EOK) {
            LOGE(TAG, "strcpy failed");
            return NSTACKX_EFAILED;
        }
    } else {
        if (strcpy_s(interfaceName, nameLen, USB_DEV_NAME_PRE) != EOK) {
            LOGE(TAG, "strcpy failed");
            return NSTACKX_EFAILED;
        }
    }
    if (strcat_s(interfaceName, IFNAMSIZ, info->name) != EOK) {
        LOGE(TAG, "strcat failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t GetInterfaceNameByIP(uint32_t sourceIp, char *interfaceName, size_t nameLen)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    for (int i = 0; i < interfaceInfoSize; i++) {
        if (sourceIp == interfaceList[i].ipAddr) {
            return CopyInterfaceName(&interfaceList[i], interfaceName, nameLen);
        }
    }
    LOGE(TAG, "GetInterFaceNameByIP failed");
    return NSTACKX_EFAILED;
}

/*
 * If localAddr isn't NULL, bind to interface correspond to ip,
 * otherwise, bind to interface which is choosed by strategy.
 */
int32_t BindToDevice(SocketDesc sockfd, const struct sockaddr_in *localAddr)
{
    const struct sockaddr_in *bindAddr = NULL;
    uint32_t ethNameLen = (uint32_t)strlen(ETH_DEV_NAME_PRE);
    uint32_t wlanNameLen = (uint32_t)strlen(WLAN_DEV_NAME_PRE);
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int32_t interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    if (interfaceInfoSize == 0) {
        return NSTACKX_EFAILED;
    }
    struct sockaddr_in tempAddr;
    for (int32_t i = 0; i < interfaceInfoSize; i++) {
        if (localAddr != NULL) {
            if (localAddr->sin_addr.s_addr == interfaceList[i].ipAddr) {
                bindAddr = localAddr;
                break;
            }
        } else {
            /* strategy: ethernet have higher priority */
            tempAddr.sin_family = AF_INET;
            tempAddr.sin_port = 0;
            tempAddr.sin_addr.s_addr = interfaceList[i].ipAddr;
            if (memcmp(interfaceList[i].name, ETH_DEV_NAME_PRE, ethNameLen) == 0) {
                bindAddr = &tempAddr;
                break;
            } else if (memcmp(interfaceList[i].name, WLAN_DEV_NAME_PRE, wlanNameLen) == 0) {
                bindAddr = &tempAddr;
                break;
            }
        }
    }
    if (bindAddr == NULL) {
        LOGE(TAG, "coap bind device fail,bindAddr is NULL");
        return NSTACKX_EFAILED;
    }

    if (bind(sockfd, (struct sockaddr *)bindAddr, sizeof(struct sockaddr_in))) {
        LOGW(TAG, "bind failed %d", GetErrno());
    }

    return NSTACKX_EOK;
}

int32_t GetIfBroadcastIp(const char *ifName, char *ipString, size_t ipStringLen)
{
    (void) ifName;
    (void) ipString;
    (void) ipStringLen;
    return NSTACKX_EOK;
}

int32_t GetIfBroadcastAddr(const struct in_addr *ip, char *ipString, size_t ipStringLen)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    unsigned long broadcastAddr;
    for (int i = 0; i < interfaceInfoSize; i++) {
        if (interfaceList[i].ipAddr == ip->s_addr) {
            broadcastAddr = interfaceList[i].ipAddr | (~interfaceList[i].ipMask);
            if (inet_ntop(AF_INET, &broadcastAddr, ipString, ipStringLen) == NULL) {
                LOGE(TAG, "convert broadcast to string failed");
                return NSTACKX_EFAILED;
            }
            return NSTACKX_EOK;
        }
    }
    LOGE(TAG, "GetIfBroadcastAddr failed");
    return NSTACKX_EFAILED;
}

int32_t GetTargetAdapter(const struct sockaddr_in *dstAddr, InterfaceInfo *localDev)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    for (int i = 0; i < interfaceInfoSize; i++) {
        if (interfaceList[i].ipAddr == dstAddr->sin_addr.s_addr) {
            if (memcpy_s(localDev, sizeof(InterfaceInfo),
                &interfaceList[i], sizeof(InterfaceInfo)) != NSTACKX_EOK) {
                LOGE(TAG, "GetTargetAdapter memcpy_s failed");
                return NSTACKX_EFAILED;
            }
            return NSTACKX_EOK;
        }
    }
    LOGE(TAG, "GetTargetAdapter failed");
    return NSTACKX_EFAILED;
}

int32_t BindToTargetDev(SocketDesc sockfd, const char *targetInterfaceName)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return NSTACKX_EFAILED;
    }
    for (int i = 0; i < interfaceInfoSize; i++) {
        if (strcmp(interfaceList[i].name, targetInterfaceName) == 0) {
            struct sockaddr_in tempAddr;
            tempAddr.sin_family = AF_INET;
            tempAddr.sin_port = 0;
            tempAddr.sin_addr.s_addr = interfaceList[i].ipAddr;
            return BindToDevice(sockfd, &tempAddr);
        }
    }
    LOGE(TAG, "bind to target dev failed");
    return NSTACKX_EFAILED;
}

/**
 * Find out target device with given destination IP address
 *
 * Note: this method hard-coded destination netmask as INTERFACE_NETMASK.
 * To fully solve this problem, we need destination ip and netmask when the session established
 */
void BindToDevInTheSameLan(SocketDesc sockfd, const struct sockaddr_in *dstAddr)
{
    InterfaceInfo interfaceList[INTERFACE_MAX];
    int interfaceInfoSize = 0;
    if (GetInterfaceList(interfaceList, &interfaceInfoSize) == NSTACKX_EFAILED) {
        LOGE(TAG, "GetInterfaceList failed");
        return;
    }
    for (int i = 0; i < interfaceInfoSize; i++) {
        if ((dstAddr->sin_addr.s_addr & INTERFACE_NETMASK) == (interfaceList[i].ipAddr & INTERFACE_NETMASK)) {
            struct sockaddr_in tempAddr;
            tempAddr.sin_family = AF_INET;
            tempAddr.sin_port = 0;
            tempAddr.sin_addr.s_addr = interfaceList[i].ipAddr;
            (void)BindToDevice(sockfd, &tempAddr);
            return;
        }
    }
    LOGE(TAG, "bind to dev in the same Lan failed");
}
