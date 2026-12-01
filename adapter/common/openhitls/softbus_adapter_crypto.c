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

#include "softbus_adapter_crypto.h"

#include <securec.h>

#include "bsl_base64.h"
#include "bsl_params.h"
#include "bsl_sal.h"
#include "bsl_types.h"
#include "crypt_eal_cipher.h"
#include "crypt_errno.h"
#include "crypt_eal_codecs.h"
#include "crypt_eal_init.h"
#include "crypt_eal_kdf.h"
#include "crypt_eal_md.h"
#include "crypt_eal_pkey.h"
#include "crypt_eal_rand.h"
#include "crypt_params_key.h"

#include "comm_log.h"
#include "softbus_adapter_file.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

#define SHA256_HASH_LEN 32

/* Minimum dst buffer length required by BSL_BASE64_Encode/Decode, same as the
 * formula inside openHiTLS bsl_base64.c: (len + 2) / 3 * 4 + 1 for encode, and
 * (len + 3) / 4 * 3 for decode. */
#define BASE64_ENCODE_DST_LEN(len) (((len) + 2) / 3 * 4 + 1)
#define BASE64_DECODE_DST_LEN(len) (((len) + 3) / 4 * 3)

#define HITLS_AES_128_KEYLEN 16
#define HITLS_AES_256_KEYLEN 32

static SoftBusMutex g_randomLock;

BSL_SAL_DECLARE_THREAD_ONCE(g_hitlsCryptoOnce);

static void HitlsEalInitRoutine(void)
{
    (void)CRYPT_EAL_Init(CRYPT_EAL_INIT_ALL);
}

static void HitlsCryptoInit(void)
{
    (void)BSL_SAL_ThreadRunOnce(&g_hitlsCryptoOnce, HitlsEalInitRoutine);
}

static CRYPT_CIPHER_AlgId GetGcmAlgIdByKeyLen(uint32_t keyLen)
{
    switch (keyLen) {
        case HITLS_AES_128_KEYLEN:
            return CRYPT_CIPHER_AES128_GCM;
        case HITLS_AES_256_KEYLEN:
            return CRYPT_CIPHER_AES256_GCM;
        default:
            return (CRYPT_CIPHER_AlgId)BSL_CID_UNKNOWN;
    }
}

static CRYPT_CIPHER_AlgId GetCtrAlgIdByKeyLen(uint32_t keyLen)
{
    switch (keyLen) {
        case HITLS_AES_128_KEYLEN:
            return CRYPT_CIPHER_AES128_CTR;
        case HITLS_AES_256_KEYLEN:
            return CRYPT_CIPHER_AES256_CTR;
        default:
            return (CRYPT_CIPHER_AlgId)BSL_CID_UNKNOWN;
    }
}

static int32_t HitlsSetTagLen(CRYPT_EAL_CipherCtx *ctx, uint32_t tagLen)
{
    int32_t ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_SET_TAGLEN, &tagLen, sizeof(tagLen));
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "set gcm tag len fail, ret=%{public}d", ret);
        return SOFTBUS_ENCRYPT_ERR;
    }
    return SOFTBUS_OK;
}

static int32_t HitlsSetDecryptTag(CRYPT_EAL_CipherCtx *ctx, const unsigned char *cipherText,
    uint32_t cipherTextSize, uint32_t tagLen)
{
    int32_t ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_SET_TAG,
        (void *)(cipherText + (cipherTextSize - tagLen)), tagLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm set tag fail, ret=%{public}d", ret);
        return SOFTBUS_DECRYPT_ERR;
    }
    return SOFTBUS_OK;
}

