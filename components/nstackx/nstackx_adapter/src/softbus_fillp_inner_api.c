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

#include "softbus_fillp_inner_api.h"

#ifdef __cplusplus
extern "C" {
#endif

FILLP_INT SoftBusFtInit(void)
{
    return FtInit();
}

void SoftBusFtDestroy(void)
{
    FtDestroy();
}

void SoftBusFtDestroyNonblock(void)
{
    FtDestroyNonblock();
}

FILLP_INT SoftBusFtApiRegEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc)
{
    return FtApiRegEventCallbackFunc(fd, evtCbkFunc);
}

FILLP_INT SoftBusFtApiUnregEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc)
{
    return FtApiUnregEventCallbackFunc(fd, evtCbkFunc);
}

FILLP_INT SoftBusFtSocket(IN FILLP_INT domain, IN FILLP_INT type, IN FILLP_INT protocol)
{
    return FtSocket(domain, type, protocol);
}

FILLP_INT SoftBusFtAccept(FILLP_INT fd, struct sockaddr *addr, socklen_t *addrLen)
{
    return FtAccept(fd, addr, addrLen);
}

FILLP_INT SoftBusFtBind(FILLP_INT fd, FILLP_CONST struct sockaddr *name, FILLP_UINT32 nameLen)
{
    return FtBind(fd, name, nameLen);
}

FILLP_INT SoftBusFtConnect(FILLP_INT fd, FILLP_CONST FILLP_SOCKADDR *name, socklen_t nameLen)
{
    return FtConnect(fd, name, nameLen);
}

FILLP_INT SoftBusFtListen(FILLP_INT fd, FILLP_INT backLog)
{
    return FtListen(fd, backLog);
}

FILLP_INT SoftBusFtRecv(FILLP_INT fd, void *mem, size_t len, FILLP_INT flag)
{
    return FtRecv(fd, mem, len, flag);
}

FILLP_INT SoftBusFtSend(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag)
{
    return FtSend(fd, data, size, flag);
}

FILLP_INT SoftBusFtSendFrame(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag,
    FILLP_CONST struct FrameInfo *frame)
{
    return FtSendFrame(fd, data, size, flag, frame);
}

FILLP_INT SoftBusFtSendFrameExt(FILLP_INT fd, FILLP_CONST void *data, size_t size, FILLP_INT flag,
    FILLP_CONST struct FtFrameInfoExt *frame)
{
    return FtSendFrameExt(fd, data, size, flag, frame);
}

FILLP_INT SoftBusFtShutDown(FILLP_INT fd, FILLP_INT how)
{
    return FtShutDown(fd, how);
}

FILLP_INT SoftBusFtClose(FILLP_INT fd)
{
    return FtClose(fd);
}

FILLP_INT SoftBusFtEpollCreate(void)
{
    return FtEpollCreate();
}

FILLP_INT SoftBusFtEpollCreateLinux(FILLP_INT epNum)
{
    return FtEpollCreateLinux(epNum);
}

FILLP_INT SoftBusFtEpollCtl(FILLP_INT epFd, FILLP_INT op, FILLP_INT fd, FILLP_CONST struct SpungeEpollEvent *event)
{
    return FtEpollCtl(epFd, op, fd, event);
}

FILLP_INT SoftBusFtEpollWait(FILLP_INT epFd, struct SpungeEpollEvent *events, FILLP_INT maxEvents, FILLP_INT timeout)
{
    return FtEpollWait(epFd, events, maxEvents, timeout);
}

FILLP_INT SoftBusFtFcntl(FILLP_INT fd, FILLP_INT cmd, FILLP_INT val)
{
    return FtFcntl(fd, cmd, val);
}

FILLP_INT SoftBusFtIoctl(FILLP_INT fd, FILLP_ULONG cmd, FILLP_CONST FILLP_INT *val)
{
    return FtIoctl(fd, cmd, val);
}

FILLP_INT SoftBusFtIoctlSocket(FILLP_INT fd, FILLP_SLONG cmd, FILLP_CONST FILLP_INT *val)
{
    return FtIoctlSocket(fd, cmd, val);
}

FILLP_INT SoftBusFtConfigSet(IN FILLP_UINT32 name, IN FILLP_CONST void *value,
    IN FILLP_CONST void *param)
{
    return FtConfigSet(name, value, param);
}

FILLP_INT SoftBusFtConfigGet(IN FILLP_UINT32 name, IO void *value, IN FILLP_CONST void *param)
{
    return FtConfigGet(name, value, param);
}

