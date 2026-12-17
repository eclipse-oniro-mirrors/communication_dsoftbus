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

#include "link_finder_rpa_util.h"
#include "securec.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_common.h"
#include "link_finder_adapter_crypto.h"
#include "link_finder_util.h"

#define LFINDER_RPA_RAND_LEN 8
#define LFINDER_RAND_LEN 16
#define LFINDER_AES_128_KEY_LEN 16
#define LFINDER_AES_128_ENCRYPT_LEN 16
#define LFINDER_RPA_HASH_LEN 3
#define LFINDER_RPA_PRAND_LEN 3

#define LFINDER_BLE_RESOLVE_ADDR_UDID_HASH_MASK 0x30 /* bit 4, and bit5 */
#define LFINDER_BLE_RESOLVE_ADDR_UDID_BIT_OFFSET 4   /* paddding bit 4, and bit5 with udid hash bit 4, and bit 5 */

#define LFINDER_MAC_ADDR_INDEX_0 0
#define LFINDER_MAC_ADDR_INDEX_1 1
#define LFINDER_MAC_ADDR_INDEX_2 2
#define LFINDER_MAC_ADDR_INDEX_3 3
#define LFINDER_MAC_ADDR_INDEX_4 4
#define LFINDER_MAC_ADDR_INDEX_5 5

#define LFINDER_RPA_RAND_INDEX_0 0
#define LFINDER_RPA_RAND_INDEX_1 1
#define LFINDER_RPA_RAND_INDEX_2 2

#define LFINDER_RPA_HASH_INDEX_0 0
#define LFINDER_RPA_HASH_INDEX_1 1
#define LFINDER_RPA_HASH_INDEX_2 2

typedef struct {
    uint8_t hash[LFINDER_AES_128_ENCRYPT_LEN];
    uint32_t hashLen;
} LFinderRpaHash;

typedef struct {
    uint8_t *irk;
    size_t irkLen;
    uint8_t *random;
    size_t randomLen;
    uint8_t *ownUdidHash;
    size_t ownUdidHashLen;
} LFinderRpaParam;

static uint8_t LFinderRandFillWithUdidHashFirstByte(uint8_t random, const uint8_t *ownUdidHash,
    uint32_t ownUdidHashLen)
{
    (void)ownUdidHashLen;
    random &= (~LFINDER_BLE_RESOLVE_ADDR_UDID_HASH_MASK); /* clear bit to 0 */
    uint8_t udidHashBit =
        (ownUdidHash[0] & LFINDER_BLE_RESOLVE_ADDR_UDID_HASH_MASK) >> LFINDER_BLE_RESOLVE_ADDR_UDID_BIT_OFFSET;
    random |= udidHashBit << LFINDER_BLE_RESOLVE_ADDR_UDID_BIT_OFFSET; /* set value */
    return random;
}

