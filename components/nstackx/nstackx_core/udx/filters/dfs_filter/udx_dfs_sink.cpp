/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#include <iostream>
#include <fstream>
#include <unistd.h>
#include <linux/dma-heap.h>
#include "udx_dfs_ioctl.h"
#include "udx_dfs_sink.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DFS"

namespace Udx {

UdxDfsSink::UdxDfsSink(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                       OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxDfsFilter(filterName, obj, handle), m_thread(nullptr), m_dfsOffset(0)
{}

UdxDfsSink::~UdxDfsSink()
{
    UDX_INFO("[UdxDfsSink] ~UdxDfsSink destruct");
    SetCurStatus(UdxStatus::Stopped);
    if (m_thread) {
        m_thread->join();
        m_thread = nullptr;
    }
}

int UdxDfsSink::DiscardBuffersInQueue()
{
    auto inputBufferQueue = GetInputBufferQueue();
    if (!inputBufferQueue) {
        UDX_ERR("[UdxDfsSink] DiscardBuffersInQueue: failed to get input buffer queue");
        return -1;
    }
    UdxBufferRef buffer = inputBufferQueue->GetBufferFromWorkQueue();
    while (!(buffer == nullptr)) {
        inputBufferQueue->ReturnBufferToBufferPool(buffer);
        buffer = inputBufferQueue->GetBufferFromWorkQueue();
    }
    return 0;
}

int UdxDfsSink::doPrepare()
{
    auto inputBufferQueue = GetInputBufferQueue();
    if (!inputBufferQueue) {
        UDX_ERR("[UdxDfsSink] doPrepare: failed to get input buffer queue");
        return -1;
    }
    return 0;
}

int UdxDfsSink::doStart()
{
    return 0;
}

int UdxDfsSink::doResume()
{
    m_condition.notify_one();
    return 0;
}

void UdxDfsSink::WriteFromBufferToDfs()
{
    bool isLastBuffer = false;
    bool isErrorBuffer = false;
    auto dfsPath = GetDfsPath();
    auto delegate = GetDelegate();

    std::fstream dfs(dfsPath, std::ios::out | std::ios::binary);
    if (!dfs.is_open()) {
        return;
    }
    dfs.seekg(m_dfsOffset, std::ios::beg);

    auto inputBufferQueue = GetInputBufferQueue();
    if (!inputBufferQueue) {
        UDX_ERR("[UdxDfsSink] WriteFromBufferToDfs: failed to get input buffer queue");
        dfs.close();
        return;
    }

    do {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_condition.wait(
            lock, [this] { return GetCurStatus() != UdxStatus::Paused || GetCurStatus() == UdxStatus::Stopped; });
        if (GetCurStatus() == UdxStatus::Stopped) {
            break;
        }
        UdxBufferRef buffer = inputBufferQueue->GetBufferFromWorkQueue();
        isLastBuffer = buffer.IsLastPackage();
        isErrorBuffer = buffer.IsErrorPackage();
        size_t writeSize = buffer.GetSize();
        if (writeSize > 0) {
            dfs.write((const char *)buffer.Map(), writeSize);
            m_dfsOffset += writeSize;
        }
        inputBufferQueue->ReturnBufferToBufferPool(buffer);
    } while (GetCurStatus() != UdxStatus::Stopped && !isLastBuffer);
    dfs.close();

    if (!isLastBuffer) {
        UDX_ERR("[UdxDfsSink] WriteFromBufferToDfs: data recv is interrupted. dfs: %s", dfsPath.c_str());
    }
    if (isErrorBuffer) {
        UDX_ERR("[UdxDfsSink] WriteFromBufferToDfs: invalide buffer received");
    }
    if (delegate != nullptr && delegate->DfsWriteDoneCB != nullptr) {
        delegate->DfsWriteDoneCB(dfsPath);
    }
}

} // namespace Udx
