/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#include <iostream>
#include <cstring>
#include <memory>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <linux/dma-heap.h>
#include <functional>
#include "buffer_queue.h"
#include "udx_dss_ioctl.h"
#include "udx_dss.h"
#include "udx_dss_delegate.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS"

namespace Udx {

UdxDssService::UdxDssService()
    : m_bufferCount(UDX_DEFAULT_BUFFER_COUNT), m_bufferSize(UDX_DEFAULT_BUFFER_SIZE), m_dfsSource(nullptr),
      m_dssSink(nullptr), m_dfsSink(nullptr), m_dssSource(nullptr), m_dssDelegate(nullptr), m_pipeline(nullptr),
      m_mode(0), m_sessionId(0), m_dssId(0), m_dfsId(0), m_recvListener(nullptr), m_sendListener(nullptr),
      m_filePath(""), m_isCompleted(false)
{
    UDX_INFO("[UdxDssService] dss service created.");
    m_pipeline = std::make_unique<UdxPipeline>();
    m_pipeline->SetStatusChangeCb(
        std::bind(&UdxDssService::StatusCallbackForPipeline, this, std::placeholders::_1, std::placeholders::_2));
    m_mode = 0;
    m_sessionId = 0;
    m_isCompleted = true;
}

UdxDssService::~UdxDssService()
{
    UDX_INFO("[UdxDssService] dfs service destroyed.");
}
int UdxDssService::Init()
{
    UDX_INFO("[UdxDssService] dfs service init success.");
    return 0;
}

int UdxDssService::InitClient()
{
    if (!CreateClientPipeline() || !RegisterCallBack()) {
        return -1;
    }
    UDX_INFO("[UdxDssService] dfs service init client success.");
    return 0;
}

int UdxDssService::InitServer()
{
    if (!CreateServerPipeline() || !RegisterCallBack()) {
        return -1;
    }
    UDX_INFO("[UdxDssService] dfs service init server success.");
    return 0;
}

int UdxDssService::Start()
{
    return m_pipeline->Start();
}

int UdxDssService::Stop()
{
    return m_pipeline->Stop();
}

int UdxDssService::Reset()
{
    return m_pipeline->Reset();
}

int UdxDssService::Pause()
{
    return m_pipeline->Pause();
}

int UdxDssService::Resume()
{
    return m_pipeline->Resume();
}

int UdxDssService::Complete()
{
    if (m_isCompleted) {
        return m_pipeline->Stop();
    }
    return 0;
}

int UdxDssService::Prepare()
{
    int ret = m_pipeline->Prepare();
    if (ret != 0) {
        UDX_ERR("[UdxDssService] dss service prepare failed.");
        return ret;
    }
    UDX_INFO("[UdxDssService] dss service prepare done.");
    return ret;
}

void UdxDssService::SetFilePath(const std::string &filePath)
{
    m_filePath = filePath;
}

std::string UdxDssService::GetFilePath()
{
    return m_filePath;
}

void UdxDssService::SetSessionId(int32_t sessionId)
{
    m_sessionId = sessionId;
}
int UdxDssService::GetSessionId()
{
    return m_sessionId;
}

int UdxDssService::GetCreateSessionId()
{
    unsigned int res = (static_cast<unsigned int>(m_dssId) << 4UL) | static_cast<unsigned int>(m_dfsId);
    return static_cast<int>(res);
}

void UdxDssService::SetMode(int32_t mode)
{
    m_mode = mode;
}
int UdxDssService::GetMode()
{
    return m_mode;
}
void UdxDssService::SetBufferCount(int count)
{
    m_bufferCount = count;
}

int UdxDssService::GetBufferCount() const
{
    return m_bufferCount;
}

void UdxDssService::SetBufferSize(size_t size)
{
    m_bufferSize = size;
}

size_t UdxDssService::GetBufferSize() const
{
    return m_bufferSize;
}

void UdxDssService::SetRecvLisenter(UdxDssRecvListener listener)
{
    m_recvListener = listener;
}
void UdxDssService::SetSendLisenter(UdxDssSendListener listener)
{
    m_sendListener = listener;
}

bool UdxDssService::CreateDShareSinkFilter()
{
    m_dssSink =
        std::static_pointer_cast<UdxDssSink>(m_pipeline->CreateUdxFilter(UDX_DSS_SINK_NAME, UDX_DSS_SERVICE_DEV));
    if (m_dssSink == nullptr) {
        UDX_ERR("[UdxDssService] CreateDShareFilter: failed to create dss sink.");
        return false;
    }

    std::shared_ptr<UdxBufferQueue> dataInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(GetBufferCount());
    if (dataInputQueue == nullptr) {
        UDX_ERR("[UdxDssService] CreateDFileFilter: failed to allocate buffer queue.");
        return false;
    }

    for (int i = 0; i < GetBufferCount(); i++) {
        auto buffer = UdxBufferAllocator::Alloc(GetBufferSize(), AllocBufferFlag::UDX_BUFFER_FLAG_UNCACHED);
        if (!dataInputQueue->AttachUdxBuffer(buffer)) {
            UDX_ERR("[UdxDssService] CreateDFileFilter: failed to add buffer to buffer queue.");
            return false;
        }
    }

    if (!m_dssSink->SetInputBufferQueue(dataInputQueue)) {
        UDX_ERR("[UdxDssService] CreateDFileFilter: failed to set input buffer queue.");
        return false;
    }

    return true;
}

bool UdxDssService::CreateDFileSourceFilter()
{
    UDX_ERR("[UdxDssService] CreatePipeline: create file source.");
    m_dfsSource =
        std::static_pointer_cast<UdxDfsSource>(m_pipeline->CreateUdxFilter(UDX_DFS_SOURCE_NAME, UDX_DFS_SERVICE_DEV));
    if (m_dfsSource == nullptr) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to create file source.");
        return false;
    }