static int32_t LFinderGenRpaFromIrkAndRand(LFinderBtAddr *btAddr, const LFinderRpaParam *rpaParam)
{
    /* mask and set with rpa addr type */
    rpaParam->random[LFINDER_RPA_RAND_INDEX_2] &= (~LFINDER_BLE_RESOLVE_ADDR_MASK);
    rpaParam->random[LFINDER_RPA_RAND_INDEX_2] |= LFINDER_BLE_RESOLVE_ADDR_MSB;

    rpaParam->random[LFINDER_RPA_RAND_INDEX_2] = LFinderRandFillWithUdidHashFirstByte(
        rpaParam->random[LFINDER_RPA_RAND_INDEX_2], rpaParam->ownUdidHash, rpaParam->ownUdidHashLen);

    btAddr->addr[LFINDER_MAC_ADDR_INDEX_2] = rpaParam->random[LFINDER_RPA_RAND_INDEX_0];
    btAddr->addr[LFINDER_MAC_ADDR_INDEX_1] = rpaParam->random[LFINDER_RPA_RAND_INDEX_1];
    btAddr->addr[LFINDER_MAC_ADDR_INDEX_0] = rpaParam->random[LFINDER_RPA_RAND_INDEX_2];

    uint8_t paddingRandom[LFINDER_RAND_LEN];
    (void)memset_s(paddingRandom, sizeof(paddingRandom), 0x00, sizeof(paddingRandom)); /* zero-padding */
    /* Note: only obtain random first 3(LFINDER_RPA_PRAND_LEN) bit */
    if (memcpy_s(paddingRandom, sizeof(paddingRandom), rpaParam->random, LFINDER_RPA_PRAND_LEN) != EOK) {
        LFLOGE("copy random to paddingRandom error");
        return NSTACKX_EFAILED;
    }

    /* generate X = E irk(R0, R1, R2) and R is random address 3 LSO */
    LFinderAesCtrCipherKey key;
    if (memcpy_s(key.key, sizeof(key.key), rpaParam->irk, rpaParam->irkLen) != EOK) {
        LFLOGE("copy irk to key error");
        return NSTACKX_EFAILED;
    }
    key.keyLen = LFINDER_AES_128_KEY_LEN;
    LFinderReverse(key.key, key.keyLen);
    LFinderReverse(paddingRandom, LFINDER_RAND_LEN);
    uint8_t hash[LFINDER_AES_128_ENCRYPT_LEN];
    uint32_t hashLen = 0;
    int32_t ret = LFinderAdapterEncryptDataByCtr(&key, &paddingRandom[0], LFINDER_RAND_LEN, hash, &hashLen);
    if (ret != NSTACKX_EOK) {
        LFLOGE("generate rpa adapter encrypt data error");
        (void)memset_s(&key, sizeof(key), 0x00, sizeof(key));
        return NSTACKX_EFAILED;
    }
    (void)memset_s(&key, sizeof(key), 0x00, sizeof(key));
    LFinderReverse(hash, hashLen);
    btAddr->addr[LFINDER_MAC_ADDR_INDEX_5] = hash[LFINDER_RPA_HASH_INDEX_0];
    btAddr->addr[LFINDER_MAC_ADDR_INDEX_4] = hash[LFINDER_RPA_HASH_INDEX_1];
    btAddr->addr[LFINDER_MAC_ADDR_INDEX_3] = hash[LFINDER_RPA_HASH_INDEX_2];
    return NSTACKX_EOK;
}

