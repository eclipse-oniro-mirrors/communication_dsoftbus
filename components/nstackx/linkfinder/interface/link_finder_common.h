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

#ifndef LINK_FINDER_COMMON_H
#define LINK_FINDER_COMMON_H

#include "nstackx_common_header.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LFINDER_UDID_HASH_LEN 32
#define LFINDER_IRK_LEN 16

#define LFINDER_KEY_LEN 32
#define LFINDER_IV_LEN 16
#define LFINDER_MAC_ADDR_LEN 6

#define LFINDER_BLE_RESOLVE_ADDR_MSB 0x40  /* most significant bit, bit7, bit6 is 01 to be resolvable random */
#define LFINDER_BLE_RESOLVE_ADDR_MASK 0xc0 /* bit 6, and bit7 */

enum {
    LFINDER_LOG_LEVEL_OFF = 0,
    LFINDER_LOG_LEVEL_FATAL = 1,
    LFINDER_LOG_LEVEL_ERROR = 2,
    LFINDER_LOG_LEVEL_WARNING = 3,
    LFINDER_LOG_LEVEL_INFO = 4,
    LFINDER_LOG_LEVEL_DEBUG = 5,
    LFINDER_LOG_LEVEL_END,
};

typedef struct {
    uint32_t keyLen;
    uint8_t key[LFINDER_KEY_LEN];
    uint8_t iv[LFINDER_IV_LEN];
} LFinderAesCtrCipherKey;

typedef struct {
    uint8_t irk[LFINDER_IRK_LEN];
    uint8_t peerUdidHash[LFINDER_UDID_HASH_LEN];
} LFinderDevKey;

typedef void (*LFinderFuncAdapterLog)(const char *moduleName, uint32_t logLevel, const char *format, ...);
typedef int32_t (*LFinderFuncAdapterEncryptData)(LFinderAesCtrCipherKey *key, const uint8_t *input, uint32_t inLen,
    uint8_t *encryptData, uint32_t *encryptLen);
typedef int32_t (*LFinderFuncAdapterGenrandomArray)(uint8_t *randomArray, uint32_t len);

typedef void (*LFinderFuncAnonymize)(const char *plainStr, char **anonymizedStr);
typedef void (*LFinderFuncAnonymizeFree)(char *anonymizedStr);

typedef struct {
    LFinderFuncAdapterEncryptData encrypt;
    LFinderFuncAdapterGenrandomArray genRandomArray;
} LFinderFuncAdapterCrypto;

typedef struct {
    LFinderFuncAnonymize anonymize;
    LFinderFuncAnonymizeFree anonymizeFree;
} LFinderFuncAdapterAnonymizer;

typedef struct {
    LFinderFuncAdapterLog userLogCallback;
    uint32_t logLevel;
    LFinderFuncAdapterCrypto crypto;
    uint32_t maxOnlineDevices;
    LFinderFuncAdapterAnonymizer anonymizer;
} LFinderFuncRegister;

typedef struct {
    uint8_t addr[LFINDER_MAC_ADDR_LEN];
} LFinderBtAddr;

/**
 * @brief   link_finder init, register the sys function handlers and initial resource allocation
 * @note    it is the responsibility of user to ensure that the encryption-related functions and secure random
 *          generating function passed in meet the required security specification level.
 * @param   reg [in] register sys handler
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderInit(const LFinderFuncRegister *reg);

/**
 * @brief   link_finder deinit, destroy some resources
 * @note    can call it when LFinderInit failed
 * @param
 * @return
 */
NSTACKX_EXPORT void LFinderDeInit(void);

/**
 * @brief   link_finder set log level
 * @note
 * @param   logLevel [in] log level
 * @return
 */
NSTACKX_EXPORT void LFinderSetLogLevel(uint32_t logLevel);

#ifdef __cplusplus
}
#endif

#endif