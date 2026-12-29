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

#include "linkless_msg_transaction.h"
#include <cstdint>
#include <thread>
#include <vector>
#include <securec.h>
#include "nstackx_struct.h"
#include "linkless_msg_log.h"
#include "linkless_msg_util.h"
#include "linkless_msg_packet.h"
#include "linkless_msg_impl.h"

namespace TongTu {
namespace LinklessMsg {

// msg type: push req/push rsp/pull rsp
void SendAction(const ActionMessage &msg, uint8_t msgType, const std::vector<uint8_t> &data,
    TxCompleteCb txCb)
{
    std::thread t([msgType, info = msg, txData = data, txCb]() {
        LinklessPkt packetInfo = {0};
        packetInfo.version = 0;
        packetInfo.flags = 0;
        packetInfo.msgType = msgType;
        packetInfo.appId = info.appId_;
        packetInfo.seqNum = info.msgId_;
        packetInfo.flagsKeyIdx = 0;
        packetInfo.data = txData;
        std::vector<uint8_t> encapData;
        LinklessMsgPkt::Pack(encapData, packetInfo);
        if (encapData.size() > 0) {
            LinklessActionSendParam param = {0};
            param.txChannel = info.channel_;
            std::copy(info.mac_.cbegin(), info.mac_.cbegin() + LINKLESS_MAC_LEN, param.mac);
            param.payload  = encapData.data();
            param.payloadLen = encapData.size();
            int32_t ret = Linkless::GetInstance().ActionDirectSend(&param);
            txCb(info, msgType, ret); // 发送完成，触发 transaction 关联的发送完成回调
        } else {
            LMLOGE("encap action data fail");
        }
    });
    t.detach();
}

void Transaction::StartTx(const LinklessParam *param)
{
    appId_ = param->appId;
    linkType_ = param->linkType;
    priority_ = param->priority;
    mode_ = param->mode;
    proxy_ = param->proxy;
    encrypt_ = param->encrypt;
    data_ = std::vector<uint8_t>(param->data, param->data + param->dataLen);

    // PULL 模式数据发送时机：1、不启动监听；2、数据非空
    if ((mode_ == LinklessMode::LINKLESS_MODE_PULL) && (param->enableListen == false) && !data_.empty()) {
        ActionMessage msg(appId_, msgId_, param->channel,
            std::vector<uint8_t>(param->mac, param->mac + LINKLESS_MAC_LEN));
        SendAction(msg, LinklessPacketType::LINKLESS_PACKET_TYPE_PULL_RSP, data_, txCompleteCb_);
        msg.startTs_ = GetCurrTimeMs();
        txInfo_.insert({MacArrayToString(param->mac, LINKLESS_MAC_LEN), msg});
        msgId_++;
    }
}

void Transaction::StopTx(void) { data_.clear(); }

bool Transaction::IsTxStarted(void) { return !data_.empty(); }

int32_t Transaction::StartRx(const LinklessRecvParam *param)
{
    std::string mac = MacArrayToString(param->mac, LINKLESS_MAC_LEN);

    // 是否已经向目标/mac发送过 PUSH REQ
    auto iter = rxInfo_.find(mac);
    if (iter != rxInfo_.end()) {
        LMLOGI("app id %hu rx req %s already exist, delete it", param->appId, iter->second.ToString().c_str());
        // 回调触发上一轮的资源清理：定时器和信道计数
        rxCompleteCb_(iter->second, LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ);
        rxInfo_.erase(iter);
    }

    // 发送本轮 PUSH REQ
    ActionMessage msg(param->appId, msgId_, param->channel,
        std::vector<uint8_t>(param->mac, param->mac + LINKLESS_MAC_LEN));
    SendAction(msg, LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ, {}, txCompleteCb_);
    msg.startTs_ = GetCurrTimeMs();
    LMLOGI("app id %hu insert rx req %s", appId_, msg.ToString().c_str());
    rxInfo_.insert({mac, msg});
    msgId_++;

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void Transaction::RetryTx(std::string mac, uint8_t msgType)
{
    auto iter = txInfo_.find(mac);
    if (iter == txInfo_.end()) {
        LMLOGI("can't find tx resp for mac %s", GetEncryptAddr(mac).c_str());
        return;
    }

    ActionMessage &info = iter->second;
    info.retryCnt++;
    if (info.retryCnt >= MAX_RETRY_CNT) {
        LMLOGE("tx resp %s reach max retry cnt", info.ToString().c_str());
        rxCompleteCb_(info, msgType);
        txInfo_.erase(iter);
        return;
    }

    SendAction(info, msgType, data_, txCompleteCb_);
}

void Transaction::RetryRx(std::string mac, uint8_t msgType)
{
    auto iter = rxInfo_.find(mac);
    if (iter == rxInfo_.end()) {
        LMLOGI("can't find rx req for mac %s", GetEncryptAddr(mac).c_str());
        return;
    }

    ActionMessage &info = iter->second;
    info.retryCnt++;
    if (info.retryCnt >= MAX_RETRY_CNT) {
        LMLOGE("info req %s reach max retry cnt", info.ToString().c_str());
        NotifyRespAsync(info, {});
        rxCompleteCb_(info, msgType);
        rxInfo_.erase(iter);
        return;
    }

    SendAction(info, msgType, {}, txCompleteCb_);
}

void Transaction::NotifyRespAsync(const ActionMessage &info, const std::vector<uint8_t> &data)
{
    std::thread t([appId = appId_, linkType = linkType_, priority = priority_, mode = mode_, proxy = proxy_,
        enableListen = true, msg = data, info, cb = cb_.onRecv]() {
        // 触发业务注册回调
        if (cb) {
            LinklessParam param = {0};
            param.appId = appId;
            param.linkType = linkType;
            param.priority = priority;
            param.mode = mode;
            param.proxy = proxy;
            param.enableListen = enableListen;
            param.channel = info.channel_;
            std::copy(info.mac_.cbegin(), info.mac_.cbegin() + LINKLESS_MAC_LEN, param.mac);
            param.data = (msg.size()) == 0 ? nullptr : const_cast<uint8_t *>(msg.data());
            param.dataLen = msg.size();
            LMLOGI("app id %hu on recv %zu bytes", appId, msg.size());
            cb(&param);
        }
    });
    t.detach();
}

void Transaction::OnActionReqTxCompleted(const ActionMessage &info, uint8_t msgType, int result)
{
    // 回调上来的 action message 是否是本端已发送过的 REQ
    std::string macStr = MacArrayToString(info.mac_.data(), LINKLESS_MAC_LEN);
    auto iter = rxInfo_.find(macStr);
    if (iter == rxInfo_.end()) {
        LMLOGE("can not find rx info from sent list");
        return;
    }

    ActionMessage &r = iter->second;
    if (result == 0) { // action 发送直接返回的结果，会被 wifi action 模块调整返回值影响
        LMLOGI("%s push req send success, now waiting for rsp, timeout: %u ms", r.ToString().c_str(), RX_TIME_OUT_MS);
        if (r.timerId_ == OHOS::Utils::TIMER_ERR_DEAL_FAILED) {
            r.timerId_ = startTimerCb_(msgType, r, RX_TIME_OUT_MS);
        }
        return;
    }
    LMLOGE("send action return, msg type: %hhu, status: %d", msgType, result);

    // REQ 发送到回调上来的时间过长
    uint64_t cur = GetCurrTimeMs();
    if (cur - r.startTs_ >= RX_MAX_TIME_MS) {
        LMLOGI("%s req send time %u ms is too long", r.ToString().c_str(), (uint32_t)(cur - r.startTs_));
        NotifyRespAsync(r, {});
        rxCompleteCb_(r, msgType);
        rxInfo_.erase(iter);
        return;
    }

    // 超时时间内，REQ 发送失败，需要重试
    if (r.timerId_ == OHOS::Utils::TIMER_ERR_DEAL_FAILED) {
        r.timerId_ = startTimerCb_(msgType, r, RX_TIME_OUT_MS);
        LMLOGI("%s start next req retry", r.ToString().c_str());
    }
}

void Transaction::OnActionRspTxCompleted(const ActionMessage &info, uint8_t msgType, int result)
{
    // 回调上来的 action message 是否是本端已经发送过的 RSP： push rsp / pull rsp
    std::string macStr = MacArrayToString(info.mac_.data(), LINKLESS_MAC_LEN);
    auto iter = txInfo_.find(macStr);
    if (iter == txInfo_.end()) {
        LMLOGE("can not find tx info from local sent list");
        return;
    }

    ActionMessage &t = iter->second;
    if (result == 0) { // wifi action direct send 接口返回发送成功
        LMLOGI("%s rsp send success and remove it", t.ToString().c_str());
        rxCompleteCb_(t, msgType);
        txInfo_.erase(iter);
        return;
    }
    LMLOGE("send action return, msg type: %hhu, status: %d", msgType, result);

    // RSP 发送到回调上来的时间过长
    uint64_t cur = GetCurrTimeMs();
    if (cur - t.startTs_ >= TX_MAX_TIME_MS) {
        LMLOGI("%s rsp send time %u ms is too long", t.ToString().c_str(), (uint32_t)(cur - t.startTs_));
        rxCompleteCb_(t, msgType);
        txInfo_.erase(iter);
        return;
    }

    if (t.timerId_ == OHOS::Utils::TIMER_ERR_DEAL_FAILED) {
        t.timerId_ = startTimerCb_(msgType, t, TX_TIME_OUT_MS);
        LMLOGI("%s start next rsp retry", t.ToString().c_str());
    }
}

void Transaction::OnActionTxCompleted(const ActionMessage &info, uint8_t msgType, int result)
{
    // 区分 packet 类型分别触发发送完成回调
    if (msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ) {
        OnActionReqTxCompleted(info, msgType, result);
    } else if (msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_RSP ||
        msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PULL_RSP) {
        OnActionRspTxCompleted(info, msgType, result);
    }
}

void Transaction::OnActionPullRspRecved(const LinklessActionRecvParam *param, const LinklessPkt &packet)
{
    ActionMessage msg(packet.appId, packet.seqNum, param->txChannel,
        std::vector<uint8_t>(param->peerMac, param->peerMac + LINKLESS_MAC_LEN));
    NotifyRespAsync(msg, packet.data);
}

void Transaction::OnActionPushReqRecved(const LinklessPkt &packet, uint8_t txChannel,
    const uint8_t *peerMac, uint8_t macLen)
{
    // 使用缓存的数据发送 PUSH RSP
    if (data_.empty()) {
        LMLOGE("app id %hu have not start push tx", appId_);
        return;
    }

    // 针对此 peer 的请求消息，是否已经在回复中
    std::string macStr = MacArrayToString(peerMac, macLen);
    if (txInfo_.find(macStr) != txInfo_.end()) {
        LMLOGI("app id %hu is sending rsp", appId_);
        return;
    }

    // 未收到过则需要记录，并回复 PUSH RSP，使用收到的请求包中的序列号
    ActionMessage info(appId_, packet.seqNum, txChannel, std::vector<uint8_t>(peerMac, peerMac + macLen));
    SendAction(info, LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_RSP, data_, txCompleteCb_);
    info.startTs_ = GetCurrTimeMs();
    txInfo_.insert({macStr, info});
}

void Transaction::OnActionPushRspRecved(const LinklessPkt &packet)
{
    // 根据 packet.seqNum 匹配已经发出的请求消息
    auto iter = std::find_if(rxInfo_.begin(), rxInfo_.end(),
        [seqNum = packet.seqNum](const std::pair<std::string, ActionMessage> &e) {
        return e.second.msgId_ == seqNum;
    });
    // 如果找不到对应的请求消息，说明收到的此 packet 无关，直接忽略
    if (iter == rxInfo_.end()) {
        LMLOGE("app id %hu can not find seq num %hu", appId_, packet.seqNum);
        return;
    }

    // 回调通知，移除已经确认的请求消息
    LMLOGI("app id %hu req %s received rsp", appId_, iter->second.ToString().c_str());
    iter->second.data_ = packet.data;
    NotifyRespAsync(iter->second, packet.data);
    rxCompleteCb_(iter->second, LinklessMsgType::LINKLESS_MSG_TYPE_REQ);
    rxInfo_.erase(iter);
}

} // end namespace LinklessMsg
} // end namespace TongTu
