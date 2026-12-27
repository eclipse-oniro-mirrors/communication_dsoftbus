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
#include <sys/ioctl.h>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>
#include "udx_ioctl.h"
#include <cstring>
#include "syscall_if.h"
#include <map>
#define UDX_SERVICE_PATH "/dev/udx_service"

std::map<std::string, enum DevType> devStrToDevType = {{"none", DevType::none},
    {"hts", DevType::hts},
    {"ffrt", DevType::ffrt},
    {"gpu", DevType::gpu},
    {"npu", DevType::npu},
    {"tscpu", DevType::tscpu},
    {"isp", DevType::isp},
    {"dss", DevType::dss},
    {"venc", DevType::venc},
    {"vdec", DevType::vdec},
    {"audio", DevType::audio},
    {"senserhub", DevType::senserhub},
    {"ipp", DevType::ipp},
    {"aae", DevType::aae},
    {"dpa", DevType::dpa},
    {"dfa", DevType::dfa},
    {"cpu", DevType::cpu},
    {"aicg", DevType::aicg},
    {"aiv", DevType::aiv}};

UdxFilterBase::UdxFilterBase(int channelFd, const std::string &filterName, size_t padNum)
    : inputBufferQueue(nullptr), outputBufferQueue(padNum, nullptr), nextFilters(padNum, nullptr), channelFd(channelFd),
      filterName(filterName), status(UdxStatus::Stopped)
{}

UdxFilterBase::~UdxFilterBase()
{
    if (channelFd > 0) {
        GetSyscall().Close(channelFd);
    }
}

bool UdxFilterBase::AddAppListener(AppListener listener)
{
    if (listener == nullptr) {
        return false;
    }
    listeners.push_back(listener);
    return true;
}

int UdxFilterBase::NotifyAppListeners(int msgType, void *data, size_t dataLen)
{
    for (auto &listener : listeners) {
        listener(msgType, data, dataLen);
    }
    return 0;
}

bool UdxFilterBase::SetInputBufferQueue(std::unique_ptr<UdxBufferQueue> &&queue)
{
    if (queue == nullptr) {
        return false;
    }
    inputBufferQueue = std::move(queue);
    return true;
}

bool UdxFilterBase::SetOutputBufferQueue(std::shared_ptr<UdxBufferQueue> &queue, uint8_t idx)
{
    if (queue == nullptr) {
        printf("next filter input buffer queue is null\n");
        return false;
    }

    if (idx >= outputBufferQueue.size() || queue == nullptr) {
        return false;
    }

    outputBufferQueue[idx] = queue;
    return true;
}

bool UdxFilterBase::IsPureUserMode() const
{
    return channelFd == USER_MODE_FILTER_CHANNEL;
}

std::shared_ptr<UdxBufferQueue> UdxFilterBase::GetInputBufferQueue()
{
    return inputBufferQueue;
}

std::shared_ptr<UdxBufferQueue> UdxFilterBase::GetOutputBufferQueue(uint8_t idx)
{
    if (idx >= outputBufferQueue.size()) {
        return nullptr;
    }
    return outputBufferQueue[idx];
}

bool UdxFilterBase::Link(std::shared_ptr<UdxFilterBase> next, uint8_t idx)
{
    // check index out of bounds
    if (idx >= nextFilters.size() || next == nullptr) {
        printf("Link failed, idx %d\n", idx);
        return false;
    }

    // connect buffer queue
    auto nextInQueue = next->GetInputBufferQueue();
    if (!SetOutputBufferQueue(nextInQueue, idx)) {
        printf("SetOutputBufferQueue failed\n");
        return false;
    }

    // 创建hts事件
    auto task = std::make_shared<hcs_task>(next->GetHTSDevInfo());
    outputBufferQueue[idx]->SetOutputHtsTask(task);
    next->inputBufferQueue->SetInputHtsTask(task);

    nextFilters[idx] = next;

    return true;
}

int UdxFilterBase::Prepare()
{
    int res = doPrepare();
    if (inputBufferQueue != nullptr) {
        if (!inputBufferQueue->MapAllBuffers()) {
            return -1;
        }
    }

    res = SendMessage(UDX_IOCTL_CMD_PREPARE_REQ);
    if (res != 0) {
        return res;
    }
    return res;
}

