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

#include "link_finder_rpa_mgr.h"
#include "securec.h"
#include "nstackx_list.h"
#include "nstackx_util.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_util.h"
#include "link_finder_rpa_util.h"
#include "link_finder_adapter_anonymizer.h"
#include "link_finder_inner.h"
#include "link_finder_irk_cache.h"

#define LFINDER_BLE_RESOLVING_LIST_MAX_SIZE 256 /* The current network scale meets the long-term evolution objective of
                                                   ToC(home application scenarios etc). In ToB, the address resolution
                                                   algorithm needs to be optimized. */

typedef struct {
    List node;
    uint8_t peerIrk[LFINDER_IRK_LEN];
    uint8_t publicAddress[LFINDER_MAC_ADDR_LEN];
    uint8_t peerUdidHash[LFINDER_UDID_HASH_LEN];
} LFinderBleResolvingNode;

static void LFinderDumpBleResolvingNode(const char *desc, const LFinderBleResolvingNode *rpa, bool query)
{
    if (query && LFinderGetLogLevel() < NSTACKX_LOG_LEVEL_DEBUG) {
        return;
    }
    LFinderDumpRpaInfo dump = { .irk = (uint8_t *)rpa->peerIrk, .irkLen = sizeof(rpa->peerIrk),
        .udidHash = (uint8_t *)rpa->peerUdidHash, .udidHashLen = sizeof(rpa->peerUdidHash),
        .addr = (uint8_t *)rpa->publicAddress, .addrLen = sizeof(rpa->publicAddress) };
    LFinderDumpRpaCommonInfo(desc, &dump);
}

typedef struct {
    List head;
    uint32_t maxSize;
    uint32_t size;
    pthread_mutex_t lock;
} LFinderMutexList;

static LFinderMutexList g_lFinderBleResolvingList;

int32_t LFinderRpaMgrInit(uint32_t maxSize)
{
    if (maxSize > LFINDER_BLE_RESOLVING_LIST_MAX_SIZE) {
        LFLOGE("maxSize is invalid");
        return NSTACKX_EINVAL;
    }
    if (LFinderIsInited()) {
        LFLOGE("rpa mgr has inited");
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexInit(&g_lFinderBleResolvingList.lock, NULL) != NSTACKX_EOK) {
        LFLOGE("ble resolving list init lock fail");
        return NSTACKX_EFAILED;
    }
    g_lFinderBleResolvingList.size = 0;
    g_lFinderBleResolvingList.maxSize = maxSize;
    ListInitHead(&g_lFinderBleResolvingList.head);
    LFinderIrkCacheInit();
    LFLOGI("rpa mgr inited success");
    return NSTACKX_EOK;
}

static void LFinderAssignRpaInfo(LFinderRpaInfo *rpa, const LFinderBleResolvingNode *node)
{
    (void)memcpy_s(rpa->peerIrk, sizeof(rpa->peerIrk), node->peerIrk, sizeof(node->peerIrk));
    (void)memcpy_s(rpa->publicAddress, sizeof(rpa->publicAddress), node->publicAddress, sizeof(node->publicAddress));
    (void)memcpy_s(rpa->peerUdidHash, sizeof(rpa->peerUdidHash), node->peerUdidHash, sizeof(node->peerUdidHash));
}

static void LFinderAssignRpaNodeValue(LFinderBleResolvingNode *node, const LFinderRpaInfo *rpa)
{
    (void)memcpy_s(node->peerIrk, sizeof(node->peerIrk), rpa->peerIrk, sizeof(rpa->peerIrk));
    (void)memcpy_s(node->publicAddress, sizeof(node->publicAddress), rpa->publicAddress, sizeof(rpa->publicAddress));
    (void)memcpy_s(node->peerUdidHash, sizeof(node->peerUdidHash), rpa->peerUdidHash, sizeof(rpa->peerUdidHash));
}

static void LFinderRemoveResolvingNode(LFinderBleResolvingNode *itemNode)
{
    ListRemoveNode(&itemNode->node);
    (void)memset_s(itemNode->peerIrk, sizeof(itemNode->peerIrk), 0x00, sizeof(itemNode->peerIrk));
    free(itemNode);
    g_lFinderBleResolvingList.size--;
}

static int32_t LFinderQueryTrustedDevByIrk(LFinderRpaInfo *rpa, const LFinderIrkInfo *devKey)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderBleResolvingList.head) {
        LFinderBleResolvingNode *itemNode = (LFinderBleResolvingNode *)item;
        if (LFinderIsMatchesUdidHashFirstByteDestBit(devKey->addr, sizeof(devKey->addr),
            itemNode->peerUdidHash, sizeof(itemNode->peerUdidHash)) &&
            memcmp(devKey->peerIrk, itemNode->peerIrk, sizeof(itemNode->peerIrk)) == 0) {
            LFinderAssignRpaInfo(rpa, itemNode);
            return NSTACKX_EOK;
        }
    }
    LFLOGE("query trusted dev by irk failed");
    return NSTACKX_EFAILED;
}

