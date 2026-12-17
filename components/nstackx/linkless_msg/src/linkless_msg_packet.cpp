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

#include "linkless_msg_packet.h"
#include <arpa/inet.h>
#include <memory>
#include "securec.h"
#include "nstackx_struct.h"
#include "linkless_msg_log.h"

namespace TongTu {
namespace LinklessMsg {

static bool CheckPackPayload(uint8_t msgType, size_t payloadLen)
{
    switch (msgType) {
        case LINKLESS_PACKET_TYPE_PUSH_REQ: // 仅 PUSH REQ 不需要携带数据
            if (payloadLen != 0) {
                LMLOGE("packet len should be 0 under push req, current: %zu", payloadLen);
                return false;
            }
            break;
        case LINKLESS_PACKET_TYPE_PULL_RSP:
        case LINKLESS_PACKET_TYPE_PUSH_RSP:
            if (payloadLen == 0 || payloadLen > LINKLESS_PKT_MAX_PAYLOAD_LEN) {
                LMLOGE("invalid payload len %zu", payloadLen);
                return false;
            }
            break;
        case LINKLESS_PACKET_TYPE_BROADCAST:
            if (payloadLen > LINKLESS_VIRTUAL_PKT_LEN) {
                LMLOGE("invalid payload len %zu", payloadLen);
                return false;
            }
            break;
        default:
            LMLOGE("invalid packet msg type: %hhu, len: %zu", msgType, payloadLen);
            return false;
    }

    return true;
}

static bool CheckUnpackHeadLen(uint16_t msgType, uint32_t msgLen, uint16_t pktTotalLen, uint16_t pktHeadLen)
{
    if (msgLen != pktTotalLen || pktHeadLen < LINKLESS_PKT_MIN_HEAD_LEN || pktHeadLen > LINKLESS_PKT_MAX_HEAD_LEN) {
        return false;
    }

    if (msgType == LINKLESS_PACKET_TYPE_PUSH_REQ) {
        if (msgLen != LINKLESS_PKT_MIN_HEAD_LEN || pktHeadLen != LINKLESS_PKT_MIN_HEAD_LEN) {
            return false;
        }
    } else if (msgType == LINKLESS_PACKET_TYPE_BROADCAST) {
        if (pktTotalLen < pktHeadLen || pktTotalLen >= LINKLESS_VIRTUAL_PKT_LEN) {
            return false;
        }
    } else {
        if (msgLen == LINKLESS_PKT_MIN_HEAD_LEN || pktTotalLen <= pktHeadLen) {
            return false;
        }
    }

    return true;
}

int LinklessMsgPkt::Unpack(LinklessPkt &pkt, uint8_t *data, uint32_t len)
{
    if (len < sizeof(LinklessPktHead) || len > LINKLESS_VIRTUAL_PKT_LEN) {
        LMLOGE("invalid pkt, len %u", len);
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    LinklessPktHead hdr = {};
    (void)memcpy_s(&hdr, sizeof(hdr), data, sizeof(hdr));
    hdr.totalLen = ntohs(hdr.totalLen);
    hdr.msgType = ntohs(hdr.msgType);
    hdr.seqNum = ntohs(hdr.seqNum);

    if (hdr.hdrLen < sizeof(hdr) || hdr.hdrLen > hdr.totalLen || hdr.totalLen > LINKLESS_VIRTUAL_PKT_LEN) {
        LMLOGE("invalid len, hdr len: %hu, total len: %hu",
            hdr.hdrLen, hdr.totalLen);
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    uint16_t msgType = LINKLESS_PKT_GET_MSGTYPE(hdr.msgType);
    uint16_t appId = LINKLESS_PKT_GET_APPID(hdr.msgType);
    if (msgType >= LINKLESS_PACKET_TYPE_MAX) {
        LMLOGE("invalid packet msg type: %hu", msgType);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }
    if (!CheckUnpackHeadLen(msgType, len, hdr.totalLen, hdr.hdrLen)) {
        LMLOGE("invalid packet, msg type: %hu, msg len: %u, total len: %hu, head len: %hu",
            msgType, len, hdr.totalLen, hdr.hdrLen);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }
    if (appId >= LINKLESS_APP_MAX) {
        LMLOGE("invalid packet, app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    pkt.version = LINKLESS_PKT_GET_VER(hdr.flags);
    pkt.flags = LINKLESS_PKT_GET_FLAGS(hdr.flags);
    pkt.msgType = msgType;
    pkt.appId = appId;
    pkt.seqNum = hdr.seqNum;
    LMLOGI("recv pkt, hdrlen: %hu, total len: %hu, app id: %hu, msg type: %hhu(%hu), seq: %hu",
        hdr.hdrLen, hdr.totalLen, appId, pkt.msgType, hdr.msgType, pkt.seqNum);

    if (hdr.totalLen > hdr.hdrLen) {
        pkt.data.insert(pkt.data.begin(), data + hdr.hdrLen, data + hdr.totalLen);
    }

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void LinklessMsgPkt::Pack(std::vector<uint8_t> &pkt, const LinklessPkt &wrapper)
{
    if (!CheckPackPayload(wrapper.msgType, wrapper.data.size())) {
        return;
    }

    uint8_t hdrBuf[sizeof(LinklessPktHead)] = {0};
    LinklessPktHead *hdr = reinterpret_cast<LinklessPktHead *>(hdrBuf);
    hdr->flags = 0;
    hdr->hdrLen = static_cast<uint8_t>(sizeof(LinklessPktHead));
    hdr->totalLen = htons(static_cast<uint16_t>(sizeof(LinklessPktHead) + wrapper.data.size()));

    LINKLESS_PKT_SET_MSGTYPE(hdr->msgType, wrapper.msgType);
    LINKLESS_PKT_SET_APPID(hdr->msgType, wrapper.appId);
    hdr->msgType = htons(hdr->msgType);

    hdr->seqNum = htons(wrapper.seqNum);

    pkt.insert(pkt.end(), hdrBuf, hdrBuf + sizeof(hdrBuf));
    pkt.insert(pkt.end(), wrapper.data.begin(), wrapper.data.end());
}

} // end namespace LinklessMsg
} // end namespace TongTu
