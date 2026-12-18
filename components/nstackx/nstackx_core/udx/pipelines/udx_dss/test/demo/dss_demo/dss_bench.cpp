/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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
#include <string>
#include <vector>
#include <string_view>
#include <map>
#include <memory>
#include <unordered_set>
#include <charconv>
#include <csignal>
#include <cstdlib>
#include <algorithm>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include "udx_dss_intf.h"
#include "hmfs.h"
#include <securec.h>
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_DSS_BENCH"
constexpr mode_t DEMO_FILE_MODE = 0666;
constexpr unsigned int WAIT_AFTER_SENT_SECONDS = 2;

static bool g_needExit = false;
static int g_linkOffload = 0;

using ArgsMap = std::map<std::string, std::vector<std::string>>;

// 开关参数
const std::unordered_set<std::string_view> switch_args = {"client"};

// 单值参数
const std::unordered_set<std::string_view> single_args = {"ip", "port", "key", "output", "folder"};

// 多值参数
const std::unordered_set<std::string_view> multi_args = {"file"};

ArgsMap parse_args(const std::vector<std::string_view> &args)
{
    ArgsMap res;
    size_t i = 0;

    while (i < args.size()) {
        auto arg = args[i];
        if (arg.empty() || arg[0] != '-') {
            UDX_ERR("[错误] 无效参数: %.*s", static_cast<int>(arg.length()), arg.data());
            std::exit(EXIT_FAILURE);
        }

        std::string key(arg.substr(1));
        ++i;

        if (switch_args.count(key)) {
            res[key].emplace_back("true");
            continue;
        }

        if (i >= args.size()) {
            UDX_ERR("[错误] 参数 %.*s 缺少值", static_cast<int>(arg.length()), arg.data());
            std::exit(EXIT_FAILURE);
        }

        if (single_args.count(key)) {
            res[key].emplace_back(args[i++]);
        } else if (multi_args.count(key)) {
            while (i < args.size() && args[i][0] != '-') {
                res[key].emplace_back(args[i++]);
            }
        } else {
            UDX_ERR("[错误] 不支持的参数: %.*s", static_cast<int>(arg.length()), arg.data());
            std::exit(EXIT_FAILURE);
        }
    }
    return res;
}

int ParsePort(ArgsMap &args_map, unsigned short &port)
{
    if (args_map.count("port") == 0) {
        port = 0;
        return 0;
    }
    auto port_str = args_map["port"][0];
    auto [ptr, ec] = std::from_chars(port_str.data(), port_str.data() + port_str.size(), port);
    if (ec == std::errc()) {
        return 0;
    }
    return -1;
}

int ParseSrvAddr(ArgsMap &args_map, struct sockaddr_in &srvAddr)
{
    int ret;
    srvAddr.sin_family = AF_INET;

    ret = ParsePort(args_map, srvAddr.sin_port);
    if (ret) {
        return -1;
    }

    if (args_map.count("ip")) {
        srvAddr.sin_addr.s_addr = inet_addr(args_map["ip"][0].c_str());
    } else {
        srvAddr.sin_addr.s_addr = inet_addr("0.0.0.0");
    }

    return 0;
}

