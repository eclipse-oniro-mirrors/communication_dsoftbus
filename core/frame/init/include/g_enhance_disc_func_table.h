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
 * disc enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append the
 * missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in DiscEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * DISC_ENHANCE_FUNC rows get a generated wrapper in g_enhance_disc_func.c;
 * DISC_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_disc_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of DiscEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_DISC_FUNC_TABLE_H
#define G_ENHANCE_DISC_FUNC_TABLE_H

DISC_ENHANCE_FUNC(discTouchBleInit, DiscTouchBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discShareBleInit, DiscShareBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discApproachBleInit, DiscApproachBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discVLinkBleInit, DiscVLinkBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discVLinkBleDeinit, DiscVLinkBleDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discTouchBleDeinit, DiscTouchBleDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discApproachBleDeinit, DiscApproachBleDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discShareBleDeinit, DiscShareBleDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discApproachBleEventInit, DiscApproachBleEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discVLinkBleEventInit, DiscVLinkBleEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discTouchBleEventInit, DiscTouchBleEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discShareNfcEventInit, DiscShareNfcEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discApproachBleEventDeinit, DiscApproachBleEventDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discVLinkBleEventDeinit, DiscVLinkBleEventDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discTouchBleEventDeinit, DiscTouchBleEventDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discShareNfcEventDeinit, DiscShareNfcEventDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discCoapReportNotification, DiscCoapReportNotification, void,
    (const NSTACKX_NotificationConfig *notification), (notification), );

#ifdef DSOFTBUS_FEATURE_DISC_COAP
DISC_ENHANCE_FUNC(discCoapFillServiceData, DiscCoapFillServiceData, int32_t,
    (const PublishOption *option, char *outData, uint32_t outDataLen, uint32_t allCap),
    (option, outData, outDataLen, allCap), DiscCoapFillServiceData(option, outData, outDataLen, allCap));
#endif /* DSOFTBUS_FEATURE_DISC_COAP */

DISC_ENHANCE_FUNC_MANUAL(discCoapAssembleBdata, DiscCoapAssembleBdata, int32_t,
    (const unsigned char *capabilityData, uint32_t dataLen, char *businessData, uint32_t businessDataLen),
    (capabilityData, dataLen, businessData, businessDataLen), );
