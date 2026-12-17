/*
 * Copyright (c) 2020~2026 Huawei Device Co., Ltd.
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

#ifndef SYS_COMMON_HEADER_H
#define SYS_COMMON_HEADER_H

#include <winsock2.h>
#include <windows.h>
#include <process.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <io.h>
#include <direct.h>
#include <winbase.h>
#include <Mswsock.h>
#include <stdint.h>

#ifndef offsetof
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif

#define container_of(ptr, type, member) CONTAINING_RECORD(ptr, type, member)
#define NSTACKX_EXPORT __declspec(dllexport)
#define NSTACKX_EXPORT_VARIABLE WIN_EXPORT_VARIABLE

#ifdef NEED_EXPORT_VARIABLE
#define WIN_EXPORT_VARIABLE __declspec(dllexport)
#else
#define WIN_EXPORT_VARIABLE __declspec(dllimport)
#endif

#define PATH_MAX 4096

#ifndef IFNAMSIZ
#define IFNAMSIZ 128
#endif

#define INTERFCAE_NAME_MAX_LENGTH (128 + 4)
#define INTERFACE_GUID_MAX_LENGTH (256 + 4)
typedef struct {
    char name[INTERFCAE_NAME_MAX_LENGTH];
    char guid[INTERFACE_GUID_MAX_LENGTH];
    unsigned int type;
    unsigned long ipAddr;
    unsigned long ipMask;
} InterfaceInfo;

typedef SOCKET SocketDesc;

typedef long long ssize_t;

#endif // SYS_COMMON_HEADER_H
