/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#ifndef BUILD_FOR_WINDOWS
#ifndef _GNU_SOURCE
#define _GNU_SOURCE             /* See feature_test_macros(7) */
#endif
#include <netinet/tcp.h>
#include <sched.h>
#include <pthread.h>
#include <unistd.h>
#endif

#include "nstackx_dfile_config.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_log.h"
#include "securec.h"

#define TAG "nStackXDFile"
#define IP_TOS_AC_VI 0xBC /* dscp 47, AC_VI priority in wifi */

static DFileDirCallback g_dFileDirCallback;
static DFileFileCallback g_dFileFileCallback;
static bool g_dFileDirCallbackSwitch = false;
static bool g_dFileFileCallbackSwitch = false;

bool g_openCloseFdSwitch = false;
OpenFdCallback g_dFileOpenFd = NULL;
CloseFdCallback g_dFileCloseFd = NULL;
#ifndef BUILD_FOR_WINDOWS
static atomic_t g_dFileOpenFdCount = {0};
static pthread_mutex_t g_dirCallbackLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_fileCallbackLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_countLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_countZero = PTHREAD_COND_INITIALIZER;
#endif

#ifdef BUILD_FOR_OHOS
/* thread pos io_0, io_1, io_2, send_0, send_1, send_2, recv, mainloop */
BindInfo g_sender8CoreList[DFILE_BIND_TYPE_INDEX_MAX][GSO_TYPE_INDEX_MAX][DFILE_MAX_THREAD_NUM] = {
    {{{0, 0xC0}, {0, 0xC0}, {0, 0xC0}, {0, 0x30}, {0, 0x20}, {0, 0x10}, {0, 0x02}, {0, 0x30}}, /* nogso highspeed */
     {{0, 0xC0}, {0, 0xC0}, {0, 0xC0}, {0, 0x30}, {0, 0x20}, {0, 0x10}, {0, 0x02}, {0, 0x30}}}, /* gso highspeed */
    {{{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x30}, {0, 0x20}, {0, 0x10}, {0, 0x00}, {0, 0x00}}, /* nogso lowspeed */
     {{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x30}, {0, 0x20}, {0, 0x10}, {0, 0x00}, {0, 0x00}}}, /* gso lowspeed */
};

BindInfo g_recver8CoreList[DFILE_BIND_TYPE_INDEX_MAX][DFILE_MAX_THREAD_NUM] = {
    {{0, 0xC0}, {0, 0xC0}, {0, 0xC0}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x20}, {0, 0x10}}, /* highspeed */
    {{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x20}, {0, 0x00}}, /* lowspeed */
};
#else
/* thread pos io_0, io_1, io_2, send_0, send_1, send_2, recv, mainloop */
BindInfo g_sender8CoreList[DFILE_BIND_TYPE_INDEX_MAX][GSO_TYPE_INDEX_MAX][DFILE_MAX_THREAD_NUM] = {
    {{{0, 0x10}, {0, 0x08}, {0, 0x04}, {0, 0x20}, {0, 0x40}, {0, 0x80}, {0, 0x02}, {0, 0x40}}, /* nogso highspeed */
     {{0, 0x20}, {0, 0x10}, {0, 0x08}, {0, 0x80}, {0, 0xF0}, {0, 0x00}, {0, 0x02}, {0, 0x40}}}, /* gso highspeed */
    {{{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x20}, {0, 0x40}, {0, 0x80}, {0, 0x00}, {0, 0x00}}, /* nogso lowspeed */
     {{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x80}, {0, 0xF0}, {0, 0x00}, {0, 0x00}, {0, 0x00}}}, /* gso lowspeed */
};

BindInfo g_recver8CoreList[DFILE_BIND_TYPE_INDEX_MAX][DFILE_MAX_THREAD_NUM] = {
    {{0, 0x40}, {0, 0x80}, {0, 0xF0}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x20}, {0, 0x10}}, /* highspeed */
    {{0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x00}, {0, 0x20}, {0, 0x00}}, /* lowspeed */
};
#endif

enum {
    NO_CHECK = 0,
    CHECKED_NOT_SUPPORT,
    CHECKED_SUPPORT
};

