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
#include <fstream>
#include <cstring>
#include <unistd.h>
#include <linux/dma-heap.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/time.h>
#include <cstdio>
#include <securec.h>
#include "include/udx_dss_filter.h"
#include "udx_dss_ioctl.h"
#include "udx_dss_filter.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS"

constexpr int SENDBUF_SIZE = 16 * 1024 * 1024; // 16M
constexpr int RECVBUF_SIZE = 16 * 1024 * 1024; // 16M
constexpr int DPA_STATUS = 101;
constexpr unsigned int SK_MIGRATE_OK = 2;
constexpr int SO_OFFLOAD = 255;
constexpr size_t HEX_DUMP_BYTES_PER_LINE = 16;
constexpr long OFFLOAD_WAIT_TIMEOUT_US = 5 * 1000 * 1000;
constexpr useconds_t OFFLOAD_POLL_INTERVAL_US = 100 * 1000;

namespace Udx {

constexpr uint64_t UDX_DSS_FD_TAG = 0xD000903ULL << 32;
constexpr uint32_t UDX_DSS_FD_TAG_TCP = 1;
constexpr uint32_t UDX_DSS_FD_TAG_CONN = 2;

static uint64_t GetFdTag(uint32_t tagValue)
{
    return UDX_DSS_FD_TAG | tagValue;
}

static void TagFdOwner(int fd, uint32_t tagValue)
{
    if (fd >= 0) {
        fdsan_exchange_owner_tag(fd, 0, GetFdTag(tagValue));
    }
}

static int CloseFdWithTag(int fd, uint32_t tagValue)
{
    if (fd < 0) {
        return -1;
    }
    int ret = fdsan_close_with_tag(fd, GetFdTag(tagValue));
    if (ret != 0) {
        UDX_ERR("[UdxDssFilter] fdsan_close_with_tag fd %d failed, errno: %s", fd, strerror(errno));
    }
    return ret;
}

UdxDssFilter::UdxDssFilter(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                           OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxFilterBase(filterName, obj, handle), m_dssPath(""), m_delegate(nullptr), tcpFd(-1), connFd(-1),
      m_startServerSessionId(-1)
{}

UdxDssFilter::~UdxDssFilter()
{
    if (tcpFd >= 0) {
        shutdown(tcpFd, SHUT_RDWR);
    }
    if (connFd >= 0) {
        shutdown(connFd, SHUT_RDWR);
    }
    if (m_thread.joinable()) {
        m_thread.join();
    }
    if (connFd >= 0) {
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
    }
    if (tcpFd >= 0) {
        CloseFdWithTag(tcpFd, UDX_DSS_FD_TAG_TCP);
        tcpFd = -1;
    }
}

bool UdxDssFilter::SetDelegate(std::shared_ptr<UdxDssFilterDelegate> delegate)
{
    if (delegate == nullptr) {
        UDX_ERR("[UdxDssFilter] SetDelegate: delegate is nullptr.");
        return false;
    }
    m_delegate = delegate;
    return true;
}

std::shared_ptr<UdxDssFilterDelegate> UdxDssFilter::GetDelegate() const
{
    return m_delegate;
}

void DssPrintMemory(const void* ptr, size_t size)
{
    const uint8_t* bytes = static_cast<const uint8_t*>(ptr);
    UDX_INFO("[UdxDssFilter] Memory at (%zu bytes)", size);
    for (size_t i = 0; i < size; ++i) {
        UDX_INFO("%02x ", static_cast<int>(bytes[i]));
        if ((i + 1) % HEX_DUMP_BYTES_PER_LINE == 0 || i == size - 1) {
            UDX_INFO("");
        }
    }
}

void UdxDssFilter::OnMessage(int msgType, const void *data, size_t dataLen)
{
    if (m_delegate != nullptr) {
        m_delegate->DssReportMsg(const_cast<void*>(data), dataLen);
    }
}

int UdxDssFilter::doPrepare()
{
    UDX_INFO("[UdxDssFilter] doPrepare");
    return 0;
}

int UdxDssFilter::doStart()
{
    return 0;
}

int UdxDssFilter::doStop()
{
    return 0;
}

int UdxDssFilter::doReset()
{
    return 0;
}

int UdxDssFilter::doPause()
{
    return 0;
}

int UdxDssFilter::doResume()
{
    return 0;
}

int UdxDssFilter::UdxDssOpenSesion(int openSessionId)
{
    struct DssOpenSessionPara openSessionPara;
    UDX_INFO("[UdxDssFilter] UdxDssOpenSession: session_id = %d", openSessionId);
    openSessionPara.sessionId = openSessionId;
    SendMessage(UDX_DSS_IOCTL_CMD_OPEN_SESSION, &openSessionPara, sizeof(openSessionPara));
    return 0;
}

int UdxDssFilter::UdxDssGetTaskId(int *taskId)
{
    SendMessage(UDX_DSS_IOCTL_CMD_GET_TASK_ID, taskId, sizeof(int));
    UDX_INFO("[UdxDssFilter] UdxDssGetTaskId: task_id = %d", *taskId);
    return 0;
}

int UdxDssFilter::UdxDssSetDstTaskId(int taskId)
{
    SendMessage(UDX_DSS_IOCTL_CMD_SET_DST_TASK_ID, &taskId, sizeof(int));
    UDX_INFO("[UdxDssFilter] UdxDssSetDstTaskId: task_id = %d", taskId);
    return 0;
}

struct DpaStatus {
    unsigned int status;
    int fd;
    int vfsFd;
};

struct SoOffload {
    int enable;
    int type;
    int pid;
};

static long Timediff(struct timeval *to, struct timeval *from)
{
    long diff = (to->tv_sec - from->tv_sec) * 1000000 + to->tv_usec - from->tv_usec;
    return diff;
}

static int WaitForOffload(int fd, int &fdOffload)
{
    struct timeval startTime;
    gettimeofday(&startTime, nullptr);
    struct timeval endTime = startTime;
    struct DpaStatus tcpDpaStatus = {
        .status = 0,
        .fd = -1,
        .vfsFd = -1
    };
    socklen_t dpaStatusLen = sizeof(struct DpaStatus);
    while ((Timediff(&endTime, &startTime) < OFFLOAD_WAIT_TIMEOUT_US)) {
        if (getsockopt(fd, SOL_SOCKET, DPA_STATUS, &tcpDpaStatus,
            static_cast<socklen_t*>(&dpaStatusLen))) {
            UDX_ERR("[UdxDssFilter] getsockopt errno: %s", strerror(errno));
            break;
        }
        if (tcpDpaStatus.status == SK_MIGRATE_OK) {
            break;
        }
        usleep(OFFLOAD_POLL_INTERVAL_US);
        gettimeofday(&endTime, nullptr);
    }

    fdOffload = tcpDpaStatus.vfsFd;
    UDX_INFO("[UdxDssFilter] fd_offload: %d", fdOffload);
    return (tcpDpaStatus.status == SK_MIGRATE_OK) ? 0 : -1;
}

static int SetOffload(int fd)
{
    struct SoOffload tcpSoOffload = {
        .enable = 1,
        .type = 1,
    };
    tcpSoOffload.pid = getpid();
    return setsockopt(fd, SOL_SOCKET, SO_OFFLOAD, &tcpSoOffload, sizeof(struct SoOffload));
}

static int SetSendbufSize(int fd)
{
    int sndbufSize = SENDBUF_SIZE;
    socklen_t optlen = sizeof(sndbufSize);
    return setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbufSize, optlen);
}

static int SetRecvbufSize(int fd)
{
    int recvbufSize = RECVBUF_SIZE;
    socklen_t optlen = sizeof(recvbufSize);
    return setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &recvbufSize, optlen);
}

