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

#include "nstackx_dfile_session.h"
#include "nstackx_log.h"
#include "nstackx_poll.h"

#define TAG "nStackXDFile"

int32_t WaitSocketEvent(const DFileSession *session, SocketDesc fd, uint32_t timeoutMs,
    uint8_t *canRead, uint8_t *canWrite)
{
    PollFD pollFds[PIPE_FD_NUM];
    int32_t nfds = 0;
    int16_t sockEvents = 0;

    if (canRead != NULL) {
        *canRead = NSTACKX_FALSE;
        sockEvents = (int16_t)(sockEvents | NSTACK_POLLIN);
    }
    if (canWrite != NULL) {
        *canWrite = NSTACKX_FALSE;
        sockEvents = (int16_t)((uint16_t)sockEvents | NSTACK_POLLOUT);
    }
    NStackPollInitFD(&pollFds[nfds], fd, sockEvents);
    nfds++;
    if (session != NULL) {
        /*
         * Monitoring receiverPipe, so that poll will got unblock either by incoming packet, or by receiverPipe when
         * calling NSTACKX_DFileClose().
         */
        NStackPollInitFD(&pollFds[nfds], session->receiverPipe[PIPE_OUT], NSTACK_POLLIN);
        nfds++;
    }

    int32_t ret = NStackPollScan(pollFds, (uint32_t)nfds, (int32_t)timeoutMs);
    if (ret < 0) {
        if (errno == EINTR) {
            return NSTACKX_EOK;
        }
        return NSTACKX_EFAILED;
    }

    if (ret == 0) {
        return NSTACKX_EOK;
    }
    if (canRead != NULL && (NStackPollCanRead(&pollFds[0]) || NStackPollGetError(&pollFds[0]))) {
        *canRead = NSTACKX_TRUE;
    }
    if (canWrite != NULL && (NStackPollCanWrite(&pollFds[0]) || NStackPollGetError(&pollFds[0]))) {
        *canWrite = NSTACKX_TRUE;
    }
    return NSTACKX_EOK;
}