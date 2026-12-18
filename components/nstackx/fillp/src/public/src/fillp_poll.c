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

#include "fillp_poll.h"
#include "fillp_function.h"
#include "securec.h"
#include "securectype.h"
#include "log.h"
#include "utils.h"

#define DEFAULT_POLL_FDS 32

PollManager *FillpCreatePoll(FILLP_UINT32 max)
{
    PollManager *poll = FILLP_CALLOC(1, sizeof(PollManager));
    if (poll != FILLP_NULL_PTR) {
        poll->used = 0;
        poll->max = max;
        poll->real = UTILS_MIN(max, DEFAULT_POLL_FDS);
        poll->fds = FILLP_MALLOC(poll->real * sizeof(PollFD));
        if (poll->fds == FILLP_NULL_PTR) {
            FILLP_FREE(poll);
            return FILLP_NULL_PTR;
        }
    }

    return poll;
}

void FillpDestroyPoll(PollManager *poll)
{
    FILLP_FREE(poll->fds);
    FILLP_FREE(poll);
}

static PollFD *BinaryFindPollFD(PollManager *poll, FILLP_INT fd)
{
    if (poll->used == 0) {
        return FILLP_NULL_PTR;
    }

    FILLP_INT mfd;
    FILLP_INT mid;
    FILLP_INT left = 0;
    FILLP_INT right = (FILLP_INT)poll->used - 1;
    while (left <= right) {
        mid = (left + right) / 2;
        mfd = NStackPollGetFD(&poll->fds[mid]);
        if (fd > mfd) {
            left = mid + 1;
        } else if (fd < mfd) {
            right = mid - 1;
        } else {
            return &poll->fds[mid];
        }
    }

    return FILLP_NULL_PTR;
}

static void BinaryInsertPollFD(PollManager *poll, FILLP_INT fd, FILLP_INT16 events)
{
    PollFD *pfd;
    if (poll->used == 0 || fd > NStackPollGetFD(&poll->fds[poll->used - 1])) {
        pfd = &poll->fds[poll->used];
        goto DONE;
    }

    FILLP_INT mfd;
    FILLP_INT mid;
    FILLP_INT left = 0;
    FILLP_INT right = (FILLP_INT)poll->used - 1;
    while (left <= right) {
        mid = (left + right) / 2;
        mfd = NStackPollGetFD(&poll->fds[mid]);
        if (fd < mfd) {
            right = mid - 1;
        } else {
            left = mid + 1;
        }
    }

    if (memmove_s(&poll->fds[left + 1], ((FILLP_INT)poll->real - left - 1) * (FILLP_INT)sizeof(PollFD),
        &poll->fds[left], ((FILLP_INT)poll->used - left) * (FILLP_INT)sizeof(PollFD)) != EOK) {
        FILLP_LOGERR("memmove_s failed");
        return;
    }

    pfd = &poll->fds[left];

DONE:
    NStackPollInitFD(pfd, fd, events);
    poll->used++;
}

static FILLP_BOOL ExpandPollFDArray(PollManager *poll)
{
    FILLP_UINT32 real = poll->real;
    if (poll->max - real > real) {
        real += real;
    } else {
        real = poll->max;
    }

    FILLP_LOGINF("Expand fd array, old %u new %u", poll->real, real);

    PollFD *fds = FILLP_MALLOC(real * sizeof(PollFD));
    if (fds == FILLP_NULL_PTR) {
        FILLP_LOGERR("Expand fd array failed");
        return FILLP_FALSE;
    }

    if (memcpy_s(fds, real * sizeof(PollFD), poll->fds, poll->real * sizeof(PollFD)) != EOK) {
        FILLP_LOGERR("memcpy_s failed");
        FILLP_FREE(fds);
        return FILLP_FALSE;
    }

    FILLP_FREE(poll->fds);
    poll->real = real;
    poll->fds = fds;
    return FILLP_TRUE;
}

void FillpJoinPoll(PollManager *poll, FILLP_INT fd, FILLP_INT16 events)
{
    FILLP_LOGDBG("Join poll, fd %d", fd);
    PollFD *pfd = BinaryFindPollFD(poll, fd);
    if (pfd != FILLP_NULL_PTR) {
        FILLP_LOGDBG("Reset poll events, fd %d", fd);
        NStackPollResetEvents(pfd, events);
        return;
    }

    if (poll->used == poll->max) {
        FILLP_LOGERR("Over limit, fd %d limit %u", fd, poll->max);
        return;
    }

    /* used all fds, expand fd array */
    if (poll->used == poll->real) {
        if (!ExpandPollFDArray(poll)) {
            return;
        }
    }

    BinaryInsertPollFD(poll, fd, events);
}

void FillpLeavePoll(PollManager *poll, FILLP_INT fd)
{
    FILLP_LOGDBG("Leave poll, fd %d", fd);
    PollFD *pfd = BinaryFindPollFD(poll, fd);
    if (pfd == FILLP_NULL_PTR) {
        FILLP_LOGDBG("Not found, fd %d", fd);
        return;
    }

    FILLP_UINT32 index = (FILLP_UINT32)((FILLP_UPTR)pfd - (FILLP_UPTR)poll->fds) / sizeof(PollFD);
    /* erase from tail */
    if (index == (poll->used - 1)) {
        goto ERASE;
    }

    if (memmove_s(&poll->fds[index], (poll->used - index) * sizeof(PollFD), &poll->fds[index + 1],
        (poll->used - index - 1U) * sizeof(PollFD)) != EOK) {
        FILLP_LOGERR("memmove_s failed");
        return;
    }

ERASE:
    poll->used--;
}

FILLP_INT FillpPoll(PollManager *poll, FILLP_INT32 timeout)
{
    return NStackPollScan(poll->fds, poll->used, timeout);
}

FILLP_BOOL FillpCanRead(PollManager *poll, FILLP_INT fd)
{
    poll->curFdHasError = FILLP_FALSE;
    PollFD *pfd = BinaryFindPollFD(poll, fd);
    if (pfd != FILLP_NULL_PTR) {
        poll->curFdHasError = NStackPollGetError(pfd);
        if (poll->curFdHasError) {
            FILLP_LOGERR("udp fd %d has poll error, revents: 0x%hx", fd, NStackPollGetRevent(pfd));
        }
        return NStackPollCanRead(pfd);
    }

    return FILLP_FALSE;
}

FILLP_BOOL FillpCanWrite(PollManager *poll, FILLP_INT fd)
{
    poll->curFdHasError = FILLP_FALSE;
    PollFD *pfd = BinaryFindPollFD(poll, fd);
    if (pfd != FILLP_NULL_PTR) {
        poll->curFdHasError = NStackPollGetError(pfd);
        if (poll->curFdHasError) {
            FILLP_LOGERR("udp fd %d has poll error, revents: 0x%hx", fd, NStackPollGetRevent(pfd));
        }
        return NStackPollCanWrite(pfd);
    }

    return FILLP_FALSE;
}

FILLP_BOOL FillpPollGetError(FILLP_CONST PollManager *poll)
{
    return poll->curFdHasError;
}