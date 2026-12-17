/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

#include <csignal>
#include <unistd.h>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <securec.h>
#include <string>
#include <iostream>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include "udx_dss_intf.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS_BENCH"
#define SERVERIP "192.168.43.1"
constexpr uint16_t DEMO_SERVER_PORT = 12345;
std::condition_variable g_cv;

int UdxDssInitClient(int sessionId);
int UdxDssInitServer(int sessionId);

int g_running;
std::chrono::steady_clock::time_point start;
std::chrono::steady_clock::time_point end;
static bool g_needExit = false;
static void HandleSignal(int signo)
{
    g_needExit = true;
}

static void RegSignalHandler()
{
    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sa.sa_handler = HandleSignal;
    sigaction(SIGTERM, &sa, nullptr);
    (void)signal(SIGPIPE, SIG_IGN);
}

int DssRecvListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    UDX_INFO("DssRecvListener session: %d, msg len : %u, transid: %d", sessionId, len, msg->transId);
    UDX_INFO("DssRecvListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
        msg->sendBytes, msg->totalBytes, msg->errorCode);
    return 0;
}

int DssSendListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    end = std::chrono::steady_clock::now();
    auto time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    UDX_INFO("time eclaped: %ld ms", time_ms);
    return 0;
}

int main(int argc, char *argv[])
{
    int sessionId = 1;
    const unsigned char key[32] = { 0 };
    int keyLen = 32;
    struct sockaddr_in srvAddr;
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port = htons(DEMO_SERVER_PORT);
    srvAddr.sin_addr.s_addr = inet_addr(SERVERIP);
    UdxFileCtxList *fileCtxList = (UdxFileCtxList *)malloc(sizeof(UdxFileCtxList));
    if (fileCtxList == nullptr) {
        UDX_ERR("malloc fileCtxList failed");
        return -1;
    }
    fileCtxList->transId = 1;
    fileCtxList->num = DSS_MAX_FILE_CNT;
    fileCtxList->pid = getpid();
    fileCtxList->nsid = 0;

    RegSignalHandler();

    std::string base(argv[1]);

    for (int i = 0; i < DSS_MAX_FILE_CNT; i++) {
        std::string num = "000" + std::to_string(i);
        std::string index = num.substr(num.length() - 3, 3);
        auto file_name = base + "/file_" + index + ".txt";
        UDX_INFO("%s", file_name.c_str());
        fileCtxList->fileList[i].fd = open(file_name.c_str(), O_RDONLY);
        if (fileCtxList->fileList[i].fd == -1) {
            UDX_ERR("open file failed");
            return -1;
        }
        if (strcpy_s(fileCtxList->fileList[i].fileName, DSS_MAX_FILE_PATH_LEN, file_name.c_str()) != 0) {
            return -1;
        }
        fileCtxList->fileList[i].fileSize = lseek(fileCtxList->fileList[i].fd, 0, SEEK_END);
    }

    UdxDssStartClient(sessionId, &srvAddr, sizeof(srvAddr), key, keyLen);
    UdxDssRegisterSendListener(sessionId, DssSendListener);
    while (!g_needExit) {
        if (!g_running) {
            g_running = 1;
            start = std::chrono::steady_clock::now();
            UdxDssSendFiles(sessionId, fileCtxList, sizeof(UdxFileCtxList));
        }
        usleep(1);
    }

    UdxDssCloseSession(sessionId);
    for (int i = 0; i < DSS_MAX_FILE_CNT; i++) {
        close(fileCtxList->fileList[i].fd);
    }
    return 0;
}