    return true;
}

bool UdxDssService::CreateDShareSourceFilter()
{
    m_dssSource =
        std::static_pointer_cast<UdxDssSource>(m_pipeline->CreateUdxFilter(UDX_DSS_SOURCE_NAME, UDX_DSS_SERVICE_DEV));
    if (m_dssSource == nullptr) {
        UDX_ERR("[UdxDssService] CreateDShareFilter: failed to create dss source.");
        return false;
    }

    return true;
}

bool UdxDssService::CreateDFileSinkFilter()
{
    m_dfsSink =
        std::static_pointer_cast<UdxDfsSink>(m_pipeline->CreateUdxFilter(UDX_DFS_SINK_NAME, UDX_DFS_SERVICE_DEV));
    if (m_dfsSink == nullptr) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to create file sink.");
        return false;
    }

    std::shared_ptr<UdxBufferQueue> dataInputQueue = UdxBufferQueueManager::AllocUdxBufferQueue(GetBufferCount());
    if (dataInputQueue == nullptr) {
        UDX_ERR("[UdxDssService] CreateDFileFilter: failed to allocate buffer queue.");
        return false;
    }

    for (int i = 0; i < GetBufferCount(); i++) {
        auto buffer = UdxBufferAllocator::Alloc(GetBufferSize(), AllocBufferFlag::UDX_BUFFER_FLAG_UNCACHED);
        if (!dataInputQueue->AttachUdxBuffer(buffer)) {
            UDX_ERR("[UdxDssService] CreateDFileFilter: failed to add buffer to buffer queue.");
            return false;
        }
    }

    if (!m_dfsSink->SetInputBufferQueue(dataInputQueue)) {
        UDX_ERR("[UdxDssService] CreateDFileFilter: failed to set input buffer queue.");
        return false;
    }

    return true;
}

bool UdxDssService::CreateClientPipeline()
{
    int taskId = 0;
    UDX_ERR("[UdxDssService] CreateClientPipeline called.");
    if (!CreateDShareSinkFilter()) {
        return false;
    }
    UDX_ERR("[UdxDssService] CreateDShareSinkFilter done.");
    if (!CreateDFileSourceFilter()) {
        return false;
    }
    UDX_ERR("[UdxDssService] CreateDFileSourceFilter done.");
    m_dfsSource->UdxDfsGetTaskId(&taskId);
    m_dssSink->UdxDssSetDstTaskId(taskId);
    UDX_INFO("[UdxDssService] m_dfsSource taskid is %d", taskId);
    m_dfsId = taskId;
    m_dssSink->UdxDssGetTaskId(&taskId);
    m_dfsSource->UdxDfsSetDstTaskId(taskId);
    UDX_INFO("[UdxDssService] m_dssSink taskid is %d", taskId);
    m_dssId = taskId;

    if (!m_dfsSource->Link(m_dssSink)) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to link dss filter and dfs filter.");
        return false;
    }
    if (!m_pipeline->SetHeadFilter(m_dfsSource)) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to set head filter.");
        return false;
    }

    return true;
}

