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

#include <iomanip>
#include <mutex>
#include <securec.h>
#include <sstream>

#include "napi/native_common.h"
#include "napi/native_node_api.h"

#include "ipc_skeleton.h"
#include "softbus_channel_manager.h"
#include "softbus_communicator.h"
#include "tokenid_kit.h"
#include "trans_log.h"

namespace OHOS {
namespace Softbus {
namespace {
// G.PRE.02: replace function-like macro GET_PARAMS with an inline function.
// Callers declare argc/argv/thisVar locally and pass them by reference/pointer;
// the function returns false on napi_get_cb_info failure (caller returns nullptr).
inline bool GetNapiCbInfo(napi_env env, napi_callback_info info, size_t &argc, napi_value *argv,
                          napi_value &thisVar)
{
    if (napi_get_cb_info(env, info, &argc, argv, &thisVar, nullptr) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_get_cb_info(env, info, &argc, argv, &thisVar, nullptr)");
        return false;
    }
    return true;
}

constexpr int32_t ARG_INDEX_ZERO = 0;
constexpr int32_t ARG_INDEX_ONE = 1;
constexpr int32_t ARG_INDEX_TWO = 2;
constexpr int32_t ARG_COUNT_ONE = 1;
constexpr int32_t ARG_COUNT_TWO = 2;
constexpr int32_t ARG_COUNT_THREE = 3;
constexpr int32_t NAPI_BUF_LENGTH = 1024;
const std::string TAG = "JsSoftBusManager";

const std::vector<std::string> REGISTER_EVENT_TYPES = {EVENT_CONNECT, EVENT_BYTES, EVENT_CLOSE};
}  // namespace

std::vector<uint8_t> ParseInt8Vector(napi_env env, napi_value args)
{
    bool isTypedArray = false;
    if (napi_is_typedarray(env, args, &isTypedArray) != napi_ok || !isTypedArray) {
        TRANS_LOGE(TRANS_SDK, "ParseInt8Vector return");
        return {};
    }

    napi_typedarray_type type;
    size_t length = 0;
    napi_value buffer = nullptr;
    size_t offset = 0;
    if (napi_get_typedarray_info(env, args, &type, &length, nullptr, &buffer, &offset) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_get_typedarray_info(env, args, &type, &length, nullptr, &buffer, &offset)");
        return {};
    }
    if (type != napi_uint8_array) {
        TRANS_LOGE(TRANS_SDK, "cache invalid, not int8");
        return {};
    }

    int32_t *data = nullptr;
    size_t total = 0;
    if (napi_get_arraybuffer_info(env, buffer, reinterpret_cast<void **>(&data), &total) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_get_arraybuffer_info(env, buffer, reinterpret_cast<void **>(&data), &total)");
        return {};
    }
    length = std::min<size_t>(length, (total - offset) / sizeof(uint8_t));
    TRANS_LOGI(
        TRANS_SDK, "ParseInt8Vector len=%{public}zu, total=%{public}zu, offset=%{public}zu", length, total, offset);

    std::vector<uint8_t> result(length);
    if (memcpy_s(result.data(), result.size() * sizeof(uint8_t), data + offset, length * sizeof(uint8_t)) != ERR_OK) {
        TRANS_LOGE(TRANS_SDK, "ParseInt8Vector return");
        return {};
    }
    return result;
}

napi_value GenerateBusinessError(napi_env env, int32_t err, const std::string &msg)
{
    napi_value businessError = nullptr;
    if (napi_create_object(env, &businessError) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_object(env, &businessError)");
        return nullptr;
    }
    napi_value errorCode = nullptr;
    if (napi_create_int32(env, err, &errorCode) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_int32(env, err, &errorCode)");
        return nullptr;
    }
    napi_value errorMsg = nullptr;
    if (napi_create_string_utf8(env, msg.c_str(), NAPI_AUTO_LENGTH, &errorMsg) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_create_string_utf8(env, msg.c_str(), NAPI_AUTO_LENGTH, &errorMsg)");
        return nullptr;
    }
    if (napi_set_named_property(env, businessError, "code", errorCode) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_set_named_property(env, businessError, \"code\", errorCode)");
        return nullptr;
    }
    if (napi_set_named_property(env, businessError, "message", errorMsg) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_set_named_property(env, businessError, \"message\", errorMsg)");
        return nullptr;
    }

    return businessError;
}

napi_value CreateErrorForCall(napi_env env, int32_t code, const std::string &errMsg, bool isAsync = true)
{
    TRANS_LOGI(TRANS_SDK, "CreateErrorForCall code:%{public}d, message:%{public}s", code, errMsg.c_str());
    napi_value error = nullptr;
    if (isAsync) {
        std::string codeStr = std::to_string(code);
        napi_throw_error(env, codeStr.c_str(), errMsg.c_str());
    } else {
        error = GenerateBusinessError(env, code, errMsg);
    }
    return error;
}
int32_t MapToBusinessError(int32_t underlyingErr)
{
    auto it = SOFTBUS_ERR_TO_BUSSINESS_MAP.find(underlyingErr);
    if (it != SOFTBUS_ERR_TO_BUSSINESS_MAP.end()) {
        return it->second;
    }
    // Unmatched errors default to internal error
    return static_cast<int32_t>(BussinessErrorCode::SOFTBUSBASE_INTERNAL);
}

std::string GetBusinessErrorMessage(int32_t code)
{
    switch (code) {
        case SOFTBUSBASE_PERMISSION_DENIED:
            return "Permission denied";
        case SOFTBUSBASE_NOT_SYSTEM_APP:
            return "Not system app";
        case SOFTBUSBASE_ENTERPRISE_POLICY_RESTRICTED:
            return "Enterprise policy restricted";
        case SOFTBUSBASE_INVALID_PARAMS:
            return "Parameter error";
        case SOFTBUSBASE_SOCKET_RESOURCE_LIMIT:
            return "Socket resource limit";
        case SOFTBUSBASE_CAPABILITY_NOT_SUPPORT:
            return "Capability not supported";
        case SOFTBUSBASE_REMOTE_SESSION_NOT_CREATED:
            return "Remote session not created";
        case SOFTBUSBASE_OPERATION_CANCELLED:
            return "Operation cancelled";
        case SOFTBUSBASE_DATA_TOO_LONG:
            return "Data too long";
        case SOFTBUSBASE_SEND_FAILED:
            return "Send failed";
        case SOFTBUSBASE_INTERNAL:
            return "Internal error";
        case SOFTBUSBASE_CALLER_ERROR:
            return "Caller error";
        case SOFTBUSBASE_TEMPORARY_ERROR:
            return "Temporary error, can retry";
        default:
            return "Internal error";
    }
}

napi_value CreateBusinessError(napi_env env, int32_t errCode, bool isAsync = true)
{
    // 1. Map underlying error code to standard business code
    int32_t bizCode = MapToBusinessError(errCode);

    // 2. Get friendly error message for the business code
    std::string errMsg = GetBusinessErrorMessage(bizCode);

    // 3. Throw or generate BusinessError object
    return CreateErrorForCall(env, bizCode, errMsg, isAsync);
}

napi_value CreateBusinessError(napi_env env, int32_t errCode, const std::string &customMsg, bool isAsync = true)
{
    int32_t bizCode = MapToBusinessError(errCode);
    // Use custom message instead of deriving from bizCode
    return CreateErrorForCall(env, bizCode, customMsg, isAsync);
}

bool IsSoftBusError(int32_t errCode)
{
    return SOFTBUS_ERR_TO_BUSSINESS_MAP.find(errCode) != SOFTBUS_ERR_TO_BUSSINESS_MAP.end();
}

bool SoftBusCommunicator::IsSystemApp()
{
    static bool isSystemApp = []() {
        uint64_t tokenId = OHOS::IPCSkeleton::GetSelfTokenID();
        TRANS_LOGI(TRANS_SDK, "[DBG] IsSystemApp tokenId=%{public}llu", (unsigned long long)tokenId);
        bool ret = OHOS::Security::AccessToken::TokenIdKit::IsSystemAppByFullTokenID(tokenId);
        TRANS_LOGI(TRANS_SDK, "[DBG] IsSystemApp result=%{public}d", ret ? 1 : 0);
        return ret;
    }();
    TRANS_LOGI(TRANS_SDK, "[DBG] IsSystemApp cached=%{public}d", isSystemApp ? 1 : 0);
    return isSystemApp;
}

int32_t SoftBusCommunicator::CheckEventType(const std::string &eventType)
{
    if (std::find(REGISTER_EVENT_TYPES.begin(), REGISTER_EVENT_TYPES.end(), eventType) == REGISTER_EVENT_TYPES.end()) {
        TRANS_LOGE(TRANS_SDK, "invalid event type not exist: %{public}s", eventType.c_str());
        return SOFTBUSBASE_INVALID_PARAMS;
    }

    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "event type %{public}s only allow system app", eventType.c_str());
        return SOFTBUSBASE_NOT_SYSTEM_APP;
    }
    return ERR_OK;
}

