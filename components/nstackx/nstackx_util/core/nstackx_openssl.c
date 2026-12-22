/*
 * Copyright (C) 2021 Huawei Device Co., Ltd.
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

#include "nstackx_openssl.h"
#include "nstackx_error.h"
#include "nstackx_log.h"
#include "securec.h"

#if defined(SSL_AND_CRYPTO_INCLUDED) && defined(NSTACKX_WITH_LINUX_STANDARD)
#include <sys/auxv.h>
#endif

#ifdef BUILD_FOR_WINDOWS
#if (defined(_MSC_VER) && !defined(__clang__)) || \
    ((defined(__GNUC__) || defined(__clang__)) && defined(__AES__) && defined(__PCLMUL__))
#if defined(__GNC__)
#include <cpuid.h>
#elif define(_MSC_VER)
#include <intrin.h>
#endif
#include <immintrin.h>

#define WINDOWS_AESNI_SUPPORT
#define WIN_AESNI_ECI_IDX 2
#endif

#ifndef bit_AES
#define bit_AES (1<<25)
#endif
#endif // BUILD_FOR_WINDOWS

#define TAG "nStackXDFile"

#ifdef SSL_AND_CRYPTO_INCLUDED
#ifdef NSTACKX_WITH_OPENHITLS
#include "crypt_eal_cipher.h"
#include "crypt_errno.h"
#include "crypt_eal_init.h"
#include "crypt_eal_rand.h"
#include "bsl_sal.h"
BSL_SAL_DECLARE_THREAD_ONCE(g_nstackxCryptoOnce);

static void NstackxEalInitRoutine(void)
{
    (void)CRYPT_EAL_Init(CRYPT_EAL_INIT_ALL);
}

static void NstackxCryptoInit(void)
{
    (void)BSL_SAL_ThreadRunOnce(&g_nstackxCryptoOnce, NstackxEalInitRoutine);
}

int32_t GetRandBytes(uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0) {
        LOGE(TAG, "buf is NULL or illegal length %u", len);
        return NSTACKX_EFAILED;
    }
    NstackxCryptoInit();
    if (CRYPT_EAL_Randbytes(buf, len) != CRYPT_SUCCESS) {
        LOGE(TAG, "get rand_bytes failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

NSTACKX_CRYPT_CTX *CreateCryptCtx()
{
    LOGI(TAG, "hitls CreateCryptCtx");
    return NULL;
}

void ClearCryptCtx(NSTACKX_CRYPT_CTX *ctx)
{
    if (ctx != NULL) {
        CRYPT_EAL_CipherFreeCtx((CRYPT_EAL_CipherCtx *)ctx);
    }
}

static int32_t GetCipherAlgId(const CryptPara *cryptPara)
{
    if (cryptPara->cipherType == CIPHER_CHACHA) {
        return CRYPT_CIPHER_CHACHA20_POLY1305;
    }
    if (cryptPara->cipherType == CIPHER_AES_GCM) {
        switch (cryptPara->keylen) {
            case AES_128_KEY_LENGTH:
                return CRYPT_CIPHER_AES128_GCM;
            case AES_192_KEY_LENGTH:
                return CRYPT_CIPHER_AES192_GCM;
            case AES_256_KEY_LENGTH:
                return CRYPT_CIPHER_AES256_GCM;
            default:
                return BSL_CID_UNKNOWN;
        }
    }
    return BSL_CID_UNKNOWN;
}

static int32_t GetOrCreateCryptCtx(CryptPara *cryptPara)
{
    if (cryptPara->ctx != NULL) {
        return NSTACKX_EOK;
    }
    CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx((CRYPT_CIPHER_AlgId)GetCipherAlgId(cryptPara));
    if (ctx == NULL) {
        LOGE(TAG, "new cipher ctx failed");
        return NSTACKX_EFAILED;
    }
    cryptPara->ctx = (NSTACKX_CRYPT_CTX *)ctx;
    return NSTACKX_EOK;
}

static int32_t SetAadAndTagLen(CryptPara *cryptPara)
{
    /* ChaCha20-Poly1305 tag is fixed to 16 bytes per RFC 8439 and its provider does
     * not implement CRYPT_CTRL_SET_TAGLEN; only GCM needs an explicit taglen. */
    if (cryptPara->cipherType != CIPHER_CHACHA) {
        uint32_t tagLen = GCM_TAG_LENGTH;
        if (CRYPT_EAL_CipherCtrl(cryptPara->ctx, CRYPT_CTRL_SET_TAGLEN, &tagLen, sizeof(tagLen)) !=
            CRYPT_SUCCESS) {
            LOGE(TAG, "set taglen error");
            return NSTACKX_EFAILED;
        }
    }
    if (CRYPT_EAL_CipherCtrl(cryptPara->ctx, CRYPT_CTRL_SET_AAD, cryptPara->aad,
        cryptPara->aadLen) != CRYPT_SUCCESS) {
        LOGE(TAG, "set aad error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t InitEncryptCtx(CryptPara *cryptPara)
{
    if (cryptPara->aadLen == 0 || GetOrCreateCryptCtx(cryptPara) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    cryptPara->ivLen = GCM_IV_LENGTH;
    if (GetRandBytes(cryptPara->iv, cryptPara->ivLen) != NSTACKX_EOK) {
        LOGE(TAG, "get rand iv failed");
        return NSTACKX_EFAILED;
    }
    if (CRYPT_EAL_CipherInit(cryptPara->ctx, cryptPara->key, cryptPara->keylen, cryptPara->iv,
        cryptPara->ivLen, true) != CRYPT_SUCCESS) {
        LOGE(TAG, "encrypt init error");
        return NSTACKX_EFAILED;
    }
    if (SetAadAndTagLen(cryptPara) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint32_t AesGcmEncryptVec(AesVec *vec, uint32_t vecNum, CryptPara *cryptPara, uint8_t *outBuf,
                          uint32_t outLen)
{
    uint32_t retLen = 0;
    if (vecNum == 0 || outLen <= GCM_ADDED_LEN || cryptPara == NULL ||
        vec == NULL || outBuf == NULL) {
        LOGE(TAG, "Invaid para");
        return 0;
    }
    if (InitEncryptCtx(cryptPara) != NSTACKX_EOK) {
        LOGE(TAG, "InitEncryptCtx error");
        return 0;
    }

    for (uint32_t i = 0; i < vecNum; i++) {
        uint32_t length = outLen - GCM_ADDED_LEN - retLen;
        if ((outLen - GCM_ADDED_LEN) < (retLen + vec[i].len)) {
            LOGE(TAG, "outBuf len %u is less to %u bytes input", outLen, retLen + vec[i].len);
            return 0;
        }
        if (CRYPT_EAL_CipherUpdate(cryptPara->ctx, vec[i].buf, vec[i].len, outBuf + retLen,
            &length) != CRYPT_SUCCESS || length != vec[i].len) {
            LOGE(TAG, "encrypt data error");
            return 0;
        }
        retLen += length;
    }
    uint32_t finalLen = 0;
    if (CRYPT_EAL_CipherFinal(cryptPara->ctx, outBuf + retLen, &finalLen) != CRYPT_SUCCESS || finalLen != 0) {
        LOGE(TAG, "encrypt final error");
        return 0;
    }
    if (CRYPT_EAL_CipherCtrl(cryptPara->ctx, CRYPT_CTRL_GET_TAG, outBuf + retLen, GCM_TAG_LENGTH) != CRYPT_SUCCESS) {
        LOGE(TAG, "get tag error.");
        return 0;
    }
    retLen += GCM_TAG_LENGTH;
    if (memcpy_s(outBuf + retLen, outLen - retLen, cryptPara->iv, cryptPara->ivLen) != EOK) {
        LOGE(TAG, "pad iv error.");
        return 0;
    }
    retLen += cryptPara->ivLen;
    return retLen;
}

uint32_t AesGcmEncrypt(const uint8_t *inBuf, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuf,
                       uint32_t outLen)
{
    AesVec vec;
    vec.buf = inBuf;
    vec.len = inLen;
    return AesGcmEncryptVec(&vec, 1, cryptPara, outBuf, outLen);
}

static int32_t InitDecryptCtx(CryptPara *cryptPara)
{
    if (cryptPara->ivLen != GCM_IV_LENGTH || cryptPara->aadLen == 0 ||
        GetOrCreateCryptCtx(cryptPara) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (CRYPT_EAL_CipherInit(cryptPara->ctx, cryptPara->key, cryptPara->keylen, cryptPara->iv,
        cryptPara->ivLen, false) != CRYPT_SUCCESS) {
        LOGE(TAG, "decrypt init error");
        return NSTACKX_EFAILED;
    }
    if (SetAadAndTagLen(cryptPara) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint32_t AesGcmDecrypt(uint8_t *inBuf, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuf,
                       uint32_t outLen)
{
    uint32_t retLen;
    uint32_t dataLen;
    uint8_t buffer[GCM_TAG_LENGTH] = {0};
    if (inLen <= GCM_ADDED_LEN || outLen < inLen - GCM_ADDED_LEN || cryptPara == NULL ||
        inBuf == NULL || outBuf == NULL) {
        LOGE(TAG, "Invaid para");
        return 0;
    }
    cryptPara->ivLen = GCM_IV_LENGTH;
    if (memcpy_s(cryptPara->iv, cryptPara->ivLen, inBuf + (inLen - GCM_IV_LENGTH), GCM_IV_LENGTH) != EOK) {
        return 0;
    }
    if (InitDecryptCtx(cryptPara) != NSTACKX_EOK) {
        LOGE(TAG, "InitDecryptCtx error");
        return 0;
    }
    dataLen = inLen - GCM_ADDED_LEN;
    if (CRYPT_EAL_CipherCtrl(cryptPara->ctx, CRYPT_CTRL_SET_TAG, inBuf + dataLen, GCM_TAG_LENGTH) != CRYPT_SUCCESS) {
        LOGE(TAG, "set tag error.");
        return 0;
    }
    retLen = outLen; /* hitls CipherUpdate outLen is in/out: pass the out capacity on input. */
    if (CRYPT_EAL_CipherUpdate(cryptPara->ctx, inBuf, dataLen, outBuf, &retLen) != CRYPT_SUCCESS ||
        retLen != dataLen) {
        LOGE(TAG, "decrypt data error");
        return 0;
    }
    uint32_t finalLen = 0;
    if (CRYPT_EAL_CipherFinal(cryptPara->ctx, buffer, &finalLen) != CRYPT_SUCCESS || finalLen != 0) {
        LOGE(TAG, "data verify error");
        return 0;
    }
    return retLen;
}

uint8_t IsCryptoIncluded(void)
{
    return NSTACKX_TRUE;
}

/* Probe by actually creating a cipher ctx, mirroring the openssl backend's
 * EVP_get_cipherbyname semantics: a known name whose provider is compiled in
 * reports supported, anything else (or a pruned build) reports unsupported. */
static const struct {
    const char *name;
    CRYPT_CIPHER_AlgId algId;
} g_cipherNameMap[] = {
    { CHACHA20_POLY1305_NAME, CRYPT_CIPHER_CHACHA20_POLY1305 },
    { "aes-128-gcm", CRYPT_CIPHER_AES128_GCM },
    { "aes-192-gcm", CRYPT_CIPHER_AES192_GCM },
    { "aes-256-gcm", CRYPT_CIPHER_AES256_GCM },
};

uint8_t QueryCipherSupportByName(char *name)
{
    if (name == NULL) {
        return NSTACKX_FALSE;
    }
    for (uint32_t i = 0; i < sizeof(g_cipherNameMap) / sizeof(g_cipherNameMap[0]); i++) {
        if (strcmp(name, g_cipherNameMap[i].name) != 0) {
            continue;
        }
        CRYPT_EAL_CipherCtx *ctx = CRYPT_EAL_CipherNewCtx(g_cipherNameMap[i].algId);
        if (ctx == NULL) {
            break;
        }
        CRYPT_EAL_CipherFreeCtx(ctx);
        return NSTACKX_TRUE;
    }

    LOGI(TAG, "devices no support %s", name);
    return NSTACKX_FALSE;
}
#ifdef NSTACKX_WITH_LINUX_STANDARD
#define AES_HWCAP (1UL << 3)
#define AES_HWCAP2 (1UL << 0)

static uint8_t CheckAesCapability(void)
{
    uint8_t ret = NSTACKX_FALSE;
    LOGI(TAG, "CheckAesCapability enter");
    unsigned long hwcaps = getauxval(AT_HWCAP);
    unsigned long hwcaps2 = getauxval(AT_HWCAP2);
    if ((hwcaps & AES_HWCAP) || (hwcaps2 & AES_HWCAP2)) {
        ret = NSTACKX_TRUE;
    }
    return ret;
}
#endif

/* check CPU supports AES-NI hardware optimize */
uint8_t IsSupportHardwareAesNi(void)
{
#if defined(_WIN32) || defined(_WIN64)
#if defined(WINDOWS_AESNI_SUPPORT)
    int32_t cpuInfo[] = {0, 0, 0, 0};
    __cpuid(cpuInfo, 1);
    return (cpuInfo[WIN_AESNI_ECI_IDX] & bit_AES) != 0;
#else
    return NSTACKX_TRUE;
#endif // defined(WINDOWS_AESNI_SUPPORT)

#else // linux

#ifdef NSTACKX_WITH_LINUX_STANDARD
    return CheckAesCapability();
#else
    return NSTACKX_FALSE;
#endif

#endif // defined(_WIN32) || defined(_WIN64)
}

#else
#include <openssl/ssl.h>
#include <openssl/aes.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

int32_t GetRandBytes(uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0) {
        LOGE(TAG, "buf is NULL or illegal length %u", len);
        return NSTACKX_EFAILED;
    }
    if (RAND_bytes(buf, (int)len) != 1) {
        LOGE(TAG, "get rand_bytes failed");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

NSTACKX_CRYPT_CTX *CreateCryptCtx(void)
{
    LOGI(TAG, "openssl CreateCryptCtx");
    EVP_CIPHER_CTX *ctx = NULL;
    ctx = EVP_CIPHER_CTX_new();
    return (NSTACKX_CRYPT_CTX *)ctx;
}

void ClearCryptCtx(NSTACKX_CRYPT_CTX *ctx)
{
    if (ctx != NULL) {
        EVP_CIPHER_CTX_free((EVP_CIPHER_CTX *)ctx);
    }
}
static const EVP_CIPHER *GetCipher(CryptPara *cryptPara)
{
    if (cryptPara->cipherType == CIPHER_CHACHA) {
        return EVP_get_cipherbyname(CHACHA20_POLY1305_NAME);
    } else if (cryptPara->cipherType == CIPHER_AES_GCM) {
        switch (cryptPara->keylen) {
            case AES_128_KEY_LENGTH:
                return EVP_aes_128_gcm();
                break;
            case AES_192_KEY_LENGTH:
                return EVP_aes_192_gcm();
                break;
            case AES_256_KEY_LENGTH:
                return EVP_aes_256_gcm();
                break;
            default:
                return NULL;
        }
    }
    return NULL;
}
static int32_t InitEncryptCtx(CryptPara *cryptPara)
{
    int32_t length;
    const EVP_CIPHER *cipher = GetCipher(cryptPara);

    if (cipher == NULL ||cryptPara->aadLen == 0 || cryptPara->ctx == NULL) {
        return NSTACKX_EFAILED;
    }

    cryptPara->ivLen = GCM_IV_LENGTH;

    if (GetRandBytes(cryptPara->iv, cryptPara->ivLen) != NSTACKX_EOK) {
        LOGE(TAG, "get rand iv failed");
        return NSTACKX_EFAILED;
    }

    if (EVP_EncryptInit_ex(cryptPara->ctx, cipher, NULL, cryptPara->key, cryptPara->iv) == 0) {
        LOGE(TAG, "encrypt init error");
        return NSTACKX_EFAILED;
    }
    if (EVP_EncryptUpdate(cryptPara->ctx, NULL, &length, cryptPara->aad, (int32_t)cryptPara->aadLen) == 0) {
        LOGE(TAG, "add aad error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint32_t AesGcmEncryptVec(AesVec *vec, uint32_t vecNum, CryptPara *cryptPara, uint8_t *outBuf,
                          uint32_t outLen)
{
    int32_t length;
    uint32_t retLen = 0;
    if (vecNum == 0 || outLen <= GCM_ADDED_LEN || cryptPara == NULL ||
        vec == NULL || outBuf == NULL) {
        LOGE(TAG, "Invaid para");
        return 0;
    }
    if (InitEncryptCtx(cryptPara) != NSTACKX_EOK) {
        LOGE(TAG, "InitEncryptCtx error");
        return 0;
    }

    for (uint32_t i = 0; i < vecNum; i++) {
        if ((outLen - GCM_ADDED_LEN) < (retLen + vec[i].len)) {
            LOGE(TAG, "outBuf len %u is less to %u bytes input", outLen, retLen + vec[i].len);
            return 0;
        }
        if (EVP_EncryptUpdate(cryptPara->ctx, outBuf + retLen, &length, vec[i].buf, (int32_t)vec[i].len) == 0 ||
            length != (int)vec[i].len) {
            LOGE(TAG, "encrypt data error");
            return 0;
        }
        retLen += (uint32_t)length;
    }
    if (EVP_EncryptFinal_ex(cryptPara->ctx, outBuf + retLen, &length) == 0 || length != 0) {
        LOGE(TAG, "encrypt final error");
        return 0;
    }
    if (EVP_CIPHER_CTX_ctrl(cryptPara->ctx, EVP_CTRL_AEAD_GET_TAG, GCM_TAG_LENGTH, outBuf + retLen) == 0) {
        LOGE(TAG, "get tag error.");
        return 0;
    }
    retLen += GCM_TAG_LENGTH;
    if (memcpy_s(outBuf + retLen, outLen - retLen, cryptPara->iv, cryptPara->ivLen) != EOK) {
        LOGE(TAG, "pad iv error.");
        return 0;
    }
    retLen += cryptPara->ivLen;
    return retLen;
}

uint32_t AesGcmEncrypt(const uint8_t *inBuf, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuf,
                       uint32_t outLen)
{
    AesVec vec;
    vec.buf = inBuf;
    vec.len = inLen;
    return AesGcmEncryptVec(&vec, 1, cryptPara, outBuf, outLen);
}

static int32_t InitDecryptCtx(CryptPara *cryptPara)
{
    int32_t length;
    const EVP_CIPHER *cipher = GetCipher(cryptPara);

    if (cipher == NULL || cryptPara->ivLen != GCM_IV_LENGTH || cryptPara->aadLen == 0 || cryptPara->ctx == NULL) {
        return NSTACKX_EFAILED;
    }

    if (EVP_DecryptInit_ex(cryptPara->ctx, cipher, NULL, cryptPara->key, cryptPara->iv) == 0) {
        LOGE(TAG, "decrypt init error");
        return NSTACKX_EFAILED;
    }
    if (EVP_DecryptUpdate(cryptPara->ctx, NULL, &length, cryptPara->aad, (int32_t)cryptPara->aadLen) == 0) {
        LOGE(TAG, "decrypt update error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

uint32_t AesGcmDecrypt(uint8_t *inBuf, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuf,
                       uint32_t outLen)
{
    int32_t length;
    int32_t dataLen;
    uint32_t retLen;
    uint8_t buffer[AES_BLOCK_SIZE];
    if (inLen <= GCM_ADDED_LEN || outLen < inLen - GCM_ADDED_LEN || cryptPara == NULL ||
        inBuf == NULL || outBuf == NULL) {
        LOGE(TAG, "Invaid para");
        return 0;
    }
    cryptPara->ivLen = GCM_IV_LENGTH;
    if (memcpy_s(cryptPara->iv, cryptPara->ivLen, inBuf + (inLen - GCM_IV_LENGTH), GCM_IV_LENGTH) != EOK) {
        return 0;
    }

    if (InitDecryptCtx(cryptPara) != NSTACKX_EOK) {
        LOGE(TAG, "InitDecryptCtx error");
        return 0;
    }
    dataLen = (int32_t)(inLen - GCM_ADDED_LEN);
    if (EVP_DecryptUpdate(cryptPara->ctx, outBuf, &length, inBuf, dataLen) == 0 || length != dataLen) {
        LOGE(TAG, "decrypt data error");
        return 0;
    }
    retLen = (uint32_t)length;

    if (EVP_CIPHER_CTX_ctrl(cryptPara->ctx, EVP_CTRL_AEAD_SET_TAG, GCM_TAG_LENGTH, inBuf + dataLen) == 0) {
        LOGE(TAG, "set tag error.");
        return 0;
    }

    if (EVP_DecryptFinal_ex(cryptPara->ctx, buffer, &length) == 0 || length != 0) {
        LOGE(TAG, "data verify error");
        return 0;
    }
    return retLen;
}

uint8_t IsCryptoIncluded(void)
{
    return NSTACKX_TRUE;
}

uint8_t QueryCipherSupportByName(char *name)
{
    if (EVP_get_cipherbyname(name) != NULL) {
        return NSTACKX_TRUE;
    }

    LOGI(TAG, "devices no support %s", name);
    return NSTACKX_FALSE;
}
#ifdef NSTACKX_WITH_LINUX_STANDARD
#define AES_HWCAP (1UL << 3)
#define AES_HWCAP2 (1UL << 0)

static uint8_t CheckAesCapability(void)
{
    uint8_t ret = NSTACKX_FALSE;
    LOGI(TAG, "CheckAesCapability enter");
    unsigned long hwcaps = getauxval(AT_HWCAP);
    unsigned long hwcaps2 = getauxval(AT_HWCAP2);
    if ((hwcaps & AES_HWCAP) || (hwcaps2 & AES_HWCAP2)) {
        ret = NSTACKX_TRUE;
    }
    return ret;
}
#endif

/* check CPU supports AES-NI hardware optimize */
uint8_t IsSupportHardwareAesNi(void)
{
#if defined(_WIN32) || defined(_WIN64)
#if defined(WINDOWS_AESNI_SUPPORT)
    int32_t cpuInfo[] = {0, 0, 0, 0};
    __cpuid(cpuInfo, 1);
    return (cpuInfo[WIN_AESNI_ECI_IDX] & bit_AES) != 0;
#else
    return NSTACKX_TRUE;
#endif // defined(WINDOWS_AESNI_SUPPORT)

#else // linux

#ifdef NSTACKX_WITH_LINUX_STANDARD
    return CheckAesCapability();
#else
    return NSTACKX_FALSE;
#endif

#endif // defined(_WIN32) || defined(_WIN64)
}

#endif
#else
int32_t GetRandBytes(uint8_t *buf, uint32_t len)
{
    LOGI(TAG, "encryption not deployed");
    return NSTACKX_EFAILED;
}

NSTACKX_CRYPT_CTX *CreateCryptCtx(void)
{
    LOGI(TAG, "encryption not deployed");
    NSTACKX_CRYPT_CTX *ctx = NULL;
    return ctx;
}

void ClearCryptCtx(NSTACKX_CRYPT_CTX *ctx)
{
    LOGI(TAG, "encryption not deployed");
    (void)ctx;
}

uint32_t AesGcmEncrypt(const uint8_t *inBuf, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuf,
                       uint32_t outLen)
{
    (void)inBuf;
    (void)inLen;
    (void)cryptPara;
    (void)outBuf;
    (void)outLen;
    LOGI(TAG, "encryption not deployed");
    return 0;
}

uint32_t AesGcmDecrypt(uint8_t *inBuff, uint32_t inLen, CryptPara *cryptPara, uint8_t *outBuff,
                       uint32_t outLen)
{
    (void)inBuff;
    (void)inLen;
    (void)cryptPara;
    (void)outBuff;
    (void)outLen;
    LOGI(TAG, "encryption not deployed");
    return 0;
}

uint8_t IsCryptoIncluded(void)
{
    return NSTACKX_FALSE;
}

uint8_t QueryCipherSupportByName(char *name)
{
    LOGI(TAG, "devices no support %s", name);
    return NSTACKX_FALSE;
}
/* check CPU supports AES-NI hardware optimize */
uint8_t IsSupportHardwareAesNi(void)
{
    LOGI(TAG, "no support AES-NI");
    return NSTACKX_FALSE;
}

#endif // SSL_AND_CRYPTO_INCLUDED
