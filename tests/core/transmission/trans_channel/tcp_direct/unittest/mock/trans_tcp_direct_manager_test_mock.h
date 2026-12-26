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

#ifndef TRANS_TCP_DIRECT_MANAGER_TEST_MOCK_H
#define TRANS_TCP_DIRECT_MANAGER_TEST_MOCK_H

#include <gmock/gmock.h>

#include "bus_center_manager.h"
#include "softbus_base_listener.h"
#include "softbus_socket.h"
#include "softbus_utils.h"
#include "trans_channel_common.h"
#include "trans_tcp_direct_callback.h"
#include "trans_tcp_direct_listener.h"
#include "trans_tcp_direct_manager.h"
#include "trans_tcp_direct_message.h"
#include "trans_tcp_direct_p2p.h"
#include "trans_tcp_direct_wifi.h"

namespace OHOS {
class TransTcpDirectManagerInterface {
public:
    TransTcpDirectManagerInterface() {};
    virtual ~TransTcpDirectManagerInterface() {};
    virtual int32_t P2pDirectChannelInit(void) = 0;
    virtual int32_t OpenP2pDirectChannel(const AppInfo *appInfo, const ConnectOption *connInfo,
        int32_t *channelId) = 0;
    virtual int32_t OpenTcpDirectChannel(const AppInfo *appInfo, const ConnectOption *connInfo,
        int32_t *channelId) = 0;
    virtual bool IsHmlIpAddr(const char *ip) = 0;
    virtual int32_t TransSrvDataListInit(void) = 0;
    virtual void TransSrvDataListDeinit(void) = 0;
    virtual void TransSrvDelDataBufNode(int32_t channelId) = 0;
    virtual int32_t TransTdcSetCallBack(const IServerChannelCallBack *cb) = 0;
    virtual int32_t TransTdcOnChannelOpenFailed(const char *pkgName, int32_t pid, int32_t channelId,
        int32_t errCode) = 0;
    virtual int32_t RegisterTimeoutCallback(int32_t timerFunId, TimerFunCallback callback) = 0;
    virtual int32_t UnRegisterTimeoutCallback(int32_t timerFunId) = 0;
    virtual int32_t CreatSessionConnList(void) = 0;
    virtual int32_t CreateTcpChannelInfoList(void) = 0;
    virtual SoftBusList *GetSessionConnList(void) = 0;
    virtual int32_t GetSessionConnLock(void) = 0;
    virtual void ReleaseSessionConnLock(void) = 0;
    virtual int32_t GetSessionConnById(int32_t channelId, SessionConn *conn) = 0;
    virtual int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len) = 0;
    virtual int32_t LnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx) = 0;
    virtual void TransCancelEdcaParam(EdcaParam *edcaParam, int32_t linkType) = 0;
    virtual TransDeviceState TransGetDeviceState(const char *networkId) = 0;
    virtual int32_t DelTrigger(ListenerModule module, int32_t fd, TriggerType trigger) = 0;
    virtual void TransTdcSocketReleaseFd(ListenerModule module, int32_t fd) = 0;
};

class TransTcpDirectManagerInterfaceMock : public TransTcpDirectManagerInterface {
public:
    TransTcpDirectManagerInterfaceMock();
    ~TransTcpDirectManagerInterfaceMock() override;
    MOCK_METHOD0(P2pDirectChannelInit, int32_t (void));
    MOCK_METHOD3(OpenP2pDirectChannel, int32_t (const AppInfo *appInfo, const ConnectOption *connInfo,
        int32_t *channelId));
    MOCK_METHOD3(OpenTcpDirectChannel, int32_t (const AppInfo *appInfo, const ConnectOption *connInfo,
        int32_t *channelId));
    MOCK_METHOD1(IsHmlIpAddr, bool (const char *ip));
    MOCK_METHOD0(TransSrvDataListInit, int32_t (void));
    MOCK_METHOD0(TransSrvDataListDeinit, void (void));
    MOCK_METHOD1(TransSrvDelDataBufNode, void (int32_t channelId));
    MOCK_METHOD1(TransTdcSetCallBack, int32_t (const IServerChannelCallBack *cb));
    MOCK_METHOD4(TransTdcOnChannelOpenFailed, int32_t (const char *pkgName, int32_t pid, int32_t channelId,
        int32_t errCode));
    MOCK_METHOD2(RegisterTimeoutCallback, int32_t (int32_t timerFunId, TimerFunCallback callback));
    MOCK_METHOD1(UnRegisterTimeoutCallback, int32_t (int32_t timerFunId));
    MOCK_METHOD0(CreatSessionConnList, int32_t (void));
    MOCK_METHOD0(CreateTcpChannelInfoList, int32_t (void));
    MOCK_METHOD0(GetSessionConnList, SoftBusList *(void));
    MOCK_METHOD0(GetSessionConnLock, int32_t (void));
    MOCK_METHOD0(ReleaseSessionConnLock, void (void));
    MOCK_METHOD2(GetSessionConnById, int32_t (int32_t channelId, SessionConn *conn));
    MOCK_METHOD3(LnnGetLocalStrInfo, int32_t (InfoKey key, char *info, uint32_t len));
    MOCK_METHOD4(LnnGetLocalStrInfoByIfnameIdx, int32_t (InfoKey key, char *info, uint32_t len, int32_t ifIdx));
    MOCK_METHOD2(TransCancelEdcaParam, void (EdcaParam *edcaParam, int32_t linkType));
    MOCK_METHOD1(TransGetDeviceState, TransDeviceState (const char *networkId));
    MOCK_METHOD3(DelTrigger, int32_t (ListenerModule module, int32_t fd, TriggerType trigger));
    MOCK_METHOD2(TransTdcSocketReleaseFd, void (ListenerModule module, int32_t fd));
};
} // namespace OHOS
#endif // TRANS_TCP_DIRECT_MANAGER_TEST_MOCK_H
