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
#ifndef __PIPELINE_H__
#define __PIPELINE_H__

#include "filter_base.h"
#include <string>
#include <memory>
#include <atomic>

namespace Udx {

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
    void ProcServiceMsg(int32_t fd);
    bool SetStatusChangeCb(PipelineStatusChangeCb cb)
    {
        statChangeCb = cb;
        return true;
    }

private:
    bool CheckPipelineStatusChange();
    void CheckFilterServiceStatus(std::shared_ptr<UdxFilterBase> &filter, uint32_t msgType, int32_t status);
    void CheckFilterServiceStatus(std::shared_ptr<UdxFilterBase> &filter, UdxMsg *msg);
    bool CheckFilterReturnRes(UdxFilterBase *filter, int32_t res, const std::string &request);
    void FilterListenerCb(std::shared_ptr<UdxFilterBase> filter, int msgType, const void *data, size_t dataLen);
private:
    static UdxPipeFilterCreator filterCreator;
    std::vector<std::shared_ptr<UdxFilterBase>> filters;
    std::shared_ptr<UdxFilterBase> headFilter;
    UdxStatus curStatus;
    UdxStatus dstStatus;
    uint32_t switchedFilterCnt;
    PipelineStatusChangeCb statChangeCb;
};

}

#endif