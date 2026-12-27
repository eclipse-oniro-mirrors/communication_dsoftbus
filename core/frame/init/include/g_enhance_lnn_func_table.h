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
 * lnn enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append the
 * missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in LnnEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * LNN_ENHANCE_FUNC rows get a generated wrapper in g_enhance_lnn_func.c;
 * LNN_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_lnn_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of LnnEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_LNN_FUNC_TABLE_H
#define G_ENHANCE_LNN_FUNC_TABLE_H

LNN_ENHANCE_FUNC(lnnTimeSyncImplInit, LnnTimeSyncImplInit, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnTimeChangeNotify, LnnTimeChangeNotify, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnTimeSyncImplDeinit, LnnTimeSyncImplDeinit, void, (void), (), );
LNN_ENHANCE_FUNC(lnnStartTimeSyncImpl, LnnStartTimeSyncImpl, int32_t,
    (const char *targetNetworkId, TimeSyncAccuracy accuracy, TimeSyncPeriod period,
    const TimeSyncImplCallback *callback),
    (targetNetworkId, accuracy, period, callback), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnStopTimeSyncImpl, LnnStopTimeSyncImpl, int32_t,
    (const char *targetNetworkId), (targetNetworkId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC_MANUAL(lnnInitDecisionCenter, LnnInitDecisionCenter, int32_t, (uint32_t version), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDeinitDecisionCenter, LnnDeinitDecisionCenter, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDcSubscribe, LnnDcSubscribe, int32_t, (DcTask *task), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDcUnsubscribe, LnnDcUnsubscribe, int32_t, (DcTask *task), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDcDispatchEvent, LnnDcDispatchEvent, void, (DcEvent *dcEvent), (), );
LNN_ENHANCE_FUNC(triggerSparkGroupBuild, TriggerSparkGroupBuild, void, (uint32_t delayTime), (delayTime), );
LNN_ENHANCE_FUNC(triggerSparkGroupClear, TriggerSparkGroupClear, void,
    (uint32_t state, uint32_t delayTime), (state, delayTime), );
LNN_ENHANCE_FUNC(triggerSparkGroupJoinAgain, TriggerSparkGroupJoinAgain, void,
    (const char *udid, uint32_t delayTime), (udid, delayTime), );
LNN_ENHANCE_FUNC(initControlPlane, InitControlPlane, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(deinitControlPlane, DeinitControlPlane, void, (void), (), );
LNN_ENHANCE_FUNC(queryControlPlaneNodeValid, QueryControlPlaneNodeValid, int32_t,
    (const char *deviceId), (deviceId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDumpControlLaneGroupInfo, LnnDumpControlLaneGroupInfo, int32_t, (int32_t fd), (fd), SOFTBUS_OK);
LNN_ENHANCE_FUNC(isSparkGroupEnabled, IsSparkGroupEnabled, bool, (void), (), false);
LNN_ENHANCE_FUNC(lnnInitSLeRange, LnnInitSleRange, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitSleRange, LnnDeinitSleRange, void, (void), (), );
LNN_ENHANCE_FUNC(lnnUnregSleRangeCb, LnnUnregSleRangeCb, void, (void), (), );
LNN_ENHANCE_FUNC(lnnStopRange, LnnStopRange, int32_t, (const RangeConfig *config), (config), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnStartRange, LnnStartRange, int32_t, (const RangeConfig *config), (config), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRegSleRangeCb, LnnRegSleRangeCb, void, (const ISleRangeInnerCallback *callback), (callback), );
LNN_ENHANCE_FUNC(sleRangeDeathCallback, SleRangeDeathCallback, void, (void), (), );
LNN_ENHANCE_FUNC(lnnDestroyCoapConnectList, LnnDestroyCoapConnectList, void, (void), (), );
LNN_ENHANCE_FUNC(lnnCoapConnect, LnnCoapConnect, void, (const char *ip), (ip), );
LNN_ENHANCE_FUNC(lnnCoapConnectInit, LnnCoapConnectInit, void, (void), (), );
LNN_ENHANCE_FUNC(lnnCoapConnectDeinit, LnnCoapConnectDeinit, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(hbUpdateBleScanFilter, HbUpdateBleScanFilter, int32_t,
    (int32_t listenerId, LnnHeartbeatType type), (), );
LNN_ENHANCE_FUNC_MANUAL(hbGenerateBitPosition, HbGenerateBitPosition, int32_t,
    (int32_t min, int32_t max, int64_t seed, int32_t *randPos, int32_t num), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnSendBroadcastInfoToLp, LnnSendBroadcastInfoToLp, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnBleHbRegDataLevelChangeCb, LnnBleHbRegDataLevelChangeCb, void,
    (const IDataLevelChangeCallback *callback), (callback), );
LNN_ENHANCE_FUNC(lnnBleHbUnregDataLevelChangeCb, LnnBleHbUnregDataLevelChangeCb, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnAdjustScanPolicy, LnnAdjustScanPolicy, void, (void), (), );
LNN_ENHANCE_FUNC(hbBuildUserIdCheckSum, HbBuildUserIdCheckSum, int32_t,
    (const int32_t *userIdArray, int32_t num, uint8_t *custData, int32_t len),
    (userIdArray, num, custData, len), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(encryptUserId, EncryptUserId, int32_t,
    (uint8_t *advUserId, uint32_t len, int32_t userId), (), );
LNN_ENHANCE_FUNC(decryptUserId, DecryptUserId, int32_t,
    (NodeInfo *deviceInfo, uint8_t *advUserId, uint32_t len), (deviceInfo, advUserId, len), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnRegisterBleLpDeviceMediumMgr, LnnRegisterBleLpDeviceMediumMgr, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnRegisterSleHeartbeatMediumMgr, LnnRegisterSleHeartbeatMediumMgr, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(sendDeviceStateToMlps, SendDeviceStateToMlps, void, (void *para), (para), );
LNN_ENHANCE_FUNC(updateLocalDeviceInfoToMlps, UpdateLocalDeviceInfoToMlps, void,
    (const NodeInfo *localInfo), (localInfo), );
LNN_ENHANCE_FUNC_MANUAL(updateRemoteDeviceInfoToMlps, UpdateRemoteDeviceInfoToMlps, void,
    (const NodeInfo *info), (), );
LNN_ENHANCE_FUNC_MANUAL(updateRemoteDeviceInfoListToMlps, UpdateRemoteDeviceInfoListToMlps, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(getBurstAdvId, GetBurstAdvId, int32_t, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(sendDeviceInfoToSHByType, SendDeviceInfoToSHByType, int32_t, (LpFeatureType type), (), );
LNN_ENHANCE_FUNC_MANUAL(sendAdvInfoToMlps, SendAdvInfoToMlps, int32_t,
    (LpBroadcastParam *lpAdvParam, LpServerType type), (), );
LNN_ENHANCE_FUNC_MANUAL(switchHeartbeatReportChannel, SwitchHeartbeatReportChannel, int32_t,
    (bool isToAP, uint16_t scanInterval, uint16_t scanWindow), (), );
LNN_ENHANCE_FUNC(isSupportLpFeature, IsSupportLpFeature, bool, (void), (), false);
LNN_ENHANCE_FUNC(lnnIsSupportLpSparkFeature, LnnIsSupportLpSparkFeature, bool, (void), (), false);
LNN_ENHANCE_FUNC(isFeatureSupportDetail, IsFeatureSupportDetail, bool, (void), (), false);
LNN_ENHANCE_FUNC(setLpKeepAliveState, SetLpKeepAliveState, void, (void *para), (para), );
LNN_ENHANCE_FUNC_MANUAL(lnnRegistBleHeartbeatMediumMgr, LnnRegistBleHeartbeatMediumMgr, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnRequestCheckOnlineStatus, LnnRequestCheckOnlineStatus, int32_t,
    (const char *networkId, uint64_t timeout), (networkId, timeout), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(isSupportMcuFeature, IsSupportMcuFeature, bool, (void), (), false);
LNN_ENHANCE_FUNC_MANUAL(lnnSendDeviceStateToMcu, LnnSendDeviceStateToMcu, void, (void *para), (para), );
LNN_ENHANCE_FUNC(lnnInitMcu, LnnInitMcu, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(enablePowerControl, EnablePowerControl, int32_t,
    (const WifiDirectLinkInfo *wifiDirectInfo), (wifiDirectInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(disablePowerControl, DisablePowerControl, void,
    (const WifiDirectLinkInfo *wifiDirectInfo), (wifiDirectInfo), );
LNN_ENHANCE_FUNC(lnnDeinitScore, LnnDeinitScore, void, (void), (), );
LNN_ENHANCE_FUNC(lnnInitScore, LnnInitScore, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnStartScoring, LnnStartScoring, int32_t, (int32_t interval), (interval), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(lnnStopScoring, LnnStopScoring, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnGetWlanLinkedInfo, LnnGetWlanLinkedInfo, int32_t,
    (LnnWlanLinkedInfo *info), (info), SOFTBUS_LANE_SELECT_FAIL);
LNN_ENHANCE_FUNC_MANUAL(lnnGetAllChannelScore, LnnGetAllChannelScore, int32_t,
    (LnnChannelScore **scoreList, uint32_t *listSize), (), );
LNN_ENHANCE_FUNC(lnnInitVapInfo, LnnInitVapInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDeinitVapInfo, LnnDeinitVapInfo, void, (void), (), );
LNN_ENHANCE_FUNC(lnnAddLocalVapInfo, LnnAddLocalVapInfo, int32_t,
    (LnnVapType type, const LnnVapAttr *vapAttr), (type, vapAttr), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDeleteLocalVapInfo, LnnDeleteLocalVapInfo, int32_t,
    (LnnVapType type), (type), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC_MANUAL(lnnGetLocalVapInfo, LnnGetLocalVapInfo, int32_t, (LnnVapType type, LnnVapAttr *vapAttr), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnAddRemoteVapInfo, LnnAddRemoteVapInfo, int32_t,
    (const char *udid, LnnVapType type, const LnnVapAttr *vapAttr), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDeleteRemoteVapInfo, LnnDeleteRemoteVapInfo, int32_t, (const char *udid), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetRemoteVapInfo, LnnGetRemoteVapInfo, int32_t,
    (const char *udid, LnnVapType type, LnnVapAttr *vapAttr), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetLocalPreferChannel, LnnGetLocalPreferChannel, int32_t, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetLocalChannelCode, LnnGetLocalChannelCode, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnAddRemoteChannelCode, LnnAddRemoteChannelCode, int32_t,
    (const char *udid, int32_t channelCode), (udid, channelCode), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetRecommendChannel, LnnGetRecommendChannel, int32_t,
    (const char *udid, int32_t *preferChannel), (udid, preferChannel), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(isCloudSyncEnabled, IsCloudSyncEnabled, bool, (void), (), false);
LNN_ENHANCE_FUNC(isPowerControlEnabled, IsPowerControlEnabled, bool, (void), (), false);
LNN_ENHANCE_FUNC(lnnGetCurrChannelScore, LnnGetCurrChannelScore, int32_t,
    (int32_t channelId), (channelId), VIRTUAL_DEFAULT_SCORE);
LNN_ENHANCE_FUNC(isSupportLowLatency, IsSupportLowLatency, bool,
    (const TransReqInfo *reqInfo, const LaneLinkInfo *laneLinkInfo), (reqInfo, laneLinkInfo), false);
LNN_ENHANCE_FUNC(lnnInitQos, LnnInitQos, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitQos, LnnDeinitQos, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnRegPeriodAdjustmentCallback, LnnRegPeriodAdjustmentCallback, int32_t,
    (OnStatsPeriodAdjustment callback), (), );
LNN_ENHANCE_FUNC(lnnReportLaneIdStatsInfo, LnnReportLaneIdStatsInfo, void,
    (const LaneIdStatsInfo *statsList, uint32_t listSize), (statsList, listSize), );
LNN_ENHANCE_FUNC(lnnReportRippleData, LnnReportRippleData, void,
    (uint64_t laneId, const LnnRippleData *data), (laneId, data), );
LNN_ENHANCE_FUNC(lnnRequestQosOptimization, LnnRequestQosOptimization, int32_t,
    (const uint64_t *laneIdList, uint32_t listSize, int32_t *result, uint32_t resultSize),
    (laneIdList, listSize, result, resultSize), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnCancelQosOptimization, LnnCancelQosOptimization, void,
    (const uint64_t *laneIdList, uint32_t listSize), (laneIdList, listSize), );
LNN_ENHANCE_FUNC(lnnInitMetaNode, LnnInitMetaNode, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnInitMetaNodeExtLedger, LnnInitMetaNodeExtLedger, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitMetaNodeExtLedger, LnnDeinitMetaNodeExtLedger, void, (void), (), );
LNN_ENHANCE_FUNC(clearMetaNodeRequestByPid, ClearMetaNodeRequestByPid, void,
    (const char *pkgName, int32_t pid), (pkgName, pid), );
LNN_ENHANCE_FUNC(lnnDeinitMetaNode, LnnDeinitMetaNode, void, (void), (), );
LNN_ENHANCE_FUNC(lnnInitCipherKeyManager, LnnInitCipherKeyManager, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(lnnDeinitCipherKeyManager, LnnDeinitCipherKeyManager, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(getCipherKeyByNetworkId, GetCipherKeyByNetworkId, bool,
    (const char *networkId, int32_t seq, uint32_t tableIndex, AesCtrCipherKey *cipherkey, int32_t keyLen), (), );
LNN_ENHANCE_FUNC_MANUAL(getLocalCipherKey, GetLocalCipherKey, bool,
    (int32_t seq, uint32_t *tableIndex, AesCtrCipherKey *cipherkey, int32_t keyLen), (), );
LNN_ENHANCE_FUNC(loadBleBroadcastKey, LoadBleBroadcastKey, void, (void), (), );
LNN_ENHANCE_FUNC(isCipherManagerFindKey, IsCipherManagerFindKey, bool, (const char *udid), (udid), false);
LNN_ENHANCE_FUNC(packCipherKeySyncMsg, PackCipherKeySyncMsg, bool, (void *json), (json), true);
LNN_ENHANCE_FUNC(processCipherKeySyncInfo, ProcessCipherKeySyncInfo, void,
    (const void *json, const char *networkId), (json, networkId), );
LNN_ENHANCE_FUNC(lnnLoadLocalBroadcastCipherKey, LnnLoadLocalBroadcastCipherKey, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnGetLocalBroadcastCipherKey, LnnGetLocalBroadcastCipherKey, int32_t,
    (BroadcastCipherKey *broadcastKey), (broadcastKey), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(lnnSaveLocalBroadcastCipherKey, LnnSaveLocalBroadcastCipherKey, int32_t,
    (const BroadcastCipherKey *broadcastKey), (), );
LNN_ENHANCE_FUNC(lnnUpdateLocalBroadcastCipherKey, LnnUpdateLocalBroadcastCipherKey, int32_t,
    (BroadcastCipherKey *broadcastKey), (broadcastKey), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnGetLocalBroadcastCipherInfo, LnnGetLocalBroadcastCipherInfo, int32_t,
    (CloudSyncInfo *info), (info), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnSetRemoteBroadcastCipherInfo, LnnSetRemoteBroadcastCipherInfo, int32_t,
    (const char *value, const char *udid), (value, udid), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnLoadLocalDeviceInfo, LnnLoadLocalDeviceInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnLoadRemoteDeviceInfo, LnnLoadRemoteDeviceInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSaveLocalDeviceInfo, LnnSaveLocalDeviceInfo, int32_t,
    (const NodeInfo *deviceInfo), (deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetLocalDevInfo, LnnGetLocalDevInfo, int32_t,
    (NodeInfo *deviceInfo), (deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetAllRemoteDevInfo, LnnGetAllRemoteDevInfo, int32_t,
    (NodeInfo **info, int32_t *nums), (info, nums), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSaveRemoteDeviceInfo, LnnSaveRemoteDeviceInfo, int32_t,
    (const NodeInfo *deviceInfo), (deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnUpdateRemoteDeviceInfo, LnnUpdateRemoteDeviceInfo, int32_t,
    (const NodeInfo *deviceInfo), (deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRetrieveDeviceInfo, LnnRetrieveDeviceInfo, int32_t,
    (const char *udid, NodeInfo *deviceInfo), (udid, deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRetrieveDeviceInfoByNetworkId, LnnRetrieveDeviceInfoByNetworkId, int32_t,
    (const char *networkId, NodeInfo *info), (networkId, info), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDeleteDeviceInfo, LnnDeleteDeviceInfo, void, (const char *udid), (udid), );
LNN_ENHANCE_FUNC(clearDeviceInfo, ClearDeviceInfo, void, (void), (), );
LNN_ENHANCE_FUNC(lnnGetUdidByBrMac, LnnGetUdidByBrMac, int32_t,
    (const char *brMac, char *udid, uint32_t udidLen), (brMac, udid, udidLen), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetLocalCacheNodeInfo, LnnGetLocalCacheNodeInfo, int32_t,
    (NodeInfo *info), (info), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnLoadLocalDeviceAccountIdInfo, LnnLoadLocalDeviceAccountIdInfo, int32_t,
    (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetAccountIdFromLocalCache, LnnGetAccountIdFromLocalCache, int32_t,
    (int64_t *buf), (buf), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnPackCloudSyncDeviceInfo, LnnPackCloudSyncDeviceInfo, int32_t,
    (cJSON *json, const NodeInfo *cloudSyncInfo), (json, cloudSyncInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnUnPackCloudSyncDeviceInfo, LnnUnPackCloudSyncDeviceInfo, int32_t,
    (cJSON *json, NodeInfo *cloudSyncInfo), (json, cloudSyncInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnUpdateAuthExchangeUdid, LnnUpdateAuthExchangeUdid, void, (void), (), );
LNN_ENHANCE_FUNC(lnnClearAuthExchangeUdid, LnnClearAuthExchangeUdid, void, (const char *networkId), (networkId), );
LNN_ENHANCE_FUNC(lnnInitFastOffline, LnnInitFastOffline, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeviceCloudConvergenceInit, LnnDeviceCloudConvergenceInit, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitFastOffline, LnnDeinitFastOffline, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnBleFastOfflineOnceBegin, LnnBleFastOfflineOnceBegin, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnIpAddrChangeEventHandler, LnnIpAddrChangeEventHandler, void, (void), (), );
LNN_ENHANCE_FUNC(ehLoginEventHandler, EhLoginEventHandler, void, (void), (), );
LNN_ENHANCE_FUNC(lnnInitPtk, LnnInitPtk, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitPtk, LnnDeinitPtk, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetLocalDefaultPtkByUuid, LnnGetLocalDefaultPtkByUuid, int32_t,
    (const char *uuid, char *localPtk, uint32_t len), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetRemoteDefaultPtkByUuid, LnnGetRemoteDefaultPtkByUuid, int32_t,
    (const char *uuid, char *remotePtk, uint32_t len), (), );
LNN_ENHANCE_FUNC(lnnLoadPtkInfo, LnnLoadPtkInfo, void, (void), (), );
LNN_ENHANCE_FUNC(lnnSyncPtk, LnnSyncPtk, int32_t, (const char *networkId), (networkId), SOFTBUS_OK);
LNN_ENHANCE_FUNC_MANUAL(updateLocalPtkIfValid, UpdateLocalPtkIfValid, int32_t, (char *uuid), (), );
LNN_ENHANCE_FUNC(lnnGenerateLocalPtk, LnnGenerateLocalPtk, int32_t,
    (char *udid, char *uuid), (udid, uuid), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnGetMetaPtk, LnnGetMetaPtk, int32_t,
    (uint32_t connId, char *metaPtk, uint32_t len), (connId, metaPtk, len), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnGetLocalPtkByUuid, LnnGetLocalPtkByUuid, int32_t,
    (const char *uuid, char *localPtk, uint32_t len), (uuid, localPtk, len), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnSyncTrustedRelationShip, LnnSyncTrustedRelationShip, int32_t,
    (const char *pkgName, const char *msg, uint32_t msgLen), (pkgName, msg, msgLen), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnProcessPushMsg, LnnProcessPushMsg, int32_t,
    (const uint8_t *data, uint32_t len), (data, len), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnUpdateLastAccLoginTimestampByUdid, LnnUpdateLastAccLoginTimestampByUdid, int32_t,
    (uint64_t timestamp, const char *udid), (timestamp, udid), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRetrieveDeviceInfoByUdid, LnnRetrieveDeviceInfoByUdid, int32_t,
    (const char *udid, NodeInfo *deviceInfo), (udid, deviceInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSyncBleOfflineMsg, LnnSyncBleOfflineMsg, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnInitBroadcastLinkKey, LnnInitBroadcastLinkKey, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDeinitBroadcastLinkKey, LnnDeinitBroadcastLinkKey, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(isNeedSyncBroadcastLinkKey, IsNeedSyncBroadcastLinkKey, bool, (const char *networkId), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnSyncBroadcastLinkKey, LnnSyncBroadcastLinkKey, int32_t, (const char *networkId), (), );
LNN_ENHANCE_FUNC(isDeviceHasRiskFactor, IsDeviceHasRiskFactor, bool, (void), (), false);
LNN_ENHANCE_FUNC(lnnDeinitLocalUserInfo, LnnDeinitLocalUserInfo, void, (void), (), );
LNN_ENHANCE_FUNC(lnnPackCloudSyncUserInfo, LnnPackCloudSyncUserInfo, int32_t,
    (cJSON *json, const UserInfo *userInfo), (json, userInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnUnPackCloudSyncUserInfo, LnnUnPackCloudSyncUserInfo, int32_t,
    (cJSON *json, UserInfo *userInfo), (json, userInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnCheckUserExistsByAccountId, LnnCheckUserExistsByAccountId, bool,
    (int64_t accountId), (accountId), false);
LNN_ENHANCE_FUNC(lnnSaveLocalUserInfo, LnnSaveLocalUserInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnLoadLocalUserInfo, LnnLoadLocalUserInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSaveRemoteUserInfo, LnnSaveRemoteUserInfo, int32_t,
    (const char *udid, const UserInfo *userInfo), (udid, userInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnLoadRemoteUserInfo, LnnLoadRemoteUserInfo, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnGetAllDevicesUdid, LnnGetAllDevicesUdid, int32_t,
    (bool isCloud, char (**udidList)[UDID_BUF_LEN], uint32_t *count),
    (isCloud, udidList, count), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRegisterPushListener, LnnRegisterPushListener, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSaveDeviceData, LnnSaveDeviceData, int32_t,
    (const char *data, LnnDataType dataType), (data, dataType), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnAsyncSaveDeviceData, LnnAsyncSaveDeviceData, int32_t,
    (const char *data, LnnDataType dataType), (data, dataType), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnRetrieveDeviceData, LnnRetrieveDeviceData, int32_t,
    (LnnDataType dataType, char **data, uint32_t *dataLen), (dataType, data, dataLen), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC_MANUAL(lnnUpdateDeviceData, LnnUpdateDeviceData, int32_t,
    (const char *data, LnnDataType dataType), (), );
LNN_ENHANCE_FUNC(getConcurrencyLaneReqIdByConnReqId, GetConcurrencyLaneReqIdByConnReqId, int32_t,
    (uint32_t connReqId, uint32_t *laneReqId), (connReqId, laneReqId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(haveConcurrencyPreLinkReqIdByReuseConnReqId, HaveConcurrencyPreLinkReqIdByReuseConnReqId, bool,
    (uint32_t connReqId, bool isCheckPreLink), (connReqId, isCheckPreLink), false);
LNN_ENHANCE_FUNC(haveConcurrencyPreLinkNodeByLaneReqId, HaveConcurrencyPreLinkNodeByLaneReqId, bool,
    (uint32_t laneReqId, bool isCheckPreLink), (laneReqId, isCheckPreLink), false);
LNN_ENHANCE_FUNC(getConcurrencyLaneReqIdByActionId, GetConcurrencyLaneReqIdByActionId, int32_t,
    (uint32_t actionId, uint32_t *laneReqId), (actionId, laneReqId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnFreePreLink, LnnFreePreLink, void, (void *para), (para), );
LNN_ENHANCE_FUNC(updateConcurrencyReuseLaneReqIdByActionId, UpdateConcurrencyReuseLaneReqIdByActionId, int32_t,
    (uint32_t actionId, uint32_t reuseLaneReqId, uint32_t connReqId),
    (actionId, reuseLaneReqId, connReqId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(updateConcurrencyReuseLaneReqIdByUdid, UpdateConcurrencyReuseLaneReqIdByUdid, int32_t,
    (const char *udidHash, uint32_t udidHashLen, uint32_t reuseLaneReqId, uint32_t connReqId),
    (udidHash, udidHashLen, reuseLaneReqId, connReqId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnPackCloudSyncAckSeq, LnnPackCloudSyncAckSeq, int32_t,
    (cJSON *json, char *peerudid), (json, peerudid), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnClearPtkList, LnnClearPtkList, void, (void), (), );
LNN_ENHANCE_FUNC(generateNewLocalCipherKey, GenerateNewLocalCipherKey, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(initActionBleConcurrency, InitActionBleConcurrency, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(initActionStateAdapter, InitActionStateAdapter, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnSendAgentData, LnnSendAgentData, int32_t,
    (const char *udid, const char *data, uint32_t length, LnnEventExtra *extra, bool isAckMsg),
    (udid, data, length, extra, isAckMsg), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(farfieldParseModuleType, LnnFarFieldParseModuleType, bool,
    (const uint8_t *data, uint32_t dataLen, uint32_t *moduleType), (data, dataLen, moduleType), false);
LNN_ENHANCE_FUNC(postLnnCloudEvent, PostLnnCloudEvent, int32_t,
    (LnnCloudMsgType event, LnnCloudHandler handler, const void *obj, uint32_t size, uint64_t delayMs),
    (event, handler, obj, size, delayMs), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(removeLnnCloudEvent, RemoveLnnCloudEvent, int32_t,
    (LnnCloudMsgType event, LnnCloudRemoveCompareFunc func, void *param), (event, func, param), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnDeleteDeviceData, LnnDeleteDeviceData, int32_t,
    (LnnDataType dataType), (dataType), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnLinkFinderInit, LnnLinkFinderInit, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC_MANUAL(lnnUpdateLinkFinderInfo, LnnUpdateLinkFinderInfo, int32_t, (void), (), );
LNN_ENHANCE_FUNC(lnnRemoveLinkFinderInfo, LnnRemoveLinkFinderInfo, int32_t,
    (const char *networkId), (networkId), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnInsertLinkFinderInfo, LnnInsertLinkFinderInfo, int32_t,
    (const char *networkId), (networkId), SOFTBUS_OK);
LNN_ENHANCE_FUNC(registerOOBEMonitor, RegisterOOBEMonitor, void, (void *para), (para), );
LNN_ENHANCE_FUNC(lnnInitOOBEStateMonitorImpl, LnnInitOOBEStateMonitorImpl, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnGetOOBEState, LnnGetOOBEState, int32_t, (SoftBusOOBEState *state), (state), );
LNN_ENHANCE_FUNC(authFindDeviceKey, AuthFindDeviceKey, int32_t,
    (const char *udidHash, int32_t keyType, AuthDeviceKeyInfo *deviceKey),
    (udidHash, keyType, deviceKey), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authRemoveDeviceKeyByUdid, AuthRemoveDeviceKeyByUdid, void, (const char *udidOrHash), (udidOrHash), );
LNN_ENHANCE_FUNC(authLoadDeviceKey, AuthLoadDeviceKey, void, (void), (), );
LNN_ENHANCE_FUNC(authFindLatestNormalizeKey, AuthFindLatestNormalizeKey, int32_t,
    (const char *udidHash, AuthDeviceKeyInfo *deviceKey, bool clearOldKey),
    (udidHash, deviceKey, clearOldKey), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authFindNormalizeKeyByServerSide, AuthFindNormalizeKeyByServerSide, int32_t,
    (const char *udidHash, bool isServer, AuthDeviceKeyInfo *deviceKey),
    (udidHash, isServer, deviceKey), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authUpdateCreateTime, AuthUpdateCreateTime, void,
    (const char *udidHash, int32_t keyType, bool isServer), (udidHash, keyType, isServer), );
LNN_ENHANCE_FUNC(isSupportUDIDAbatement, IsSupportUDIDAbatement, bool, (void), (), false);
LNN_ENHANCE_FUNC(authMetaGetConnIdByInfo, AuthMetaGetConnIdByInfo, int32_t,
    (const AuthConnInfo *connInfo, uint32_t *connectionId), (connInfo, connectionId), SOFTBUS_OK);
LNN_ENHANCE_FUNC(freeSoftbusChain, FreeSoftbusChain, void, (SoftbusCertChain *softbusCertChain), (softbusCertChain), );
LNN_ENHANCE_FUNC(initSoftbusChain, InitSoftbusChain, int32_t,
    (SoftbusCertChain *softbusCertChain), (softbusCertChain), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaOpenConn, AuthMetaOpenConn, int32_t,
    (const AuthConnInfo *info, uint32_t requestId, const AuthConnCallback *callback),
    (info, requestId, callback), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaPostTransData, AuthMetaPostTransData, int32_t,
    (int64_t authId, const AuthTransData *dataInfo), (authId, dataInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaCloseConn, AuthMetaCloseConn, void, (int64_t authId), (authId), );
LNN_ENHANCE_FUNC(authMetaGetPreferConnInfo, AuthMetaGetPreferConnInfo, int32_t,
    (const char *networkId, AuthConnInfo *connInfo), (networkId, connInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetIdByConnInfo, AuthMetaGetIdByConnInfo, int64_t,
    (const AuthConnInfo *connInfo, bool isServer), (connInfo, isServer), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetIdByUuid, AuthMetaGetIdByUuid, int64_t,
    (const char *uuid, AuthLinkType type, bool isServer), (uuid, type, isServer), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetIdByIp, AuthMetaGetIdByIp, int64_t, (const char *ip), (ip), AUTH_INVALID_ID);
LNN_ENHANCE_FUNC(authMetaEncrypt, AuthMetaEncrypt, int32_t,
    (int64_t authId, const uint8_t *inData, uint32_t inLen, uint8_t *outData, uint32_t *outLen),
    (authId, inData, inLen, outData, outLen), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaDecrypt, AuthMetaDecrypt, int32_t,
    (int64_t authId, const uint8_t *inData, uint32_t inLen, uint8_t *outData, uint32_t *outLen),
    (authId, inData, inLen, outData, outLen), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaSetP2pMac, AuthMetaSetP2pMac, int32_t,
    (int64_t authId, const char *p2pMac), (authId, p2pMac), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetConnInfo, AuthMetaGetConnInfo, int32_t,
    (int64_t authId, AuthConnInfo *connInfo), (authId, connInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetDeviceUuid, AuthMetaGetDeviceUuid, int32_t,
    (int64_t authId, char *uuid, uint16_t size), (authId, uuid, size), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetServerSide, AuthMetaGetServerSide, int32_t,
    (int64_t authId, bool *isServer), (authId, isServer), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaCheckMetaExist, AuthMetaCheckMetaExist, void,
    (const AuthConnInfo *connInfo, bool *isExist), (connInfo, isExist), );
LNN_ENHANCE_FUNC(authMetaDeinit, AuthMetaDeinit, void, (void), (), );
LNN_ENHANCE_FUNC(delAuthMetaManagerByPid, DelAuthMetaManagerByPid, void,
    (const char *pkgName, int32_t pid), (pkgName, pid), );
LNN_ENHANCE_FUNC(authInsertDeviceKey, AuthInsertDeviceKey, int32_t,
    (const NodeInfo *deviceInfo, const AuthDeviceKeyInfo *deviceKey, AuthLinkType type),
    (deviceInfo, deviceKey, type), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authUpdateKeyIndex, AuthUpdateKeyIndex, void,
    (const char *udidHash, int32_t keyType, int64_t index, bool isServer), (udidHash, keyType, index, isServer), );
LNN_ENHANCE_FUNC(authMetaGetPidByAuthId, AuthMetaGetPidByAuthId, int32_t,
    (int64_t authId, int32_t *pid), (authId, pid), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaOpenConnWithOtherOsType, AuthMetaOpenConnWithOtherOsType, int32_t,
    (const AuthConnInfo *info, const char *networkId, uint32_t requestId, const AuthConnCallback *callback),
    (info, networkId, requestId, callback), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(calcHKDF, CalcHKDF, bool,
    (const uint8_t *ikm, uint32_t ikmLen, uint8_t *out, uint32_t outLen), (ikm, ikmLen, out, outLen), false);
LNN_ENHANCE_FUNC(customizedSecurityProtocolInit, CustomizedSecurityProtocolInit, int32_t,
    (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(customizedSecurityProtocolDeinit, CustomizedSecurityProtocolDeinit, void, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnInitUsbChannelManager, LnnInitUsbChannelManager, int32_t, (void), (), );
LNN_ENHANCE_FUNC_MANUAL(lnnDeinitUsbChannelManager, LnnDeinitUsbChannelManager, void, (void), (), );
LNN_ENHANCE_FUNC(checkNeedCloudSyncOffline, CheckNeedCloudSyncOffline, void, (DiscoveryType type), (type), );
LNN_ENHANCE_FUNC(lnnGetLocalChannelInfo, LnnGetLocalChannelInfo, int32_t,
    (VapChannelInfo *channelInfo), (channelInfo), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnSetLocalChannelInfo, LnnSetLocalChannelInfo, int32_t,
    (LnnVapType type, int32_t channelId), (type, channelId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnVirtualLinkInit, LnnVirtualLinkInit, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnVirtualLinkDeinit, LnnVirtualLinkDeinit, void, (void), (), );
LNN_ENHANCE_FUNC(dcTriggerVirtualLink, DcTriggerVirtualLink, int32_t,
    (const char *peerNetworkId), (peerNetworkId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(lnnInitDecisionCenterV2, LnnInitDecisionCenterV2, int32_t, (void), (), SOFTBUS_OK);
LNN_ENHANCE_FUNC(lnnDeinitDecisionCenterV2, LnnDeinitDecisionCenterV2, void, (void), (), );
LNN_ENHANCE_FUNC(sdMgrDeathCallback, SdMgrDeathCallback, void, (const char *pkgName), (pkgName), );
LNN_ENHANCE_FUNC(authMetaGetIpByMetaNodeId, AuthMetaGetIpByMetaNodeId, int32_t,
    (const char *metaNodeId, char *ip, int32_t len), (metaNodeId, ip, len), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetLocalIpByMetaNodeId, AuthMetaGetLocalIpByMetaNodeId, int32_t,
    (const char *metaNodeId, char *localIp, int32_t len), (metaNodeId, localIp, len), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(authMetaGetConnectionTypeByMetaNodeId, AuthMetaGetConnectionTypeByMetaNodeId, int32_t,
    (const char *metaNodeId, NetworkConnectionType *connectionType),
    (metaNodeId, connectionType), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionBuildAdvData, PerceptionBuildAdvData, int32_t,
    (const PerceptionType *type, const PerceptionAdvParam *params, uint32_t paramCnt, BroadcastPacket *packet),
    (type, params, paramCnt, packet), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionBuildScanFilter, PerceptionBuildScanFilter, int32_t,
    (BcScanFilter **filter, uint8_t *filterNum), (filter, filterNum), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionGetDeviceInfoList, PerceptionGetDeviceInfoList, int32_t,
    (PerceptionType type, PerceptionDeviceInfo **list, uint32_t *count), (type, list, count), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionSyncState, PerceptionSyncState, int32_t,
    (PerceptionState state), (state), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionSyncCycle, PerceptionSyncCycle, int32_t,
    (PerceptionType type, uint32_t cycle), (type, cycle), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionEnhanceInit, PerceptionEnhanceInit, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(perceptionEnhanceDeinit, PerceptionEnhanceDeinit, void, (void), (), );
LNN_ENHANCE_FUNC(dcWifiDirectExclusiveCancelByDeviceId, DcWifiDirectExclusiveCancelByDeviceId, int32_t,
    (const char *deviceId), (deviceId), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(dcWifiDirectExclusiveClearByPid, DcWifiDirectExclusiveClearByPid, void, (int32_t pid), (pid), );
LNN_ENHANCE_FUNC(dcWifiDirectExclusiveCancelBySessionName, DcWifiDirectExclusiveCancelBySessionName, int32_t,
    (const char *sessionName), (sessionName), SOFTBUS_NOT_IMPLEMENT);
LNN_ENHANCE_FUNC(isNeedSpecifiedMainScreen, IsNeedSpecifiedMainScreen, bool,
    (const char *bundleName), (bundleName), false);
LNN_ENHANCE_FUNC(lnnMarkLocalDeviceInfoReady, LnnMarkLocalDeviceInfoReady, void, (void), (),);
LNN_ENHANCE_FUNC(actionListenDeathCallback, ActionListenDeathCallback, void,
    (const char *pkgName, int32_t pid), (pkgName, pid), );
LNN_ENHANCE_FUNC(
    isServiceIdPreLinkByActionId, IsServiceIdPreLinkByActionId, bool, (uint32_t actionId), (actionId), false);
LNN_ENHANCE_FUNC(lnnSyncDeviceTrustInfo, LnnSyncDeviceTrustInfo, void,
    (const char *udid, uint32_t action), (udid, action),);

#endif /* G_ENHANCE_LNN_FUNC_TABLE_H */
