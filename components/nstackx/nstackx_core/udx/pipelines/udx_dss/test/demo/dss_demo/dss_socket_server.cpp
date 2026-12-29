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
#include <iostream>
#include "udx_dss_intf.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS_BENCH"
#define SERVERIP "192.168.43.1"
constexpr uint16_t DEMO_SERVER_PORT = 12345;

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

int main(int argc, char *argv[])
{
    RegSignalHandler();
    int sessionId = 2;
    const unsigned char key[32] = { 0 };
    int keyLen = 32;
    struct sockaddr_in srvAddr;
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port = htons(DEMO_SERVER_PORT);
    srvAddr.sin_addr.s_addr = inet_addr(SERVERIP);
    UDX_INFO("start dss server");
    UdxDssStartServer(sessionId, &srvAddr, sizeof(srvAddr), key, keyLen);
    UdxDssRegisterRecvListener(sessionId, DssRecvListener);

    while (!g_needExit) {
        sleep(1);
    }

    return 0;
}
