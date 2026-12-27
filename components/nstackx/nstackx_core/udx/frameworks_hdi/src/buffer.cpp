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

#include "buffer.h"
#include "udx_log.h"
#include "udx_manager.h"

namespace Udx {

std::shared_ptr<UdxBuffer> DftAllocFunc(size_t size, AllocBufferFlag flags)
{
    auto manager = GetManager();
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return nullptr;
    }
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBuffer> bufferObj;
    OHOS::HDI::Udx::V1_0::UdxBuffer bufferHandle;
    OHOS::HDI::Udx::V1_0::UdxBufferFlag flag = flags == UDX_BUFFER_FLAG_UNCACHED
                                                   ? OHOS::HDI::Udx::V1_0::UdxBufferFlag::UDX_BUFFER_FLAG_UNCACHED
                                                   : OHOS::HDI::Udx::V1_0::UdxBufferFlag::UDX_BUFFER_FLAG_CACHED;
    int ret = manager->AllocUdxBuffer(size, flag, bufferObj, bufferHandle);
    if (ret != HDF_SUCCESS || bufferObj == nullptr) {
        UDX_ERR("Alloc udx buffer failed, ret:%d\n", ret);
        return nullptr;
    }
    return std::make_shared<UdxBuffer>(bufferObj, bufferHandle);
}

AllocFunc UdxBufferAllocator::allocFunc = DftAllocFunc;
bool UdxBufferAllocator::SetUdxBufferAllocator(AllocFunc allocF)
{
    if (allocF == nullptr) {
        return false;
    }
    UdxBufferAllocator::allocFunc = allocF;
    return true;
}
std::shared_ptr<UdxBuffer> UdxBufferAllocator::Alloc(size_t size, AllocBufferFlag flags)
{
    return allocFunc(size, flags);
}

UdxBuffer::UdxBuffer(OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxBuffer> obj, OHOS::HDI::Udx::V1_0::UdxBuffer handle)
    : bufferObj(obj), bufferHandle(handle), bufferAddr(nullptr)
{
    manager = GetManager();
}

UdxBuffer::~UdxBuffer()
{
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return;
    }
    int ret = manager->FreeUdxBuffer(bufferHandle);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("Free udx buffer failed, ret:%d\n", ret);
    }

    bufferObj = nullptr;
}

size_t UdxBuffer::GetBufferSize()
{
    return bufferHandle.bufferSize;
}

void *UdxBuffer::Map()
{
    int ret = bufferObj->Lock(bufferAddr);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("Map udx buffer failed, ret:%d, bufferId:%d\n", ret, bufferHandle.bufferId);
        return nullptr;
    }
    return bufferAddr;
}

void UdxBuffer::UnMap()
{
    UDX_DEBUG("unmap %d\n", bufferHandle.bufferId);
    int ret = bufferObj->Unlock();
    if (ret != HDF_SUCCESS) {
        UDX_ERR("Unmap udx buffer failed, ret:%d, bufferId:%d\n", ret, bufferHandle.bufferId);
    }
    bufferAddr = nullptr;
}

const OHOS::HDI::Udx::V1_0::UdxBuffer &UdxBuffer::GetBufferHandle()
{
    return bufferHandle;
}

}  // namespace Udx
