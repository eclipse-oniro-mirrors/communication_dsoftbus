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
#include "udx_dss_ioctl.h"
#include "udx_dss_sink.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS"

namespace Udx {

UdxDssSink::UdxDssSink(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                       OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxDssFilter(filterName, obj, handle), m_thread(nullptr)
{}

UdxDssSink::~UdxDssSink()
{
    UDX_INFO("[UdxDssSink] ~UdxDssSink destruct");
    SetCurStatus(UdxStatus::Stopped);
    if (m_thread) {
        m_thread->join();
        m_thread = nullptr;
    }
}

int UdxDssSink::DiscardBuffersInQueue()
{
    auto inputBufferQueue = GetInputBufferQueue();
    if (!inputBufferQueue) {
        UDX_ERR("[UdxDssSink] DiscardBuffersInQueue: failed to get input buffer queue");
        return -1;
    }
    UdxBufferRef buffer = inputBufferQueue->GetBufferFromWorkQueue();
    while (!(buffer == nullptr)) {
        inputBufferQueue->ReturnBufferToBufferPool(buffer);
        buffer = inputBufferQueue->GetBufferFromWorkQueue();
    }
    return 0;
}

int UdxDssSink::doPrepare()
{
    auto inputBufferQueue = GetInputBufferQueue();
    if (!inputBufferQueue) {
        UDX_ERR("[UdxDssSink] doPrepare: failed to get input buffer queue");
        return -1;
    }
    return 0;
}

int UdxDssSink::doStart()
{
    return 0;
}

int UdxDssSink::doResume()
{
    m_condition.notify_one();
    return 0;
}

} // namespace Udx
