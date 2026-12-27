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

#include "filter_base.h"
#include "filter_msg.h"
#include "udx_log.h"
#include "udx_manager.h"

#include <securec.h>

#define UDX_SERVICE_PATH "/dev/udx_service"
namespace Udx {

class UdxMsgCbImpl : public OHOS::HDI::Udx::V1_0::IUdxMessageCallback {
public:
    explicit UdxMsgCbImpl(UdxFilterBase *f) : filter(f)
    {}
    int32_t OnUdxMessage(const void *msg)
    {
        const UdxMsg *udxMsg = static_cast<const UdxMsg *>(msg);
        filter->OnMessage(udxMsg->msgType, udxMsg->data, udxMsg->msgSize);
        return HDF_SUCCESS;
    }

private:
    UdxFilterBase *filter;
};

UdxFilterBase::UdxFilterBase(
    const std::string &name, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> &obj, OHOS::HDI::Udx::V1_0::UdxFilter &handle)
    : filterName(name), filterObj(obj), filterHandle(handle)
{
    msgCallback = OHOS::sptr<UdxMsgCbImpl>::MakeSptr(this);
    std::vector<OHOS::HDI::Udx::V1_0::UdxMsgType> subMsgType = {OHOS::HDI::Udx::V1_0::UdxMsgType::PREPARE,
        OHOS::HDI::Udx::V1_0::UdxMsgType::START,
        OHOS::HDI::Udx::V1_0::UdxMsgType::STOP,
        OHOS::HDI::Udx::V1_0::UdxMsgType::RESET,
        OHOS::HDI::Udx::V1_0::UdxMsgType::PAUSE,
        OHOS::HDI::Udx::V1_0::UdxMsgType::RESUME,
        OHOS::HDI::Udx::V1_0::UdxMsgType::ERROR,
        OHOS::HDI::Udx::V1_0::UdxMsgType::BEGIN_TRANS,
        OHOS::HDI::Udx::V1_0::UdxMsgType::END_TRANS,
        OHOS::HDI::Udx::V1_0::UdxMsgType::OTHER};
    if (!obj) {
        UDX_ERR("construct %s filter failed, obj is nullptr\n", filterName.c_str());
        return;
    }
    for (auto type : subMsgType) {
        uint32_t handle;
        int ret = filterObj->RegisterMessageCallback(type, msgCallback, handle);
        if (ret != HDF_SUCCESS) {
            UDX_ERR("filter %s subscribe msg %d failed, ret=%d\n",
                GetFilterName().c_str(),
                static_cast<int32_t>(type),
                ret);
        }
    }
    manager = GetManager();
}

UdxFilterBase::~UdxFilterBase()
{
    UDX_ERR("filter %s destructed", filterName.c_str());
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return;
    }
    int ret = manager->DestroyUdxFilter(filterHandle);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("filter %s destruct failed, ret=%d", filterName.c_str(), ret);
    }
    filterObj = nullptr;
}

std::string UdxFilterBase::GetCapbility()
{
    std::string caps;
    if (!filterObj) {
        return "";
    }
    int ret = filterObj->GetCapbility(caps);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("filter %s get capbility failed, ret=%d\n", filterName.c_str(), ret);
        return "";
    }
    return caps;
}

bool UdxFilterBase::SetInputBufferQueue(std::shared_ptr<UdxBufferQueue> queue, uint32_t idx)
{
    if (!queue) {
        UDX_ERR("Input Bufferqueue is null\n");
        return false;
    }
    if (!filterObj) {
        return false;
    }
    int ret = filterObj->SetInputBufferQueue(queue->GetQueueHandle(), idx);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("filter %s set input bufferqueue failed, ret=%d\n", filterName.c_str(), ret);
        return false;
    }
    if (idx >= inputQueues.size()) {
        inputQueues.resize(idx + 1);
    }
    inputQueues[idx] = queue;
    return true;
}

std::shared_ptr<UdxBufferQueue> UdxFilterBase::GetInputBufferQueue()
{
    if (inputQueues.empty()) {
        return nullptr;
    }
    return inputQueues[0];
}

std::shared_ptr<UdxBufferQueue> UdxFilterBase::GetOutputBufferQueue(uint32_t idx)
{
    if (idx >= outputQueues.size()) {
        return nullptr;
    }
    return outputQueues[idx];
}

bool UdxFilterBase::Link(std::shared_ptr<UdxFilterBase> next, uint8_t idx)
{
    if (next == nullptr) {
        UDX_ERR("%s's next filteris null\n", GetFilterName().c_str());
        return false;
    }

    UDX_INFO("\'%s\' Link \'%s\'\n", GetFilterName().c_str(), next->GetFilterName().c_str());
    // connect buffer queue
    int ret = filterObj->Link(idx, next->GetFilterHandle(), 0);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("filter %s Link %s failed, ret=%d\n", filterName.c_str(), next->GetFilterName().c_str(), ret);
        return false;
    }
    return true;
}

