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

#ifndef UDX_DFS_SINK_H
#define UDX_DFS_SINK_H

#include <thread>
#include <mutex>
#include <condition_variable>
#include <memory>
#include "udx_dfs_filter.h"

#define UDX_DFS_SINK_NAME "udx_dfs_sink"

namespace Udx {

class UdxDfsSink : public UdxDfsFilter {
public:
    UdxDfsSink(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
         OHOS::HDI::Udx::V1_0::UdxFilter& handle);
    virtual ~UdxDfsSink();

    int DiscardBuffersInQueue();

protected:
    int doPrepare() override;
    int doStart() override;
    int doResume() override;

private:
    void WriteFromBufferToDfs();

private:
    std::unique_ptr<std::thread> m_thread;
    std::mutex m_mutex;
    std::condition_variable m_condition;
    size_t m_dfsOffset;
};

} // namespace Udx

#endif  // UDX_DFS_SINK_H