bool SoftBusCommunicator::JsToString(const napi_env &env, const napi_value &value, const std::string &valueName,
                                     std::string &strValue)
{
    napi_valuetype valueType = napi_undefined;
    if (napi_typeof(env, value, &valueType) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to get argument type");
        return false;
    }

    if (valueType != napi_string) {
        TRANS_LOGE(TRANS_SDK, "Argument must be a string");
        return false;
    }

    size_t valueLen = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &valueLen) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to get string length");
        return false;
    }

    if (valueLen >= NAPI_BUF_LENGTH) {
        TRANS_LOGE(TRANS_SDK, "string length mast < %{public}d", NAPI_BUF_LENGTH);
        return false;
    }

    std::vector<char> buf(NAPI_BUF_LENGTH, 0);
    if (napi_get_value_string_utf8(env, value, buf.data(), valueLen + 1, &valueLen) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to read string value");
        return false;
    }
    strValue.assign(buf.begin(), buf.begin() + valueLen);
    return true;
}

napi_value SoftBusCommunicator::RegisterSoftBusSessionCallback(napi_env env, const std::string &eventType,
                                                               napi_value callback)
{
    TRANS_LOGE(TRANS_SDK, " RegisterSoftBusSessionCallback begin");
    TRANS_LOGE(TRANS_SDK, "called with eventType: %s", eventType.c_str());

    // 1. Validate event type
    int32_t ret = CheckEventType(eventType);
    if (ret != ERR_OK) {
        CreateBusinessError(env, ret, "Invalid eventType", true);
        return nullptr;
    }

    // 2. Validate callback is callable
    if (callback == nullptr) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "callback is nullptr", true);
        return nullptr;
    }
    bool isCallable = false;
    napi_status status = napi_is_callable(env, callback, &isCallable);
    if (status != napi_ok || !isCallable) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to check callback is callable", true);
        return nullptr;
    }

    // 3. Create reference
    napi_ref callbackRef;
    status = napi_create_reference(env, callback, 1, &callbackRef);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to create reference", true);
        return nullptr;
    }

    // 4. Build context and register
    auto type = EventTypeFromString(eventType);
    if (!type.has_value()) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS);
        return nullptr;
    }
    CallbackContext ctx(env, callbackRef, type.value());
    std::shared_ptr<NapiSoftBusListener> listener = std::make_shared<NapiSoftBusListener>(callback, ctx);
    if (!DistributedCollab::SoftBusChannelManager::GetInstance().RegisterEventCallback(type.value(), listener)) {
        CreateBusinessError(env, SOFTBUSBASE_CALLER_ERROR, "Callback limit reached, max 10 per event type", true);
        return nullptr;
    }

    napi_value undefined;
    napi_get_undefined(env, &undefined);
    TRANS_LOGE(TRANS_SDK, "RegisterSoftBusSessionCallback end");

    return undefined;
}

