/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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

#ifndef SOFTBUS_FILLP_INNER_API_H
#define SOFTBUS_FILLP_INNER_API_H

#include "fillpinc.h"

#ifdef __cplusplus
extern "C" {
#endif

FILLP_INT SoftBusFtInit(void);
void SoftBusFtDestroy(void);
void SoftBusFtDestroyNonblock(void);
FILLP_INT SoftBusFtApiRegEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc);
FILLP_INT SoftBusFtApiUnregEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc);
FILLP_INT SoftBusFtSocket(IN FILLP_INT domain, IN FILLP_INT type, IN FILLP_INT protocol);
FILLP_INT SoftBusFtAccept(FILLP_INT fd, struct sockaddr *addr, socklen_t *addrLen);
FILLP_INT SoftBusFtBind(FILLP_INT fd, FILLP_CONST struct sockaddr *name, FILLP_UINT32 nameLen);
FILLP_INT SoftBusFtConnect(FILLP_INT fd, FILLP_CONST FILLP_SOCKADDR *name, socklen_t nameLen);
FILLP_INT SoftBusFtListen(FILLP_INT fd, FILLP_INT backLog);
FILLP_INT SoftBusFtRecv(FILLP_INT fd, void *mem, size_t len, FILLP_INT flag);
FILLP_INT SoftBusFtSend(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag);
FILLP_INT SoftBusFtSendFrame(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag,
    FILLP_CONST struct FrameInfo *frame);
FILLP_INT SoftBusFtSendFrameExt(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag,
    FILLP_CONST struct FtFrameInfoExt *frame);
FILLP_INT SoftBusFtShutDown(FILLP_INT fd, FILLP_INT how);
FILLP_INT SoftBusFtClose(FILLP_INT fd);
FILLP_INT SoftBusFtEpollCreate(void);
FILLP_INT SoftBusFtEpollCreateLinux(FILLP_INT epNum);
FILLP_INT SoftBusFtEpollCtl(FILLP_INT epFd, FILLP_INT op, FILLP_INT fd, FILLP_CONST struct SpungeEpollEvent *event);
FILLP_INT SoftBusFtEpollWait(FILLP_INT epFd, struct SpungeEpollEvent *events, FILLP_INT maxEvents, FILLP_INT timeout);
FILLP_INT SoftBusFtFcntl(FILLP_INT fd, FILLP_INT cmd, FILLP_INT val);
FILLP_INT SoftBusFtIoctl(FILLP_INT fd, FILLP_ULONG cmd, FILLP_CONST FILLP_INT *val);
FILLP_INT SoftBusFtIoctlSocket(FILLP_INT fd, FILLP_SLONG cmd, FILLP_CONST FILLP_INT *val);
FILLP_INT SoftBusFtConfigSet(IN FILLP_UINT32 name, IN FILLP_CONST void *value, IN FILLP_CONST void *param);
FILLP_INT SoftBusFtConfigGet(IN FILLP_UINT32 name, IO void *value, IN FILLP_CONST void *param);
FILLP_INT SoftBusFtSetSockOpt(FILLP_INT fd, FILLP_INT level, FILLP_INT optName,
    FILLP_CONST void *optValue, socklen_t optLen);
FILLP_INT SoftBusFtGetSockOpt(FILLP_INT fd, FILLP_INT level, FILLP_INT optName,
    void *optValue, FILLP_INT *optLen);
FILLP_INT SoftBusFtGetSockName(FILLP_INT fd, FILLP_SOCKADDR *name, socklen_t *nameLen);
FILLP_INT SoftBusFtGetPeerName(FILLP_INT fd, FILLP_SOCKADDR *name, socklen_t *nameLen);
FILLP_INT SoftBusFtGetErrno(void);
FILLP_INT SoftBusFillpRegLMCallbackFn(IN FILLP_CONST FillpLmCallbackFunc *lmFuncCallback);
FILLP_INT SoftBusFillpApiRegLibSysFunc(IN FILLP_CONST FillpSysLibCallbackFuncSt *libSysFunc,
    IN FILLP_CONST void *para);
void SoftBusFillpDebugControl(IN FILLP_UINT8 command, IN FILLP_CONST void *content);
FILLP_INT SoftBusFillpApiSetDebugLogLevel(IN FILLP_UINT8 logLevel);
FILLP_INT SoftBusFtFillpStatsGet(IN FILLP_INT fd, OUT struct FillpStatisticsPcb *outStats);
FILLP_INT SoftBusFtFillpStatShow(IN FILLP_UINT32 fillpStatsType, IN FILLP_INT fd);
FILLP_INT SoftBusFtGetRtt(FILLP_INT fd);
FILLP_INT SoftBusFtGetStackTime(FILLP_INT instInx);
FILLP_CHAR_PTR SoftBusFtGetVersion(void);
FILLP_INT SoftBusFtStartTrace(IN FILLP_UINT8 traceObjType, IN FILLP_INT traceObj, IN FILLP_CONST void *traceHandle);
FILLP_INT SoftBusFtStopTrace(IN FILLP_UINT8 traceObjType, IN FILLP_INT traceObj);
FILLP_INT SoftBusFtRegTraceCallbackFn(IN FILLP_CONST FillpTraceSend traceFuncCallback);
FILLP_INT SoftBusFtApiRegMainOnlyEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc);
FILLP_INT SoftBusFtApiUnregMainOnlyEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc);
FILLP_INT SoftBusFtApiEventInfoGet(IN FILLP_INT fd, IO FtEventCbkInfo *info);
FILLP_INT SoftBusFtSetDfxEventCb(void *softObj, FillpDfxEventCb evtCb);
FILLP_INT SoftBusFtDfxHiDumper(FILLP_UINT32 argc, const FILLP_CHAR **argv, void *softObj, FillpDfxDumpFunc dump);

#ifdef __cplusplus
}
#endif

#endif /* SOFTBUS_FILLP_INNER_API_H */

