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
/*
 * auth enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append the
 * missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in AuthEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * AUTH_ENHANCE_FUNC rows get a generated wrapper in g_enhance_auth_func.c;
 * AUTH_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_auth_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of AuthEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_AUTH_FUNC_TABLE_H
#define G_ENHANCE_AUTH_FUNC_TABLE_H

AUTH_ENHANCE_FUNC(authMetaInit, AuthMetaInit, int32_t, (const AuthTransCallback *callback), (callback), SOFTBUS_OK);
AUTH_ENHANCE_FUNC(authMetaNotifyDataReceived, AuthMetaNotifyDataReceived, void,
    (uint32_t connectionId, const SocketPktHead *pktHead, const uint8_t *data), (connectionId, pktHead, data), );
AUTH_ENHANCE_FUNC(isNeedUDIDAbatement, IsNeedUDIDAbatement, bool, (const AuthSessionInfo *info), (info), false);
AUTH_ENHANCE_FUNC(generateCertificate, GenerateCertificate, int32_t,
    (SoftbusCertChain *softbusCertChain, const AuthSessionInfo *info),
    (softbusCertChain, info), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(verifyCertificate, VerifyCertificate, int32_t,
    (SoftbusCertChain *softbusCertChain, const NodeInfo *nodeInfo, const AuthSessionInfo *info),
    (softbusCertChain, nodeInfo, info), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authUpdateNormalizeKeyIndex, AuthUpdateNormalizeKeyIndex, void,
    (const char *udidHash, int64_t index, AuthLinkType type, SessionKey *normalizedKey, bool isServer),
    (udidHash, index, type, normalizedKey, isServer), );
AUTH_ENHANCE_FUNC(delAuthMetaManagerByConnectionId, DelAuthMetaManagerByConnectionId, void,
    (uint32_t connectionId), (connectionId), );
AUTH_ENHANCE_FUNC(authMetaGetConnInfoBySide, AuthMetaGetConnInfoBySide, int32_t,
    (const char *networkId, bool isClient, AuthConnInfo *connInfo),
    (networkId, isClient, connInfo), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authClearDeviceKey, AuthClearDeviceKey, void, (void), (), );
AUTH_ENHANCE_FUNC(authMetaGetOsTypeByMetaNodeId, AuthMetaGetOsTypeByMetaNodeId, int32_t,
    (const char *metaNodeId, int32_t *osType), (metaNodeId, osType), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetMetaTypeByMetaNodeId, AuthMetaGetMetaTypeByMetaNodeId, int32_t,
    (const char *metaNodeId, int32_t *metaType), (metaNodeId, metaType), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetMetaNodeIdByIp, AuthMetaGetMetaNodeIdByIp, int32_t,
    (const char *ip, char *metaNodeId, int32_t len), (ip, metaNodeId, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetDeviceIdByMetaNodeId, AuthMetaGetDeviceIdByMetaNodeId, int32_t,
    (const char *metaNodeId, char *deviceId, uint32_t len), (metaNodeId, deviceId, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetP2pMacByMetaNodeId, AuthMetaGetP2pMacByMetaNodeId, int32_t,
    (const char *metaNodeId, char *p2pMacAddr, int32_t len), (metaNodeId, p2pMacAddr, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetMetaValueByMetaNodeId, AuthMetaGetMetaValueByMetaNodeId, bool,
    (const char *metaNodeId), (metaNodeId), false);
AUTH_ENHANCE_FUNC(authMetaGetFeatureSDKByMetaNodeId, AuthMetaGetFeatureSDKByMetaNodeId, int32_t,
    (const char *metaNodeId, uint64_t *featureSDK), (metaNodeId, featureSDK), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetLocalUuidByPeerMetaNodeId, AuthMetaGetLocalUuidByPeerMetaNodeId, int32_t,
    (const char *peerMetaNodeId, char *localUuid, uint32_t len),
    (peerMetaNodeId, localUuid, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetAuthHandleByPeerMetaNodeId, AuthMetaGetAuthHandleByPeerMetaNodeId, int32_t,
    (const char *peerMetaNodeId, AuthHandle *authHandle), (peerMetaNodeId, authHandle), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetPeerMetaNodeIdByPeerAuthId, AuthMetaGetPeerMetaNodeIdByPeerAuthId, int32_t,
    (int64_t peerAuthId, char *peerMetaNodeId, uint32_t len),
    (peerAuthId, peerMetaNodeId, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaIsSupportConcurrentByConnectionId, AuthMetaIsSupportConcurrentByConnectionId, bool,
    (uint32_t connectionId), (connectionId), false);
AUTH_ENHANCE_FUNC(authMetaGetLocalMetaNodeIdByPeerMetaNodeId, AuthMetaGetLocalMetaNodeIdByPeerMetaNodeId, int32_t,
    (const char *peerMetaNodeId, char *localMetaNodeId, uint32_t len),
    (peerMetaNodeId, localMetaNodeId, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaGetPeerUdidByMetaNodeId, AuthMetaGetPeerUdidByMetaNodeId, int32_t,
    (const char *metaNodeId, char *peerUdid, uint32_t len), (metaNodeId, peerUdid, len), SOFTBUS_NOT_IMPLEMENT);
AUTH_ENHANCE_FUNC(authMetaIsSupportConcurrentByRemoteIp, AuthMetaIsSupportConcurrentByRemoteIp, bool,
    (const char *ip), (ip), false);
AUTH_ENHANCE_FUNC(authMetaIsSupportConcurrentByMetaNodeId, AuthMetaIsSupportConcurrentByMetaNodeId, bool,
    (const char *metaNodeId), (metaNodeId), false);
AUTH_ENHANCE_FUNC(authMetaGetNetworkIds, AuthMetaGetNetworkIds, int32_t,
    (const char *udid, char **networkIds, uint32_t *networkIdCount),
    (udid, networkIds, networkIdCount), SOFTBUS_NOT_IMPLEMENT);

#endif /* G_ENHANCE_AUTH_FUNC_TABLE_H */
