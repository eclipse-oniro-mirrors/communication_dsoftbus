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

#ifndef HMFS_H
#define HMFS_H
#include <cstdio>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <fcntl.h>
#include <cerrno>
#include <sys/ioctl.h>

#define HMFS_IOCTL_MAGIC		0xf5

#define HMFS_IOC_IS_DPA_SUITABLE  _IO(HMFS_IOCTL_MAGIC, 20)
#define HMFS_IOC_DPA_FILE_CHECK  _IO(HMFS_IOCTL_MAGIC, 21)
#define HMFS_IOC_DPA_RECV_CHECK  _IO(HMFS_IOCTL_MAGIC, 22)

#endif