static uint8_t g_aesInChecked = NO_CHECK;

#ifndef BUILD_FOR_WINDOWS
int32_t DirCallbackLock(void)
{
    return PthreadMutexLock(&g_dirCallbackLock);
}

int32_t DirCallbackUnlock(void)
{
    return PthreadMutexUnlock(&g_dirCallbackLock);
}

int32_t FileCallbackLock(void)
{
    return PthreadMutexLock(&g_fileCallbackLock);
}

int32_t FileCallbackUnlock(void)
{
    return PthreadMutexUnlock(&g_fileCallbackLock);
}

int32_t CountLock(void)
{
    return PthreadMutexLock(&g_countLock);
}

int32_t CountUnlock(void)
{
    return PthreadMutexUnlock(&g_countLock);
}
#endif

void BindAllThreadsToTarget8Core(const DFileSession *session, BindType bindType)
{
    int i;
    BindInfo info;
    int32_t isSupport = (CapsGSO(session) || CapsTcp(session)) ? 1 : 0;
    int32_t cpus = GetCpuNum();

    if (bindType == INIT_STATUS) {
        return;
    }

    if (cpus < FIRST_CPU_NUM_LEVEL) {
        DFILE_LOGE(TAG, "core num of this dev is not 8");
        return;
    }

    for (i = 0; i < DFILE_MAX_THREAD_NUM; i++) {
        if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
            info = g_sender8CoreList[bindType][isSupport][i];
        } else {
            info = g_recver8CoreList[bindType][i];
        }
#ifdef __x86_64
        info.cpuMask = 0;
#endif
        info.tid = session->allTid[i];
        BindThreadToTargetMask(info.tid, info.cpuMask);
    }
}

void SetTidToBindInfo(DFileSession *session, uint32_t pos)
{
    session->allTid[pos] = gettid();
}

static void GetFileConfigP2p(DFileConfig *dFileConfig, uint16_t mtu, uint32_t abmSwitchStatus, uint32_t dataFrameSize)
{
    dFileConfig->dataFrameSize = NSTACKX_P2P_FRAME_SIZE_TIMES * mtu;

    if (dataFrameSize != 0) {
        dFileConfig->dataFrameSize = dataFrameSize >= UINT16_MAX ? UINT16_MAX : (uint16_t)dataFrameSize;
    }

#ifdef ABM_SWITCH
    if (abmSwitchStatus == ABM_SWITCH_ON) {
        dFileConfig->dataFrameSize = NSTACKX_P2P_FRAME_SIZE_TIMES_ABM * mtu;
    }
#endif
    DFILE_LOGD(TAG, "ABM_SWITCH, set local dataFrameSize: %u", dFileConfig->dataFrameSize);

    if (dFileConfig->dataFrameSize == 0 || dFileConfig->dataFrameSize <
        NSTACKX_P2P_SEND_RATE * DATA_FRAME_SEND_INTERVAL_MS / MSEC_TICKS_PER_SEC /
        (UINT16_MAX - NSTACKX_P2P_COMPENSATION_RATE)) {
        return;
    }
    dFileConfig->sendRate =
        (uint16_t)(NSTACKX_P2P_SEND_RATE / MSEC_TICKS_PER_SEC * DATA_FRAME_SEND_INTERVAL_MS /
        dFileConfig->dataFrameSize + NSTACKX_P2P_COMPENSATION_RATE);
    (void)abmSwitchStatus;
}

static void GetFileConfigWlan(DFileConfig *dFileConfig, uint16_t mtu, uint32_t dataFrameSize)
{
    dFileConfig->dataFrameSize = NSTACKX_WLAN_FRAME_SIZE_TIMES * mtu;

    if (dataFrameSize != 0) {
        dFileConfig->dataFrameSize = dataFrameSize >= UINT16_MAX ? UINT16_MAX : (uint16_t)dataFrameSize;
    }

    if (dFileConfig->dataFrameSize == 0 || dFileConfig->dataFrameSize <
        NSTACKX_WLAN_SEND_RATE * DATA_FRAME_SEND_INTERVAL_MS / MSEC_TICKS_PER_SEC /
        (UINT16_MAX - NSTACKX_WLAN_COMPENSATION_RATE)) {
        return;
    }
    dFileConfig->sendRate =
    (uint16_t)(NSTACKX_WLAN_SEND_RATE / MSEC_TICKS_PER_SEC * DATA_FRAME_SEND_INTERVAL_MS / dFileConfig->dataFrameSize +
    NSTACKX_WLAN_COMPENSATION_RATE);
}

