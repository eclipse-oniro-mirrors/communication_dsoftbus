/*
 * Copyright (c) 2019~2026 Huawei Device Co., Ltd.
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

#include <locale.h>

#include "nstackx_error.h"
#include "nstackx_dev.h"
#include "nstackx_log.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "securec.h"

#define WSA_MAJOR 2
#define WSA_MINOR 2

#define TAG "nStackXSocket"

void SocketModuleClean(void)
{
    timeEndPeriod(1);
    WSACleanup();
}

int32_t SocketModuleInit(void)
{
    char *locale = NULL;
    locale = setlocale(LC_ALL, "en_US.UTF-8");
    if (locale == NULL) {
        LOGE(TAG, "set locale failed");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "current locale has been changed from %s to en_US.UTF-8", locale);
    WSADATA wsaData;
    int32_t err = WSAStartup(MAKEWORD(WSA_MAJOR, WSA_MINOR), &wsaData);
    if (err != 0) {
        LOGE(TAG, "WSAStartUp failed %d", err);
        return NSTACKX_EFAILED;
    }
    timeBeginPeriod(1);
    return NSTACKX_EOK;
}

int32_t SetSocketNonBlock(SocketDesc fd)
{
    int err;
    unsigned long mode = 1;

    err = ioctlsocket(fd, FIONBIO, &mode);
    if (err != 0) {
        LOGE(TAG, "ioctlsocket failed %d", GetErrno());
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static inline int32_t IsSocketValid(const Socket *s)
{
    return !(s == NULL || s->protocol != NSTACKX_PROTOCOL_UDP);
}

int32_t SocketSendEx(const Socket *s, uint16_t mss, const struct iovec *iov, uint32_t cnt)
{
    int32_t ret = 0;

    if (!IsSocketValid(s)) {
        LOGE(TAG, "invalid socket input\n");
        return ret;
    }

    for (uint32_t i = 0; i < cnt; i++) {
        int32_t err = SocketSend(s, iov[i].iov_base, iov[i].iov_len);
        if (err < 0) {
            break;
        }
        ret += err;
    }
    return ret;
}

int32_t SocketOpInProgress(void)
{
    return WSAGetLastError() == WSAEWOULDBLOCK;
}

int32_t SocketOpWouldBlock(void)
{
    return WSAGetLastError() == WSAEWOULDBLOCK;
}

int32_t ZeroCopyIoPending(void)
{
    return (WSAGetLastError() == ERROR_IO_PENDING) || (WSAGetLastError() == WSA_IO_PENDING);
}

