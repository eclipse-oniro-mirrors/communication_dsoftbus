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

#include "link_finder_irk_cache.h"
#include "securec.h"
#include "nstackx_util.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_util.h"

#define LFINDER_IRK_CACHE_LIST_MAX_SIZE 8
#define LFINDER_IRK_CACHE_TIMEOUT_MS    (15 * 60 * 1000)

typedef struct {
    List node;
    LFinderIrkInfo info; /* key: addr */
    uint64_t effectTime;
} LFinderIrkNode;

typedef struct {
    List head;
    uint32_t size;
} LFinderCacheList;

static LFinderCacheList g_lFinderIrkCacheList;

void LFinderIrkCacheInit(void)
{
    g_lFinderIrkCacheList.size = 0;
    ListInitHead(&g_lFinderIrkCacheList.head);
}

static inline bool LFinderIrkCacheIsNodeTimeout(uint64_t curTime, const LFinderIrkNode *itemNode)
{
    return ((curTime - itemNode->effectTime) > LFINDER_IRK_CACHE_TIMEOUT_MS);
}

static inline void LFinderIrkCacheInfoAssign(LFinderIrkInfo *dst, const LFinderIrkInfo *src)
{
    (void)memcpy_s(dst, sizeof(LFinderIrkInfo), src, sizeof(LFinderIrkInfo));
}

static void LFinderIrkRemoveNode(LFinderIrkNode *itemNode)
{
    ListRemoveNode(&itemNode->node);
    (void)memset_s(&itemNode->info.peerIrk, sizeof(itemNode->info.peerIrk), 0x00, sizeof(itemNode->info.peerIrk));
    g_lFinderIrkCacheList.size--;
    free(itemNode);
}

int32_t LFinderIrkCacheQueryByAddr(LFinderIrkInfo *info, const LFinderBtAddr *btAddr)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    uint64_t curTime = LFinderGetCurTimestamp();
    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderIrkCacheList.head) {
        LFinderIrkNode *itemNode = (LFinderIrkNode *)item;
        if (LFinderIrkCacheIsNodeTimeout(curTime, itemNode)) {
            LFinderIrkRemoveNode(itemNode);
            continue;
        }
        if (memcmp(btAddr->addr, itemNode->info.addr, sizeof(itemNode->info.addr)) == 0) {
            LFinderIrkCacheInfoAssign(info, &itemNode->info);
            LFLOGD("hit irk cache");
            return NSTACKX_EOK;
        }
    }
    LFLOGD("miss irk cache");
    return NSTACKX_EFAILED;
}

int32_t LFinderIrkCacheInsertNode(const LFinderIrkInfo *info)
{
    LFinderIrkNode *newNode = (LFinderIrkNode *)malloc(sizeof(LFinderIrkNode));
    if (newNode == NULL) {
        LFLOGE("malloc fail");
        return NSTACKX_ENOMEM;
    }

    ListInitHead(&newNode->node);
    LFinderIrkCacheInfoAssign(&newNode->info, info);
    newNode->effectTime = LFinderGetCurTimestamp();

    if (g_lFinderIrkCacheList.size == LFINDER_IRK_CACHE_LIST_MAX_SIZE) {
        LFLOGD("reached irk cache size");
        List *tail = ListGetTail(&g_lFinderIrkCacheList.head);
        LFinderIrkNode *tailNode = (LFinderIrkNode *)tail;
        LFinderIrkRemoveNode(tailNode);
    }
    ListInsertHead(&(g_lFinderIrkCacheList.head), &(newNode->node));
    g_lFinderIrkCacheList.size++;
    return NSTACKX_EOK;
}

void LFinderIrkCacheRemoveNode(const LFinderDevKey *devKey)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderIrkCacheList.head) {
        LFinderIrkNode *itemNode = (LFinderIrkNode *)item;
        if ((memcmp(itemNode->info.peerIrk, devKey->irk, sizeof(devKey->irk)) == 0)) {
            LFinderIrkRemoveNode(itemNode);
            return;
        }
    }
    LFLOGW("removed a non-existent irk cache list node");
}

void LFinderIrkCacheDestroy(void)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderIrkCacheList.head) {
        LFinderIrkNode *itemNode = (LFinderIrkNode *)item;
        LFinderIrkRemoveNode(itemNode);
    }
}
