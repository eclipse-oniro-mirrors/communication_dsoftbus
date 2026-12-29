/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

/*
 */

#ifndef NSTACKX_POLL_H
#define NSTACKX_POLL_H

#include "sys_poll.h"

#ifdef __cplusplus
extern "C" {
#endif

NSTACKX_EXPORT int32_t NStackPollScan(PollFD *fds, uint32_t nfds, int32_t timeout);
NSTACKX_EXPORT void NStackPollInitFD(PollFD *pfd, int32_t fd, int16_t events);
NSTACKX_EXPORT void NStackPollResetEvents(PollFD *pfd, int16_t events);
NSTACKX_EXPORT bool NStackPollCanRead(const PollFD *fd);
NSTACKX_EXPORT bool NStackPollCanWrite(const PollFD *fd);
NSTACKX_EXPORT bool NStackPollGetError(const PollFD *fd);
NSTACKX_EXPORT uint16_t NStackPollGetRevent(const PollFD *fd);
NSTACKX_EXPORT int32_t NStackPollGetFD(const PollFD *fd);

#ifdef __cplusplus
}
#endif

#endif
