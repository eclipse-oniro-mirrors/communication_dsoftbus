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

#include "linkless_msg_virtual.h"
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "securec.h"
#include "timer.h"
#include "common_timer_errors.h"
#include "nstackx_struct.h"
#include "linkless_msg_log.h"
#include "linkless_msg_packet.h"
#include "linkless_msg_util.h"
#include "linkless_msg_transaction.h"

namespace TongTu {
namespace LinklessMsg {

namespace {
static void VirtualUpload(const std::string &networkId, const LinklessPkt &pkt, LinklessRecvCb onRecv)
{
    std::thread t([nid = networkId, pkt2 = pkt, onRecv]() {
        LinklessParam param = {};
        param.linkType = LINKLESS_LINK_TYPE_VIRTUAL;
        if (strcpy_s(param.peerNetworkId, sizeof(param.peerNetworkId), nid.c_str()) != EOK) {
            LMLOGE("copy networkid failed");
        }
        param.data = const_cast<uint8_t *>(pkt2.data.data());
        param.dataLen = pkt2.data.size();
        onRecv(&param);
        LMLOGI("upload %u bytes success", param.dataLen);
    });
    t.detach();
}

static void VirtualNotifyCompleted(uint32_t handler, LinklessSendCompleteCb onCompletedCb)
{
    std::thread t([handler, onCompletedCb]() {
        onCompletedCb(handler, LinklessErrorCode::LINKLESS_ERRNO_SUCCESS);
        LMLOGI("notify %u completed", handler);
    });
    t.detach();
}

};

int LinklessVirtual::Init(const LinklessInitParam *param)
{
    sendCb_ = param->virtualSendCb;
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void LinklessVirtual::Deinit()
{
    sendCb_ = nullptr;
    appMap_.clear();
}

int LinklessVirtual::RegisterCallback(const LinklessRegisterCbParam *param)
{
    if (appMap_.find(param->appId) != appMap_.end()) {
        LMLOGE("appid %hu already registered", param->appId);
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    appMap_.insert({param->appId, *param});
    LMLOGI("register appid %hu", param->appId);
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int32_t LinklessVirtual::UnregisterCallback(uint16_t appId)
{
    if (appMap_.find(appId) == appMap_.end()) {
        LMLOGE("appid %hu not registered", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    appMap_.erase(appId);
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int LinklessVirtual::Start(LinklessParam *param)
{
    if (appMap_.find(param->appId) == appMap_.end()) {
        LMLOGE("app id %d not registered", param->appId);
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    if (!sendingBuffer_.empty()) {
        LMLOGE("previous virtual broadcast is sending");
        return LinklessErrorCode::LINKLESS_ERRNO_FAIL;
    }

    LinklessPkt wrapper = {};
    wrapper.msgType = LINKLESS_PACKET_TYPE_BROADCAST;
    wrapper.seqNum = seq_;
    wrapper.appId = LINKLESS_APP_VIRTUAL;
    wrapper.data = std::vector<uint8_t>(param->data, param->data + param->dataLen);
    LinklessMsgPkt::Pack(sendingBuffer_, wrapper);
    seq_++;

    LinklessActionSendParam tmp = {};
    tmp.payload = const_cast<uint8_t *>(sendingBuffer_.data());
    tmp.payloadLen = sendingBuffer_.size();
    uint32_t sentCnt = 0;
    for (const auto &peer : peerMgr_) {
        LMLOGI("try to send to %0.5s, len %zu",
            peer.second->networkId_.c_str(), peer.second->networkId_.length());
        if (strcpy_s(tmp.peerNetworkId, sizeof(tmp.peerNetworkId), peer.second->networkId_.c_str()) != EOK) {
            LMLOGE("copy network id failed");
            continue;
        }

        int ret = sendCb_(&tmp);
        if (ret != 0) {
            LMLOGE("send %u bytes to %.5s failed", tmp.payloadLen, tmp.peerNetworkId);
        } else {
            sentCnt++;
        }
    }

    LMLOGI("send %u bytes to %u device success", tmp.payloadLen, sentCnt);
    if (param->needAck) {
        VirtualNotifyCompleted(LINKLESS_APP_VIRTUAL, appMap_[0].onSendComplete);
        Reset();
    }
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void LinklessVirtual::Stop(int msgId)
{
    if (sendingBuffer_.empty()) {
        LMLOGE("virtual broadcast not started");
        return;
    }

    LMLOGI("stop sending");
    Reset();
}

void LinklessVirtual::RecvData(Peer &peer, const LinklessPkt &pkt)
{
    if (appMap_.empty()) {
        LMLOGE("no app registered");
        return;
    }

    VirtualUpload(peer.networkId_, pkt, appMap_[0].onRecv);
}

void LinklessVirtual::OnRecv(const LinklessParam *param)
{
    if (param == nullptr) {
        LMLOGE("invalid recv param");
        return;
    }

    // peerNetworkId 为定长数组且无长度字段，不保证以 '\0' 结尾，必须先做有界长度校验，
    // 避免 std::string 隐式构造时触发无界 strlen 越界读取
    size_t nidLen = GetValidStringLen(param->peerNetworkId, sizeof(param->peerNetworkId));
    if (nidLen == sizeof(param->peerNetworkId)) {
        LMLOGE("invalid peer network id, no terminator in %zu bytes", sizeof(param->peerNetworkId));
        return;
    }
    std::string peerNid(param->peerNetworkId, nidLen);

    LMLOGI("recv %u bytes from %.5s", param->dataLen, peerNid.c_str());
    auto peer = peerMgr_.find(peerNid);
    if (peer == peerMgr_.end()) {
        LMLOGE("can't find the peer of %.5s", peerNid.c_str());
        return;
    }

    LinklessPkt p;
    int ret = LinklessMsgPkt::Unpack(p, param->data, param->dataLen);
    if (ret != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
        LMLOGI("deaggragate pkt failed, len: %d", param->dataLen);
        return;
    }

    LMLOGI("msgType: %u, seq: %u, flags: 0x%x, payload len: %zu", p.msgType, p.seqNum, p.flags, p.data.size());
    if (p.msgType == LINKLESS_PACKET_TYPE_BROADCAST) {
        RecvData(*peer->second, p);
    } else {
        LMLOGE("invalid msg type %u", p.msgType);
    }
}

void LinklessVirtual::OnConnectionChanged(const LinklessVirtualConn *conn, uint32_t state)
{
    if (conn == nullptr || conn->networkId == nullptr || conn->mac == nullptr || conn->ip == nullptr) {
        LMLOGE("invalid conn info");
        return;
    }

    // conn 中字符串无长度字段，统一按各自定长上限构造 std::string，避免无界 strlen 越界读取
    std::string networkId(conn->networkId, GetValidStringLen(conn->networkId, LINKLESS_NETWORK_ID_BUF_LEN));
    std::string mac(conn->mac, GetValidStringLen(conn->mac, NSTACKX_MAX_MAC_STRING_LEN));
    std::string ip(conn->ip, GetValidStringLen(conn->ip, NSTACKX_MAX_IP_STRING_LEN));

    auto p = peerMgr_.find(networkId);
    if (state == LINKLESS_VIRTUAL_CONNNECTED) {
        if (p != peerMgr_.end()) {
            LMLOGI("%.5s already connected", networkId.c_str());
        } else {
            LMLOGI("peer %.5s connected", networkId.c_str());
            peerMgr_.emplace(networkId, std::make_unique<Peer>(networkId, mac, ip));
        }
    } else if (state == LINKLESS_VIRTUAL_DISCONNNECTED) {
        LMLOGI("peer %.5s disconnected", networkId.c_str());
        if (p != peerMgr_.end()) {
            peerMgr_.erase(p);
        }
    } else {
        LMLOGE("unknown state %u", state);
    }

    LMLOGI("current connection count: %zu", peerMgr_.size());
}

} // end namespace LinklessMsg
} // end namespace TongTu
