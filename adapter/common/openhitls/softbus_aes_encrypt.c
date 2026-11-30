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

#include "softbus_aes_encrypt.h"

#include <securec.h>

#include "crypt_eal_cipher.h"
#include "crypt_errno.h"
#include "crypt_eal_mac.h"

#include "comm_log.h"
#include "softbus_adapter_crypto.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

#define AES_128_CFB_KEYLEN      16
#define AES_256_CFB_KEYLEN      32
#define AES_128_GCM_KEYLEN      16
#define AES_256_GCM_KEYLEN      32

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusGenerateHmacHash(
    const EncryptKey *randomKey, const uint8_t *rootKey, uint32_t rootKeyLen, uint8_t *hash, uint32_t hashLen)
{
    if (randomKey == NULL || rootKey == NULL || rootKeyLen == 0 || hash == NULL || hashLen < SHA256_MAC_LEN) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_MacCtx *ctx = CRYPT_EAL_MacNewCtx(CRYPT_MAC_HMAC_SHA256);
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "hmac new ctx failed.");
        return SOFTBUS_HMAC_ERR;
    }
    int32_t ret = CRYPT_EAL_MacInit(ctx, rootKey, rootKeyLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "hmac init failed, ret=%{public}d", ret);
        CRYPT_EAL_MacFreeCtx(ctx);
        return SOFTBUS_HMAC_ERR;
    }
    ret = CRYPT_EAL_MacUpdate(ctx, randomKey->key, randomKey->len);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "hmac update failed, ret=%{public}d", ret);
        CRYPT_EAL_MacFreeCtx(ctx);
        return SOFTBUS_HMAC_ERR;
    }
    uint32_t outBufLen = SHA256_MAC_LEN;
    ret = CRYPT_EAL_MacFinal(ctx, hash, &outBufLen);
    CRYPT_EAL_MacFreeCtx(ctx);
    if (ret != CRYPT_SUCCESS || outBufLen != SHA256_MAC_LEN) {
        COMM_LOGE(COMM_ADAPTER, "hmac final failed, ret=%{public}d", ret);
        return SOFTBUS_HMAC_ERR;
    }
    return SOFTBUS_OK;
}

static CRYPT_CIPHER_AlgId GetCfbAlgIdByKeyLen(uint32_t keyLen)
{
    switch (keyLen) {
        case AES_128_CFB_KEYLEN:
            return CRYPT_CIPHER_AES128_CFB;
        case AES_256_CFB_KEYLEN:
            return CRYPT_CIPHER_AES256_CFB;
        default:
            return (CRYPT_CIPHER_AlgId)BSL_CID_UNKNOWN;
    }
}

static int32_t HitlsAesCfbEncrypt(
    AesCipherKey *cipherKey, const AesInputData *inData, int32_t encMode, AesOutputData *outData)
{
    if (cipherKey == NULL || cipherKey->ivLen != AES_IV_LENGTH || inData == NULL || inData->data == NULL ||
        outData == NULL || (encMode != ENCRYPT_MODE && encMode != DECRYPT_MODE)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetCfbAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "cfb new ctx failed.");
        return SOFTBUS_INVALID_PARAM;
    }
    bool enc = (encMode == ENCRYPT_MODE) ? true : false;
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, cipherKey->ivLen, enc);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "cfb cipher init failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = inData->len;
    ret = CRYPT_EAL_CipherUpdate(ctx, inData->data, inData->len, outData->data, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != inData->len) {
        COMM_LOGE(COMM_ADAPTER, "cfb cipher update failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, outData->data + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "cfb cipher final failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    CRYPT_EAL_CipherFreeCtx(ctx);
    outData->len = inData->len;
    return SOFTBUS_OK;
}

static int32_t RootKeyGenerateIvAndSessionKey(const EncryptKey *randomKey, EncryptKey *rootKey, AesCipherKey *cipherKey)
{
    uint8_t result[SHA256_MAC_LEN] = { 0 };
    if (SoftBusGenerateHmacHash(randomKey, rootKey->key, rootKey->len, result, sizeof(result)) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "HitlsHmacSha256 failed.");
        return SOFTBUS_HMAC_ERR;
    }
    if (memcpy_s(cipherKey->key, cipherKey->keyLen, result, AES_SESSION_KEY_LENGTH) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "RootKeyGenerateIvAndSessionKey fill sessionKey failed!");
        (void)memset_s(result, sizeof(result), 0, sizeof(result));
        return SOFTBUS_MEM_ERR;
    }
    if (memcpy_s(cipherKey->iv, cipherKey->ivLen, result + AES_SESSION_KEY_LENGTH,
            SHA256_MAC_LEN - AES_SESSION_KEY_LENGTH) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "RootKeyGenerateIvAndSessionKey fill iv failed!");
        (void)memset_s(result, sizeof(result), 0, sizeof(result));
        return SOFTBUS_MEM_ERR;
    }
    (void)memset_s(result, sizeof(result), 0, sizeof(result));
    return SOFTBUS_OK;
}

