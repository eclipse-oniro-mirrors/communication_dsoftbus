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

#include "nstackx_util.h"

#ifndef _WIN32
#include <arpa/inet.h>
#endif
#include "nstackx_error.h"
#include "nstackx_log.h"
#include "nstackx_socket.h"
#include "nstackx_timer.h"

#include "securec.h"

#define TAG "nStackXUtil"

#ifndef UDP_SEGMENT
#define UDP_SEGMENT     103
#endif

#ifndef SOL_UDP
#define SOL_UDP         17
#endif

#define DEFAULT_UDP_MSS 1472
#define DEFAULT_UDP_MSS_V6 1452
#define DEFAULT_MAX_BUF 4096
#define IOV_CNT 2
#define UNSUPPORT_GSO 0

#define NSTACKX_INVALID_FD (-1)
#ifdef ABM_SWITCH
static uint32_t g_abmSwitchStatus = ABM_SWITCH_OFF;
#endif

int32_t CheckPathSeprator(const char *path)
{
    if (strlen(path) > 0 && path[strlen(path) - 1] == PATH_SEPARATOR) {
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

int32_t CheckFilenameSeprator(const char *fileName)
{
    if (strlen(fileName) > 0 && fileName[0] == PATH_SEPARATOR) {
        return NSTACKX_TRUE;
    }
    return NSTACKX_FALSE;
}

/*
 * return value 0 means the input dir is null or it's last char is PATH_SEPARATOR
 */
uint32_t GetFileNameLen(const char *dir)
{
    int32_t i;

    if (dir == NULL || strlen(dir) < 1 || dir[strlen(dir) - 1] == PATH_SEPARATOR) {
        LOGE(TAG, "Invalid input param");
        return 0;
    }

    int32_t dirLen = (int32_t)strlen(dir);
    for (i = dirLen - 1; i >= 0; i--) {
        if (dir[i] == PATH_SEPARATOR) {
            i++;
            break;
        }
        if (i == 0) {
            break;
        }
    }
    return (uint32_t)(dirLen - i);
}

int32_t GetFileName(const char *dir, char *name, uint32_t nameLen)
{
    uint32_t fileNameLen, startIdx;

    if (dir == NULL || name == NULL) {
        LOGE(TAG, "Invalid dir or name");
        return NSTACKX_EINVAL;
    }

    fileNameLen = GetFileNameLen(dir);
    if (fileNameLen == 0 || fileNameLen > nameLen) {
        LOGE(TAG, "Invalid fileNameLen dir");
        return NSTACKX_EINVAL;
    }
    startIdx = (uint32_t)(strlen(dir) - fileNameLen);
    if (strcpy_s(name, nameLen, dir + startIdx) != EOK) {
        LOGE(TAG, "strcpy_s name error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

#ifndef BUILD_FOR_WINDOWS
int SemTimedWait(sem_t *sem, struct timespec expire)
{
    struct timespec timeout;

    if (clock_gettime(CLOCK_REALTIME, &timeout) != NSTACKX_EOK) {
        LOGE(TAG, "clock_gettime fail");
        return NSTACKX_EFAILED;
    }

    timeout.tv_sec += expire.tv_sec;
    timeout.tv_nsec += expire.tv_nsec;
    if (timeout.tv_nsec >= NSEC_TICKS_PER_SEC) {
        timeout.tv_sec += 1;
        timeout.tv_nsec -= NSEC_TICKS_PER_SEC;
    }
    int ret = sem_timedwait(sem, &timeout);
    if (ret == NSTACKX_EFAILED) {
        if (GetErrno() == ETIMEDOUT || GetErrno() == EINTR) {
            return NSTACKX_EAGAIN;
        }
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static inline void SetupCmsg(struct cmsghdr *cm, uint16_t mss)
{
    cm->cmsg_level = SOL_UDP;
    cm->cmsg_type = UDP_SEGMENT;
    cm->cmsg_len = CMSG_LEN(sizeof(mss));
    *(uint16_t *)(void *)CMSG_DATA(cm) = mss;
}

static inline int32_t IsSocketValid(const Socket *s)
{
    return !(s == NULL || s->protocol != NSTACKX_PROTOCOL_UDP);
}

int32_t SocketSendEx(const Socket *s, uint16_t mss, const struct iovec *iov, uint32_t cnt)
{
    int32_t ret = NSTACKX_EFAILED;
    bool isIp4 = s->dstAddr.sin_family == AF_INET;
    char ctrl[CMSG_SPACE(sizeof(uint16_t))] = {0};
    struct msghdr mh;

    if (!IsSocketValid(s)) {
        LOGE(TAG, "invalid socket input\n");
        return ret;
    }

    mh.msg_name = (struct sockaddr *)&s->dstAddr;
    mh.msg_namelen = isIp4 ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);
    mh.msg_iov = (struct iovec *)iov;
    mh.msg_iovlen = (size_t)cnt;
    mh.msg_control = ctrl;
    mh.msg_controllen = sizeof(ctrl);
    mh.msg_flags = 0;

    SetupCmsg(CMSG_FIRSTHDR(&mh), mss);

    ret = (int32_t)sendmsg(s->sockfd, &mh, 0);
    if (ret <= 0) {
        ret = CheckSocketError();
    }

    return ret;
}
#endif

#ifdef ABM_SWITCH
void SetAbmSwitchStatus(uint32_t abmSwitchStatus)
{
    g_abmSwitchStatus = abmSwitchStatus;
    LOGD(TAG, "ABM_SWITCH, g_abmSwitchStatus is set to %u", abmSwitchStatus);
}
#endif

#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_DEVICE_L1)
static int32_t SendUdpSegment(const Socket *socket)
{
    char buf[DEFAULT_UDP_MSS] = {0};
    bool isIp4 = socket->dstAddr.sin_family == AF_INET;
    int32_t udpMss = isIp4 ? DEFAULT_UDP_MSS : DEFAULT_UDP_MSS_V6;
    struct iovec iov[IOV_CNT] = {
        {
            .iov_base = buf,
            .iov_len = udpMss,
        },
        {
            .iov_base = buf,
            .iov_len = udpMss,
        }
    };
    int err = SocketSendEx(socket, udpMss, iov, IOV_CNT);
    return (err == (IOV_CNT * udpMss)) ? NSTACKX_EOK : NSTACKX_EFAILED;
}

static int32_t LocalAddrBindAndGet(int32_t fd, struct sockaddr_in *sa)
{
    int32_t err;
    socklen_t len = sizeof(*sa);

    sa->sin_family = AF_INET;
    sa->sin_port = 0;
    sa->sin_addr.s_addr = inet_addr("127.0.0.1");
    err = bind(fd, (struct sockaddr *)sa, len);
    if (err != 0) {
        return NSTACKX_EFAILED;
    }

    err = getsockname(fd, (struct sockaddr *)sa, &len);
    if (err) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static int RecvUdpSegment(int32_t fd)
{
    ssize_t err;
    char buf[DEFAULT_MAX_BUF];

    err = recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
    if (err == DEFAULT_UDP_MSS) {
        err = recvfrom(fd, buf, sizeof(buf), 0, NULL, NULL);
        if (err == DEFAULT_UDP_MSS) {
            return NSTACKX_EOK;
        }
    }

    return NSTACKX_EFAILED;
}

static int CheckAddrGsoSupport(SocketDesc sockfd, const struct sockaddr_in *remoteIp)
{
    int32_t loopBackFd = NSTACKX_EFAILED;
    int32_t ret = NSTACKX_EFAILED;
    struct sockaddr_in localAddr = {0};
    Socket sock = {0};

    sock.protocol = NSTACKX_PROTOCOL_UDP;
    if (remoteIp == NULL) {
        loopBackFd = socket(AF_INET, SOCK_DGRAM, 0);
        if (loopBackFd < 0) {
            return NSTACKX_EFAILED;
        }
        if (LocalAddrBindAndGet(loopBackFd, &localAddr) != NSTACKX_EOK) {
            goto L_OUT;
        }
        sock.sockfd = loopBackFd;
        sock.dstAddr = localAddr;
    } else {
        sock.sockfd = sockfd;
        if (remoteIp->sin_family == AF_INET) {
            sock.dstAddr = *remoteIp;
        } else {
            sock.dstAddr6 = *(struct sockaddr_in6 *)remoteIp;
        }
    }

    ret = SendUdpSegment(&sock);
    if (ret != NSTACKX_EOK) {
        LOGE(TAG, "SendUdpSegment failed, ret %d", ret);
        goto L_OUT;
    }

    if (loopBackFd > 0) {
        ret = RecvUdpSegment(loopBackFd);
    }

L_OUT:
    if (loopBackFd > 0) {
        CloseSocketInner(loopBackFd);
    }
    return ret;
}
#endif

uint8_t UtilCheckGSOSupport(SocketDesc fd, struct sockaddr_in *remoteIp)
{
    uint8_t support = NSTACKX_FALSE;

#if !defined(BUILD_FOR_WINDOWS) && !defined(NSTACKX_DEVICE_L1)
    if (CheckAddrGsoSupport(0, NULL) == NSTACKX_EOK &&
        CheckAddrGsoSupport(fd, remoteIp) == NSTACKX_EOK) {
        support = NSTACKX_TRUE;
    }
#endif

    if (support == NSTACKX_TRUE) {
        LOGI(TAG, "kernel support UDP GSO");
    } else {
        LOGI(TAG, "kernel does not support UDP GSO");
    }
    return support;
}

#define UCHAR2_TO_UINT16(_buf) (((uint16_t)((_buf)[0]) << 8u) | (uint16_t)((_buf)[1]))

int32_t IpAddrAnonymousFormat(char *buf, size_t len, const struct sockaddr *addr, size_t addrLen)
{
    if (buf == NULL || len == 0 || addr == NULL) {
        return NSTACKX_EFAILED;
    }

    int32_t ret = NSTACKX_EFAILED;
    if (addr->sa_family == AF_INET && addrLen >= sizeof(struct sockaddr_in)) {
        uint32_t ip4 = ((const struct sockaddr_in *)addr)->sin_addr.s_addr;
        ret = snprintf_s(buf, len, len - 1, "%hhu.%hhu.%hhu.*",
            ((uint8_t *)&ip4)[0], ((uint8_t *)&ip4)[1], ((uint8_t *)&ip4)[2]); /* print the first 3 bytes */
    } else if (addr->sa_family == AF_INET6 && addrLen >= sizeof(struct sockaddr_in6)) {
        const uint8_t *ip6 = ((const struct sockaddr_in6 *)addr)->sin6_addr.s6_addr;
        ret = snprintf_s(buf, len, len - 1, "%x:%x:%x*:*:*:*:*:*",
            UCHAR2_TO_UINT16(ip6), UCHAR2_TO_UINT16(ip6 + 2), ip6[4]); /* print the first 5 bytes */
    }

    return ret;
}