static int32_t CheckConnType(ConnectType connType)
{
    if ((connType != CONNECT_TYPE_P2P) && (connType != CONNECT_TYPE_WLAN)) {
        return NSTACKX_EINVAL;
    }
    return NSTACKX_EOK;
}

int32_t GetDFileConfig(DFileConfig *dFileConfig, uint16_t mtu, ConnectType connType, uint32_t abmSwitchStatus,
    uint32_t dataFrameSize)
{
    if ((dFileConfig == NULL) || CheckConnType(connType) != NSTACKX_EOK || (mtu == 0)) {
        return NSTACKX_EINVAL;
    }
    if (connType == CONNECT_TYPE_P2P) {
        GetFileConfigP2p(dFileConfig, mtu, abmSwitchStatus, dataFrameSize);
    } else {
        GetFileConfigWlan(dFileConfig, mtu, dataFrameSize);
    }
    return NSTACKX_EOK;
}

static void ConfigDFileTransP2p(DFileTransConfig *transConfig)
{
    transConfig->maxRtt = NSTACKX_P2P_UDP_RTT;
    transConfig->maxAckCnt = NSTACKX_MAX_ACK_COUNT;
    transConfig->maxCtrlFrameRetryCnt = NSTACKX_P2P_MAX_CONTROL_FRAME_RETRY_COUNT;
    transConfig->maxCtrlFrameTimeout = NSTACKX_P2P_MAX_CONTROL_FRAME_TIMEOUT;
    transConfig->maxFileHeaderConfirmFrameTimeout = NSTACKX_P2P_MAX_FILE_HEADER_CONFIRM_FRAME_TIMEOUT;
    transConfig->maxFileWriteTimeout = NSTACKX_P2P_WRITE_ALL_FILE_DATA_TIMEOUT;
    transConfig->initialRecvIdleTimeout = NSTACKX_P2P_RECEIVER_IDLE_INIT_TIMEOUT;
    transConfig->maxRecvIdleCnt = NSTACKX_P2P_RECEIVER_IDLE_MAX_COUNT;
    transConfig->initialAckInterval = NSTACKX_ACK_INTERVAL;
    transConfig->recvLimitAckInterval = NSTACKX_P2P_RECEIVED_LIMIT_ACK_INTERVAL;
    transConfig->lastFrameAckInterval = NSTACKX_P2P_RECEIVED_LAST_FRAME_ACK_INTERVAL;
    transConfig->maxRetryPageCnt = NSTACKX_P2P_MAX_RETRY_PAGE_COUNT;
    transConfig->maxRetryListNodeCnt = NSTACKX_P2P_MAX_RETRY_LIST_NODE_NUM;
}

static void ConfigDFileTransWlan(DFileTransConfig *transConfig)
{
    transConfig->maxRtt = NSTACKX_WLAN_UDP_RTT;
    transConfig->maxAckCnt = NSTACKX_MAX_ACK_COUNT;
    transConfig->maxCtrlFrameRetryCnt = NSTACKX_WLAN_MAX_CONTROL_FRAME_RETRY_COUNT;
    transConfig->maxCtrlFrameTimeout = NSTACKX_WLAN_MAX_CONTROL_FRAME_TIMEOUT;
    transConfig->maxFileHeaderConfirmFrameTimeout = NSTACKX_WLAN_MAX_FILE_HEADER_CONFIRM_FRAME_TIMEOUT;
    transConfig->maxFileWriteTimeout = NSTACKX_WLAN_WRITE_ALL_FILE_DATA_TIMEOUT;
    transConfig->initialRecvIdleTimeout = NSTACKX_WLAN_RECEIVER_IDLE_INIT_TIMEOUT;
    transConfig->maxRecvIdleCnt = NSTACKX_WLAN_RECEIVER_IDLE_MAX_COUNT;
    transConfig->initialAckInterval = NSTACKX_ACK_INTERVAL;
    transConfig->recvLimitAckInterval = NSTACKX_WLAN_RECEIVED_LIMIT_ACK_INTERVAL;
    transConfig->lastFrameAckInterval = NSTACKX_WLAN_RECEIVED_LAST_FRAME_ACK_INTERVAL;
    transConfig->maxRetryPageCnt = NSTACKX_WLAN_MAX_RETRY_PAGE_COUNT;
    transConfig->maxRetryListNodeCnt = NSTACKX_WLAN_MAX_RETRY_LIST_NODE_NUM;
}

