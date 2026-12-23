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
#include <memory>
#include <string>
#include <map>
#include <functional>
#include "ffrt_dynamic_graph.h"
#include <atomic>
#include <sys/ioctl.h>

enum MessageType {
    SetInputBQReq = 1,
    SetOutputBQReq,
    AttachBufferIdReq,
    MapBufferReq,
    PrepareReq,
    StartReq,
    StopReq,
    ResetReq,
    PauseReq,
    ResumeReq,
};

#define UDX_BUFFER_NODE_NUM (2)
#define UDX_IOCTL_CMD_SET_INPUT_BUFFERQUEUE _IOW('u', SetInputBQReq, struct Fifo[UDX_BUFFER_NODE_NUM])
#define UDX_IOCTL_CMD_SET_OUTPUT_BUFFERQUEUE _IOW('u', SetOutputBQReq, struct Fifo[UDX_BUFFER_NODE_NUM])
#define UDX_IOCTL_CMD_ATTACH_BUFFER _IOW('u', AttachBufferIdReq, unsigned int)
#define UDX_IOCTL_CMD_MAP_BUFFER _IOW('u', MapBufferReq, unsigned int)
#define UDX_IOCTL_CMD_PREPARE_REQ _IO('u', PrepareReq)
#define UDX_IOCTL_CMD_START_REQ _IO('u', StartReq)
#define UDX_IOCTL_CMD_STOP_REQ _IO('u', StopReq)
#define UDX_IOCTL_CMD_RESET_REQ _IO('u', ResetReq)
#define UDX_IOCTL_CMD_PAUSE_REQ _IO('u', PauseReq)
#define UDX_IOCTL_CMD_RESUME_REQ _IO('u', ResumeReq)

enum class UdxStatus { Stopped, Prepared, Running, Paused, None };

typedef std::function<void(int, void *, size_t)> AppListener;

#define USER_MODE_FILTER_CHANNEL -1
class UdxFilterBase : public std::enable_shared_from_this<UdxFilterBase> {
public:
    explicit UdxFilterBase(int channelFd, const std::string &filterName, size_t padNum = 1);

    UdxFilterBase(const UdxFilterBase &) = delete;
    virtual ~UdxFilterBase();

    bool AddAppListener(AppListener listener);

    bool Link(std::shared_ptr<UdxFilterBase> next, uint8_t idx = 0);
    bool SetInputBufferQueue(std::unique_ptr<UdxBufferQueue> &&queue);
    std::shared_ptr<UdxBufferQueue> GetInputBufferQueue();
    std::shared_ptr<UdxBufferQueue> GetOutputBufferQueue(uint8_t idx = 0);

    int Prepare();
    int Start();
    int Stop();
    int Reset();
    int Pause();
    int Resume();

    bool IsPureUserMode() const;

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

    int GetChannelFd() const
    {
        return channelFd;
    }

    UdxStatus GetCurStatus() const
    {
        return status;
    }

    void SetCurStatus(UdxStatus stat)
    {
        status = stat;
    }

    const std::string &GetFilterName()
    {
        return filterName;
    }

    std::vector<std::shared_ptr<UdxBufferQueue>> AttachBufferQueueBuffers(
        std::vector<std::shared_ptr<UdxBufferQueue>> &bufferQueues);

protected:
    virtual int doPrepare()
    {
        return 0;
    }
    virtual int doStart()
    {
        return 0;
    }
    virtual int doStop()
    {
        return 0;
    }
    virtual int doReset()
    {
        return 0;
    }
    virtual int doPause()
    {
        return 0;
    }
    virtual int doResume()
    {
        return 0;
    }
    virtual bool UseInputBufferForOutput(int idx)
    {
        return false;
    }

    virtual void OnEvent(int eventType, void *data, size_t dataLen) = 0;

    bool SetOutputBufferQueue(std::shared_ptr<UdxBufferQueue> &queue, uint8_t idx);
    int NotifyAppListeners(int msgType, void *data, size_t dataLen);

private:
    std::shared_ptr<UdxBufferQueue> inputBufferQueue;
    std::vector<std::shared_ptr<UdxBufferQueue>> outputBufferQueue;
    std::vector<std::shared_ptr<UdxFilterBase>> nextFilters;
    std::vector<AppListener> listeners;
    int channelFd;
    std::string filterName;
    std::atomic<UdxStatus> status;
};

class UdxFilterFactory {
public:
    virtual ~UdxFilterFactory() = default;
    virtual std::shared_ptr<UdxFilterBase> CreateFilter(
        const std::string &filterTyp, const std::string &filterName) = 0;
    virtual const std::string GetSupportFilterType() = 0;
    virtual const std::string GetServiceName() = 0;

protected:
    int GetChannelFd();
};

class UdxPipeFilterCreator {
public:
    static std::shared_ptr<UdxFilterBase> CreateUdxFilter(const std::string &filterTyp, const std::string &filterName);
    static bool RegistFilterFactory(UdxFilterFactory *factory);

private:
    static std::map<std::string, UdxFilterFactory *> *filterFactories;
};

#define ADD_FILTER_FACTORY(filterFactory) \
__attribute__((constructor)) void Add ## filterFactory ## Factory() { \
    static filterFactory factory; \
    UdxPipeFilterCreator::RegistFilterFactory(&factory); \
}

#endif