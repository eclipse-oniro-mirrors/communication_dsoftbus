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
 * trans enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append the
 * missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in TransEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * TRANS_ENHANCE_FUNC rows get a generated wrapper in g_enhance_trans_func.c;
 * TRANS_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_trans_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of TransEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_TRANS_FUNC_TABLE_H
#define G_ENHANCE_TRANS_FUNC_TABLE_H

TRANS_ENHANCE_FUNC(initQos, InitQos, int32_t, (void), (), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(notifyQosChannelOpened, NotifyQosChannelOpened, int32_t,
    (const ChannelInfo *chanInfo), (chanInfo), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(notifyQosChannelClosed, NotifyQosChannelClosed, void,
    (int32_t channelId, int32_t channelType), (channelId, channelType), );
TRANS_ENHANCE_FUNC(getExtQosInfo, GetExtQosInfo, void,
    (const SessionParam *param, QosInfo *qosInfo, uint32_t index, AllocExtendInfo *extendInfo),
    (param, qosInfo, index, extendInfo), );
TRANS_ENHANCE_FUNC(setDefaultQdisc, SetDefaultQdisc, int32_t, (void), (), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(transReversePullUp, TransReversePullUp, int32_t,
    (const uint32_t chatMode, const uint32_t businessFlag, const char *pkgName),
    (chatMode, businessFlag, pkgName), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(transGetPkgnameByBusinessFlag, TransGetPkgnameByBusinessFlag, int32_t,
    (const uint32_t businessFlag, char *pkgName, const uint32_t pkgLen), (businessFlag, pkgName, pkgLen), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(initSoftbusPagingResPull, InitSoftbusPagingResPull, int32_t, (void), (), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(deInitSoftbusPagingResPull, DeInitSoftbusPagingResPull, void, (void), (), );
TRANS_ENHANCE_FUNC(initSoftbusPaging, InitSoftbusPaging, int32_t, (void), (), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(deInitSoftbusPaging, DeInitSoftbusPaging, void, (void), (), );
TRANS_ENHANCE_FUNC(transPagingDeathCallback, TransPagingDeathCallback, void,
    (const char *pkgName, int32_t pid), (pkgName, pid), );
TRANS_ENHANCE_FUNC(transPagingHasListenAndGetInfo, TransPagingHasListenAndGetInfo, bool,
    (ProxyChannelInfo *info), (info), true);
TRANS_ENHANCE_FUNC(transPagingGetPidAndDataByFlg, TransPagingGetPidAndDataByFlg, int32_t,
    (bool isClient, uint32_t businessFlag, int32_t *pid, char *data, uint32_t *len),
    (isClient, businessFlag, pid, data, len), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(transDelPagingInfoByBusinessFlag, TransDelPagingInfoByBusinessFlag, int32_t,
    (uint32_t businessFlag), (businessFlag), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(clientOpenHtpChannel, ClientOpenHtpChannel, int32_t,
    (int32_t channelId, int64_t requestId, const char *localMac, const char *remoteMac),
    (channelId, requestId, localMac, remoteMac), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(serverOpenHtpChannel, ServerOpenHtpChannel, int32_t,
    (const char *remoteIp, int64_t flIdentity), (remoteIp, flIdentity), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(closeHtpChannel, CloseHtpChannel, int32_t, (int32_t channelId), (channelId), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(serverUpdateHtpChannel, ServerUpdateHtpChannel, void,
    (int64_t flIdentity, int32_t channelId), (flIdentity, channelId), );
TRANS_ENHANCE_FUNC(checkHtpPermission, CheckHtpPermission, bool, (int32_t uid), (uid), false);
TRANS_ENHANCE_FUNC(transProcessGroupTalkieInfo, TransProcessGroupTalkieInfo, void, (const char *pkgName), (pkgName), );
TRANS_ENHANCE_FUNC(checkAuthChannelSessionNameValid, CheckAuthChannelSessionNameValid, bool,
    (const char *sessionName), (sessionName), false);
TRANS_ENHANCE_FUNC(transCheckNetworkDelegate, TransCheckNetworkDelegate, bool,
    (const char *sessionName), (sessionName), false);
TRANS_ENHANCE_FUNC(transCheckP2pOnly, TransCheckP2pOnly, bool, (const char *sessionName), (sessionName), false);
TRANS_ENHANCE_FUNC(transCheckDcTriggerVirtualLink, TransCheckDcTriggerVirtualLink, bool,
    (const char *sessionName, const char *peerNetworkId), (sessionName, peerNetworkId), false);
TRANS_ENHANCE_FUNC(loadTransPermissionJson, LoadTransPermissionJson, int32_t, (void), (), SOFTBUS_OK);
TRANS_ENHANCE_FUNC(transD2dQosUnregister, TransD2dQosUnregister, void,
    (int32_t channelId, char *sleMac, uint32_t macLen), (channelId, sleMac, macLen), );
TRANS_ENHANCE_FUNC(isMultipathWhitelist, IsMultipathWhitelist, bool,
    (const char *processName, bool *isWhitelist), (processName, isWhitelist), false);
TRANS_ENHANCE_FUNC(cancelEncryptionCheck, CancelEncryptionCheck, bool,
    (const char *processName, pid_t callingUid), (processName, callingUid), false);
TRANS_ENHANCE_FUNC(permissionCheck, PermissionCheck, bool, (void), (), false);
TRANS_ENHANCE_FUNC(transCloseAllMetaSocket, TransCloseAllMetaSocket, void, (void), (), );
TRANS_ENHANCE_FUNC(transCloseAllD2DChannel, TransCloseAllD2DChannel, void,
    (const char *networkId, const char *uuid, const char *udid, const char *peerIp, int32_t type),
    (networkId, uuid, udid, peerIp, type), );

#endif /* G_ENHANCE_TRANS_FUNC_TABLE_H */