static int32_t HitlsGcmEncryptCore(const AesGcmCipherKey *cipherKey, const unsigned char *plainText,
    uint32_t plainTextSize, unsigned char *cipherText, uint32_t cipherTextLen)
{
    if ((cipherKey == NULL) || (plainText == NULL) || (plainTextSize == 0) || cipherText == NULL ||
        (cipherTextLen < plainTextSize + OVERHEAD_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "Encrypt invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm new ctx fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, GCM_IV_LEN, true);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (HitlsSetTagLen(ctx, TAG_LEN) != SOFTBUS_OK) {
        CRYPT_EAL_CipherFreeCtx(ctx);
        COMM_LOGE(COMM_ADAPTER, "encrypt fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    if (memcpy_s(cipherText, cipherTextLen, cipherKey->iv, GCM_IV_LEN) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "gcm memcpy iv fail.");
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = plainTextSize;
    ret = CRYPT_EAL_CipherUpdate(ctx, plainText, plainTextSize, cipherText + GCM_IV_LEN, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != plainTextSize) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, cipherText + GCM_IV_LEN + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_GET_TAG, cipherText + plainTextSize + GCM_IV_LEN, TAG_LEN);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm get tag fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    CRYPT_EAL_CipherFreeCtx(ctx);
    return (int32_t)(outLen + OVERHEAD_LEN);
}

static int32_t HitlsGcmDecryptCore(const AesGcmCipherKey *cipherKey, const unsigned char *cipherText,
    uint32_t cipherTextSize, unsigned char *plain, uint32_t plainLen)
{
    if ((cipherKey == NULL) || (cipherText == NULL) || (cipherTextSize <= OVERHEAD_LEN) || plain == NULL ||
        (plainLen < cipherTextSize - OVERHEAD_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "Decrypt invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm new ctx fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, GCM_IV_LEN, false);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (HitlsSetTagLen(ctx, TAG_LEN) != SOFTBUS_OK ||
        HitlsSetDecryptTag(ctx, cipherText, cipherTextSize, TAG_LEN) != SOFTBUS_OK) {
        CRYPT_EAL_CipherFreeCtx(ctx);
        COMM_LOGE(COMM_ADAPTER, "decrypt fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t outLen = plainLen;
    ret = CRYPT_EAL_CipherUpdate(ctx, cipherText + GCM_IV_LEN, cipherTextSize - OVERHEAD_LEN, plain, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != cipherTextSize - OVERHEAD_LEN) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    uint8_t finalBuf[TAG_LEN] = { 0 };
    ret = CRYPT_EAL_CipherFinal(ctx, finalBuf, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    CRYPT_EAL_CipherFreeCtx(ctx);
    return (int32_t)outLen;
}

static int32_t HitlsGcm128EncryptCore(const AesGcm128CipherKey *cipherKey, const unsigned char *plainText,
    uint32_t plainTextSize, unsigned char *cipherText, uint32_t cipherTextLen)
{
    if ((cipherKey == NULL) || (plainText == NULL) || (plainTextSize == 0) || cipherText == NULL ||
        (cipherTextLen < plainTextSize + SHORT_TAG_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "Encrypt invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 new ctx fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, GCM_IV_LEN, true);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 encrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    if (HitlsSetTagLen(ctx, SHORT_TAG_LEN) != SOFTBUS_OK) {
        CRYPT_EAL_CipherFreeCtx(ctx);
        COMM_LOGE(COMM_ADAPTER, "encrypt fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = plainTextSize;
    ret = CRYPT_EAL_CipherUpdate(ctx, plainText, plainTextSize, cipherText, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != plainTextSize) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 encrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, cipherText + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 encrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_GET_TAG, cipherText + outLen, SHORT_TAG_LEN);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 get tag fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    CRYPT_EAL_CipherFreeCtx(ctx);
    return (int32_t)(outLen + SHORT_TAG_LEN);
}

static int32_t HitlsGcm128DecryptCore(const AesGcm128CipherKey *cipherKey, const unsigned char *cipherText,
    uint32_t cipherTextSize, unsigned char *plain, uint32_t plainLen)
{
    if ((cipherKey == NULL) || (cipherText == NULL) || (cipherTextSize <= SHORT_TAG_LEN) || plain == NULL ||
        (plainLen < cipherTextSize - SHORT_TAG_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "Decrypt invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 new ctx fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, GCM_IV_LEN, false);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 decrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (HitlsSetTagLen(ctx, SHORT_TAG_LEN) != SOFTBUS_OK ||
        HitlsSetDecryptTag(ctx, cipherText, cipherTextSize, SHORT_TAG_LEN) != SOFTBUS_OK) {
        CRYPT_EAL_CipherFreeCtx(ctx);
        COMM_LOGE(COMM_ADAPTER, "decrypt fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t outLen = plainLen;
    ret = CRYPT_EAL_CipherUpdate(ctx, cipherText, cipherTextSize - SHORT_TAG_LEN, plain, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != cipherTextSize - SHORT_TAG_LEN) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 decrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    uint8_t finalBuf[SHORT_TAG_LEN] = { 0 };
    ret = CRYPT_EAL_CipherFinal(ctx, finalBuf, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm128 decrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    CRYPT_EAL_CipherFreeCtx(ctx);
    return (int32_t)outLen;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusBase64Encode(unsigned char *dst, size_t dlen, size_t *olen,
    const unsigned char *src, size_t slen)
{
    if (dst == NULL || dlen == 0 || olen == NULL || src == NULL || slen == 0) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    *olen = 0;
    uint32_t needLen = (uint32_t)BASE64_ENCODE_DST_LEN(slen);
    char *dstTmp = (char *)SoftBusCalloc(needLen);
    if (dstTmp == NULL) {
        COMM_LOGE(COMM_ADAPTER, "base64 encode calloc fail.");
        return SOFTBUS_MEM_ERR;
    }
    uint32_t tmpLen = needLen;
    int32_t ret = BSL_BASE64_Encode(src, (uint32_t)slen, dstTmp, &tmpLen);
    if (ret != BSL_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "base64 encode fail, ret=%{public}d", ret);
        SoftBusFree(dstTmp);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (tmpLen > dlen) {
        COMM_LOGE(COMM_ADAPTER, "invalid dlen=%{public}zu, olen=%{public}u", dlen, tmpLen);
        SoftBusFree(dstTmp);
        return SOFTBUS_INVALID_PARAM;
    }
    if (memcpy_s(dst, dlen, dstTmp, tmpLen) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "base64 encode memcpy_s fail.");
        SoftBusFree(dstTmp);
        return SOFTBUS_MEM_ERR;
    }
    *olen = tmpLen;
    SoftBusFree(dstTmp);
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusBase64Decode(unsigned char *dst, size_t dlen, size_t *olen,
    const unsigned char *src, size_t slen)
{
    if (dst == NULL || dlen == 0 || olen == NULL || src == NULL || slen == 0) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    *olen = 0;
    uint32_t needLen = (uint32_t)BASE64_DECODE_DST_LEN(slen);
    uint8_t *dstTmp = (uint8_t *)SoftBusCalloc(needLen);
    if (dstTmp == NULL) {
        COMM_LOGE(COMM_ADAPTER, "base64 decode calloc fail.");
        return SOFTBUS_MEM_ERR;
    }
    uint32_t tmpLen = needLen;
    int32_t ret = BSL_BASE64_Decode((const char *)src, (uint32_t)slen, dstTmp, &tmpLen);
    if (ret != BSL_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "base64 decode fail, ret=%{public}d", ret);
        SoftBusFree(dstTmp);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (tmpLen > dlen) {
        COMM_LOGE(COMM_ADAPTER, "invalid dlen=%{public}zu, olen=%{public}u", dlen, tmpLen);
        SoftBusFree(dstTmp);
        return SOFTBUS_INVALID_PARAM;
    }
    if (memcpy_s(dst, dlen, dstTmp, tmpLen) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "base64 decode memcpy_s fail.");
        SoftBusFree(dstTmp);
        return SOFTBUS_MEM_ERR;
    }
    *olen = tmpLen;
    SoftBusFree(dstTmp);
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusGenerateStrHash(const unsigned char *str, uint32_t len, unsigned char *hash)
{
    if (str == NULL || hash == NULL || len == 0) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    uint32_t hashLen = SHA256_HASH_LEN;
    int32_t ret = CRYPT_EAL_Md(CRYPT_MD_SHA256, str, len, hash, &hashLen);
    if (ret != CRYPT_SUCCESS || hashLen != SHA256_HASH_LEN) {
        COMM_LOGE(COMM_ADAPTER, "sha256 calc fail, ret=%{public}d", ret);
        return SOFTBUS_DECRYPT_ERR;
    }
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusGenerateRandomArray(unsigned char *randStr, uint32_t len)
{
    if (randStr == NULL || len == 0) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    if (SoftBusMutexInit(&g_randomLock, NULL) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "init mutex failed.");
        return SOFTBUS_ERR;
    }
    if (SoftBusMutexLock(&g_randomLock) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "lock mutex failed");
        return SOFTBUS_ERR;
    }
    HitlsCryptoInit();
    int32_t ret = CRYPT_EAL_Randbytes(randStr, len);
    SoftBusMutexUnlock(&g_randomLock);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gen random error, ret=%{public}d", ret);
        return SOFTBUS_ERR;
    }
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusGenerateSessionKey(char *key, uint32_t len)
{
    if (SoftBusGenerateRandomArray((unsigned char *)key, len) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "generate sessionKey error.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusEncryptData(AesGcmCipherKey *cipherKey, const unsigned char *input, uint32_t inLen,
    unsigned char *encryptData, uint32_t *encryptLen)
{
    if (cipherKey == NULL || input == NULL || inLen == 0 || encryptData == NULL || encryptLen == NULL ||
        inLen >= UINT32_MAX - OVERHEAD_LEN) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    if (SoftBusGenerateRandomArray(cipherKey->iv, sizeof(cipherKey->iv)) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "generate random iv error.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = inLen + OVERHEAD_LEN;
    int32_t result = HitlsGcmEncryptCore(cipherKey, input, inLen, encryptData, outLen);
    if (result <= 0) {
        COMM_LOGE(COMM_ADAPTER, "encrypt fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    *encryptLen = result;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusEncryptDataWithSeq(AesGcmCipherKey *cipherKey, const unsigned char *input,
    uint32_t inLen, unsigned char *encryptData, uint32_t *encryptLen, int32_t seqNum)
{
    if (cipherKey == NULL || input == NULL || inLen == 0 || encryptData == NULL || encryptLen == NULL ||
        inLen >= UINT32_MAX - OVERHEAD_LEN) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    if (SoftBusGenerateRandomArray(cipherKey->iv, sizeof(cipherKey->iv)) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "generate random iv error.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    if (memcpy_s(cipherKey->iv, sizeof(int32_t), &seqNum, sizeof(int32_t)) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "encrypt fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = inLen + OVERHEAD_LEN;
    int32_t result = HitlsGcmEncryptCore(cipherKey, input, inLen, encryptData, outLen);
    if (result <= 0) {
        COMM_LOGE(COMM_ADAPTER, "encrypt fail.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    *encryptLen = result;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusDecryptData(AesGcmCipherKey *cipherKey, const unsigned char *input, uint32_t inLen,
    unsigned char *decryptData, uint32_t *decryptLen)
{
    if (cipherKey == NULL || input == NULL || inLen <= OVERHEAD_LEN || decryptData == NULL || decryptLen == NULL) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    if (memcpy_s(cipherKey->iv, sizeof(cipherKey->iv), input, GCM_IV_LEN) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "copy iv failed.");
        return SOFTBUS_MEM_ERR;
    }
    uint32_t outLen = inLen - OVERHEAD_LEN;
    int32_t result = HitlsGcmDecryptCore(cipherKey, input, inLen, decryptData, outLen);
    if (result <= 0) {
        COMM_LOGE(COMM_ADAPTER, "decrypt fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    *decryptLen = (uint32_t)result;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusDecryptDataWithSeq(AesGcmCipherKey *cipherKey, const unsigned char *input,
    uint32_t inLen, unsigned char *decryptData, uint32_t *decryptLen, int32_t seqNum)
{
    (void)seqNum;
    return SoftBusDecryptData(cipherKey, input, inLen, decryptData, decryptLen);
}

SOFTBUS_SYMBOL_EXPORT uint32_t SoftBusCryptoRand(void)
{
    int32_t fd = SoftBusOpenFile("/dev/urandom", SOFTBUS_O_RDONLY);
    if (fd < 0) {
        COMM_LOGE(COMM_ADAPTER, "CryptoRand open file fail");
        return 0;
    }
    uint32_t value = 0;
    int32_t len = SoftBusReadFile(fd, &value, sizeof(uint32_t));
    if (len < 0) {
        COMM_LOGE(COMM_ADAPTER, "CryptoRand read file fail");
        SoftBusCloseFile(fd);
        return 0;
    }
    SoftBusCloseFile(fd);
    return value;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusEncryptDataByCtr(
    AesCtrCipherKey *key, const unsigned char *input, uint32_t inLen, unsigned char *encryptData, uint32_t *encryptLen)
{
    if (key == NULL || input == NULL || inLen == 0 || encryptData == NULL || encryptLen == NULL) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    *encryptLen = 0;
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetCtrAlgIdByKeyLen(key->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "ctr new ctx fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, key->key, key->keyLen, key->iv, sizeof(key->iv), true);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "ctr encrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t outLen = inLen;
    ret = CRYPT_EAL_CipherUpdate(ctx, input, inLen, encryptData, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != inLen) {
        COMM_LOGE(COMM_ADAPTER, "ctr encrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, encryptData + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "ctr encrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    *encryptLen = outLen;
    CRYPT_EAL_CipherFreeCtx(ctx);
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusDecryptDataByCtr(
    AesCtrCipherKey *key, const unsigned char *input, uint32_t inLen, unsigned char *decryptData, uint32_t *decryptLen)
{
    if (key == NULL || input == NULL || inLen == 0 || decryptData == NULL || decryptLen == NULL) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    *decryptLen = 0;
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetCtrAlgIdByKeyLen(key->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "ctr new ctx fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, key->key, key->keyLen, key->iv, sizeof(key->iv), false);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "ctr decrypt init fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t outLen = inLen;
    ret = CRYPT_EAL_CipherUpdate(ctx, input, inLen, decryptData, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != inLen) {
        COMM_LOGE(COMM_ADAPTER, "ctr decrypt update fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, decryptData + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "ctr decrypt final fail, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    *decryptLen = outLen;
    CRYPT_EAL_CipherFreeCtx(ctx);
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusEncryptDataByGcm128(AesGcm128CipherKey *cipherKey, const unsigned char *input,
    uint32_t inLen, unsigned char *encryptData, uint32_t *encryptLen)
{
    if (cipherKey == NULL || input == NULL || inLen == 0 || encryptData == NULL || encryptLen == NULL) {
        COMM_LOGE(COMM_ADAPTER, "Encrypt invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    uint32_t outLen = inLen + SHORT_TAG_LEN;
    int32_t result = HitlsGcm128EncryptCore(cipherKey, input, inLen, encryptData, outLen);
    if (result <= 0) {
        COMM_LOGE(COMM_ADAPTER, "HitlsGcm128EncryptCore error.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    *encryptLen = result;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusDecryptDataByGcm128(AesGcm128CipherKey *cipherKey, const unsigned char *input,
    uint32_t inLen, unsigned char *decryptData, uint32_t *decryptLen)
{
    if (cipherKey == NULL || input == NULL || inLen < SHORT_TAG_LEN || decryptData == NULL || decryptLen == NULL) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    uint32_t outLen = inLen - SHORT_TAG_LEN;
    int32_t result = HitlsGcm128DecryptCore(cipherKey, input, inLen, decryptData, outLen);
    if (result <= 0) {
        COMM_LOGE(COMM_ADAPTER, "decrypt fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    *decryptLen = (uint32_t)result;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusCalcHKDF(const uint8_t *inData, uint32_t inLen, uint8_t *outData, uint32_t outLen)
{
    if (outLen > HKDF_BYTES_LEN || inData == NULL || outData == NULL) {
        COMM_LOGE(COMM_ADAPTER, "calc HKDF invalid para.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_KdfCtx *ctx = CRYPT_EAL_KdfNewCtx(CRYPT_KDF_HKDF);
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "hkdf new ctx fail.");
        return SOFTBUS_CALC_HKDF_FAIL;
    }
    uint32_t macId = CRYPT_MAC_HMAC_SHA256;
    uint32_t mode = CRYPT_KDF_HKDF_MODE_FULL;
    BSL_Param params[4] = { BSL_PARAM_END };
    int32_t ret = BSL_PARAM_InitValue(&params[0], CRYPT_PARAM_KDF_MAC_ID, BSL_PARAM_TYPE_UINT32,
        &macId, sizeof(macId));
    if (ret == BSL_SUCCESS) {
        ret = BSL_PARAM_InitValue(&params[1], CRYPT_PARAM_KDF_MODE, BSL_PARAM_TYPE_UINT32,
            &mode, sizeof(mode));
    }
    if (ret == BSL_SUCCESS) {
        ret = BSL_PARAM_InitValue(&params[2], CRYPT_PARAM_KDF_KEY, BSL_PARAM_TYPE_OCTETS,
            (void *)inData, inLen);
    }
    if (ret != BSL_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "hkdf init param fail, ret=%{public}d", ret);
        CRYPT_EAL_KdfFreeCtx(ctx);
        return SOFTBUS_CALC_HKDF_FAIL;
    }
    ret = CRYPT_EAL_KdfSetParam(ctx, params);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "hkdf set param fail, ret=%{public}d", ret);
        CRYPT_EAL_KdfFreeCtx(ctx);
        return SOFTBUS_CALC_HKDF_FAIL;
    }
    uint8_t tmp[HKDF_BYTES_LEN] = { 0 };
    ret = CRYPT_EAL_KdfDerive(ctx, tmp, HKDF_BYTES_LEN);
    CRYPT_EAL_KdfFreeCtx(ctx);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "hkdf derive fail, ret=%{public}d", ret);
        return SOFTBUS_CALC_HKDF_FAIL;
    }
    if (memcpy_s(outData, outLen, tmp, outLen) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "memcpy_s fail.");
        return SOFTBUS_CALC_HKDF_FAIL;
    }
    return SOFTBUS_OK;
}