int UdxDssFilter::ServerOffload(struct StartServerPara &para)
{
    struct sockaddr_in6 cliAddr;
    socklen_t addrLenCli = sizeof(struct sockaddr_in6);

    UDX_INFO("[UdxDssFilter] waiting for connect at %d", tcpFd);

    connFd = accept(tcpFd, reinterpret_cast<struct sockaddr *>(&cliAddr), &addrLenCli);
    if (connFd < 0) {
        UDX_ERR("[UdxDssFilter] Accept failed: %d", connFd);
        auto msg = std::make_unique<UdxDssMsg>();
        msg->msgType = UDX_TRANS_MSG_OFFLOAD_FAILED;
        msg->transId = m_startServerSessionId;
        msg->errorCode = errno;
        OnMessage(m_startServerSessionId, msg.get(), sizeof(UdxDssMsg));
        return -1;
    }
    TagFdOwner(connFd, UDX_DSS_FD_TAG_CONN);

    if (WaitForOffload(connFd, para.fd) != 0) {
        UDX_ERR("[UdxDssFilter] fd %d migrate failed", connFd);
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
        auto msg = std::make_unique<UdxDssMsg>();
        msg->msgType = UDX_TRANS_MSG_OFFLOAD_FAILED;
        msg->transId = m_startServerSessionId;
        msg->errorCode = -1;
        OnMessage(m_startServerSessionId, msg.get(), sizeof(UdxDssMsg));
        return -1;
    }

    int ret = SendMessage(UDX_DSS_IOCTL_CMD_START_SERVER, &para, sizeof(para));
    if (ret != 0) {
        UDX_ERR("[UdxDssFilter] SendMessage START_SERVER failed, ret: %d", ret);
        auto msg = std::make_unique<UdxDssMsg>();
        msg->msgType = UDX_TRANS_MSG_OFFLOAD_FAILED;
        msg->transId = m_startServerSessionId;
        msg->errorCode = ret;
        OnMessage(m_startServerSessionId, msg.get(), sizeof(UdxDssMsg));
        return ret;
    }

    auto msg = std::make_unique<UdxDssMsg>();
    msg->msgType = UDX_TRANS_MSG_LINK_OFFLOAD;
    OnMessage(m_startServerSessionId, msg.get(), sizeof(UdxDssMsg));
    return 0;
}