int32_t ConfigDFileTrans(ConnectType connType, DFileTransConfig *transConfig)
{
    if (transConfig == NULL) {
        DFILE_LOGE(TAG, "Invalid parameter");
        return NSTACKX_EINVAL;
    }

    if (CheckConnType(connType) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "Invalid connection type %u", connType);
        return NSTACKX_EINVAL;
    }

    if (connType == CONNECT_TYPE_P2P) {
        ConfigDFileTransP2p(transConfig);
    } else {
        ConfigDFileTransWlan(transConfig);
    }

    return NSTACKX_EOK;
}

void SetTcpKeepAlive(SocketDesc fd)
{
#ifndef BUILD_FOR_WINDOWS
    int32_t optval;

    optval = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set KEEPALIVE failed");
    } else {
        DFILE_LOGI(TAG, "set KEEPALIVE = %d success", optval);
    }

    optval = KEEP_ALIVE_IDLE;
    if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set TCP_KEEPIDLE failed");
    } else {
        DFILE_LOGI(TAG, "set TCP_KEEPIDLE = %d success", optval);
    }

    optval = KEEP_ALIVE_CNT;
    if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set TCP_KEEPCNT failed");
    } else {
        DFILE_LOGI(TAG, "set TCP_KEEPCNT = %d success", optval);
    }

    optval = KEEP_ALIVE_INTERVAL;
    if (setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set TCP_KEEPINTVL failed");
    } else {
        DFILE_LOGI(TAG, "set TCP_KEEPINTVL = %d success", optval);
    }

    optval = TCP_USER_TIMEOUT_VALUE;
    if (setsockopt(fd, IPPROTO_TCP, TCP_USER_TIMEOUT, (void *)(&optval), sizeof(optval)) != 0) {
        DFILE_LOGI(TAG, "set TCP_USER_TIMEOUT option error");
    } else {
        DFILE_LOGI(TAG, "set TCP_USER_TIMEOUT option success time:%d", optval);
    }
#endif /* BUILD_FOR_WINDOWS */
}

void SetTcpNoDelay(SocketDesc fd, int32_t value)
{
    if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (void *)(&value), sizeof(value)) != 0) {
        DFILE_LOGI(TAG, "set %s TCP_NODELAY failed", (value == NSTACKX_TRUE) ? "on" : "off");
    }
}

void DFileSetSockTos(SocketDesc sockfd, uint8_t tos)
{
    int32_t ret = setsockopt(sockfd, IPPROTO_IP, IP_TOS, (void *)&tos, (socklen_t)sizeof(tos));
    if (ret < 0) {
        LOGW(TAG, "setsockopt IP_TOS fd %d failed", sockfd);
    }
}

static bool CheckIsSupportHardwareAesNi(void)
{
    if (g_aesInChecked == NO_CHECK) {
        g_aesInChecked = IsSupportHardwareAesNi() ? CHECKED_SUPPORT : CHECKED_NOT_SUPPORT;
        DFILE_LOGI(TAG, "g_aesInChecked is set as %hhu", g_aesInChecked);
    }
    return g_aesInChecked == CHECKED_SUPPORT;
}

