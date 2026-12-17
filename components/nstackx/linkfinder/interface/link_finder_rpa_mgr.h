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

#ifndef LINK_FINDER_RPA_MGR_H
#define LINK_FINDER_RPA_MGR_H

#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* * IRK is a 128 bit number, little-endian */
    uint8_t peerIrk[LFINDER_IRK_LEN];
    /* * the device bluetooth public address, little-endian */
    uint8_t publicAddress[LFINDER_MAC_ADDR_LEN];
    /* * peer credible device udid hash */
    uint8_t peerUdidHash[LFINDER_UDID_HASH_LEN];
} LFinderRpaInfo;

/**
 * @brief  link_finder obtains the trusted device rpa info by bluetooth address
 * @note
 * @param  btAddr [in] Indicates the pointer to the device bluetooth address
 * @param  rpa [out] Indicates the pointer to a device rpa info
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderQueryTrustedDevByRpa(LFinderRpaInfo *rpa, const LFinderBtAddr *btAddr);

/**
 * @brief   link_finder update all rpa info with a rpa list, destroy list first, then insert
 * @note
 * @param   rpaList [in] Indicates the pointer to the rpa list info
 * @param   count [in] Indicates the rpa list node number
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderUpdateAllRpaInfo(const LFinderRpaInfo *rpaList, uint32_t count);

/**
 * @brief   link_finder remove the rpa info by dev irk
 * @note
 * @param   devKey [in] Indicates the pointer to the device irk
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderRemoveRpaInfo(const LFinderDevKey *devKey);

/**
 * @brief   link_finder insert a the rpa info
 * @note
 * @param   rpa [in] Indicates the pointer to the rpa list info
 * @return
 * On success: SUCCESS
 * On param invalid: EINVAL
 * On failure: FAIL
 */
NSTACKX_EXPORT int32_t LFinderInsertRpaInfo(const LFinderRpaInfo *rpa);

#ifdef __cplusplus
}
#endif

#endif