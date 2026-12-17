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

#include "pipeline.h"
#include <cstdio>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include "udx_log.h"
#include <fcntl.h>

namespace Udx {

UdxPipeFilterCreator UdxPipeline::filterCreator;
UdxPipeline::UdxPipeline()
    : headFilter(nullptr), curStatus(UdxStatus::Stopped), dstStatus(UdxStatus::None), switchedFilterCnt(0)
{
}

UdxPipeline::~UdxPipeline()
{
    filters.clear();
}

std::shared_ptr<UdxFilterBase> UdxPipeline::CreateUdxFilter(const std::string &filterTyp, const std::string &filterName)
{
    using namespace std::placeholders;

    auto filter = filterCreator.CreateUdxFilter(filterTyp, filterName);
    if (filter == nullptr) {
        UDX_ERR("Failed to create filter %s, filter type %s not registered\n", filterName.c_str(), filterTyp.c_str());
        return nullptr;
    }
    filter->AddAppListener(std::bind(&UdxPipeline::FilterListenerCb, this, _1, _2, _3, _4));
    filters.emplace_back(filter);
    return filter;
}

bool UdxPipeline::SetHeadFilter(const std::shared_ptr<UdxFilterBase> head)
{
    if (head == nullptr) {
        return false;
    }
    headFilter = head;
    return true;
}

int UdxPipeline::Prepare()
{
    UDX_INFO("pipeline prepare\n");
    if (headFilter == nullptr) {
        UDX_ERR("Head filter is not set\n");
        return -1;
    }

    if (dstStatus != UdxStatus::None) {
        UDX_ERR("dstStatus is not None, change to Prepare failed, current dstStatus:%d\n", static_cast<int>(dstStatus));
        return -1;
    }
    dstStatus = UdxStatus::Prepared;

    for (auto it = std::rbegin(filters); it != std::rend(filters); ++it) {
        auto &filter = *it;
        int32_t res = filter->Prepare();
        if (!CheckFilterReturnRes(filter.get(), res, "Prepare")) {
            UDX_ERR("filter %s Prepare failed, ret:%d\n", filter->GetFilterName().c_str(), res);
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Start()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Running;
    // call filters Start
    for (auto &filter : filters) {
        int32_t res = filter->Start();
        if (!CheckFilterReturnRes(filter.get(), res, "Start")) {
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Stop()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    if (curStatus == UdxStatus::Stopped) {
        UDX_INFO("pipeline is already stopped\n");
        return 0;
    }
    dstStatus = UdxStatus::Stopped;

    for (auto &filter : filters) {
        int32_t res = filter->Stop();
        if (!CheckFilterReturnRes(filter.get(), res, "Stop")) {
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Reset()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Stopped;
    for (auto &filter : filters) {
        int32_t res = filter->Reset();
        if (!CheckFilterReturnRes(filter.get(), res, "Reset")) {
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Pause()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Paused;

    for (auto &filter : filters) {
        int32_t res = filter->Pause();
        if (!CheckFilterReturnRes(filter.get(), res, "Pause")) {
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Resume()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Running;

    for (auto &filter : filters) {
        int32_t res = filter->Resume();
        if (!CheckFilterReturnRes(filter.get(), res, "Resume")) {
            return -1;
        }
    }
    CheckPipelineStatusChange();
    return 0;
}

bool UdxPipeline::CheckPipelineStatusChange()
{
    if (switchedFilterCnt == filters.size()) {
        switchedFilterCnt = 0;
        curStatus = dstStatus;
        dstStatus = UdxStatus::None;
        if (statChangeCb) {
            UDX_INFO("pipeline status change to %d\n", curStatus);
            statChangeCb(curStatus, true);
        }
        return true;
    }
    return false;
}

void UdxPipeline::CheckFilterServiceStatus(std::shared_ptr<UdxFilterBase> &filter, UdxMsg *msg)
{
    CheckFilterServiceStatus(filter, msg->msgType, reinterpret_cast<RspMsgData *>(msg->data)->status);
}

void UdxPipeline::CheckFilterServiceStatus(std::shared_ptr<UdxFilterBase> &filter, uint32_t msgType, int32_t status)
{
    if (msgType < (uint32_t)SetInputBQRsp) {
        return;
    }
    if (status < 0) {
        UDX_ERR("filter \'%s\' Get Error response\n", filter->GetFilterName().c_str());
        switchedFilterCnt = 0;
        dstStatus = UdxStatus::None;
        if (statChangeCb) {
            statChangeCb(curStatus, false);
        }
        return;
    }
    std::map<RspMsgType, UdxStatus> nextStatus = {{PrepareRsp, UdxStatus::Prepared}, {StartRsp, UdxStatus::Running},
                                                  {StopRsp, UdxStatus::Stopped},     {PauseRsp, UdxStatus::Paused},
                                                  {ResetRsp, UdxStatus::Running},    {ResumeRsp, UdxStatus::Running}};

    RspMsgType rspType = static_cast<RspMsgType>(msgType);
    if (nextStatus.find(rspType) != nextStatus.end()) {
        filter->SetCurStatus(nextStatus[rspType]);
    }

    std::map<UdxStatus, RspMsgType> expectRsp = {{UdxStatus::Prepared, PrepareRsp},
                                                 {UdxStatus::Running, StartRsp},
                                                 {UdxStatus::Stopped, StopRsp},
                                                 {UdxStatus::Paused, PauseRsp},
                                                 {UdxStatus::Running, ResumeRsp}};
    std::map<UdxStatus, std::string> statusToStr = {{UdxStatus::Prepared, "Prepared"},
                                                    {UdxStatus::Running, "Running"},
                                                    {UdxStatus::Stopped, "Stopped"},
                                                    {UdxStatus::Paused, "Paused"},
                                                    {UdxStatus::Running, "Running"}};
    if (expectRsp.find(dstStatus) != expectRsp.end()) {
        if (expectRsp[dstStatus] == rspType) {
            switchedFilterCnt++;
            UDX_INFO("filter \'%s\' response %s success\n", filter->GetFilterName().c_str(),
                     statusToStr[dstStatus].c_str());
        }
    }
    CheckPipelineStatusChange();
}

bool UdxPipeline::CheckFilterReturnRes(UdxFilterBase *filter, int32_t res, const std::string &request)
{
    if (res == 0) {
        filter->SetCurStatus(dstStatus);
        switchedFilterCnt++;
        UDX_INFO("filter \'%s\' %s success\n", filter->GetFilterName().c_str(), request.c_str());
    } else if (res == EAGAIN) {
        UDX_INFO("filter '%s' request %s success\n", filter->GetFilterName().c_str(), request.c_str());
    } else {
        UDX_ERR("filter '%s' request %s failed, ret:%d\n", filter->GetFilterName().c_str(), request.c_str(), res);
        dstStatus = UdxStatus::None;
        switchedFilterCnt = 0;
        return false;
    }
    return true;
}

void UdxPipeline::FilterListenerCb(std::shared_ptr<UdxFilterBase> filter, int msgType, const void *data, size_t dataLen)
{
    if (filter == nullptr || msgType < (int32_t)SetInputBQRsp) {
        return;
    }
    CheckFilterServiceStatus(filter, msgType, *reinterpret_cast<const int32_t *>(data));
}

}