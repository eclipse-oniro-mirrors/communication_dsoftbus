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
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>
#include "udx_ioctl.h"
#include <cstring>
#include <utility>
#include "syscall_if.h"
#include <map>
#include <cerrno>
#include <securec.h>
#include "udx_log.h"

#define UDX_SERVICE_PATH "/dev/udx_service"
constexpr uint32_t NOTIFY_FIFO_INDEX = 2;

UdxFilterBase::UdxFilterBase(int32_t channelFd, const std::string &filterName, size_t padNum)
    : msgBuffer(nullptr), inputBufferQueue(nullptr), outputBufferQueue(padNum, nullptr), nextFilters(padNum, nullptr),
      channelFd(channelFd), filterName(filterName), status(UdxStatus::Stopped)
{
    UDX_INFO("construct %s with channel %d\n", filterName.c_str(), channelFd);
    notify =
        std::make_shared<NotifyInstance>(std::bind(&UdxFilterBase::InvokeBufferUpdate, this, std::placeholders::_1));
}

UdxFilterBase::~UdxFilterBase()
{
    if (channelFd > 0) {
        GetSyscall().Close(channelFd);
        UDX_ERR("~UdxFilterBase close fd: %d\n", channelFd);
    }
}

void UdxFilterBase::InvokeBufferUpdate(notify_event_t *event)
{
    if (!event) {
        UDX_ERR("[%s] recv null event\n", __FUNCTION__);
        return;
    }
    uint64_t id;
    errno_t ret = memcpy_s(&id, sizeof(id), &event->sender_id, sizeof(event->sender_id));
    if (ret != EOK) {
        UDX_ERR("[%s] memcpy failed, ret:%d\n", __FUNCTION__, ret);
        return;
    }
    if (notifyIdToQ.find(id) == notifyIdToQ.end()) {
        UDX_ERR("[%s] Can't find event sender:(%u %d %u) in map\n",
            __FUNCTION__,
            event->sender_id.core_id,
            event->sender_id.pid,
            event->sender_id.instance_id);
        return;
    }
    auto &QInfo = notifyIdToQ[id];
    UdxBufferQueue *Q = inputBufferQueue.get();
    if (!QInfo.first) {
        if (QInfo.second < static_cast<uint8_t>(outputBufferQueue.size())) {
            Q = outputBufferQueue[QInfo.second].get();
        } else {
            UDX_ERR("[%s] out buffer queue is invalid:%u\n", __FUNCTION__, QInfo.second);
            return;
        }
    }
    OnBufferUpdate(Q, QInfo.first, QInfo.second);
}

void UdxFilterBase::OnBufferUpdate(UdxBufferQueue *queue, bool isInput, uint32_t idx)
{
    UDX_WARN("%s recv %s[%u] buffer updated\n", filterName.c_str(), isInput ? "input" : "output", idx);
}

bool UdxFilterBase::UpdateNotifyIdMap()
{
    uint64_t id;
    notify_info_t *info = NULL;
    errno_t ret;
    if (inputBufferQueue) {
        info = inputBufferQueue->GetProducerInfo();
        if (!info) {
            UDX_ERR("[%s] get producer info failed, inputBufferQueue is null or not ready\n", __FUNCTION__);
            return false;
        }
        ret = memcpy_s(&id, sizeof(id), &info->id, sizeof(info->id));
        if (ret != EOK) {
            UDX_ERR("[%s] memcpy failed, ret:%d\n", __FUNCTION__, ret);
            return false;
        }
        notifyIdToQ[id] = std::make_pair(true, 0);
    }

    for (uint8_t i = 0; i < static_cast<uint8_t>(outputBufferQueue.size()); i++) {
        if (!outputBufferQueue[i]) {
            continue;
        }
        info = outputBufferQueue[i]->GetConsumerInfo();
        if (!info) {
            UDX_ERR("[%s] get consumer info failed, outputBufferQueue[%u] is null or not ready\n", __FUNCTION__, i);
            return false;
        }
        ret = memcpy_s(&id, sizeof(id), &info->id, sizeof(info->id));
        if (ret != EOK) {
            UDX_ERR("[%s] memcpy failed, ret:%d\n", __FUNCTION__, ret);
            return false;
        }
        notifyIdToQ[id] = std::make_pair(false, i);
    }
    return true;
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
        listener(shared_from_this(), msgType, data, dataLen);
    }
    return 0;
}