int ParseFileList(ArgsMap &args_map, UdxFileCtxList &fileCtxList)
{
    const int maxFileNum = 500;
    int i = 0;

    if (memset_s(&fileCtxList, sizeof(fileCtxList), 0, sizeof(UdxFileCtxList)) != EOK) {
        UDX_ERR("memset_s fileCtxList failed");
        return -1;
    }

    if (args_map.count("file")) {
        UDX_ERR("parse file\n");
        for (auto &f : args_map["file"]) {
            f.copy(fileCtxList.fileList[i].fileName, DSS_MAX_FILE_PATH_LEN - 1);
            fileCtxList.fileList[i].fileName[DSS_MAX_FILE_PATH_LEN - 1] = '\0';
            i++;
            if (i == maxFileNum) {
                break;
            }
        }
    }

    if (args_map.count("folder")) {
        UDX_ERR("parse folder\n");
        std::string folderPath = args_map["folder"][0];
        if (!folderPath.empty() && folderPath.back() != '/') {
            folderPath += '/';
        }
        DIR *dir = opendir(folderPath.c_str());
        if (dir != nullptr) {
            struct dirent *entry;
            std::vector<std::string> filenames;

            while ((entry = readdir(dir)) != nullptr) {
                if (entry->d_name[0] == '.') {
                    continue;
                }
                filenames.push_back(folderPath + entry->d_name);
            }
            closedir(dir);
            std::sort(filenames.begin(), filenames.end());

            for (const auto &filename : filenames) {
                if (i >= maxFileNum) {
                    break;
                }
                filename.copy(fileCtxList.fileList[i].fileName, DSS_MAX_FILE_PATH_LEN - 1);
                fileCtxList.fileList[i].fileName[DSS_MAX_FILE_PATH_LEN - 1] = '\0';
                i++;
            }
        } else {
            UDX_ERR("error: cannot open %s", folderPath.c_str());
        }
    }

    if (i == 0) {
        UDX_ERR("error: no file found\n");
        return -1;
    }

    fileCtxList.num = i;

    return 0;
}

int doIoctlSuitable(int fd)
{
    auto ret = ioctl(fd, HMFS_IOC_IS_DPA_SUITABLE);
    if (ret) {
        UDX_ERR("ioctl fd: %d, errno: %d, error: %s", fd, errno, strerror(errno));
    }
    return ret;
}

int doIoctlSuitable(std::string &path)
{
    auto fd = open(path.c_str(), O_RDONLY, 0);
    if (fd < 0) {
        UDX_ERR("open errno: %d, error: %s", errno, strerror(errno));
        return -1;
    }
    auto ret = doIoctlSuitable(fd);
    close(fd);
    return ret;
}

int doIoctlSentCheck(int fd)
{
    UDX_INFO("[doIoctlSentCheck] ioctl HMFS_IOC_DPA_FILE_CHECK");
    auto ret = ioctl(fd, HMFS_IOC_DPA_FILE_CHECK);
    if (ret) {
        UDX_ERR("ioctl fd: %d, errno: %d, error: %s", fd, errno, strerror(errno));
    }
    return ret;
}

int doIoctlSentCheck(std::string &path)
{
    UDX_INFO("[doIoctlSentCheck] open");
    auto fd = open(path.c_str(), O_RDONLY, 0);
    if (fd < 0) {
        UDX_ERR("open errno: %d, error: %s", errno, strerror(errno));
        return -1;
    }
    auto ret = doIoctlSentCheck(fd);
    close(fd);
    return ret;
}

int doIoctlRecvCheck(int fd)
{
    UDX_INFO("[doIoctlRecvCheck] HMFS_IOC_DPA_RECV_CHECK");
    auto ret = ioctl(fd, HMFS_IOC_DPA_RECV_CHECK);
    if (ret) {
        UDX_ERR("ioctl fd: %d, errno: %d, error: %s", fd, errno, strerror(errno));
    }
    return ret;
}

int doIoctlRecvCheck(std::string &path)
{
    UDX_INFO("[doIoctlRecvCheck] open");
    auto fd = open(path.c_str(), O_RDONLY, 0);
    if (fd < 0) {
        UDX_ERR("open errno: %d, error: %s", errno, strerror(errno));
        return -1;
    }
    auto ret = doIoctlRecvCheck(fd);
    close(fd);
    return ret;
}