int UdxFilterBase::Start()
{
    int res = SendMessage(UDX_IOCTL_CMD_START_REQ);
    if (res != 0) {
        return res;
    }
    return doStart();
}

int UdxFilterBase::Stop()
{
    int res = SendMessage(UDX_IOCTL_CMD_STOP_REQ);
    if (res != 0) {
        return res;
    }
    return doStop();
}

int UdxFilterBase::Reset()
{
    int res = SendMessage(UDX_IOCTL_CMD_RESET_REQ);
    if (res != 0) {
        return res;
    }
    return doReset();
}

int UdxFilterBase::Pause()
{
    int res = SendMessage(UDX_IOCTL_CMD_PAUSE_REQ);
    if (res != 0) {
        return res;
    }
    return doPause();
}

int UdxFilterBase::Resume()
{
    int res = SendMessage(UDX_IOCTL_CMD_RESUME_REQ);
    if (res != 0) {
        return res;
    }
    return doResume();
}

int UdxFilterBase::SendCtrlEvent(int evetType, void *data, size_t dataLen)
{
    for (auto &filter : nextFilters) {
        filter->OnEvent(evetType, data, dataLen);
    }
    return true;
}

std::vector<std::shared_ptr<UdxBufferQueue>> UdxFilterBase::AttachBufferQueueBuffers(
    std::vector<std::shared_ptr<UdxBufferQueue>> &bufferQueues)
{
    std::vector<std::shared_ptr<UdxBufferQueue>> returnVec;
    if (inputBufferQueue) {
        returnVec.push_back(inputBufferQueue);
        bufferQueues.push_back(inputBufferQueue);
    }
    // 1. attach pre buffer and attach input buffer
    for (auto &queue : bufferQueues) {
        queue->AttachFilterToBuffers(this);
    }

    std::vector<std::shared_ptr<UdxBufferQueue>> resVec;
    for (size_t i = 0; i < nextFilters.size(); ++i) {
        if (nextFilters[i] == nullptr) {
            continue;
        }
        if (UseInputBufferForOutput(i)) {
            resVec = nextFilters[i]->AttachBufferQueueBuffers(bufferQueues);
            returnVec.insert(returnVec.end(), resVec.begin(), resVec.end());
        } else {
            std::vector<std::shared_ptr<UdxBufferQueue>> empty;
            resVec = nextFilters[i]->AttachBufferQueueBuffers(empty);
        }
    }
    // 2. attach next buffer
    for (auto &queue : resVec) {
        queue->AttachFilterToBuffers(this);
    }
    return returnVec;
}

int UdxFilterBase::SendMessage(int msgType, void *data, size_t dataLen)
{
    return 0;
}

int UdxFilterBase::SendMessage(int msgType, void *data)
{
    return 0;
}

int UdxFilterBase::SendMessage(int msgType)
{
    return 0;
}
static int g_stubChannelFd = 10;

int UdxFilterFactory::GetChannelFd()
{
    return g_stubChannelFd++;
}

std::map<std::string, UdxFilterFactory *> *UdxPipeFilterCreator::filterFactories = nullptr;
std::shared_ptr<UdxFilterBase> UdxPipeFilterCreator::CreateUdxFilter(
    const std::string &filterTyp, const std::string &filterName)
{
    if (!filterFactories) {
        return nullptr;
    }
    if ((*filterFactories).find(filterTyp) == (*filterFactories).end()) {
        return nullptr;
    }
    return (*filterFactories)[filterTyp]->CreateFilter(filterTyp, filterName);
}

bool UdxPipeFilterCreator::RegistFilterFactory(UdxFilterFactory *factory)
{
    if (filterFactories == nullptr) {
        filterFactories = new std::map<std::string, UdxFilterFactory *>();
    }
    if (factory == nullptr) {
        return false;
    }
    std::string filterType = factory->GetSupportFilterType();
    (*filterFactories)[filterType] = factory;
    return true;
}