void DFileGetCipherCaps(DFileSession *session, SettingFrame *settingFramePara)
{
    if (CapsChaCha(session) && QueryCipherSupportByName(CHACHA20_POLY1305_NAME)) {
        session->cipherCapability |= NSTACKX_CIPHER_CHACHA;
        DFILE_LOGI(TAG, "local cipher support %s.", CHACHA20_POLY1305_NAME);
    } else {
        session->cipherCapability &= ~NSTACKX_CIPHER_CHACHA;
        DFILE_LOGI(TAG, "local cipher no support %s CapsChaCha(session) %d.",
            CHACHA20_POLY1305_NAME, CapsChaCha(session));
    }

    bool ret = CheckIsSupportHardwareAesNi();
    if (ret) {
        session->cipherCapability |= NSTACKX_CIPHER_AES_NI;
    }
    settingFramePara->cipherCapability = session->cipherCapability;
    DFILE_LOGI(TAG, "local cipher AES_NI state is %hhu", ret);
}

void DFileChooseCipherType(SettingFrame *hostSettingFrame, DFileSession *session)
{
    if (session->fileManager->keyLen != CHACHA20_KEY_LENGTH) {
        session->cipherCapability &= ~NSTACKX_CIPHER_CHACHA;
        DFILE_LOGI(TAG, "opposite replies no use chacha cipher");
        return;
    }

    uint8_t isRemoteSupportChacha = ((hostSettingFrame->cipherCapability & NSTACKX_CIPHER_CHACHA) != 0);
    uint8_t isRemoteSupportAesNi = ((hostSettingFrame->cipherCapability & NSTACKX_CIPHER_AES_NI) != 0);
    uint8_t isUseMtp = NSTACKX_FALSE;
#ifdef DFILE_ADAPT_MTP
    isUseMtp = session->useMtpFlag;
#endif
    uint8_t isLocalUseChacha = QueryCipherSupportByName(CHACHA20_POLY1305_NAME) && !isUseMtp;
    bool isLocalSupportAesNi = CheckIsSupportHardwareAesNi();
    if (isRemoteSupportChacha && isLocalUseChacha && !(isRemoteSupportAesNi && isLocalSupportAesNi)) {
        session->cipherCapability |= NSTACKX_CIPHER_CHACHA;
    } else {
        session->cipherCapability &= ~NSTACKX_CIPHER_CHACHA;
    }

    DFILE_LOGI(TAG, "opposite replies %s use chacha cipher", CapsChaCha(session) ? "" : "no");
}

#ifdef DFILE_ADAPT_MTP
#define gettid() (pid_t)syscall(__NR_gettid)
void BindMtpTransferThreadToTargetCpu(const int32_t *cpuArray, size_t len)
{
    if (cpuArray == NULL || len == 0) {
        DFILE_LOGE(TAG, "cpuArray is null or len is zero");
        return;
    }
    cpu_set_t mask;
    int32_t syscallres;
    pid_t tid = gettid();

    (void)memset_s(&mask, sizeof(cpu_set_t), 0, sizeof(cpu_set_t));
    for (size_t i = 0; i < len; i++) {
        CPU_SET((size_t)cpuArray[i], &mask);
    }

    syscallres = (int32_t)syscall(__NR_sched_setaffinity, tid, sizeof(mask), &mask);
    if (syscallres < 0) {
        LOGE(TAG, "set thread affinity failed, ret %d, error(%d)", syscallres, errno);
    }
    DFILE_LOGI(TAG, "bind start cpu %d len %d succ", cpuArray[0], len);
}

void DFileSetSockTosMtp(SocketDesc sockfd, uint8_t tos)
{
    int32_t ret = setsockopt(sockfd, SOL_MTP, MTP_TOS, (void *)&tos, (socklen_t)sizeof(tos));
    if (ret < 0) {
        LOGW(TAG, "setsockopt IP_TOS fd %d failed", sockfd);
    }
}

void ConfigTcpWhenUseMtp(const DFileSession *session)
{
    uint8_t sockNum = session->isMultiPath ? NSTACKX_MULTI_PATH_NUM : 1;
    SocketDesc sockFd[NSTACKX_MULTI_PATH_NUM];
    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        for (uint8_t i = 0; i < sockNum; i++) {
            sockFd[i] = session->socket[i]->sockfd;
        }
    } else {
        for (uint8_t i = 0; i < sockNum; i++) {
            sockFd[i] = session->acceptSocket[i]->sockfd;
        }
    }

    for (uint8_t i = 0; i < sockNum; i++) {
        int optval = 0;
        if (setsockopt(sockFd[i], IPPROTO_TCP, TCP_USER_TIMEOUT, (void *)(&optval), (socklen_t)sizeof(optval)) != 0) {
            DFILE_LOGI(TAG, "set TCP_USER_TIMEOUT option to 0 error, errno %d", errno);
        } else {
            DFILE_LOGI(TAG, "set TCP_USER_TIMEOUT option to 0 success");
        }
        DFileSetSockTos(sockFd[i], IP_TOS_AC_VI);
    }
}
#endif  /* DFILE_ADAPT_MTP */