int UdxDssFilter::TcpServer(struct StartServerPara &para)
{
    const auto failWithClose = [this]() -> int {
        CloseFdWithTag(tcpFd, UDX_DSS_FD_TAG_TCP);
        tcpFd = -1;
        return -1;
    };

    if (para.addrLen == sizeof(struct sockaddr_in)) {
        tcpFd = socket(AF_INET, SOCK_STREAM, 0);
    } else {
        tcpFd = socket(AF_INET6, SOCK_STREAM, 0);
    }

    if (tcpFd < 0) {
        UDX_ERR("[UdxDssFilter] TCP socket failed: %d", tcpFd);
        return -1;
    }
    TagFdOwner(tcpFd, UDX_DSS_FD_TAG_TCP);

    int opt = 1;
    if (setsockopt(tcpFd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt))) {
        UDX_ERR("[UdxDssFilter] setsockopt failed");
        return failWithClose();
    }

    if (bind(tcpFd, reinterpret_cast<struct sockaddr *>(&para.localAddr), para.addrLen) < 0) {
        UDX_ERR("[UdxDssFilter] TCP bind failed, err: %s", strerror(errno));
        return failWithClose();
    }

    socklen_t localAddrLen = sizeof(para.localAddr);
    if (getsockname(tcpFd, reinterpret_cast<struct sockaddr *>(&para.localAddr), &localAddrLen) < 0) {
        UDX_ERR("[UdxDssFilter] getsockname failed");
        return failWithClose();
    }

    if (SetRecvbufSize(tcpFd) != 0) {
        UDX_ERR("[UdxDssFilter] set_recvbuf_size failed, errno: %s", strerror(errno));
        return failWithClose();
    }

    if (SetOffload(tcpFd) != 0) {
        UDX_ERR("[UdxDssFilter] set_offload failed, errno: %s", strerror(errno));
        return failWithClose();
    }

    if (listen(tcpFd, 1) < 0) {
        UDX_ERR("[UdxDssFilter] TCP listen failed");
        return failWithClose();
    }

    return 0;
}