napi_value SoftBusCommunicator::UnRegisterSoftBusSessionCallback(napi_env env, const std::string &eventType,
                                                                 napi_value callback)
{
    TRANS_LOGE(TRANS_SDK, "called with eventType: %{public}s", eventType.c_str());
    // 1. Validate event type
    int32_t ret = CheckEventType(eventType);
    if (ret != ERR_OK) {
        TRANS_LOGE(TRANS_SDK, "Invalid eventType: %{public}s", eventType.c_str());
        CreateBusinessError(env, ret);
        return nullptr;
    }

    // 2. Convert event type to enum
    auto type = EventTypeFromString(eventType);
    if (!type.has_value()) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to convert eventType", true);
        return nullptr;
    }
    CallbackEventType cet = type.value();

    // 3. Call Manager to unregister (callback can be nullptr)

    DistributedCollab::SoftBusChannelManager::GetInstance().UnRegisterEventCallback(cet, callback);

    // 4. Return undefined
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value SoftBusCommunicator::OnBytes(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "onBytes DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    TRANS_LOGE(TRANS_SDK, "OnBytes begin");
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc != ARG_COUNT_TWO) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OnBytes expects 2 arguments", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }
    napi_value callback = argv[1];

    return RegisterSoftBusSessionCallback(env, "onbytes", callback);
}

napi_value SoftBusCommunicator::OffBytes(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "offBytes DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc < 1) {
        TRANS_LOGE(TRANS_SDK, "OffBytes expects at least 1 argument");
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OffBytes expects at least 1 argument", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }

    if (argc >= ARG_COUNT_TWO) {
        return UnRegisterSoftBusSessionCallback(env, "onbytes", argv[1]);
    }
    // When no callback is passed, remove all callbacks of this type
    DistributedCollab::SoftBusChannelManager::GetInstance().UnRegisterEventCallback(CallbackEventType::ON_BYTES,
                                                                                    nullptr);
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value SoftBusCommunicator::OnConnect(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "onConnect DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] onConnect ENTRY");
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc != ARG_COUNT_TWO) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OnConnect expects 2 arguments", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }
    napi_value callback = argv[1];

    return RegisterSoftBusSessionCallback(env, "onconnect", callback);
}

napi_value SoftBusCommunicator::OffConnect(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "offConnect DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc < 1) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OffConnect expects at least 1 argument", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }

    if (argc >= ARG_COUNT_TWO) {
        return UnRegisterSoftBusSessionCallback(env, "onconnect", argv[1]);
    }
    DistributedCollab::SoftBusChannelManager::GetInstance().UnRegisterEventCallback(CallbackEventType::ON_BIND,
                                                                                    nullptr);
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value SoftBusCommunicator::OnClose(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "onClose DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc != ARG_COUNT_TWO) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OnClose expects 2 arguments", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }
    napi_value callback = argv[1];
    // Directly call the modified function with hardcoded event type "onclose"
    return RegisterSoftBusSessionCallback(env, "onclose", callback);
}

napi_value SoftBusCommunicator::OffClose(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "offClose DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO];
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (argc < 1) {
        TRANS_LOGE(TRANS_SDK, "OffClose expects at least 1 argument");
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "OffClose expects at least 1 argument", true);
        return nullptr;
    }

    int32_t sessionId;
    if (!JsToInt32(env, argv[0], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse sessionId", true);
        return nullptr;
    }

    if (argc >= ARG_COUNT_TWO) {
        return UnRegisterSoftBusSessionCallback(env, "onclose", argv[1]);
    }
    DistributedCollab::SoftBusChannelManager::GetInstance().UnRegisterEventCallback(CallbackEventType::ON_CLOSE,
                                                                                    nullptr);
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}