bool CheckDFileDirCallbackSwitch(void)
{
    return g_dFileDirCallbackSwitch;
}

static int32_t SetDFileDirCallback(DFileDirCallback *callBack)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (g_dFileDirCallbackSwitch == true) {
        DFILE_LOGE(TAG, "can't repeat set dfile dir callback");
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return NSTACKX_EAGAIN;
    }

    (void)memcpy_s(&g_dFileDirCallback, sizeof(DFileDirCallback), callBack, sizeof(DFileDirCallback));
    g_dFileDirCallbackSwitch = true;
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    DFILE_LOGI(TAG, "set dfile dir callback success");
    return NSTACKX_EOK;
#endif
}

static void UnsetDFileDirCallback(void)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return;
#else
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    (void)memset_s(&g_dFileDirCallback, sizeof(DFileDirCallback), 0, sizeof(DFileDirCallback));
    g_dFileDirCallbackSwitch = false;
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    DFILE_LOGI(TAG, "unset dfile dir callback success");
#endif
}

int32_t DFileSetDFileDirCallback(const void *value, uint32_t valLen)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (value == NULL) {
        UnsetDFileDirCallback();
        return NSTACKX_EOK;
    }

    if (valLen < sizeof(DFileDirCallback)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    return SetDFileDirCallback((DFileDirCallback *)value);
#endif
}

int32_t DFileGetDFileDirCallback(void *value, uint32_t valLen)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }

    if (valLen < sizeof(DFileDirCallback)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (memcpy_s(value, valLen, &g_dFileDirCallback, sizeof(DFileDirCallback)) != EOK) {
        DFILE_LOGE(TAG, "memcpy dfile dir callback failed errno:%d", errno);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    return NSTACKX_EOK;
#endif
}

static void UnsetDFileFileCallback(void)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return;
#else
    NSTACKX_DFileClearOpenFdCallback();
    NSTACKX_DFileClearCloseFdCallback();
    if (PthreadMutexLock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return;
    }
    (void)memset_s(&g_dFileFileCallback, sizeof(DFileFileCallback), 0, sizeof(DFileFileCallback));
    g_dFileFileCallbackSwitch = false;
    if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    DFILE_LOGI(TAG, "unset dfile file callback success");
#endif
}

