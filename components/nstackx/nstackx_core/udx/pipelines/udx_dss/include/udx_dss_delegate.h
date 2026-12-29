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

#ifndef UDX_DSS_DELEGATE_H
#define UDX_DSS_DELEGATE_H

#include "udx_dss.h"

namespace Udx {

using UdxDssDelegateHandler = std::shared_ptr<class UdxDssDelegate>;
using UdxDssServiceHandler = std::shared_ptr<UdxDssFilter>;

class UdxDssDelegate {
public:
    template <typename T>
    static UdxDssDelegateHandler CreateDelegate()
    {
        return std::make_shared<T>();
    };

    virtual ~UdxDssDelegate() = default;

    virtual void OnReceiveResponse(UdxDssServiceHandler task, const std::string &response) = 0;
    virtual void OnError(UdxDssServiceHandler task, const std::string &error) = 0;
};

} // namespace Udx

#endif  // UDX_DSS_DELEGATE_H