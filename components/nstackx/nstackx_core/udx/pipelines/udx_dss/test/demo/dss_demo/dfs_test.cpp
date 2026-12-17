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
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <securec.h>
#include <iostream>
#include "udx_dss_intf.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS_BENCH"
constexpr mode_t DEMO_FILE_MODE = 0666;

int UdxDssInitClient(int sessionId);
int UdxDssInitServer(int sessionId);

int DssRecvListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    UDX_INFO("DssRecvListener session: %d, msg transid: %d, len : %u", sessionId, msg->transId, len);
    UDX_INFO("DssRecvListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
        msg->sendBytes, msg->totalBytes, msg->errorCode);
    UdxDssCloseSession(sessionId);
    return 0;
}

int DssSendListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    UDX_INFO("DssSendListener session: %d, msg transid: %d, len : %u", sessionId, msg->transId, len);
    UDX_INFO("DssSendListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
        msg->sendBytes, msg->totalBytes, msg->errorCode);
    return 0;
}

static bool g_needExit = false;
static void HandleSignal(int signo)
{
    std::string str = "get signal(signo = " + std::to_string(signo) + "), is about to exit.\n";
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

typedef struct {
    int transId;
    int num;
    int pid;
    int nsid;
    UdxFileCtx fileList[0];
} UdxFileCtxListHead;

int main(int argc, char *argv[])
{
    RegSignalHandler();
    struct stat fileStat;
    char data[512] = {0};

    UdxFileCtxList *fileCtxList = (UdxFileCtxList *)data;
    fileCtxList->transId = 1;
    fileCtxList->num = 1;
    fileCtxList->pid = getpid();
    fileCtxList->nsid = 0;

    fileCtxList->fileList[0].fd = open(argv[1], O_RDWR | O_CREAT, DEMO_FILE_MODE);
    if (fstat(fileCtxList->fileList[0].fd, &fileStat) == -1) {
        UDX_ERR("fstat error: %s", strerror(errno));
        return -1;
    }
    fileCtxList->fileList[0].fileSize = fileStat.st_size;
    if (strcpy_s(fileCtxList->fileList[0].fileName, DSS_MAX_FILE_PATH_LEN, argv[1])) {
        UDX_ERR("strcpy_s error: %s", strerror(errno));
        return -1;
    }

    UDX_INFO("sizeof(UdxFileCtxListHead) size:%lu", sizeof(UdxFileCtxListHead));
    UDX_INFO("sizeof(UdxFileCtx) size:%lu", sizeof(UdxFileCtx));
    UDX_INFO("sizeof(UdxFileCtxList) size:%lu", sizeof(UdxFileCtxList));

    while (!g_needExit) {
        sleep(1);
    }

    close(fileCtxList->fileList[0].fd);

    return 0;
}
