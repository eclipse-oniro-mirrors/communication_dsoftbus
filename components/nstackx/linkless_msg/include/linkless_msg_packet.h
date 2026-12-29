/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef LINKLESS_MSG_PACKET_H
#define LINKLESS_MSG_PACKET_H

#include <cstdint>
#include <vector>
#include "nstackx_struct.h"

namespace TongTu {
namespace LinklessMsg {

#define LINKLESS_PKT_TOTAL_LEN       1450
#define LINKLESS_PKT_PRE_HEAD_LEN    2    // totalLen + rsv + i + f
#define LINKLESS_PKT_MIN_HEAD_LEN    8
#define LINKLESS_PKT_MAX_HEAD_LEN    252
#define LINKLESS_PKT_MIN_PAYLOAD_LEN 1198 // LINKLESS_PKT_TOTAL_LEN - LINKLESS_PKT_MAX_HEAD_LEN
#define LINKLESS_PKT_MAX_PAYLOAD_LEN 1442 // LINKLESS_PKT_TOTAL_LEN - LINKLESS_PKT_MIN_HEAD_LEN
#define LINKLESS_VIRTUAL_PKT_LEN (32 * 1024)

typedef enum {
    LINKLESS_PACKET_TYPE_PULL_RSP = 0,
    LINKLESS_PACKET_TYPE_PUSH_REQ = 1,
    LINKLESS_PACKET_TYPE_PUSH_RSP = 2,
    LINKLESS_PACKET_TYPE_BROADCAST,
    LINKLESS_PACKET_TYPE_VIR_CTRL,
    LINKLESS_PACKET_TYPE_MAX,
} LinklessPacketType;

/**
 * @brief LINKLESS_MSG_PACKET_FORMAT
 *        totalLen: include ALL fields, max 1450 bytes
 *        rsv: not used yet
 *        i: stands for encryption key index
 *        f: stands for whether to perform encryption
 *        ver: version info, 0 for now
 *        flags: not used yet
 *        headLen: MAX available 252 bytes (6 bits to 63, times 4 cause unit is 4 bytes):
 *                 totalLen + rsv + i + f + ver + flags + headLen + msgType + appId + seqNum + options + padding(maybe)
 *                 MIN availalbe 8 bytes: totalLen + rsv + i + f + ver + flags + headLen + msgType + appId + seqNum
 *        msgType: see enum LinklessPacketType
 *        appId: application identity
 *        seqNum: sequence number of current packet
 *        options: optional field, assembled in TLV format
 *        padding: for alignment use, in 4 bytes
 *        payload: application data
 *                 max available: 1442 bytes (1450 - 8)
 *                 min available: 1198 bytes (1450 - 252)
 *
 *
 *   0               1               2               3
 *   0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7
 *  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 *  |     totalLen          |rsv|i|f| ver   |  flags    |  headLen  |
 *  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 *  ! msgType |       appId         |           seqNum              |
 *  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 *  !            options(tlv)       |       padding(4 bytes align)  |
 *  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 *  !                             payload                           |
 *  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 */

// @ LINKLESS_MSG_PACKET_FORMAT
typedef struct {
    uint8_t flags;
    uint8_t hdrLen;
    uint16_t totalLen;
    uint16_t msgType;
    uint16_t seqNum;
} __attribute__((packed)) LinklessPktHead;

#define LINKLESS_PKT_SET_VER(v_, ver_) ((v_) = ((v_) | ((ver_) << 4)))
#define LINKLESS_PKT_SET_FLAGS(v_, flags_) ((v_) = (((v_) & 0xf0) | ((flags_) & 0xf)))
#define LINKLESS_PKT_SET_MSGTYPE(v_, type_) ((v_) = (((v_) & 0x07ff) | ((type_) << 11)))
#define LINKLESS_PKT_SET_APPID(v_, appId_) ((v_) = (((v_) & 0xf800) | ((appId_) & 0x07ff)))

#define LINKLESS_PKT_GET_VER(v_) ((v_) >> 4)
#define LINKLESS_PKT_GET_FLAGS(v_) ((v_) & 0xf)
#define LINKLESS_PKT_GET_MSGTYPE(v_) ((v_) >> 11)
#define LINKLESS_PKT_GET_APPID(v_) ((v_) & 0x07ff)

// @ LINKLESS_MSG_PACKET_FORMAT
typedef struct {
    uint8_t version;
    uint8_t flags;
    uint8_t msgType;
    uint16_t appId;
    uint16_t seqNum;
    uint8_t flagsKeyIdx;
    uint8_t flagsEncrypt;
    std::vector<uint8_t> data;
} LinklessPkt;

class LinklessMsgPkt {
public:
    static void Pack(std::vector<uint8_t> &pkt, const LinklessPkt &wrapper);
    static int Unpack(LinklessPkt &pkt, uint8_t *data, uint32_t len);
};

} // end namespace LinklessMsg
} // end namespace TongTu

#endif