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
#include <memory>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <linux/dma-heap.h>
#include "buffer_queue.h"
#include "udx_dfs_filter.h"
#include "udx_dfs_ioctl.h"
#include <udx_dss_intf.h>
#include "udx_dss.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS"

#define DSS_BUFFER_SIZE (176 * 1024) // 176K
#define DSS_BUFFER_COUNT 20

using namespace Udx;

UdxDssService g_dssService = UdxDssService();
using UdxServiceMap = std::map<int, std::shared_ptr<UdxDssService>>;
UdxServiceMap g_UdxServiceMap;

UdxDssService *UdxGetService(int sessionId)
{
    auto it = g_UdxServiceMap.find(sessionId);
    if (it == g_UdxServiceMap.end()) {
        g_UdxServiceMap[sessionId] = std::make_shared<UdxDssService>();
    }
    return g_UdxServiceMap[sessionId].get();
}

int UdxDelService(int sessionId)
{
    auto it = g_UdxServiceMap.find(sessionId);
    if (it != g_UdxServiceMap.end()) {
        g_UdxServiceMap.erase(it);
        return 0;
    }
    return -1;
}

int UdxDssInitClient(int sessionId)
{
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }

    dssService->SetBufferSize(DSS_BUFFER_SIZE);
    dssService->SetBufferCount(DSS_BUFFER_COUNT);
    dssService->SetSessionId(sessionId);

    if (dssService->InitClient()) {
        UDX_ERR("Failed to initialize dss client task.");
        return -1;
    }
    UDX_ERR("ready to prepare.");
    if (dssService->Prepare()) {
        UDX_ERR("Failed to prepare dss client task.");
        return -1;
    }
    if (dssService->Start()) {
        UDX_ERR("Failed to start dss client task.");
        return -1;
    }
    return 0;
}

int UdxDssInitServer(int sessionId)
{
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        UDX_ERR("UdxGetService null.");
        return -1;
    }

    dssService->SetBufferSize(DSS_BUFFER_SIZE);
    dssService->SetBufferCount(DSS_BUFFER_COUNT);
    dssService->SetSessionId(sessionId);
    if (dssService->InitServer()) {
        UDX_ERR("Failed to initialize dss server task.");
        return -1;
    }
    if (dssService->Prepare()) {
        UDX_ERR("Failed to prepare dss server task.");
        return -1;
    }
    if (dssService->Start()) {
        UDX_ERR("Failed to start dss server task.");
        return -1;
    }
    return 0;
}

int UdxDssStartServer(int32_t sessionId, struct sockaddr_in *localAddr, socklen_t addrLen,
    const uint8_t *key, uint32_t keyLen)
{
    int ret;

    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        UDX_ERR("dssService null.");
        return -1;
    }

    dssService->SetMode(DSS_MODE_SERVER);
    ret = UdxDssInitServer(sessionId);
    if (ret != 0) {
        UDX_ERR("UdxDssInitServer failed.");
        return ret;
    }

    ret = dssService->StartServer(sessionId, localAddr, addrLen, key, keyLen);
    return ret;
}

int UdxDssStartClient(int32_t sessionId, struct sockaddr_in *srvAddr,
    socklen_t addrLen, const uint8_t *key, uint32_t keyLen)
{
    int ret;

    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }

    dssService->SetMode(DSS_MODE_CLIENT);
    ret = UdxDssInitClient(sessionId);
    if (ret != 0) {
        return ret;
    }
    return dssService->StartClient(sessionId, srvAddr, addrLen, key, keyLen);
}

int UdxDssSendFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    UDX_ERR("UdxDssSendFiles sessionId : %d, listLen: %d", sessionId, listLen);
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }

    return dssService->SendFiles(sessionId, fileCtxList, listLen);
}

int UdxDssRecvFiles(int sessionId, UdxFileCtxList *fileCtxList, int listLen)
{
    UDX_ERR("UdxDssRecvFiles sessionId : %d, listLen: %d", sessionId, listLen);
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }

    return dssService->RecvFiles(sessionId, fileCtxList, listLen);
}

int UdxDssRegisterSendListener(int32_t sessionId, UdxDssSendListener onSend)
{
    UDX_INFO("UdxDssRegisterSendListener sessionId %d", sessionId);
    UDX_ERR("UdxDssRegisterSendListener");
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }
    dssService->SetSendLisenter(onSend);
    return 0;
}
int UdxDssRegisterRecvListener(int32_t sessionId, UdxDssRecvListener onRecv)
{
    UDX_INFO("UdxDssRegisterRecvListener sessionId %d", sessionId);
    UDX_ERR("UdxDssRegisterRecvListener");
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }
    dssService->SetRecvLisenter(onRecv);
    return 0;
}

int UdxDssStopServer(int32_t sessionId)
{
    UDX_ERR("UdxDssStopServer");
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }
    auto ret = dssService->StopServer(sessionId);
    if (ret) {
        return ret;
    }

    return UdxDelService(sessionId);
}

int UdxDssStopClient(int32_t sessionId)
{
    UDX_ERR("UdxDssStopClient");
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }
    auto ret = dssService->StopClient(sessionId);
    if (ret) {
        return ret;
    }

    return UdxDelService(sessionId);
}

int UdxDssSetSpeedLimit(int32_t sessionId, uint32_t speedLimit)
{
    UDX_ERR("%s\n", __func__);
    auto dssService = UdxGetService(sessionId);
    if (dssService == NULL) {
        return -1;
    }
    return dssService->SetSpeed(sessionId, speedLimit);
}