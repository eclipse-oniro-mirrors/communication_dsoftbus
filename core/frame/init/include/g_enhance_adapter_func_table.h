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
 * adapter enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append
 * the missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in AdapterEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * ADAPTER_ENHANCE_FUNC rows get a generated wrapper in g_enhance_adapter_func.c;
 * ADAPTER_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_adapter_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of AdapterEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_ADAPTER_FUNC_TABLE_H
#define G_ENHANCE_ADAPTER_FUNC_TABLE_H

ADAPTER_ENHANCE_FUNC(softBusRegRangeCb, SoftBusRegRangeCb, int32_t,
    (SoftBusRangeModule module, const SoftBusRangeCallback *callback), (module, callback), SOFTBUS_NOT_IMPLEMENT);
ADAPTER_ENHANCE_FUNC(softBusUnregRangeCb, SoftBusUnregRangeCb, void, (SoftBusRangeModule module), (module), );
ADAPTER_ENHANCE_FUNC(softBusBleRange, SoftBusBleRange, int,
    (SoftBusRangeParam *param, int32_t *range), (param, range), SoftBusBleRange(param, range));
ADAPTER_ENHANCE_FUNC_MANUAL(softBusGetBlePower, SoftBusGetBlePower, int,
    (int8_t *power), (power), SoftBusGetBlePower(power));
ADAPTER_ENHANCE_FUNC(softBusAddSleStateListener, SoftBusAddSleStateListener, int32_t,
    (const SoftBusSleStateListener *listener, int32_t *listenerId), (listener, listenerId), SOFTBUS_OK);
ADAPTER_ENHANCE_FUNC(isSleEnabled, IsSleEnabled, bool, (void), (), false);
ADAPTER_ENHANCE_FUNC(softBusRemoveSleStateListener, SoftBusRemoveSleStateListener, void,
    (int listenerId), (listenerId), );
ADAPTER_ENHANCE_FUNC(getSleRangeCapacity, GetSleRangeCapacity, int32_t, (void), (), SOFTBUS_OK);
ADAPTER_ENHANCE_FUNC(getLocalSleAddr, GetLocalSleAddr, int32_t,
    (char *sleAddr, uint32_t sleAddrLen), (sleAddr, sleAddrLen), SOFTBUS_OK);
ADAPTER_ENHANCE_FUNC(softbusBleAdapterInit, SoftbusBleAdapterInit, void, (void), (), SoftbusBleAdapterInit());
ADAPTER_ENHANCE_FUNC(softbusBleAdapterDeInit, SoftbusBleAdapterDeInit, void, (void), (), SoftbusBleAdapterDeInit());
ADAPTER_ENHANCE_FUNC(registerRadarCbForOpenSrc, RegisterRadarCbForOpenSrc, void, (void *callback), (callback), );
ADAPTER_ENHANCE_FUNC(softbusSleAdapterInit, SoftbusSleAdapterInit, void, (void), (), );
ADAPTER_ENHANCE_FUNC(softbusSleAdapterDeInit, SoftbusSleAdapterDeInit, void, (void), (), );
ADAPTER_ENHANCE_FUNC(softbusMcuTimerInit, SoftbusMcuTimerInit, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
ADAPTER_ENHANCE_FUNC(softbusMcuTimerDeinit, SoftbusMcuTimerDeinit, void, (void), (), );
ADAPTER_ENHANCE_FUNC(antiSleepHoldRunningLock, AntiSleepHoldRunningLock, void, (int32_t timeOutMs), (timeOutMs), );
ADAPTER_ENHANCE_FUNC(antiSleepUnHoldRunningLock, AntiSleepUnHoldRunningLock, void, (void), (), );

#endif /* G_ENHANCE_ADAPTER_FUNC_TABLE_H */
