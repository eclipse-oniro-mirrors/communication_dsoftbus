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

#include "linkless_msg_impl.h"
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
#include "linkless_msg_virtual.h"

namespace TongTu {
namespace LinklessMsg {

struct Linkless::impl {
    impl() {}
    ~impl() {}

    int32_t ModuleInit(const LinklessInitParam *param);
    int32_t ModuleDeinit(void);
    bool ModuleIsInited(void);

    void RegisterCallback(const LinklessRegisterCbParam *param);
    int32_t UnregisterCallback(uint16_t appId);

    int32_t StartTx(LinklessParam *param);
    int32_t StopTx(const uint16_t appId);
    void OnActionTxCompleted(const ActionMessage &info, uint8_t msgType, int result);
    int32_t StartRx(const LinklessRecvParam *param);
    void RxCompleted(const ActionMessage &info, uint8_t msgType);

    uint32_t StartTimer(uint8_t msgType, const ActionMessage &info, uint32_t ms);
    void StopTimer(const ActionMessage &info);

    int32_t StartListen(void);

    void DecreaseChannelRef(void);

    void OnActionPullRspRecved(const LinklessActionRecvParam *param, const LinklessPkt &packet);
    void OnActionPushReqRecved(const LinklessPkt &packet, uint8_t txChannel, const uint8_t *peerMac, uint8_t macLen);
    void OnActionPushRspRecved(const LinklessPkt &packet);
    void OnActionStateChange(const LinklessActionStateChangeParam *param);

    void RxTxTimerDeinit(std::map<std::string, ActionMessage> &msgs);
    void TimerDeinit(void);

    void OnVirtualRecved(const LinklessParam *param);
    void OnVirtualLinkStatusChanged(const LinklessVirtualConn *conn, uint32_t state);
    int StartTxVirtual(LinklessParam *param);
    int StartTxAction(LinklessParam *param);

    std::mutex lock_;
    bool moduleInited_ = false; // LinklessMsg 模块初始化状态
    LinklessInitParam initParam_ = { 0 }; // action 操作回调
    std::map<uint16_t, std::shared_ptr<Transaction>> transactionMap_; // 一个应用对应一个 Transaction
    uint8_t channel_ = LINKLESS_INVALID_ACTION_LISTEN_CHANNEL; // 当前 action 监听的信道
    uint8_t listenMac_[LINKLESS_MAC_LEN]; // 当前 action 监听的 mac
    uint32_t channelRef_ = 0; // 在 channel_ 上的监听计数
    std::shared_ptr<OHOS::Utils::Timer> timer_ = nullptr;

