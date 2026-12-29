/*
 * Copyright (c) 2023-2026 Huawei Device Co., Ltd.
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

#include <openssl/bn.h>
#include <openssl/ossl_typ.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <securec.h>

#include "comm_log.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"
#include "softbus_rsa_encrypt_struct.h"

static BN_CTX *GetRsaBigNum(const BIGNUM *modNum, BIGNUM **base, BIGNUM **result, uint8_t **buf, int32_t *bufNum)
{
    if (modNum == NULL || base == NULL || result == NULL || buf == NULL || bufNum == NULL) {
        COMM_LOGE(COMM_UTILS, "invalid param.");
        return NULL;
    }
    BN_CTX *ctx = BN_CTX_new();
    if (ctx == NULL) {
        return NULL;
    }
    BN_CTX_start(ctx);
    *base = BN_CTX_get(ctx);
    *result = BN_CTX_get(ctx);
    if (*base == NULL || *result == NULL) {
        COMM_LOGE(COMM_UTILS, "BN_CTX_get failed.");
        BN_CTX_end(ctx);
        BN_CTX_free(ctx);
        return NULL;
    }
    *bufNum = BN_num_bytes(modNum);
    if (*bufNum == 0) {
        COMM_LOGE(COMM_UTILS, "BN_num_bytes failed.");
        BN_CTX_end(ctx);
        BN_CTX_free(ctx);
        return NULL;
    }
    if (*buf != NULL) {
        OPENSSL_clear_free(*buf, *bufNum);
        *buf = NULL;
    }
    *buf = OPENSSL_malloc(*bufNum);
    if (*buf == NULL) {
        COMM_LOGE(COMM_UTILS, "OPENSSL_malloc failed.");
        BN_CTX_end(ctx);
        BN_CTX_free(ctx);
        return NULL;
    }
    return ctx;
}

int32_t EncryptByPublicKey(const uint8_t *src, uint32_t srcLen, RsaPeerPubKey *pubKey, uint8_t *out, uint32_t outLen)
{
    if (src == NULL || srcLen == 0 || pubKey == NULL || out == NULL || outLen < SOFTBUS_RSA_ENCRYPT_LEN) {
        COMM_LOGE(COMM_UTILS, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    const RSA *rsa = (const RSA *)pubKey;
    int32_t ret = SOFTBUS_ENCRYPT_ERR;
    uint8_t *buf = NULL;
    int32_t bufNum = 0;
    BIGNUM *base = NULL;
    BIGNUM *result = NULL;
    BN_CTX *ctx = NULL;

    const BIGNUM *modNum = RSA_get0_n(rsa);
    const BIGNUM *exp = RSA_get0_e(rsa);
    if ((BN_num_bits(modNum) > OPENSSL_RSA_MAX_MODULUS_BITS) || (BN_ucmp(modNum, exp) <= 0) ||
        ((BN_num_bits(modNum) > OPENSSL_RSA_SMALL_MODULUS_BITS) && (BN_num_bits(exp) > OPENSSL_RSA_MAX_PUBEXP_BITS))) {
        COMM_LOGE(COMM_UTILS, "invalid param rsa.");
        return SOFTBUS_INVALID_PARAM;
    }
    do {
        ctx = GetRsaBigNum(modNum, &base, &result, &buf, &bufNum);
        if (ctx == NULL) {
            COMM_LOGE(COMM_UTILS, "GetRsaBigNum failed.");
            break;
        }
        const EVP_MD *md = EVP_sha256();
        const EVP_MD *mgf1md = EVP_sha1();
        ret = RSA_padding_add_PKCS1_OAEP_mgf1(buf, bufNum, src, srcLen, NULL, 0, md, mgf1md);
        if (ret <= 0 || BN_bin2bn(buf, bufNum, base) == NULL || BN_ucmp(base, modNum) >= 0) {
            COMM_LOGE(COMM_UTILS, "RSA_padding_add_PKCS1_OAEP_mgf1 failed or invalid BIGNUM param .");
            break;
        }
        BN_mod_exp_mont(result, base, exp, modNum, ctx, NULL);
        ret = BN_bn2binpad(result, out, bufNum);
        if (ret < 0) {
            COMM_LOGE(COMM_UTILS, "BN_bn2binpad failed.");
            break;
        }
        ret = SOFTBUS_OK;
    } while (0);
    if (ctx != NULL) {
        BN_CTX_end(ctx);
        BN_CTX_free(ctx);
    }
    OPENSSL_clear_free(buf, bufNum);
    buf = NULL;
    return ret;
}

int32_t DataToPublicKey(const uint8_t *bufKey, int32_t bufKeyLen, RsaPeerPubKey **pubKey)
{
    int32_t res;
    BIO *pBio = NULL;

    if (bufKey == NULL || bufKeyLen < 0 || pubKey == NULL) {
        COMM_LOGE(COMM_UTILS, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    pBio = BIO_new(BIO_s_mem());
    if (pBio == NULL) {
        COMM_LOGE(COMM_UTILS, "Bio data malloc failed.");
        return SOFTBUS_BIO_ERR;
    }
    res = BIO_write(pBio, bufKey, bufKeyLen);
    if (res <= 0) {
        COMM_LOGE(COMM_UTILS, "Bio data write failed.");
        BIO_free(pBio);
        return SOFTBUS_BIO_ERR;
    }
    RSA **key = (RSA **)pubKey;
    *key = d2i_RSA_PUBKEY_bio(pBio, NULL);
    if (*key == NULL) {
        COMM_LOGE(COMM_UTILS, "Data transfer public key failed.");
        BIO_free(pBio);
        return SOFTBUS_BIO_ERR;
    }
    BIO_free(pBio);
    return SOFTBUS_OK;
}

void RsaPeerPubKeyFree(RsaPeerPubKey *pubKey)
{
    RSA_free((RSA *)pubKey);
}