bool ParsePeerNetworkId(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    napi_status status;
    napi_value peerNetworkIdVal;
    status = napi_get_named_property(env, args, "peerNetworkId", &peerNetworkIdVal);
    if (status != napi_ok) {
        CreateBusinessError(
            env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo missing required 'peerNetworkId' property", true);
        return false;
    }
    size_t networkIdLen;
    napi_get_value_string_utf8(env, peerNetworkIdVal, nullptr, 0, &networkIdLen);

    if (networkIdLen > 0) {
        socketInfo.peerNetworkId = new char[networkIdLen + 1];
        napi_get_value_string_utf8(env, peerNetworkIdVal, socketInfo.peerNetworkId, networkIdLen + 1, nullptr);
        TRANS_LOGI(TRANS_SDK, "socketInfo.peerNetworkId :[%{public}s]", socketInfo.peerNetworkId);
    } else {
        socketInfo.peerNetworkId = nullptr;
        TRANS_LOGE(TRANS_SDK, "socketInfo.peerNetworkId = NULL");
    }
    return true;
}

bool ParsePackageName(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    napi_status status;
    napi_value packageNameVal;
    status = napi_get_named_property(env, args, "packageName", &packageNameVal);
    if (status != napi_ok) {
        CreateBusinessError(
            env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo missing required 'packageName' property", true);
        return false;
    }
    size_t packageNameLen;
    napi_get_value_string_utf8(env, packageNameVal, nullptr, 0, &packageNameLen);

    socketInfo.pkgName = new char[packageNameLen + 1];
    napi_get_value_string_utf8(env, packageNameVal, socketInfo.pkgName, packageNameLen + 1, nullptr);
    TRANS_LOGI(TRANS_SDK, "socketInfo.pkgName :[%{public}s]", socketInfo.pkgName);
    return true;
}

bool ParseDataType(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    napi_status status;
    napi_value dataTypeVal;
    status = napi_get_named_property(env, args, "dataType", &dataTypeVal);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo missing required 'dataType' property", true);
        return false;
    }
    int32_t dataType;
    status = napi_get_value_int32(env, dataTypeVal, &dataType);
    if (status != napi_ok) {
        CreateBusinessError(
            env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo 'dataType' must be a number (TransDataType)", true);
        return false;
    }
    if (dataType != static_cast<int>(TransDataType::DATA_TYPE_BYTES)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Invalid TransDataType value", true);
        return false;
    }
    socketInfo.dataType = static_cast<::TransDataType>(dataType);
    TRANS_LOGI(TRANS_SDK, "socketInfo.dataType :[%{public}d]", socketInfo.dataType);
    return true;
}

bool ParseSocketInfoTwo(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    if (!ParsePeerNetworkId(env, args, socketInfo)) {
        return false;
    }
    if (!ParsePackageName(env, args, socketInfo)) {
        return false;
    }
    return ParseDataType(env, args, socketInfo);
}

bool ParseSocketInfo(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    // Parse name
    napi_value nameVal;
    napi_status status = napi_get_named_property(env, args, "name", &nameVal);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo missing required 'name' property", true);
        return false;
    }
    napi_valuetype nameType;
    napi_typeof(env, nameVal, &nameType);
    if (nameType != napi_string) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo 'name' must be a string", true);
        return false;
    }
    size_t nameLen;
    napi_get_value_string_utf8(env, nameVal, nullptr, 0, &nameLen);

    socketInfo.name = new char[nameLen + 1];
    napi_get_value_string_utf8(env, nameVal, socketInfo.name, nameLen + 1, nullptr);
    TRANS_LOGI(TRANS_SDK, "socketInfo.name :[%{public}s]", socketInfo.name);

    // Parse peerName
    napi_value peerNameVal;
    status = napi_get_named_property(env, args, "peerName", &peerNameVal);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "SocketInfo missing required 'peerName' property", true);
        return false;
    }
    size_t peerNameLen;
    napi_get_value_string_utf8(env, peerNameVal, nullptr, 0, &peerNameLen);

    socketInfo.peerName = new char[peerNameLen + 1];
    napi_get_value_string_utf8(env, peerNameVal, socketInfo.peerName, peerNameLen + 1, nullptr);
    TRANS_LOGI(TRANS_SDK, "socketInfo.peerName :[%{public}s]", socketInfo.peerName);
    if (!ParseSocketInfoTwo(env, args, socketInfo)) {
        return false;
    }
    return true;
}

void releaseSocketInfo(SocketInfo &socketInfo)
{
    if (socketInfo.peerNetworkId != nullptr) {
        delete[] socketInfo.peerNetworkId;
        socketInfo.peerNetworkId = nullptr;
    }
    if (socketInfo.pkgName != nullptr) {
        delete[] socketInfo.pkgName;
        socketInfo.pkgName = nullptr;
    }
    if (socketInfo.name != nullptr) {
        delete[] socketInfo.name;
        socketInfo.name = nullptr;
    }
    if (socketInfo.peerName != nullptr) {
        delete[] socketInfo.peerName;
        socketInfo.peerName = nullptr;
    }
}

// InitSocket implementation
napi_value SoftBusCommunicator::NAPI_Global_InitSocket(napi_env env, napi_callback_info info)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] createSocket ENTRY");
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "[DBG] createSocket DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] createSocket system app OK");
    size_t argc = ARG_COUNT_ONE;
    napi_value argv[ARG_COUNT_ONE] = {nullptr};
    napi_value thisVar = nullptr;
    if (!GetNapiCbInfo(env, info, argc, argv, thisVar)) {
        return nullptr;
    }

    // Check if argument type is object
    napi_valuetype argType;
    napi_typeof(env, argv[ARG_INDEX_ZERO], &argType);
    if (argType != napi_object) {
        TRANS_LOGE(TRANS_SDK, "[DBG] createSocket arg type=%{public}d, expect object", (int)argType);
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Socket() argument must be an object (SocketInfo)", true);
        return nullptr;
    }
    // Parse SocketInfo properties
    SocketInfo socketInfo = {};
    if (!ParseSocketInfo(env, argv[ARG_INDEX_ZERO], socketInfo)) {
        TRANS_LOGE(TRANS_SDK, "[DBG] createSocket ParseSocketInfo FAILED");
        releaseSocketInfo(socketInfo);
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to parse SocketInfo", true);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK,
        "[DBG] createSocket ParseSocketInfo OK, name=%{public}s, pkgName=%{public}s, peerName=%{public}s",
               socketInfo.name != nullptr ? socketInfo.name : "(null)",
               socketInfo.pkgName != nullptr ? socketInfo.pkgName : "(null)",
               socketInfo.peerName != nullptr ? socketInfo.peerName : "(null)");

    // Call softbus interface
    int32_t socketId = DistributedCollab::SoftBusChannelManager::GetInstance().InitSocket(socketInfo);
    TRANS_LOGI(TRANS_SDK, "[DBG] createSocket InitSocket returned socketId=%{public}d", socketId);
    if (IsSoftBusError(socketId)) {
        TRANS_LOGE(TRANS_SDK, "[DBG] createSocket InitSocket FAILED errorCode=%{public}d", socketId);
        releaseSocketInfo(socketInfo);
        return CreateBusinessError(env, socketId, true);
    }
    // Free all dynamically allocated memory
    releaseSocketInfo(socketInfo);

    // Return socket ID
    napi_value result;
    napi_create_int32(env, socketId, &result);
    TRANS_LOGI(TRANS_SDK, "[DBG] createSocket SUCCESS socketId=%{public}d", socketId);
    return result;
}

