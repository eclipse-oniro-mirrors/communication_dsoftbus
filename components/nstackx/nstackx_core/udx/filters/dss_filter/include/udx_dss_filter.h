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

#ifndef UDX_DSS_FILTER_H
#define UDX_DSS_FILTER_H

#include <string>
#include <mutex>
#include <condition_variable>
#include <sys/socket.h>
#include <netinet/in.h>
#include <thread>

#include "buffer_queue.h"
#include "filter_base.h"
#include "udx_dss_ioctl.h"
#include "udx_dss_filter_delegate.h"
#include <udx_dss_intf.h>

namespace Udx {

#define UDX_DSS_FILTER_NAME "udx_dss_filter"

typedef enum {
    DSS_OPEN_EVENT = 0,
    DSS_CLOSE_EVENT,
    DSS_READ_EVENT,
    DSS_WRITE_EVENT,
    DSS_LSEEK_EVENT,
    DSS_STAT_EVENT,
    DSS_CHMOD_EVENT,
    DSS_CHOWN_EVENT,
    DSS_FSTAT_EVENT,
    DSS_ACCESS_EVENT,
    DSS_UNLINK_EVENT,
    DSS_RENAME_EVENT,
    DSS_FTRUNCATE_EVENT,
    DSS_SET_FD_LIST_EVENT,
    DSS_SET_FILE_NAME_LIST_EVENT,
    DSS_EVENT_MAX,
} DssEventType;

#define DSS_MAX_FILE_CNT 500
#define DSS_MAX_FILE_PATH_LEN 256

#pragma pack(push)
#pragma pack(4)

struct DssOpenSessionPara {
    int sessionId;
};

struct StartServerPara {
    int32_t sessionId;
    struct sockaddr_in localAddr;
    socklen_t addrLen;
    uint8_t key[32];
    uint32_t keyLen;
    int fd;
};

struct StartClientPara {
    int32_t sessionId;
    struct sockaddr_in srvAddr;
    socklen_t addrLen;
    uint8_t key[32];
    uint32_t keyLen;
    int fd;
};

struct SendFileNamePara {
    int sessionId;
    uint32_t fileNum;
    char filePath[0][DSS_MAX_FILE_PATH_LEN];
};

struct SendFileFdPara {
    int sessionId;
    UdxFileCtxList fileCtxList;
};

struct StopServerPara {
    int32_t sessionId;
};

struct StopClientPara {
    int32_t sessionId;
};

struct CloseSessionPara {
    int32_t sessionId;
};

struct SetStoragePathPara {
    int sessionId;
    char path[256];
};

struct GetCapabilityPara {
    int sessionId;
    int capability;
};

struct SetSpeedPara {
    int sessionId;
    int speed;
};

#pragma pack(pop)

class UdxDssFilter : public UdxFilterBase {
public:
    UdxDssFilter(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
         OHOS::HDI::Udx::V1_0::UdxFilter& handle);
    virtual ~UdxDssFilter();

    bool SetDelegate(std::shared_ptr<UdxDssFilterDelegate> delegate);
    bool SetDssPath(const std::string &dssPath);
    int UdxDssOpenSesion(int openSessionId);

    int StartServer(int32_t sessionId, struct sockaddr_in *localAddr,
        socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
    int StartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
        socklen_t addrLen, const uint8_t *key, uint32_t keyLen);
    int SendFiles(int sessionId, const char *files[], uint32_t fileNum, const char *userData);
    int SendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen);
    int StopServer(int32_t sessionId);
    int StopClient(int32_t sessionId);
    int CloseSession(int32_t sessionId);
    int SetStoragePath(int sessionId, const char *path);
    int GetCapability(int sessionId, int *capability);
    int UdxDssGetTaskId(int *taskId);
    int UdxDssSetDstTaskId(int taskId);
    int SetSpeed(int32_t sessionId, int32_t speed);

    void OnMessage(int msgType, const void *data, size_t dataLen) override;

protected:
    std::shared_ptr<UdxDssFilterDelegate> GetDelegate() const;

    virtual int doPrepare();
    virtual int doStart();
    virtual int doStop();
    virtual int doReset();
    virtual int doPause();
    virtual int doResume();

    int TcpServer(struct StartServerPara &para);
    int ServerOffload(struct StartServerPara &para);
    int TcpClient(struct StartClientPara &para);

private:
    std::string m_dssPath;
    std::shared_ptr<UdxDssFilterDelegate> m_delegate;
    std::mutex m_mutex;
    std::condition_variable m_condition;
    std::thread m_thread;
    int tcpFd;
    int connFd;
    int32_t m_startServerSessionId;
};

} // namespace Udx

#endif  // UDX_DSS_FILTER_H