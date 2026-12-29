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
#ifndef __FILTER_H__
#define __FILTER_H__

#include "buffer_queue.h"
#include "filter_msg.h"
#include <memory>
#include <string>
#include <map>
#include <functional>
#include <atomic>
#include "notify_proxy_cpp.h"

enum class DevType {
    none,
    hts,
    ffrt,
    gpu,
    npu,
    tscpu,
    isp,
    dss,
    venc,
    vdec,
    audio,
    senserhub,
    ipp,
    aae,
    dpa,
    dfa,
    cpu,
    aicg,
    aiv,
};

enum class UdxStatus { Stopped, Prepared, Running, Paused, None };

class UdxFilterBase;
typedef std::function<void(std::shared_ptr<UdxFilterBase>, int, void *, size_t)> AppListener;

#define USER_MODE_FILTER_CHANNEL (-1)
class UdxFilterBase : public std::enable_shared_from_this<UdxFilterBase> {
public:
    /**
     * @brief Construct a new Udx Filter Base object
     *
     * @param channelFd channel which is get from udx_service dev node, -1 represent this filter is only in user mode
     * @param padNum filter output param number
     */
    explicit UdxFilterBase(int32_t channelFd, const std::string &filterName, size_t padNum = 1);
    // 禁用拷贝构造
    UdxFilterBase(const UdxFilterBase &) = delete;
    virtual ~UdxFilterBase();

    bool AddAppListener(AppListener listener);
    // to pipeline constructor
    /**
     * @brief Link the next filter
     *
     * @param next next filter
     * @param idx link next filter to which output
     * @return true success
     * @return false failed
     */
    bool Link(std::shared_ptr<UdxFilterBase> next, uint8_t idx = 0);
    bool OnLinked(std::shared_ptr<UdxFilterBase> prev);

    virtual bool SetMsgBuffer(std::unique_ptr<UdxBuffer> &&buffer);
    virtual int WriteMsgBuffer(char *data, size_t dataLen, int offset = 0);
    virtual int ReadMsgBuffer(char *data, size_t dataLen, int offset = 0);

    /**
     * @brief Set the Input Buffer Queue object
     *
     * @param queue bufferqueue object which has buffers
     * @return true success
     * @return false failed
     */
    virtual bool SetInputBufferQueue(std::unique_ptr<UdxBufferQueue> &&queue);

    /**
     * @brief Get the Input Buffer Queue object
     *
     * @return std::shared_ptr<UdxBufferQueue> input bufferqueue object
     */
    std::shared_ptr<UdxBufferQueue> GetInputBufferQueue();
    std::shared_ptr<UdxBufferQueue> GetOutputBufferQueue(uint8_t idx = 0);

    /**
     * @brief called by pipeline when pipeline prepare
     *
     * @return int -1 failed, EAGAIN for async response
     */
    int Prepare();
    int Start();
    int Stop();
    int Reset();
    int Pause();
    int Resume();

    /**
     * @brief Is the filter only in user mode
     *
     * @return true
     * @return false
     */
    virtual bool IsPureUserMode() const;

    // to Filter inheritor
    /**
     * @brief Called by Buffer Queue, use this function to allow filter access bufferqueue memory
     *
     * @param bufferId attached buffer id
     * @return true success
     * @return false failed
     */
    int SendMessage(int msgType, void *data, size_t dataLen);
    int SendMessage(int msgType, void *data);
    int SendMessage(int msgType);
    int SendCtrlEvent(int evetType, void *data, size_t dataLen);
    virtual void OnMessage(int msgType, void *data, size_t dataLen)
    {
        NotifyAppListeners(msgType, data, dataLen);
    }

    virtual DevType GetHTSDevInfo()
    {
        return DevType::cpu;
    }

    int32_t GetChannelFd() const
    {
        return channelFd;
    }

    UdxStatus GetCurStatus() const
    {
        return status;
    }

    /**
     * @brief Set the Current filter Status
     *
     * @param stat
     */
    void SetCurStatus(UdxStatus stat)
    {
        status = stat;
    }

    /**
     * @brief Get the Filter object name
     *
     * @return const std::string& filter name
     */
    const std::string &GetFilterName()
    {
        return filterName;
    }

    std::vector<std::shared_ptr<UdxBufferQueue>> AttachBufferQueueBuffers(
        std::vector<std::shared_ptr<UdxBufferQueue>> &bufferQueues);

protected:
    virtual int Prepare_()
    {
        return 0;
    }
    virtual int Start_()
    {
        return 0;
    }
    virtual int Stop_()
    {
        return 0;
    }
    virtual int Reset_()
    {
        return 0;
    }
    virtual int Pause_()
    {
        return 0;
    }
    virtual int Resume_()
    {
        return 0;
    }
    virtual bool UseInputBufferForOutput(int idx)
    {
        if ((unsigned long)idx >= outputBufferQueue.size()) {
            return false;
        }
        return false;
    }

    // todo:统一删除
    virtual void OnEvent(int eventType, void *data, size_t dataLen) = 0;
    virtual void OnBufferUpdate(UdxBufferQueue *queue, bool isInput, uint32_t idx);

    virtual bool SetOutputBufferQueue(std::shared_ptr<UdxBufferQueue> &queue, uint8_t idx);
    int NotifyAppListeners(int msgType, void *data, size_t dataLen);

    int32_t SendResp(enum MessageType request, int32_t status);

    bool SendMapBufferMsg(bool inputQ, std::shared_ptr<UdxBufferQueue> &bufferQueue);

    bool UpdateNotifyIdMap();
    bool NotifyLink();
private:
    void InvokeBufferUpdate(notify_event_t *event);
private:
    std::unique_ptr<UdxBuffer> msgBuffer;
    std::shared_ptr<UdxBufferQueue> inputBufferQueue;
    std::vector<std::shared_ptr<UdxBufferQueue>> outputBufferQueue;
    std::vector<std::shared_ptr<UdxFilterBase>> nextFilters;
    std::map<uint64_t, std::pair<bool, uint8_t>> notifyIdToQ;
    std::vector<AppListener> listeners;
    int channelFd;
    std::string filterName;
    std::vector<int32_t> usedBufferFd;
    std::atomic<UdxStatus> status;
    std::shared_ptr<NotifyInstance> notify;
};

class UdxFilterFactory {
public:
    virtual ~UdxFilterFactory() = default;
    virtual std::shared_ptr<UdxFilterBase> CreateFilter(
        const std::string &filterTyp, const std::string &filterName) = 0;
    virtual std::vector<std::string> GetSupportFilterType() = 0;
    virtual std::string GetServiceName() = 0;

protected:
    int32_t GetChannelFd();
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

#endif