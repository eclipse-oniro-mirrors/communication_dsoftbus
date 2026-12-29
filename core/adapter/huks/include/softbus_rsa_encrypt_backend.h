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

#ifndef SOFTBUS_RSA_ENCRYPT_BACKEND_H
#define SOFTBUS_RSA_ENCRYPT_BACKEND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Opaque peer public key handle. The concrete type is defined by each crypto backend:
 * - openssl backend (dsoftbus_feature_encrypt == 1): RSA *
 * - openhitls backend (dsoftbus_feature_encrypt == 2): CRYPT_EAL_PkeyCtx *
 */
typedef void RsaPeerPubKey;

int32_t EncryptByPublicKey(const uint8_t *src, uint32_t srcLen, RsaPeerPubKey *pubKey, uint8_t *out, uint32_t outLen);

int32_t DataToPublicKey(const uint8_t *bufKey, int32_t bufKeyLen, RsaPeerPubKey **pubKey);

void RsaPeerPubKeyFree(RsaPeerPubKey *pubKey);

#ifdef __cplusplus
}
#endif

#endif /* SOFTBUS_RSA_ENCRYPT_BACKEND_H */
