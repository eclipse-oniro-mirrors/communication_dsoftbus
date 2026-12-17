/*
 * Copyright (c) 2025~2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_SYS_MTP_H
#define FILLP_SYS_MTP_H

#ifdef FILLP_LINUX
#include <stdio.h>
#include <sys/types.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <string.h>
#include <arpa/inet.h>
#endif

#include "fillp_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IPV4_ADDR_STRLEN 16
#define IPV6_ADDR_STRLEN 40
#define MIP_MAC_LENGTH 6
#define MTP_LISTEN_NUM 5
#define MINTP_CONNECT_TIME (1000 * 1000)
#define MTP_MAX_SEND_LENGTH (512 * 1000)

#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif

void InitMtpManager(struct FillpPcb *pcb);
void InitMtpConnect(struct FtNetconn *conn);
void FillpCloseLocalMtpSocket(struct FillpPcb *pcb);
void FillpCreateMtpClient(struct FillpPcb *pcb, struct sockaddr_in *inAddr);
void FillpCreateMtpServer(struct FillpPcb *pcb, struct sockaddr_in *inAddr);
FILLP_BOOL IsLocalSupportMtp(const struct FillpPcb *pcb);
void CheckClientSupportMtp(struct FtNetconn *conn);
void CheckServerSupportMtp(struct FtNetconn *conn);
void MtpServerAcceptPrepare(struct FillpPcb *pcb);
void CheckMtpCanReadOrWrite(struct SpungeInstance *inst);
FILLP_BOOL CheckMtpSocketReady(FILLP_INT sockIndex);
FILLP_INT FillpMintpSend(FILLP_INT sockIndex, void *data, FILLP_SIZE_T length);
FILLP_INT FillpMintpRecv(FILLP_INT sockIndex, void *data, FILLP_SIZE_T length);
void FillpMintpClose(FILLP_INT sockIndex);

#ifdef __cplusplus
}
#endif

#endif /* FILLP_SYS_MTP_H */