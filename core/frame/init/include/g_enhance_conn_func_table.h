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
 * conn enhance interface table (X-macro, single source of truth).
 * Included multiple times with different macro definitions; every expansion
 * site #undefs the guard below right after including this file so the next
 * expansion sees the full table again. Row format (expansion sites append the
 * missing semicolons/braces):
 *   (member, sym, ret, params, args, fb)
 *   member  member name in ConnEnhanceFuncList
 *   sym     symbol dlsym'ed from the closed-source plugin; also names the
 *           typedef (<sym>Func) and the generated wrapper (<sym>Packed)
 *   ret     return type
 *   params  parameter list of the typedef and the wrapper
 *   args    argument list forwarded to the registered implementation
 *   fb      fallback expression returned when the symbol is not registered
 *           (empty for void)
 * CONN_ENHANCE_FUNC rows get a generated wrapper in g_enhance_conn_func.c;
 * CONN_ENHANCE_FUNC_MANUAL rows generate only the typedef, the struct member
 * and the dlsym entry -- their wrapper, when present, is hand-written in
 * g_enhance_conn_func.c (special fallback logic or non-conventional name).
 * Row order must match the member order of ConnEnhanceFuncList (the struct
 * layout is shared across TUs); append new rows only at the end.
 */
#ifndef G_ENHANCE_CONN_FUNC_TABLE_H
#define G_ENHANCE_CONN_FUNC_TABLE_H

CONN_ENHANCE_FUNC(connCocClientConnect, ConnCocClientConnect, int32_t, (ConnBleConnection *connection),
    (connection), SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocClientDisconnect, ConnCocClientDisconnect, int32_t,
    (ConnBleConnection *connection, bool ignore1, bool ignore2), (connection, ignore1, ignore2),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocClientSend, ConnCocClientSend, int32_t,
    (ConnBleConnection *connection, const uint8_t *data, uint32_t dataLen, int32_t module),
    (connection, data, dataLen, module), SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocClientUpdatePriority, ConnCocClientUpdatePriority, int32_t,
    (ConnBleConnection *connection, ConnectBlePriority priority), (connection, priority),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocServerStartService, ConnCocServerStartService, int32_t, (void), (),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocServerStopService, ConnCocServerStopService, int32_t, (void), (),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocServerSend, ConnCocServerSend, int32_t,
    (ConnBleConnection *connection, const uint8_t *data, uint32_t dataLen, int32_t module),
    (connection, data, dataLen, module), SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocServerDisconnect, ConnCocServerDisconnect, int32_t,
    (ConnBleConnection *connection), (connection), SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocServerConnect, ConnCocServerConnect, int32_t, (ConnBleConnection *connection),
    (connection), SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocInitClientModule, ConnCocInitClientModule, int32_t,
    (SoftBusLooper *looper, const ConnBleClientEventListener *cListener), (looper, cListener),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connCocInitServerModule, ConnCocInitServerModule, int32_t,
    (SoftBusLooper *looper, const ConnBleServerEventListener *sListener), (looper, sListener),
    SOFTBUS_FUNC_NOT_REGISTER);
CONN_ENHANCE_FUNC(connBleDirectConnectDevice, ConnBleDirectConnectDevice, int32_t,
    (const ConnectOption *option, uint32_t reqId, const ConnectResult* result),
    (option, reqId, result), SOFTBUS_NOT_IMPLEMENT);
CONN_ENHANCE_FUNC(connBleDirectIsEnable, ConnBleDirectIsEnable, bool, (BleProtocolType protocol), (protocol), false);
CONN_ENHANCE_FUNC(connExtInit, ConnExtInit, int32_t, (void), (), SOFTBUS_OK);
CONN_ENHANCE_FUNC(connDirectConnectDevice, ConnDirectConnectDevice, int32_t,
    (const ConnectOption *option, uint32_t reqId, const ConnectResult* result),
    (option, reqId, result), SOFTBUS_NOT_IMPLEMENT);
CONN_ENHANCE_FUNC(connCoapStopServerListen, ConnCoapStopServerListen, void, (void), (), );
CONN_ENHANCE_FUNC(connCoapStartServerListen, ConnCoapStartServerListen, int32_t, (void), (), SOFTBUS_FUNC_NOT_SUPPORT);
CONN_ENHANCE_FUNC(softbusBleConflictRegisterListener, SoftbusBleConflictRegisterListener, void,
    (SoftBusBleConflictListener *listener), (listener), );
CONN_ENHANCE_FUNC(softbusBleConflictNotifyDateReceive, SoftbusBleConflictNotifyDateReceive, void,
    (int32_t underlayerHandle, const uint8_t *data, uint32_t dataLen), (underlayerHandle, data, dataLen), );
CONN_ENHANCE_FUNC(softbusBleConflictNotifyDisconnect, SoftbusBleConflictNotifyDisconnect, void,
    (const char *addr, const char *udid), (addr, udid), );
CONN_ENHANCE_FUNC(softbusBleConflictNotifyConnectResult, SoftbusBleConflictNotifyConnectResult, void,
    (uint32_t requestId, int32_t underlayerHandle, bool status), (requestId, underlayerHandle, status), );
CONN_ENHANCE_FUNC(connPagingConnectInit, ConnPagingConnectInit, int32_t, (void), (), SOFTBUS_NOT_IMPLEMENT);
CONN_ENHANCE_FUNC(connSleInit, ConnSleInit, ConnectFuncInterface *,
    (const ConnectCallback *callback), (callback), NULL);

#endif /* G_ENHANCE_CONN_FUNC_TABLE_H */
