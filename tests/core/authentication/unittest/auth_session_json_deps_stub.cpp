/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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

#include "auth_connection.h"
#include "auth_session_fsm.h"
#include "lnn_distributed_net_ledger.h"
#include "lnn_init_monitor.h"
#include "softbus_error_code.h"
#include "softbus_transmission_interface.h"

extern "C" {
int32_t AuthConnInit(const AuthConnListener *listener)
{
    (void)listener;
    return SOFTBUS_ERR;
}

void AuthConnDeinit(void)
{
}

int32_t ConnectAuthDevice(uint32_t requestId, const AuthConnInfo *connInfo, ConnSideType sideType)
{
    (void)requestId;
    (void)connInfo;
    (void)sideType;
    return SOFTBUS_ERR;
}

void DisconnectAuthDevice(uint64_t *connId)
{
    (void)connId;
}

int32_t PostAuthData(uint64_t connId, bool toServer, const AuthDataHead *head, const uint8_t *data)
{
    (void)connId;
    (void)toServer;
    (void)head;
    (void)data;
    return SOFTBUS_ERR;
}

bool CheckActiveAuthConnection(const AuthConnInfo *connInfo)
{
    (void)connInfo;
    return false;
}

uint32_t GetConnId(uint64_t connId)
{
    (void)connId;
    return 0;
}

ConnSideType GetConnSideType(uint64_t connId)
{
    (void)connId;
    return CONN_SIDE_ANY;
}

int32_t GetConnType(uint64_t connId)
{
    (void)connId;
    return 0;
}

const char *GetConnTypeStr(uint64_t connId)
{
    (void)connId;
    return "UNKNOWN";
}

uint64_t GenConnId(int32_t connType, int32_t id)
{
    (void)connType;
    (void)id;
    return 0;
}

void HandleRepeatDeviceIdDataDelay(uint64_t connId, const AuthConnInfo *connInfo, bool fromServer,
    const AuthDataHead *head, const uint8_t *data)
{
    (void)connId;
    (void)connInfo;
    (void)fromServer;
    (void)head;
    (void)data;
}

AuthFsm *GetAuthFsmByConnId(uint64_t connId, bool isServer, bool isConnectSide)
{
    (void)connId;
    (void)isServer;
    (void)isConnectSide;
    return nullptr;
}

int32_t LnnInitModuleNotifyWithRetryAsync(uint32_t module, ModuleInitCallBack callback, uint32_t retryMax,
    uint32_t delay, bool isFirstDelay)
{
    (void)module;
    (void)callback;
    (void)retryMax;
    (void)delay;
    (void)isFirstDelay;
    return SOFTBUS_ERR;
}

void LnnInitModuleStatusSet(uint32_t module, InitDepsStatus status)
{
    (void)module;
    (void)status;
}

uint32_t ConnGetNewRequestId(ConnModule moduleId)
{
    (void)moduleId;
    return 0;
}

void LnnHbOnTrustedRelationReduced(void)
{
}

int32_t LnnGetRemoteNodeInfoById(const char *id, IdCategory type, NodeInfo *info)
{
    (void)id;
    (void)type;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetRemoteNodeInfoByKey(const char *key, NodeInfo *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnConvertDlId(const char *srcId, IdCategory srcIdType, IdCategory dstIdType, char *dstIdBuf,
    uint32_t dstIdBufLen)
{
    (void)srcId;
    (void)srcIdType;
    (void)dstIdType;
    (void)dstIdBuf;
    (void)dstIdBufLen;
    return SOFTBUS_ERR;
}

bool LnnGetOnlineStateById(const char *id, IdCategory type)
{
    (void)id;
    (void)type;
    return false;
}

int32_t LnnGetOsTypeByNetworkId(const char *networkId, int32_t *osType)
{
    (void)networkId;
    (void)osType;
    return SOFTBUS_ERR;
}

bool IsRemoteDeviceSupportBleGuide(const char *id, IdCategory type)
{
    (void)id;
    (void)type;
    return false;
}

int32_t LnnGetRemoteNumU32Info(const char *networkId, InfoKey key, uint32_t *info)
{
    (void)networkId;
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetRemoteStrInfo(const char *networkId, InfoKey key, char *info, uint32_t len)
{
    (void)networkId;
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetNetworkIdByUdid(const char *udid, char *buf, uint32_t len)
{
    (void)udid;
    (void)buf;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetNetworkIdByUdidHash(const uint8_t *udidHash, uint32_t udidHashLen, char *buf, uint32_t len,
    bool needOnline)
{
    (void)udidHash;
    (void)udidHashLen;
    (void)buf;
    (void)len;
    (void)needOnline;
    return SOFTBUS_ERR;
}

int32_t LnnGetNetworkIdByUuid(const char *uuid, char *buf, uint32_t len)
{
    (void)uuid;
    (void)buf;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalByteInfo(InfoKey key, uint8_t *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

const NodeInfo *LnnGetLocalNodeInfo(void)
{
    return nullptr;
}

int32_t LnnGetLocalNodeInfoSafe(NodeInfo *info)
{
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalNum64Info(InfoKey key, int64_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalNumU32Info(InfoKey key, uint32_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnNotifyEmptySessionKey(int64_t authId)
{
    (void)authId;
    return SOFTBUS_ERR;
}

int32_t LnnNotifyLeaveLnnByAuthHandle(AuthHandle *authHandle)
{
    (void)authHandle;
    return SOFTBUS_ERR;
}

void LnnDeleteLinkFinderInfo(const char *peerUdid)
{
    (void)peerUdid;
}

int32_t LnnRequestLeaveSpecific(const char *networkId, ConnectionAddrType addrType, DeviceLeaveReason leaveReason)
{
    (void)networkId;
    (void)addrType;
    (void)leaveReason;
    return SOFTBUS_ERR;
}

void DeleteNodeFromPcRestrictMap(const char *udidHash)
{
    (void)udidHash;
}

int32_t GetNodeFromPcRestrictMap(const char *udidHash, uint32_t *count)
{
    (void)udidHash;
    (void)count;
    return SOFTBUS_ERR;
}
}