int OpenFile(std::string &path, bool isClient)
{
    UDX_INFO("[OpenFile] path: %s", path.c_str());
    auto fd = open(path.c_str(), O_RDWR | O_CREAT, DEMO_FILE_MODE);
    if (fd < 0) {
        UDX_ERR("open errno: %d, error: %s", errno, strerror(errno));
        doIoctlRecvCheck(path);
        doIoctlSentCheck(path);
        UDX_ERR("retry to open\n");
        fd = open(path.c_str(), O_RDWR | O_CREAT, DEMO_FILE_MODE);
        if (fd < 0) {
            UDX_ERR("retry open errno: %d, error: %s", errno, strerror(errno));
            return -1;
        }
    }

    if (isClient) {
        auto ret = doIoctlSuitable(fd);
        if (ret) {
            close(fd);
            return ret;
        }
    }
    UDX_INFO("[OpenFile] fd: %d", fd);
    return fd;
}

int64_t GetFileSize(int fd)
{
    int64_t size = lseek(fd, 0, SEEK_END);
    if (size < 0) {
        size = 0;
    }
    return size;
}

void CloseFile(int fd, bool isClient)
{
    if (isClient) {
        doIoctlSentCheck(fd);
    } else {
        doIoctlRecvCheck(fd);
    }
    close(fd);
}

void DeinitFileList(UdxFileCtxList &fileCtxList, int count, bool isClient)
{
    for (int i = 0; i < count; i++) {
        CloseFile(fileCtxList.fileList[i].fd, isClient);
    }
    fileCtxList.num = 0;
}

void DeinitFileList(UdxFileCtxList &fileCtxList, bool isClient)
{
    for (int i = 0; i < fileCtxList.num; i++) {
        CloseFile(fileCtxList.fileList[i].fd, isClient);
    }
    fileCtxList.num = 0;
    UDX_INFO("[DeinitFileList] CloseFile");
}

int InitFileList(UdxFileCtxList &fileCtxList, int transId, bool isClient)
{
    fileCtxList.nsid = 1;
    fileCtxList.pid = getpid();
    fileCtxList.transId = transId;
    for (int i = 0; i < fileCtxList.num; i++) {
        std::string filename = std::string(fileCtxList.fileList[i].fileName);
        int fd = OpenFile(filename, isClient);
        if (fd < 0) {
            UDX_ERR("open %s fail, for %s", filename.c_str(), strerror(errno));
            DeinitFileList(fileCtxList, i, isClient);
            return -1;
        }
        fileCtxList.fileList[i].fd = fd;
        fileCtxList.fileList[i].fileSize = GetFileSize(fd);
        UDX_INFO("file-fd: %d, file-size: %ld, filename: %s", fd, GetFileSize(fd), filename.c_str());
        fileCtxList.fileList[i].fileId = i;
    }
    return 0;
}

