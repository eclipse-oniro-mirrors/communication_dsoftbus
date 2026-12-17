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

#include "sys_congestion.h"

#include "nstackx_congestion.h"
#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_util.h"
#include "securec.h"

#define WIFI_QDISC_LENGTH 1000

#define WIFI_STA_INFO_FAKE_RX_RATE 216
#define WIFI_STA_INFO_FAKE_TX_RATE 432
#define WIFI_STA_INFO_FAKE_SIGNAL (-22)
#define U16_TYPE_LENGTH 16

int32_t CongModuleInit(void)
{
    return NSTACKX_EOK;
}

void CongModuleClean(void)
{
}

int32_t GetWifiInfo(const char *devName, WifiStationInfo *wifiStationInfo)
{
    (void)devName;
    wifiStationInfo->rxRate = WIFI_STA_INFO_FAKE_RX_RATE;
    wifiStationInfo->txRate = WIFI_STA_INFO_FAKE_TX_RATE;
    wifiStationInfo->signal = WIFI_STA_INFO_FAKE_SIGNAL;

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

static inline uint32_t EthtoolCmdSpeed(const struct ethtool_cmd *cmd)
{
    return (cmd->speed_hi << U16_TYPE_LENGTH) | cmd->speed;
}

int32_t GetEthInfo(const char *devName, EthInfo *info)
{
    int sock;
    struct ifreq ifr;
    struct ethtool_cmd cmd;
    int rc;

    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (sock < 0) {
        return NSTACKX_EFAILED;
    }

    if (strcpy_s(ifr.ifr_name, sizeof(ifr.ifr_name), devName) != EOK) {
        close(sock);
        return NSTACKX_EFAILED;
    }
    ifr.ifr_data = (char *)&cmd;
    cmd.cmd = ETHTOOL_GSET;

    rc = ioctl(sock, SIOCETHTOOL, &ifr);
    if (rc < 0) {
        close(sock);
        return NSTACKX_EFAILED;
    }

    info->txRate = EthtoolCmdSpeed(&cmd);
    info->rxRate = info->txRate;
    close(sock);
    return NSTACKX_EOK;
}
