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

#include <gtest/gtest.h>
#include <securec.h>

#include "softbus_adapter_crypto.h"
#include "softbus_adapter_mem.h"
#include "softbus_aes_encrypt.h"
#include "softbus_error_code.h"

#include <cstdint>
#include <cstring>

using namespace std;
using namespace testing::ext;

namespace OHOS {
/*
 * Byte-level cross-backend regression suite: every expected value below is either a
 * public KAT vector (RFC 6234 / RFC 5869 / RFC 4231) or a frozen vector that is
 * byte-identical on both the openssl (encrypt=1) and openhitls (encrypt=2) backends.
 * The suite never links or calls any crypto library directly, so it stays runnable
 * after any future backend switch.
 */
static constexpr uint32_t IV_SEQ_LEN = 4;

namespace {
const uint8_t SHA256_ABC[SHA256_MAC_LEN] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
};
const uint8_t HKDF_TC3_OKM[32] = {
    0x8d, 0xa4, 0xe7, 0x75, 0xa5, 0x63, 0xc1, 0x8f, 0x71, 0x5f, 0x80, 0x2a, 0x06, 0x3c, 0x5a, 0x31,
    0xb8, 0xa1, 0x1f, 0x5c, 0x5e, 0xe1, 0x87, 0x9e, 0xc3, 0x45, 0x4e, 0x5f, 0x3c, 0x73, 0x8d, 0x2d,
};
const uint8_t HMAC_RFC4231_T2[32] = {
    0x5b, 0xdc, 0xc1, 0x46, 0xbf, 0x60, 0x75, 0x4e, 0x6a, 0x04, 0x24, 0x26, 0x08, 0x95, 0x75, 0xc7,
    0x5a, 0x00, 0x3f, 0x08, 0x9d, 0x27, 0x39, 0x83, 0x9d, 0xec, 0x58, 0xb9, 0x64, 0xec, 0x38, 0x43,
};
const uint8_t B64_VECTOR[20] = {
    0x61, 0x47, 0x56, 0x73, 0x62, 0x47, 0x38, 0x67, 0x63, 0x32, 0x39, 0x6d, 0x64, 0x47, 0x4a, 0x31,
    0x63, 0x77, 0x41, 0x3d,
};
const uint8_t GCM128_FROZEN[40] = {
    0x93, 0x94, 0x75, 0x90, 0xd9, 0x2d, 0x65, 0x50, 0x5a, 0x27, 0xae, 0xff, 0xbb, 0x24, 0xaf, 0x0d,
    0x2c, 0xc9, 0x05, 0x9b, 0x17, 0x58, 0xa8, 0xaa, 0xb9, 0xa4, 0x1e, 0xdc, 0x16, 0x58, 0x40, 0x15,
    0xff, 0x21, 0xee, 0x4a, 0x8e, 0x76, 0xff, 0xe8,
};
const uint8_t CTR_FROZEN[32] = {
    0x41, 0x2a, 0xf2, 0x42, 0xbf, 0x7b, 0x21, 0x3e, 0x09, 0xe9, 0x19, 0xf3, 0x35, 0xf9, 0xd1, 0x46,
    0x5e, 0x8f, 0x54, 0x39, 0x92, 0x58, 0xdc, 0xc5, 0xbc, 0x4d, 0x2d, 0xd7, 0x76, 0xfd, 0x6e, 0x2c,
};
const uint8_t AESGCM_FROZEN[48] = {
    0x1c, 0xb2, 0x13, 0x2c, 0x9a, 0xe2, 0x99, 0xb5, 0x3b, 0xf8, 0xec, 0x3c, 0xc3, 0x21, 0x33, 0x2b,
    0x17, 0xcc, 0x7d, 0xb6, 0x39, 0x4a, 0x24, 0x82, 0xa2, 0x30, 0x94, 0x19, 0xe2, 0x8c, 0x69, 0x04,
    0x3f, 0x50, 0x94, 0x73, 0x3b, 0xdb, 0xf7, 0x8c, 0x52, 0x4d, 0x6c, 0x93, 0xe6, 0x5b, 0x40, 0xa1,
};
const uint8_t CFB_ROOT_FROZEN[16] = {
    0x63, 0x14, 0x58, 0xd6, 0x1c, 0x8e, 0x33, 0xc6, 0x6c, 0x51, 0x9b, 0x0a, 0xcc, 0x86, 0x2f, 0x06,
};
const uint8_t CFB_FROZEN[32] = {
    0x08, 0x6d, 0xce, 0x4e, 0xdb, 0xc9, 0x10, 0x81, 0x4f, 0x74, 0x12, 0x05, 0x23, 0x4e, 0x97, 0x12,
    0xb7, 0x8c, 0x32, 0xa5, 0x6b, 0xbb, 0xfe, 0x5e, 0x53, 0x67, 0x7a, 0x4f, 0xb3, 0x98, 0x81, 0x10,
};
const uint8_t PLAIN32[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
};

void FillGcm128Key(AesGcm128CipherKey *key)
{
    (void)memset_s(key, sizeof(*key), 0, sizeof(*key));
    (void)memset_s(key->key, sizeof(key->key), 0x42, sizeof(key->key));
    key->keyLen = SHORT_SESSION_KEY_LENGTH;
    (void)memset_s(key->iv, sizeof(key->iv), 0x5a, sizeof(key->iv));
}

void FillCtrKey(AesCtrCipherKey *key)
{
    (void)memset_s(key, sizeof(*key), 0, sizeof(*key));
    (void)memset_s(key->key, sizeof(key->key), 0x33, sizeof(key->key));
    key->keyLen = SESSION_KEY_LENGTH;
    (void)memset_s(key->iv, sizeof(key->iv), 0x44, sizeof(key->iv));
}

void FillAesKey32Iv16(AesCipherKey *key, uint8_t *keyBuf, uint8_t *ivBuf)
{
    (void)memset_s(keyBuf, SESSION_KEY_LENGTH, 0x11, SESSION_KEY_LENGTH);
    (void)memset_s(ivBuf, GCM_IV_LEN + IV_SEQ_LEN, 0x22, GCM_IV_LEN + IV_SEQ_LEN);
    key->key = keyBuf;
    key->keyLen = SESSION_KEY_LENGTH;
    key->iv = ivBuf;
    key->ivLen = GCM_IV_LEN + IV_SEQ_LEN;
}
} // namespace

