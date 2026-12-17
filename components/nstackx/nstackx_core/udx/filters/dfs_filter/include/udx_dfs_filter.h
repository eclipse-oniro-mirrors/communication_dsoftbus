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

#ifndef UDX_DFS_FILTER_H
#define UDX_DFS_FILTER_H

#include <string>
#include <mutex>
#include <condition_variable>
#include <unistd.h>
#include <sys/stat.h>

#include "buffer_queue.h"
#include "filter_base.h"
#include "udx_dfs_ioctl.h"
#include "udx_dfs_filter_delegate.h"
#include "udx_dss_intf.h"

namespace Udx {

#define UDX_DFS_FILTER_NAME "udx_file_filter"

#pragma pack(push)
#pragma pack(4)
#define DFS_MAX_PATH_NAME 256
struct DfsOpenSessionPara {
    int sessionId;
};
struct FileOpenPara {
    char pathname[DFS_MAX_PATH_NAME];
    int flags;
    int fd;
    int pid;
    uint64_t size;
};

struct FileClosePara {
    char pathname[DFS_MAX_PATH_NAME];
    int fd;
};

struct FileReadPara {
    udx_buffer_queue_item readItem;
    int fd;
    int count;
};

struct FileWritePara {
    udx_buffer_queue_item writeItem;
    int fd;
    int count;
};

struct FileLseekPara {
    int fd;
    int offset;
};

struct FileUnlinkPara {
    char pathname[DFS_MAX_PATH_NAME];
};

struct FileRenamePara {
    char oldpath[DFS_MAX_PATH_NAME];
    char newpath[DFS_MAX_PATH_NAME];
    int pid;
};

#define DFS_MAX_FILE_CNT 500
#define DFS_MAX_FILE_PATH_LEN 256

struct FileFdListPara {
    int session_id;
    UdxFileCtxList fileCtxList;
};

#define DFS_MAX_TEST_DATA_CNT 128
struct DFS_TEST_DATA {
    char data[DFS_MAX_TEST_DATA_CNT];
};

#define DFS_MAX_LIST_CNT 500
struct FileNameListPara {
    int num;
    char nameList[0][DFS_MAX_PATH_NAME];
};
#pragma pack(pop)

typedef enum {
    DFS_OPEN_EVENT = 0,
    DFS_CLOSE_EVENT,
    DFS_READ_EVENT,
    DFS_WRITE_EVENT,
    DFS_LSEEK_EVENT,
    DFS_STAT_EVENT,
    DFS_CHMOD_EVENT,
    DFS_CHOWN_EVENT,
    DFS_FSTAT_EVENT,
    DFS_ACCESS_EVENT,
    DFS_UNLINK_EVENT,
    DFS_RENAME_EVENT,
    DFS_FTRUNCATE_EVENT,
    DFS_SET_FD_LIST_EVENT,
    DFS_SET_FILE_NAME_LIST_EVENT,
    DFS_EVENT_MAX,
} DfsEventType;


class UdxDfsFilter : public UdxFilterBase {
public:
    UdxDfsFilter(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
         OHOS::HDI::Udx::V1_0::UdxFilter& handle);
    virtual ~UdxDfsFilter();

    bool SetDelegate(std::shared_ptr<UdxDfsFilterDelegate> delegate);
    bool SetDfsPath(const std::string &dfsPath);

    int UdxDfsOpenSesion(int session_id);
    int UdxDfsOpen(const char *pathname, int flags);
    int UdxDfsClose(int fd);
    ssize_t UdxDfsRead(int fd, std::unique_ptr<UdxBuffer>& buf, size_t count);
    ssize_t UdxDfsWrite(int fd, std::unique_ptr<UdxBuffer>& buf, size_t count);
    off_t UdxDfsLseek(int fd, off_t offset, int whence);
    int UdxDfsStat(const char *pathname, struct stat *statbuf);
    int UdxDfsChmod(const char *pathname, mode_t mode);
    int UdxDfsChown(const char *pathname, uid_t owner, gid_t group);
    int UdxDfsFstat(int fd, struct stat *buf);
    int UdxDfsAccess(const char *pathname, int mode);
    int UdxDfsUnlink(const char *pathname);
    int UdxDfsRename(const char *oldpath, const char *newpath);
    int UdxDfsFtruncate(int fd, off_t length);
    int UdxDfsSetFdList(UdxFileCtxList *fileCtxList, int listSize, bool is_read);
    int UdxDfsSetFdList(UdxFileCtxList *fileCtxList, int listSize);
    int UdxDfsSetFileNameList(const char* name[], int num);
    int UdxDfsGetTaskId(int *task_id);
    int UdxDfsSetDstTaskId(int task_id);
    int test(char *base, unsigned int size);

    virtual void OnMessage(int msgType, const void *data, size_t dataLen) override;

protected:
    std::shared_ptr<UdxDfsFilterDelegate> GetDelegate() const;
    const std::string &GetDfsPath() const;

    virtual int doPrepare();
    virtual int doStart();
    virtual int doStop();
    virtual int doReset();
    virtual int doPause();
    virtual int doResume();

private:
    std::string m_dfsPath;
    std::shared_ptr<UdxDfsFilterDelegate> m_delegate;

    std::mutex m_mutex;
    std::condition_variable m_condition;
};

} // namespace Udx

#endif  // UDX_DFS_FILTER_H