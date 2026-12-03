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

#ifndef SOFTBUS_COMMUNICATOR_H
#define SOFTBUS_COMMUNICATOR_H

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "napi/native_api.h"
#include "napi_softbus_listener.h"
#include "socket.h"
#include "softbus_error_code.h"

namespace OHOS {
namespace Softbus {
enum class TransDataType : int32_t { DATA_TYPE_BYTES = 2 };

enum BussinessErrorCode : int32_t {
    // Permission and policy errors (201 ~ 203)
    SOFTBUSBASE_PERMISSION_DENIED = 201,             // Permission denied, need ohos.permission.ACCESS_SOFTBUS_SYS_HAP.
    SOFTBUSBASE_NOT_SYSTEM_APP = 202,                // Permission denied, A non-system application calls a system API.
    SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED = 203,  // This function is prohibited by enterprise management policies.

    // Parameter and capability errors (401, 2000004, 801)
    SOFTBUSBASE_INVALID_PARAMS = 401,  // Parameter error. Possible causes: 1. Mandatory parameters are left
                                       // unspecified; 2. Incorrect parameter types; 3. Parameter verification failed.
    SOFTBUSBASE_SOCKET_RESOURCE_LIMIT = 2000004,  // socket resource out of limit, max allowance = 20.
    SOFTBUSBASE_CAPABILITY_NOT_SUPPORT =
        801,  // Capability not supported. Failed to call the API due to limited device capabilities.

    // Data transfer errors (2005xxx range)
    SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED = 2005001,  // Remote session not created.
    SOFTBUSBASE_OPERATION_CANCELLED = 2005002,         // Operation cancelled by user.
    SOFTBUSBASE_DATA_TOO_LONG = 2005003,               // Data too long.
    SOFTBUSBASE_SEND_FAILED = 2005004,                 // Send failed.

    // SoftBus general business errors (200xxxx range)
    SOFTBUSBASE_INTERNAL = 2000001,         // Internal error, It can be ignored.
    SOFTBUSBASE_CALLER_ERROR = 2000002,     // Caller error.
    SOFTBUSBASE_TEMPORARY_ERROR = 2000003,  // Temporary error, can retry.
};

const std::unordered_map<int32_t, BussinessErrorCode> SOFTBUS_ERR_TO_BUSSINESS_MAP{
    // ==================== 0. Business code self-mapping (for direct business code input) ====================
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

    // ==================== 1. Permission errors -> 201 ====================
    {SOFTBUS_PERMISSION_DENIED, SOFTBUSBASE_PERMISSION_DENIED},
    {SOFTBUS_ACCESS_TOKEN_DENIED, SOFTBUSBASE_PERMISSION_DENIED},

    // ==================== 2. Non-system app call -> 202 ====================
    {SOFTBUS_PERMISSION_SERVER_DENIED, SOFTBUSBASE_NOT_SYSTEM_APP},
    {SOFTBUS_NOT_SYSTEM_APP, SOFTBUSBASE_NOT_SYSTEM_APP},

    // ==================== 3. Enterprise/policy/account restriction -> 203 ====================
    {SOFTBUS_NETWORK_PC_RESTRICT, SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED},
    {SOFTBUS_ACCOUNT_CONSTRAINT_ENABLE, SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED},

    // ==================== 4. Parameter errors -> 401 ====================
    {SOFTBUS_INVALID_PARAM, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_INVALID_PKGNAME, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_SESSION_ID, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_SESSION_NAME, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_CHANNEL_TYPE, SOFTBUSBASE_INVALID_PARAMS},
    {SOFTBUS_TRANS_INVALID_DATA_LENGTH, SOFTBUSBASE_INVALID_PARAMS},

    // ==================== 5. Socket resource limit -> 2000004 ====================
    {SOFTBUS_TRANS_SESSION_CNT_EXCEEDS_LIMIT, SOFTBUSBASE_SOCKET_RESOURCE_LIMIT},

    // ==================== 6. Device capability not supported -> 801 ====================
    {SOFTBUS_CONN_BR_DISABLE_ERR, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_FUNC_NOT_SUPPORT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_NOT_IMPLEMENT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_TRANS_FUNC_NOT_SUPPORT, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_BLUETOOTH_OFF, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},
    {SOFTBUS_WIFI_OFF, SOFTBUSBASE_CAPABILITY_NOT_SUPPORT},

    // ==================== 7. Session server not created -> 2005001 ====================
    {SOFTBUS_TRANS_SESSIONSERVER_NOT_CREATED, SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED},

    // ==================== 8. User cancelled -> 2005002 ====================
    {SOFTBUS_TRANS_STOP_BIND_BY_CANCEL, SOFTBUSBASE_OPERATION_CANCELLED},

    // ==================== 9. Data too long -> 2005003 ====================
    {SOFTBUS_TRANS_SEND_LEN_BEYOND_LIMIT, SOFTBUSBASE_DATA_TOO_LONG},

    // ==================== 10. Send failed -> 2005004 ====================
    {SOFTBUS_CONN_BR_UNDERLAY_WRITE_FAIL, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUS_TRANS_PROXY_SENDMSG_ERR, SOFTBUSBASE_SEND_FAILED},
    {SOFTBUS_TRANS_SEND_TCP_DATA_FAILED, SOFTBUSBASE_SEND_FAILED},

    // ==================== 11. Internal error -> 2000001 ====================
    {SOFTBUS_CONN_BR_UNDERLAY_CONNECT_FAIL, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_CONN_INTERNAL_ERR, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_AUTH_INNER_ERR, SOFTBUSBASE_INTERNAL},
    {SOFTBUS_TRANS_INIT_FAILED, SOFTBUSBASE_INTERNAL},

    // ==================== 12. Caller/state error -> 2000002 ====================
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

    // ==================== 13. Temporary error (retryable) -> 2000003 ====================
    {SOFTBUS_TRANS_STOP_BIND_BY_TIMEOUT, SOFTBUSBASE_TEMPORARY_ERROR},
    {SOFTBUS_TRANS_HANDSHAKE_TIMEOUT, SOFTBUSBASE_TEMPORARY_ERROR},
    {SOFTBUS_CONN_BR_SOCKET_CONNECT_ERR, SOFTBUSBASE_TEMPORARY_ERROR},
};

const std::unordered_map<int32_t, std::string> BUSINESS_ERROR_MSG_MAP{
    {SOFTBUSBASE_PERMISSION_DENIED, "Permission denied"},
    {SOFTBUSBASE_NOT_SYSTEM_APP, "Not system app"},
    {SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED, "Enterprise policy restricted"},
    {SOFTBUSBASE_INVALID_PARAMS, "Parameter error"},
    {SOFTBUSBASE_SOCKET_RESOURCE_LIMIT, "Socket resource limit"},
    {SOFTBUSBASE_CAPABILITY_NOT_SUPPORT, "Capability not supported"},
    {SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED, "Remote session not created"},
    {SOFTBUSBASE_OPERATION_CANCELLED, "Operation cancelled"},
    {SOFTBUSBASE_DATA_TOO_LONG, "Data too long"},
    {SOFTBUSBASE_SEND_FAILED, "Send failed"},
    {SOFTBUSBASE_INTERNAL, "Internal error"},
    {SOFTBUSBASE_CALLER_ERROR, "Caller error"},
    {SOFTBUSBASE_TEMPORARY_ERROR, "Temporary error, can retry"},
};

struct AsyncConnectCallbackInfo {
    napi_async_work asyncWork = nullptr;
    napi_deferred deferred = nullptr;
    int32_t sessionId;
    std::vector<uint8_t> bytesData;
    std::vector<QosTV> qosTV;
    int32_t result;
    bool callbackExecuted = false;
};

class SoftBusCommunicator {
public:
    SoftBusCommunicator() = default;
    ~SoftBusCommunicator() = default;

