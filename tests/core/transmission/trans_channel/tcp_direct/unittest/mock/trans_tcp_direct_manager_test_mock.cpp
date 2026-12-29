/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "trans_tcp_direct_manager_test_mock.h"

using namespace testing;
using namespace testing::ext;

namespace OHOS {
void *g_transTcpDirectManagerInterface;
TransTcpDirectManagerInterfaceMock::TransTcpDirectManagerInterfaceMock()
{
    g_transTcpDirectManagerInterface = reinterpret_cast<void *>(this);
}

TransTcpDirectManagerInterfaceMock::~TransTcpDirectManagerInterfaceMock()
{
    g_transTcpDirectManagerInterface = nullptr;
}

static TransTcpDirectManagerInterface *GetTransTcpDirectManagerInterface()
{
    return reinterpret_cast<TransTcpDirectManagerInterface *>(g_transTcpDirectManagerInterface);
}

extern "C" {
int32_t P2pDirectChannelInit(void)
{
    return GetTransTcpDirectManagerInterface()->P2pDirectChannelInit();
}

int32_t OpenP2pDirectChannel(const AppInfo *appInfo, const ConnectOption *connInfo, int32_t *channelId)
{
    return GetTransTcpDirectManagerInterface()->OpenP2pDirectChannel(appInfo, connInfo, channelId);
}

int32_t OpenTcpDirectChannel(const AppInfo *appInfo, const ConnectOption *connInfo, int32_t *channelId)
{
    return GetTransTcpDirectManagerInterface()->OpenTcpDirectChannel(appInfo, connInfo, channelId);
}

bool IsHmlIpAddr(const char *ip)
{
    return GetTransTcpDirectManagerInterface()->IsHmlIpAddr(ip);
}

int32_t TransSrvDataListInit(void)
{
    return GetTransTcpDirectManagerInterface()->TransSrvDataListInit();
}

void TransSrvDataListDeinit(void)
{
    GetTransTcpDirectManagerInterface()->TransSrvDataListDeinit();
}

void TransSrvDelDataBufNode(int32_t channelId)
{
    GetTransTcpDirectManagerInterface()->TransSrvDelDataBufNode(channelId);
}

int32_t TransTdcSetCallBack(const IServerChannelCallBack *cb)
{
    return GetTransTcpDirectManagerInterface()->TransTdcSetCallBack(cb);
}

int32_t TransTdcOnChannelOpenFailed(const char *pkgName, int32_t pid, int32_t channelId, int32_t errCode)
{
    return GetTransTcpDirectManagerInterface()->TransTdcOnChannelOpenFailed(pkgName, pid, channelId, errCode);
}

int32_t RegisterTimeoutCallback(int32_t timerFunId, TimerFunCallback callback)
{
    return GetTransTcpDirectManagerInterface()->RegisterTimeoutCallback(timerFunId, callback);
}

int32_t UnRegisterTimeoutCallback(int32_t timerFunId)
{
    return GetTransTcpDirectManagerInterface()->UnRegisterTimeoutCallback(timerFunId);
}

int32_t CreatSessionConnList(void)
{
    return GetTransTcpDirectManagerInterface()->CreatSessionConnList();
}

int32_t CreateTcpChannelInfoList(void)
{
    return GetTransTcpDirectManagerInterface()->CreateTcpChannelInfoList();
}

SoftBusList *GetSessionConnList(void)
{
    return GetTransTcpDirectManagerInterface()->GetSessionConnList();
}

int32_t GetSessionConnLock(void)
{
    return GetTransTcpDirectManagerInterface()->GetSessionConnLock();
}

void ReleaseSessionConnLock(void)
{
    GetTransTcpDirectManagerInterface()->ReleaseSessionConnLock();
}

int32_t GetSessionConnById(int32_t channelId, SessionConn *conn)
{
    return GetTransTcpDirectManagerInterface()->GetSessionConnById(channelId, conn);
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    return GetTransTcpDirectManagerInterface()->LnnGetLocalStrInfo(key, info, len);
}

int32_t LnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx)
{
    return GetTransTcpDirectManagerInterface()->LnnGetLocalStrInfoByIfnameIdx(key, info, len, ifIdx);
}

void TransCancelEdcaParam(EdcaParam *edcaParam, int32_t linkType)
{
    GetTransTcpDirectManagerInterface()->TransCancelEdcaParam(edcaParam, linkType);
}

TransDeviceState TransGetDeviceState(const char *networkId)
{
    return GetTransTcpDirectManagerInterface()->TransGetDeviceState(networkId);
}

int32_t DelTrigger(ListenerModule module, int32_t fd, TriggerType trigger)
{
    return GetTransTcpDirectManagerInterface()->DelTrigger(module, fd, trigger);
}

void TransTdcSocketReleaseFd(ListenerModule module, int32_t fd)
{
    GetTransTcpDirectManagerInterface()->TransTdcSocketReleaseFd(module, fd);
}
}
}