bool SoftBusCommunicator::JsToInt32(const napi_env &env, const napi_value &value, int32_t &strValue)
{
    TRANS_LOGD(TRANS_SDK, "called.");
    napi_valuetype valueType = napi_undefined;
    if (napi_typeof(env, value, &valueType) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to get argument type");
        return false;
    }

    if (valueType != napi_number) {
        TRANS_LOGE(TRANS_SDK, "Argument must be a number");
        return false;
    }

    if (napi_get_value_int32(env, value, &strValue) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to get number value");
        return false;
    }
    return true;
}

bool SoftBusCommunicator::JsToConnectionConfig(const napi_env &env, const napi_value &jsValue,
                                               std::vector<QosTV> &qosTVs)
{
    bool isArray = false;
    if (napi_is_array(env, jsValue, &isArray) != napi_ok || !isArray) {
        TRANS_LOGE(TRANS_SDK, "JsToConnectionConfig: input is not an array");
        return false;
    }

    uint32_t arrayLength = 0;
    if (napi_get_array_length(env, jsValue, &arrayLength) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "JsToConnectionConfig: failed to get array length");
        return false;
    }

    qosTVs.clear();
    qosTVs.reserve(arrayLength);

    for (uint32_t i = 0; i < arrayLength; ++i) {
        napi_value jsElement = nullptr;
        if (napi_get_element(env, jsValue, i, &jsElement) != napi_ok) {
            return false;
        }

        napi_valuetype valueType = napi_undefined;
        if (napi_typeof(env, jsElement, &valueType) != napi_ok || valueType != napi_object) {
            return false;
        }

        QosTV tv{};

        napi_value jsQos = nullptr;
        napi_get_named_property(env, jsElement, "qos", &jsQos);
        uint32_t qosValue = 0;
        napi_get_value_uint32(env, jsQos, &qosValue);
        tv.qos = static_cast<QosType>(qosValue);

        napi_value jsVal = nullptr;
        napi_get_named_property(env, jsElement, "value", &jsVal);
        int32_t intVal = 0;
        napi_get_value_int32(env, jsVal, &intVal);
        tv.value = intVal;

        qosTVs.push_back(tv);
    }

    return true;
}

napi_value SoftBusCommunicator::Listen(napi_env env, napi_callback_info info)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] listen ENTRY");
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "[DBG] listen DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO] = {nullptr};
    napi_value thisVar = nullptr;
    if (!GetNapiCbInfo(env, info, argc, argv, thisVar)) {
        return nullptr;
    }
    if (argc != ARG_COUNT_TWO) {
        TRANS_LOGE(TRANS_SDK, "[DBG] listen argc=%{public}zu, expect 2", argc);
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "CheckArgsCount failed", true);
        return nullptr;
    }
    int32_t sessionId = -1;
    if (!JsToInt32(env, argv[ARG_INDEX_ZERO], sessionId)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to unwrap sessionId.", true);
        return nullptr;
    }
    std::vector<QosTV> qosTVs;
    if (!JsToConnectionConfig(env, argv[ARG_INDEX_ONE], qosTVs)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to unwrap connectionConfig.", true);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] listen sessionId=%{public}d, QosTVSize=%{public}zu", sessionId, qosTVs.size());
    int32_t ret = DistributedCollab::SoftBusChannelManager::GetInstance().Listen(sessionId, qosTVs);
    TRANS_LOGI(TRANS_SDK, "[DBG] listen ret=%{public}d", ret);
    if (IsSoftBusError(ret)) {
        TRANS_LOGE(TRANS_SDK, "[DBG] listen FAILED errorCode=%{public}d", ret);
        return CreateBusinessError(env, ret, true);
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] listen SUCCESS");
    return nullptr;
}

static bool ParseUserDataArg(napi_env env, size_t argc, napi_value *argv)
{
    if (argc < ARG_COUNT_THREE || argv[ARG_INDEX_TWO] == nullptr) {
        return true;
    }
    bool isArrayBuffer = false;
    if (napi_is_arraybuffer(env, argv[ARG_INDEX_TWO], &isArrayBuffer) != napi_ok || !isArrayBuffer) {
        TRANS_LOGE(TRANS_SDK, "JsToUserData: input is not an ArrayBuffer");
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Third argument must be an ArrayBuffer", true);
        return false;
    }
    void *data = nullptr;
    size_t byteLength = 0;
    if (napi_get_arraybuffer_info(env, argv[ARG_INDEX_TWO], &data, &byteLength) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "JsToUserData: failed to get arraybuffer info");
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to get ArrayBuffer info", true);
        return false;
    }
    TRANS_LOGI(TRANS_SDK, "parse NAPI_Global_Bind userdata completed");
    return true;
}

