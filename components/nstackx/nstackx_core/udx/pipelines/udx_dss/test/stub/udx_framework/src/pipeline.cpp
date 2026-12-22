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
#include <sys/epoll.h>
#include <unistd.h>
#include <cstring>

UdxPipeFilterCreator UdxPipeline::filterCreator;
UdxPipeline::UdxPipeline()
    : headFilter(nullptr), curStatus(UdxStatus::Stopped), dstStatus(UdxStatus::None), switchedFilterCnt(0)
{}

UdxPipeline::~UdxPipeline()
{
    printf("before destruct pipeline\n");
    if (listenThread && listenThread->joinable()) {
        running.store(false);
        listenThread->detach();
    }
    printf("after destruct pipeline\n");
}

std::shared_ptr<UdxFilterBase> UdxPipeline::CreateUdxFilter(const std::string &filterTyp, const std::string &filterName)
{
    auto filter = filterCreator.CreateUdxFilter(filterTyp, filterName);
    if (filter == nullptr) {
        printf("Failed to create filter\n");
        return nullptr;
    }
    int fd = filter->GetChannelFd();
    filters[fd] = filter;
    fdList.push_back(fd);
    onMsgBuffer[fd] = std::vector<uint8_t>();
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

void UdxPipeline::ListenLoop()
{
    while (running) {
        sleep(1);
    }
}

#define TMP_BUFFER_SIZE 1024
void UdxPipeline::ProcServiceMsg(int fd)
{
    if (filters.find(fd) == filters.end()) {
        printf("Invalid fd: %d\n", fd);
        return;
    }

    std::vector<uint8_t> &msg = onMsgBuffer[fd];
    uint8_t buffer[TMP_BUFFER_SIZE];
    int readLen = 0;
    while ((readLen = read(fd, buffer, TMP_BUFFER_SIZE))) {
        if (readLen == -1) {
            printf("read error, reason: %s\n", strerror(errno));
            break;
        }
        msg.insert(msg.end(), buffer, buffer + readLen);
        if (msg.size() < sizeof(KernelMsg)) {
            break;
        }
        KernelMsg *kernelMsg = reinterpret_cast<KernelMsg *>(msg.data());
        if (kernelMsg->msgSize > msg.size()) {
            break;
        }
        CheckFilterStatusChange(filters[fd], kernelMsg);
        filters[fd]->OnMessage(kernelMsg->msgType, kernelMsg->data, kernelMsg->msgSize - sizeof(KernelMsg));
        msg.erase(msg.begin(), msg.begin() + kernelMsg->msgSize);
    }
}

int UdxPipeline::Prepare()
{
    if (headFilter == nullptr) {
        printf("Head filter is not set\n");
        return -1;
    }

    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Prepared;

    std::vector<std::shared_ptr<UdxBufferQueue>> queues;
    headFilter->AttachBufferQueueBuffers(queues);

    // call filters Prepare
    for (auto &filter : filters) {
        if (filter.second->Prepare() != 0) {
            printf("filter \'%s\' request Prepare failed!\n", filter.second->GetFilterName().c_str());
            return -1;
        }
        printf("filter \'%s\' request Prepare success\n", filter.second->GetFilterName().c_str());

        filter.second->SetCurStatus(dstStatus);
        switchedFilterCnt++;
        printf("filter \'%s\' response Prepare success\n", filter.second->GetFilterName().c_str());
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

    running = true;
    listenThread = std::make_unique<std::thread>(std::bind(&UdxPipeline::ListenLoop, this));

    // call filters Start
    for (auto &filter : filters) {
        if (filter.second->Start() != 0) {
            printf("filter \'%s\' request Start failed!\n", filter.second->GetFilterName().c_str());
            return -1;
        }
        printf("filter \'%s\' request Start success\n", filter.second->GetFilterName().c_str());
        filter.second->SetCurStatus(dstStatus);
        switchedFilterCnt++;
        printf("filter \'%s\' response Start success\n", filter.second->GetFilterName().c_str());
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Stop()
{
    if (dstStatus != UdxStatus::None) {
        return -1;
    }
    dstStatus = UdxStatus::Stopped;

    for (auto &filter : filters) {
        if (filter.second->Stop() != 0) {
            printf("filter \'%s\' request Stop failed!\n", filter.second->GetFilterName().c_str());
            return -1;
        }
        printf("filter \'%s\' request Stop success\n", filter.second->GetFilterName().c_str());
        filter.second->SetCurStatus(dstStatus);
        switchedFilterCnt++;
        printf("filter \'%s\' response Stop success\n", filter.second->GetFilterName().c_str());
    }
    running = false;
    if (listenThread) {
        listenThread->join();
        listenThread.reset();
    }
    CheckPipelineStatusChange();
    return 0;
}

int UdxPipeline::Reset()
{
    dstStatus = UdxStatus::Running;
    for (auto &filter : filters) {
        if (filter.second->Reset() != 0) {
            return -1;
        }
        filter.second->SetCurStatus(dstStatus);
        switchedFilterCnt++;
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
        if (filter.second->Pause() != 0) {
            printf("filter \'%s\' request Pause failed!\n", filter.second->GetFilterName().c_str());
            return -1;
        }
        printf("filter \'%s\' request Pause success\n", filter.second->GetFilterName().c_str());
        filter.second->SetCurStatus(dstStatus);
        switchedFilterCnt++;
        printf("filter \'%s\' response Pause success\n", filter.second->GetFilterName().c_str());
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
        if (filter.second->Resume() != 0) {
            printf("filter \'%s\' request Resume failed!\n", filter.second->GetFilterName().c_str());
            return -1;
        }
        printf("filter \'%s\' request Resume success\n", filter.second->GetFilterName().c_str());
        filter.second->SetCurStatus(UdxStatus::Running);
        switchedFilterCnt++;
        printf("filter \'%s\' response Resume success\n", filter.second->GetFilterName().c_str());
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
        statChangeCb(curStatus, true);
        return true;
    }
    return false;
}

void UdxPipeline::CheckFilterStatusChange(std::shared_ptr<UdxFilterBase> &filter, KernelMsg *kernelMsg)
{
    unsigned int isRsp = (kernelMsg->msgType & (unsigned int)SetInputBQRsp) >> 8;
    if (!isRsp) {
        return;
    }
    RspMsgData *data = (RspMsgData *)kernelMsg->data;
    if (data->status < 0) {
        printf("filter \'%s\' Get Error response\n", filter->GetFilterName().c_str());
        return;
    }
    std::map<RspMsgType, UdxStatus> nextStatus = {{PrepareRsp, UdxStatus::Prepared},
        {StartRsp, UdxStatus::Running},
        {StopRsp, UdxStatus::Stopped},
        {PauseRsp, UdxStatus::Paused},
        {ResumeRsp, UdxStatus::Running}};

    RspMsgType rspType = static_cast<RspMsgType>(kernelMsg->msgType);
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
            printf(
                "filter \'%s\' response %s success\n", filter->GetFilterName().c_str(), statusToStr[dstStatus].c_str());
        }
    }
    CheckPipelineStatusChange();
}