int32_t UdxFilterBase::SendResp(enum MessageType request, int32_t status)
{
    static std::map<enum MessageType, enum RspMsgType> msgTypeToResp = {{SetInputBQReq, SetInputBQRsp},
        {SetOutputBQReq, SetOutputBQRsp},
        {AttachBufferIdReq, AttachBufferIdRsp},
        {PrepareReq, PrepareRsp},
        {StartReq, StartRsp},
        {StopReq, StopRsp},
        {ResetReq, ResetRsp},
        {PauseReq, PauseRsp},
        {ResumeReq, ResumeRsp}};
    if (msgTypeToResp.find(request) == msgTypeToResp.end()) {
        UDX_ERR("filter \'%s\' invalid request %d\n", filterName.c_str(), request);
        return -1;
    }
    return NotifyAppListeners(msgTypeToResp[request], reinterpret_cast<void *>(&status), sizeof(status));
}

bool UdxFilterBase::SendMapBufferMsg(bool inputQ, std::shared_ptr<UdxBufferQueue> &bufferQueue)
{
    std::vector<int32_t> buffersFds = bufferQueue->GetBuffersFd();
    uint32_t bufferQId = bufferQueue->GetQueueId(inputQ);
    MapBufferParam param = {0, 0, bufferQId};
    for (uint32_t i = 0; i < static_cast<uint32_t>(buffersFds.size()); ++i) {
        param.bufferId = i;
        param.bufferFd = static_cast<uint32_t>(buffersFds[i]);
        if (SendMessage(UDX_IOCTL_CMD_MAP_BUFFER, reinterpret_cast<void *>(&param)) != 0) {
            UDX_ERR("filter \'%s\' MapBuffer failed, bufferQId:0x%x, bufferId:%u\n", filterName.c_str(), bufferQId, i);
            return false;
        }
        UDX_ERR("filter \'%s\' MapBuffer, bufferQId:0x%x, bufferId:%u, bufferFd:%u\n",
            filterName.c_str(), bufferQId, i, param.bufferFd);
    }
    return true;
}

bool UdxFilterBase::SetInputBufferQueue(std::unique_ptr<UdxBufferQueue> &&queue)
{
    UDX_INFO("filter \'%s\' SetInputBufferQueue\n", filterName.c_str());
    if (queue == nullptr) {
        return false;
    }
    inputBufferQueue = std::move(queue);
    // 使该节点能访问input bufferqueue
    int32_t bufferQueueFd = inputBufferQueue->GetQueueBufferInfo().first;
    int32_t res = SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(bufferQueueFd));
    if (res != 0) {
        UDX_ERR("filter '%s' AttachBuffer queue fd %d failed, ret:%d, errno:%s\n",
                filterName.c_str(), bufferQueueFd, res, strerror(errno));
        return false;
    }

    std::vector<int32_t> buffersFd = inputBufferQueue->GetBuffersFd();
    for (auto &fd : buffersFd) {
        res = SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(fd));
        if (res != 0) {
            UDX_ERR("filter '%s' AttachBuffer fd %d failed, ret:%d, errno:%s\n",
                    filterName.c_str(), fd, res, strerror(errno));
            return false;
        }
    }

    if (IsPureUserMode()) {
        UDX_INFO("%s set consumer info to input[0]\n", filterName.c_str());
        inputBufferQueue->SetConsumerInfo(notify);
    }
    return true;
}