napi_value SoftBusCommunicator::NAPI_Global_Bind(napi_env env, napi_callback_info info)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] connect ENTRY");
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "[DBG] connect DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_THREE;
    napi_value argv[ARG_COUNT_THREE] = {nullptr};
    napi_value thisVar = nullptr;
    if (!GetNapiCbInfo(env, info, argc, argv, thisVar)) {
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] connect argc=%{public}zu", argc);
    if (argc < ARG_COUNT_TWO) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "CheckArgsCount failed.", true);
        return nullptr;
    }

    napi_valuetype argType;
    napi_typeof(env, argv[ARG_INDEX_ZERO], &argType);
    if (argType != napi_number) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Bind() argument must be a number (socket ID)", true);
        return nullptr;
    }

    int32_t socketId;
    napi_get_value_int32(env, argv[ARG_INDEX_ZERO], &socketId);
    TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind socketId :[%{public}d]", socketId);

    std::vector<QosTV> qosTVs;
    if (!JsToConnectionConfig(env, argv[ARG_INDEX_ONE], qosTVs)) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Failed to unwrap connectionConfig.", true);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind qosCount: [%{public}zu] (matches array length)", qosTVs.size());

    if (!ParseUserDataArg(env, argc, argv)) {
        return nullptr;
    }

    return ConnectAsync(env, socketId, qosTVs);
}

void SoftBusCommunicator::ExecuteConnect(napi_env env, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    if (asyncData == nullptr || env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "asyncData or env is nullptr");
        return;
    }

    int32_t sockId = asyncData->sessionId;
    std::vector<QosTV> qosTV = asyncData->qosTV;
    int32_t bindResult = DistributedCollab::SoftBusChannelManager::GetInstance().Bind(sockId, qosTV);
    TRANS_LOGI(TRANS_SDK, "[DBG] connect Bind returned result=%{public}d, sockId=%{public}d", bindResult, sockId);
    asyncData->result = bindResult;
    asyncData->callbackExecuted = true;
}

void SoftBusCommunicator::CompleteAsyncConnectWork(napi_env env, napi_status status, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called real connect callback.");
    if (data == nullptr) {
        TRANS_LOGE(TRANS_SDK, "Async data is null");
        return;
    }
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    napi_deferred deferred = asyncData->deferred;
    napi_async_work asyncWork = asyncData->asyncWork;
    int32_t connectResult = asyncData->result;

    // delete async work
    if (asyncWork != nullptr) {
        napi_delete_async_work(env, asyncWork);
        TRANS_LOGI(TRANS_SDK, "release asyncWork");
    }

    // free asyncData (regardless of success or failure)
    delete asyncData;
    TRANS_LOGI(TRANS_SDK, "release async data");

    // Resolve or reject promise based on result
    if (connectResult < 0) {
        // Bind failed, reject and throw business error
        napi_reject_deferred(env, deferred, CreateBusinessError(env, connectResult, false));
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind reject, result: %{public}d", connectResult);
    } else {
        napi_value connectResultObj;
        napi_create_int32(env, connectResult, &connectResultObj);
        napi_resolve_deferred(env, deferred, connectResultObj);
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind resolve, result: %{public}d", connectResult);
    }
}

napi_value SoftBusCommunicator::ConnectAsync(napi_env env, int32_t socketId, std::vector<QosTV> &qosTV)
{
    napi_deferred deferred;
    napi_value promise = nullptr;
    if (napi_create_promise(env, &deferred, &promise) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_promise(env, &deferred, &promise)");
        return nullptr;
    }

    AsyncConnectCallbackInfo *asyncCallbackInfo = new AsyncConnectCallbackInfo();
    asyncCallbackInfo->deferred = deferred;
    asyncCallbackInfo->sessionId = socketId;
    asyncCallbackInfo->qosTV = qosTV;

    napi_value asyncResourceName;
    if (napi_create_string_utf8(env, "connectAsync", NAPI_AUTO_LENGTH, &asyncResourceName) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_create_string_utf8(env, \"connectAsync\", NAPI_AUTO_LENGTH, &asyncResourceName)");
        return nullptr;
    }

    napi_status status = napi_create_async_work(env,
                                                nullptr,
                                                asyncResourceName,
                                                ExecuteConnect,
                                                CompleteAsyncConnectWork,
                                                static_cast<void *>(asyncCallbackInfo),
                                                &asyncCallbackInfo->asyncWork);
    if (status != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to create async work.");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessError(env, SOFTBUSBASE_INTERNAL, false));
        return promise;
    }

    if (napi_queue_async_work(env, asyncCallbackInfo->asyncWork) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to queue async work.");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessError(env, SOFTBUSBASE_INTERNAL, false));
        return promise;
    }
    return promise;
}

std::optional<CallbackEventType> SoftBusCommunicator::EventTypeFromString(const std::string &eventType)
{
    static const std::unordered_map<std::string, CallbackEventType> kEventTypeMap = {
        {EVENT_CONNECT, CallbackEventType::ON_BIND},
        {EVENT_BYTES, CallbackEventType::ON_BYTES},
        {EVENT_CLOSE, CallbackEventType::ON_CLOSE},
    };

    auto it = kEventTypeMap.find(eventType);
    if (it == kEventTypeMap.end()) {
        return std::nullopt;  // Unknown type
    }
    return it->second;
}

void SoftBusCommunicator::ExecuteSendBytes(napi_env env, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    if (asyncData == nullptr || env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "asyncData or env is nullptr");
        return;
    }

    int32_t sockId = asyncData->sessionId;
    TRANS_LOGI(TRANS_SDK, "ExecuteSendBytes sessionid :[%{public}d]", sockId);

    std::vector<uint8_t> bytesData = asyncData->bytesData;
    uint8_t *dataBuffer = bytesData.data();

    uint32_t dataLen = (uint32_t)bytesData.size();
    int32_t sendBytesResult = ::SendBytes(sockId, dataBuffer, dataLen);
    TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes sendBytesResult :[%{public}d]", sendBytesResult);

    asyncData->result = sendBytesResult;
    asyncData->callbackExecuted = true;
}

