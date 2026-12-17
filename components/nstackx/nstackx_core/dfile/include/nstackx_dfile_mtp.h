/*
 * Copyright (c) 2023~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_MTP_H
#define NSTACKX_DFILE_MTP_H

#ifdef DFILE_ADAPT_MTP
#include <stdint.h>
#include <stdbool.h>
#include "nstackx_dfile_session.h"
#include "nstackx_mintp.h"
#include "nstackx_dfile_mtp_util.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MTP_MAX_FRAME (65536 * 8) // (65536 * 8)
#define MTP_MAX_SENDPAGE_MSG (1024 * 256)

enum {
    DFILE_MTP_CREATE_STATE_START = 0,
    DFILE_MTP_CREATE_STATE_ONGOING,
    DFILE_MTP_CREATE_STATE_DONE,
    DFILE_MTP_CREATE_STATE_FAILED,
};

/* bit 25 is unusable cause the previous coding error */
enum {
    MTP_CAPS_SET_PIPE_SIZE = 1,
    MTP_CAPS_UNORDER_TRANS,
    MTP_CAPS_MULTICAST,
    MTP_CAPS_MAX,
};

#define DFILE_MTP_CAPS_SET_PIPE_SIZE        NBITS(MTP_CAPS_SET_PIPE_SIZE)
#define DFILE_MTP_CAPS_UNORDER_TRANS        NBITS(MTP_CAPS_UNORDER_TRANS)
#define DFILE_MTP_CAPS_MULTICAST            NBITS(MTP_CAPS_MULTICAST)
#define DFILE_MTP_CAPS_MAX                  (NBITS(MTP_CAPS_MAX) - 1)

/* for function */
int32_t CreateMtpSession(DFileSession *session);
uint8_t CheckIsSupportMtp(DFileSession *session, uint8_t socketIndex);
bool IsBothSupportMtp(const uint8_t local, const uint8_t remote);
void SendMtpFile(DFileTrans *dFileTrans, DFileSendState *nextState);
void RecvMtpFile(DFileTrans *dFileTrans, DFileReceiveState *nextState);
void MtpWaitRecvFileDone(DFileTrans *dFileTrans, DFileReceiveState *nextState);
void StopMtpThreads(MtpSession *mtpSession);
void DestroyMtpSocket(MtpSocket *mtpSocket);
void DestroyMtpSession(MtpSession *mtpSession);
bool MtpSessionCheckCloseFlag(const MtpSession *mtpSession);
uint32_t GetMtpCapability(DFileSession *session);
int32_t DFileMtpTransferPrepare(MtpSession *mtpSession, uint8_t skIndex);
int32_t CheckMtpSocketsValidity(MtpSession *mtpSession, uint8_t skIndex);
int CheckIfMtpSocketValid(MtpSession *mtpSession, uint16_t skIndex);
int AddMultiPathToEpoll(MtpSession *mtpSession, uint16_t skIndex);
void SetDpaNoUsing(void);

static inline bool MtpCapsSetPipeSize(uint32_t mtpCapability)
{
    return mtpCapability & DFILE_MTP_CAPS_SET_PIPE_SIZE;
}

static inline bool MtpCapsUnorderTrans(uint32_t mtpCapability)
{
    return mtpCapability & DFILE_MTP_CAPS_UNORDER_TRANS;
}

static inline bool MtpCapsMulticast(uint32_t mtpCapability)
{
    return mtpCapability & DFILE_MTP_CAPS_MULTICAST;
}
#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_H */
