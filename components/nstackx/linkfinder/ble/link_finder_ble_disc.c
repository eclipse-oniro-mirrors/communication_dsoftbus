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
#include "securec.h"
#include "c_header/ohos_bt_def.h"
#include "c_header/ohos_bt_gap.h"
#include "c_header/ohos_bt_gatt.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_inner.h"
#include "link_finder_adapter_bluetooth.h"
#include "link_finder_rpa_util.h"
#include "link_finder_util.h"

int32_t LFinderStartAdv(int32_t *advId, const LFinderBleAdvData *data, const LFinderBleAdvParams *param)
{
    if (advId == NULL || data == NULL || param == NULL) {
        LFLOGE("start adv param: advId or data or param is null");
        return NSTACKX_EINVAL;
    }
    if (data->advDataLen > LFINDER_ADV_DATA_LEN || data->rspDataLen > LFINDER_RSP_DATA_LEN) {
        LFLOGE("start adv param: advDataLen or rspDataLen is invalid");
        return NSTACKX_EINVAL;
    }
    if (param->duration < 0 || param->duration > LFINDER_MAX_BLE_ADV_DURATION_MS) {
        LFLOGE("start adv param: duration is invalid");
        return NSTACKX_EINVAL;
    }
    if (param->ownAddrType != BLE_ADDR_RANDOM) {
        LFLOGE("start adv param: ownAddrType not supported:%d", param->ownAddrType);
        return NSTACKX_EINVAL;
    }
    if (!LFinderIsInited()) {
        LFLOGE("disc has not inited");
        return NSTACKX_EFAILED;
    }
    LFLOGI("LFinderStartAdv enter, duartion:%d", param->duration);
    return LFinderAdapterStartAdv(advId, data, param);
}

int32_t LFinderGenRpa(const LFinderGenRpaParam *genRpaParam, LFinderBtAddr *rpaOutput)
{
    if (rpaOutput == NULL || genRpaParam == NULL) {
        LFLOGE("gen rpa: rpaOutput or genRpaParam is null");
        return NSTACKX_EINVAL;
    }
    if (LFinderGenRpaFromIrk(rpaOutput, genRpaParam->irk, sizeof(genRpaParam->irk),
                             genRpaParam->udidHash, sizeof(genRpaParam->udidHash)) != NSTACKX_EOK) {
        LFLOGE("gen rpa from irk error");
        return NSTACKX_EFAILED;
    }
    LFinderDumpRpaInfo dump = { .irk = (uint8_t *)genRpaParam->irk, .irkLen = sizeof(genRpaParam->irk),
        .udidHash = (uint8_t *)genRpaParam->udidHash, .udidHashLen = sizeof(genRpaParam->udidHash),
        .addr = (uint8_t *)rpaOutput->addr, .addrLen = sizeof(rpaOutput->addr) };
    LFinderDumpRpaCommonInfo("LFinder Gen Rpa, param print", &dump);
    return NSTACKX_EOK;
}