int32_t LFinderQueryTrustedDevByRpa(LFinderRpaInfo *rpa, const LFinderBtAddr *btAddr)
{
    if (btAddr == NULL || rpa == NULL || !LFinderIsRpaAddr(btAddr->addr)) {
        LFLOGE("params addr or rpa is null or is not a rpa addr");
        return NSTACKX_EINVAL;
    }
    if (!LFinderIsInited()) {
        LFLOGE("rpa mgr has not inited");
        return NSTACKX_EFAILED;
    }
    struct List *item = NULL;
    struct List *nextItem = NULL;

    if (PthreadMutexLock(&g_lFinderBleResolvingList.lock) != NSTACKX_EOK) {
        LFLOGE("query resolving list node lock fail");
        return NSTACKX_EFAILED;
    }

    LFinderIrkInfo devKey;
    int32_t ret = LFinderIrkCacheQueryByAddr(&devKey, btAddr);
    if (ret == NSTACKX_EOK) {
        ret = LFinderQueryTrustedDevByIrk(rpa, &devKey);
        (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
        return ret;
    }
    LFLOGD("ble resolving list size:%u", g_lFinderBleResolvingList.size);
    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderBleResolvingList.head) {
        LFinderBleResolvingNode *itemNode = (LFinderBleResolvingNode *)item;
        LFinderDumpBleResolvingNode("query a trusted dev by rpa", itemNode, true);
        if (LFinderIsRpaMatchesIrk(btAddr, itemNode->peerIrk, sizeof(itemNode->peerIrk), itemNode->peerUdidHash,
            sizeof(itemNode->peerUdidHash))) {
            LFinderAssignRpaInfo(rpa, itemNode);
            LFinderIrkInfo irkInfo;
            (void)memcpy_s(irkInfo.addr, sizeof(irkInfo.addr), btAddr->addr, sizeof(btAddr->addr));
            (void)memcpy_s(irkInfo.peerIrk, sizeof(irkInfo.peerIrk), itemNode->peerIrk, sizeof(itemNode->peerIrk));
            LFinderIrkCacheInsertNode(&irkInfo);
            (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
            return NSTACKX_EOK;
        }
    }
    (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
    LFLOGE("query trusted dev by rpa failed");
    LFinderDumpBtAddr("query trusted dev by rpa failed", btAddr->addr, sizeof(btAddr->addr));
    return NSTACKX_EFAILED;
}

static void LFinderDestroyResolvingListNoLock(void)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderBleResolvingList.head) {
        LFinderBleResolvingNode *itemNode = (LFinderBleResolvingNode *)item;
        LFinderRemoveResolvingNode(itemNode);
    }
    LFinderIrkCacheDestroy();
}

static int32_t LFinderUpdateAllRpaInfoNoLock(const LFinderRpaInfo *rpaList, uint32_t count)
{
    LFinderDestroyResolvingListNoLock();

    LFLOGI("update all rpa info count:%u", count);
    for (uint32_t i = 0; i < count; i++) {
        const LFinderRpaInfo *rpa = &rpaList[i];
        LFinderBleResolvingNode *newNode = (LFinderBleResolvingNode *)malloc(sizeof(LFinderBleResolvingNode));
        if (newNode == NULL) {
            LFLOGE("malloc ble resolving node fail");
            LFinderDestroyResolvingListNoLock();
            return NSTACKX_ENOMEM;
        }
        ListInitHead(&newNode->node);
        (void)memcpy_s(newNode->peerIrk, sizeof(newNode->peerIrk), rpa->peerIrk, sizeof(rpa->peerIrk));
        LFinderAssignRpaNodeValue(newNode, rpa);
        LFinderDumpBleResolvingNode("update a rpa node", newNode, false);
        ListInsertTail(&g_lFinderBleResolvingList.head, &(newNode->node));
        g_lFinderBleResolvingList.size++;
    }
    return NSTACKX_EOK;
}