class DsoftbusCryptoCrossCheckTest : public testing::Test {
protected:
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
    void SetUp() {}
    void TearDown() {}
};

/*
 * @tc.name: CryptoCrossCheckStrHash001
 * @tc.desc: SHA-256 of "abc" matches RFC 6234 KAT on every backend
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckStrHash001, TestSize.Level0)
{
    uint8_t hash[SHA256_MAC_LEN] = {0};
    EXPECT_EQ(SOFTBUS_OK, SoftBusGenerateStrHash((const unsigned char *)"abc", 3, hash));
    EXPECT_EQ(0, memcmp(hash, SHA256_ABC, sizeof(SHA256_ABC)));
}

/*
 * @tc.name: CryptoCrossCheckCalcHKDF001
 * @tc.desc: HKDF-SHA256 expand-only-free vector matches RFC 5869 test case 3
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckCalcHKDF001, TestSize.Level0)
{
    uint8_t ikm[22];
    uint8_t okm[32] = {0};
    (void)memset_s(ikm, sizeof(ikm), 0x0b, sizeof(ikm));
    EXPECT_EQ(SOFTBUS_OK, SoftBusCalcHKDF(ikm, sizeof(ikm), okm, sizeof(okm)));
    EXPECT_EQ(0, memcmp(okm, HKDF_TC3_OKM, sizeof(HKDF_TC3_OKM)));
}

/*
 * @tc.name: CryptoCrossCheckHmac001
 * @tc.desc: HMAC-SHA256 key "Jefe" matches RFC 4231 test case 2
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckHmac001, TestSize.Level0)
{
    EncryptKey dataKey = { (const unsigned char *)"what do ya want for nothing?", 28 };
    uint8_t mac[32] = {0};
    EXPECT_EQ(SOFTBUS_OK, SoftBusGenerateHmacHash(&dataKey, (const unsigned char *)"Jefe", 4, mac, sizeof(mac)));
    EXPECT_EQ(0, memcmp(mac, HMAC_RFC4231_T2, sizeof(HMAC_RFC4231_T2)));
}

/*
 * @tc.name: CryptoCrossCheckBase64001
 * @tc.desc: base64 encode/decode roundtrip is byte-frozen (input includes trailing '\0')
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckBase64001, TestSize.Level0)
{
    unsigned char enc[64] = {0};
    size_t encLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusBase64Encode(enc, sizeof(enc), &encLen,
        (const unsigned char *)"hello softbus", 14));
    EXPECT_EQ(static_cast<size_t>(20), encLen);
    EXPECT_EQ(0, memcmp(enc, B64_VECTOR, sizeof(B64_VECTOR)));
    unsigned char dec[32] = {0};
    size_t decLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusBase64Decode(dec, sizeof(dec), &decLen, enc, encLen));
    EXPECT_EQ(static_cast<size_t>(14), decLen);
    EXPECT_EQ(0, memcmp(dec, "hello softbus", 13));
    EXPECT_EQ(0, dec[13]);
}

/*
 * @tc.name: CryptoCrossCheckBase64Long001
 * @tc.desc: base64 encoding of >96-byte input contains no '\n' (freeze HiTLS behaviour,
 *           which differs from OpenSSL MIME-style line wrapping)
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckBase64Long001, TestSize.Level0)
{
    unsigned char in[100];
    for (size_t i = 0; i < sizeof(in); i++) {
        in[i] = static_cast<unsigned char>(i * 7 + 3);
    }
    unsigned char enc[200] = {0};
    size_t encLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusBase64Encode(enc, sizeof(enc), &encLen, in, sizeof(in)));
    EXPECT_EQ(static_cast<size_t>(136), encLen); /* 4 * ceil(100 / 3) */
    for (size_t i = 0; i < encLen; i++) {
        EXPECT_NE('\n', enc[i]) << "newline at index " << i;
    }
}

