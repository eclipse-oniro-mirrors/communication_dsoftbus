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


#include <unistd.h>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <securec.h>
#include "udx_dss_intf.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS_BENCH"
#define SERVERIP "192.168.43.1"

int UdxDssInitClient(int sessionId);
int UdxDssInitServer(int sessionId);

int DssRecvListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    UDX_INFO("DssRecvListener session: %d, msg len : %u, transid: %d", sessionId, len, msg->transId);
    UDX_INFO("DssRecvListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
        msg->sendBytes, msg->totalBytes, msg->errorCode);
    return 0;
}

int DssSendListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    UDX_INFO("DssSendListener session: %d, msg transid: %d, len : %u", sessionId, msg->transId, len);
    UDX_INFO("DssSendListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
        msg->sendBytes, msg->totalBytes, msg->errorCode);
    UdxDssCloseSession(sessionId);
    return 0;
}

int main(int argc, char *argv[])
{
    const unsigned char key[32] = { 0 };
    int num = atoi(argv[2]);
    int keyLen = 32;
    struct sockaddr_in srvAddr;
    srvAddr.sin_family = AF_INET;
    srvAddr.sin_port = htons(num);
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

    fileCtxList->fileList[0].fd = open(argv[1], O_RDONLY);
    if (fileCtxList->fileList[0].fd == -1) {
        UDX_ERR("open file failed");
        return -1;
    }

    if (strcpy_s(fileCtxList->fileList[0].fileName, DSS_MAX_FILE_PATH_LEN, argv[1]) != 0) {
        return -1;
    }

    fileCtxList->fileList[0].fileSize = lseek(fileCtxList->fileList[0].fd, 0, SEEK_END);

    int len = sizeof(UdxFileCtxList);
    UDX_INFO("file size: %ld", fileCtxList->fileList[0].fileSize);
    UDX_INFO("file fd: %d", fileCtxList->fileList[0].fd);
    UDX_INFO("file pid: %d", fileCtxList->pid);
    UdxDssStartClient(1, &srvAddr, sizeof(srvAddr), key, keyLen);
    UdxDssRegisterSendListener(1, DssSendListener);
    UdxDssSendFiles(1, fileCtxList, len);
    while (1) {
        sleep(1);
    }
    close(fileCtxList->fileList[0].fd);

    return 0;
}
