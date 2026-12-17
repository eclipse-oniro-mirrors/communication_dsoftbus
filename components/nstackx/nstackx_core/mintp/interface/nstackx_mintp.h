/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef __NSTACKX_MINTP_H__
#define __NSTACKX_MINTP_H__

#define IPPROTO_MINTP           200
#define SOL_MTP                 300

struct mtp_mac_addr {
    unsigned char addr[6];
    unsigned char pad[6]; /* the inet framework need size of addr >= 16 */
};

struct mtp_ip_addr {
    unsigned int addr;
    unsigned char pad[8]; /* the inet framework need size of addr >= 16 */
};

struct mtp_ip6_addr {
    unsigned int flowinfo; /* IPv6 flow information */
    unsigned char addr[16]; /* IPv6 address */
    unsigned int scope; /* IPv6 scope-id */
};

#define MTP_ADDR_TYPE_MAC 0
#define MTP_ADDR_TYPE_IPV4 1
#define MTP_ADDR_TYPE_IPV6 2
struct sockaddr_mtp {
    unsigned short sa_family;
    unsigned char port;
    unsigned char type;
    union {
        struct mtp_mac_addr mac;
        struct mtp_ip_addr ip;
        struct mtp_ip6_addr ip6;
    };
};

#ifdef WIN32
#if _MSC_VER > 1000
#pragma once
#endif

#include <winsock2.h>
#include <Windows.h>

#ifndef D2D_USER_COMMON_DEFS
#define D2D_USER_COMMON_DEFS

typedef struct __user_accept_para {
    unsigned long long   fd;
    struct sockaddr_mtp  addr;
    unsigned int         addrlen;
} user_accept_para;

// SOL_D2D option
#define D2D_INFO                0x10003
#define D2D_TOS                 0x10004
#define D2D_KEEPIDLE            0x10005
#define D2D_MAX_MSG_SIZE        0x10006

#define MTP_TOS                 D2D_TOS
#define MTP_KEEPIDLE            D2D_KEEPIDLE
#define MTP_MAX_MSG_SIZE        D2D_MAX_MSG_SIZE
#endif

#define WSAID_ACCEPT_D2D \
    {0x8a7e1aad, 0x3a08, 0x47e9, {0xa7, 0x17, 0x12, 0x5b, 0x44, 0x78, 0x74, 0x72}}

#define WSAID_ACCEPT_FINISH_D2D \
    {0xedd1433e, 0xeb9d, 0x402e, {0x9d, 0xf6, 0x1c, 0x9b, 0x08, 0xa6, 0x56, 0xf3}}

#define WSAID_CONNECT_D2D \
    {0xceeae960, 0xdac0, 0x45eb, {0xbb, 0x0b, 0x88, 0x50, 0xaa, 0x50, 0x9d, 0xd0}}

#define WSAID_CONNECT_FINISH_D2D \
    {0x50b45981, 0x0d44, 0x4513, {0x89, 0x68, 0x4d, 0x31, 0x1d, 0xd6, 0x2a, 0xef}}

#define WSAID_REGISTER_IOCP \
    {0xec8009aa, 0xee5e, 0x4249, {0xbb, 0x4f, 0xed, 0x37, 0x03, 0x42, 0xa9, 0x6b}}

typedef int(WSAAPI *LPFN_ACCEPT)(SOCKET s, OVERLAPPED *ov, user_accept_para *para);
typedef int(WSAAPI *LPFN_CONNECT)(SOCKET s, const struct sockaddr_mtp *name, OVERLAPPED *ov);
typedef int(WSAAPI *LPFN_ACCEPT_FINISH)(SOCKET s, const user_accept_para *para, DWORD bytes, SOCKET *result);
typedef int(WSAAPI *LPFN_CONNECT_FINISH)(SOCKET s, DWORD bytes);
typedef int(WSAAPI *LPFN_REGISTER_IOCP)(SOCKET s, OVERLAPPED *ov);
#else
#define MTP_TOS 1
#define MTP_KEEPIDLE 2
#define MTP_MAX_MSG_SIZE 3
#define MTP_D2D 4
#define MTP_STATS 5
#define MTP_CPU_ID 6
#define MTP_QDISC 7
#define MTP_CONG_CONFIG 8
#define MTP_SENDPAGE_MSG_SIZE 9
#define MTP_TRANS_TYPE 10
#define MTP_TIME_SYNC 11
#define MTP_MULTICAST 12

#define MAX_SNDBUF_MCAST (12 * 1024 * 1024)
#define MAX_RCVBUF_MCAST (16 * 1024 * 1024)

struct mtp_time_sync {
    uint8_t valid;
    int32_t offset;
};

struct mtp_sock_stat {
    uint32_t out_segs;
    uint32_t out_msgs;
    uint32_t out_segs_unfulfilled;
    uint32_t out_segs_retrans;
    uint32_t out_app_limit;
    uint32_t out_rwnd_limit;
    uint32_t out_cwnd_limit;
    uint32_t out_dev_limit;
    uint32_t out_dsq_limit;
    uint32_t out_dev_error;
    uint32_t in_acks;
    uint32_t cwnd_reduction;
    uint32_t cwnd_undo_reduction;
    uint32_t cwnd;
    uint32_t srtt;
    uint32_t limit_output_bytes;
    uint32_t rto_times;
    uint32_t rto_init;
    uint32_t rto_exit;
    uint64_t send_rate;
    uint32_t sk_wmem_queued;
    uint32_t sk_sndbuf;
    uint32_t snd_nxt;
    uint32_t packets_out;
    uint32_t sacked_out;
    uint32_t lost_out;
    uint32_t retrans_out;
};

#define MTP_CONG_AVOID_RATIO_MAX 16
struct mtp_cong_config {
    uint32_t init_cwnd; /* valid if positive */
    uint32_t cong_avoid_ratio; /* valid if positive */
};

#define MTP_MCAST_ROLE_SEND 1
#define MTP_MCAST_ROLE_RECV 2

#define MTP_MCAST_OPTYPE_INIT 1
#define MTP_MCAST_OPTYPE_ADD 2
#define MTP_MCAST_OPTYPE_DEL 3
#define MTP_MCAST_OPTYPE_QUERY 4
struct mtp_multicast {
    uint8_t op_type; // init multicast, add mcast member, delete mcast membert
    uint8_t role; /* MTP_MCAST_ROLE_SEND or MTP_MCAST_ROLE_RECV */
    uint8_t mcast_id;
    struct sockaddr_mtp mcast_addr;
    struct sockaddr_mtp addr;
    //mintp notify del ok
};

#endif

#endif // __NSTACKX_MINTP_H__
