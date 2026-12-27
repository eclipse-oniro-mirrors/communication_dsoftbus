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

#include <stdint.h>
#include <netinet/in.h>
#include "udx_dss_intf.h"

int UdxDssStartServer(int32_t sessionId, struct sockaddr_in *localAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    return -1;
}

int UdxDssStartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    return -1;
}

int UdxDssSendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    return -1;
}

int UdxDssRecvFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    return -1;
}

int UdxDssRegisterSendListener(int32_t sessionId, UdxDssSendListener onSend)
{
    return -1;
}

int UdxDssRegisterRecvListener(int32_t sessionId, UdxDssRecvListener onRecv)
{
    return -1;
}

int UdxDssStopServer(int32_t sessionId)
{
    return -1;
}

int UdxDssStopClient(int32_t sessionId)
{
    return -1;
}

int UdxDssSetSpeedLimit(int32_t sessionId, uint32_t speedLimit)
{
    return -1;
}