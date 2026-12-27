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

#ifndef FILLP_POLL_H
#define FILLP_POLL_H

#include "fillptypes.h"
#include "nstackx_poll.h"

typedef struct {
    PollFD *fds; /* fd array */
    FILLP_UINT32 real; /* real fd array size */
    FILLP_UINT32 used; /* used num */
    FILLP_UINT32 max; /* max num */
    FILLP_BOOL curFdHasError;
} PollManager;

PollManager *FillpCreatePoll(FILLP_UINT32 max);
void FillpDestroyPoll(PollManager *poll);
void FillpJoinPoll(PollManager *poll, FILLP_INT fd, FILLP_INT16 events);
void FillpLeavePoll(PollManager *poll, FILLP_INT fd);
FILLP_INT FillpPoll(PollManager *poll, FILLP_INT32 timeout);
FILLP_BOOL FillpCanRead(PollManager *poll, FILLP_INT fd);
FILLP_BOOL FillpCanWrite(PollManager *poll, FILLP_INT fd);
FILLP_BOOL FillpPollGetError(FILLP_CONST PollManager *poll);

#endif
