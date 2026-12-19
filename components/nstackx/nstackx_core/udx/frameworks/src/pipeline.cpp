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

UdxPipeFilterCreator UdxPipeline::filterCreator;
UdxPipeline::UdxPipeline()
    : headFilter(nullptr), curStatus(UdxStatus::Stopped), dstStatus(UdxStatus::None), switchedFilterCnt(0)
{
    eventFd = eventfd(0, EFD_NONBLOCK);
    UDX_INFO("eventFd: %d\n", eventFd);
    fdList.push_back(eventFd);
    listenThread = nullptr;
}

UdxPipeline::~UdxPipeline()
{
    JoinListenLoop();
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
    int32_t fd = filter->GetChannelFd();
    if (fd != -1) {
        fdToFilter[fd] = filter;
        fdList.push_back(fd);
    }
    filters.emplace_back(filter);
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

int UdxPipeline::InitEpoll(int &epollFd, std::vector<epoll_event> &events)
{
    UDX_INFO("Enter Listen Loop...\n");
    epollFd = epoll_create1(0);
    if (epollFd == -1) {
        UDX_ERR("epoll_create1, errno: %s\n", strerror(errno));
        return -1;
    }

    events.resize(fdList.size());
    for (int fd : fdList) {
        struct epoll_event ev;
        ev.events = EPOLLIN;
        ev.data.fd = fd;
        // 是否需要将要监听的文件变成非阻塞模式
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags < 0) {
            UDX_ERR("fcntl F_GETFL");
            close(epollFd);
            return -1;
        }

        // 添加 `O_NONBLOCK` 使 `read` 非阻塞
        if (fcntl(fd, F_SETFL, static_cast<unsigned int>(flags) | O_NONBLOCK) < 0) {
            UDX_ERR("fcntl F_SETFL");
            close(epollFd);
            return -1;
        }

        if (epoll_ctl(epollFd, EPOLL_CTL_ADD, fd, &ev) == -1) {
            UDX_ERR("epoll_ctl fd:%d, errno: %s\n", fd, strerror(errno));
            close(epollFd);
            return -1;
        }
        UDX_INFO("add fd:%d to epoll\n", fd);
    }
    return 0;
}

void UdxPipeline::ProcessEvents(int epollFd, std::vector<epoll_event> &events)
{
    while (running) {
        int numEvents = epoll_wait(epollFd, events.data(), fdList.size(), -1);
        if (numEvents < 0 && errno != EINTR) {
            UDX_ERR("epoll_wait error, reason: %s\n", strerror(errno));
            break;
        } else if (numEvents == 0) {
            continue;
        }
        for (int i = 0; i < numEvents; ++i) {
            UDX_DEBUG("fd:%d receive event:%u\n", events[i].data.fd, events[i].events);
            if (events[i].data.fd == eventFd) {
                HandleEventFd();
                break;
            }
            if (events[i].events & EPOLLERR) {
                UDX_ERR("fatal error on fd:%d\n", events[i].data.fd);
            }
            if (events[i].events & EPOLLIN) {
                int fd = events[i].data.fd;
                UDX_DEBUG("fd:%d receive EPOLLIN\n", fd);
                HandleEpollIn(fd);
            }
        }
    }
}

void UdxPipeline::HandleEventFd()
{
    uint64_t val;
    read(eventFd, &val, sizeof(val));
    UDX_INFO("receive self eventFd:%d, val:%lu, thread exit\n", eventFd, val);
}

void UdxPipeline::HandleEpollIn(int fd)
{
    ProcServiceMsg(fd);
}

void UdxPipeline::ListenLoop()
{
    int epollFd = -1;
    std::vector<epoll_event> events;

    if (InitEpoll(epollFd, events) != 0) {
        return;
    }

    ProcessEvents(epollFd, events);

    close(epollFd);
}

#define TMP_BUFFER_SIZE 1024
void UdxPipeline::ProcServiceMsg(int32_t fd)
{
    UDX_INFO("ProcServiceMsg fd:%d\n", fd);
    if (fdToFilter.find(fd) == fdToFilter.end()) {
        UDX_ERR("Invalid fd: %d\n", fd);
        return;
    }

    std::vector<uint8_t> &msg = onMsgBuffer[fd];
    uint8_t buffer[TMP_BUFFER_SIZE];
    int32_t readLen = 0;
    while ((readLen = read(fd, buffer, TMP_BUFFER_SIZE))) {
        if (readLen == -1) {
            break;
        }
        msg.insert(msg.end(), buffer, buffer + readLen);
        while (msg.size() > 0) {
            if (msg.size() < sizeof(KernelMsg)) {
                UDX_INFO("msg size is less than KernelMsg\n");
                break;
            }
            KernelMsg *kernelMsg = reinterpret_cast<KernelMsg *>(msg.data());
            if (kernelMsg->msgSize < sizeof(KernelMsg)) {
                UDX_ERR("kernelMsg->msgSize is less than KernelMsg\n");
                break;
            }
            if (kernelMsg->msgSize > msg.size()) {
                UDX_INFO("msg size is less than kernelMsg->msgSize\n");
                break;
            }
            UDX_INFO("filter %s recv msg\n", fdToFilter[fd]->GetFilterName().c_str());
            CheckFilterServiceStatus(fdToFilter[fd], kernelMsg);
            fdToFilter[fd]->OnMessage(kernelMsg->msgType, kernelMsg->data, kernelMsg->msgSize - sizeof(KernelMsg));
            msg.erase(msg.begin(), msg.begin() + kernelMsg->msgSize);
        }
    }
    UDX_INFO("ProcServiceMsg fd:%d exit\n", fd);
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

    running = true;
    if (listenThread == nullptr) {
        listenThread = std::make_unique<std::thread>(std::bind(&UdxPipeline::ListenLoop, this));
    }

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
    dstStatus = UdxStatus::Running;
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
        if (curStatus == UdxStatus::Stopped) {
            JoinListenLoop();
        }
        return true;
    }
    return false;
}

void UdxPipeline::CheckFilterServiceStatus(std::shared_ptr<UdxFilterBase> &filter, KernelMsg *kernelMsg)
{
    CheckFilterServiceStatus(filter, kernelMsg->msgType, reinterpret_cast<RspMsgData *>(kernelMsg->data)->status);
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

void UdxPipeline::FilterListenerCb(std::shared_ptr<UdxFilterBase> filter, int msgType, void *data, size_t dataLen)
{
    if (filter == nullptr || msgType < (uint32_t)SetInputBQRsp) {
        return;
    }
    CheckFilterServiceStatus(filter, msgType, *reinterpret_cast<int32_t *>(data));
}

void UdxPipeline::JoinListenLoop()
{
    if (!running) {
        return;
    }
    running = false;
    uint64_t val = 1;
    UDX_INFO("write eventFd:%d\n", eventFd);
    write(eventFd, &val, sizeof(val));
    if (listenThread && listenThread->joinable()) {
        if (listenThread->get_id() == std::this_thread::get_id()) {
            listenThread->detach();
        } else {
            listenThread->join();
        }
        listenThread = nullptr;
        UDX_INFO("Thread is joined!\n");
    }
}