int DssListener(int32_t sessionId, UdxDssMsg *msg, uint32_t len)
{
    switch (msg->msgType) {
        case UDX_TRANS_MSG_FILE_SEND_DATA:
            UDX_INFO("UDX_TRANS_MSG_FILE_SEND_DATA: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_FILE_LIST_RECEIVED:
            UDX_INFO("UDX_TRANS_MSG_FILE_LIST_RECEIVED: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_FILE_RECEIVED:
            UDX_INFO("UDX_TRANS_MSG_FILE_RECEIVED: msg->transId: %d", msg->transId);
            g_needExit = true;
            break;
        case UDX_TRANS_MSG_FILE_RECEIVE_FAIL:
            UDX_INFO("UDX_TRANS_MSG_FILE_RECEIVE_FAIL: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_FILE_RECEIVED_TO_FAIL:
            UDX_INFO("UDX_TRANS_MSG_FILE_RECEIVED_TO_FAIL: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_FILE_SENT:
            UDX_INFO("UDX_TRANS_MSG_FILE_SENT: msg->transId: %d", msg->transId);
            sleep(WAIT_AFTER_SENT_SECONDS);
            g_needExit = true;
            break;
        case UDX_TRANS_MSG_FILE_SEND_FAIL:
            UDX_INFO("UDX_TRANS_MSG_FILE_SEND_FAIL: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_IN_PROGRESS:
            UDX_INFO("UDX_TRANS_MSG_IN_PROGRESS: msg->transId: %d", msg->transId);
            break;
        case UDX_TRANS_MSG_FILE_SEND_ACK:
            UDX_INFO("DssRecvListener session: %d, msg transid: %d, len : %u", sessionId, msg->transId, len);
            UDX_INFO("DssRecvListener type: 0x%x, sendBytes: %ld, totalBytes: %ld, errorCode: %d", msg->msgType,
                msg->sendBytes, msg->totalBytes, msg->errorCode);
            break;
        case UDX_TRANS_MSG_LINK_OFFLOAD:
            g_linkOffload = 1;
            UDX_INFO("UDX_TRANS_MSG_LINK_OFFLOAD");
            break;
        default:
            break;
    }

    return 0;
}

static void HandleSignal(int signo)
{
    std::string str = "get signal(signo = " + std::to_string(signo) + "), is about to exit.\n";
    fflush(stdout);
    g_needExit = true;
    g_linkOffload = 1;
}

static void RegSignalHandler()
{
    (void)signal(SIGINT, HandleSignal);
}

int doClientJob(ArgsMap &args_map)
{
    struct sockaddr_in srvAddr;
    ParseSrvAddr(args_map, srvAddr);
    int32_t sessionId = 1;

    if (UdxDssStartClient(sessionId, &srvAddr, sizeof(srvAddr), NULL, 0)) {
        UDX_ERR("UdxDssStartClient failed\n");
        return -1;
    }

    UdxDssRegisterSendListener(sessionId, DssListener);

    auto fileCtx = std::make_unique<UdxFileCtxList>();
    if (ParseFileList(args_map, *fileCtx)) {
        UDX_ERR("Parse File List failed\n");
        return -1;
    }

    InitFileList(*fileCtx, 0, true);

    if (UdxDssSendFiles(sessionId, fileCtx.get(), sizeof(UdxFileCtxList))) {
        UDX_ERR("UdxDssSendFiles failed\n");
        return -1;
    }

    while (!g_needExit) {
        sleep(1);
    }

    DeinitFileList(*fileCtx, true);

    return 0;
}

int outputSport(ArgsMap &args_map, unsigned short sport)
{
    if (!args_map.count("output")) {
        UDX_ERR("no output");
        return -1;
    }

    auto output = args_map["output"][0];

    std::ofstream ofs(output, std::ios::binary);

    if (!ofs) {
        UDX_ERR("cannot open %s", output.c_str());
        return -1;
    }

    ofs << std::to_string(ntohs(sport));
    if (!ofs) {
        UDX_ERR("write %s failed", output.c_str());
        return -1;
    }

    return 0;
}

int doServerJob(ArgsMap &args_map)
{
    struct sockaddr_in srvAddr;
    ParseSrvAddr(args_map, srvAddr);
    int32_t sessionId = 1;

    if (UdxDssStartServer(sessionId, &srvAddr, sizeof(srvAddr), NULL, 0)) {
        UDX_ERR("UdxDssStartServer failed\n");
        return -1;
    }

    outputSport(args_map, srvAddr.sin_port);

    UdxDssRegisterRecvListener(sessionId, DssListener);

    while (!g_linkOffload) {
        sleep(1);
    }

    auto fileCtx = std::make_unique<UdxFileCtxList>();
    if (ParseFileList(args_map, *fileCtx)) {
        UDX_ERR("ParseFileList failed\n");
        return -1;
    }
    InitFileList(*fileCtx, 0, false);

    if (UdxDssRecvFiles(sessionId, fileCtx.get(), sizeof(UdxFileCtxList))) {
        UDX_ERR("UdxDssRecvFiles failed\n");
        return -1;
    }

    while (!g_needExit) {
        sleep(1);
    }

    DeinitFileList(*fileCtx, false);

    return 0;
}

int main(int argc, char *argv[])
{
    RegSignalHandler();

    std::vector<std::string_view> args(argv + 1, argv + argc);

    auto args_map = parse_args(args);
    if (args_map.count("client")) {
        return doClientJob(args_map);
    } else {
        return doServerJob(args_map);
    }

    return -EXIT_FAILURE;
}