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
#include "udx_dss_ioctl.h"
#include "udx_dss_filter.h"
#include "udx_dss_filter_factory.h"

namespace Udx {

UdxDssFilterFactory::UdxDssFilterFactory()
    : m_filterType(UDX_DSS_FILTER_NAME), m_serviceName(UDX_DSS_SERVICE_DEV)
{}

UdxDssFilterFactory::~UdxDssFilterFactory()
{}

std::shared_ptr<UdxFilterBase> UdxDssFilterFactory::CreateFilter(
    const std::string &filterTyp, const std::string &filterName)
{
    if (filterTyp == m_filterType) {
        OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> filterObj;
        OHOS::HDI::Udx::V1_0::UdxFilter filterHandle;
        AllocFilterByHDI(m_serviceName, filterObj, filterHandle);
        auto filter = std::make_shared<UdxDssFilter>(filterName, filterObj, filterHandle);
        return filter;
    }
    return nullptr;
}

std::vector<std::string> UdxDssFilterFactory::GetSupportFilterType()
{
    return {UDX_DSS_FILTER_NAME};
}

std::string UdxDssFilterFactory::GetServiceName()
{
    return m_serviceName;
}

ADD_FILTER_FACTORY(UdxDssFilterFactory);

} // namespace Udx