int32_t LFinderGenRpaFromIrk(LFinderBtAddr *btAddr, const uint8_t *irk, size_t irkLen, const uint8_t *ownUdidHash,
    size_t ownUdidHashLen)
{
    uint8_t random[LFINDER_RPA_RAND_LEN];
    if (LFinderAdapterGenerateRandomArray(random, sizeof(random)) != NSTACKX_EOK) {
        LFLOGE("generate random is error");
        return NSTACKX_EFAILED;
    }
    LFinderRpaParam rpaParam;
    rpaParam.irk = (uint8_t *)irk;
    rpaParam.irkLen = irkLen;
    rpaParam.random = (uint8_t *)random;
    rpaParam.randomLen = LFINDER_RPA_RAND_LEN;
    rpaParam.ownUdidHash = (uint8_t *)ownUdidHash;
    rpaParam.ownUdidHashLen = ownUdidHashLen;
    if (LFinderGenRpaFromIrkAndRand(btAddr, &rpaParam) != NSTACKX_EOK) {
        LFLOGE("generate rpa from irk and rand error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int32_t LFinderCalcHashWithRand(LFinderRpaHash *rpaHash, const uint8_t *irk, const size_t irkLen,
    const uint8_t *rand, const size_t randLen)
{
    uint8_t lRand[LFINDER_RAND_LEN]; /* little-endian */
    if (memcpy_s(lRand, sizeof(lRand), rand, randLen) != EOK) {
        LFLOGE("copy random error");
        return NSTACKX_EFAILED;
    }
    LFinderReverse(lRand, sizeof(lRand));

    uint8_t l_irk[LFINDER_IRK_LEN]; /* little-endian */
    if (memcpy_s(l_irk, sizeof(l_irk), irk, irkLen) != EOK) {
        LFLOGE("copy irk error");
        return NSTACKX_EFAILED;
    }
    LFinderReverse(l_irk, sizeof(l_irk));

    /* generate X = E irk(R0, R1, R2) and R is random address 3 LSO */
    LFinderAesCtrCipherKey key;
    if (memcpy_s(key.key, sizeof(key.key), l_irk, LFINDER_AES_128_KEY_LEN) != EOK) {
        LFLOGE("copy irk to key error");
        return NSTACKX_EFAILED;
    }
    key.keyLen = LFINDER_AES_128_KEY_LEN;
    int32_t ret = LFinderAdapterEncryptDataByCtr(&key, &lRand[0], sizeof(lRand), rpaHash->hash, &rpaHash->hashLen);
    if (ret != NSTACKX_EOK) {
        LFLOGE("calc hash encrypt data fail, len = %u", rpaHash->hashLen);
        (void)memset_s(&key, sizeof(key), 0x00, sizeof(key));
        return NSTACKX_EFAILED;
    }
    (void)memset_s(&key, sizeof(key), 0x00, sizeof(key));
    LFinderReverse(rpaHash->hash, rpaHash->hashLen);
    return NSTACKX_EOK;
}

bool LFinderIsMatchesUdidHashFirstByteDestBit(const uint8_t *addr, size_t addrLen, const uint8_t *peerUdidHash,
    size_t peerUdidHashLen)
{
    (void)addrLen;
    (void)peerUdidHashLen;
    uint8_t udidHashBit =
        (peerUdidHash[0] & LFINDER_BLE_RESOLVE_ADDR_UDID_HASH_MASK) >> LFINDER_BLE_RESOLVE_ADDR_UDID_BIT_OFFSET;
    uint8_t addrBit =
        (addr[0] & LFINDER_BLE_RESOLVE_ADDR_UDID_HASH_MASK) >> LFINDER_BLE_RESOLVE_ADDR_UDID_BIT_OFFSET;
    return (udidHashBit == addrBit);
}

bool LFinderIsRpaMatchesIrk(const LFinderBtAddr *btAddr, const uint8_t *irk, size_t irkLen, const uint8_t *peerUdidHash,
    size_t peerUdidHashLen)
{
    if (!LFinderIsMatchesUdidHashFirstByteDestBit(btAddr->addr, sizeof(btAddr->addr), peerUdidHash, peerUdidHashLen)) {
        LFLOGD("udid mismatch, return");
        return false;
    }
    /* use the 3 MSB of bd address as prand */
    uint8_t rand[LFINDER_RAND_LEN];
    (void)memset_s(rand, sizeof(rand), 0x00, LFINDER_RAND_LEN); /* padding 0 */

    rand[LFINDER_RPA_RAND_INDEX_0] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_2];
    rand[LFINDER_RPA_RAND_INDEX_1] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_1];
    rand[LFINDER_RPA_RAND_INDEX_2] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_0];

    /* generate X = E irk(R0, R1, R2) and R is random address 3 LSO */
    LFinderRpaHash rpaHash;
    (void)memset_s(&rpaHash, sizeof(rpaHash), 0x00, sizeof(rpaHash));
    int32_t ret = LFinderCalcHashWithRand(&rpaHash, irk, irkLen, rand, sizeof(rand));
    if (ret != NSTACKX_EOK || rpaHash.hashLen != LFINDER_AES_128_ENCRYPT_LEN) {
        LFLOGE("calc hash from irk and rand fail");
        return false;
    }
    rand[LFINDER_RPA_RAND_INDEX_0] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_5];
    rand[LFINDER_RPA_RAND_INDEX_1] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_4];
    rand[LFINDER_RPA_RAND_INDEX_2] = btAddr->addr[LFINDER_MAC_ADDR_INDEX_3];
    LFLOGD("matching rpa hash");
    return (memcmp(rpaHash.hash, &rand[0], LFINDER_RPA_HASH_LEN) == 0);
}