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
#include "udx_dfs_ioctl.h"
#include "udx_dfs_sink_factory.h"

namespace Udx {

UdxDfsSinkFactory::UdxDfsSinkFactory()
    : m_filterType(UDX_DFS_SINK_NAME), m_serviceName(UDX_DFS_SERVICE_DEV)
{}

UdxDfsSinkFactory::~UdxDfsSinkFactory()
{}

std::shared_ptr<UdxFilterBase> UdxDfsSinkFactory::CreateFilter(
    const std::string &filterTyp, const std::string &filterName)
{
    if (filterTyp == m_filterType) {
        OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> filterObj;
        OHOS::HDI::Udx::V1_0::UdxFilter filterHandle;
        AllocFilterByHDI(m_serviceName, filterObj, filterHandle);
        auto filter = std::make_shared<UdxDfsSink>(filterName, filterObj, filterHandle);
        return filter;
    }
    return nullptr;
}

std::vector<std::string> UdxDfsSinkFactory::GetSupportFilterType()
{
    return {UDX_DFS_SINK_NAME};
}

std::string UdxDfsSinkFactory::GetServiceName()
{
    return m_serviceName;
}

ADD_FILTER_FACTORY(UdxDfsSinkFactory);

} // namespace Udx
