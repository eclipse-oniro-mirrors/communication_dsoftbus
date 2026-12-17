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

#include <cstdio>
#include <cstdlib>
#include <csignal>
#include <unistd.h>
#include <cstring>
#include <securec.h>
#include "notify_proxy_cpp.h"
#include "notify_proxy_impl.h"

#include <iostream>
#include <fstream>
#include <string>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/syscall.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>

#include <sys/eventfd.h>
#include <thread>
#include <chrono>
#include <vector>

#define UDX_SERVICE_PATH "/dev/udx_service"
#define MAX_EVENTS 6
#define UDX_CHANNEL_ALLOC 1

extern "C" {
    int get_relay_fd(void);
}

class MsgReader {
private:
    int fd_;
    const size_t bufSize = 1024;

public:
    MsgReader() : fd_(-1)
    {
        fd_ = open(UDX_SERVICE_PATH, O_RDONLY);
        if (fd_ < 0) {
            udx_notify_print("open [%s] fail\n", UDX_SERVICE_PATH);
        } else {
            udx_notify_print("open [%s] succ\n", UDX_SERVICE_PATH);
        }
    }

    ~MsgReader()
    {
        if (fd_ != -1) {
            close(fd_);
            udx_notify_print("close [%s] succ\n", UDX_SERVICE_PATH);
        }
    }

    MsgReader(const MsgReader&) = delete;
    MsgReader& operator=(const MsgReader&) = delete;

    bool readMessage()
    {
        char buf[bufSize];
        if (memset_s(buf, sizeof(buf), 0, bufSize) != EOK) {
            return false;
        }

        int n = read(fd_, buf, bufSize - 1);
        if (n < 0) {
            if (errno == EINTR) {
                return readMessage();
            }
            udx_notify_print("read fail, n=%d, errno=%d, error message=%s\n", n, errno, strerror(errno));
            
            return false;
        } else if (n == 0) {
            udx_notify_print("read nothing\n");
            return false;
        }
        udx_notify_print("read msg is: %s, len=%d\n", buf, n);

        return true;
    }

    void run()
    {
        while (readMessage()) {}
    }
};

struct UdxIoctlBase {
    unsigned int type;
    unsigned int size;
};
struct UdxServiceAllocChannel {
    struct UdxIoctlBase base;
    char name[32];
};

class DeviceMonitor {
private:
    int efd_;          // eventfd 文件描述符
    int devFd_;       // 设备节点文件描述符
    int epollFd_;     // epoll 文件描述符
    const size_t bufSize = 1024;

public:
    DeviceMonitor() : efd_(-1), devFd_(-1), epollFd_(-1)
    {
        efd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if (efd_ == -1) {
            udx_notify_print("create eventfd fail\n");
        } else {
            udx_notify_print("create eventfd succ\n");
        }

        devFd_ = get_relay_fd();

        epollFd_ = epoll_create1(0);
        if (epollFd_ == -1) {
            close(efd_);
            efd_ = -1;
            close(devFd_);
            devFd_ = -1;
            udx_notify_print("create epoll fail\n");
        } else {
            udx_notify_print("create epoll succ\n");
        }

        struct epoll_event devEvent;
        devEvent.events = EPOLLIN;
        devEvent.data.fd = devFd_;

        int flags = fcntl(devFd_, F_GETFL, 0);
        if (flags < 0) {
            udx_notify_print("fcntl F_GETFL fail\n");
        } else {
            udx_notify_print("fcntl F_GETFL succ\n");
        }

        if (fcntl(devFd_, F_SETFL, flags | O_NONBLOCK) < 0) {
            udx_notify_print("fcntl F_SETFL fail\n");
        } else {
            udx_notify_print("fcntl F_SETFL succ\n");
        }

        if (epoll_ctl(epollFd_, EPOLL_CTL_ADD, devFd_, &devEvent) == -1) {
            close(devFd_);
            devFd_ = -1;
            udx_notify_print("[epoll] add dev_fd fail\n");
        } else {
            udx_notify_print("[epoll] add dev_fd succ\n");
        }
    }

    ~DeviceMonitor()
    {
        cleanup();
    }

    DeviceMonitor(const DeviceMonitor&) = delete;
    DeviceMonitor& operator=(const DeviceMonitor&) = delete;

    int32_t GetChannelFd()
    {
        int fd = open(UDX_SERVICE_PATH, O_RDWR);
        if (fd < 0) {
            udx_notify_print("open [%s] fail\n", UDX_SERVICE_PATH);
            return -1;
        } else {
            udx_notify_print("open [%s] succ\n", UDX_SERVICE_PATH);
        }

        std::string filterType = "udx_notify";
        struct UdxServiceAllocChannel cmd;
        if (memset_s(&cmd, sizeof(cmd), 0, sizeof(cmd)) != EOK) {
            close(fd);
            return -1;
        }

        cmd.base.type = UDX_CHANNEL_ALLOC;
        cmd.base.size = sizeof(cmd);
        if (memcpy_s(cmd.name, sizeof(cmd.name), filterType.c_str(), filterType.size()) != EOK) {
            close(fd);
            return -1;
        }

        int channel = ioctl(fd, UDX_CHANNEL_ALLOC, &cmd);
        if (channel < 0) {
            udx_notify_print("service ioctl fail, errno=%d, error message=%s\n", errno, strerror(errno));
            close(fd);
            return -1;
        }
        close(fd);
        udx_notify_print("service ioctl succ, channel=%d\n", channel);
        return channel;
    }

