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
#ifndef __UDX_FILTER_BASE_H__
#define __UDX_FILTER_BASE_H__

#include "filter_msg.h"
#include "udx_manager.h"
#include "buffer_queue.h"
#include "udx/v1_0/iudx_filter.h"

#include <vector>
#include <atomic>
#include <functional>

namespace Udx {

enum class UdxStatus { Stopped, Prepared, Running, Paused, None };

class UdxFilterBase;
typedef std::function<void(std::shared_ptr<UdxFilterBase>, int, const void *, size_t)> AppListener;
class UdxFilterBase : public std::enable_shared_from_this<UdxFilterBase> {
public:
    UdxFilterBase(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
         OHOS::HDI::Udx::V1_0::UdxFilter& handle);
    virtual ~UdxFilterBase();
    std::string GetCapbility();
    bool SetInputBufferQueue(std::shared_ptr<UdxBufferQueue> queue, uint32_t idx = 0);
    std::shared_ptr<UdxBufferQueue> GetInputBufferQueue();
    std::shared_ptr<UdxBufferQueue> GetOutputBufferQueue(uint32_t idx = 0);
    bool Link(std::shared_ptr<UdxFilterBase> next, uint8_t idx = 0);
    const std::string &GetFilterName()
    {
        return filterName;
    }
    void* GetMessageBuffer(uint32_t size);
    bool SendMessage(const void* msg);
    int SendMessage(int msgType, void *data, size_t dataLen);

    bool AddAppListener(AppListener listener);
    int NotifyAppListeners(int msgType, const void *data, size_t dataLen);
    virtual void OnMessage(int msgType, const void *data, size_t dataLen)
    {
        NotifyAppListeners(msgType, data, dataLen);
    }

    UdxStatus GetCurStatus() const
    {
        return status;
    }

    void SetCurStatus(UdxStatus stat)
    {
        status = stat;
    }

    int Prepare();
    int Start();
    int Stop();
    int Reset();
    int Pause();
    int Resume();

    virtual bool IsPureUserMode() const { return true; }

protected:
    virtual int Prepare_() { return 0; }
    virtual int Start_() { return 0; }
    virtual int Stop_() { return 0; }
    virtual int Reset_() { return 0; }
    virtual int Pause_() { return 0; }
    virtual int Resume_() { return 0; }

    const OHOS::HDI::Udx::V1_0::UdxFilter& GetFilterHandle();

private:
    std::string filterName;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> filterObj;
    OHOS::HDI::Udx::V1_0::UdxFilter filterHandle;
    std::vector<std::shared_ptr<UdxBufferQueue>> inputQueues;
    std::vector<std::shared_ptr<UdxBufferQueue>> outputQueues;
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxMessageCallback> msgCallback;
    std::vector<AppListener> listeners;
    std::atomic<UdxStatus> status{UdxStatus::Stopped};
    OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxManager> manager;
};

class UdxFilterFactory {
public:
    virtual ~UdxFilterFactory() = default;
    virtual std::shared_ptr<UdxFilterBase> CreateFilter(
        const std::string &filterTyp, const std::string &filterName) = 0;
    virtual std::vector<std::string> GetSupportFilterType() = 0;
    virtual std::string GetServiceName() = 0;

protected:
    int32_t AllocFilterByHDI(const std::string& filterType, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter> &filterObj,
        OHOS::HDI::Udx::V1_0::UdxFilter &filterHandle);
};

class UdxPipeFilterCreator {
public:
    /**
     * @brief Create a Udx Filter object
     *
     * @param filterTyp filter type, define by each filter developer
     * @param filterName filter name, used by framework for log and debug, should be unique in one pipeline
     * @return std::shared_ptr<UdxFilterBase>
     */
    static std::shared_ptr<UdxFilterBase> CreateUdxFilter(const std::string &filterTyp, const std::string &filterName);
    static bool RegistFilterFactory(UdxFilterFactory *factory);
private:
    static std::map<std::string, UdxFilterFactory *> *filterFactories;
};

#define ADD_FILTER_FACTORY(filterFactory)                           \
    __attribute__((constructor)) void Add##filterFactory##Factory() \
    {                                                               \
        static filterFactory factory;                               \
        UdxPipeFilterCreator::RegistFilterFactory(&factory);        \
    }

}

#endif