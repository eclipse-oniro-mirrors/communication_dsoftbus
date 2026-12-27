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

#include "sys_poll.h"
#include "nstackx_poll.h"

int32_t NStackPollScan(PollFD *fds, uint32_t nfds, int32_t timeout)
{
    return poll(fds, nfds, timeout);
}

void NStackPollInitFD(PollFD *pfd, int32_t fd, int16_t events)
{
    pfd->fd = fd;
    pfd->events = events;
    pfd->revents = 0;
}

void NStackPollResetEvents(PollFD *pfd, int16_t events)
{
    pfd->events = events;
}

bool NStackPollCanRead(const PollFD *fd)
{
    return (fd->revents & NSTACK_POLLIN) != 0;
}

bool NStackPollCanWrite(const PollFD *fd)
{
    return (fd->revents & NSTACK_POLLOUT) != 0;
}

bool NStackPollGetError(const PollFD *fd)
{
    return (fd->revents & (NSTACK_POLLERR | NSTACK_POLLHUP | NSTACK_POLLNVAL)) != 0;
}

uint16_t NStackPollGetRevent(const PollFD *fd)
{
    return (uint16_t)fd->revents;
}

int32_t NStackPollGetFD(const PollFD *fd)
{
    return fd->fd;
}
