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

#ifndef LINKLESS_MSG_TRANSACTION_H
#define LINKLESS_MSG_TRANSACTION_H

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <map>
#include "timer.h"
#include "common_timer_errors.h"
#include "nstackx_struct.h"
#include "linkless_msg_packet.h"

namespace TongTu {
namespace LinklessMsg {

constexpr uint8_t MAX_RETRY_CNT = 3;

struct ActionMessage {
    ActionMessage(uint16_t appId, uint16_t msgId, uint8_t channel, const std::vector<uint8_t> &mac)
        : appId_(appId), msgId_(msgId), channel_(channel), mac_(mac) {}

    ~ActionMessage() {}

    std::string ToString() const
    {
        return "[app id: " + std::to_string(appId_) +
               ", msg id: " + std::to_string(msgId_) +
               ", channel: " + std::to_string(channel_) +
               ", retry count: " + std::to_string(retryCnt) +
               ", timer id: " + std::to_string(timerId_) + "]";
    }

    uint16_t appId_; // 应用标识
    uint16_t msgId_; // 消息ID
    uint8_t channel_;
    std::vector<uint8_t> mac_;
    uint8_t retryCnt = 0; // action message 的重传次数
    std::vector<uint8_t> data_; // 消息内容
    uint64_t startTs_ = 0; // 消息开始发送的时间戳
    uint32_t timerId_ = OHOS::Utils::TIMER_ERR_DEAL_FAILED; // 消息超时定时器ID
};

using StartTimerCb = std::function<uint32_t(uint8_t msgType, const ActionMessage &rx, uint32_t ms)>;
using TransactionCompleteCb = std::function<void(const ActionMessage &rx, uint8_t msgType)>;
using TxCompleteCb = std::function<void(const ActionMessage &rx, uint8_t msgType, int result)>;

struct Transaction {
    Transaction(const LinklessRegisterCbParam *cb, StartTimerCb startTimerCb,
        TransactionCompleteCb rxCb, TxCompleteCb txCb)
        : cb_(*cb), startTimerCb_(startTimerCb), rxCompleteCb_(rxCb), txCompleteCb_(txCb) {}
    ~Transaction() = default;

    void StartTx(const LinklessParam *param);
    void StopTx(void);
    bool IsTxStarted(void);
    int32_t StartRx(const LinklessRecvParam *param);
    void RetryTx(std::string mac, uint8_t msgType);
    void RetryRx(std::string mac, uint8_t msgType);
    void NotifyRespAsync(const ActionMessage &info, const std::vector<uint8_t> &data);

    void OnActionReqTxCompleted(const ActionMessage &info, uint8_t msgType, int result);
    void OnActionRspTxCompleted(const ActionMessage &info, uint8_t msgType, int result);
    void OnActionTxCompleted(const ActionMessage &info, uint8_t msgType, int result);

    void OnActionPullRspRecved(const LinklessActionRecvParam *param, const LinklessPkt &packet);
    void OnActionPushReqRecved(const LinklessPkt &packet, uint8_t txChannel, const uint8_t *peerMac, uint8_t macLen);
    void OnActionPushRspRecved(const LinklessPkt &packet);

    LinklessRegisterCbParam cb_;
    StartTimerCb startTimerCb_ {};
    TransactionCompleteCb rxCompleteCb_ {};
    TxCompleteCb txCompleteCb_ {};

    uint16_t appId_;
    uint8_t linkType_;
    uint8_t priority_;
    uint8_t mode_;
    bool proxy_;
    bool encrypt_ = false;
    std::vector<uint8_t> data_; // 需要发送的数据
    uint16_t msgId_ = 0; // 即报文中的 seq num 字段，对于请求直接使用，对于响应需传递和对应请求一致的 seq num

    const uint32_t RX_TIME_OUT_MS = 200;
    const uint32_t RX_MAX_TIME_MS = 600;
    std::map<std::string, ActionMessage> rxInfo_;

    const uint32_t TX_TIME_OUT_MS = 100;
    const uint32_t TX_MAX_TIME_MS = 600;
    std::map<std::string, ActionMessage> txInfo_;
};

} // end namespace LinklessMsg
} // end namespace TongTu

#endif