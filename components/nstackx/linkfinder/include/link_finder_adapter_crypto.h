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

#ifndef LINK_FINDER_ADAPTER_CRYPTO_H
#define LINK_FINDER_ADAPTER_CRYPTO_H

#include <stdint.h>
#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t LFinderAdapterGenerateRandomArray(uint8_t *randomArray, uint32_t len);

int32_t LFinderAdapterEncryptDataByCtr(LFinderAesCtrCipherKey *key, const uint8_t *input, uint32_t inLen,
    uint8_t *encryptData, uint32_t *encryptLen);

void LFinderAdapterCryptoInit(const LFinderFuncAdapterCrypto *crypto);

void LFinderAdapterCryptoDeInit(void);
#ifdef __cplusplus
}
#endif

#endif /* LINK_FINDER_ADAPTER_CRYPTO_H */
