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

#include "linkless_msg_api.h"

#include <securec.h>
#include "nstackx_struct.h"
#include "linkless_msg_impl.h"
#include "linkless_msg_log.h"
#include "linkless_msg_util.h"
#include "linkless_msg_packet.h"

using namespace TongTu::LinklessMsg;

constexpr uint16_t MAX_VIRTUAL_DATA_LEN = 2048;

int32_t LinklessInit(const LinklessInitParam *param)
{
    LMLOGI("linkless init start");

    if (Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless already inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_ALREADY_INITED;
    }

    if (param == nullptr || param->directlySendCb == nullptr ||
        param->startListenCb == nullptr || param->stopListenCb == nullptr) {
        LMLOGE("null init param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    return Linkless::GetInstance().ModuleInit(param);
}

int32_t LinklessDeinit(void)
{
    LMLOGI("linkless deinit start");

    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    return Linkless::GetInstance().ModuleDeinit();
}

int32_t LinklessRegisterCallback(const LinklessRegisterCbParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (param == nullptr || param->onSendComplete == nullptr || param->onRecv == nullptr) {
        LMLOGE("null callback param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }
    if (param->appId >= LinklessAppId::LINKLESS_APP_MAX) {
        LMLOGE("invalid app id: %hu", param->appId);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    LMLOGI("linkless register callback start, app id: %hu", param->appId);
    Linkless::GetInstance().RegisterCallback(param);
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int32_t LinklessUnregisterCallback(uint16_t appId)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (appId >= LinklessAppId::LINKLESS_APP_MAX) {
        LMLOGE("invalid app id: %hu", appId);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    LMLOGI("linkless unregister callback start, app id: %hu", appId);
    return Linkless::GetInstance().UnregisterCallback(appId);
}

static int32_t LinklessSendCheck(LinklessParam *param, bool listen, uint8_t mode)
{
    // push 模式下启动监听需要缓存数据；pull 模式下不启动监听需要携带数据
    if ((listen == true && mode == LinklessMode::LINKLESS_MODE_PUSH) ||
        (listen == false && mode == LinklessMode::LINKLESS_MODE_PULL)) {
        if (param->data == nullptr || param->dataLen == 0 ||
            param->dataLen > LINKLESS_PKT_MAX_PAYLOAD_LEN) {
            LMLOGE("invalid data info, len: %hu, mode: %hhu, enable listen: %d", param->dataLen, mode, listen);
            return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
        }
    }

    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

int32_t LinklessSend(LinklessParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (param == nullptr) {
        LMLOGE("null send param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    bool listen = param->enableListen;
    uint8_t mode = param->mode;

    if (param->appId >= LinklessAppId::LINKLESS_APP_MAX ||
        param->linkType >= LinklessLinkType::LINKLESS_LINK_TYPE_MAX ||
        param->priority >= LinklessPriority::LINKLESS_PRIORITY_MAX ||
        mode >= LinklessMode::LINKLESS_MODE_MAX) {
        LMLOGE("invalid param, app id: %hu, link type: %hhu, priority: %hhu, mode: %hhu",
            param->appId, param->linkType, param->priority, mode);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    if (param->linkType == LinklessLinkType::LINKLESS_LINK_TYPE_VIRTUAL) {
        if (param->data == nullptr || param->dataLen == 0 || param->dataLen > MAX_VIRTUAL_DATA_LEN) {
            LMLOGE("invalid data info, len: %hu", param->dataLen);
            return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
        }
    } else {
        if (listen == false && mode == LinklessMode::LINKLESS_MODE_PUSH) {
            LMLOGE("unsupported parameter combination, mode: %hhu, enable listen: %d", mode, listen);
            return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
        }

        // push 模式下启动监听需要缓存数据；pull 模式下不启动监听需要携带数据
        if (LinklessSendCheck(param, listen, mode) != LinklessErrorCode::LINKLESS_ERRNO_SUCCESS) {
            return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
        }
    }

    LMLOGI("linkless send start, app id %hu, type %hhu, pri %hhu, mode %hhu, proxy %d,"
        " listen %d, encrypt %d, len: %hu, needAck: %d",
        param->appId, param->linkType, param->priority, mode, param->proxy,
        listen, param->encrypt, param->dataLen, param->needAck);
    return Linkless::GetInstance().StartTx(param);
}

int32_t LinklessStopSend(uint16_t appId)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    LMLOGI("linkless stop send, app id: %hu", appId);
    return Linkless::GetInstance().StopTx(appId);
}

int32_t LinklessRecv(const LinklessRecvParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (param == nullptr) {
        LMLOGE("null recv param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    if (param->appId >= LinklessAppId::LINKLESS_APP_MAX) {
        LMLOGE("invalid app id: %hu", param->appId);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    LMLOGI("linkless recv start, app id: %hu, channel: %hhu", param->appId, param->channel);
    return Linkless::GetInstance().StartRx(param);
}

int32_t LinklessOnActionDataRecv(const LinklessActionRecvParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (param == nullptr) {
        LMLOGE("null action data recv param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    if (param->payload == nullptr || param->payloadLen == 0) {
        LMLOGE("invalid payload info, len: %d", param->payloadLen);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    return Linkless::GetInstance().OnActionDataRecv(param);
}

int32_t LinklessOnActionStateChange(const LinklessActionStateChangeParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return LinklessErrorCode::LINKLESS_ERRNO_MODULE_NOT_INIT;
    }

    if (param == nullptr) {
        LMLOGE("null action state change param");
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }

    Linkless::GetInstance().OnActionStateChange(param);
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

void LinklessSetActionRunningStatus(LinklessWifiStatus status)
{
    (void)status;
}

void LinklessVirtualRecv(LinklessParam *param)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return;
    }

    if (param == nullptr) {
        LMLOGE("null action data recv param");
        return;
    }

    if (param->data == nullptr || param->dataLen == 0 || param->dataLen > LINKLESS_VIRTUAL_PKT_LEN) {
        LMLOGE("invalid payload info, len: %d", param->dataLen);
        return;
    }

    // peerNetworkId 是定长数组且无长度字段，不保证以 '\0' 结尾，入口统一校验终结性，非法输入直接丢弃
    size_t nidLen = GetValidStringLen(param->peerNetworkId, sizeof(param->peerNetworkId));
    if (nidLen == sizeof(param->peerNetworkId)) {
        LMLOGE("invalid peer network id, no terminator in %zu bytes", sizeof(param->peerNetworkId));
        return;
    }

    Linkless::GetInstance().OnVirtualRecv(param);
}

void LinklessVirtualNotifyConnStatus(const LinklessVirtualConn *conn, uint32_t state)
{
    if (!Linkless::GetInstance().ModuleIsInited()) {
        LMLOGE("linkless not inited");
        return;
    }

    if (conn == nullptr || conn->ip == nullptr || conn->mac == nullptr || conn->networkId == nullptr) {
        LMLOGE("invalid param");
        return;
    }

    // conn 中字符串无长度字段，按各自定长上限校验终结性，未以 '\0' 结尾的视为非法输入
    if (GetValidStringLen(conn->networkId, LINKLESS_NETWORK_ID_BUF_LEN) == LINKLESS_NETWORK_ID_BUF_LEN ||
        GetValidStringLen(conn->mac, NSTACKX_MAX_MAC_STRING_LEN) == NSTACKX_MAX_MAC_STRING_LEN ||
        GetValidStringLen(conn->ip, NSTACKX_MAX_IP_STRING_LEN) == NSTACKX_MAX_IP_STRING_LEN) {
        LMLOGE("invalid connection string info");
        return;
    }

    Linkless::GetInstance().OnVirtualLinkStatusChanged(conn, state);
}

