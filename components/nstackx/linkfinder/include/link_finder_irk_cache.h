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

#ifndef LINK_FINDER_IRK_CACHE_H
#define LINK_FINDER_IRK_CACHE_H

#include <stdint.h>
#include "nstackx_util.h"
#include "nstackx_list.h"
#include "link_finder_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t addr[LFINDER_MAC_ADDR_LEN];
    uint8_t peerIrk[LFINDER_IRK_LEN];
} LFinderIrkInfo;

void LFinderIrkCacheInit(void);
int32_t LFinderIrkCacheQueryByAddr(LFinderIrkInfo *info, const LFinderBtAddr *btAddr);
int32_t LFinderIrkCacheInsertNode(const LFinderIrkInfo *irk);
void LFinderIrkCacheRemoveNode(const LFinderDevKey *devKey);
void LFinderIrkCacheDestroy(void);

#ifdef __cplusplus
}
#endif

#endif
