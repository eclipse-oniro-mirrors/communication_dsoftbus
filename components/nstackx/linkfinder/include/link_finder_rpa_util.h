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

#ifndef LINK_FINDER_RPA_UTIL_H
#define LINK_FINDER_RPA_UTIL_H

#include <stdint.h>
#include "nstackx_util.h"
#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t LFinderGenRpaFromIrk(LFinderBtAddr *btAddr, const uint8_t *irk, size_t irkLen, const uint8_t *ownUdidHash,
    size_t ownUdidHashLen);
bool LFinderIsMatchesUdidHashFirstByteDestBit(const uint8_t *addr, size_t addrLen, const uint8_t *peerUdidHash,
    size_t peerUdidHashLen);
/**
 * @brief     Return true if given Resolvable Privae Address |rpa| matches Identity Resolving Key |irk|
 */
bool LFinderIsRpaMatchesIrk(const LFinderBtAddr *btAddr, const uint8_t *irk, size_t irkLen, const uint8_t *peerUdidHash,
    size_t peerUdidHashLen);

#ifdef __cplusplus
}
#endif

#endif