static int32_t GenerateIvAndSessionKey(const EncryptKey *randomKey, EncryptKey *rootKey, AesCipherKey *cipherKey)
{
    if (cipherKey == NULL) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    cipherKey->keyLen = AES_SESSION_KEY_LENGTH;
    cipherKey->ivLen = AES_IV_LENGTH;
    cipherKey->key = (uint8_t *)SoftBusCalloc(cipherKey->keyLen);
    if (cipherKey->key == NULL) {
        COMM_LOGE(COMM_ADAPTER, "malloc fail.");
        return SOFTBUS_MALLOC_ERR;
    }
    cipherKey->iv = (uint8_t *)SoftBusCalloc(cipherKey->ivLen);
    if (cipherKey->iv == NULL) {
        SoftBusFree(cipherKey->key);
        COMM_LOGE(COMM_ADAPTER, "malloc fail.");
        return SOFTBUS_MALLOC_ERR;
    }
    if (RootKeyGenerateIvAndSessionKey(randomKey, rootKey, cipherKey) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "RootKeyGenerateIvAndSessionKey failed!");
        (void)memset_s(cipherKey->key, cipherKey->keyLen, 0, cipherKey->keyLen);
        (void)memset_s(cipherKey->iv, cipherKey->ivLen, 0, cipherKey->ivLen);
        SoftBusFree(cipherKey->key);
        SoftBusFree(cipherKey->iv);
        return SOFTBUS_GENERATE_KEY_FAIL;
    }
    return SOFTBUS_OK;
}

static void ClearAesCipherKey(AesCipherKey *cipherKey)
{
    if (cipherKey->key != NULL) {
        (void)memset_s(cipherKey->key, cipherKey->keyLen, 0, cipherKey->keyLen);
        SoftBusFree(cipherKey->key);
        cipherKey->key = NULL;
    }
    if (cipherKey->iv != NULL) {
        (void)memset_s(cipherKey->iv, cipherKey->ivLen, 0, cipherKey->ivLen);
        SoftBusFree(cipherKey->iv);
        cipherKey->iv = NULL;
    }
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusAesCfbRootEncrypt(const AesInputData *inData, const EncryptKey *randomKey,
    EncryptKey *rootKey, int32_t encMode, AesOutputData *outData)
{
    if (inData == NULL || inData->data == NULL || randomKey == NULL || randomKey->key == NULL || rootKey == NULL ||
        rootKey->key == NULL || outData == NULL || (encMode != ENCRYPT_MODE && encMode != DECRYPT_MODE)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    AesCipherKey cipherKey = { 0 };
    AesOutputData encryptData = { .data = (uint8_t *)SoftBusCalloc(inData->len), .len = inData->len };
    if (encryptData.data == NULL) {
        COMM_LOGE(COMM_ADAPTER, "encryptData calloc failed.");
        return SOFTBUS_MEM_ERR;
    }
    if (GenerateIvAndSessionKey(randomKey, rootKey, &cipherKey) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "GenerateIvAndSessionKey failed!");
        SoftBusFree(encryptData.data);
        return SOFTBUS_GENERATE_KEY_FAIL;
    }
    if (HitlsAesCfbEncrypt(&cipherKey, inData, encMode, &encryptData) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "HitlsAesCfb encrypt or decrypt by root key failed.");
        ClearAesCipherKey(&cipherKey);
        SoftBusFree(encryptData.data);
        return SOFTBUS_ENCRYPT_ERR;
    }
    ClearAesCipherKey(&cipherKey);
    outData->len = encryptData.len;
    outData->data = encryptData.data;
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusAesCfbEncrypt(
    const AesInputData *inData, AesCipherKey *cipherKey, int32_t encMode, AesOutputData *outData)
{
    uint8_t random[RANDOM_LENGTH] = { 0 };
    uint8_t result[SHA256_MAC_LEN] = { 0 };

    if (inData == NULL || inData->data == NULL || cipherKey == NULL || cipherKey->ivLen < RANDOM_LENGTH ||
        outData == NULL || (encMode != ENCRYPT_MODE && encMode != DECRYPT_MODE)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    if (memcpy_s(random, sizeof(random), cipherKey->iv, sizeof(random)) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "random memcpy_s failed!");
        return SOFTBUS_MEM_ERR;
    }
    EncryptKey key = { cipherKey->key, cipherKey->keyLen };
    if (SoftBusGenerateHmacHash(&key, random, sizeof(random), result, SHA256_MAC_LEN) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "HitlsHmacSha256 failed.");
        (void)memset_s(random, sizeof(random), 0, sizeof(random));
        return SOFTBUS_HMAC_ERR;
    }
    uint32_t deriveLen = (cipherKey->keyLen < SHA256_MAC_LEN) ? cipherKey->keyLen : SHA256_MAC_LEN;
    (void)memset_s(cipherKey->key, cipherKey->keyLen, 0, cipherKey->keyLen);
    if (memcpy_s(cipherKey->key, cipherKey->keyLen, result, deriveLen) != EOK) {
        COMM_LOGE(COMM_ADAPTER, "fill cipherKey->key failed!");
        (void)memset_s(random, sizeof(random), 0, sizeof(random));
        (void)memset_s(result, sizeof(result), 0, sizeof(result));
        return SOFTBUS_MEM_ERR;
    }
    AesOutputData encryptData = { .data = (uint8_t *)SoftBusCalloc(inData->len), .len = inData->len };
    if (encryptData.data == NULL) {
        COMM_LOGE(COMM_ADAPTER, "encryptData calloc failed.");
        (void)memset_s(random, sizeof(random), 0, sizeof(random));
        (void)memset_s(result, sizeof(result), 0, sizeof(result));
        return SOFTBUS_MALLOC_ERR;
    }
    if (HitlsAesCfbEncrypt(cipherKey, inData, encMode, &encryptData) != SOFTBUS_OK) {
        COMM_LOGE(COMM_ADAPTER, "HitlsAesCfbEncrypt failed.");
        (void)memset_s(random, sizeof(random), 0, sizeof(random));
        (void)memset_s(result, sizeof(result), 0, sizeof(result));
        SoftBusFree(encryptData.data);
        return SOFTBUS_ENCRYPT_ERR;
    }
    (void)memset_s(random, sizeof(random), 0, sizeof(random));
    (void)memset_s(result, sizeof(result), 0, sizeof(result));
    outData->data = encryptData.data;
    outData->len = encryptData.len;
    return SOFTBUS_OK;
}

