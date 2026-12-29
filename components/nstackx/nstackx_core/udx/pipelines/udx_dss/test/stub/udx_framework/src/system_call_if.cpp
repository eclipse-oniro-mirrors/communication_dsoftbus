/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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

#include "syscall_if.h"

class SystemCallImpl : public SystemCallInterface {
public:
    virtual ~SystemCallImpl()
    {}
    virtual int Open(const char *pathname, int flags, mode_t mode = 0664)
    {
        return open(pathname, flags, mode);
    }
    virtual int Close(int fd)
    {
        return close(fd);
    }
    virtual void *Mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
    {
        return mmap(addr, length, prot, flags, fd, offset);
    }
    virtual int Munmap(void *addr, size_t length)
    {
        return munmap(addr, length);
    }
    virtual int Ioctl(int fd, int cmd)
    {
        return ioctl(fd, cmd);
    }
    virtual int Ioctl(int fd, int cmd, void *arg)
    {
        return ioctl(fd, cmd, arg);
    }
};

static SystemCallImpl g_dftSyscallImpl;
static SystemCallInterface *syscallInstance = &g_dftSyscallImpl;
void SetSyscall(SystemCallInterface &syscall)
{
    syscallInstance = &syscall;
}
SystemCallInterface &GetSyscall()
{
    return *syscallInstance;
}