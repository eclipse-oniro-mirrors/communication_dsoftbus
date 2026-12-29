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

#ifndef UDX_PIPELINE_H
#define UDX_PIPELINE_H
#include "filter_base.h"
#include <string>
#include <thread>
#include <memory>
#include <atomic>

struct KernelMsg {
    unsigned int msgSize;  // 消息头+消息体，单位：字节 sizeof(KernelMsg) + sizeof(Msg)
    unsigned int msgType;
    char data[];
};

enum RspMsgType {
    SetInputBQRsp = 0xffffff00,
    SetOutputBQRsp,
    AttachBufferIdRsp,
    PrepareRsp,
    StartRsp,
    StopRsp,
    ResetRsp,
    PauseRsp,
    ResumeRsp
};

struct RspMsgData {
    int status;
};

typedef std::function<void(UdxStatus, bool)> PipelineStatusChangeCb;
class UdxPipeline {
public:
    UdxPipeline();
    ~UdxPipeline();
    std::shared_ptr<UdxFilterBase> CreateUdxFilter(const std::string &filterType, const std::string &filterName);
    bool SetHeadFilter(const std::shared_ptr<UdxFilterBase> head);
    int Prepare();
    int Start();
    int Stop();
    int Reset();
    int Pause();
    int Resume();
    void ListenLoop();
    void ProcServiceMsg(int fd);
    bool SetStatusChangeCb(PipelineStatusChangeCb cb)
    {
        statChangeCb = cb;
        return true;
    }

private:
    bool CheckPipelineStatusChange();
    void CheckFilterStatusChange(std::shared_ptr<UdxFilterBase> &filter, KernelMsg *kernelMsg);

private:
    static UdxPipeFilterCreator filterCreator;
    std::map<int, std::shared_ptr<UdxFilterBase>> filters;
    std::vector<int> fdList;
    std::map<int, std::vector<uint8_t>> onMsgBuffer;
    std::shared_ptr<UdxFilterBase> headFilter;
    std::atomic<bool> running;
    UdxStatus curStatus;
    UdxStatus dstStatus;
    unsigned int switchedFilterCnt;
    PipelineStatusChangeCb statChangeCb;
    std::unique_ptr<std::thread> listenThread;
};

#endif