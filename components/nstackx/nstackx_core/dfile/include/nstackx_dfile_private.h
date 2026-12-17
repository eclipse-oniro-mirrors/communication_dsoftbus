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

#ifndef NSTACKX_DFILE_PRIVATE_H
#define NSTACKX_DFILE_PRIVATE_H

#include "nstackx_dfile.h"
#include "nstackx_list.h"
#include "nstackx_epoll.h"
#include "nstackx_event.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    INTERNAL_CAPS_NORW = 0,
    INTERNAL_CAPS_MEMLOG,
    INTERNAL_CAPS_RECV_FEEDBACK,
    INTERNAL_CAPS_CRC_CHECK,
    INIERNAL_CAPS_DEVICE_L2,
    INTERNAL_CAPS_EMPTY_DIR,
    INTERNAL_CAPS_CLEAR_POLICY,
    INTERNAL_CAPS_RECVMMSG,
    INTERNAL_CAPS_ENCRYPT_CRTLMSG,
    INTERNAL_CAPS_DPA,
    INTERNAL_CAPS_MULTIPATH_MTPV2,
    /* add more capability here */
    INTERNAL_CAPS_MAX,
};

#define NSTACKX_INTERNAL_CAPS_NORW                   NBITS(INTERNAL_CAPS_NORW)
#define NSTACKX_INTERNAL_CAPS_MEMLOG                 NBITS(INTERNAL_CAPS_MEMLOG)
#define NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK          NBITS(INTERNAL_CAPS_RECV_FEEDBACK)
#define NSTACKX_INTERNAL_CAPS_CRC_CHECK              NBITS(INTERNAL_CAPS_CRC_CHECK)
#define NSTACKX_INTERNAL_CAPS_DEVICE_L2              NBITS(INIERNAL_CAPS_DEVICE_L2)
#define NSTACKX_INTERNAL_CAPS_EMPTY_DIR              NBITS(INTERNAL_CAPS_EMPTY_DIR)
#define NSTACKX_INTERNAL_CAPS_CLEAR_POLICY           NBITS(INTERNAL_CAPS_CLEAR_POLICY)
#define NSTACKX_INTERNAL_CAPS_RECVMMSG               NBITS(INTERNAL_CAPS_RECVMMSG)
#define NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG        NBITS(INTERNAL_CAPS_ENCRYPT_CRTLMSG)
#define NSTACKX_INTERNAL_CAPS_DPA                    NBITS(INTERNAL_CAPS_DPA)
#define NSTACKX_INTERNAL_CAPS_MULTIPATH_MTPV2        NBITS(INTERNAL_CAPS_MULTIPATH_MTPV2)

#define NSTACKX_CIPHER_AES_GCM                       NBITS(CIPHER_AES_GCM)
#define NSTACKX_CIPHER_CHACHA                        NBITS(CIPHER_CHACHA)
#define NSTACKX_CIPHER_AES_NI                        NBITS(CIPHER_AES_NI)

#if defined(_WIN32) || defined(_WIN64)
#define NSTACKX_MAX_FILE_NAME_LEN _MAX_FNAME
#define NSTACKX_MAX_PATH_LEN _MAX_PATH
#else
#define NSTACKX_MAX_FILE_NAME_LEN NAME_MAX
#define NSTACKX_MAX_PATH_LEN PATH_MAX
#endif

typedef struct DFileSessionNode {
    List list;
    uint16_t sessionId;
    DFileSession *session;
} DFileSessionNode;

NSTACKX_EXPORT void NSTACKX_DFileSetInternalCapabilities(uint32_t capabilities);
bool IsSessionChainEmpty(void);
DFileSessionNode *GetDFileSessionNodeById(uint16_t sessionId);
int32_t CheckDFileSessionNodeValid(const DFileSessionNode *node);

int32_t SessionMtxLock(void);
int32_t SessionMtxUnlock(void);

struct PostEvtBlockArg {
    void *arg;
    DFileSession *session;
};
int32_t PostEventBlock(DFileSession *session, EventHandle handle, void *arg);
void BlockEvtBreak(DFileSession *session);
bool IsNotNeedToRunBlockEvt(const DFileSession *session);
#ifdef BUILD_FOR_WINDOWS
#define DIR void
struct dirent {
    char d_name[1];
};
#define mode_t unsigned int

typedef int (*DFileStatCallback)(const char *pathName, struct stat *buf);
typedef int (*DFileAccessCallback)(const char *pathName, int mode);
typedef DIR* (*DFileOpenDirCallback)(const char *name);
typedef int (*DFileCloseDirCallback)(DIR* dir);
typedef struct dirent* (*DFileReadDirCallback)(DIR* dir);
typedef int (*DFileMkdirCallback)(const char *pathName, mode_t mode);
typedef int (*DFileRmdirCallback)(const char *pathName);
typedef int (*DFileRemoveCallback)(const char *fileName);

typedef struct {
    DFileStatCallback dfileStat;
    DFileAccessCallback dfileAccess;
    DFileOpenDirCallback dfileOpenDir;
    DFileCloseDirCallback dfileCloseDir;
    DFileReadDirCallback dfileReadDir;
    DFileMkdirCallback dfileMkdir;
    DFileRmdirCallback dfileRmdir;
} DFileDirCallback;

typedef struct {
    OpenFdCallback dfileOpen;
    CloseFdCallback dfileClose;
    DFileRemoveCallback dfileRemove;
} DFileFileCallback;

#endif

#ifdef __cplusplus
}
#endif

#endif /* #ifndef NSTACKX_DFILE_PRIVATE_H */
