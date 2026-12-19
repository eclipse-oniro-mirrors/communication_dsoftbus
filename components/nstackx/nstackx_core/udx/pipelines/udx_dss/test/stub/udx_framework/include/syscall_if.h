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

#ifndef UDX_SYSTEM_CALL_IF_H
#define UDX_SYSTEM_CALL_IF_H
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

class SystemCallInterface {
public:
    virtual ~SystemCallInterface()
    {}
    virtual int Open(const char *pathname, int flags, mode_t mode = 0664) = 0;
    virtual int Close(int fd) = 0;
    virtual void *Mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset) = 0;
    virtual int Munmap(void *addr, size_t length) = 0;
    virtual int Ioctl(int fd, int cmd) = 0;
    virtual int Ioctl(int fd, int cmd, void *arg) = 0;
};

void SetSyscall(SystemCallInterface &syscall);
SystemCallInterface &GetSyscall();
#endif