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

#ifndef LINKLESS_MSG_VIRTUAL_H
#define LINKLESS_MSG_VIRTUAL_H

#include <cstdint>
#include <memory>
#include <map>
#include <unordered_map>
#include "timer.h"
#include "nstackx_struct.h"
#include "linkless_msg_packet.h"
#include "common_timer_errors.h"

namespace TongTu {
namespace LinklessMsg {

class LinklessVirtual {
public:
    LinklessVirtual() {}
    ~LinklessVirtual() {}

    int Init(const LinklessInitParam *param);
    void Deinit();

    int RegisterCallback(const LinklessRegisterCbParam *param);
    int UnregisterCallback(uint16_t appId);

    int Start(LinklessParam *param);
    void Stop(int msgId);

    void OnRecv(const LinklessParam *param);
    void OnConnectionChanged(const LinklessVirtualConn *conn, uint32_t state);

private:
    struct Peer {
        Peer() = default;
        Peer(const std::string &networkId, const std::string &mac, const std::string &ip)
            : mac_(mac), ip_(ip), networkId_(networkId) {}

        ~Peer() {}

        std::string mac_;
        std::string ip_;
        std::string networkId_;

        uint64_t lastRecvTs_ = 0;
        uint16_t lastRecvSeq_ = 0;
    };

    void Reset(void)
    {
        sendingBuffer_.clear();
    }

    void RecvData(Peer &peer, const LinklessPkt &pkt);

    LinklessVirtualSendCb sendCb_ = nullptr;
    std::string localMac_;
    std::unordered_map<uint16_t, LinklessRegisterCbParam> appMap_;

    std::vector<uint8_t> sendingBuffer_;
    uint32_t seq_ = 0;

    std::map<std::string, std::unique_ptr<Peer>> peerMgr_;
};

} // end namespace LinklessMsg
} // end namespace TongTu

#endif