bool UdxFilterBase::SetOutputBufferQueue(std::shared_ptr<UdxBufferQueue> &queue, uint8_t idx)
{
    UDX_INFO("filter \'%s\' SetOutputBufferQueue\n", filterName.c_str());
    if (queue == nullptr) {
        UDX_ERR("next filter input buffer queue is null\n");
        return false;
    }

    if (idx >= outputBufferQueue.size() || queue == nullptr) {
        return false;
    }

    outputBufferQueue[idx] = queue;

    int32_t bufferQueueFd = queue->GetQueueBufferInfo().first;
    int32_t res = SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(bufferQueueFd));
    if (res != 0) {
        UDX_ERR("filter '%s' AttachBuffer queue fd %d failed, ret:%d, errno:%s\n",
                filterName.c_str(), bufferQueueFd, res, strerror(errno));
        return false;
    }

    std::vector<int32_t> buffersFd = queue->GetBuffersFd();
    for (auto &fd : buffersFd) {
        res = SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(fd));
        if (res != 0) {
            UDX_ERR("filter '%s' AttachBuffer fd %d failed, ret:%d, errno:%s\n",
                    filterName.c_str(), fd, res, strerror(errno));
            return false;
        }
    }

    if (IsPureUserMode()) {
        UDX_INFO("%s set producer info to output[%u]\n", filterName.c_str(), (uint32_t)idx);
        queue->SetProducerInfo(notify);
    }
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
    if (next == nullptr) {
        UDX_ERR("%s's next filter input buffer queue is null\n", filterName.c_str());
        return false;
    }
    // check index out of bounds
    if (idx >= nextFilters.size() || next == nullptr) {
        UDX_ERR("Link failed, idx %u\n", idx);
        return false;
    }
    UDX_INFO("\'%s\' Link \'%s\'\n", filterName.c_str(), next->GetFilterName().c_str());
    // connect buffer queue
    auto nextInQueue = next->GetInputBufferQueue();
    if (nextInQueue == nullptr) {
        UDX_ERR("%s filter's input buffer queue is null\n", filterName.c_str());
    }

    if (!SetOutputBufferQueue(nextInQueue, idx)) {
        UDX_ERR("SetOutputBufferQueue failed, next filter:%s, idx:%u\n",
                next->GetFilterName().c_str(), idx);
        return false;
    }

    if (!nextInQueue->MapBufferQueue()) {
        UDX_ERR("%s MapBufferQueue failed, errno:%s\n", next->GetFilterName().c_str(), strerror(errno));
        return false;
    }

    if (!next->OnLinked(shared_from_this())) {
        UDX_ERR("%s linked filter %s failed, OnLinked returned false\n",
                next->GetFilterName().c_str(), filterName.c_str());
        return false;
    }

    nextFilters[idx] = next;
    // Map buffer to driver
    nextInQueue->SetQueueId(idx, false);

    Fifo *fifo = nextInQueue->GetFifoInfo();
    UDX_INFO("out_q[%u] size:%u, type:%u\n", fifo[0].idx, fifo[0].len, fifo[0].type);
    UDX_INFO("out_q[%u] size:%u, type:%u\n", fifo[1].idx, fifo[1].len, fifo[1].type);
    UDX_INFO("out_q[%u] size:%u, type:%u\n", fifo[NOTIFY_FIFO_INDEX].idx, fifo[NOTIFY_FIFO_INDEX].len,
        fifo[NOTIFY_FIFO_INDEX].type);
    if (SendMessage(UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, reinterpret_cast<void *>(nextInQueue->GetFifoInfo())) != 0) {
        UDX_ERR("filter '%s' SetOutputBufferQueue failed, idx:%u, errno:%s\n",
                filterName.c_str(), idx, strerror(errno));
        return false;
    }
    if (!SendMapBufferMsg(false, nextInQueue)) {
        UDX_ERR("filter '%s' SendMapBufferMsg failed for output queue, idx:%u\n",
                filterName.c_str(), idx);
        return false;
    }
    return true;
}