    void monitorLoop()
    {
        udx_notify_print("[%s] start\n", __FUNCTION__);
        std::vector<struct epoll_event> events(MAX_EVENTS);

        bool isMonitoring = true;
        while (isMonitoring) {
            udx_notify_print("epoll_wait start\n");
            int nfds = epoll_wait(epollFd_, events.data(), MAX_EVENTS, -1);
            udx_notify_print("epoll_wait finish\n");
            if (nfds <= 0) {
                if (errno == EINTR) {
                    continue;
                }
                udx_notify_print("epoll_wait fail, errno=%d, error message=%s\n", errno, strerror(errno));
                isMonitoring = false;
                continue;
            }
            udx_notify_print("nfds=%d\n", nfds);

            for (int i = 0; i < nfds; ++i) {
                udx_notify_print("data.fd:%d, event:%d\n", events[i].data.fd, events[i].events);
                if (events[i].events & EPOLLERR) {
                    udx_notify_print("fatal error on fd:%d\n", events[i].data.fd);
                }
                if (events[i].data.fd == devFd_ && (events[i].events & EPOLLIN)) {
                    char buf[bufSize];
                    ssize_t n = read(devFd_, buf, bufSize - 1);
                    if (n < 0) {
                        udx_notify_print("size=%zd\n", n);
                        if (errno != EAGAIN && errno != EWOULDBLOCK) {
                            udx_notify_print("read dev_fd fail, errno=%d, error message=%s\n", errno, strerror(errno));
                        }
                        continue;
                    } else if (n == 0) {
                        udx_notify_print("read dev_fd fail, n == 0\n");
                        continue;
                    }

                    notify_event_t *event = (notify_event_t *)buf;
                    if (!event) {
                        udx_notify_print("[read] event=>buf fail\n");
                    } else {
                        udx_notify_print("[read] [%s] sender:(%d, %d, %d), receiver:(%d, %d, %d), \
                            event_type:(%d), event_data:(%s)\n", __FUNCTION__,
                            event->sender_id.core_id, event->sender_id.pid, event->sender_id.instance_id,
                            event->receiver_id.core_id, event->receiver_id.pid, event->receiver_id.instance_id,
                            event->event_type, event->event_data);
                        udx_notify_print("[read] size=%zd\n", n);
                    }
                }
            }
        }
        cleanup();
    }

private:
    void cleanup()
    {
        if (epollFd_ != -1) {
            close(epollFd_);
            epollFd_ = -1;
        }
        if (devFd_ != -1) {
            close(devFd_);
            devFd_ = -1;
        }
        if (efd_ != -1) {
            close(efd_);
            efd_ = -1;
        }
        udx_notify_print("[%s] succ\n", __FUNCTION__);
    }
};

constexpr int MOCK_CHANNEL_ID = 1234;

static notify_path_t *MockInit(path_callback_func callback, void *user_data)
{
    int extSize = 2;
    notify_path_t* path = (notify_path_t*)malloc(sizeof(notify_path_t) + sizeof(uint8_t) * extSize);
    if (path == NULL) {
        udx_notify_print("dmi path malloc failed\n");
        return nullptr;
    }
    
    path->info_size = sizeof(notify_path_t) + sizeof(uint8_t) * extSize;
    path->type = FUNCTION_CALL;
    path->channel_id = MOCK_CHANNEL_ID;

    uint8_t extension[2] = {0};
    if (memcpy_s(path->extension, sizeof(uint8_t) * extSize, extension, sizeof(extension)) != EOK) {
        free(path);
        return nullptr;
    }
    return path;
}

static void MockDeinit(notify_path_t* path)
{
    free(path);
}

static void MockSendMessage(char *msg, uint32_t len)
{
    udx_notify_print("mock_send_msg called\n");
    udx_notify_print("msg: %s\n", msg);
    udx_notify_print("len: %d\n", len);
    udx_notify_print("mock_send_msg end\n");
}

static path_type MockGetPathType()
{
    return FUNCTION_CALL;
}

int main(int argc, char *argv[])
{
    notify_path_if mock_npi = {
        .init = MockInit,
        .deinit = MockDeinit,
        .send_msg = MockSendMessage,
        .get_path_type = MockGetPathType,
    };

    int32_t ret = register_notify_path(&mock_npi);
    if (ret != 0) {
        udx_notify_print("register_notify_path failed\n");
        return -1;
    }

    std::unique_ptr<NotifyInstance> instance1;
    instance1 = NotifyInstance::CreateInstance([](notify_event_t* event) {
        udx_notify_print("[test_cpp] event_data is: %s\n", event->event_data);
    });

    udx_notify_print("pid: %d, core_id: %d, instance_id: %d\n",
        instance1->GetNotifyInfo()->id.pid,
        instance1->GetNotifyInfo()->id.core_id,
        instance1->GetNotifyInfo()->id.instance_id);

    notify_info_t pInfo = {
        .id = {
            .pid = 8888,
            .core_id = 2,
            .instance_id = 0,
        },
        .path_cnt = 0,
        .path = NULL,
    };

    if (!instance1->LinkInfoTo(&pInfo)) {
        udx_notify_print("Fail instance1 Link instance2!\n");
        return -1;
    }
    udx_notify_print("Succ instance1 Link instance2!\n");

    notify_event_t m_event = {
        .sender_id = instance1->GetNotifyInfo()->id,
        .receiver_id = pInfo.id,
        .event_type = 100,
        .event_data = "hello ins2",
    };
    if (!instance1->Notify(&m_event)) {
        udx_notify_print("Fail to Notify!\n");
        return -1;
    }
    udx_notify_print("Succ to Notify!\n");

    DeviceMonitor monitor;
    monitor.monitorLoop();

    return 0;
}
