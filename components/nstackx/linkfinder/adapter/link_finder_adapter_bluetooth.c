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

#include "link_finder_adapter_bluetooth.h"
#include "securec.h"
#include "c_header/ohos_bt_gatt.h"
#include "nstackx_error.h"
#include "link_finder_adapter_anonymizer.h"
#include "link_finder_log.h"
#include "link_finder_util.h"
#include "link_finder_rpa_util.h"
#include "link_finder_inner.h"

static void LFinderDumpBleAdvParam(const char *desc, const LFinderBleAdvParams *param, const uint8_t *addr,
    uint32_t addrLen)
{
    LFinderDumpRpaInfo dump = { .irk = (uint8_t *)param->ownIrk, .irkLen = sizeof(param->ownIrk),
        .udidHash = (uint8_t *)param->ownUdidHash, .udidHashLen = sizeof(param->ownUdidHash),
        .addr = (uint8_t *)addr, .addrLen = addrLen };
    LFinderDumpRpaCommonInfo(desc, &dump);
}

static int32_t LFinderSetAdvRawData(StartAdvRawData *rawData, const LFinderBleAdvData *data)
{
    (void)memset_s(rawData, sizeof(StartAdvRawData), 0x00, sizeof(StartAdvRawData));
    if (data->advDataLen != 0) {
        rawData->advDataLen = data->advDataLen;
        rawData->advData = (uint8_t *)calloc(1U, rawData->advDataLen);
        if (rawData->advData == NULL) {
            LFLOGE("malloc adv data error");
            return NSTACKX_ENOMEM;
        }
        (void)memcpy_s(rawData->advData, rawData->advDataLen, data->advData, data->advDataLen);
    }
    if (data->rspDataLen != 0) {
        rawData->rspDataLen = data->rspDataLen;
        rawData->rspData = (uint8_t *)calloc(1U, rawData->rspDataLen);
        if (rawData->rspData == NULL) {
            LFLOGE("malloc rsp data error");
            if (rawData->advData != NULL) {
                free(rawData->advData);
            }
            return NSTACKX_ENOMEM;
        }
        (void)memcpy_s(rawData->rspData, rawData->rspDataLen, data->rspData, data->rspDataLen);
    }
    return NSTACKX_EOK;
}

static bool LFinderAdapterIsEmptyAddr(const uint8_t *addr, size_t len)
{
    uint8_t addrEmpty[LFINDER_MAC_ADDR_LEN] = {0};
    return (memcmp(addr, addrEmpty, len) == 0);
}

static int32_t ConfigRpaAddrFromInput(const LFinderBleAdvParams *param, AdvOwnAddrParams *addrParam)
{
    if (param == NULL || addrParam == NULL) {
        LFLOGE("invalid param or addrparam");
        return NSTACKX_EINVAL;
    }

    if (LFinderAdapterIsEmptyAddr(param->localAddr.addr, LFINDER_MAC_ADDR_LEN)) {
        LFinderBtAddr ownAddr;
        if (LFinderGenRpaFromIrk(&ownAddr, param->ownIrk, sizeof(param->ownIrk), param->ownUdidHash,
                                 sizeof(param->ownUdidHash)) != NSTACKX_EOK) {
            LFLOGE("gen rpa from irk error");
            return NSTACKX_EFAILED;
        }
        (void)memcpy_s(addrParam->addr, sizeof(addrParam->addr), ownAddr.addr, sizeof(ownAddr.addr));
    } else {
        if (!LFinderIsRpaAddr(param->localAddr.addr)) {
            LFLOGE("rpa addr in rpa input is illegal");
            return NSTACKX_EINVAL;
        }
        (void)memcpy_s(addrParam->addr, sizeof(addrParam->addr), param->localAddr.addr, sizeof(param->localAddr.addr));
    }
    return NSTACKX_EOK;
}

static void LFinderAdapterFreeRawData(StartAdvRawData *rawData)
{
    if (rawData->advData != NULL) {
        free(rawData->advData);
        rawData->advData = NULL;
    }
    if (rawData->rspData != NULL) {
        free(rawData->rspData);
        rawData->rspData = NULL;
    }
}

int32_t LFinderAdapterStartAdv(int32_t *advId, const LFinderBleAdvData *data, const LFinderBleAdvParams *param)
{
    BleAdvParams advParam;
    (void)memset_s(&advParam, sizeof(BleAdvParams), 0x00, sizeof(BleAdvParams));
    if (memcpy_s(advParam.peerAddr.addr, sizeof(advParam.peerAddr.addr), param->peerAddr.addr,
        sizeof(param->peerAddr.addr)) != EOK) {
        LFLOGE("copy advParam peerAddr addr error");
        return NSTACKX_EFAILED;
    }

    StartAdvRawData rawData;
    if (LFinderSetAdvRawData(&rawData, data) != NSTACKX_EOK) {
        LFLOGE("set adv raw data error");
        return NSTACKX_EFAILED;
    }

    advParam.minInterval = param->minInterval;
    advParam.maxInterval = param->maxInterval;
    advParam.advType = (BleAdvType)param->advType;
    advParam.ownAddrType = param->ownAddrType;
    advParam.peerAddrType = param->peerAddrType;

    advParam.channelMap = param->channelMap;
    advParam.advFilterPolicy = (BleAdvFilter)param->advFilterPolicy;
    advParam.txPower = param->txPower;
    advParam.duration = param->duration;

    int32_t retryLeftCount = 3;
    int32_t ret;
    do {
        AdvOwnAddrParams addrParam = {0};
        addrParam.addrType = param->ownAddrType;
        ret = ConfigRpaAddrFromInput(param, &addrParam);
        if (ret != NSTACKX_EOK) {
            LFLOGE("config rpaAddr from input failed");
            LFinderAdapterFreeRawData(&rawData);
            return ret;
        }
        LFinderDumpBleAdvParam("start adv with addr", param, addrParam.addr, sizeof(addrParam.addr));
        ret = BleStartAdvWithAddr(advId, &rawData, &advParam, &addrParam);
        if (ret == OHOS_BT_STATUS_DUPLICATED_ADDR) {
            LFLOGW("BleStartAdvWithAddr failed by duplicate addr, need retry configRpaAddr, retry left count:%d",
                retryLeftCount);
        }
        retryLeftCount--;
    } while ((retryLeftCount >= 0) && (ret == OHOS_BT_STATUS_DUPLICATED_ADDR) &&
        (LFinderAdapterIsEmptyAddr(param->localAddr.addr, LFINDER_MAC_ADDR_LEN)));
    LFinderAdapterFreeRawData(&rawData);
    LFLOGI("start adv with addr ret:%d", ret);
    return ret;
}
