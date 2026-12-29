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

#ifndef NSTACKX_DFILE_INNER_H
#define NSTACKX_DFILE_INNER_H

#include <stdint.h>
#include <time.h>
#include "nstackx_dev.h"
#include "nstackx_socket.h"
#include "nstackx_dfile_session.h"
#ifdef DFILE_ADAPT_MTP
#include "nstackx_dfile_mtp_transfer.h"
#endif
#ifdef __cplusplus
extern "C" {
#endif
int32_t DFileRecverInit(DFileSession *session, struct sockaddr_in *sockAddr, uint8_t socketIndex);
int32_t DFileSenderInitWithTargetDev(DFileSession *session, const struct sockaddr_in *sockAddr,
    ConnectType *connType, const char *localInterface, uint8_t socketIndex);
int32_t NSTACKX_DFileAddrChkCov(struct sockaddr_in *addr, socklen_t addrLen, struct sockaddr_in6 *sockAddr);
int32_t NSTACKX_DFileAddrCov(struct sockaddr_in *addr, socklen_t addrLen, struct sockaddr_in6 *sockAddr);
uint32_t GetWlanCategory(void);
DFileSession *DFileSessionCreate(DFileSessionType type, DFileMsgReceiver msgReceiver, uint8_t pathType);
void DestroyOutboundQueueLock(DFileSession *session);
int32_t AddDFileSessionNode(DFileSession *session);
DFileSessionNode *PopDFileSessionNodeById(uint16_t sessionId);
void InitSockaddr(const struct sockaddr_in *inSockAddr, struct sockaddr_in *sockAddr);
PeerInfo *SearchPeerByLinkType(const DFileSession *session, DFileLinkType linkType);
int32_t DFileSetMintpSocketNonBlocking(int mtpSocket, int nonBlocking);
void RemovePeerInfo(DFileSession *session);
void RemoveDFileSocket(DFileSession *session, uint8_t sockId);
void RemoveMtpSocket(DFileSession *session, uint8_t sockId);
#ifdef NSTACKX_DFILE_SUPPORT_MP
#ifdef DFILE_ADAPT_MTP
void ModEpollEvents(EpollDesc epollFd, MtpSession *mtpSession, __poll_t events, uint8_t sockId);
int32_t HandleSocketFailure(MtpTransferTask *mtpTransferTask, MtpSession *mtpSession, uint16_t sockId);
void ClearTransferTaskMpStatus(MtpTransferTask *mtpTransferTask, MtpSession *mtpSession, int sockId);
int32_t ClearPeerInfo(const DFileSession *session, uint8_t socketIndex);
int32_t ReadMtpFileCtxFromPipe(MtpSession *mtpSession, MtpFileCtx *curMtpFileCtx);
uint8_t DFileSessionSendMpRequest(PeerInfo *peerInfo);
int32_t UpdateMtpKey(MtpSession *mtpSession, uint8_t socketIndex);
void DFileMpLinkSpeedSampling(MtpTransferTask *mtpTransferTask);
void PostToClearDfileSocket(DFileSession *session, uint8_t sockId);
void CloseInvalidPathSocketMainLoop(DFileSession *session, uint8_t sockId);
void SetEpollOutTimeOut(MtpSession *mtpSession);
int32_t IsNeedToHandleSockFail(MtpSession *mtpSession, uint8_t sockId);
#endif
bool CheckHasDpa(void);
int32_t CheckSessionParaMpV2(const NSTACKX_SessionParaMpV2 sessionPara[], uint8_t paraNum);
#endif
#ifdef __cplusplus
}
#endif

#endif  /* #ifndef NSTACKX_DFILE_INNER_H */
