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

#ifndef NSTACKX_DFILE_MTP_RECV_H
#define NSTACKX_DFILE_MTP_RECV_H

#ifdef DFILE_ADAPT_MTP
#include "nstackx_dfile_mtp_util.h"


#ifdef __cplusplus
extern "C" {
#endif

int32_t CreateMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId);
void DestroyMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId);
void ClearMtpOnlyRecvThreadResource(MtpSession *mtpSession, uint8_t sockId);
void StopMtpOnlyRecvThread(MtpSession *mtpSession, uint8_t sockId);

#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_RECV_H */