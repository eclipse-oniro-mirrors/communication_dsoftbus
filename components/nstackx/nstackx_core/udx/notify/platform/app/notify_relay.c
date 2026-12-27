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
#include "notify_relay.h"
#include "notify_proxy_if.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <securec.h>
#include "plat/os_layer.h"
#include "notify_path_mgr.h"
#include "udx_log.h"
#undef LOG_TAG
#define LOG_TAG "UDX_NOTIFY"

// Device path
#define NOTIFY_DEVICE_PATH "/dev/udx_service"
#define NOTIFY_SERVICE_NAME "udx_notify"

// Global file descriptor for the device
struct udx_ioctl_base {
    unsigned int type;
    unsigned int size;
};
struct udx_service_alloc_channel {
    struct udx_ioctl_base base;
    char name[32];
};
#define UDX_CHANNEL_ALLOC 1
#define UDX_IOCTL_ADD_SERVICE 2
#define UDX_IOCTL_ADD_PARAMS 3

static int g_notify_fd = -1;
static pthread_t relayListenThread = 0;
static int listening = 0;
static int wakeUpEvFd = 0;
static int get_relay_fd(void)
{
    if (g_notify_fd > 0) {
        return g_notify_fd;  // Already opened
    }

    int dev_fd = open(NOTIFY_DEVICE_PATH, O_RDWR);
    if (dev_fd < 0) {
        UDX_INFO("open " NOTIFY_DEVICE_PATH " failed for:%d", errno);
        return -1;
    }

    struct udx_service_alloc_channel cmd;
    if (memset_s(&cmd, sizeof(cmd), 0, sizeof(cmd))) {
        UDX_ERR("memset cmd failed");
        close(dev_fd);
        return -1;
    }

    cmd.base.type = UDX_CHANNEL_ALLOC;
    cmd.base.size = sizeof(cmd);
    memcpy_s(cmd.name, sizeof(cmd.name), NOTIFY_SERVICE_NAME, sizeof(NOTIFY_SERVICE_NAME));
    g_notify_fd = ioctl(dev_fd, UDX_CHANNEL_ALLOC, &cmd);
    if (g_notify_fd < 0) {
        UDX_ERR("ioctl UDX_CHANNEL_ALLOC failed, erron:%d", errno);
    }

    close(dev_fd);
    return g_notify_fd;
}

int AddFdToEpollRead(int epollFd, int fd)
{
    // 给fd添加 `O_NONBLOCK` 使 `read` 非阻塞
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        UDX_ERR("fcntl %d F_GETFL failed", fd);
        return -1;
    }

    if (fcntl(fd, F_SETFL, (unsigned int)(flags) | O_NONBLOCK) < 0) {
        UDX_ERR("fcntl %d F_SETFL failed", fd);
        return -1;
    }
    // add fd to epoll
    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.fd = fd;
    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        UDX_ERR("epoll_ctl fd:%d, errno: %s", epollFd, strerror(errno));
        return -1;
    }
    return 0;
}

void OnRelayEvent(int relayFd)
{
    notify_event_t event;
    while (read(relayFd, &event, sizeof(event)) == sizeof(event)) {
        if (notify(&event.sender_id, &event)) {
            UDX_ERR("notify failed");
            continue;
        }
    }
}