static CRYPT_CIPHER_AlgId GetAesGcmAlgIdByKeyLen(uint32_t keyLen)
{
    switch (keyLen) {
        case AES_128_GCM_KEYLEN:
            return CRYPT_CIPHER_AES128_GCM;
        case AES_256_GCM_KEYLEN:
            return CRYPT_CIPHER_AES256_GCM;
        default:
            return (CRYPT_CIPHER_AlgId)BSL_CID_UNKNOWN;
    }
}

static int32_t HitlsAesGcmEncrypt(
    const uint8_t *srcData, uint32_t srcDataLen, AesCipherKey *cipherKey, uint8_t *outData, uint32_t *outDataLen)
{
    if (srcData == NULL || srcDataLen == 0 || cipherKey == NULL || outData == NULL || outDataLen == NULL ||
        *outDataLen < (srcDataLen + AES_GCM_TAG_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetAesGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm new ctx failed.");
        return SOFTBUS_ENCRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, cipherKey->ivLen, true);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt init failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t tagLen = AES_GCM_TAG_LEN;
    ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_SET_TAGLEN, &tagLen, sizeof(tagLen));
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm set taglen failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t outLen = srcDataLen;
    ret = CRYPT_EAL_CipherUpdate(ctx, srcData, srcDataLen, outData, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != srcDataLen) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt update failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    uint32_t finalLen = 0;
    ret = CRYPT_EAL_CipherFinal(ctx, outData + outLen, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm encrypt final failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_GET_TAG, outData + outLen, AES_GCM_TAG_LEN);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm get tag failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_ENCRYPT_ERR;
    }
    *outDataLen = outLen + AES_GCM_TAG_LEN;
    CRYPT_EAL_CipherFreeCtx(ctx);
    return SOFTBUS_OK;
}

