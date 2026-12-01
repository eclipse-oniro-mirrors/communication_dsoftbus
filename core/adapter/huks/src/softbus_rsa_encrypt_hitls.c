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

#include "softbus_rsa_encrypt_backend.h"

#include <securec.h>
#include "bsl_sal.h"

#include "bsl_types.h"
#include "crypt_eal_codecs.h"
#include "crypt_errno.h"
#include "crypt_eal_pkey.h"
#include "crypt_params_key.h"
#include "crypt_eal_init.h"
#include "crypt_types.h"

#include "comm_log.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"
#include "softbus_rsa_encrypt_struct.h"

BSL_SAL_DECLARE_THREAD_ONCE(g_rsaEalOnce);

static void HitlsRsaEalInitRoutine(void)
{
    (void)CRYPT_EAL_Init(CRYPT_EAL_INIT_ALL);
}

static void HitlsRsaEalInitOnce(void)
{
    (void)BSL_SAL_ThreadRunOnce(&g_rsaEalOnce, HitlsRsaEalInitRoutine);
}

int32_t DataToPublicKey(const uint8_t *bufKey, int32_t bufKeyLen, RsaPeerPubKey **pubKey)
{
    if (bufKey == NULL || bufKeyLen < 0 || pubKey == NULL) {
        COMM_LOGE(COMM_UTILS, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    HitlsRsaEalInitOnce();
    BSL_Buffer encode = { (uint8_t *)bufKey, (uint32_t)bufKeyLen };
    CRYPT_EAL_PkeyCtx **key = (CRYPT_EAL_PkeyCtx **)pubKey;
    int32_t ret = CRYPT_EAL_DecodeBuffKey(BSL_FORMAT_ASN1, CRYPT_PUBKEY_SUBKEY, &encode, NULL, 0, key);
    if (ret != CRYPT_SUCCESS || *key == NULL) {
        COMM_LOGE(COMM_UTILS, "decode public key failed, ret=%{public}d", ret);
        return SOFTBUS_BIO_ERR;
    }
    return SOFTBUS_OK;
}

int32_t EncryptByPublicKey(const uint8_t *src, uint32_t srcLen, RsaPeerPubKey *pubKey, uint8_t *out, uint32_t outLen)
{
    if (src == NULL || srcLen == 0 || pubKey == NULL || out == NULL || outLen < SOFTBUS_RSA_ENCRYPT_LEN) {
        COMM_LOGE(COMM_UTILS, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_PkeyCtx *pkey = (CRYPT_EAL_PkeyCtx *)pubKey;
    int32_t mdId = CRYPT_MD_SHA256;
    int32_t mgfId = CRYPT_MD_SHA1;
    BSL_Param oaepParam[3] = {
        {CRYPT_PARAM_RSA_MD_ID, BSL_PARAM_TYPE_INT32, &mdId, sizeof(mdId), 0},
        {CRYPT_PARAM_RSA_MGF1_ID, BSL_PARAM_TYPE_INT32, &mgfId, sizeof(mgfId), 0},
        BSL_PARAM_END,
    };
    int32_t ret = CRYPT_EAL_PkeyCtrl(pkey, CRYPT_CTRL_SET_RSA_RSAES_OAEP, oaepParam, 0);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_UTILS, "set rsa oaep failed, ret=%{public}d", ret);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t cipherLen = outLen;
    ret = CRYPT_EAL_PkeyEncrypt(pkey, src, srcLen, out, &cipherLen);
    if (ret != CRYPT_SUCCESS || cipherLen != outLen) {
        COMM_LOGE(COMM_UTILS, "pkey encrypt failed, ret=%{public}d", ret);
        return SOFTBUS_ENCRYPT_ERR;
    }
    return SOFTBUS_OK;
}

void RsaPeerPubKeyFree(RsaPeerPubKey *pubKey)
{
    CRYPT_EAL_PkeyFreeCtx((CRYPT_EAL_PkeyCtx *)pubKey);
}
