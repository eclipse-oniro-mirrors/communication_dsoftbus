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
#include "udx_dss_source.h"
#include "udx_dss_ioctl.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS"

namespace Udx {

UdxDssSource::UdxDssSource(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                           OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxDssFilter(filterName, obj, handle), m_thread(nullptr)
{}

UdxDssSource::~UdxDssSource()
{
    UDX_INFO("[UdxDssSource] ~UdxDssSource destruct");
    SetCurStatus(UdxStatus::Stopped);
    if (m_thread) {
        m_thread->join();
        m_thread = nullptr;
    }
}

int UdxDssSource::DiscardBuffersInQueue()
{
    auto outputBufferQueue = GetOutputBufferQueue();
    if (!outputBufferQueue) {
        UDX_ERR("[UdxDssSource] DiscardBuffersInQueue: failed to get ouput buffer queue");
        return -1;
    }
    UdxBufferRef buffer = outputBufferQueue->GetBufferFromWorkQueue();
    while (!(buffer == nullptr)) {
        outputBufferQueue->ReturnBufferToBufferPool(buffer);
        buffer = outputBufferQueue->GetBufferFromWorkQueue();
    }
    return 0;
}

int UdxDssSource::GetDssSize()
{
    return 0;
}

int UdxDssSource::doPrepare()
{
    auto outputBufferQueue = GetOutputBufferQueue();
    if (!outputBufferQueue) {
        UDX_ERR("[UdxDssSource] doPrepare: failed to get ouput buffer queue");
        return -1;
    }
    return 0;
}

int UdxDssSource::doStart()
{
    if (GetDssSize()) {
        return -1;
    }
    return 0;
}

int UdxDssSource::doResume()
{
    m_condition.notify_one();
    return 0;
}

} // namespace Udx