int32_t LFinderUpdateAllRpaInfo(const LFinderRpaInfo *rpaList, uint32_t count)
{
    if (rpaList == NULL || count == 0) {
        LFLOGE("param: rpaList is null or count is 0");
        return NSTACKX_EINVAL;
    }
    if (!LFinderIsInited()) {
        LFLOGE("rpa mgr has not inited");
        return NSTACKX_EFAILED;
    }
    if (count > g_lFinderBleResolvingList.maxSize) {
        LFLOGE("count is oversize");
        return NSTACKX_EINVAL;
    }
    if (PthreadMutexLock(&g_lFinderBleResolvingList.lock) != NSTACKX_EOK) {
        LFLOGE("update all resolving list node lock fail");
        return NSTACKX_EFAILED;
    }
    if (LFinderUpdateAllRpaInfoNoLock(rpaList, count) != NSTACKX_EOK) {
        LFLOGE("update all resolving list fail");
        (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
        return NSTACKX_EFAILED;
    }
    (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
    return NSTACKX_EOK;
}

int32_t LFinderRpaMgrDeInit(void)
{
    if (!LFinderIsInited()) {
        LFLOGE("rpa mgr has not inited");
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexLock(&g_lFinderBleResolvingList.lock) != NSTACKX_EOK) {
        LFLOGE("remove resolving list node lock fail");
        return NSTACKX_EFAILED;
    }
    LFinderDestroyResolvingListNoLock();
    (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
    PthreadMutexDestroy(&g_lFinderBleResolvingList.lock);
    return NSTACKX_EOK;
}

int32_t LFinderRemoveRpaInfo(const LFinderDevKey *devKey)
{
    if (devKey == NULL) {
        LFLOGE("param: devKey is null");
        return NSTACKX_EINVAL;
    }
    if (!LFinderIsInited()) {
        LFLOGE("rpa mgr has not inited");
        return NSTACKX_EFAILED;
    }
    struct List *item = NULL;
    struct List *nextItem = NULL;

    if (PthreadMutexLock(&g_lFinderBleResolvingList.lock) != NSTACKX_EOK) {
        LFLOGE("remove resolving list node lock fail");
        return NSTACKX_EFAILED;
    }
    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderBleResolvingList.head) {
        LFinderBleResolvingNode *itemNode = (LFinderBleResolvingNode *)item;
        LFinderDumpBleResolvingNode("remove a rpa node", itemNode, false);
        if ((memcmp(itemNode->peerIrk, devKey->irk, sizeof(devKey->irk)) == 0) ||
            (memcmp(itemNode->peerUdidHash, devKey->peerUdidHash, sizeof(devKey->peerUdidHash)) == 0)) {
            LFinderRemoveResolvingNode(itemNode);
            LFinderIrkCacheRemoveNode(devKey);
            LFLOGI("ble resolving list size:%u", g_lFinderBleResolvingList.size);
            (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
            return NSTACKX_EOK;
        }
    }
    (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
    LFLOGW("removed a non-existent resolving list node");
    return NSTACKX_EOK;
}

static bool LFinderUpdateRpaInfo(const LFinderRpaInfo *rpa)
{
    struct List *item = NULL;
    struct List *nextItem = NULL;

    LIST_FOR_EACH_SAFE(item, nextItem, &g_lFinderBleResolvingList.head) {
        LFinderBleResolvingNode *itemNode = (LFinderBleResolvingNode *)item;
        if ((memcmp(itemNode->peerIrk, rpa->peerIrk, sizeof(rpa->peerIrk)) == 0) ||
            (memcmp(itemNode->peerUdidHash, rpa->peerUdidHash, sizeof(rpa->peerUdidHash)) == 0)) {
            LFinderAssignRpaNodeValue(itemNode, rpa);
            LFinderDumpBleResolvingNode("update a rpa node", itemNode, false);
            LFLOGI("update a resolving list node");
            return true;
        }
    }
    return false;
}

static int32_t LFinderInsertRpaInfoNoLock(const LFinderRpaInfo *rpa)
{
    if (LFinderUpdateRpaInfo(rpa)) {
        return NSTACKX_EOK;
    }
    if (g_lFinderBleResolvingList.size == g_lFinderBleResolvingList.maxSize) {
        LFLOGE("resolving list size has reached max, insert rpa info failed");
        return NSTACKX_EFAILED;
    }
    LFinderBleResolvingNode *newNode = (LFinderBleResolvingNode *)malloc(sizeof(LFinderBleResolvingNode));
    if (newNode == NULL) {
        LFLOGE("malloc fail");
        return NSTACKX_ENOMEM;
    }
    ListInitHead(&newNode->node);
    (void)memcpy_s(newNode->peerIrk, sizeof(newNode->peerIrk), rpa->peerIrk, sizeof(rpa->peerIrk));
    LFinderAssignRpaNodeValue(newNode, rpa);
    LFinderDumpBleResolvingNode("insert a rpa node", newNode, false);
    ListInsertTail(&(g_lFinderBleResolvingList.head), &(newNode->node));
    g_lFinderBleResolvingList.size++;
    LFLOGI("ble resolving list size:%u", g_lFinderBleResolvingList.size);
    return NSTACKX_EOK;
}

int32_t LFinderInsertRpaInfo(const LFinderRpaInfo *rpa)
{
    if (rpa == NULL) {
        LFLOGE("rpa is null");
        return NSTACKX_EINVAL;
    }
    if (!LFinderIsInited()) {
        LFLOGE("rpa mgr has not inited");
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexLock(&g_lFinderBleResolvingList.lock) != NSTACKX_EOK) {
        LFLOGE("insert resolving list node lock fail");
        return NSTACKX_EFAILED;
    }
    if (LFinderInsertRpaInfoNoLock(rpa) != NSTACKX_EOK) {
        LFLOGE("insert rpa info with no lock fail");
        (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
        return NSTACKX_EFAILED;
    }
    (void)PthreadMutexUnlock(&g_lFinderBleResolvingList.lock);
    return NSTACKX_EOK;
}