/*
 * @tc.name: CryptoCrossCheckBase64Newline001
 * @tc.desc: base64 decode tolerates '\n' inserted every 64 output chars (simulating
 *           MIME-style wrapping produced by legacy OpenSSL devices)
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckBase64Newline001, TestSize.Level0)
{
    unsigned char in[100];
    for (size_t i = 0; i < sizeof(in); i++) {
        in[i] = static_cast<unsigned char>(i * 7 + 3);
    }
    unsigned char enc[200] = {0};
    size_t encLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusBase64Encode(enc, sizeof(enc), &encLen, in, sizeof(in)));
    EXPECT_EQ(static_cast<size_t>(136), encLen);
    unsigned char encNl[200] = {0};
    size_t nlLen = 0;
    for (size_t i = 0; i < encLen; i++) {
        if (i > 0 && i % 64 == 0) {
            encNl[nlLen++] = '\n';
        }
        encNl[nlLen++] = enc[i];
    }
    EXPECT_EQ(encLen + 2, nlLen); /* 136 chars + 2 newlines */
    unsigned char dec[100] = {0};
    size_t decLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusBase64Decode(dec, sizeof(dec), &decLen, encNl, nlLen));
    EXPECT_EQ(sizeof(in), decLen);
    EXPECT_EQ(0, memcmp(dec, in, sizeof(in)));
}

/*
 * @tc.name: CryptoCrossCheckCryptoRand001
 * @tc.desc: SoftBusCryptoRand reads /dev/urandom and produces non-degenerate,
 *           non-zero uint32 output across repeated calls
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckCryptoRand001, TestSize.Level0)
{
    uint32_t nonzero = 0;
    uint32_t distinct = 0;
    uint32_t first = SoftBusCryptoRand();
    for (int i = 0; i < 32; i++) {
        uint32_t value = SoftBusCryptoRand();
        if (value != 0) {
            nonzero++;
        }
        if (value != first) {
            distinct++;
        }
    }
    EXPECT_GT(nonzero, 0); /* urandom source is alive */
    EXPECT_GT(distinct, 0); /* output does not degenerate to a constant */
}