#define EPOLL_FD_NUM 2
void *RelayListenLoop(void *arg)
{
    UDX_INFO("Enter relay listen loop...");
    int epollFd = epoll_create1(0);
    if (epollFd == -1) {
        UDX_ERR("epoll_create1, errno: %s", strerror(errno));
        return NULL;
    }

    if (AddFdToEpollRead(epollFd, get_relay_fd()) || AddFdToEpollRead(epollFd, wakeUpEvFd)) {
        close(epollFd);
        return NULL;
    }

    struct epoll_event events[EPOLL_FD_NUM];
    while (listening) {
        int numEvents = epoll_wait(epollFd, events, EPOLL_FD_NUM, -1);
        if (numEvents < 0) {
            UDX_ERR("epoll_wait error, reason: %s", strerror(errno));
            break;
        } else if (numEvents == 0) {
            continue;
        }
        for (int i = 0; i < numEvents; ++i) {
            if (events[i].data.fd == wakeUpEvFd) {
                uint64_t val;
                read(wakeUpEvFd, &val, sizeof(val));
                UDX_INFO("receive self wakeUpEvFd:%d, val:%lu, thread exit", wakeUpEvFd, val);
                break;
            }
            if (events[i].events & EPOLLERR) {
                UDX_ERR("fatal error on fd:%d", events[i].data.fd);
            }
            if (events[i].events & EPOLLIN) {
                int fd = events[i].data.fd;
                OnRelayEvent(fd);
            }
        }
    }
    close(epollFd);
    UDX_INFO("Exit relay listen loop...");
    return NULL;
}

int StartRelayListenLoop()
{
    if (listening) {
        UDX_INFO("Already listend relay");
        return -1;
    }
    listening = 1;
    wakeUpEvFd = eventfd(0, EFD_NONBLOCK);
    if (wakeUpEvFd == -1) {
        UDX_ERR("create eventFd failed");
        return -1;
    }
    if (pthread_create(&relayListenThread, NULL, RelayListenLoop, NULL) != 0) {
        UDX_ERR("relay listen thread create failed");
        return -1;
    }
    return 0;
}

void StopRelayListenLoop()
{
    if (!listening) {
        return;
    }
    listening = 0;
    uint64_t val = 1;
    write(wakeUpEvFd, &val, sizeof(val));
    pthread_join(relayListenThread, NULL);
}

// Helper function to close device if opened
static void close_notify_service(void)
{
    if (g_notify_fd >= 0) {
        close(g_notify_fd);
        g_notify_fd = -1;
    }
}

typedef struct {
    relay_trans trans;
    char data_buf[sizeof(notify_path_req) + MAX_EXTENSION_SIZE];
} trans_with_buf;

#define MAX_RESP_BUF_SIZE 512
static int32_t notify_relay_get_path_arr(notify_path_req *req)
{
    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_ERR("open relay fd failed");
        return -1;
    }
    trans_with_buf trans = {{
                                {GET_PATH_ARR, sizeof(notify_path_req), {0}},
                                {0, sizeof(notify_path_req) + MAX_EXTENSION_SIZE, 0},
                            },
        {0}};
    if (memcpy_s(&trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), (char *)(req), sizeof(notify_path_req)) !=
        EOK) {
        return -1;
    }

    UDX_INFO("[%s] req->idx=%d", __FUNCTION__, req->idx);

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }

    // todo:从data_buf里拷贝回req的地址
    return trans.trans.resp.return_code;
}

static int32_t notify_relay_register_instance(notify_id_t *instance_id)
{
    if (!instance_id) {
        return -1;
    }

    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_ERR("open relay fd failed");
        return -1;
    }

    trans_with_buf trans = {{
                                {REGISTER_INSTANCE, sizeof(notify_id_t), {0}},
                                {0, 0, 0},
                            },
        {0}};
    if (memcpy_s(
            &trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), (char *)(instance_id), sizeof(notify_id_t)) !=
        EOK) {
        return -1;
    }

    UDX_INFO("[%s] instance_id=(%u, %d, %u)",
        __FUNCTION__,
        instance_id->core_id,
        instance_id->pid,
        instance_id->instance_id);

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }
    return trans.trans.resp.return_code;  // Success
}

// Implementation of unregister_instance
static int notify_relay_unregister_instance(notify_id_t *instance_id)
{
    if (!instance_id) {
        return -1;
    }

    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_ERR("[%s] open relay fd failed", __FUNCTION__);
        return -1;
    }

    UDX_INFO("[%s] instance_id (%u, %d, %u)",
        __FUNCTION__,
        instance_id->core_id,
        instance_id->pid,
        instance_id->instance_id);

    trans_with_buf trans = {{
                                {UNREGISTER_INSTANCE, sizeof(notify_id_t), {0}},
                                {0, 0, 0},
                            },
        {0}};
    if (memcpy_s(
            &trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), (char *)(instance_id), sizeof(notify_id_t)) !=
        EOK) {
        return -1;
    }

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }
    return trans.trans.resp.return_code;  // Success
}