FILLP_INT SoftBusFtSetSockOpt(FILLP_INT fd, FILLP_INT level, FILLP_INT optName,
    FILLP_CONST void *optValue, socklen_t optLen)
{
    return FtSetSockOpt(fd, level, optName, optValue, optLen);
}

FILLP_INT SoftBusFtGetSockOpt(FILLP_INT fd, FILLP_INT level, FILLP_INT optName,
    void *optValue, FILLP_INT *optLen)
{
    return FtGetSockOpt(fd, level, optName, optValue, optLen);
}

FILLP_INT SoftBusFtGetSockName(FILLP_INT fd, FILLP_SOCKADDR *name, socklen_t *nameLen)
{
    return FtGetSockName(fd, name, nameLen);
}

FILLP_INT SoftBusFtGetPeerName(FILLP_INT fd, FILLP_SOCKADDR *name, socklen_t *nameLen)
{
    return FtGetPeerName(fd, name, nameLen);
}

FILLP_INT SoftBusFtGetErrno(void)
{
    return FtGetErrno();
}

FILLP_INT SoftBusFillpRegLMCallbackFn(IN FILLP_CONST FillpLmCallbackFunc *lmFuncCallback)
{
    return FillpRegLMCallbackFn(lmFuncCallback);
}

FILLP_INT SoftBusFillpApiRegLibSysFunc(IN FILLP_CONST FillpSysLibCallbackFuncSt *libSysFunc,
    IN FILLP_CONST void *para)
{
    return FillpApiRegLibSysFunc(libSysFunc, para);
}

void SoftBusFillpDebugControl(IN FILLP_UINT8 command, IN FILLP_CONST void *content)
{
    FillpDebugControl(command, content);
}

FILLP_INT SoftBusFillpApiSetDebugLogLevel(IN FILLP_UINT8 logLevel)
{
    return FillpApiSetDebugLogLevel(logLevel);
}

FILLP_INT SoftBusFtFillpStatsGet(IN FILLP_INT fd, OUT struct FillpStatisticsPcb *outStats)
{
    return FtFillpStatsGet(fd, outStats);
}

FILLP_INT SoftBusFtFillpStatShow(IN FILLP_UINT32 fillpStatsType, IN FILLP_INT fd)
{
    return FtFillpStatShow(fillpStatsType, fd);
}

FILLP_INT SoftBusFtGetRtt(FILLP_INT fd)
{
    return FtGetRtt(fd);
}

FILLP_INT SoftBusFtGetStackTime(FILLP_INT instInx)
{
    return FtGetStackTime(instInx);
}

FILLP_CHAR_PTR SoftBusFtGetVersion(void)
{
    return FtGetVersion();
}

FILLP_INT SoftBusFtStartTrace(IN FILLP_UINT8 traceObjType, IN FILLP_INT traceObj, IN FILLP_CONST void *traceHandle)
{
    return FtStartTrace(traceObjType, traceObj, traceHandle);
}

FILLP_INT SoftBusFtStopTrace(IN FILLP_UINT8 traceObjType, IN FILLP_INT traceObj)
{
    return FtStopTrace(traceObjType, traceObj);
}

FILLP_INT SoftBusFtRegTraceCallbackFn(IN FILLP_CONST FillpTraceSend traceFuncCallback)
{
    return FtRegTraceCallbackFn(traceFuncCallback);
}

FILLP_INT SoftBusFtApiRegMainOnlyEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc)
{
    return FtApiRegMainOnlyEventCallbackFunc(fd, evtCbkFunc);
}

FILLP_INT SoftBusFtApiUnregMainOnlyEventCallbackFunc(IN FILLP_INT fd, IN FillpEvtCbkFunc evtCbkFunc)
{
    return FtApiUnregMainOnlyEventCallbackFunc(fd, evtCbkFunc);
}

FILLP_INT SoftBusFtApiEventInfoGet(IN FILLP_INT fd, IO FtEventCbkInfo *info)
{
    return FtApiEventInfoGet(fd, info);
}

FILLP_INT SoftBusFtSetDfxEventCb(void *softObj, FillpDfxEventCb evtCb)
{
    return FtSetDfxEventCb(softObj, evtCb);
}

FILLP_INT SoftBusFtDfxHiDumper(FILLP_UINT32 argc, const FILLP_CHAR **argv, void *softObj, FillpDfxDumpFunc dump)
{
    return FtDfxHiDumper(argc, argv, softObj, dump);
}

#ifdef __cplusplus
}
#endif