/*
 * @tc.name: CryptoCrossCheckGcm128001
 * @tc.desc: GCM-128 short-tag output [cipher|TAG8] is byte-frozen across backends
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckGcm128001, TestSize.Level0)
{
    AesGcm128CipherKey key;
    FillGcm128Key(&key);
    uint8_t out[64] = {0};
    uint32_t outLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusEncryptDataByGcm128(&key, PLAIN32, sizeof(PLAIN32), out, &outLen));
    EXPECT_EQ(static_cast<uint32_t>(40), outLen); /* 32 ciphertext + 8 tag */
    EXPECT_EQ(0, memcmp(out, GCM128_FROZEN, sizeof(GCM128_FROZEN)));
}

/*
 * @tc.name: CryptoCrossCheckGcm128Decrypt001
 * @tc.desc: GCM-128 decrypt of the frozen vector returns the original plaintext
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckGcm128Decrypt001, TestSize.Level0)
{
    AesGcm128CipherKey key;
    FillGcm128Key(&key);
    uint8_t plain[64] = {0};
    uint32_t plainLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusDecryptDataByGcm128(&key, GCM128_FROZEN, sizeof(GCM128_FROZEN),
        plain, &plainLen));
    EXPECT_EQ(static_cast<uint32_t>(32), plainLen);
    EXPECT_EQ(0, memcmp(plain, PLAIN32, sizeof(PLAIN32)));
}

/*
 * @tc.name: CryptoCrossCheckGcm128Tamper001
 * @tc.desc: flipping one ciphertext bit must fail authentication
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckGcm128Tamper001, TestSize.Level0)
{
    AesGcm128CipherKey key;
    FillGcm128Key(&key);
    uint8_t tampered[40];
    (void)memcpy_s(tampered, sizeof(tampered), GCM128_FROZEN, sizeof(GCM128_FROZEN));
    tampered[0] ^= 0x01;
    uint8_t plain[64];
    uint32_t plainLen = 0;
    EXPECT_NE(SOFTBUS_OK, SoftBusDecryptDataByGcm128(&key, tampered, sizeof(tampered), plain, &plainLen));
}

/*
 * @tc.name: CryptoCrossCheckCtr001
 * @tc.desc: CTR keystream output is byte-frozen across backends
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckCtr001, TestSize.Level0)
{
    AesCtrCipherKey key;
    FillCtrKey(&key);
    uint8_t out[32] = {0};
    uint32_t outLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusEncryptDataByCtr(&key, PLAIN32, sizeof(PLAIN32), out, &outLen));
    EXPECT_EQ(static_cast<uint32_t>(32), outLen);
    EXPECT_EQ(0, memcmp(out, CTR_FROZEN, sizeof(CTR_FROZEN)));
}

/*
 * @tc.name: CryptoCrossCheckAesGcm001
 * @tc.desc: SoftBusAesGcmEncrypt output [cipher|TAG16] is byte-frozen across backends
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckAesGcm001, TestSize.Level0)
{
    uint8_t keyBuf[SESSION_KEY_LENGTH];
    uint8_t ivBuf[GCM_IV_LEN + IV_SEQ_LEN];
    AesCipherKey key;
    FillAesKey32Iv16(&key, keyBuf, ivBuf);
    AesInputData in = { PLAIN32, sizeof(PLAIN32) };
    AesOutputData out = { 0 };
    ASSERT_EQ(SOFTBUS_OK, SoftBusAesGcmEncrypt(&in, &key, ENCRYPT_MODE, &out));
    EXPECT_EQ(static_cast<uint32_t>(48), out.len); /* 32 ciphertext + 16 tag */
    EXPECT_EQ(0, memcmp(out.data, AESGCM_FROZEN, sizeof(AESGCM_FROZEN)));
    SoftBusFree(out.data);
}

