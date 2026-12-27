/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_DFX_H
#define NSTACKX_DFILE_DFX_H
#include <limits.h>
#include "nstackx_dfile.h"
#include "nstackx_list.h"
#include "nstackx_dfile_transfer.h"

#ifdef __cplusplus
extern "C" {
#endif
#ifdef DFILE_ENABLE_HIDUMP

#define DUMP_INFO_MAX 1000
#define DUMP_DECIMAL 10

extern List g_dFileSessionChain;
int32_t DFileDfxDump(uint32_t argc, const char **arg, void *softObj, DFileDumpFunc dump);
int32_t HidumpMessage(char *message, size_t *size, char *opt);
#endif
bool GetDfileDumpFrameSwitch(void);

void AckLossEvent(uint8_t lostAckCnt);
void WaitFileHeaderTimeoutEvent(DFileTransErrorCode errorCode);
void ReceiverIdleTimeoutEvent(uint32_t elapseTime);
void DFileServerCreateEvent(void);
void DFileClientCreateEvent(void);
void DFileSendFileBeginEvent(void);
void PeerShuttedEvent(uint8_t socketIndex);
void TransferCompleteEvent(const double rate);
void AcceptSocketEvent(void);

#ifdef DFILE_ADAPT_MTP
void MtpServerCreateEvent(void);
void MtpClientCreateEvent(void);
void MtpPeerShuttedEvent(void);
#endif
#ifdef __cplusplus
}
#endif
#endif