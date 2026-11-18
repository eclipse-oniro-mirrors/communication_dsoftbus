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

#include "auth_pre_link_json_mock.h"

#include "auth_device_common_key_struct.h"
#include "auth_hichain_adapter.h"
#include "auth_identity_service_adapter.h"
#include "auth_session_fsm.h"
#include "auth_session_json.h"
#include "auth_session_message.h"
#include "bus_center_info_key.h"
#include "lnn_cipherkey_manager_struct.h"
#include "lnn_common_utils.h"
#include "lnn_feature_capability.h"
#include "lnn_lane_interface.h"
#include "lnn_node_info.h"
#include "softbus_adapter_socket.h"
#include "softbus_error_code.h"
#include "wifi_direct_manager.h"

namespace OHOS {
void *g_authPreLinkJsonInterface;

extern "C" void RefreshRelationShip(const char *remoteUuid, const char *remoteMac);

static struct WifiDirectManager g_manager = {
    .refreshRelationShip = RefreshRelationShip,
};

AuthPreLinkJsonInterfaceMock::AuthPreLinkJsonInterfaceMock()
{
    g_authPreLinkJsonInterface = reinterpret_cast<void *>(this);
}

AuthPreLinkJsonInterfaceMock::~AuthPreLinkJsonInterfaceMock()
{
    g_authPreLinkJsonInterface = nullptr;
}

static AuthPreLinkJsonInterfaceMock *GetInterface()
{
    return reinterpret_cast<AuthPreLinkJsonInterfaceMock *>(g_authPreLinkJsonInterface);
}

/*
 * Only the two pre-link entry points dispatch to the gmock instance; every other
 * extern referenced by the included auth_session_json.c is an inert stub, so the
 * pre-link json tests no longer share the 76-method AuthSessionJsonInterface.
 */
extern "C" {
int32_t GetFd(uint64_t connId)
{
    return GetInterface()->GetFd(connId);
}

int32_t AddToAuthPreLinkList(uint32_t requestId, int32_t fd, ConnectionAddr *connAddr)
{
    return GetInterface()->AddToAuthPreLinkList(requestId, fd, connAddr);
}

int32_t LnnGetUdidByBrMac(const char *brMac, char *udid, uint32_t udidLen)
{
    (void)brMac;
    (void)udid;
    (void)udidLen;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx)
{
    (void)key;
    (void)info;
    (void)len;
    (void)ifIdx;
    return SOFTBUS_ERR;
}

int32_t FindAuthPreLinkNodeById(uint32_t requestId, AuthPreLinkNode *reuseNode)
{
    (void)requestId;
    (void)reuseNode;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalNodeInfoSafe(NodeInfo *info)
{
    (void)info;
    return SOFTBUS_ERR;
}

bool IsFeatureSupport(uint64_t feature, FeatureCapability capaBit)
{
    (void)feature;
    (void)capaBit;
    return false;
}

bool IsSupportFeatureByCapaBit(uint32_t feature, AuthCapability capaBit)
{
    (void)feature;
    (void)capaBit;
    return false;
}

bool IsPotentialTrustedDeviceDp(const char *deviceIdHash, bool isOnlyPointToPoint)
{
    (void)deviceIdHash;
    (void)isOnlyPointToPoint;
    return false;
}

bool IsSupportUDIDAbatement(void)
{
    return false;
}

bool IsNeedUDIDAbatement(const AuthSessionInfo *info)
{
    (void)info;
    return false;
}

bool IsPotentialTrustedDevice(TrustedRelationIdType idType, const char *deviceId, bool isPrecise, bool isPointToPoint)
{
    (void)idType;
    (void)deviceId;
    (void)isPrecise;
    (void)isPointToPoint;
    return false;
}

bool IsAuthPreLinkNodeExist(uint32_t requestId)
{
    (void)requestId;
    return false;
}

bool GetSessionKeyProfile(int32_t sessionKeyId, uint8_t *sessionKey, uint32_t *length)
{
    (void)sessionKeyId;
    (void)sessionKey;
    (void)length;
    return false;
}

void DelSessionKeyProfile(int32_t sessionKeyId)
{
    (void)sessionKeyId;
}

int32_t LnnGetAuthPort(const NodeInfo *info, int32_t ifnameIdx)
{
    (void)info;
    (void)ifnameIdx;
    return SOFTBUS_ERR;
}

int32_t LnnGetSessionPort(const NodeInfo *info, int32_t ifnameIdx)
{
    (void)info;
    (void)ifnameIdx;
    return SOFTBUS_ERR;
}

int32_t PostAuthData(uint64_t connId, bool toServer, const AuthDataHead *head, const uint8_t *data)
{
    (void)connId;
    (void)toServer;
    (void)head;
    (void)data;
    return SOFTBUS_ERR;
}

int32_t EncryptInner(
    const SessionKeyList *list, AuthLinkType type, const InDataInfo *inDataInfo, uint8_t **outData, uint32_t *outLen)
{
    (void)list;
    (void)type;
    (void)inDataInfo;
    (void)outData;
    (void)outLen;
    return SOFTBUS_ERR;
}

void DestroySessionKeyList(SessionKeyList *list)
{
    (void)list;
}

int32_t AuthManagerGetSessionKey(int64_t authSeq, const AuthSessionInfo *info, SessionKey *sessionKey)
{
    (void)authSeq;
    (void)info;
    (void)sessionKey;
    return SOFTBUS_ERR;
}

int32_t AddSessionKey(SessionKeyList *list, int32_t index, const SessionKey *key, AuthLinkType type, bool isOldKey)
{
    (void)list;
    (void)index;
    (void)key;
    (void)type;
    (void)isOldKey;
    return SOFTBUS_ERR;
}

int32_t SetSessionKeyAvailable(SessionKeyList *list, int32_t index)
{
    (void)list;
    (void)index;
    return SOFTBUS_ERR;
}

int64_t AuthDeviceGetIdByConnInfo(const AuthConnInfo *connInfo, bool isServer)
{
    (void)connInfo;
    (void)isServer;
    return 0;
}

uint32_t AuthGetDecryptSize(uint32_t inLen)
{
    (void)inLen;
    return 0;
}

int32_t AuthDeviceDecrypt(
    AuthHandle *authHandle, const uint8_t *inData, uint32_t inLen, uint8_t *outData, uint32_t *outLen)
{
    (void)authHandle;
    (void)inData;
    (void)inLen;
    (void)outData;
    (void)outLen;
    return SOFTBUS_ERR;
}

int32_t AuthManagerSetSessionKey(
    int64_t authSeq, AuthSessionInfo *info, const SessionKey *sessionKey, bool isConnect, bool isOldKey)
{
    (void)authSeq;
    (void)info;
    (void)sessionKey;
    (void)isConnect;
    (void)isOldKey;
    return SOFTBUS_ERR;
}

uint64_t GenerateLaneId(const char *localUdid, const char *remoteUdid, LaneLinkType linkType)
{
    (void)localUdid;
    (void)remoteUdid;
    (void)linkType;
    return 0;
}

int32_t UpdateLaneResourceLaneId(uint64_t oldLaneId, uint64_t newLaneId, const char *peerUdid)
{
    (void)oldLaneId;
    (void)newLaneId;
    (void)peerUdid;
    return SOFTBUS_ERR;
}

struct WifiDirectManager *GetWifiDirectManager(void)
{
    return &g_manager;
}

void RefreshRelationShip(const char *remoteUuid, const char *remoteMac)
{
    (void)remoteUuid;
    (void)remoteMac;
}

int32_t DecryptInner(
    const SessionKeyList *list, AuthLinkType type, const InDataInfo *inDataInfo, uint8_t **outData, uint32_t *outLen)
{
    (void)list;
    (void)type;
    (void)inDataInfo;
    (void)outData;
    (void)outLen;
    return SOFTBUS_ERR;
}

int32_t DataDecompress(uint8_t *in, uint32_t inLen, uint8_t **out, uint32_t *outLen)
{
    (void)in;
    (void)inLen;
    (void)out;
    (void)outLen;
    return SOFTBUS_ERR;
}

const NodeInfo *LnnGetLocalNodeInfo(void)
{
    return nullptr;
}

int32_t LnnGetProxyPort(const NodeInfo *info, int32_t ifnameIdx)
{
    (void)info;
    (void)ifnameIdx;
    return SOFTBUS_ERR;
}

const char *LnnGetBtMac(const NodeInfo *info)
{
    (void)info;
    return nullptr;
}

const char *LnnGetP2pMac(const NodeInfo *info)
{
    (void)info;
    return nullptr;
}

const char *LnnGetDeviceName(const DeviceBasicInfo *info)
{
    (void)info;
    return nullptr;
}

char *LnnConvertIdToDeviceType(uint16_t typeId)
{
    (void)typeId;
    return nullptr;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t InitSoftbusChain(SoftbusCertChain *softbusCertChain)
{
    (void)softbusCertChain;
    return SOFTBUS_ERR;
}

void FreeSoftbusChain(SoftbusCertChain *softbusCertChain)
{
    (void)softbusCertChain;
}

int32_t LnnGetDeviceDisplayName(const char *nickName, const char *defaultName, char *deviceName, uint32_t len)
{
    (void)nickName;
    (void)defaultName;
    (void)deviceName;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t VerifyCertificate(SoftbusCertChain *softbusCertChain, const NodeInfo *nodeInfo, const AuthSessionInfo *info)
{
    (void)softbusCertChain;
    (void)nodeInfo;
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnConvertDeviceTypeToId(const char *deviceType, uint16_t *typeId)
{
    (void)deviceType;
    (void)typeId;
    return SOFTBUS_ERR;
}

void LnnDumpRemotePtk(const char *oldPtk, const char *newPtk, const char *log)
{
    (void)oldPtk;
    (void)newPtk;
    (void)log;
}

int32_t LnnEncryptAesGcm(AesGcmInputParam *in, int32_t keyIndex, uint8_t **out, uint32_t *outLen)
{
    (void)in;
    (void)keyIndex;
    (void)out;
    (void)outLen;
    return SOFTBUS_ERR;
}

int32_t AuthFindLatestNormalizeKey(const char *udidHash, AuthDeviceKeyInfo *deviceKey, bool clearOldKey)
{
    (void)udidHash;
    (void)deviceKey;
    (void)clearOldKey;
    return SOFTBUS_ERR;
}

int32_t AuthFindDeviceKey(const char *udidHash, int32_t keyType, AuthDeviceKeyInfo *deviceKey)
{
    (void)udidHash;
    (void)keyType;
    (void)deviceKey;
    return SOFTBUS_ERR;
}

void AuthGetLatestIdByUuid(const char *uuid, AuthLinkType type, bool isMeta, AuthHandle *authHandle)
{
    (void)uuid;
    (void)type;
    (void)isMeta;
    (void)authHandle;
}

int32_t LnnRetrieveDeviceInfoByNetworkId(const char *networkId, NodeInfo *info)
{
    (void)networkId;
    (void)info;
    return SOFTBUS_ERR;
}

AuthManager *GetAuthManagerByAuthId(int64_t authId)
{
    (void)authId;
    return nullptr;
}

int32_t GetLatestSessionKey(const SessionKeyList *list, AuthLinkType type, int32_t *index, SessionKey *key)
{
    (void)list;
    (void)type;
    (void)index;
    (void)key;
    return SOFTBUS_ERR;
}

void DelDupAuthManager(AuthManager *auth)
{
    (void)auth;
}

int32_t LnnDecryptAesGcm(AesGcmInputParam *in, uint8_t **out, uint32_t *outLen)
{
    (void)in;
    (void)out;
    (void)outLen;
    return SOFTBUS_ERR;
}

int32_t LnnGetUnifiedDeviceName(char *unifiedName, uint32_t len)
{
    (void)unifiedName;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t LnnSetLocalStrInfo(InfoKey key, const char *info)
{
    (void)key;
    (void)info;
    return SOFTBUS_ERR;
}

const char *LnnGetDeviceUdid(const NodeInfo *info)
{
    (void)info;
    return nullptr;
}

uint64_t LnnGetSupportedProtocols(const NodeInfo *info)
{
    (void)info;
    return 0;
}

int32_t GetExtData(char *value, uint32_t len)
{
    (void)value;
    (void)len;
    return SOFTBUS_ERR;
}

bool PackCipherKeySyncMsg(void *json)
{
    (void)json;
    return false;
}

int32_t LnnGetP2pRole(const NodeInfo *info)
{
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnGetStaFrequency(const NodeInfo *info)
{
    (void)info;
    return SOFTBUS_ERR;
}

int32_t LnnUpdateLocalBroadcastCipherKey(BroadcastCipherKey *broadcastKey)
{
    (void)broadcastKey;
    return SOFTBUS_ERR;
}

bool LnnHasDiscoveryType(const NodeInfo *info, DiscoveryType type)
{
    (void)info;
    (void)type;
    return false;
}

void ProcessCipherKeySyncInfo(const void *json, const char *networkId)
{
    (void)json;
    (void)networkId;
}

int32_t AuthFindNormalizeKeyByServerSide(const char *udidHash, bool isServer, AuthDeviceKeyInfo *deviceKey)
{
    (void)udidHash;
    (void)isServer;
    (void)deviceKey;
    return SOFTBUS_ERR;
}

void AuthUpdateCreateTime(const char *udidHash, int32_t keyType, bool isServer)
{
    (void)udidHash;
    (void)keyType;
    (void)isServer;
}

int32_t SoftBusGenerateStrHash(const unsigned char *str, uint32_t len, unsigned char *hash)
{
    (void)str;
    (void)len;
    (void)hash;
    return SOFTBUS_ERR;
}

int32_t SoftBusSocketGetPeerName(int32_t socketFd, SoftBusSockAddr *addr)
{
    (void)socketFd;
    (void)addr;
    return SOFTBUS_ERR;
}

int32_t LnnGetLocalByteInfo(InfoKey key, uint8_t *info, uint32_t len)
{
    (void)key;
    (void)info;
    (void)len;
    return SOFTBUS_ERR;
}

bool LnnIsDefaultOhosAccount(void)
{
    return false;
}

int32_t IdServiceQueryCredential(
    int32_t userId, const char *udidHash, const char *accountidHash, bool isSameAccount, char **credList)
{
    (void)userId;
    (void)udidHash;
    (void)accountidHash;
    (void)isSameAccount;
    (void)credList;
    return SOFTBUS_ERR;
}

int32_t AuthIdServiceQueryCredential(
    int32_t peerUserId, const char *udidHash, const char *accountidHash, bool isSameAccount, char **credList)
{
    (void)peerUserId;
    (void)udidHash;
    (void)accountidHash;
    (void)isSameAccount;
    (void)credList;
    return SOFTBUS_ERR;
}

char *IdServiceGetCredIdFromCredList(int32_t userId, const char *credList)
{
    (void)userId;
    (void)credList;
    return nullptr;
}

void IdServiceDestroyCredentialList(char **returnData)
{
    (void)returnData;
}

int32_t GetAllForegroundAccountIds(int32_t **userIds, uint32_t *userIdsLen)
{
    (void)userIds;
    (void)userIdsLen;
    return SOFTBUS_ERR;
}

int32_t GetActiveOsAccountIds(void)
{
    return SOFTBUS_ERR;
}

bool IsTrustedDeviceFromAccess(const char *peerAccountHash, const char *peerUdid, int32_t peerUserId)
{
    (void)peerAccountHash;
    (void)peerUdid;
    (void)peerUserId;
    return false;
}

void LnnDumpSparkCheck(const unsigned char *sparkCheck, const char *log)
{
    (void)sparkCheck;
    (void)log;
}

int32_t LnnJudgeDeviceTypeAndGetOsAccountInfo(uint8_t *accountHash, uint32_t len)
{
    (void)accountHash;
    (void)len;
    return SOFTBUS_ERR;
}

int32_t JudgeDeviceTypeAndGetOsAccountIds(void)
{
    return SOFTBUS_ERR;
}

char *IdServiceGetCredIdByCredType(int32_t localUserId, int32_t peerUserId, int32_t credType,
    const char *udidHash)
{
    (void)localUserId;
    (void)peerUserId;
    (void)credType;
    (void)udidHash;
    return nullptr;
}

void CredTypesSort(int32_t *credTypes, int32_t credTypesLen)
{
    (void)credTypes;
    (void)credTypesLen;
}

int32_t IsSKIdFindAclInfo(int32_t sessionKeyId, char *peerUdid)
{
    (void)sessionKeyId;
    (void)peerUdid;
    return SOFTBUS_ERR;
}
}
} // namespace OHOS