/*
 * @tc.name: CryptoCrossCheckAesGcmDecrypt001
 * @tc.desc: SoftBusAesGcmEncrypt decrypt mode of the frozen vector returns the plaintext
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckAesGcmDecrypt001, TestSize.Level0)
{
    uint8_t keyBuf[SESSION_KEY_LENGTH];
    uint8_t ivBuf[GCM_IV_LEN + IV_SEQ_LEN];
    AesCipherKey key;
    FillAesKey32Iv16(&key, keyBuf, ivBuf);
    AesInputData in = { AESGCM_FROZEN, sizeof(AESGCM_FROZEN) };
    AesOutputData out = { 0 };
    ASSERT_EQ(SOFTBUS_OK, SoftBusAesGcmEncrypt(&in, &key, DECRYPT_MODE, &out));
    EXPECT_EQ(static_cast<uint32_t>(32), out.len);
    EXPECT_EQ(0, memcmp(out.data, PLAIN32, sizeof(PLAIN32)));
    SoftBusFree(out.data);
}

/*
 * @tc.name: CryptoCrossCheckCfbRoot001
 * @tc.desc: CFB root-key wrap output is byte-frozen across backends and roundtrips
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckCfbRoot001, TestSize.Level0)
{
    uint8_t rk[SHORT_SESSION_KEY_LENGTH];
    uint8_t pt[SHORT_SESSION_KEY_LENGTH];
    (void)memset_s(rk, sizeof(rk), 0x66, sizeof(rk));
    (void)memset_s(pt, sizeof(pt), 0x77, sizeof(pt));
    EncryptKey randomKey = { rk, sizeof(rk) };
    EncryptKey rootKey = { (const unsigned char *)"0123456789abcdef", 16 };
    AesInputData in = { pt, sizeof(pt) };
    AesOutputData out = { 0 };
    ASSERT_EQ(SOFTBUS_OK, SoftBusAesCfbRootEncrypt(&in, &randomKey, &rootKey, ENCRYPT_MODE, &out));
    EXPECT_EQ(static_cast<uint32_t>(16), out.len);
    EXPECT_EQ(0, memcmp(out.data, CFB_ROOT_FROZEN, sizeof(CFB_ROOT_FROZEN)));
    AesInputData inDec = { out.data, out.len };
    AesOutputData outDec = { 0 };
    ASSERT_EQ(SOFTBUS_OK, SoftBusAesCfbRootEncrypt(&inDec, &randomKey, &rootKey, DECRYPT_MODE, &outDec));
    EXPECT_EQ(static_cast<uint32_t>(16), outDec.len);
    EXPECT_EQ(0, memcmp(outDec.data, pt, sizeof(pt)));
    SoftBusFree(out.data);
    SoftBusFree(outDec.data);
}

/*
 * @tc.name: CryptoCrossCheckCfb001
 * @tc.desc: CFB-256 output is byte-frozen across backends
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckCfb001, TestSize.Level0)
{
    uint8_t keyBuf[SESSION_KEY_LENGTH];
    uint8_t ivBuf[GCM_IV_LEN + IV_SEQ_LEN];
    AesCipherKey key;
    FillAesKey32Iv16(&key, keyBuf, ivBuf);
    (void)memset_s(keyBuf, sizeof(keyBuf), 0x88, sizeof(keyBuf));
    (void)memset_s(ivBuf, sizeof(ivBuf), 0x99, sizeof(ivBuf));
    AesInputData in = { PLAIN32, sizeof(PLAIN32) };
    AesOutputData out = { 0 };
    ASSERT_EQ(SOFTBUS_OK, SoftBusAesCfbEncrypt(&in, &key, ENCRYPT_MODE, &out));
    EXPECT_EQ(static_cast<uint32_t>(32), out.len);
    EXPECT_EQ(0, memcmp(out.data, CFB_FROZEN, sizeof(CFB_FROZEN)));
    SoftBusFree(out.data);
}

/*
 * @tc.name: CryptoCrossCheckGcmSeq001
 * @tc.desc: GCM seq-encrypt layout is [IV12|cipher|TAG16] and IV low 4 bytes equal seqNum
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckGcmSeq001, TestSize.Level0)
{
    AesGcmCipherKey key;
    (void)memset_s(&key, sizeof(key), 0, sizeof(key));
    (void)memset_s(key.key, sizeof(key.key), 0xaa, sizeof(key.key));
    key.keyLen = SESSION_KEY_LENGTH;
    uint8_t out[64] = {0};
    uint32_t outLen = 0;
    const int32_t seq = 0x12345678;
    EXPECT_EQ(SOFTBUS_OK, SoftBusEncryptDataWithSeq(&key, PLAIN32, sizeof(PLAIN32), out, &outLen, seq));
    EXPECT_EQ(static_cast<uint32_t>(60), outLen); /* 12 IV + 32 cipher + 16 tag */
    uint8_t seqLe[4] = { 0x78, 0x56, 0x34, 0x12 };
    EXPECT_EQ(0, memcmp(out, seqLe, sizeof(seqLe))); /* random IV prefixed by seq in LE */
    uint8_t plain[64] = {0};
    uint32_t plainLen = 0;
    EXPECT_EQ(SOFTBUS_OK, SoftBusDecryptDataWithSeq(&key, out, outLen, plain, &plainLen, seq));
    EXPECT_EQ(static_cast<uint32_t>(32), plainLen);
    EXPECT_EQ(0, memcmp(plain, PLAIN32, sizeof(PLAIN32)));
}

