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

#include <locale.h>

#include "nstackx_error.h"
#include "nstackx_dev.h"
#include "nstackx_log.h"
#include "nstackx_socket.h"
#include "nstackx_util.h"
#include "securec.h"

#define TAG "nStackXSocket"

void SocketModuleClean(void)
{
}

int32_t SocketModuleInit(void)
{
    char *locale = NULL;
    locale = setlocale(LC_ALL, "en_US.UTF-8");
    if (locale == NULL) {
        LOGW(TAG, "set locale failed");
    } else {
        LOGI(TAG, "current locale has been changed from %s to en_US.UTF-8", locale);
    }
    return NSTACKX_EOK;
}

int32_t SetSocketNonBlock(SocketDesc fd)
{
    int32_t flag;

    flag = fcntl(fd, F_GETFL, 0);
    if (flag < 0) {
        LOGE(TAG, "fcntl GETFL error");
        return NSTACKX_EFAILED;
    }

    if (fcntl(fd, F_SETFL, (unsigned int)flag | O_NONBLOCK) < 0) {
        LOGE(TAG, "fcntl SETFL error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t SocketOpInProgress(void)
{
    return errno == EINPROGRESS;
}

int32_t SocketOpWouldBlock(void)
{
    return errno == EAGAIN || errno == EWOULDBLOCK;
}