    LinklessVirtual v_;
};

void Linkless::impl::RxTxTimerDeinit(std::map<std::string, ActionMessage> &msgs)
{
    for (auto &iter: msgs) {
        if (iter.second.timerId_ != OHOS::Utils::TIMER_ERR_DEAL_FAILED) {
            timer_->Unregister(iter.second.timerId_);
        }
    }
}

void Linkless::impl::TimerDeinit(void)
{
    if (timer_ == nullptr) {
        return;
    }

    for (auto &iter : transactionMap_) {
        RxTxTimerDeinit(iter.second->rxInfo_);
        RxTxTimerDeinit(iter.second->txInfo_);
    }

    timer_->Shutdown(false); // commonlibrary_c_utils, false means unblocking mode
    timer_ = nullptr;
}

int32_t Linkless::impl::ModuleInit(const LinklessInitParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    (void)memcpy_s(&initParam_, sizeof(LinklessInitParam), param, sizeof(LinklessInitParam));

    v_.Init(param);

    moduleInited_ = true;
    LMLOGI("linkless init finish");
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int32_t Linkless::impl::ModuleDeinit(void)
{
    std::lock_guard<std::mutex> lock(lock_);
    // 停止监听，即使 channelRef_ 不一定为 0
    if (channel_ != LINKLESS_INVALID_ACTION_LISTEN_CHANNEL) {
        if (initParam_.stopListenCb == nullptr) {
            LMLOGE("module deinit fail, stop action listen cb is null");
            return LinklessErrorCode::LINKLESS_ERRNO_STOP_ACTION_LISTEN_FAIL;
        }
        int32_t ret = initParam_.stopListenCb();
        if (ret != 0) {
            LMLOGE("module deinit fail, stop action listen fail, ret: %d", ret);
            return LinklessErrorCode::LINKLESS_ERRNO_STOP_ACTION_LISTEN_FAIL;
        }
    }
    // 清理定时器资源
    TimerDeinit();
    // 重置模块状态
    (void)memset_s(&initParam_, sizeof(LinklessInitParam), 0, sizeof(LinklessInitParam));
    transactionMap_.clear();
    channel_ = LINKLESS_INVALID_ACTION_LISTEN_CHANNEL;
    (void)memset_s(listenMac_, LINKLESS_MAC_LEN, 0, LINKLESS_MAC_LEN);
    channelRef_ = 0;

    v_.Deinit();

    moduleInited_ = false;
    LMLOGI("linkless deinit finish");
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

bool Linkless::impl::ModuleIsInited(void)
{
    std::lock_guard<std::mutex> lock(lock_);
    return moduleInited_;
}

void Linkless::impl::RegisterCallback(const LinklessRegisterCbParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    const uint16_t appId = param->appId;

    using std::placeholders::_1;
    using std::placeholders::_2;
    using std::placeholders::_3;

    const auto &iter = transactionMap_.find(appId);
    if (iter == transactionMap_.end()) {
        // transaction 绑定 超时、接收完成、发送完成处理 handler
        transactionMap_.insert({
            appId,
            std::make_shared<Transaction>(param,
                std::bind(&impl::StartTimer, this, _1, _2, _3),
                std::bind(&impl::RxCompleted, this, _1, _2),
                std::bind(&impl::OnActionTxCompleted, this, _1, _2, _3)
        )});
        LMLOGI("app id: %hu insert callback success", appId);
    } else {
        iter->second->cb_ = *param;
        LMLOGI("app id: %hu update callback success", appId);
    }

    v_.RegisterCallback(param);
}

int32_t Linkless::impl::UnregisterCallback(uint16_t appId)
{
    std::lock_guard<std::mutex> lock(lock_);
    const auto &iter = transactionMap_.find(appId);
    if (iter != transactionMap_.end()) {
        transactionMap_.erase(iter);
        LMLOGI("erase app id: %hu callback success", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
    }
    LMLOGE("no callback to unregister for app id: %hu", appId);
    return LinklessErrorCode::LINKLESS_ERRNO_USER_CALLBACK_NOT_FOUND;
}

int Linkless::impl::StartTxAction(LinklessParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    const uint16_t appId = param->appId;

    const auto &iter = transactionMap_.find(appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("callback not registered for app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_USER_CALLBACK_NOT_REGISTERED;
    }

    // 监听以本地返回信道为准
    if (param->enableListen) {
        if (channel_ == LINKLESS_INVALID_ACTION_LISTEN_CHANNEL) {
            // 尚未启动监听，则启动监听以获取/更新监听信道和mac地址信息
            int32_t ret = StartListen();
            if (ret != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
                return ret;
            }
        }
        channelRef_++;
        LMLOGI("now action listen started, app id: %hu, channel: %hhu, channel ref: %u, mode: %hhu",
            appId, channel_, channelRef_, param->mode);
        // 写入出参
        param->channel = channel_;
        (void)memcpy_s(param->mac, LINKLESS_MAC_LEN, listenMac_, LINKLESS_MAC_LEN);
    }

    if (iter->second->IsTxStarted()) {
        LMLOGI("previous transaction ongoing for app id: %hu", appId);
        iter->second->StopTx();
    }
    iter->second->StartTx(param);

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int Linkless::impl::StartTxVirtual(LinklessParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    return v_.Start(param);
}

int32_t Linkless::impl::StartTx(LinklessParam *param)
{
    int ret;
    if (param->linkType == LinklessLinkType::LINKLESS_LINK_TYPE_VIRTUAL) {
        ret = StartTxVirtual(param);
        if (ret == LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
            return LINKLESS_APP_VIRTUAL;
        }
    } else {
        ret = StartTxAction(param);
        if (ret == LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
            return ret;
        }
    }

    return -ret;
}

int32_t Linkless::impl::StopTx(const uint16_t appId)
{
    std::lock_guard<std::mutex> lock(lock_);
    if (appId == LINKLESS_APP_VIRTUAL) {
        v_.Stop(appId);
        return LINKLESS_ERRNO_SUCCESS;
    }

    const auto &iter = transactionMap_.find(appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("callback not registered for app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_USER_CALLBACK_NOT_REGISTERED;
    }

    auto &transaction = iter->second;
    if (!transaction->IsTxStarted()) {
        LMLOGE("no transaction ongoing for app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_NO_TRANSACTION_ONGOING;
    }
    transaction->StopTx();
    DecreaseChannelRef();

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

// info 发送完成，有可能是任何一种 msg type 的包发送完成
void Linkless::impl::OnActionTxCompleted(const ActionMessage &info, uint8_t msgType, int result)
{
    std::lock_guard<std::mutex> lock(lock_);
    const auto &iter = transactionMap_.find(info.appId_);
    if (iter == transactionMap_.end()) {
        LMLOGE("cannot find app id: %hu, msg type: %hhu, result: %d", info.appId_, msgType, result);
        return;
    }

    iter->second->OnActionTxCompleted(info, msgType, result);
}

int32_t Linkless::impl::StartRx(const LinklessRecvParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    const uint16_t appId = param->appId;
    const auto &iter = transactionMap_.find(appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("callback not registered for app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_USER_CALLBACK_NOT_REGISTERED;
    }

    if (channel_ == LINKLESS_INVALID_ACTION_LISTEN_CHANNEL) {
        int32_t ret = StartListen();
        if (ret != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
            return ret;
        }
        LMLOGI("now action listen on target channel: %hhu", channel_);
    }
    channelRef_++;

    int32_t ret = iter->second->StartRx(param);
    if (ret != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
        DecreaseChannelRef();
    }

    return ret;
}

void Linkless::impl::RxCompleted(const ActionMessage &info, uint8_t msgType)
{
    std::thread t([this, info, msgType]() {
        std::lock_guard<std::mutex> lock(lock_);
        if (msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ) {
            DecreaseChannelRef();
        }
        StopTimer(info);
    });
    t.detach();
}

uint32_t Linkless::impl::StartTimer(uint8_t msgType, const ActionMessage &info, uint32_t ms)
{
    if (timer_ == nullptr) {
        timer_ = std::make_shared<OHOS::Utils::Timer>("TongTuLinklessMsg");
        if (timer_ == nullptr) {
            LMLOGE("create timer fail");
            return LinklessErrorCode::LINKLESS_ERRNO_CREATE_TIMER_FAIL;
        }
        timer_->Setup();
    }

    // 注册超时 handler，返回 timer id
    uint32_t timerId = timer_->Register([this, info, msgType]() {
        LMLOGI("action info %s timeout", info.ToString().c_str());
        std::lock_guard<std::mutex> lock(lock_);
        const auto &iter = transactionMap_.find(info.appId_);
        if (iter == transactionMap_.end()) {
            return;
        }
        if (msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ) {
            iter->second->RetryRx(MacArrayToString(info.mac_.data(), LINKLESS_MAC_LEN), msgType);
        } else if (msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PULL_RSP ||
            msgType == LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_RSP) {
            iter->second->RetryTx(MacArrayToString(info.mac_.data(), LINKLESS_MAC_LEN), msgType);
        }
    }, ms, false);

    LMLOGI("register timer id %u for action message: %s", timerId, info.ToString().c_str());
    return timerId;
}

void Linkless::impl::StopTimer(const ActionMessage &info)
{
    LMLOGI("stop timer of action message: %s", info.ToString().c_str());
    if (timer_) {
        LMLOGI("unregister timer, id: %u", info.timerId_);
        timer_->Unregister(info.timerId_);
        for (const auto &t : transactionMap_) {
            if (!t.second->rxInfo_.empty()) {
                return;
            }
        }
        LMLOGI("all rx stopped, now shutdown timer");
        timer_->Shutdown(false);
        timer_ = nullptr;
    } else {
        LMLOGI("timer instance not started");
    }
}

int32_t Linkless::impl::StartListen(void)
{
    if (initParam_.startListenCb == nullptr) {
        LMLOGE("null action listen callback");
        return LINKLESS_ERRNO_START_ACTION_LISTEN_FAIL;
    }

    // action 操作成功之后, 会将实际监听的 信道 & mac地址 分别写入 listenChannel, listenMac_
    int32_t listenChannel = LINKLESS_INVALID_ACTION_LISTEN_CHANNEL;
    int32_t ret = initParam_.startListenCb(listenMac_, sizeof(listenMac_), &listenChannel);
    if (ret != 0) { // action 操作返回 0 标识成功
        LMLOGE("start action listen fail, ret: %d", ret);
        return LINKLESS_ERRNO_START_ACTION_LISTEN_FAIL;
    }

    channel_ = static_cast<uint8_t>(listenChannel);
    return LINKLESS_ERRNO_SUCCESS;
}

void Linkless::impl::DecreaseChannelRef(void)
{
    if (channelRef_ == 0) {
        LMLOGI("channel %hhu ref is already 0", channel_);
        return;
    }

    channelRef_--;
    if (channelRef_ == 0) {
        LMLOGI("all transaction stopped, now stop action listen on channel: %hhu", channel_);
        if (initParam_.stopListenCb != nullptr) {
            initParam_.stopListenCb();
            return;
        }
    }
    LMLOGI("decrease channel ref to: %u", channelRef_);
}

void Linkless::impl::OnActionPullRspRecved(const LinklessActionRecvParam *param, const LinklessPkt &packet)
{
    std::lock_guard<std::mutex> lock(lock_);
    const auto &iter = transactionMap_.find(packet.appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("no handler to process received packet, app id: %hu, msg type: %hhu", packet.appId, packet.msgType);
        return;
    }
    iter->second->OnActionPullRspRecved(param, packet);
}

void Linkless::impl::OnActionPushRspRecved(const LinklessPkt &packet)
{
    std::lock_guard<std::mutex> lock(lock_);
    const auto &iter = transactionMap_.find(packet.appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("no handler to process received packet, app id: %hu, msg type: %hhu", packet.appId, packet.msgType);
        return;
    }
    iter->second->OnActionPushRspRecved(packet);
}

void Linkless::impl::OnActionPushReqRecved(const LinklessPkt &packet, uint8_t txChannel,
    const uint8_t *peerMac, uint8_t macLen)
{
    std::lock_guard<std::mutex> lock(lock_);
    const auto &iter = transactionMap_.find(packet.appId);
    if (iter == transactionMap_.end()) {
        LMLOGE("no handler to process received packet, app id: %hu, msg type: %hhu", packet.appId, packet.msgType);
        return;
    }
    iter->second->OnActionPushReqRecved(packet, txChannel, peerMac, macLen);
}

void Linkless::impl::OnActionStateChange(const LinklessActionStateChangeParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    if (channel_ == LINKLESS_INVALID_ACTION_LISTEN_CHANNEL) {
        LMLOGI("action listen not started, state change ignored");
        return;
    }
    LMLOGI("action listen channel changed from %hhu to %hhu", channel_, param->channel);

    channel_ = param->channel;
    (void)memcpy_s(listenMac_, LINKLESS_MAC_LEN, param->mac, LINKLESS_MAC_LEN);
}

void Linkless::impl::OnVirtualRecved(const LinklessParam *param)
{
    std::lock_guard<std::mutex> lock(lock_);
    v_.OnRecv(param);
}

void Linkless::impl::OnVirtualLinkStatusChanged(const LinklessVirtualConn *conn, uint32_t state)
{
    std::lock_guard<std::mutex> lock(lock_);
    v_.OnConnectionChanged(conn, state);
}

Linkless::Linkless()
{
    pimpl_ = std::make_unique<Linkless::impl>();
}

Linkless::~Linkless()
{
    pimpl_ = nullptr;
}

Linkless& Linkless::GetInstance()
{
    static Linkless instance;
    return instance;
}

int32_t Linkless::ModuleInit(const LinklessInitParam *param)
{
    return pimpl_->ModuleInit(param);
}

int32_t Linkless::ModuleDeinit(void)
{
    return pimpl_->ModuleDeinit();
}

bool Linkless::ModuleIsInited(void)
{
    return pimpl_->ModuleIsInited();
}

void Linkless::RegisterCallback(const LinklessRegisterCbParam *param)
{
    pimpl_->RegisterCallback(param);
}

int32_t Linkless::UnregisterCallback(uint16_t appId)
{
    return pimpl_->UnregisterCallback(appId);
}

int32_t Linkless::StartTx(LinklessParam *param)
{
    return pimpl_->StartTx(param);
}

int32_t Linkless::StopTx(const uint16_t appId)
{
    return pimpl_->StopTx(appId);
}

int32_t Linkless::StartRx(const LinklessRecvParam *param)
{
    return pimpl_->StartRx(param);
}

int32_t Linkless::ActionDirectSend(const LinklessActionSendParam *param)
{
    return pimpl_->initParam_.directlySendCb(param);
}

const LinklessInitParam* Linkless::GetActionOperation(void)
{
    return &(pimpl_->initParam_);
}

int32_t Linkless::OnActionDataRecv(const LinklessActionRecvParam *param)
{
    LMLOGI("recv action data, tx channel: %hhu, rx channel: %hhu", param->txChannel, param->rxChannel);

    LinklessPkt packet;
    int32_t ret = LinklessMsgPkt::Unpack(packet, param->payload, param->payloadLen);
    if (ret != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
        LMLOGE("decap received packet fail, ret: %d", ret);
        return ret;
    }

    switch (packet.msgType) {
        case LinklessPacketType::LINKLESS_PACKET_TYPE_PULL_RSP: // packet 携带数据，向上通知业务
            pimpl_->OnActionPullRspRecved(param, packet);
            break;
        case LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_RSP: // packet 携带数据，向上通知业务
            pimpl_->OnActionPushRspRecved(packet);
            break;
        case LinklessPacketType::LINKLESS_PACKET_TYPE_PUSH_REQ: // packet 不携带数据，需封装 PUSH RSP，携带缓存数据
            pimpl_->OnActionPushReqRecved(packet, param->rxChannel, param->peerMac, LINKLESS_MAC_LEN);
            break;
        default:
            LMLOGE("invalid msg type %hhu in received action packet", packet.msgType);
            return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void Linkless::OnActionStateChange(const LinklessActionStateChangeParam *param)
{
    pimpl_->OnActionStateChange(param);
}

void Linkless::OnVirtualRecv(LinklessParam *param)
{
    pimpl_->OnVirtualRecved(param);
}

void Linkless::OnVirtualLinkStatusChanged(const LinklessVirtualConn *conn, uint32_t state)
{
    pimpl_->OnVirtualLinkStatusChanged(conn, state);
}

} // end namespace LinklessMsg
} // end namespace TongTu