int UdxDssFilter::TcpClient(struct StartClientPara &para)
{
    if (para.addrLen == sizeof(struct sockaddr_in)) {
        connFd = socket(AF_INET, SOCK_STREAM, 0);
    } else {
        connFd = socket(AF_INET6, SOCK_STREAM, 0);
    }
    if (connFd < 0) {
        UDX_ERR("[UdxDssFilter] Client socket failed: %s", strerror(errno));
        return -1;
    }
    TagFdOwner(connFd, UDX_DSS_FD_TAG_CONN);

    if (SetSendbufSize(connFd) != 0) {
        UDX_ERR("[UdxDssFilter] set_sendbuf_size failed, errno: %s", strerror(errno));
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
        return -1;
    }

    if (SetOffload(connFd) != 0) {
        UDX_ERR("[UdxDssFilter] so_offload failed: %s", strerror(errno));
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
        return -1;
    }

    if (connect(connFd, reinterpret_cast<struct sockaddr *>(&para.srvAddr), para.addrLen) < 0) {
        UDX_ERR("[UdxDssFilter] Connect failed: %d", connFd);
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
        return -1;
    }

    if (WaitForOffload(connFd, para.fd) != 0) {
        UDX_ERR("[UdxDssFilter] fd %d migrate failed", connFd);
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
        return -1;
    }

    return SendMessage(UDX_DSS_IOCTL_CMD_START_CLIENT, &para, sizeof(para)) == sizeof(para);
}

int UdxDssFilter::StartServer(int32_t sessionId, struct sockaddr_in *localAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    if (m_thread.joinable()) {
        UDX_ERR("[UdxDssFilter] StartServer: previous offload thread still active");
        return -1;
    }
    struct StartServerPara startServerPara;
    startServerPara.sessionId = sessionId;
    startServerPara.keyLen = keyLen;
    startServerPara.addrLen = addrLen;
    if (keyLen) {
        if (memcpy_s(&startServerPara.key, sizeof(startServerPara.key), key, keyLen) != EOK) {
            UDX_ERR("[UdxDssFilter] memcpy_s error, keyLen: %u", keyLen);
            return -1;
        }
    }

    if (memcpy_s(&startServerPara.localAddr, sizeof(startServerPara.localAddr), localAddr, addrLen)) {
        return -1;
    }

    startServerPara.localAddr.sin_port = 0;
    auto ret = TcpServer(startServerPara);
    if (ret) {
        return ret;
    }
    localAddr->sin_port = startServerPara.localAddr.sin_port;

    m_startServerSessionId = sessionId;
    m_thread = std::thread(std::bind(&UdxDssFilter::ServerOffload, this, startServerPara));
    return 0;
}

int UdxDssFilter::StartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    struct StartClientPara startClientPara;
    startClientPara.sessionId = sessionId;
    startClientPara.keyLen = keyLen;
    startClientPara.addrLen = addrLen;
    if (keyLen) {
        if (memcpy_s(&startClientPara.key, sizeof(startClientPara.key), key, keyLen)) {
            UDX_ERR("Start client failed for memcpy\n");
            return -1;
        }
    }
    if (memcpy_s(&startClientPara.srvAddr, sizeof(startClientPara.srvAddr), srvAddr, addrLen)) {
        UDX_ERR("Start client failed for memcpy\n");
        return -1;
    }

    return TcpClient(startClientPara);
}

int UdxDssFilter::SendFiles(int sessionId, const char *files[], uint32_t fileNum, const char *userData)
{
    int ret;

    if (fileNum == 0 || fileNum > DSS_MAX_FILE_CNT) {
        UDX_ERR("[UdxDssFilter] SendFiles fileNum is invalid. fileNum = %d", fileNum);
        return -1;
    }

    auto sendFilesPara = std::make_unique<SendFileNamePara>();
    sendFilesPara->sessionId = sessionId;
    sendFilesPara->fileNum = fileNum;
    for (uint32_t i = 0; i < fileNum; i++) {
        ret = strcpy_s(sendFilesPara->filePath[i], DSS_MAX_FILE_PATH_LEN - 1, files[i]);
        if (ret != EOK) {
            UDX_ERR("[UdxDssFilter] SendFiles strcpy_s failed.");
            return -1;
        }
    }

    return SendMessage(UDX_DSS_IOCTL_CMD_SEND_FILES_NAME, sendFilesPara.get(),
        sizeof(struct SendFileNamePara) + fileNum * DSS_MAX_FILE_PATH_LEN);
}

