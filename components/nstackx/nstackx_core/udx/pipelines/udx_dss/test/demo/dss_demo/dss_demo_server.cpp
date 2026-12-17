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
#define SERVERIP "192.168.43.1"
constexpr mode_t DEMO_FILE_MODE = 0666;
constexpr int64_t DEMO_FILE_SIZE = 4096;
constexpr int MIN_ARGC = 2;

int UdxDssInitClient(int sessionId);
int UdxDssInitServer(int sessionId);

static int g_linkOffload = 0;

int DssRecvListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    switch (msg->msgType) {
        case UDX_TRANS_MSG_FILE_SEND_DATA:
        case UDX_TRANS_MSG_FILE_LIST_RECEIVED:
        case UDX_TRANS_MSG_FILE_RECEIVED:
        case UDX_TRANS_MSG_FILE_RECEIVE_FAIL:
        case UDX_TRANS_MSG_FILE_RECEIVED_TO_FAIL:
        case UDX_TRANS_MSG_FILE_SENT:
        case UDX_TRANS_MSG_FILE_SEND_FAIL:
        case UDX_TRANS_MSG_IN_PROGRESS:
        case UDX_TRANS_MSG_FILE_SEND_ACK:
            UDX_INFO("DssRecvListener session: %d, msg transid: %d, len : %u", sessionId, msg->transId, len);
            UDX_INFO("DssRecvListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
                msg->sendBytes, msg->totalBytes, msg->errorCode);
            UdxDssCloseSession(sessionId);
            break;
        case UDX_TRANS_MSG_LINK_OFFLOAD:
            g_linkOffload = 1;
            UDX_INFO("UDX_TRANS_MSG_LINK_OFFLOAD");
            break;
        default:
            break;
    }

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

int main(int argc, char *argv[])
{
    int ret;
    int sessionId = 2;
    const unsigned char key[32] = { 0 };
    int keyLen = 32;
    struct sockaddr_in srvAddr;
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port = 0;
    srvAddr.sin_addr.s_addr = inet_addr(SERVERIP);
    UdxFileCtxList *fileCtxList = (UdxFileCtxList *)malloc(sizeof(UdxFileCtxList));
    if (fileCtxList == nullptr) {
        UDX_ERR("malloc fileCtxList failed");
        return -1;
    }
    fileCtxList->transId = 1;
    fileCtxList->num = 1;
    fileCtxList->pid = getpid();
    fileCtxList->nsid = 0;

    if (argc < MIN_ARGC) {
        UDX_ERR("invalid argument");
        return -1;
    }

    RegSignalHandler();

    fileCtxList->fileList[0].fd = open(argv[1], O_RDWR | O_CREAT, DEMO_FILE_MODE);
    ret = ftruncate(fileCtxList->fileList[0].fd, DEMO_FILE_SIZE);
    if (ret != 0) {
        UDX_ERR("ftruncate fail");
    }
    fileCtxList->fileList[0].fileSize = DEMO_FILE_SIZE;
    if (strcpy_s(fileCtxList->fileList[0].fileName, DSS_MAX_FILE_PATH_LEN, argv[1]) != 0) {
        return -1;
    }
    int len = sizeof(UdxFileCtxList);
    UDX_INFO("file size: %ld", fileCtxList->fileList[0].fileSize);
    UDX_INFO("file fd: %d", fileCtxList->fileList[0].fd);
    UDX_INFO("file pid: %d", fileCtxList->pid);
    UDX_INFO("start dss server");
    UdxDssStartServer(sessionId, &srvAddr, sizeof(srvAddr), key, keyLen);
    UDX_INFO("sin_port: %d", srvAddr.sin_port);

    UdxDssRegisterRecvListener(sessionId, DssRecvListener);

    while (!g_linkOffload) {
        sleep(1);
    }

    UdxDssRecvFiles(sessionId, fileCtxList, len);

    while (!g_needExit) {
        sleep(1);
    }

    close(fileCtxList->fileList[0].fd);

    return 0;
}
