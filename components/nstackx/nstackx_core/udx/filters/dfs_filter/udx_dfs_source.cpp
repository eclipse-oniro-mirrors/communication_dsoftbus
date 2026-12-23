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
#include <vector>
#include <unistd.h>
#include <linux/dma-heap.h>
#include "udx_dfs_source.h"
#include "udx_dfs_ioctl.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DFS"

namespace Udx {

UdxDfsSource::UdxDfsSource(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                           OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxDfsFilter(filterName, obj, handle), m_thread(nullptr), m_dfsSize(0), m_dfsOffset(0)
{}

UdxDfsSource::~UdxDfsSource()
{
    UDX_INFO("[UdxDfsSource] ~UdxDfsSource destruct");
    SetCurStatus(UdxStatus::Stopped);
    if (m_thread) {
        m_thread->join();
        m_thread = nullptr;
    }
}

int UdxDfsSource::DiscardBuffersInQueue()
{
    auto outputBufferQueue = GetOutputBufferQueue();
    if (!outputBufferQueue) {
        UDX_ERR("[UdxDfsSource] DiscardBuffersInQueue: failed to get ouput buffer queue");
        return -1;
    }
    UdxBufferRef buffer = outputBufferQueue->GetBufferFromWorkQueue();
    while (!(buffer == nullptr)) {
        outputBufferQueue->ReturnBufferToBufferPool(buffer);
        buffer = outputBufferQueue->GetBufferFromWorkQueue();
    }
    return 0;
}

int UdxDfsSource::GetDfsSize()
{
    auto dfsPath = GetDfsPath();
    std::fstream dfs(dfsPath, std::ios::in | std::ios::binary);
    if (!dfs.is_open()) {
        UDX_ERR("[UdxDfsSource] GetDfsSize: failed to open dfs: %s", dfsPath.c_str());
        return -1;
    }

    dfs.seekg(0, std::ios::end);
    m_dfsSize = dfs.tellg();

    dfs.close();
    return 0;
}

int UdxDfsSource::doPrepare()
{
    auto outputBufferQueue = GetOutputBufferQueue();
    if (!outputBufferQueue) {
        UDX_ERR("[UdxDfsSource] doPrepare: failed to get ouput buffer queue");
        return -1;
    }

    return 0;
}

int UdxDfsSource::doStart()
{
    return 0;
}

int UdxDfsSource::doResume()
{
    m_condition.notify_one();
    return 0;
}

void UdxDfsSource::WriteFromDfsToBuffer()
{
    size_t bufferSize = 0;
    size_t remainSize = 0;
    size_t writeSize = 0;
    auto dfsPath = GetDfsPath();
    auto delegate = GetDelegate();

    std::fstream dfs(dfsPath, std::ios::in | std::ios::binary);
    if (!dfs.is_open()) {
        UDX_ERR("[UdxDfsSource] WriteFromDfsToBuffer: failed to open dfs: %s", dfsPath.c_str());
        return;
    }

    dfs.seekg(m_dfsOffset, std::ios::beg);

    auto outputBufferQueue = GetOutputBufferQueue();
    if (!outputBufferQueue) {
        UDX_ERR("[UdxDfsSource] WriteFromDfsToBuffer: failed to get output buffer queue");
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

        UdxBufferRef buffer = outputBufferQueue->GetBufferFromBufferPool();
        bufferSize = buffer.GetCapacity();
        remainSize = m_dfsSize - m_dfsOffset;
        writeSize = bufferSize;

        if (bufferSize >= remainSize) {
            buffer.SetLastPackage(true);
            writeSize = remainSize;
        } else {
            buffer.SetLastPackage(false);
        }

        dfs.read((char *)buffer.Map(), writeSize);
        buffer.SetSize(writeSize);
        m_dfsOffset += writeSize;

        outputBufferQueue->ReturnBufferToWorkQueue(buffer);
    } while (GetCurStatus() != UdxStatus::Stopped && m_dfsSize - m_dfsOffset > 0);

    dfs.close();

    if (delegate != nullptr && delegate->DfsWriteDoneCB != nullptr) {
        delegate->DfsWriteDoneCB(dfsPath);
    }
}

} // namespace Udx