    static napi_value NAPI_Global_InitSocket(napi_env env, napi_callback_info info);
    static napi_value NAPI_Global_Bind(napi_env env, napi_callback_info info);
    static napi_value NAPI_Global_SendBytes(napi_env env, napi_callback_info info);
    static napi_value NAPI_Global_Shutdown(napi_env env, napi_callback_info info);
    static napi_value Listen(napi_env env, napi_callback_info info);
    static napi_value OnConnect(napi_env env, napi_callback_info info);
    static napi_value OnBytes(napi_env env, napi_callback_info info);
    static napi_value OnClose(napi_env env, napi_callback_info info);
    static napi_value OffConnect(napi_env env, napi_callback_info info);
    static napi_value OffBytes(napi_env env, napi_callback_info info);
    static napi_value OffClose(napi_env env, napi_callback_info info);

private:
    static int32_t CheckEventType(const std::string &eventType);
    static bool JsToConnectionConfig(const napi_env &env, const napi_value &jsValue, std::vector<QosTV> &qosTVs);
    static bool JsToInt32(const napi_env &env, const napi_value &value, int32_t &strValue);
    static bool JsToString(const napi_env &env, const napi_value &value, const std::string &valueName,
                           std::string &strValue);
    static bool IsSystemApp();
    static void ExecuteConnect(napi_env env, void *data);
    static void CompleteAsyncConnectWork(napi_env env, napi_status status, void *data);
    static napi_value ConnectAsync(napi_env env, int32_t socketId, std::vector<QosTV> &qosTV);
    static void ExecuteSendBytes(napi_env env, void *data);
    static void CompleteSendBytes(napi_env env, napi_status status, void *data);
    static napi_value SendBytesAsync(napi_env env, int32_t socketId, std::vector<uint8_t> &data);
    static napi_value RegisterSoftBusSessionCallback(napi_env env, const std::string &eventType, napi_value callback);
    static napi_value UnRegisterSoftBusSessionCallback(napi_env env, const std::string &eventType, napi_value callback);

    static std::optional<CallbackEventType> EventTypeFromString(const std::string &eventType);
};

napi_value RegisterNodeModule(napi_env env, napi_value exports);
}  // namespace Softbus
}  // namespace OHOS
#endif  // SOFTBUS_COMMUNICATOR_H