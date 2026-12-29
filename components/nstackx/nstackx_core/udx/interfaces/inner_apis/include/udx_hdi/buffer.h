/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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
#ifndef __BUFFER_H__
#define __BUFFER_H__

#include "udx_manager.h"
#include "udx/v1_0/iudx_buffer.h"

namespace Udx {

class UdxBuffer {
public:
    UdxBuffer(OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBuffer> obj, OHOS::HDI::Udx::V1_0::UdxBuffer handle);
    virtual ~UdxBuffer();
    size_t GetBufferSize();
    virtual void *Map();
    virtual void UnMap();
    const OHOS::HDI::Udx::V1_0::UdxBuffer& GetBufferHandle();

private:
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBuffer> bufferObj;
    OHOS::HDI::Udx::V1_0::UdxBuffer bufferHandle;
    void *bufferAddr;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxManager> manager;
};

enum AllocBufferFlag {
    UDX_BUFFER_FLAG_UNCACHED = 0,
    UDX_BUFFER_FLAG_CACHED = 1,
};

typedef std::shared_ptr<UdxBuffer> (*AllocFunc)(size_t size, AllocBufferFlag flags);

class UdxBufferAllocator {
public:
    static bool SetUdxBufferAllocator(AllocFunc allocFunc);
    static std::shared_ptr<UdxBuffer> Alloc(size_t size, AllocBufferFlag flags);

private:
    static AllocFunc allocFunc;
};

}
#endif