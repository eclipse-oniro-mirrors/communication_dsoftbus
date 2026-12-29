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

#ifndef LINK_FINDER_BLE_DISC_H
#define LINK_FINDER_BLE_DISC_H

#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LFINDER_ADV_DATA_LEN 31
#define LFINDER_RSP_DATA_LEN 31
#define LFINDER_MAX_BLE_ADV_DURATION_MS (15 * 60 * 1000)

/**
 * @brief Enumerates advertisement types.
 *
 */
typedef enum {
    /* * Connectable and scannable undirected advertisement (default) */
    LFINDER_BLE_ADV_IND = 0x00,
    /* * Connectable directed advertisement with a high duty ratio */
    LFINDER_BLE_ADV_DIRECT_IND_HIGH = 0x01,
    /* * Scannable undirected advertisement */
    LFINDER_BLE_ADV_SCAN_IND = 0x02,
    /* * Unconnectable undirected advertisement */
    LFINDER_BLE_ADV_NONCONN_IND = 0x03,
    /* * Connectable directed advertisement with a low duty ratio */
    LFINDER_BLE_ADV_DIRECT_IND_LOW = 0x04,
} LFinderBleAdvType;

/**
 * @brief Enumerates advertising filtering parameters.
 *
 * The parameters specify whether the advertiser uses a whitelist to filter scan or connection requests from scanners.
 *
 */
typedef enum {
    /* * Processing scan and connection requests from all devices */
    LFINDER_BLE_ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY = 0x00,
    /* * Processing connection requests from all devices and only the scan requests from devices in the whitelist */
    LFINDER_BLE_ADV_FILTER_ALLOW_SCAN_WLST_CON_ANY = 0x01,
    /* * Processing scan requests from all devices and only the connection requests from devices in the whitelist */
    LFINDER_BLE_ADV_FILTER_ALLOW_SCAN_ANY_CON_WLST = 0x02,
    /* * Processing only the scan and connection requests from devices in the whitelist */
    LFINDER_BLE_ADV_FILTER_ALLOW_SCAN_WLST_CON_WLST = 0x03,
} LFinderBleAdvFilter;

typedef struct {
    /* *
     * Minimum advertising interval.
     * It is calculated as follows: [N * 0.625 ms], where N indicates the value of this field.
     */
    int32_t minInterval;
    /* *
     * Maximum advertising interval.
     * It is calculated as follows: [N * 0.625 ms], where N indicates the value of this field.
     */
    int32_t maxInterval;
    /* * Advertising type */
    LFinderBleAdvType advType;
    /* * Local address type */
    uint8_t ownAddrType;
    /* * Peer address type */
    uint8_t peerAddrType;
    /* * Peer address */
    LFinderBtAddr peerAddr;
    /* * IRK for generate local address */
    uint8_t ownIrk[LFINDER_IRK_LEN];
    /* * Local peer Udid Hash */
    uint8_t ownUdidHash[LFINDER_UDID_HASH_LEN];
    /* *
     * Advertising channel to be used. For example, <b>0x01</b> indicates that channel 37 is to be used,
     * and <b>0x07</b> indicates that channels 37, 38, and 39 are used.
     */
    int32_t channelMap;
    /* * Advertisement filtering policy based on a whitelist */
    LFinderBleAdvFilter advFilterPolicy;
    /* * Transmit power (dBm) */
    int32_t txPower;
    /* * Advertising duration. It is calculated as follows: [N * 10 ms], where N indicates the value of this field. */
    int32_t duration;
    /* * Rpa input local address. When the address input is 0, new RPA is generated internally;
       * when the address input is not 0, do not generate new RPA */
    LFinderBtAddr localAddr;
} LFinderBleAdvParams;

typedef struct {
    /* * Advertising data */
    uint8_t advData[LFINDER_ADV_DATA_LEN];
    /* * Advertising data length */
    uint32_t advDataLen;
    /* * Scan response data */
    uint8_t rspData[LFINDER_RSP_DATA_LEN];
    /* * Scan response data length */
    uint32_t rspDataLen;
} LFinderBleAdvData;

typedef struct {
    /* * IRK for generate local address */
    uint8_t irk[LFINDER_IRK_LEN];
    /* * Local peer Udid Hash */
    uint8_t udidHash[LFINDER_UDID_HASH_LEN];
} LFinderGenRpaParam;

/**
 * @brief  link_finder obtains the device public MAC and static MAC
 * @note
 * @param  data [in] Indicates the pointer to the advertising data. For details, see {@link LFinderBleAdvData}.
 * @param  param [in] Indicates the pointer to the advertising parameters. For details, see {@link LFinderBleAdvParams}.
 * @param  advId [out] Indicates the advertisement ID, which is allocated by the upper layer of the advertiser.
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderStartAdv(int32_t *advId, const LFinderBleAdvData *data, const LFinderBleAdvParams *param);

/**
 * @brief  link_finder generates local rpa address from irk
 * @note
 * @param  genRpaParam [in] Indicates the pointer to the parameters for generating rpa.
                       For details, see {@link LFinderGenRpaParam}.
 * @param  rpaOutput [out] Indicates the RPA generated. For details, see {@link LFinderBtAddr}.
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderGenRpa(const LFinderGenRpaParam *genRpaParam, LFinderBtAddr *rpaOutput);

#ifdef __cplusplus
}
#endif

#endif