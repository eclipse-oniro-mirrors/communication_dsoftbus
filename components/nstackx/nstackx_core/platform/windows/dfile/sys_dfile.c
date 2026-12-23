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

#include "nstackx_dfile_session.h"
#include "nstackx_log.h"

#define TAG "nStackXDFile"

int32_t CheckFdSetSize(SocketDesc sock)
{
    return NSTACKX_EOK;
}

int32_t CreateReceiverPipe(DFileSession *session)
{
    session->receiverPipe[PIPE_OUT] = INVALID_PIPE_DESC;
    session->receiverPipe[PIPE_IN] = INVALID_PIPE_DESC;
    return NSTACKX_EOK;
}

void NotifyPipeEvent(const DFileSession *session)
{
}

int32_t NSendFile(BlockFrame *block, SOCKET tofd, HANDLE fromfd, int64_t offset, size_t count)
{
    (void)block;
    LARGE_INTEGER fileOffSet = { 0 };
    fileOffSet.QuadPart = offset;
    if (SetFilePointerEx(fromfd, fileOffSet, &fileOffSet, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        LOGE(TAG, "SetFilePointerEx error");
        return NSTACKX_EFAILED;
    }

    int32_t ret = TransmitFile(tofd, fromfd, count, 0, NULL, NULL, TF_USE_KERNEL_APC);
    if (ret != TRUE && !ZeroCopyIoPending()) {
        LOGE(TAG, "TransmitFile function failed with error: %ld, count %d, offset %d",
            WSAGetLastError(), count, offset);
        return NSTACKX_EFAILED;
    }

    return count;
}
