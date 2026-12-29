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

#ifndef UDX_DSS_IOCTL_H
#define UDX_DSS_IOCTL_H
 
namespace Udx {
 
#define UDX_DSS_SERVICE_DEV "dss"
 
enum UdxDssFilterCmd {
    UDX_DSS_CMD_OPEN_SESSION = 100,          // arg = session_id
    UDX_DSS_CMD_GET_TASK_ID,
    UDX_DSS_CMD_SET_DST_TASK_ID,
    UDX_DSS_CMD_START_SERVER,          // arg = filename/fd
    UDX_DSS_CMD_START_CLIENT,               // arg = fd
    UDX_DSS_CMD_SEND_FILES_NAME,                // arg = addr/size
    UDX_DSS_CMD_SEND_FILES_FD,               // arg = addr/size
    UDX_DSS_CMD_STOP_SERVER,               // arg = offset
    UDX_DSS_CMD_STOP_CLIENT,              // arg = filename
    UDX_DSS_CMD_CLOSE_SESSION,              // arg = oldname/newname
    UDX_DSS_CMD_SET_FD_LIST,         // arg = fdlist/num
    UDX_DSS_CMD_SET_FILE_NAME_LIST,  // arg = filenamelist/num
    UDX_DSS_CMD_SET_STORAGE_PATH,  // arg = filenamelist/num
    UDX_DSS_CMD_GET_CAPABILITY,  // arg = filenamelist/num
    UDX_DSS_CMD_GET_FILE_FRAME,
    UDX_DSS_CMD_SET_SPEED,
};
 
#define UDX_DSS_IOCTL_CMD_OPEN_SESSION _IOW('u', UDX_DSS_CMD_OPEN_SESSION, unsigned long)
#define UDX_DSS_IOCTL_CMD_GET_TASK_ID _IOW('u', UDX_DSS_CMD_GET_TASK_ID, unsigned int)
#define UDX_DSS_IOCTL_CMD_SET_DST_TASK_ID _IOW('u', UDX_DSS_CMD_SET_DST_TASK_ID, unsigned int)
#define UDX_DSS_IOCTL_CMD_START_SERVER _IOW('u', UDX_DSS_CMD_START_SERVER, unsigned long)
#define UDX_DSS_IOCTL_CMD_START_CLIENT _IOW('u', UDX_DSS_CMD_START_CLIENT, unsigned long)
#define UDX_DSS_IOCTL_CMD_SEND_FILES_NAME _IOW('u', UDX_DSS_CMD_SEND_FILES_NAME, unsigned long)
#define UDX_DSS_IOCTL_CMD_SEND_FILES_FD _IOW('u', UDX_DSS_CMD_SEND_FILES_FD, unsigned long)
#define UDX_DSS_IOCTL_CMD_STOP_SERVER _IOW('u', UDX_DSS_CMD_STOP_SERVER, unsigned long)
#define UDX_DSS_IOCTL_CMD_STOP_CLIENT _IOW('u', UDX_DSS_CMD_STOP_CLIENT, unsigned long)
#define UDX_DSS_IOCTL_CMD_CLOSE_SESSION _IOW('u', UDX_DSS_CMD_CLOSE_SESSION, unsigned long)
#define UDX_DSS_IOCTL_CMD_SET_FD_LIST _IOW('u', UDX_DSS_CMD_SET_FD_LIST, unsigned long)
#define UDX_DSS_IOCTL_CMD_SET_FILE_NAME_LIST _IOW('u', UDX_DSS_CMD_SET_FILE_NAME_LIST, unsigned long)
#define UDX_DSS_IOCTL_CMD_SET_STORAGE_PATH _IOW('u', UDX_DSS_CMD_SET_STORAGE_PATH, unsigned long)
#define UDX_DSS_IOCTL_CMD_GET_CAPABILITY _IOW('u', UDX_DSS_CMD_GET_CAPABILITY, unsigned long)
#define UDX_DSS_IOCTL_CMD_SET_SPEED _IOW('u', UDX_DSS_CMD_SET_SPEED, unsigned long)
 
enum class DSSMessageType { OnReceiveResponse = 0, OnCompleteWithError, OnProcessData, MsgTypeMax };
 
}  // namespace Udx
 
#endif