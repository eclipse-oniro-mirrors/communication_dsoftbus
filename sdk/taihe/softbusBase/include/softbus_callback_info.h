/*
 * Copyright (C) 2026 Huawei Device Co., Ltd.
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

#ifndef SOFTBUS_BASE_CALLBACK_INFO_H
#define SOFTBUS_BASE_CALLBACK_INFO_H

#include <cstdint>
#include <string>
#include <memory>
#include <unordered_map>

#include "softbus_error_code.h"

namespace OHOS {
namespace DistributedSchedule {

// G.EXP.05: expose g_ani_vm via getter/setter instead of extern declaration.
// Use void* to avoid depending on ani_vm type (defined in ANI SDK) in this header.
void *GetAniVm();
void SetAniVm(void *vm);

enum class CallbackEventType : int32_t { ON_BIND = 0, ON_BYTES = 1, ON_CLOSE = 2, DEFAULT = 3 };

enum BussinessErrorCode : int32_t {
    SOFTBUSBASE_PERMISSION_DENIED = 201,
    SOFTBUSBASE_NOT_SYSTEM_APP = 202,
    SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED = 203,
    SOFTBUSBASE_INVALID_PARAMS = 401,
    SOFTBUSBASE_SOCKET_RESOURCE_LIMIT = 2000004,
    SOFTBUSBASE_CAPABILITY_NOT_SUPPORT = 801,
    SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED = 2005001,
    SOFTBUSBASE_OPERATION_CANCELLED = 2005002,
    SOFTBUSBASE_DATA_TOO_LONG = 2005003,
    SOFTBUSBASE_SEND_FAILED = 2005004,
    SOFTBUSBASE_INTERNAL = 2000001,
    SOFTBUSBASE_CALLER_ERROR = 2000002,
    SOFTBUSBASE_TEMPORARY_ERROR = 2000003,
};

inline const std::unordered_map<int32_t, BussinessErrorCode> SOFTBUS_ERR_TO_BUSSINESS_MAP{
    {SOFTBUSBASE_PERMISSION_DENIED, SOFTBUSBASE_PERMISSION_DENIED},
    {SOFTBUSBASE_NOT_SYSTEM_APP, SOFTBUSBASE_NOT_SYSTEM_APP},
    {SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED, SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED},
    {SOFTBUSBASE_INVALID_PARAMS, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUSBASE_OPERATION_CANCELLED, SOFTBUSBASE_OPERATION_CANCELLED},
    {SOFTBUSBASE_SOCKET_RESOURCE_LIMIT, SOFTBUSBASE_SOCKET_RESOURCE_LIMIT},
    {SOFTBUSBASE_CAPABILITY_NOT_SUPPORT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUSBASE_DATA_TOO_LONG, SOFTBUSBASE_DATA_TOO_LONG},
    {SOFTBUSBASE_SEND_FAILED, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUSBASE_INTERNAL, SOFTBUSBASE_INTERNAL},
    {SOFTBUSBASE_CALLER_ERROR, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUSBASE_TEMPORARY_ERROR, SOFTBUSBASE_TEMPORARY_ERROR},
    {SOFTBUS_PERMISSION_DENIED, SOFTBUSBASE_PERMISSION_DENIED},
    {SOFTBUS_ACCESS_TOKEN_DENIED, SOFTBUSBASE_PERMISSION_DENIED},
    {SOFTBUS_PERMISSION_SERVER_DENIED, SOFTBUSBASE_NOT_SYSTEM_APP},
    {SOFTBUS_NOT_SYSTEM_APP, SOFTBUSBASE_NOT_SYSTEM_APP},
    {SOFTBUS_NETWORK_PC_RESTRICT, SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED},
    {SOFTBUS_ACCOUNT_CONSTRAINT_ENABLE, SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED},
    {SOFTBUS_INVALID_PARAM, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_INVALID_PKGNAME, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_SESSION_ID, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_SESSION_NAME, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_DATA_LENGTH, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_SESSION_CNT_EXCEEDS_LIMIT, SOFTBUSBASE_SOCKET_RESOURCE_LIMIT},
    {SOFTBUS_CONN_BR_DISABLE_ERR, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_FUNC_NOT_SUPPORT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_NOT_IMPLEMENT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_TRANS_FUNC_NOT_SUPPORT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_BLUETOOTH_OFF, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_WIFI_OFF, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_TRANS_SESSIONSERVER_NOT_CREATED, SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED},
    {SOFTBUS_TRANS_STOP_BIND_BY_CANCEL, SOFTBUSBASE_OPERATION_CANCELLED},
    {SOFTBUS_TRANS_SEND_LEN_BEYOND_LIMIT, SOFTBUSBASE_DATA_TOO_LONG},
    {SOFTBUS_CONN_BR_UNDERLAY_WRITE_FAIL, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUS_TRANS_PROXY_SENDMSG_ERR, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUS_TRANS_SEND_TCP_DATA_FAILED, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUS_CONN_BR_UNDERLAY_CONNECT_FAIL, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_CONN_INTERNAL_ERR, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_AUTH_INNER_ERR, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_TRANS_INIT_FAILED, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_CONN_BR_UNPAIRED, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_SESSION_OPENING, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_CONN_PROXY_BR_ACL_NOT_EXIST, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_SERVER_NOT_INIT, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_NO_INIT, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_SESSION_INFO_NOT_FOUND, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_GET_CLIENT_PROXY_NULL, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_GET_REMOTE_UUID_ERR, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_GET_LANE_INFO_ERR, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_NODE_NOT_FOUND, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_SESSION_NO_ENABLE, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_BUSINESS_TYPE_NOT_MATCH, SOFTBUSBASE_CALLER_ERROR},
    {SOFTBUS_TRANS_STOP_BIND_BY_TIMEOUT, SOFTBUSBASE_TEMPORARY_ERROR},
    {SOFTBUS_TRANS_HANDSHAKE_TIMEOUT, SOFTBUSBASE_TEMPORARY_ERROR},
    {SOFTBUS_CONN_BR_SOCKET_CONNECT_ERR, SOFTBUSBASE_TEMPORARY_ERROR},
};

inline int32_t MapToBusinessError(int32_t underlyingErr)
{
    auto it = SOFTBUS_ERR_TO_BUSSINESS_MAP.find(underlyingErr);
    if (it != SOFTBUS_ERR_TO_BUSSINESS_MAP.end()) {
        return it->second;
    }
    return static_cast<int32_t>(SOFTBUSBASE_INTERNAL);
}

static const std::unordered_map<int32_t, std::string> BUSINESS_ERROR_MSG_MAP = {
    {201, "Permission denied"},
    {202, "Not system app"},
    {203, "Enterprise policy restricted"},
    {401, "Parameter error"},
    {2000004, "Socket resource limit"},
    {801, "Capability not supported"},
    {2005001, "Remote session not created"},
    {2005002, "Operation cancelled"},
    {2005003, "Data too long"},
    {2005004, "Send failed"},
    {2000001, "Internal error"},
    {2000002, "Caller error"},
    {2000003, "Temporary error, can retry"},
};

inline std::string GetBusinessErrorMessage(int32_t code)
{
    auto it = BUSINESS_ERROR_MSG_MAP.find(code);
    return (it != BUSINESS_ERROR_MSG_MAP.end()) ? it->second : "Internal error";
}

inline bool IsSoftBusError(int32_t errCode)
{
    return SOFTBUS_ERR_TO_BUSSINESS_MAP.find(errCode) != SOFTBUS_ERR_TO_BUSSINESS_MAP.end();
}

class BytesDataBuffer {
public:
    explicit BytesDataBuffer(uint32_t capacity);
    BytesDataBuffer(const void *data, uint32_t dataLen);
    ~BytesDataBuffer();

    BytesDataBuffer(const BytesDataBuffer &) = delete;
    BytesDataBuffer &operator=(const BytesDataBuffer &) = delete;
    BytesDataBuffer(BytesDataBuffer &&) = delete;
    BytesDataBuffer &operator=(BytesDataBuffer &&) = delete;

    uint32_t Size();
    uint8_t *Data();

private:
    uint8_t *data_ = nullptr;
    uint32_t capacity_ = 0;
    static const uint32_t MAX_BUFFER_SIZE = 80 * 1024 * 1024;
};

struct SoftBusSocketInfo {
    std::string name;
    std::string networkId;
    std::string packageName;
    int32_t dataType;
};

struct SoftBusCallbackInfo {
    int32_t socketId = -1;
    CallbackEventType eventType;
    SoftBusSocketInfo socketInfo;
    std::shared_ptr<BytesDataBuffer> data = nullptr;

    explicit SoftBusCallbackInfo(int32_t sid, CallbackEventType evt) : socketId(sid), eventType(std::move(evt))
    {}

    SoftBusCallbackInfo(int32_t sid, CallbackEventType evt, std::shared_ptr<BytesDataBuffer> d)
        : socketId(sid), eventType(std::move(evt)), data(std::move(d))
    {}

    SoftBusCallbackInfo(int32_t sid, CallbackEventType evt, SoftBusSocketInfo info)
        : socketId(sid), eventType(std::move(evt)), socketInfo(std::move(info))
    {}
};

}  // namespace DistributedSchedule
}  // namespace OHOS

#endif  // SOFTBUS_BASE_CALLBACK_INFO_H