static int32_t SetDFileFileCallback(DFileFileCallback *callBack)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (NSTACKX_DFileSetOpenFdCallback(callBack->dfileOpen) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    if (NSTACKX_DFileSetCloseFdCallback(callBack->dfileClose) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexLock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    (void)memcpy_s(&g_dFileFileCallback, sizeof(DFileFileCallback), callBack, sizeof(DFileFileCallback));
    g_dFileFileCallbackSwitch = true;
    if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    DFILE_LOGI(TAG, "set dfile file callback success");
    return NSTACKX_EOK;
#endif
}

int32_t DFileSetDFileFileCallback(const void *value, uint32_t valLen)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (value == NULL) {
        UnsetDFileFileCallback();
        return NSTACKX_EOK;
    }

    if (valLen < sizeof(DFileFileCallback)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    return SetDFileFileCallback((DFileFileCallback *)value);
#endif
}

int32_t DFileGetDFileFileCallback(void *value, uint32_t valLen)
{
#ifdef BUILD_FOR_WINDOWS
    DFILE_LOGE(TAG, "Didn't adapt to Windows platform");
    return NSTACKX_EFAILED;
#else
    if (value == NULL || valLen == 0) {
        DFILE_LOGE(TAG, "invalid value NULL or valLen 0");
        return NSTACKX_EINVAL;
    }

    if (valLen < sizeof(DFileFileCallback)) {
        DFILE_LOGE(TAG, "invalid valLen %u", valLen);
        return NSTACKX_EINVAL;
    }
    if (PthreadMutexLock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (memcpy_s(value, valLen, &g_dFileFileCallback, sizeof(DFileFileCallback)) != EOK) {
        if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        DFILE_LOGE(TAG, "memcpy dfile dir callback failed errno:%d", errno);
        return NSTACKX_EFAILED;
    }
    if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    return NSTACKX_EOK;
#endif
}

int DFileStat(const char *pathName, struct stat *buf)
{
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileStat != NULL) {
        int statCallback = g_dFileDirCallback.dfileStat(pathName, buf);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return statCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    return stat(pathName, buf);
}

int DFileAccess(const char *pathName, int mode)
{
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileAccess != NULL) {
        int accessCallback = g_dFileDirCallback.dfileAccess(pathName, mode);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return accessCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    return access(pathName, mode);
}

#ifndef BUILD_FOR_WINDOWS
DIR* DFileOpenDir(const char *name)
{
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NULL;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileOpenDir != NULL) {
        DIR* openDirCallback = g_dFileDirCallback.dfileOpenDir(name);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return openDirCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    return opendir(name);
}

int DFileCloseDir(DIR* dir)
{
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileCloseDir != NULL) {
        int closeDirCallback = g_dFileDirCallback.dfileCloseDir(dir);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return closeDirCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    return closedir(dir);
}

struct dirent* DFileReadDir(DIR* dir)
{
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NULL;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileReadDir != NULL) {
        struct dirent* readDirCallback = g_dFileDirCallback.dfileReadDir(dir);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return readDirCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
    return readdir(dir);
}
#endif

int DFileMkdir(const char *pathName, mode_t mode)
{
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileMkdir != NULL) {
        int mkdirCallback = g_dFileDirCallback.dfileMkdir(pathName, mode);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return mkdirCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    return mkdir(pathName, mode);
}

int DFileRmdir(const char *pathName)
{
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (CheckDFileDirCallbackSwitch() && g_dFileDirCallback.dfileRmdir != NULL) {
        int rmdirCallback = g_dFileDirCallback.dfileRmdir(pathName);
        if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return rmdirCallback;
    }
    if (PthreadMutexUnlock(&g_dirCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    return rmdir(pathName);
}

int DFileRemove(const DFileSession *session, const char *fileName)
{
    if (session != NULL && session->fileCallbacks.dfileRemove != NULL) {
        return session->fileCallbacks.dfileRemove(fileName);
    }
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (g_dFileFileCallbackSwitch && g_dFileFileCallback.dfileRemove != NULL) {
        int removeCallback = g_dFileFileCallback.dfileRemove(fileName);
        if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        }
        return removeCallback;
    }
    if (PthreadMutexUnlock(&g_fileCallbackLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
    }
#endif
    return remove(fileName);
}

void OpenCloseFdSwtich(bool result)
{
    g_openCloseFdSwitch = result;
}

bool CheckOpenAndCloseFdFunc(const DFileSession *session)
{
    bool ret = (session != NULL && session->fileCallbacks.dfileOpen != NULL &&
        session->fileCallbacks.dfileClose != NULL);
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return ret;
    }
    ret = g_openCloseFdSwitch || ret;
    if (PthreadMutexUnlock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return ret;
    }
#endif
    return ret;
}

void DFileSetOpenFdCallback(OpenFdCallback cb)
{
    g_dFileOpenFd = cb;
}

void DFileSetCloseFdCallback(CloseFdCallback cb)
{
    g_dFileCloseFd = cb;
}

int DfileCheckOpenFdCallback()
{
    if (g_dFileOpenFd == NULL) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t CheckAndWaitDFileOpenFdZero(void)
{
#ifndef BUILD_FOR_WINDOWS
    if (NSTACKX_ATOM_FETCH(&g_dFileOpenFdCount) != 0) {
        if (g_dFileCloseFd == NULL || g_dFileOpenFd == NULL) {
            DFILE_LOGE(TAG, "dfile close/open fd callback is NULL");
            return NSTACKX_EFAILED;
        }
        DFILE_LOGI(TAG, "there are still files that are not closed");
        if (pthread_cond_wait(&g_countZero, &g_countLock) != 0) {
            DFILE_LOGE(TAG, "cond wait failed, errno %d", errno);
        }
    }
#endif
    return NSTACKX_EOK;
}

static int32_t DFileOpenFdCallback(const char *fileName, int32_t flag, int32_t mode)
{
    int32_t fd = NSTACKX_INVALID_FD;
#ifndef BUILD_FOR_WINDOWS
    fd = g_dFileOpenFd(fileName, flag, mode);
    if (fd != NSTACKX_INVALID_FD) {
        NSTACKX_ATOM_FETCH_INC(&g_dFileOpenFdCount);
    }
#endif
    return fd;
}

static int32_t DFileCloseFdCallback(int32_t fd)
{
    int32_t ret = NSTACKX_EFAILED;
#ifndef BUILD_FOR_WINDOWS
    ret = g_dFileCloseFd(fd);
    if (ret == 0) {
        if (NSTACKX_ATOM_FETCH(&g_dFileOpenFdCount) == 0 || NSTACKX_ATOM_FETCH_DEC(&g_dFileOpenFdCount) == 1) {
            if (pthread_cond_signal(&g_countZero) != 0) {
                DFILE_LOGE(TAG, "cond signal failed, errno %d", errno);
                ret = NSTACKX_EFAILED;
            }
        }
    }
#endif
    return ret;
}

int32_t DFileOpenFd(DFileSession *session, const char *fileName, int32_t flag, int32_t mode, int32_t platform)
{
    if (session != NULL && session->fileCallbacks.dfileOpen != NULL) {
        int32_t fd = session->fileCallbacks.dfileOpen(fileName, flag, mode);
        if (fd != NSTACKX_INVALID_FD) {
            NSTACKX_ATOM_FETCH_INC(&session->sessionOpenFdCount);
        } else {
            DFILE_LOGW(TAG, "dfile session open fd callback, flag:%d mode:%d platform:%d", flag, mode, platform);
        }
        return fd;
    }
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (g_dFileOpenFd != NULL && g_dFileCloseFd != NULL) {
        DFILE_LOGI(TAG, "dfile open fd callback, flag:%d mode:%d platform:%d", flag, mode, platform);
        int32_t fd = DFileOpenFdCallback(fileName, flag, mode);
        if (PthreadMutexUnlock(&g_countLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
            return NSTACKX_EFAILED;
        }
        return fd;
    }
    if (PthreadMutexUnlock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
#endif
    if (!session->isMultiPathMtp) {
        DFILE_LOGI(TAG, "dfile open fd local, flag:%d mode:%d platform:%d", flag, mode, platform);
    }
    if (platform) {
        return open(fileName, flag);
    }
    return open(fileName, flag, mode);
}

int32_t DFileCloseFd(DFileSession *session, int32_t fd)
{
    int32_t ret;
    if (session != NULL && session->fileCallbacks.dfileClose != NULL) {
        ret = session->fileCallbacks.dfileClose(fd);
        if (ret == 0) {
            NSTACKX_ATOM_FETCH_DEC(&session->sessionOpenFdCount);
        } else {
            DFILE_LOGW(TAG, "dfile session close fd callback, fd:%d", fd);
        }
        return ret;
    }
#ifndef BUILD_FOR_WINDOWS
    if (PthreadMutexLock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (g_dFileOpenFd != NULL && g_dFileCloseFd != NULL) {
        DFILE_LOGI(TAG, "dfile close fd callback, fd:%d", fd);
        ret = DFileCloseFdCallback(fd);
        if (PthreadMutexUnlock(&g_countLock) != 0) {
            DFILE_LOGE(TAG, "Pthread mutex unlock failed");
            return NSTACKX_EFAILED;
        }
        return ret;
    }
    if (PthreadMutexUnlock(&g_countLock) != 0) {
        DFILE_LOGE(TAG, "Pthread mutex unlock failed");
        return NSTACKX_EFAILED;
    }
#endif
    if (!session->isMultiPathMtp) {
        DFILE_LOGI(TAG, "dfile close fd local, fd:%d", fd);
    }
    return close(fd);
}