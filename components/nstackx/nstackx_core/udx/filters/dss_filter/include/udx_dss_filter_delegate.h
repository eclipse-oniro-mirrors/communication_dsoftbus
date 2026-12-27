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

#ifndef UDX_DSS_FILTER_DELEGATE_H
#define UDX_DSS_FILTER_DELEGATE_H

#include <functional>
#include <string>

namespace Udx {

struct UdxDssFilterResponse {
    uint32_t msgSize; // 消息头+消息体，单位：字节 sizeof(KernelMsg) + sizeof(Msg)
    uint32_t msgType;
    char data[];
};

struct UdxDssFilterDelegate {
    std::function<int(void *, int)> DssReportMsg;
public:
    static std::shared_ptr<UdxDssFilterDelegate> CreateDelegate()
    {
        return std::make_shared<UdxDssFilterDelegate>();
    }
};

} // namespace Udx

#endif  // UDX_DSS_FILTER_DELEGATE_H