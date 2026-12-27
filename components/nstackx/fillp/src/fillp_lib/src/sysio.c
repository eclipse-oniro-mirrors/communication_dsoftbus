/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#include "sockets.h"
#include "opt.h"
#include "sysio.h"

#ifdef __cplusplus
extern "C" {
#endif
SysIoSock *SysIoSocketFactory(FILLP_INT domain, FILLP_INT type, FILLP_INT protocol)
{
    return (SysIoSock *)g_udpIo.ops.createSocket(domain, type, protocol);
}

int SysioSelect(FILLP_INT timeoutUs)
{
    return g_udpIo.ops.select(FILLP_NULL_PTR, timeoutUs);
}

int SysioIsSockReadable(void *arg)
{
    return g_udpIo.ops.canSocketRead(arg);
}

FILLP_BOOL SysioGetFdErrorEvent(void *arg)
{
    return g_udpIo.ops.getFdErrorEvent(arg);
}

void SysioHandleFdErrorEvent(void *arg)
{
    g_udpIo.ops.handleFdErrorEvent(arg);
}

#ifdef __cplusplus
}
#endif
