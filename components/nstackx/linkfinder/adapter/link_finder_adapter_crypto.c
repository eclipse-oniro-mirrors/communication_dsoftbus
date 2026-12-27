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

#include "link_finder_adapter_crypto.h"
#include "securec.h"
#include "nstackx_error.h"
#include "link_finder_log.h"

static LFinderFuncAdapterCrypto g_crypto = { NULL, NULL };

int32_t LFinderAdapterGenerateRandomArray(uint8_t *randomArray, uint32_t len)
{
    if (g_crypto.genRandomArray == NULL) {
        LFLOGE("crypto gen random array adapter is null");
        return NSTACKX_EFAILED;
    }
    LFLOGD("crypto gen random array start");
    return g_crypto.genRandomArray(randomArray, len);
}

int32_t LFinderAdapterEncryptDataByCtr(LFinderAesCtrCipherKey *key, const uint8_t *input, uint32_t inLen,
    uint8_t *encryptData, uint32_t *encryptLen)
{
    if (g_crypto.encrypt == NULL) {
        LFLOGE("crypto encrypt adapter is null");
        return NSTACKX_EFAILED;
    }
    LFLOGD("crypto encrypt start");
    return g_crypto.encrypt(key, input, inLen, encryptData, encryptLen);
}

void LFinderAdapterCryptoInit(const LFinderFuncAdapterCrypto *crypto)
{
    g_crypto.encrypt = crypto->encrypt;
    g_crypto.genRandomArray = crypto->genRandomArray;
}

void LFinderAdapterCryptoDeInit(void)
{
    g_crypto.encrypt = NULL;
    g_crypto.genRandomArray = NULL;
}
