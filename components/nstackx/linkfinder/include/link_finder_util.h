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

#ifndef LINK_FINDER_UTIL_H
#define LINK_FINDER_UTIL_H

#include "nstackx_util.h"
#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LFINDER_HEX_DATA_STR_MAX_LEN 512

typedef struct {
    uint8_t *irk;
    uint32_t irkLen;
    uint8_t *addr;
    uint32_t addrLen;
    uint8_t *udidHash;
    uint32_t udidHashLen;
} LFinderDumpRpaInfo;

int32_t LFinderConvertBytesToHexString(int8_t *outBuf, uint32_t outBufLen, const uint8_t *inBuf, uint32_t inLen);

/**
 * @brief     reverse array elements
 * @return    reversed array
 */
void LFinderReverse(uint8_t arr[], uint32_t size);

/**
 * @brief     get current system timestamp
 * @return    sys timestamp(ms)
 */
uint64_t LFinderGetCurTimestamp(void);

void LFinderDumpBtAddr(const char *desc, const uint8_t *addr, uint32_t size);

void LFinderDumpRpaCommonInfo(const char *desc, const LFinderDumpRpaInfo *dump);

#ifdef __cplusplus
}
#endif

#endif