// Called after Queue is mapped
bool UdxFilterBase::OnLinked(std::shared_ptr<UdxFilterBase> prev)
{
    // Map buffer to driver
    if (prev == nullptr) {
        UDX_ERR("prev filter is null\n");
        return false;
    }
    if (inputBufferQueue == nullptr) {
        UDX_ERR("input buffer queue is null, set input before link\n");
        return false;
    }
    inputBufferQueue->SetQueueId(0, true);

    Fifo *fifo = inputBufferQueue->GetFifoInfo();
    UDX_INFO("in_q[%u] size:%u, type:%u\n", fifo[0].idx, fifo[0].len, fifo[0].type);
    UDX_INFO("in_q[%u] size:%u, type:%u\n", fifo[1].idx, fifo[1].len, fifo[1].type);
    UDX_INFO("in_q[%u] size:%u, type:%u\n", fifo[NOTIFY_FIFO_INDEX].idx, fifo[NOTIFY_FIFO_INDEX].len,
        fifo[NOTIFY_FIFO_INDEX].type);
    if (SendMessage(UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, reinterpret_cast<void *>(inputBufferQueue->GetFifoInfo())) !=
        0) {
        UDX_ERR("filter '%s' SetInputBufferQueue failed, errno:%s\n",
                filterName.c_str(), strerror(errno));
        return false;
    }

    if (!inputBufferQueue->MapAllBuffers()) {
        UDX_ERR("filter '%s' MapInputBufferQueue failed, errno:%s\n",
                filterName.c_str(), strerror(errno));
        return false;
    }

    if (!SendMapBufferMsg(true, inputBufferQueue)) {
        UDX_ERR("filter '%s' SendMapBufferMsg failed for input queue\n", filterName.c_str());
        return false;
    }
    return true;
}

