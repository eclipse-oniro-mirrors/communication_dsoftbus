/*
 * Copyright (c) 2025-2026 Huawei Device Co., Ltd.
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

#include <pthread.h>
#include <atomic>
#include <cstdlib>
#include <ctime>
#include <mutex>

#include "lnn_distributed_net_ledger.h"
#include "lnn_node_info.h"
#include "lnn_select_rule_mock.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_thread.h"
#include "softbus_adapter_timer.h"
#include "softbus_error_code.h"

using namespace testing::ext;
using namespace testing;

namespace {
constexpr uint32_t MS_PER_SECOND = 1000;
constexpr uint32_t NS_PER_MS = 1000000;
} // namespace

namespace OHOS {
std::atomic<void *> g_lnnSelectRuleInterface{nullptr};
static std::mutex g_lnnSelectRuleInterfaceMutex;

static void *RealSoftBusCalloc(unsigned int size);
static void RealSoftBusFree(void *pt);
static int32_t RealMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *attr);
static int32_t RealMutexDestroy(SoftBusMutex *mutex);
static int32_t RealMutexLock(SoftBusMutex *mutex);
static int32_t RealMutexUnlock(SoftBusMutex *mutex);
static uint64_t RealSoftBusGetSysTimeMs(void);

LnnSelectRuleInterfaceMock::LnnSelectRuleInterfaceMock()
{
    {
        std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
        g_lnnSelectRuleInterface.store(static_cast<void *>(this));
    }
    ON_CALL(*this, SoftBusCalloc(_)).WillByDefault(Invoke(RealSoftBusCalloc));
    ON_CALL(*this, SoftBusFree(_)).WillByDefault(Invoke(RealSoftBusFree));
    ON_CALL(*this, SoftBusMutexInit(_, _)).WillByDefault(Invoke(RealMutexInit));
    ON_CALL(*this, SoftBusMutexDestroy(_)).WillByDefault(Invoke(RealMutexDestroy));
    ON_CALL(*this, SoftBusMutexLockInner(_)).WillByDefault(Invoke(RealMutexLock));
    ON_CALL(*this, SoftBusMutexUnlockInner(_)).WillByDefault(Invoke(RealMutexUnlock));
    ON_CALL(*this, SoftBusGetSysTimeMs()).WillByDefault(Invoke(RealSoftBusGetSysTimeMs));
}

LnnSelectRuleInterfaceMock::~LnnSelectRuleInterfaceMock()
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    g_lnnSelectRuleInterface.store(nullptr);
}

static LnnSelectRuleInterface *GetLnnSelectRuleInterface()
{
    return static_cast<LnnSelectRuleInterface *>(g_lnnSelectRuleInterface.load());
}

static void *RealSoftBusCalloc(unsigned int size)
{
    if (size == 0) {
        return nullptr;
    }
    return calloc(1, size);
}

static void RealSoftBusFree(void *pt)
{
    free(pt);
}

static int32_t RealMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *attr)
{
    (void)attr;
    if (mutex == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    pthread_mutexattr_t mutexAttr;
    if (pthread_mutexattr_init(&mutexAttr) != 0) {
        return SOFTBUS_LOCK_ERR;
    }
    if (pthread_mutexattr_settype(&mutexAttr, PTHREAD_MUTEX_NORMAL) != 0) {
        (void)pthread_mutexattr_destroy(&mutexAttr);
        return SOFTBUS_LOCK_ERR;
    }
    pthread_mutex_t *pm = static_cast<pthread_mutex_t *>(malloc(sizeof(pthread_mutex_t)));
    if (pm == nullptr) {
        (void)pthread_mutexattr_destroy(&mutexAttr);
        return SOFTBUS_MALLOC_ERR;
    }
    int ret = pthread_mutex_init(pm, &mutexAttr);
    (void)pthread_mutexattr_destroy(&mutexAttr);
    if (ret != 0) {
        free(pm);
        return SOFTBUS_LOCK_ERR;
    }
    mutex->mutex = reinterpret_cast<uintptr_t>(pm);
    mutex->holder = -1;
    return SOFTBUS_OK;
}

static int32_t RealMutexDestroy(SoftBusMutex *mutex)
{
    if (mutex == nullptr || mutex->mutex == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    pthread_mutex_t *pm = reinterpret_cast<pthread_mutex_t *>(mutex->mutex);
    int ret = pthread_mutex_destroy(pm);
    if (ret != 0) {
        mutex->mutex = 0;
        mutex->holder = -1;
        free(pm);
        return SOFTBUS_LOCK_ERR;
    }
    free(pm);
    mutex->mutex = 0;
    mutex->holder = -1;
    return SOFTBUS_OK;
}

static int32_t RealMutexLock(SoftBusMutex *mutex)
{
    if (mutex == nullptr || mutex->mutex == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    pthread_mutex_t *pm = reinterpret_cast<pthread_mutex_t *>(mutex->mutex);
    int ret = pthread_mutex_lock(pm);
    if (ret == 0) {
        mutex->holder = 0;
    }
    return ret == 0 ? SOFTBUS_OK : SOFTBUS_LOCK_ERR;
}

static int32_t RealMutexUnlock(SoftBusMutex *mutex)
{
    if (mutex == nullptr || mutex->mutex == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    pthread_mutex_t *pm = reinterpret_cast<pthread_mutex_t *>(mutex->mutex);
    mutex->holder = -1;
    int ret = pthread_mutex_unlock(pm);
    return ret == 0 ? SOFTBUS_OK : SOFTBUS_LOCK_ERR;
}

static uint64_t RealSoftBusGetSysTimeMs(void)
{
    struct timespec ts;
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * MS_PER_SECOND + ts.tv_nsec / NS_PER_MS;
}

extern "C" {
int32_t LnnGetLocalNumU32Info(InfoKey key, uint32_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetLocalNumU32Info(key, info);
}

int32_t LnnGetRemoteNumU32Info(const char *networkId, InfoKey key, uint32_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetRemoteNumU32Info(networkId, key, info);
}

int32_t LnnGetRemoteStrInfo(const char *networkId, InfoKey key, char *info, uint32_t len)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetRemoteStrInfo(networkId, key, info, len);
}

int32_t LnnGetCurrChannelScorePacked(int32_t channelId)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetCurrChannelScorePacked(channelId);
}

int32_t FindLaneResourceByLinkType(const char *peerUdid, LaneLinkType type, LaneResource *resource)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->FindLaneResourceByLinkType(peerUdid, type, resource);
}

int32_t LnnGetLinkLedgerInfo(const char *udid, LinkLedgerInfo *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetLinkLedgerInfo(udid, info);
}

int32_t LnnGetLocalNumU64Info(InfoKey key, uint64_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetLocalNumU64Info(key, info);
}

int32_t LnnGetRemoteNumU64Info(const char *networkId, InfoKey key, uint64_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetRemoteNumU64Info(networkId, key, info);
}

int32_t LnnGetOsTypeByNetworkId(const char *networkId, int32_t *osType)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetOsTypeByNetworkId(networkId, osType);
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetLocalNumInfo(key, info);
}

int32_t LnnGetRemoteNumInfo(const char *networkId, InfoKey key, int32_t *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetRemoteNumInfo(networkId, key, info);
}

bool LnnGetOnlineStateById(const char *id, IdCategory type)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetOnlineStateById(id, type);
}

int32_t LnnGetRemoteNodeInfoById(const char *id, IdCategory type, NodeInfo *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetRemoteNodeInfoById(id, type, info);
}

SoftBusWifiDetailState SoftBusGetWifiState(void)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->SoftBusGetWifiState();
}

bool LnnHasDiscoveryType(const NodeInfo *info, DiscoveryType type)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnHasDiscoveryType(info, type);
}

int32_t LnnSetNetCapability(uint32_t *capability, NetCapability type)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnSetNetCapability(capability, type);
}

int32_t LnnSetLocalNumU32Info(InfoKey key, uint32_t info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnSetLocalNumU32Info(key, info);
}

int32_t FindLaneResourceByLaneId(uint64_t laneId, LaneResource *resource)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->FindLaneResourceByLaneId(laneId, resource);
}

int32_t LnnAddLinkLedgerInfo(const char *udid, const LinkLedgerInfo *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnAddLinkLedgerInfo(udid, info);
}

int32_t GetAllLinkWithDevId(const char *peerUdid, LaneLinkType **linkList, uint8_t *linkCnt)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->GetAllLinkWithDevId(peerUdid, linkList, linkCnt);
}

int32_t LnnGetWlanLinkedInfoPacked(LnnWlanLinkedInfo *info)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnGetWlanLinkedInfoPacked(info);
}

int32_t LnnSetLocalByteInfo(InfoKey key, const uint8_t *info, uint32_t len)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    return GetLnnSelectRuleInterface()->LnnSetLocalByteInfo(key, info, len);
}

void *SoftBusCalloc(unsigned int size)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusCalloc(size);
    }
    return RealSoftBusCalloc(size);
}

void SoftBusFree(void *pt)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusFree(pt);
    }
    RealSoftBusFree(pt);
}

int32_t SoftBusMutexInit(SoftBusMutex *mutex, SoftBusMutexAttr *mutexAttr)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusMutexInit(mutex, mutexAttr);
    }
    return RealMutexInit(mutex, mutexAttr);
}

int32_t SoftBusMutexDestroy(SoftBusMutex *mutex)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusMutexDestroy(mutex);
    }
    return RealMutexDestroy(mutex);
}

int32_t SoftBusMutexLockInner(SoftBusMutex *mutex)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusMutexLockInner(mutex);
    }
    return RealMutexLock(mutex);
}

int32_t SoftBusMutexUnlockInner(SoftBusMutex *mutex)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusMutexUnlockInner(mutex);
    }
    return RealMutexUnlock(mutex);
}

uint64_t SoftBusGetSysTimeMs(void)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->SoftBusGetSysTimeMs();
    }
    return RealSoftBusGetSysTimeMs();
}

int32_t GetErrCodeOfLink(const char *networkId, LaneLinkType linkType)
{
    std::lock_guard<std::mutex> lock(g_lnnSelectRuleInterfaceMutex);
    auto *iface = GetLnnSelectRuleInterface();
    if (iface != nullptr) {
        return iface->GetErrCodeOfLink(networkId, linkType);
    }
    (void)networkId;
    (void)linkType;
    return SOFTBUS_INVALID_PARAM;
}
}
} // namespace OHOS
