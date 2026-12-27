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

#include <iostream>
#include <fstream>
#include <cstring>
#include <unistd.h>
#include <linux/dma-heap.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <cstdio>
#include <securec.h>
#include "udx_dfs_ioctl.h"
#include "udx_dfs_filter.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DFS"

namespace Udx {

constexpr uint64_t UDX_DFS_FD_TAG = 0xD000903ULL << 32;
constexpr uint32_t UDX_DFS_FD_TAG_FILE = 1;
constexpr size_t HEX_DUMP_BYTES_PER_LINE = 16;

static uint64_t GetFdTag(uint32_t tagValue)
{
    return UDX_DFS_FD_TAG | tagValue;
}

static void TagFdOwner(int fd, uint32_t tagValue)
{
    if (fd >= 0) {
        fdsan_exchange_owner_tag(fd, 0, GetFdTag(tagValue));
    }
}

static int CloseFdWithTag(int fd, uint32_t tagValue)
{
    if (fd < 0) {
        return -1;
    }
    int ret = fdsan_close_with_tag(fd, GetFdTag(tagValue));
    if (ret != 0) {
        UDX_ERR("[UdxDfsFilter] fdsan_close_with_tag fd %d failed, errno: %s", fd, strerror(errno));
    }
    return ret;
}

UdxDfsFilter::UdxDfsFilter(const std::string& filterName, OHOS::sptr<OHOS::HDI::Udx::V1_0::IUdxFilter>& obj,
                           OHOS::HDI::Udx::V1_0::UdxFilter& handle)
    : UdxFilterBase(filterName, obj, handle), m_dfsPath(""), m_delegate(nullptr)
{}

UdxDfsFilter::~UdxDfsFilter()
{}

bool UdxDfsFilter::SetDelegate(std::shared_ptr<UdxDfsFilterDelegate> delegate)
{
    if (delegate == nullptr) {
        UDX_ERR("[UdxDfsFilter] SetDelegate: delegate is nullptr.");
        return false;
    }
    m_delegate = delegate;
    return true;
}

std::shared_ptr<UdxDfsFilterDelegate> UdxDfsFilter::GetDelegate() const
{
    return m_delegate;
}

bool UdxDfsFilter::SetDfsPath(const std::string &dfsPath)
{
    if (dfsPath.empty()) {
        UDX_ERR("[UdxDfsFilter] SetDfsPath: dfsPath is empty.");
        return false;
    }
    m_dfsPath = dfsPath;
    return true;
}

int UdxDfsFilter::UdxDfsOpenSesion(int session_id)
{
    struct DfsOpenSessionPara openSessionPara;
    UDX_ERR("[UdxDfsFilter] UdxDfsOpenSesion: session_id = %d", session_id);
    openSessionPara.sessionId = session_id;
    SendMessage(UDX_DFS_IOCTL_CMD_OPEN_SESSION, &openSessionPara, sizeof(openSessionPara));
    return 0;
}

int UdxDfsFilter::UdxDfsGetTaskId(int *task_id)
{
    SendMessage(UDX_DFS_IOCTL_CMD_GET_TASK_ID, task_id, sizeof(int));
    UDX_ERR("[UdxDfsFilter] UdxDfsGetTaskId: task_id = %d", *task_id);
    return 0;
}

int UdxDfsFilter::UdxDfsSetDstTaskId(int task_id)
{
    SendMessage(UDX_DFS_IOCTL_CMD_SET_DST_TASK_ID, &task_id, sizeof(int));
    UDX_ERR("[UdxDfsFilter] UdxDfsSetDstTaskId: task_id = %d", task_id);
    return 0;
}

int UdxDfsFilter::UdxDfsOpen(const char *pathname, int flags)
{
    struct FileOpenPara fileOpenPara;
    int fd;
    std::string path = pathname;
    if (path.length() + 1 > DFS_MAX_PATH_NAME) {
        return -1;
    }

    fd = open(path.c_str(), flags);
    if (fd < 0) {
        UDX_ERR("[UdxDfsFilter] UdxDfsOpen: open failed. pathname = %s flags = %d", pathname, flags);
    }
    TagFdOwner(fd, UDX_DFS_FD_TAG_FILE);

    path.copy(fileOpenPara.pathname, path.length());
    fileOpenPara.pathname[path.length()] = '\0';
    fileOpenPara.flags = flags;
    fileOpenPara.fd = fd;
    fileOpenPara.pid = getpid();
    SendMessage(UDX_DFS_IOCTL_CMD_OPEN, &fileOpenPara, sizeof(fileOpenPara));
    return fd;
}

int UdxDfsFilter::UdxDfsClose(int fd)
{
    struct FileClosePara fileClosePara;
    UDX_ERR("[UdxDfsFilter] UdxDfsClose: fd = %d", fd);
    if (CloseFdWithTag(fd, UDX_DFS_FD_TAG_FILE) != 0) {
        return -1;
    }
    fileClosePara.fd = fd;
    SendMessage(UDX_DFS_IOCTL_CMD_CLOSE, &fileClosePara, sizeof(fileClosePara));
    return 0;
}

ssize_t UdxDfsFilter::UdxDfsRead(int fd, std::unique_ptr<UdxBuffer>& buf, size_t count)
{
    struct FileReadPara fileReadPara;
    UDX_INFO("[UdxDfsFilter] UdxDfsRead: fd = %d count = %zu", fd, count);

    fileReadPara.fd = fd;
    fileReadPara.count = static_cast<ssize_t>(count);
    std::unique_lock<std::mutex> lock(m_mutex);
    m_condition.wait(lock, [&]() { return count; });
    return count;
}

ssize_t UdxDfsFilter::UdxDfsWrite(int fd, std::unique_ptr<UdxBuffer>& buf, size_t count)
{
    struct FileWritePara fileWritePara;
    UDX_INFO("[UdxDfsFilter] UdxDfsWrite: fd = %d count = %zu", fd, count);

    fileWritePara.fd = fd;
    fileWritePara.count = static_cast<ssize_t>(count);

    std::unique_lock<std::mutex> lock(m_mutex);
    m_condition.wait(lock, [&]() { return count; });
    return count;
}

off_t UdxDfsFilter::UdxDfsLseek(int fd, off_t offset, int whence)
{
    struct FileLseekPara fileLseekPara;
    off_t off;
    UDX_INFO("[UdxDfsFilter] UdxDfsLseek: fd = %d offset = %ld whence = %d", fd, offset, whence);
    off = lseek(fd, offset, whence);
    if (off < 0) {
        UDX_ERR("[UdxDfsFilter] UdxDfsLseek: lseek failed. fd = %d offset = %ld whence = %d", fd, offset, whence);
        return -1;
    }
    fileLseekPara.fd = fd;
    fileLseekPara.offset = offset;
    SendMessage(UDX_DFS_IOCTL_CMD_LSEEK, &fileLseekPara, sizeof(fileLseekPara));
    return off;
}

int UdxDfsFilter::UdxDfsStat(const char *pathname, struct stat *statbuf)
{
    return stat(pathname, statbuf);
}

int UdxDfsFilter::UdxDfsChmod(const char *pathname, mode_t mode)
{
    return chmod(pathname, mode);
}

int UdxDfsFilter::UdxDfsChown(const char *pathname, uid_t owner, gid_t group)
{
    return chown(pathname, owner, group);
}

int UdxDfsFilter::UdxDfsFstat(int fd, struct stat *buf)
{
    return fstat(fd, buf);
}

int UdxDfsFilter::UdxDfsAccess(const char *pathname, int mode)
{
    return access(pathname, mode);
}

int UdxDfsFilter::UdxDfsUnlink(const char *pathname)
{
    int ret;
    struct FileUnlinkPara fileUnlinkPara;
    std::string path = pathname;
    if (path.length() + 1 > DFS_MAX_PATH_NAME) {
        return -1;
    }

    ret = unlink(path.c_str());
    if (ret != 0) {
        return ret;
    }

    path.copy(fileUnlinkPara.pathname, path.length());

    return SendMessage(UDX_DFS_IOCTL_CMD_UNLINK, &fileUnlinkPara, sizeof(fileUnlinkPara));
}

int UdxDfsFilter::UdxDfsRename(const char *oldpath, const char *newpath)
{
    int ret;
    struct FileRenamePara fileRenamePara;
    std::string path0 = oldpath;
    std::string path1 = newpath;

    if (path0.length() + 1 > DFS_MAX_PATH_NAME) {
        return -1;
    }

    if (path1.length() + 1 > DFS_MAX_PATH_NAME) {
        return -1;
    }

    ret = rename(path0.c_str(), path1.c_str());
    if (ret != 0) {
        return ret;
    }

    path0.copy(fileRenamePara.oldpath, path0.length());
    path1.copy(fileRenamePara.newpath, path1.length());

    return SendMessage(UDX_DFS_IOCTL_CMD_RENAME, &fileRenamePara, sizeof(fileRenamePara));
}

int UdxDfsFilter::UdxDfsFtruncate(int fd, off_t length)
{
    return ftruncate(fd, length);
}

int UdxDfsFilter::UdxDfsSetFdList(UdxFileCtxList *fileCtxList, int listSize)
{
    if (listSize != sizeof(UdxFileCtxList)) {
        UDX_ERR("[UdxDfsFilter] UdxDfsSetFdList: size is invalid large. listSize = %d", listSize);
        return -1;
    }
    auto fileFdListPara = std::make_unique<FileFdListPara>();

    int ret = memcpy_s(&fileFdListPara->fileCtxList, sizeof(UdxFileCtxList), fileCtxList, sizeof(UdxFileCtxList));
    if (ret != 0) {
        UDX_ERR("[UdxDfsFilter] UdxDfsSetFdList: memcpy_s failed. ret = %d", ret);
        return -1;
    }
    UDX_INFO("[UdxDfsFilter] UdxDfsSetFdList: send msg.");
    SendMessage(UDX_DFS_IOCTL_CMD_SET_FD_LIST, fileFdListPara.get(), sizeof(struct FileFdListPara));

    return 0;
}

int UdxDfsFilter::UdxDfsSetFdList(UdxFileCtxList *fileCtxList, int listSize, bool is_read)
{
    if (listSize != sizeof(UdxFileCtxList)) {
        UDX_ERR("[UdxDfsFilter] UdxDfsSetFdList: size is invalid large. listSize = %d", listSize);
        return -1;
    }
    auto fileFdListPara = std::make_unique<FileFdListPara>();

    int ret = memcpy_s(&fileFdListPara->fileCtxList, sizeof(UdxFileCtxList), fileCtxList, sizeof(UdxFileCtxList));
    if (ret != 0) {
        UDX_ERR("[UdxDfsFilter] UdxDfsSetFdList: memcpy_s failed. ret = %d", ret);
        return -1;
    }
    UDX_INFO("[UdxDfsFilter] UdxDfsSetFdList: send msg.");
    if (is_read) {
        SendMessage(UDX_DFS_IOCTL_CMD_SET_FD_LIST_READ, fileFdListPara.get(), sizeof(struct FileFdListPara));
    } else {
        SendMessage(UDX_DFS_IOCTL_CMD_SET_FD_LIST_WRITE, fileFdListPara.get(), sizeof(struct FileFdListPara));
    }

    return 0;
}

int UdxDfsFilter::UdxDfsSetFileNameList(const char *name[], int num)
{
    if (num > DFS_MAX_LIST_CNT) {
        UDX_ERR("[UdxDfsFilter] UdxDfsSetFileNameList: num is too large. num = %u", num);
        return -1;
    }

    auto fileNameListPara = std::make_unique<FileNameListPara>();
    fileNameListPara->num = num;
    for (int i = 0; i < num; i++) {
        std::string str = name[i];
        if (str.length() + 1 > DFS_MAX_PATH_NAME) {
            return -1;
        }
        str.copy(fileNameListPara->nameList[i], str.length());
        fileNameListPara->nameList[i][str.length()] = '\0';
    }
    
    int ret = SendMessage(UDX_DFS_IOCTL_CMD_SET_FILE_NAME_LIST, fileNameListPara.get(),
        sizeof(struct FileNameListPara) + num * DFS_MAX_PATH_NAME);

    return ret;
}

const std::string &UdxDfsFilter::GetDfsPath() const
{
    return m_dfsPath;
}

void DfsPrintMemory(const void* ptr, size_t size)
{
    const uint8_t* bytes = static_cast<const uint8_t*>(ptr);
    UDX_INFO("[UdxDfsFilter] Memory at (%zu bytes)", size);
    for (size_t i = 0; i < size; ++i) {
        UDX_INFO("%02x ", static_cast<int>(bytes[i]));
        if ((i + 1) % HEX_DUMP_BYTES_PER_LINE == 0 || i == size - 1) {
            UDX_INFO("");
        }
    }
}
void UdxDfsFilter::OnMessage(int msgType, const void *data, size_t dataLen)
{
    if (msgType == DFS_READ_EVENT || msgType == DFS_WRITE_EVENT) {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_condition.notify_all();
    }
}

int UdxDfsFilter::doPrepare()
{
    UDX_ERR("[UdxDfsFilter] doPrepare");
    return 0;
}

int UdxDfsFilter::doStart()
{
    return 0;
}

int UdxDfsFilter::doStop()
{
    return 0;
}

int UdxDfsFilter::doReset()
{
    return 0;
}

int UdxDfsFilter::doPause()
{
    return 0;
}

int UdxDfsFilter::doResume()
{
    return 0;
}

int UdxDfsFilter::test(char *base, unsigned int size)
{
    UDX_INFO("UdxDfsFilter::test size %u", size);
    SendMessage(UDX_DFS_IOCTL_CMD_TEST, base, size);
    return 0;
}

} // namespace Udx
