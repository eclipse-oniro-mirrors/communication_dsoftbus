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

#ifndef UDX_DSS_H
#define UDX_DSS_H

#include <mutex>
#include <condition_variable>
#include <string>
#include <sys/socket.h>
#include "pipeline.h"
#include "filter_base.h"
#include "udx_dfs_filter.h"
#include "udx_dfs_sink.h"
#include "udx_dfs_source.h"
#include "udx_dss_filter.h"
#include "udx_dss_sink.h"
#include "udx_dss_source.h"
#include "udx_dss_delegate.h"

namespace Udx {

#define UDX_DEFAULT_BUFFER_COUNT 2
#define UDX_DEFAULT_BUFFER_SIZE 4096

class UdxDssService : public std::enable_shared_from_this<UdxDssService> {
public:
    UdxDssService();
    virtual ~UdxDssService();

    virtual int Init();
    virtual int Prepare();
    virtual int Start();
    virtual int Stop();
    virtual int Reset();
    virtual int Pause();
    virtual int Resume();
    virtual int Complete();

    void SetFilePath(const std::string &filePath);
    std::string GetFilePath();

    void SetBufferCount(int count);
    int GetBufferCount() const;

    void SetBufferSize(size_t size);
    size_t GetBufferSize() const;

    void SetSessionId(int32_t sessionId);
    int GetSessionId();
    void SetMode(int32_t mode);
    int GetMode();
    void SetRecvLisenter(UdxDssRecvListener listener);
    void SetSendLisenter(UdxDssSendListener listener);
    void StatusCallbackForPipeline(UdxStatus status, bool isSuccess);
    int OnReportMsg(void *response, int len);
    int InitClient();
    int InitServer();

    int StartServer(int32_t sessionId, struct sockaddr_in *localAddr,
        socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
    int StartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
        socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
    int SendFiles(int sessionId, const char *files[], uint32_t fileNum, const char *userData);
    int SendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen);
    int RecvFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen);
    int StopServer(int32_t sessionId);
    int StopClient(int32_t sessionId);
    int CloseSession(int32_t sessionId);
    int GetCreateSessionId();
    int SetSpeed(int32_t sessionId, int32_t speed);

    int SetStoragePath(int sessionId, const char *path);
    int GetCapability(int sessionId, int *capability);

    int test(char *data, unsigned int size);
private:
    bool CreatePipeline();
    bool RegisterCallBack();
    bool CreateDShareSinkFilter();
    bool CreateDFileSourceFilter();
    bool CreateDShareSourceFilter();
    bool CreateDFileSinkFilter();
    bool CreateClientPipeline();
    bool CreateServerPipeline();

private:
    int m_bufferCount;
    size_t m_bufferSize;
    std::shared_ptr<UdxDfsSource> m_dfsSource;
    std::shared_ptr<UdxDssSink> m_dssSink;
    std::shared_ptr<UdxDfsSink> m_dfsSink;
    std::shared_ptr<UdxDssSource> m_dssSource;
    std::shared_ptr<UdxDssDelegate> m_dssDelegate;
    std::unique_ptr<UdxPipeline> m_pipeline;
    int m_mode;
    int m_sessionId;
    int m_dssId;
    int m_dfsId;
    UdxDssRecvListener m_recvListener;
    UdxDssSendListener m_sendListener;

    std::string m_filePath;

    bool m_isCompleted;
    std::mutex m_statusMutex;
    std::condition_variable m_statusCondition;
};

} // namespace Udx

#endif  // UDX_DSS_INTF_H