void SoftBusCommunicator::CompleteSendBytes(napi_env env, napi_status status, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called real sendBytes callback.");
    if (data == nullptr) {
        TRANS_LOGE(TRANS_SDK, "Async data is null");
        return;
    }
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    napi_deferred deferred = asyncData->deferred;
    napi_async_work asyncWork = asyncData->asyncWork;
    int32_t sendBytesResult = asyncData->result;

    // delete async work
    if (asyncWork != nullptr) {
        napi_delete_async_work(env, asyncWork);
        TRANS_LOGI(TRANS_SDK, "release asyncWork");
    }

    // free asyncData (regardless of success or failure)
    delete asyncData;
    TRANS_LOGI(TRANS_SDK, "release async data");

    TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes sendBytesResult :[%{public}d]", sendBytesResult);
    // Resolve or reject promise based on result
    if (sendBytesResult != 0) {
        // SendBytes failed, reject with business error
        napi_reject_deferred(env, deferred, CreateBusinessError(env, sendBytesResult, false));
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes reject, result: %{public}d", sendBytesResult);
    } else {
        napi_value result;
        napi_create_int32(env, sendBytesResult, &result);
        napi_resolve_deferred(env, deferred, result);
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes resolve, result: %{public}d", sendBytesResult);
    }
}

napi_value SoftBusCommunicator::SendBytesAsync(napi_env env, int32_t socketId, std::vector<uint8_t> &data)
{
    TRANS_LOGI(TRANS_SDK, "SendBytesAsync sessionid :[%{public}d]", socketId);

    napi_deferred deferred;
    napi_value promise = nullptr;
    if (napi_create_promise(env, &deferred, &promise) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_promise(env, &deferred, &promise)");
        return nullptr;
    }

    AsyncConnectCallbackInfo *asyncCallbackInfo = new AsyncConnectCallbackInfo();
    asyncCallbackInfo->deferred = deferred;
    asyncCallbackInfo->sessionId = socketId;
    asyncCallbackInfo->bytesData = data;

    napi_value asyncResourceName;
    if (napi_create_string_utf8(env, "sendBytesAsync", NAPI_AUTO_LENGTH, &asyncResourceName) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_create_string_utf8(env, \"sendBytesAsync\", NAPI_AUTO_LENGTH, &asyncResourceName)");
        return nullptr;
    }

    napi_status status = napi_create_async_work(env,
                                                nullptr,
                                                asyncResourceName,
                                                ExecuteSendBytes,
                                                CompleteSendBytes,
                                                static_cast<void *>(asyncCallbackInfo),
                                                &asyncCallbackInfo->asyncWork);
    if (status != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to create async work.");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessError(env, SOFTBUSBASE_INTERNAL, false));
        return promise;
    }

    if (napi_queue_async_work(env, asyncCallbackInfo->asyncWork) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "Failed to queue async work.");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessError(env, SOFTBUSBASE_INTERNAL, false));
        return promise;
    }
    return promise;
}

napi_value SoftBusCommunicator::NAPI_Global_SendBytes(napi_env env, napi_callback_info info)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] sendBytes ENTRY");
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "[DBG] sendBytes DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    size_t argc = ARG_COUNT_TWO;
    napi_value argv[ARG_COUNT_TWO] = {nullptr};
    napi_value thisVar = nullptr;
    if (!GetNapiCbInfo(env, info, argc, argv, thisVar)) {
        return nullptr;
    }
    if (argc != ARG_COUNT_TWO) {
        TRANS_LOGE(TRANS_SDK, "[DBG] sendBytes argc=%{public}zu, expect 2", argc);
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "CheckArgsCount failed.", true);
        return nullptr;
    }
    // check param type
    napi_valuetype argType;
    napi_typeof(env, argv[ARG_INDEX_ZERO], &argType);
    if (argType != napi_number) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "SendBytes() argument must be a number (socket ID)", true);
        return nullptr;
    }
    // parse params
    int32_t socketId;
    napi_status status = napi_get_value_int32(env, argv[ARG_INDEX_ZERO], &socketId);
    TRANS_LOGI(TRANS_SDK, "[DBG] sendBytes socketId=%{public}d, dataLen from JS", socketId);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Invalid socket ID (must be an integer)", true);
        return nullptr;
    }
    std::vector<uint8_t> bytesData = ParseInt8Vector(env, argv[ARG_INDEX_ONE]);
    TRANS_LOGI(TRANS_SDK, "[DBG] sendBytes parsed data size=%{public}zu", bytesData.size());
    return SendBytesAsync(env, socketId, bytesData);
}