bool UdxDssService::CreateServerPipeline()
{
    int taskId = 0;
    if (!CreateDFileSinkFilter() || !CreateDShareSourceFilter()) {
        return false;
    }
    m_dfsSink->UdxDfsGetTaskId(&taskId);
    m_dssSource->UdxDssSetDstTaskId(taskId);
    UDX_INFO("[UdxDssService] m_dfsSink taskid is %d", taskId);
    m_dfsId = taskId;
    m_dssSource->UdxDssGetTaskId(&taskId);
    m_dfsSink->UdxDfsSetDstTaskId(taskId);
    UDX_INFO("[UdxDssService] m_dssSource taskid is %d", taskId);
    m_dssId = taskId;

    if (!m_dssSource->Link(m_dfsSink)) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to link dss filter and dfs filter.");
        return false;
    }
    if (!m_pipeline->SetHeadFilter(m_dssSource)) {
        UDX_ERR("[UdxDssService] CreatePipeline: failed to set head filter.");
        return false;
    }

    return true;
}

void UdxDssService::StatusCallbackForPipeline(UdxStatus status, bool isSuccess)
{
    UDX_ERR("[UdxDssService] UdxDssService::StatusCallbackForPipeline %d %d", (int)status, isSuccess);
    m_statusCondition.notify_all();
}

bool UdxDssService::RegisterCallBack()
{
    using namespace std::placeholders;

    std::shared_ptr<UdxDssFilterDelegate> dssDelegate = UdxDssFilterDelegate::CreateDelegate();
    if (dssDelegate == nullptr) {
        UDX_ERR("[UdxDssService] RegisterCallBack: failed to create delegate.");
        return false;
    }

    dssDelegate->DssReportMsg = std::bind(&UdxDssService::OnReportMsg, this, _1, _2);
    if (m_dssSink != nullptr) {
        if (!m_dssSink->SetDelegate(dssDelegate)) {
            UDX_ERR("[UdxDssService] RegisterCallBack: failed to set delegate.");
            return false;
        }
        UDX_ERR("[UdxDssService] RegisterCallBack: dss sink delegate.");
    }
    if (m_dssSource != nullptr) {
        if (!m_dssSource->SetDelegate(dssDelegate)) {
            UDX_ERR("[UdxDssService] RegisterCallBack: failed to set delegate.");
            return false;
        }
        UDX_ERR("[UdxDssService] RegisterCallBack: dss source delegate.");
    }
    return true;
}

int UdxDssService::OnReportMsg(void *response, int len)
{
    UdxDssMsg *msg = (UdxDssMsg *)response;
    UDX_ERR("[%s]msgType: %d, file_id: %d\n", __func__, msg->msgType, msg->fileId);
    if (m_recvListener != nullptr) {
        m_recvListener(m_sessionId, msg, len);
    }
    if (m_sendListener != nullptr) {
        m_sendListener(m_sessionId, msg, len);
    }
    return 0;
}

int UdxDssService::StartServer(
    int32_t sessionId, struct sockaddr_in *localAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    int ret = 0;
    if (m_mode == DSS_MODE_SERVER) {
        ret = m_dssSource->StartServer(sessionId, localAddr, addrLen, key, keyLen);
        if (ret != 0) {
            UDX_ERR("[UdxDssService] StartServer failed.");
        }
    } else {
        UDX_ERR("[UdxDssService] StartServer failed, mode is not server.");
        ret = -1;
    }
    UDX_ERR("[UdxDssService] StartServer done.");
    return ret;
}

int UdxDssService::StartClient(
    int32_t sessionId, struct sockaddr_in *srvAddr, socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    int ret = 0;
    if (m_mode == DSS_MODE_CLIENT) {
        ret = m_dssSink->StartClient(sessionId, srvAddr, addrLen, key, keyLen);
    if (ret != 0) {
            UDX_ERR("[UdxDssService] StartClient failed.");
        }
    } else {
        UDX_ERR("[UdxDssService] StartClient failed, mode is not supported");
        ret = -1;
    }
    return ret;
}

int UdxDssService::StopServer(int32_t sessionId)
{
    int ret = 0;
    if (m_dssSource) {
        ret = m_dssSource->StopServer(sessionId);
        if (ret != 0) {
            UDX_ERR("[UdxDssService] StopServer failed.");
        }
    } else {
        UDX_ERR("[UdxDssService] m_dssSource not exist.");
    }
    CloseSession(sessionId);
    return ret;
}