int UdxDssFilter::SendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    int ret;
    if (fileCtxList == nullptr || fileCtxList->num == 0 ||
        fileCtxList->num > DSS_MAX_FILE_CNT || listLen < (int)sizeof(UdxFileCtxList)) {
        UDX_ERR("[UdxDssFilter] SendFiles fileCtxList is invalid.");
        return -1;
    }

    auto sendFileFdPara = std::make_unique<SendFileFdPara>();
    sendFileFdPara->sessionId = sessionId;
    ret = memcpy_s(&sendFileFdPara->fileCtxList,
        sizeof(struct SendFileFdPara) + sizeof(UdxFileCtx), fileCtxList, listLen);
    if (ret != EOK) {
        UDX_ERR("[UdxDssFilter] SendFiles memcpy_s failed.");
        return -1;
    }
   
    ret = SendMessage(UDX_DSS_IOCTL_CMD_SEND_FILES_FD, sendFileFdPara.get(),
        sizeof(struct SendFileFdPara) + sizeof(UdxFileCtx));
    return ret;
}

int UdxDssFilter::StopServer(int32_t sessionId)
{
    struct StopServerPara stopServerPara;
    stopServerPara.sessionId = sessionId;
    auto ret = SendMessage(UDX_DSS_IOCTL_CMD_STOP_SERVER, &stopServerPara, sizeof(stopServerPara));

    if (tcpFd >= 0) {
        shutdown(tcpFd, SHUT_RDWR);
    }
    if (m_thread.joinable()) {
        m_thread.join();
    }
    if (connFd >= 0) {
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
    }
    if (tcpFd >= 0) {
        CloseFdWithTag(tcpFd, UDX_DSS_FD_TAG_TCP);
        tcpFd = -1;
    }
    return ret;
}

int UdxDssFilter::StopClient(int32_t sessionId)
{
    struct StopClientPara stopClientPara;
    stopClientPara.sessionId = sessionId;
    auto ret = SendMessage(UDX_DSS_IOCTL_CMD_STOP_CLIENT, &stopClientPara, sizeof(stopClientPara));
    if (connFd >= 0) {
        CloseFdWithTag(connFd, UDX_DSS_FD_TAG_CONN);
        connFd = -1;
    }
    return ret;
}

int UdxDssFilter::SetSpeed(int32_t sessionId, int32_t speed)
{
    struct SetSpeedPara para;
    para.sessionId = sessionId;
    para.speed = speed;
    return SendMessage(UDX_DSS_IOCTL_CMD_SET_SPEED, &para, sizeof(SetSpeedPara));
}

int UdxDssFilter::CloseSession(int32_t sessionId)
{
    struct CloseSessionPara closeSessionPara;
    closeSessionPara.sessionId = sessionId;
    return SendMessage(UDX_DSS_IOCTL_CMD_CLOSE_SESSION, &closeSessionPara, sizeof(closeSessionPara));
}

int UdxDssFilter::SetStoragePath(int sessionId, const char *path)
{
    struct SetStoragePathPara setStoragePathPara;
    setStoragePathPara.sessionId = sessionId;
    if (strcpy_s(setStoragePathPara.path, sizeof(setStoragePathPara.path) - 1, path) != 0) {
        return -1;
    }
    return SendMessage(UDX_DSS_IOCTL_CMD_SET_STORAGE_PATH, &setStoragePathPara, sizeof(setStoragePathPara));
}

int UdxDssFilter::GetCapability(int sessionId, int *capability)
{
    struct GetCapabilityPara getCapabilityPara;
    getCapabilityPara.sessionId = sessionId;

    return SendMessage(UDX_DSS_IOCTL_CMD_GET_CAPABILITY, &getCapabilityPara, sizeof(getCapabilityPara));
}

} // namespace Udx