napi_value SoftBusCommunicator::NAPI_Global_Shutdown(napi_env env, napi_callback_info info)
{
    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "close DENIED: not system app (202)");
        CreateBusinessError(env, SOFTBUSBASE_NOT_SYSTEM_APP);
        return nullptr;
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] close ENTRY");
    // 1. Retrieve arguments (expect 1 argument: socket ID)
    size_t argc = 1;  // Expected 1 argument
    napi_value args[1] = {nullptr};
    napi_get_cb_info(env, info, &argc, args, nullptr, nullptr);

    // 2. Validate argument count
    if (argc < 1) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Shutdown() requires 1 argument (socket ID)", true);
        return nullptr;
    }

    // 3. Validate argument type (must be a number)
    napi_valuetype argType;
    napi_typeof(env, args[0], &argType);
    if (argType != napi_number) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Shutdown() argument must be a number (socket ID)", true);
        return nullptr;
    }

    // 4. Convert TS number to C++ int32_t (socket ID)
    int32_t socketId;
    napi_status status = napi_get_value_int32(env, args[0], &socketId);

    TRANS_LOGI(TRANS_SDK, "NAPI_Global_Shutdown socketId :[%{public}d]", socketId);
    if (status != napi_ok) {
        CreateBusinessError(env, SOFTBUSBASE_INVALID_PARAMS, "Invalid socket ID (must be an integer)", true);
        return nullptr;
    }

    // 5. Invoke the actual close logic (e.g. close socket connection)
    DistributedCollab::SoftBusChannelManager::GetInstance().Close(socketId);

    // 6. Return undefined (corresponds to TS void)
    napi_value result;
    napi_get_undefined(env, &result);
    TRANS_LOGI(TRANS_SDK, "NAPI_Global_Shutdown end");
    return result;
}

void ExportTransDataType(napi_env env, napi_value exports)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportTransDataType ENTRY");
    napi_value obj = nullptr;
    napi_create_object(env, &obj);

    napi_value typeBytes = nullptr;
    napi_create_int32(env, static_cast<int32_t>(TransDataType::DATA_TYPE_BYTES), &typeBytes);
    napi_set_named_property(env, obj, "DATA_TYPE_BYTES", typeBytes);

    napi_set_named_property(env, exports, "TransDataType", obj);
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportTransDataType DONE");
}

void ExportQosType(napi_env env, napi_value exports)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportQosType ENTRY");
    napi_value obj = nullptr;
    napi_create_object(env, &obj);

    napi_value val = nullptr;
    napi_create_int32(env, static_cast<int32_t>(QosType::QOS_TYPE_MIN_BW), &val);
    napi_set_named_property(env, obj, "QOS_TYPE_MIN_BW", val);
    napi_create_int32(env, static_cast<int32_t>(QosType::QOS_TYPE_MAX_WAIT_TIMEOUT), &val);
    napi_set_named_property(env, obj, "QOS_TYPE_MAX_WAIT_TIMEOUT", val);
    napi_create_int32(env, static_cast<int32_t>(QosType::QOS_TYPE_MIN_LATENCY), &val);
    napi_set_named_property(env, obj, "QOS_TYPE_MIN_LATENCY", val);
    napi_create_int32(env, static_cast<int32_t>(QosType::QOS_TYPE_MAX_IDLE_TIMEOUT), &val);
    napi_set_named_property(env, obj, "QOS_TYPE_MAX_IDLE_TIMEOUT", val);
    napi_create_int32(env, static_cast<int32_t>(QosType::QOS_TYPE_REUSE_BE), &val);
    napi_set_named_property(env, obj, "QOS_TYPE_REUSE_BE", val);

    napi_set_named_property(env, exports, "QosType", obj);
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportQosType DONE");
}

void ExportFunctions(napi_env env, napi_value exports)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportFunctions ENTRY");

    struct FuncEntry { const char *name; napi_callback cb; };
    static FuncEntry funcs[] = {
        { "createSocket", SoftBusCommunicator::NAPI_Global_InitSocket },
        { "listen",       SoftBusCommunicator::Listen },
        { "sendBytes",    SoftBusCommunicator::NAPI_Global_SendBytes },
        { "connect",      SoftBusCommunicator::NAPI_Global_Bind },
        { "close",        SoftBusCommunicator::NAPI_Global_Shutdown },
        { "onConnect",    SoftBusCommunicator::OnConnect },
        { "onBytes",      SoftBusCommunicator::OnBytes },
        { "onClose",      SoftBusCommunicator::OnClose },
        { "offConnect",   SoftBusCommunicator::OffConnect },
        { "offBytes",     SoftBusCommunicator::OffBytes },
        { "offClose",     SoftBusCommunicator::OffClose },
    };

    for (size_t i = 0; i < sizeof(funcs) / sizeof(funcs[0]); i++) {
        napi_value fn = nullptr;
        napi_status s = napi_create_function(env, funcs[i].name, NAPI_AUTO_LENGTH, funcs[i].cb, nullptr, &fn);
        if (s != napi_ok) {
            TRANS_LOGE(TRANS_SDK,
                "[DBG] ExportFunctions napi_create_function FAILED i=%{public}zu name=%{public}s status=%{public}d",
                       i, funcs[i].name, (int)s);
            continue;
        }
        s = napi_set_named_property(env, exports, funcs[i].name, fn);
        if (s != napi_ok) {
            TRANS_LOGE(TRANS_SDK,
                "[DBG] ExportFunctions napi_set_named_property FAILED i=%{public}zu name=%{public}s status=%{public}d",
                       i, funcs[i].name, (int)s);
        } else {
            TRANS_LOGI(TRANS_SDK, "[DBG] ExportFunctions exported [%{public}zu] %{public}s OK", i, funcs[i].name);
        }
    }
    TRANS_LOGI(TRANS_SDK, "[DBG] ExportFunctions DONE");
}

napi_value RegisterNodeModule(napi_env env, napi_value exports)
{
    TRANS_LOGI(TRANS_SDK, "[DBG] RegisterNodeModule ENTRY");
    ExportFunctions(env, exports);
    ExportQosType(env, exports);
    ExportTransDataType(env, exports);
    TRANS_LOGI(TRANS_SDK, "[DBG] RegisterNodeModule DONE — socket/qos/enum exported");
    return exports;
}
}  // namespace Softbus
}  // namespace OHOS