DISC_ENHANCE_FUNC(discUsbInit, DiscUsbInit, DiscoveryUsbDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_usbDiscInterface);
DISC_ENHANCE_FUNC(discUsbDeinit, DiscUsbDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discOopBleInit, DiscOopBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discOopBleDeinit, DiscOopBleDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discOopBleEventInit, DiscOopBleEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discOopBleEventDeinit, DiscOopBleEventDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discPcCollaborationBleInit, DiscPcCollaborationBleInit, DiscoveryBleDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), &g_virtualBleInterface);
DISC_ENHANCE_FUNC(discPcCollaborationEventInit, DiscPcCollaborationEventInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(pcCollaborationManagerDeinit, PcCollaborationManagerDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(pcCollaborationEventDeinit, DiscPcCollaborationEventDeInit, void, (void), (), );

#if !defined(__G_ENHANCE_DISC_FUNC_PACK_BROADCAST_MGR_VIRTUAL)
DISC_ENHANCE_FUNC(schedulerStartBroadcast, SchedulerStartBroadcast, int32_t,
    (int32_t bcId, BroadcastContentType bcType, const BroadcastParam *bcParam, const BroadcastPacket *bcPacket),
    (bcId, bcType, bcParam, bcPacket), StartBroadcasting(bcId, bcParam, bcPacket));
DISC_ENHANCE_FUNC(schedulerUpdateBroadcast, SchedulerUpdateBroadcast, int32_t,
    (int32_t bcId, const BroadcastParam *bcParam, const BroadcastPacket *bcPacket),
    (bcId, bcParam, bcPacket), UpdateBroadcasting(bcId, bcParam, bcPacket));
DISC_ENHANCE_FUNC(schedulerSetBroadcastData, SchedulerSetBroadcastData, int32_t,
    (int32_t bcId, const BroadcastPacket *bcPacket), (bcId, bcPacket), SetBroadcastingData(bcId, bcPacket));
DISC_ENHANCE_FUNC(schedulerStopBroadcast, SchedulerStopBroadcast, int32_t,
    (int32_t bcId), (bcId), StopBroadcasting(bcId));
DISC_ENHANCE_FUNC(schedulerSetBroadcastParam, SchedulerSetBroadcastParam, int32_t,
    (int32_t bcId, const BroadcastParam *bcParam), (bcId, bcParam), SetBroadcastingParam(bcId, bcParam));
DISC_ENHANCE_FUNC(schedulerInitBroadcast, SchedulerInitBroadcast, int32_t, (void), (), InitBroadcastMgr());
DISC_ENHANCE_FUNC(schedulerDeinitBroadcast, SchedulerDeinitBroadcast, int32_t, (void), (), DeInitBroadcastMgr());
#endif /* __G_ENHANCE_DISC_FUNC_PACK_BROADCAST_MGR_VIRTUAL */

#if !defined(__G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL)
DISC_ENHANCE_FUNC(discCoapProcessDeviceInfo, DiscCoapProcessDeviceInfo, int32_t,
    (const NSTACKX_DeviceInfo *nstackxInfo, DeviceInfo *devInfo, const DiscInnerCallback discCb),
    (nstackxInfo, devInfo, discCb), DiscCoapProcessDeviceInfo(nstackxInfo, devInfo, discCb));
#ifdef DSOFTBUS_FEATURE_DISC_SHARE_COAP
DISC_ENHANCE_FUNC(discCoapUpdateAbility, DiscCoapUpdateAbility, void,
    (uint32_t capability, const char *capabilityData, uint32_t dataLen, bool isPublish, bool isStart),
    (capability, capabilityData, dataLen, isPublish, isStart), );
DISC_ENHANCE_FUNC(discCoapAssembleCapData, DiscCoapAssembleCapData, int32_t,
    (uint32_t capability, const char *capabilityData, uint32_t dataLen, char *outData, uint32_t outLen),
    (capability, capabilityData, dataLen, outData, outLen), DiscCoapAssembleCapData(capability, capabilityData,
    dataLen, outData, outLen));
#endif /* DSOFTBUS_FEATURE_DISC_SHARE_COAP */
DISC_ENHANCE_FUNC(discFillBtype, DiscFillBtype, int32_t,
    (uint32_t capability, uint32_t allCap, NSTACKX_DiscoverySettings *discSet),
    (capability, allCap, discSet), DiscFillBtype(capability, allCap, discSet));
#endif /* __G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL */

DISC_ENHANCE_FUNC(distUpdatePublishParam, DistUpdatePublishParam, int32_t,
    (const char *cust, const char *extCust, bool isStart), (cust, extCust, isStart), SOFTBUS_OK);
DISC_ENHANCE_FUNC(distDiscoveryStartActionPreLink, DistDiscoveryStartActionPreLink, int32_t,
    (int32_t device, int32_t channel), (device, channel), SOFTBUS_OK);
DISC_ENHANCE_FUNC(distDiscoveryStopActionPreLink, DistDiscoveryStopActionPreLink, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(distPublishStopActionPreLink, DistPublishStopActionPreLink, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC_MANUAL(distMgrStartActionReply, DistMgrStartActionReply, int32_t, (DistActionContext *ctx), (), );
DISC_ENHANCE_FUNC(distGetActionParam, DistGetActionParam, void, (DiscActionParam *action), (action), );
DISC_ENHANCE_FUNC(distActionProcessConPacket, DistActionProcessConPacket, bool,
    (DeviceWrapper *wrapperDevice, const uint8_t *key, uint32_t len), (wrapperDevice, key, len), false);
DISC_ENHANCE_FUNC(distActionInit, DistActionInit, int32_t,
    (DiscActionUpdateBleCallback *updateAdvCb, DiscInnerCallback *innerCb), (updateAdvCb, innerCb), SOFTBUS_OK);
DISC_ENHANCE_FUNC(distActionDeinit, DistActionDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(isUnknownDevice, IsUnknownDevice, bool, (const char *bleMacAddr), (bleMacAddr), false);
DISC_ENHANCE_FUNC(discCoapExtInit, DiscCoapExtInit, int32_t, (void), (), SOFTBUS_OK);
DISC_ENHANCE_FUNC(discCoapExtDeinit, DiscCoapExtDeinit, void, (void), (), );
DISC_ENHANCE_FUNC(discShareNfcInit, DiscShareNfcInit, DiscoveryNfcDispatcherInterface *,
    (DiscInnerCallback *discInnerCb), (discInnerCb), NULL);
DISC_ENHANCE_FUNC(discShareNfcDeinit, DiscShareNfcDeinit, void, (void), (), );

#if !defined(__G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL)
DISC_ENHANCE_FUNC(discCoapLinkStatusChanged, DiscCoapLinkStatusChanged, void,
    (LinkStatus status, int32_t ifnameIdx), (status, ifnameIdx),);
DISC_ENHANCE_FUNC(discSdCoapGetCallbacks, DiscSdCoapGetCallbacks, void,
    (NSTACKX_Parameter *param), (param),);
#endif /* __G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL */

#endif /* G_ENHANCE_DISC_FUNC_TABLE_H */