static int32_t HitlsGcmSetTag(CRYPT_EAL_CipherCtx *ctx, const uint8_t *srcData, uint32_t srcDataLen)
{
    uint32_t tagLen = AES_GCM_TAG_LEN;
    int32_t ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_SET_TAGLEN, &tagLen, sizeof(tagLen));
    if (ret == CRYPT_SUCCESS) {
        ret = CRYPT_EAL_CipherCtrl(ctx, CRYPT_CTRL_SET_TAG,
            (void *)(srcData + (srcDataLen - AES_GCM_TAG_LEN)), AES_GCM_TAG_LEN);
    }
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm set tag failed, ret=%{public}d", ret);
        return SOFTBUS_DECRYPT_ERR;
    }
    return SOFTBUS_OK;
}

static int32_t HitlsAesGcmDecrypt(
    const uint8_t *srcData, uint32_t srcDataLen, AesCipherKey *cipherKey, uint8_t *outData, uint32_t *outDataLen)
{
    if (srcData == NULL || srcDataLen <= AES_GCM_TAG_LEN || cipherKey == NULL || outData == NULL ||
        outDataLen == NULL || *outDataLen < (srcDataLen - AES_GCM_TAG_LEN)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(GetAesGcmAlgIdByKeyLen(cipherKey->keyLen));
    if (ctx == NULL) {
        COMM_LOGE(COMM_ADAPTER, "gcm new ctx failed.");
        return SOFTBUS_DECRYPT_ERR;
    }
    int32_t ret = CRYPT_EAL_CipherInit(ctx, cipherKey->key, cipherKey->keyLen, cipherKey->iv, cipherKey->ivLen, false);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt init failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    if (HitlsGcmSetTag(ctx, srcData, srcDataLen) != SOFTBUS_OK) {
        CRYPT_EAL_CipherFreeCtx(ctx);
        COMM_LOGE(COMM_ADAPTER, "decrypt fail.");
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t outLen = srcDataLen - AES_GCM_TAG_LEN;
    ret = CRYPT_EAL_CipherUpdate(ctx, srcData, srcDataLen - AES_GCM_TAG_LEN, outData, &outLen);
    if (ret != CRYPT_SUCCESS || outLen != srcDataLen - AES_GCM_TAG_LEN) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt update failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    uint32_t finalLen = 0;
    uint8_t finalBuf[AES_GCM_TAG_LEN] = { 0 };
    ret = CRYPT_EAL_CipherFinal(ctx, finalBuf, &finalLen);
    if (ret != CRYPT_SUCCESS) {
        COMM_LOGE(COMM_ADAPTER, "gcm decrypt final failed, ret=%{public}d", ret);
        CRYPT_EAL_CipherFreeCtx(ctx);
        return SOFTBUS_DECRYPT_ERR;
    }
    *outDataLen = outLen;
    CRYPT_EAL_CipherFreeCtx(ctx);
    return SOFTBUS_OK;
}

SOFTBUS_SYMBOL_EXPORT int32_t SoftBusAesGcmEncrypt(
    const AesInputData *inData, AesCipherKey *cipherKey, int32_t encMode, AesOutputData *outData)
{
    if (inData == NULL || inData->data == NULL || cipherKey == NULL || cipherKey->key == NULL ||
        cipherKey->iv == NULL || outData == NULL || (encMode != ENCRYPT_MODE && encMode != DECRYPT_MODE)) {
        COMM_LOGE(COMM_ADAPTER, "invalid param.");
        return SOFTBUS_INVALID_PARAM;
    }
    uint32_t encryptDataLen = inData->len + AES_GCM_TAG_LEN;
    uint8_t *encryptData = (uint8_t *)SoftBusCalloc(encryptDataLen);
    if (encryptData == NULL) {
        COMM_LOGE(COMM_ADAPTER, "encrypt data calloc fail.");
        return SOFTBUS_MALLOC_ERR;
    }
    if (encMode == ENCRYPT_MODE) {
        if (HitlsAesGcmEncrypt(inData->data, inData->len, cipherKey, encryptData, &encryptDataLen) != SOFTBUS_OK) {
            COMM_LOGE(COMM_ADAPTER, "HitlsAesGcmEncrypt failed.");
            SoftBusFree(encryptData);
            return SOFTBUS_ENCRYPT_ERR;
        }
    } else {
        if (HitlsAesGcmDecrypt(inData->data, inData->len, cipherKey, encryptData, &encryptDataLen) != SOFTBUS_OK) {
            COMM_LOGE(COMM_ADAPTER, "HitlsAesGcmDecrypt failed.");
            SoftBusFree(encryptData);
            return SOFTBUS_DECRYPT_ERR;
        }
    }
    outData->data = encryptData;
    outData->len = encryptDataLen;
    return SOFTBUS_OK;
}
