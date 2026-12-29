/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DEV_H
#define NSTACKX_DEV_H

#include "nstackx_common_header.h"

#ifndef UNUSED
#ifdef __GNUC__
#define UNUSED __attribute__((unused))
#else /* not a GCC */
#define UNUSED
#endif /* GCC */
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* DFile connect type list. */
typedef enum {
    CONNECT_TYPE_NONE = 0,
    CONNECT_TYPE_P2P,
    CONNECT_TYPE_WLAN,
    CONNECT_TYPE_MAX,
} ConnectType;

#define P2P_DEV_NAME_PRE "p2p"
#define WLAN_DEV_NAME_PRE "wlan"
#define ETH_DEV_NAME_PRE "eth"
#define HML_DEV_NAME_PRE "chba"
#define USB_DEV_NAME_PRE "rndis"
#define WIFI_DIRECT_NAME "Wi-Fi Direct"
#define INTERFACE_NETMASK (0xffffff)
#define INTERFCAE_DES_MAX_LENGTH 128
#define INTERFCAE_ADDR_MAX_LENGTH 16
#define INTERFCAE_TYPE_MAX_LENGTH 20
#define INTERFACE_MAX 16
#define SOFTAP_ADDR_KEY (0xc0a82b01)
#define P2P_ADDR_KEY (0xc0a83101)
#define P2P_ADDR_KEY_ONE (0xc0a88901)

NSTACKX_EXPORT int32_t BindToDevice(SocketDesc sockfd, const struct sockaddr_in *localAddr);
#ifdef _WIN32
NSTACKX_EXPORT int32_t GetIfBroadcastAddr(const struct in_addr *ip, char *ipString, size_t ipStringLen);
NSTACKX_EXPORT int32_t GetTargetAdapter(const struct sockaddr_in *dstAddr, InterfaceInfo *localDev);
NSTACKX_EXPORT int32_t GetInterfaceList(InterfaceInfo *interfaceList, int32_t *size);
#endif
NSTACKX_EXPORT int32_t GetIfBroadcastIp(const char *ifName, char *ipString, size_t ipStringLen);
NSTACKX_EXPORT int32_t GetConnectionType(const uint32_t sourceIp, const uint32_t destinationIp,
                                         ConnectType *connectType);
NSTACKX_EXPORT int32_t BindToTargetDev(SocketDesc sockfd, const char *targetInterfaceName);
NSTACKX_EXPORT int32_t GetInterfaceNameByIP(uint32_t sourceIp, char *interfaceName, size_t nameLen);
NSTACKX_EXPORT void BindToDevInTheSameLan(SocketDesc sockfd, const struct sockaddr_in *sockAddr);
NSTACKX_EXPORT int32_t GetConnectionTypeIp6(const struct sockaddr_in6 *addr6, ConnectType *connectType);
int32_t GetConnectionTypeByIfIndex(uint32_t ifIdx, ConnectType *connectType);
int32_t GetConnectionTypeByDev(const uint32_t sourceIp, ConnectType *connectType);

#ifdef __cplusplus
}
#endif

#endif // NSTACKX_DEV_H
