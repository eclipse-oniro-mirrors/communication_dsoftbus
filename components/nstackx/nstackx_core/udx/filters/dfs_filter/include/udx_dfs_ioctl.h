/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#ifndef UDX_DFS_IOCTL_H
#define UDX_DFS_IOCTL_H

#define UDX_DFS_SERVICE_DEV "dfs"

namespace Udx {

enum UdxDfsFilterCmd {
    UDX_DFS_CMD_OPEN_SESSION = 100,  // arg = session_id
    UDX_DFS_CMD_GET_TASK_ID,         // arg = session_id
    UDX_DFS_CMD_SET_DST_TASK_ID,     // arg = session_id
    UDX_DFS_CMD_OPEN,                // arg = filename/fd
    UDX_DFS_CMD_CLOSE,               // arg = fd
    UDX_DFS_CMD_READ,                // arg = addr/size
    UDX_DFS_CMD_WRITE,               // arg = addr/size
    UDX_DFS_CMD_LSEEK,               // arg = offset
    UDX_DFS_CMD_UNLINK,              // arg = filename
    UDX_DFS_CMD_RENAME,              // arg = oldname/newname
    UDX_DFS_CMD_SET_FD_LIST,         // arg = fdlist/num
    UDX_DFS_CMD_SET_FILE_NAME_LIST,  // arg = filenamelist/num
    UDX_DFS_CMD_SET_FD_LIST_READ,
    UDX_DFS_CMD_SET_FD_LIST_WRITE,

    UDX_DFS_CMD_START_GET_LBA_READ = 200,
    UDX_DFS_CMD_START_GET_LBA_WRITE,
    UDX_DFS_CMD_START_READ,
    UDX_DFS_CMD_START_WRITE,
    UDX_DFS_CMD_START_SEEK,

    UDX_DFS_CMD_GET_ABILITIES,
    UDX_DFS_CMD_SET_SINGLE_FDLIST,
    UDX_DFS_CMD_IS_LOCAL_FILE,

    UDX_DFS_CMD_FREE,

    UDX_DFS_CMD_TEST,
};

#define DFS_MAX_FILE_PATH_LEN 256
#pragma pack(push)
#pragma pack(4)
typedef struct {
    char fileName[DFS_MAX_FILE_PATH_LEN];
    int32_t fd;
    int64_t fileSize;
    int32_t fileId;
} UdxFileCtxLocal;

typedef struct {
    UdxFileCtxLocal file;
    int pid;
    uint8_t isLocalFile;
} UdxFileCtxWithLocal;

#pragma pack(pop)

#define UDX_DFS_IOCTL_CMD_OPEN_SESSION _IOW('u', UDX_DFS_CMD_OPEN_SESSION, unsigned long)
#define UDX_DFS_IOCTL_CMD_GET_TASK_ID _IOW('u', UDX_DFS_CMD_GET_TASK_ID, unsigned int)
#define UDX_DFS_IOCTL_CMD_SET_DST_TASK_ID _IOW('u', UDX_DFS_CMD_SET_DST_TASK_ID, unsigned int)
#define UDX_DFS_IOCTL_CMD_OPEN _IOW('u', UDX_DFS_CMD_OPEN, unsigned long)
#define UDX_DFS_IOCTL_CMD_CLOSE _IOW('u', UDX_DFS_CMD_CLOSE, unsigned long)
#define UDX_DFS_IOCTL_CMD_READ _IOW('u', UDX_DFS_CMD_READ, unsigned long)
#define UDX_DFS_IOCTL_CMD_WRITE _IOW('u', UDX_DFS_CMD_WRITE, unsigned long)
#define UDX_DFS_IOCTL_CMD_LSEEK _IOW('u', UDX_DFS_CMD_LSEEK, unsigned long)
#define UDX_DFS_IOCTL_CMD_UNLINK _IOW('u', UDX_DFS_CMD_UNLINK, unsigned long)
#define UDX_DFS_IOCTL_CMD_RENAME _IOW('u', UDX_DFS_CMD_RENAME, unsigned long)
#define UDX_DFS_IOCTL_CMD_SET_FD_LIST _IOW('u', UDX_DFS_CMD_SET_FD_LIST, unsigned long)
#define UDX_DFS_IOCTL_CMD_SET_FILE_NAME_LIST _IOW('u', UDX_DFS_CMD_SET_FILE_NAME_LIST, unsigned long)
#define UDX_DFS_IOCTL_CMD_SET_FD_LIST_READ _IOW('u', UDX_DFS_CMD_SET_FD_LIST_READ, unsigned long)
#define UDX_DFS_IOCTL_CMD_SET_FD_LIST_WRITE _IOW('u', UDX_DFS_CMD_SET_FD_LIST_WRITE, unsigned long)

#define UDX_DFS_IOCTL_CMD_GET_ABILITIES _IOR('u', GET_ABILITIES, uint32_t)
#define UDX_DFS_IOCTL_CMD_SET_FDLIST _IOW('u', SET_FDLIST, uint64_t)
#define UDX_DFS_IOCTL_CMD_IS_LOCAL_FILE _IOR('u', IS_LOCAL_FILE, UdxFileCtxWithLocal)
#define UDX_DFS_IOCTL_CMD_START_GET_LBA_READ _IO('u', START_GET_LBA_READ)
#define UDX_DFS_IOCTL_CMD_START_GET_LBA_WRITE _IO('u', START_GET_LBA_WRITE)
#define UDX_DFS_IOCTL_CMD_START_READ _IO('u', START_READ)
#define UDX_DFS_IOCTL_CMD_START_WRITE _IO('u', START_WRITE)
#define UDX_DFS_IOCTL_CMD_START_SEEK _IOW('u', START_SEEK, size_t)

#define UDX_DFS_IOCTL_CMD_TEST _IOW('u', UDX_DFS_CMD_TEST, unsigned long)

enum class DFSMessageType { OnReceiveResponse = 0, OnCompleteWithError, OnProcessData, MsgTypeMax };

} // namespace Udx

#endif