/*
 * @tc.name: CryptoCrossCheckGcmSeqTamper001
 * @tc.desc: flipping one tag bit must fail GCM authentication of the seq layout
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckGcmSeqTamper001, TestSize.Level0)
{
    AesGcmCipherKey key;
    (void)memset_s(&key, sizeof(key), 0, sizeof(key));
    (void)memset_s(key.key, sizeof(key.key), 0xaa, sizeof(key.key));
    key.keyLen = SESSION_KEY_LENGTH;
    uint8_t out[64] = {0};
    uint32_t outLen = 0;
    ASSERT_EQ(SOFTBUS_OK, SoftBusEncryptDataWithSeq(&key, PLAIN32, sizeof(PLAIN32), out, &outLen, 0));
    out[outLen - 1] ^= 0x01;
    uint8_t plain[64];
    uint32_t plainLen = 0;
    EXPECT_NE(SOFTBUS_OK, SoftBusDecryptDataWithSeq(&key, out, outLen, plain, &plainLen, 0));
}

/*
 * @tc.name: CryptoCrossCheckRandom001
 * @tc.desc: random array is non-zero and two draws differ
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckRandom001, TestSize.Level0)
{
    uint8_t buf1[32] = {0};
    uint8_t buf2[32] = {0};
    EXPECT_EQ(SOFTBUS_OK, SoftBusGenerateRandomArray(buf1, sizeof(buf1)));
    EXPECT_EQ(SOFTBUS_OK, SoftBusGenerateRandomArray(buf2, sizeof(buf2)));
    int nonZero1 = 0;
    int nonZero2 = 0;
    for (uint32_t i = 0; i < sizeof(buf1); i++) {
        nonZero1 |= buf1[i];
        nonZero2 |= buf2[i];
    }
    EXPECT_NE(0, nonZero1);
    EXPECT_NE(0, nonZero2);
    EXPECT_NE(0, memcmp(buf1, buf2, sizeof(buf1)));
    char sessionKey[SESSION_KEY_LENGTH];
    EXPECT_EQ(SOFTBUS_OK, SoftBusGenerateSessionKey(sessionKey, sizeof(sessionKey)));
}

/*
 * @tc.name: CryptoCrossCheckInvalidParam001
 * @tc.desc: all crypto entry points reject null pointers and zero lengths
 * @tc.type: FUNC
 * @tc.require: G-1
 */
HWTEST_F(DsoftbusCryptoCrossCheckTest, CryptoCrossCheckInvalidParam001, TestSize.Level0)
{
    uint8_t small[4] = {0};
    uint8_t hash[SHA256_MAC_LEN] = {0};
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusGenerateStrHash(nullptr, 3, hash));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusGenerateStrHash(small, 3, nullptr));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusCalcHKDF(nullptr, 4, hash, SHA256_MAC_LEN));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusCalcHKDF(small, 4, nullptr, SHA256_MAC_LEN));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusGenerateRandomArray(nullptr, sizeof(small)));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusGenerateRandomArray(small, 0));
    AesGcm128CipherKey key;
    FillGcm128Key(&key);
    AesCtrCipherKey ctrKey;
    FillCtrKey(&ctrKey);
    uint32_t outLen = 0;
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusEncryptDataByGcm128(&key, nullptr, sizeof(PLAIN32), small, &outLen));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusEncryptDataByGcm128(nullptr, PLAIN32, sizeof(PLAIN32), small, &outLen));
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, SoftBusEncryptDataByCtr(&ctrKey, nullptr, sizeof(PLAIN32), small, &outLen));
}
} // namespace OHOS