bool UdxFilterBase::SetMsgBuffer(std::unique_ptr<UdxBuffer> &&buffer)
{
    if (!buffer) {
        UDX_ERR("Msg buffer is null\n");
        return false;
    }
    msgBuffer = std::move(buffer);
    int bufFd = buffer->GetBufferFd();
    int32_t res = SendMessage(UDX_IOCTL_CMD_MAP_BUFFER, reinterpret_cast<void *>(&bufFd));
    if (res != 0) {
        UDX_ERR("filter '%s' MapBuffer failed, bufFd:%d, ret:%d, errno:%s\n",
                filterName.c_str(), bufFd, res, strerror(errno));
        return false;
    }
    res = SendMessage(UDX_IOCTL_CMD_SET_SEND_MSG_BUFFER);
    if (res != 0) {
        UDX_ERR("filter '%s' set msg buffer failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return false;
    }
    return true;
}

int UdxFilterBase::WriteMsgBuffer(char *data, size_t dataLen, int offset)
{
    if (!msgBuffer) {
        UDX_ERR("Msg buffer is null\n");
        return -1;
    }
    if (offset < 0 || static_cast<size_t>(offset) >= msgBuffer->GetBufferSize()) {
        UDX_ERR("invalid offset %d, bufferSize %zu\n", offset, msgBuffer->GetBufferSize());
        return -1;
    }
    char *buf = static_cast<char *>(msgBuffer->Map());
    if (!buf) {
        UDX_ERR("Map msg buffer failed, errno:%s\n", strerror(errno));
        return -1;
    }
    char *writeAddr = buf + offset;
    size_t leftSize = msgBuffer->GetBufferSize() - static_cast<size_t>(offset);
    size_t writeLen = dataLen <= leftSize ? dataLen : leftSize;
    errno_t ret = memcpy_s(writeAddr, leftSize, data, writeLen);
    if (ret != EOK) {
        UDX_ERR("write to msg buffer failed, ret:%d\n", ret);
        return -1;
    }
    return writeLen;
}

int UdxFilterBase::ReadMsgBuffer(char *data, size_t dataLen, int offset)
{
    if (!msgBuffer) {
        UDX_ERR("Msg buffer is null\n");
        return -1;
    }
    if (offset < 0 || static_cast<size_t>(offset) >= msgBuffer->GetBufferSize()) {
        UDX_ERR("invalid offset %d, bufferSize %zu\n", offset, msgBuffer->GetBufferSize());
        return -1;
    }
    char *buf = static_cast<char *>(msgBuffer->Map());
    if (!buf) {
        UDX_ERR("Map msg buffer failed, errno:%s\n", strerror(errno));
        return -1;
    }
    char *readAddr = buf + offset;
    size_t leftSize = msgBuffer->GetBufferSize() - static_cast<size_t>(offset);
    size_t readLen = dataLen <= leftSize ? dataLen : leftSize;
    errno_t ret = memcpy_s(data, leftSize, readAddr, readLen);
    if (ret != EOK) {
        UDX_ERR("read from msg buffer failed, ret:%d\n", ret);
        return -1;
    }
    return readLen;
}

bool UdxFilterBase::NotifyLink()
{
    bool ret = 0;
    if (inputBufferQueue) {
        ret = notify->LinkInfoTo(inputBufferQueue->GetProducerInfo());
        if (!ret) {
            notify_info_t *info = inputBufferQueue->GetProducerInfo();
            UDX_ERR("[%s] LinkInfoTo producer failed, core:%u, pid:%d, ins_id:%u\n",
                    __FUNCTION__, info ? info->id.core_id : 0,
                    info ? info->id.pid : 0, info ? info->id.instance_id : 0);
            return ret;
        }
    }

    for (size_t i = 0; i < outputBufferQueue.size(); ++i) {
        if (!outputBufferQueue[i]) {
            continue;
        }
        ret = notify->LinkInfoTo(outputBufferQueue[i]->GetConsumerInfo());
        if (!ret) {
            notify_info_t *info = outputBufferQueue[i]->GetConsumerInfo();
            UDX_ERR("[%s] LinkInfoTo consumer[%zu] failed, core:%u, pid:%d, ins_id:%u\n",
                    __FUNCTION__, i, info ? info->id.core_id : 0,
                    info ? info->id.pid : 0, info ? info->id.instance_id : 0);
            return ret;
        }
    }
    return true;
}

int UdxFilterBase::Prepare()
{
    int res = 0;
    if (status != UdxStatus::Stopped) {
        UDX_ERR("filter %s is not in Stopped status, Prepare fail\n", filterName.c_str());
        return -1;
    }

    if (inputBufferQueue != nullptr && !inputBufferQueue->MoveAllBuffersToEmptyQueue()) {
        UDX_ERR("filter %s move all buffers to empty queue failed, queue status may be invalid\n",
                filterName.c_str());
        return -1;
    }

    if (IsPureUserMode()) {
        if (!UpdateNotifyIdMap()) {
            UDX_ERR("[%s] update notify id map failed, input or output queue may be invalid\n", __FUNCTION__);
            return -1;
        }
        if (!NotifyLink()) {
            UDX_ERR("[%s] notify link failed, see previous error log for details\n", __FUNCTION__);
            return -1;
        }
    } else {
        res = SendMessage(UDX_IOCTL_CMD_LINK_NOTIFY);
        if (res != 0) {
            UDX_ERR("filter '%s' send LINK_NOTIFY failed, ret:%d, errno:%s\n",
                    filterName.c_str(), res, strerror(errno));
            return res;
        }
    }

    UDX_INFO("filter '%s' Prepare\n", filterName.c_str());
    res = Prepare_();
    if (res != 0) {
        UDX_ERR("filter '%s' Prepare_ failed, ret:%d\n", filterName.c_str(), res);
        return res;
    }
    res = SendMessage(UDX_IOCTL_CMD_PREPARE_REQ);
    if (res == -1 && errno == EAGAIN) {
        return EAGAIN;
    }
    if (res != 0) {
        UDX_ERR("filter \'%s\' SendMessage Prepare failed!, %d, errno:%d\n", filterName.c_str(), res, errno);
    }
    return res;
}

int UdxFilterBase::Start()
{
    if (status != UdxStatus::Prepared) {
        UDX_ERR("filter %s is not in Prepared status, Start fail\n", filterName.c_str());
        return -1;
    }

    UDX_INFO("filter '%s' Start\n", filterName.c_str());
    int res = SendMessage(UDX_IOCTL_CMD_START_REQ);
    if (res == -1 && errno == EAGAIN) {
        res = Start_();
        return res == 0 ? EAGAIN : res;
    }
    if (res != 0) {
        UDX_ERR("filter '%s' SendMessage Start failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return res;
    }
    return Start_();
}

int UdxFilterBase::Stop()
{
    int res = 0;
    if (status == UdxStatus::Stopped) {
        UDX_ERR("filter %s has been stopped\n", filterName.c_str());
        return res;
    }
    UDX_INFO("filter '%s' Stop\n", filterName.c_str());
    res = SendMessage(UDX_IOCTL_CMD_STOP_REQ);
    if (res == -1 && errno == EAGAIN) {
        res = Stop_();
        return res == 0 ? EAGAIN : res;
    }
    if (res != 0) {
        UDX_ERR("filter '%s' SendMessage Stop failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return res;
    }
    return Stop_();
}

int UdxFilterBase::Reset()
{
    UDX_INFO("filter '%s' Reset\n", filterName.c_str());
    int res = SendMessage(UDX_IOCTL_CMD_RESET_REQ);
    if (res != 0) {
        UDX_ERR("filter '%s' SendMessage Reset failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return res;
    }
    return Reset_();
}

int UdxFilterBase::Pause()
{
    UDX_INFO("filter '%s' Pause\n", filterName.c_str());
    int res = SendMessage(UDX_IOCTL_CMD_PAUSE_REQ);
    if (res == -1 && errno == EAGAIN) {
        res = Pause_();
        return res == 0 ? EAGAIN : res;
    }
    if (res != 0) {
        UDX_ERR("filter '%s' SendMessage Pause failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return res;
    }
    return Pause_();
}

int UdxFilterBase::Resume()
{
    UDX_INFO("filter '%s' Resume\n", filterName.c_str());
    int res = SendMessage(UDX_IOCTL_CMD_RESUME_REQ);
    if (res == -1 && errno == EAGAIN) {
        res = Resume_();
        return res == 0 ? EAGAIN : res;
    }
    if (res != 0) {
        UDX_ERR("filter '%s' SendMessage Resume failed, ret:%d, errno:%s\n",
                filterName.c_str(), res, strerror(errno));
        return res;
    }
    return Resume_();
}

int UdxFilterBase::SendCtrlEvent(int evetType, void *data, size_t dataLen)
{
    for (auto &filter : nextFilters) {
        if (filter == nullptr) {
            UDX_WARN("%s has not set output filter\n", GetFilterName().c_str());
            continue;
        }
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
        std::vector<int32_t> buffersFd = queue->GetBuffersFd();
        usedBufferFd.insert(usedBufferFd.end(), buffersFd.begin(), buffersFd.end());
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
        std::vector<int32_t> buffersFd = queue->GetBuffersFd();
        usedBufferFd.insert(usedBufferFd.end(), buffersFd.begin(), buffersFd.end());
    }
    for (auto &fd : usedBufferFd) {
        int32_t res = SendMessage(UDX_IOCTL_CMD_ATTACH_BUFFER, reinterpret_cast<void *>(fd));
        if (res != 0) {
            UDX_ERR("Attach %d error\n", fd);
        }
    }
    return returnVec;
}

std::map<uint32_t, std::string> msgTypeToStr = {{UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE, "SET_INPUT_BUFFERQUEUE"},
    {UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE, "SET_OUTPUT_BUFFERQUEUE"},
    {UDX_IOCTL_CMD_ATTACH_BUFFER, "ATTACH_BUFFER"},
    {UDX_IOCTL_CMD_MAP_BUFFER, "MAP_BUFFER"},
    {UDX_IOCTL_CMD_PREPARE_REQ, "PREPARE_REQ"},
    {UDX_IOCTL_CMD_START_REQ, "START_REQ"},
    {UDX_IOCTL_CMD_STOP_REQ, "STOP_REQ"},
    {UDX_IOCTL_CMD_RESET_REQ, "RESET_REQ"},
    {UDX_IOCTL_CMD_PAUSE_REQ, "PAUSE_REQ"},
    {UDX_IOCTL_CMD_RESUME_REQ, "RESUME_REQ"}};

int UdxFilterBase::SendMessage(int msgType, void *data, size_t dataLen)
{
#ifndef LINUX_BUILD
    // ioctrl
    if (IsPureUserMode()) {
        return 0;
    }
    int res = GetSyscall().Ioctl(channelFd, msgType, data);
    if (res != 0) {
        UDX_ERR("filter \'%s\' send msg:0x%x failed!, dataLen: %lu, errno:%s\n",
            filterName.c_str(),
            msgType,
            dataLen,
            strerror(errno));
    }
    return res;
#else
    return 0;
#endif
}

int UdxFilterBase::SendMessage(int msgType, void *data)
{
#ifndef LINUX_BUILD
    // ioctrl
    if (IsPureUserMode()) {
        return 0;
    }
    int res = GetSyscall().Ioctl(channelFd, msgType, data);
    if (res != 0) {
        UDX_ERR("filter \'%s\' send msg:0x%x failed!, errno:%s\n", filterName.c_str(), msgType, strerror(errno));
    }
    return res;
#else
    return 0;
#endif
}

int UdxFilterBase::SendMessage(int msgType)
{
#ifndef LINUX_BUILD
    // ioctrl
    if (IsPureUserMode()) {
        return 0;
    }
    int res = GetSyscall().Ioctl(channelFd, msgType);
    if (res != 0) {
        UDX_ERR("filter \'%s\' send msg:0x%x failed!, errno:%s\n", filterName.c_str(), msgType, strerror(errno));
    }
    return res;
#else
    return 0;
#endif
}

int32_t UdxFilterFactory::GetChannelFd()
{
    int fd = GetSyscall().Open(UDX_SERVICE_PATH, O_RDWR);
    if (fd < 0) {
        UDX_ERR("open device %s failed, errno:%s\n", UDX_SERVICE_PATH, strerror(errno));
        return -1;
    }

    std::string filterType = GetServiceName();
    struct udx_service_alloc_channel cmd;
    errno_t ret = memset_s(&cmd, sizeof(cmd), 0, sizeof(cmd));
    if (ret != EOK) {
        UDX_ERR("memset cmd failed, ret:%d\n", ret);
        GetSyscall().Close(fd);
        return -1;
    }
    cmd.base.type = UDX_CHANNEL_ALLOC;
    cmd.base.size = sizeof(cmd);
    ret = memcpy_s(cmd.name, sizeof(cmd.name), filterType.c_str(), filterType.size());
    if (ret != EOK) {
        UDX_ERR("memcpy_s cmd failed, ret:%d, filterType:%s\n", ret, filterType.c_str());
        GetSyscall().Close(fd);
        return -1;
    }

    int channel = GetSyscall().Ioctl(fd, UDX_CHANNEL_ALLOC, &cmd);
    if (channel < 0) {
        UDX_ERR("service ioctl failed: ret = %d, errno:%s\n", channel, strerror(errno));
        GetSyscall().Close(fd);
        return -1;
    }
    GetSyscall().Close(fd);
    UDX_ERR("UdxFilterBase alloc fd: %d for %s\n", channel, filterType.c_str());
    return channel;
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
    std::vector<std::string> filterType = factory->GetSupportFilterType();
    for (auto type : filterType) {
        UDX_INFO("RegistFilterFactory %s\n", type.c_str());
        (*filterFactories)[type] = factory;
    }
    return true;
}