int UdxDssService::StopClient(int32_t sessionId)
{
    int ret = 0;
    if (m_dssSink) {
        ret = m_dssSink->StopClient(sessionId);
        if (ret != 0) {
            UDX_ERR("[UdxDssService] StopClient failed.");
        }
    } else {
        UDX_ERR("[UdxDssService] m_dssSink not exist.");
    }
    CloseSession(sessionId);
    return ret;
}

int UdxDssService::CloseSession(int32_t sessionId)
{
    int ret = 0;
    m_dfsSource.reset();
    m_dssSink.reset();
    m_dfsSink.reset();
    m_dssSource.reset();
    if (m_pipeline) {
        m_pipeline->Stop();
        m_pipeline->Reset();
        m_pipeline.reset();
    }
    return ret;
}

int UdxDssService::SendFiles(int sessionId, const char *files[], uint32_t fileNum, const char *userData)
{
    int ret = m_dssSink->SendFiles(sessionId, files, fileNum, userData);
    if (ret != 0) {
        UDX_ERR("[UdxDssService] SendFiles failed.");
        return ret;
    }
    return 0;
}

int UdxDssService::SendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    int ret;
    if ((m_mode != DSS_MODE_CLIENT) || (m_dssSink == nullptr) || (m_dfsSource == nullptr) || (fileCtxList == nullptr)) {
        UDX_ERR("[UdxDssService] SendFiles failed.");
        return -1;
    }
    ret = m_dfsSource->UdxDfsSetFdList(fileCtxList, listLen, true);
    if (ret != 0) {
        UDX_ERR("[UdxDssService] dfs SendFiles failed.");
        return ret;
    }

    return 0;
}

int UdxDssService::RecvFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    int ret;
    if ((m_mode != DSS_MODE_SERVER) || (m_dssSource == nullptr) || (m_dfsSink == nullptr) || (fileCtxList == nullptr)) {
        UDX_ERR("[UdxDssService] RecvFiles failed.");
        return -1;
    }
    ret = m_dfsSink->UdxDfsSetFdList(fileCtxList, listLen, false);
    if (ret != 0) {
        UDX_ERR("[UdxDssService] RecvFiles failed.");
        return ret;
    }

    return 0;
}

int UdxDssService::SetStoragePath(int sessionId, const char *path)
{
    if ((path == nullptr) || (strlen(path) == 0) || (m_dssSource == nullptr)) {
        UDX_ERR("[UdxDssService] SetStoragePath failed.");
        return -1;
    }
    int ret = m_dssSource->SetStoragePath(sessionId, path);
    if (ret != 0) {
        UDX_ERR("[UdxDssService] SetStoragePath failed.");
        return ret;
    }
    return 0;
}

int UdxDssService::GetCapability(int sessionId, int *capability)
{
    int ret = 0;
    if (m_mode == DSS_MODE_CLIENT) {
        if ((capability == nullptr) || (m_dssSink == nullptr)) {
            UDX_ERR("[UdxDssService] GetCapability failed.");
            return -1;
        }
        ret = m_dssSink->GetCapability(sessionId, capability);
        if (ret != 0) {
            UDX_ERR("[UdxDssService] GetCapability failed.");
        }
    } else {
        if ((capability == nullptr) || (m_dssSource == nullptr)) {
            UDX_ERR("[UdxDssService] GetCapability bad param.");
            return -1;
        }
        ret = m_dssSource->GetCapability(sessionId, capability);
        if (ret != 0) {
            UDX_ERR("[UdxDssService] GetCapability failed.");
        }
    }
    return 0;
}

int UdxDssService::SetSpeed(int32_t sessionId, int32_t speed)
{
    if (m_dssSink == nullptr) {
        UDX_ERR("dss sink not available.\n");
        return -1;
    }
    int ret = m_dssSink->SetSpeed(sessionId, speed);
    if (ret != 0) {
        UDX_ERR("[%s] ret %d\n", __func__, ret);
        return ret;
    }
    return 0;
}

int UdxDssService::test(char *data, unsigned int size)
{
    int ret = m_dfsSource->test(data, size);
    if (ret != 0) {
        UDX_ERR("[UdxDssService] dfs SendFiles failed.");
        return ret;
    }
    return 0;
}

} // namespace Udx