// Implementation of link_instance
static int32_t notify_relay_link_instance(link_req_t *link_req)
{
    if (!link_req) {
        return -1;
    }

    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_ERR("open relay fd failed");
        return -1;
    }

    UDX_INFO("[%s] (%u, %d, %u) link (%u, %d, %u), path_type: %d",
        __FUNCTION__,
        link_req->id1.core_id,
        link_req->id1.pid,
        link_req->id1.instance_id,
        link_req->id2.core_id,
        link_req->id2.pid,
        link_req->id2.instance_id,
        link_req->type);

    trans_with_buf trans = {{
                                {LINK_INSTANCE, sizeof(link_req_t), {0}},
                                {0, 0, 0},
                            },
        {0}};
    if (memcpy_s(&trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), (char *)(link_req), sizeof(link_req_t)) !=
        EOK) {
        return -1;
    }

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }
    return trans.trans.resp.return_code;  // Success
}

// Implementation of unlink_instance
static int notify_relay_unlink_instance(unlink_req_t *unlink_req)
{
    if (!unlink_req) {
        return -1;
    }

    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_ERR("[%s] open relay fd failed", __FUNCTION__);
        return -1;
    }

    UDX_INFO("[%s] (%u, %d, %u) unlink (%u, %d, %u)",
        __FUNCTION__,
        unlink_req->id1.core_id,
        unlink_req->id1.pid,
        unlink_req->id1.instance_id,
        unlink_req->id2.core_id,
        unlink_req->id2.pid,
        unlink_req->id2.instance_id);

    trans_with_buf trans = {{
                                {UNLINK_INSTANCE, sizeof(unlink_req_t), {0}},
                                {0, 0, 0},
                            },
        {0}};
    if (memcpy_s(
            &trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), (char *)(unlink_req), sizeof(unlink_req_t)) !=
        EOK) {
        return -1;
    }

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }
    return trans.trans.resp.return_code;  // Success
}

// Implementation of notify
static int32_t notify_relay_notify(notify_event_t *event)
{
    if (!event) {
        UDX_ERR("event is not allowed to be NULL");
        return -1;
    }

    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        return -1;
    }

    trans_with_buf trans = {{
                                {NOTIFY_EVENT, sizeof(notify_event_t), {0}},
                                {0, 0, 0},
                            },
        {0}};
    memcpy_s(&trans.trans.req.data_buf, sizeof(trans.trans.req.data_buf), event, sizeof(notify_event_t));

    int ret = ioctl(relay_fd, 0, &trans);
    if (ret < 0) {
        UDX_ERR("[%s] ioctl failed, ret=%d", __FUNCTION__, ret);
        return ret;
    }
    return trans.trans.resp.return_code;  // Success
}

// Exported notify_relay structure
notify_relay g_notify_relay = {.get_path_arr = notify_relay_get_path_arr,
    .register_instance = notify_relay_register_instance,
    .unregister_instance = notify_relay_unregister_instance,
    .link_instance = notify_relay_link_instance,
    .unlink_instance = notify_relay_unlink_instance,
    .notify = notify_relay_notify};

int notify_relay_client_init()
{
    int relay_fd = get_relay_fd();
    if (relay_fd < 0) {
        UDX_INFO("[%s] open relay fd failed, not support relay", __FUNCTION__);
        return 0;
    }
    int ret = StartRelayListenLoop();
    if (ret) {
        UDX_ERR("StartRelayListenLoop failed");
        return ret;
    }
    return register_notify_relay(&g_notify_relay);
}

// Function to cleanup the relay system
void notify_relay_client_cleanup(void)
{
    close_notify_service();
    StopRelayListenLoop();
}