const OHOS::HDI::Udx::V1_0::UdxFilter &UdxFilterBase::GetFilterHandle()
{
    return filterHandle;
}

void *UdxFilterBase::GetMessageBuffer(uint32_t size)
{
    void *bufferAddr = nullptr;
    if (!filterObj) {
        return nullptr;
    }
    int ret = filterObj->GetMessageBuffer(size, bufferAddr);
    if (ret != HDF_SUCCESS) {
        return nullptr;
    }
    return bufferAddr;
}

bool UdxFilterBase::SendMessage(const void *msg)
{
    if (!filterObj) {
        UDX_ERR("%s filter obj is null\n", GetFilterName().c_str());
        return false;
    }
    int ret = filterObj->SendMessage(msg);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("%s send message failed\n", GetFilterName().c_str());
        return false;
    }
    return true;
}

int UdxFilterBase::SendMessage(int msgType, void *data, size_t dataLen)
{
    if (!filterObj) {
        return -1;
    }
    std::vector<uint8_t> msgBuf;
    msgBuf.resize(dataLen + sizeof(UdxMsg));
    UdxMsg *msg = reinterpret_cast<UdxMsg *>(msgBuf.data());
    msg->msgType = static_cast<uint8_t>(msgType);
    if (data && dataLen > 0) {
        memcpy_s(msg->data, dataLen, data, dataLen);
    }
    int ret = filterObj->SendCtrlMessage(msg);
    return ret;
}

bool UdxFilterBase::AddAppListener(AppListener listener)
{
    if (listener == nullptr) {
        return false;
    }
    listeners.push_back(listener);
    return true;
}

int UdxFilterBase::NotifyAppListeners(int msgType, const void *data, size_t dataLen)
{
    for (auto &listener : listeners) {
        listener(shared_from_this(), msgType, data, dataLen);
    }
    return 0;
}

int UdxFilterBase::Prepare()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::PREPARE, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Prepare_();
}

int UdxFilterBase::Start()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::START, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Start_();
}

int UdxFilterBase::Stop()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::STOP, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Stop_();
}

int UdxFilterBase::Reset()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::RESET, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Reset_();
}

int UdxFilterBase::Pause()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::PAUSE, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Pause_();
}

int UdxFilterBase::Resume()
{
    int ret = SendMessage(OHOS::HDI::Udx::V1_0::UdxMsgType::RESUME, nullptr, 0);
    if (ret < 0) {
        return ret;
    }

    return Resume_();
}

int32_t AllocHdiFilter(const std::string &filterType, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> &filterObj,
    OHOS::HDI::Udx::V1_0::UdxFilter &filterHandle)
{
    auto manager = GetManager();
    if (!manager) {
        UDX_ERR("Get Manager failed, nullptr\n");
        return HDF_FAILURE;
    }
    int ret = manager->CreateUdxFilter(filterType, filterObj, filterHandle);
    if (ret != HDF_SUCCESS) {
        UDX_ERR("create %s filter failed\n", filterType.c_str());
    }
    return ret;
}

int32_t UdxFilterFactory::AllocFilterByHDI(const std::string &filterType,
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> &filterObj, OHOS::HDI::Udx::V1_0::UdxFilter &filterHandle)
{
    return AllocHdiFilter(filterType, filterObj, filterHandle);
}

std::map<std::string, UdxFilterFactory *> *UdxPipeFilterCreator::filterFactories = nullptr;
std::shared_ptr<UdxFilterBase> UdxPipeFilterCreator::CreateUdxFilter(
    const std::string &filterTyp, const std::string &filterName)
{
    if (filterFactories && (*filterFactories).find(filterTyp) != (*filterFactories).end()) {
        return (*filterFactories)[filterTyp]->CreateFilter(filterTyp, filterName);
    }

    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> filterObj;
    OHOS::HDI::Udx::V1_0::UdxFilter filterHandle;
    int res = AllocHdiFilter(filterTyp, filterObj, filterHandle);
    if (res != HDF_SUCCESS) {
        UDX_ERR("creat filter %s failed, ret=%d\n", filterName.c_str(), res);
        return nullptr;
    }
    return std::make_shared<UdxFilterBase>(filterName, filterObj, filterHandle);
}

bool UdxPipeFilterCreator::RegistFilterFactory(UdxFilterFactory *factory)
{
    if (filterFactories == nullptr) {
        filterFactories = new std::map<std::string, UdxFilterFactory *>();
    }
    if (factory == nullptr) {
        return false;
    }
    std::vector<std::string> filterType = factory->GetSupportFilterType();
    for (auto type : filterType) {
        UDX_INFO("RegistFilterFactory %s\n", type.c_str());
        (*filterFactories)[type] = factory;
    }
    return true;
}

}  // namespace Udx
