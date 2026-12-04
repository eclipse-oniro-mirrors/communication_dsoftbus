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

#include "napi_softbus_base.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "comm_log.h"
#include "napi/native_common.h"
#include "napi/native_node_api.h"
#include "securec.h"
#include "socket.h"
#include "softbus_error_code.h"
#include "trans_log.h"
#include "trans_type.h"

namespace Communication {
namespace OHOS::Softbus {

#define ARGS_ONE 1
#define ARGS_TWO 2
#define ARGS_THREE 3

/* Upper bounds of the string fields in SocketInfo (interfaces/kits/transport/trans_type.h). */
constexpr size_t SOCKET_NAME_MAX_LEN = 255;
constexpr size_t SOCKET_NETWORK_ID_MAX_LEN = 64;
constexpr size_t SOCKET_PKG_NAME_MAX_LEN = 64;

static const char *EVENT_CONNECT = "onconnect";
static const char *EVENT_BYTES = "onbytes";
static const char *EVENT_CLOSE = "onclose";

static const std::vector<std::string> REGISTER_EVENT_TYPES = {EVENT_CONNECT, EVENT_BYTES, EVENT_CLOSE};

/* ---- callback data types ---- */

enum class CallbackEventType : int32_t { ON_BIND = 0, ON_BYTES = 1, ON_CLOSE = 2, DEFAULT = 3 };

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

struct SoftbusSocketInfo {
    std::string name;
    std::string networkId;
    std::string packageName;
    int32_t dataType;
};

struct SoftbusCallbackInfo {
    int32_t sessionId = -1;
    CallbackEventType eventType;
    SoftbusSocketInfo socketInfo;
    std::shared_ptr<BytesDataBuffer> data = nullptr;

    explicit SoftbusCallbackInfo(int32_t sid, CallbackEventType evt) : sessionId(sid), eventType(evt)
    {}

    SoftbusCallbackInfo(int32_t sid, CallbackEventType evt, std::shared_ptr<BytesDataBuffer> d)
        : sessionId(sid), eventType(evt), data(std::move(d))
    {}

    SoftbusCallbackInfo(int32_t sid, CallbackEventType evt, SoftbusSocketInfo info)
        : sessionId(sid), eventType(evt), socketInfo(std::move(info))
    {}
};

struct CallbackContext {
    napi_env env = nullptr;
    napi_ref callbackRef = nullptr;
    napi_threadsafe_function tsfn = nullptr;
    CallbackEventType eventType = CallbackEventType::DEFAULT;

    explicit CallbackContext(napi_env env_, napi_ref callbackRef_, CallbackEventType eventType_)
        : env(env_), callbackRef(callbackRef_), eventType(eventType_)
    {}
};

/* Shared async-work context for the connect/sendBytes promise APIs. */
struct AsyncConnectCallbackInfo {
    napi_async_work asyncWork = nullptr;
    napi_deferred deferred = nullptr;
    int32_t sessionId = -1;
    std::vector<QosTV> qosTV;
    std::vector<uint8_t> bytesData;
    int32_t result = 0;
    bool callbackExecuted = false;
};

class NapiSoftbusListener {
public:
    explicit NapiSoftbusListener(napi_value callback, const CallbackContext &ctx);
    ~NapiSoftbusListener();

    CallbackContext GetCallbackCtx();

private:
    std::optional<CallbackContext> callbackContext_;

    static void CallJsMethod(napi_env env, napi_value callback, void * /* context */, void *data);
    static napi_value WrapTransDataBuffer(napi_env &env, const std::shared_ptr<BytesDataBuffer> &dataBuffer);
    static napi_value WrapSoftbusCallbackInfo(napi_env &env, const SoftbusCallbackInfo &eventCallbackInfo);
};

static constexpr size_t kEventTypeCount = 3;
static constexpr size_t kMaxCallbacksPerEvent = 10;
/* Bounded queue for the JS callback; prevents unbounded growth when the JS thread is busy. */
static constexpr size_t MAX_TSFN_QUEUE_SIZE = 64;

/* Listeners are grouped by socket id and, within a socket, by event type. The IDL declares
   onConnect(socket, cb)/offConnect(socket, cb), so a registration is only ever addressed by
   (socketId, eventType, callback); keeping a flat per-event list would deliver one socket's
   events to every socket of the app and make offConnect(socketA) drop socketB's callbacks. */
using EventListenerList = std::array<std::vector<std::shared_ptr<NapiSoftbusListener>>, kEventTypeCount>;
struct SocketListeners {
    std::map<int32_t, EventListenerList> bySocket;

    EventListenerList &Of(int32_t socketId)
    {
        return bySocket[socketId];
    }

    void EraseSocket(int32_t socketId)
    {
        bySocket.erase(socketId);
    }
};

class SoftbusChannelManager final {
public:
    static SoftbusChannelManager &GetInstance();

    int32_t InitSocket(SocketInfo info);
    int32_t Listen(int32_t sessionId, std::vector<QosTV> qosTVs);
    int32_t Bind(int32_t sessionId, std::vector<QosTV> qosTVs);
    void Close(int32_t sessionId);

    static void OnBytes(int32_t socketId, const void *data, const uint32_t dataLen);
    static void OnBind(int32_t socketId, PeerSocketInfo info);
    static void OnClose(int32_t socketId, ShutdownReason reason);

    bool RegisterEventCallback(int32_t socketId, CallbackEventType callbackEventType,
                               std::shared_ptr<NapiSoftbusListener> listener);
    void UnregisterEventCallback(int32_t socketId, CallbackEventType type, napi_value target);
    void UnregisterAllTypes();
    void UnregisterAllOfSocket(int32_t socketId);
    void UnregisterAllOfType(int32_t socketId, size_t idx);
    void UnregisterMatching(int32_t socketId, size_t idx, napi_value target);
    std::vector<std::shared_ptr<NapiSoftbusListener>> TakeAllOfSocket(int32_t socketId);
    static bool IsListenerMatching(const std::shared_ptr<NapiSoftbusListener> &listener, napi_value target);
    void NotifyListeners(const SoftbusCallbackInfo &callbackInfo);

private:
    SoftbusChannelManager() = default;
    ~SoftbusChannelManager() = default;
    SoftbusChannelManager(const SoftbusChannelManager &) = delete;
    SoftbusChannelManager &operator=(const SoftbusChannelManager &) = delete;
    SoftbusChannelManager(SoftbusChannelManager &&) = delete;
    SoftbusChannelManager &operator=(SoftbusChannelManager &&) = delete;

    std::mutex mutex_;
    SocketListeners listeners_;
};

/* ---- async work engine ---- */

/* Build the package name locally from PerceptionType (no access token / no special permission
   needed). The same type always maps to the same pkgName, so start/stop/query stay consistent
   across calls without the NAPI extracting the caller's bundle name. */
static const char *BuildPkgNameFromType(PerceptionType type)
{
    switch (type) {
        case PERCEPTION_TYPE_COLLABORATIVE_WAKE:
            return "perception_collaborative_wake";
        default:
            return "perception_unknown";
    }
}

static void ExecutePerception(napi_env env, void *data)
{
    PerceptionContext *ctx = static_cast<PerceptionContext *>(data);
    (void)env;
    int32_t ret = SOFTBUS_OK;
    const char *pkg = BuildPkgNameFromType(ctx->type);
    switch (ctx->opType) {
        case PERCEPTION_OP_START_ADV:
            ret = StartPerceptionAdv(pkg, ctx->type, &ctx->advParam);
            break;
        case PERCEPTION_OP_SET_HIGH_FREQ:
            ret = SetPerceptionAdvHighFreq(pkg, ctx->type, &ctx->advParam);
            break;
        case PERCEPTION_OP_STOP_ADV:
            ret = StopPerceptionAdv(pkg, ctx->type);
            break;
        case PERCEPTION_OP_START_SCAN:
            ret = StartPerceptionScan(pkg, ctx->type, ctx->cycle);
            break;
        case PERCEPTION_OP_STOP_SCAN:
            ret = StopPerceptionScan(pkg, ctx->type);
            break;
        case PERCEPTION_OP_GET_DEVICE_LIST:
            ret = GetPerceptionDeviceList(pkg, ctx->type, &ctx->deviceList, &ctx->deviceCount);
            break;
        default:
            ret = SOFTBUS_INVALID_PARAM;
            break;
    }
    ctx->resultCode = ConvertToJsErrcode(ret);
    COMM_LOGI(COMM_SDK, "perception op=%{public}d ret=%{public}d jsCode=%{public}d",
        ctx->opType, ret, ctx->resultCode);
}

static void CompletePerception(napi_env env, napi_status status, void *data)
{
    PerceptionContext *ctx = static_cast<PerceptionContext *>(data);
    if (ctx->resultCode != SOFTBUS_BASE_OK) {
        COMM_LOGE(COMM_SDK, "reject op=%{public}d code=%{public}d", ctx->opType, ctx->resultCode);
        napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, ctx->resultCode));
        goto cleanup;
    }
    if (ctx->opType == PERCEPTION_OP_GET_DEVICE_LIST) {
        napi_value result = BuildDeviceListResult(env, ctx->deviceList, ctx->deviceCount);
        if (result == nullptr) {
            napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        } else {
            napi_resolve_deferred(env, ctx->deferred, result);
        }
    } else {
        napi_value undefined = nullptr;
        if (napi_get_undefined(env, &undefined) != napi_ok) {
            napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        } else {
            napi_resolve_deferred(env, ctx->deferred, undefined);
        }
    }

cleanup:
    if (ctx->deviceList != nullptr) {
        FreePerceptionDeviceList(ctx->deviceList);
        ctx->deviceList = nullptr;
    }
    napi_delete_async_work(env, ctx->work);
    delete ctx;
}

static napi_value CreatePerceptionAsyncWork(napi_env env, PerceptionContext *ctx, const char *name)
{
    napi_value promise = nullptr;
    napi_value resourceName = nullptr;
    napi_status status = napi_create_promise(env, &ctx->deferred, &promise);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create promise failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        delete ctx;
        return nullptr;
    }
    status = napi_create_string_utf8(env, name, NAPI_AUTO_LENGTH, &resourceName);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create resource name failed");
        napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        delete ctx;
        return promise;
    }
    status = napi_create_async_work(env, nullptr, resourceName, ExecutePerception, CompletePerception, ctx,
        &ctx->work);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create async work failed");
        napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        delete ctx;
        return promise;
    }
    status = napi_queue_async_work(env, ctx->work);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "queue async work failed");
        napi_delete_async_work(env, ctx->work);
        ctx->work = nullptr;
        napi_reject_deferred(env, ctx->deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        delete ctx;
        return promise;
    }
    return promise;
}


static bool PreCheck(napi_env env)
{
    if (!IsSystemApp()) {
        COMM_LOGE(COMM_SDK, "not system app");
        ThrowBusinessError(env, SOFTBUS_BASE_PERMISSION_SYSTEMAPI_ERR);
        return false;
    }
    if (!CheckPermission()) {
        COMM_LOGE(COMM_SDK, "permission denied");
        ThrowBusinessError(env, SOFTBUS_BASE_PERMISSION_ERR);
        return false;
    }
    return true;
}

static napi_value NapiStartPerceptionAdv(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_START_ADV;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    if (argc >= ARGS_TWO && !ParseCustomData(env, argv[1], ctx->advParam)) {
        COMM_LOGE(COMM_SDK, "parse customData failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "StartPerceptionAdv");
}

static napi_value NapiSetPerceptionAdvHighFreq(napi_env env, napi_callback_info info)
{
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_SET_HIGH_FREQ;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    if (argc >= ARGS_TWO && !ParseCustomData(env, argv[1], ctx->advParam)) {
        COMM_LOGE(COMM_SDK, "parse customData failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "SetPerceptionAdvHighFreq");
}

static napi_value NapiStopPerceptionAdv(napi_env env, napi_callback_info info)
{
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_ONE;
    napi_value argv[ARGS_ONE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_STOP_ADV;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "StopPerceptionAdv");
}

static napi_value NapiStartPerceptionScan(napi_env env, napi_callback_info info)
{
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_TWO) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_START_SCAN;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    if (!ParsePerceptionCycle(env, argv[1], ctx->cycle)) {
        COMM_LOGE(COMM_SDK, "parse perception cycle failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "StartPerceptionScan");
}

static napi_value NapiStopPerceptionScan(napi_env env, napi_callback_info info)
{
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_ONE;
    napi_value argv[ARGS_ONE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_STOP_SCAN;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "StopPerceptionScan");
}

static napi_value NapiGetPerceptionDeviceList(napi_env env, napi_callback_info info)
{
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_ONE;
    napi_value argv[ARGS_ONE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    auto *ctx = new (std::nothrow) PerceptionContext();
    if (ctx == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc ctx failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    ctx->opType = PERCEPTION_OP_GET_DEVICE_LIST;
    if (!ParsePerceptionType(env, argv[0], ctx->type)) {
        COMM_LOGE(COMM_SDK, "parse perception type failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        delete ctx;
        return nullptr;
    }
    return CreatePerceptionAsyncWork(env, ctx, "GetPerceptionDeviceList");
}

/* Expose d.ts enums (PerceptionType / PerceptionCycle) on the exports object. */

/* ---- callback types implementation ---- */

BytesDataBuffer::BytesDataBuffer(uint32_t capacity)
{
    if (capacity != 0 && capacity < MAX_BUFFER_SIZE) {
        uint8_t *buffer = new (std::nothrow) uint8_t[capacity]{0};
        if (buffer == nullptr) {
            return;
        }
        data_ = buffer;
        capacity_ = capacity;
    }
}

BytesDataBuffer::BytesDataBuffer(const void *data, uint32_t dataLen)
{
    if (data == nullptr || dataLen == 0 || dataLen >= MAX_BUFFER_SIZE) {
        return;
    }
    uint8_t *buffer = new (std::nothrow) uint8_t[dataLen]{0};
    if (buffer == nullptr) {
        return;
    }
    if (memcpy_s(buffer, dataLen, data, dataLen) != EOK) {
        delete[] buffer;
        return;
    }
    data_ = buffer;
    capacity_ = dataLen;
}

BytesDataBuffer::~BytesDataBuffer()
{
    if (data_ != nullptr) {
        delete[] data_;
        data_ = nullptr;
    }
}

uint32_t BytesDataBuffer::Size()
{
    return capacity_;
}

uint8_t *BytesDataBuffer::Data()
{
    return data_;
}

NapiSoftbusListener::NapiSoftbusListener(napi_value callback, const CallbackContext &ctx)
{
    callbackContext_.emplace(ctx);
    napi_env env = callbackContext_->env;
    if (env == nullptr) {
        COMM_LOGE(COMM_SDK, "env is nullptr");
        return;
    }
    napi_value resourceName = nullptr;
    if (napi_create_string_utf8(env, "SoftbusCallback", NAPI_AUTO_LENGTH, &resourceName) != napi_ok) {
        COMM_LOGE(COMM_SDK, "create tsfn resource name failed");
        return;
    }
    /* max_queue_size is bounded so that a slow JS thread cannot grow the queue without limit. */
    napi_status status = napi_create_threadsafe_function(env,
                                                         callback,
                                                         nullptr,
                                                         resourceName,
                                                         MAX_TSFN_QUEUE_SIZE,
                                                         1,
                                                         nullptr,
                                                         nullptr,
                                                         nullptr,
                                                         NapiSoftbusListener::CallJsMethod,
                                                         &callbackContext_->tsfn);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create threadsafe function failed, status=%{public}d", static_cast<int32_t>(status));
        callbackContext_->tsfn = nullptr;
    }
}

NapiSoftbusListener::~NapiSoftbusListener()
{
    if (!callbackContext_.has_value()) {
        return;
    }
    if (callbackContext_->tsfn != nullptr) {
        /* Use release (not abort) so that payloads already queued still reach CallJsMethod,
           which owns and frees them; abort would drop them and leak. */
        (void)napi_release_threadsafe_function(callbackContext_->tsfn, napi_tsfn_release);
        callbackContext_->tsfn = nullptr;
    }
    if (callbackContext_->env != nullptr && callbackContext_->callbackRef != nullptr) {
        (void)napi_delete_reference(callbackContext_->env, callbackContext_->callbackRef);
        callbackContext_->callbackRef = nullptr;
    }
}

CallbackContext NapiSoftbusListener::GetCallbackCtx()
{
    if (!callbackContext_.has_value()) {
        return CallbackContext(nullptr, nullptr, CallbackEventType::DEFAULT);
    }
    return callbackContext_.value();
}

void NapiSoftbusListener::CallJsMethod(napi_env env, napi_value callback, void * /* context */, void *data)
{
    /* Per NAPI contract the payload is owned by this callback; take ownership up front so that
       every return path (including early returns) releases it. */
    std::unique_ptr<SoftbusCallbackInfo> callbackInfo(static_cast<SoftbusCallbackInfo *>(data));
    if (callbackInfo == nullptr) {
        COMM_LOGE(COMM_SDK, "callbackInfo is nullptr");
        return;
    }
    if (env == nullptr) {
        COMM_LOGE(COMM_SDK, "env is nullptr");
        return;
    }

    napi_value argv[] = {WrapSoftbusCallbackInfo(env, *callbackInfo)};
    if (argv[0] == nullptr) {
        COMM_LOGE(COMM_SDK, "wrap callback info failed");
        return;
    }
    napi_value undefined = nullptr;
    if (napi_get_undefined(env, &undefined) != napi_ok) {
        COMM_LOGE(COMM_SDK, "get undefined failed");
        return;
    }
    napi_status status = napi_call_function(env, undefined, callback, sizeof(argv) / sizeof(argv[0]), argv, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "call JS function failed, status=%{public}d", static_cast<int32_t>(status));
    }
}

napi_value NapiSoftbusListener::WrapTransDataBuffer(napi_env &env, const std::shared_ptr<BytesDataBuffer> &dataBuffer)
{
    size_t dataSize = dataBuffer->Size();
    uint8_t *data = dataBuffer->Data();

    napi_value arrayBuffer;
    void *arrayBufferData;
    if (napi_create_arraybuffer(env, dataSize, &arrayBufferData, &arrayBuffer) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_create_arraybuffer(env, dataSize, &arrayBufferData, &arrayBuffer)");
        return nullptr;
    }

    int32_t ret = memcpy_s(arrayBufferData, dataSize, data, dataSize);
    if (ret != EOK) {
        TRANS_LOGE(TRANS_SDK, "memory copy failed, ret %{public}d", ret);
        return nullptr;
    }
    return arrayBuffer;
}

napi_value NapiSoftbusListener::WrapSoftbusCallbackInfo(napi_env &env, const SoftbusCallbackInfo &eventCallbackInfo)
{
    napi_value jsObject;
    napi_create_object(env, &jsObject);

    napi_value jsSocketId;
    napi_create_int32(env, eventCallbackInfo.sessionId, &jsSocketId);
    napi_set_named_property(env, jsObject, "socketId", jsSocketId);

    if (eventCallbackInfo.data != nullptr) {
        napi_value jsDataBuffer = WrapTransDataBuffer(env, eventCallbackInfo.data);
        napi_set_named_property(env, jsObject, "data", jsDataBuffer);
    }

    // parse peer socket info
    napi_value jsPeerSocketInfoObject;
    napi_create_object(env, &jsPeerSocketInfoObject);
    if (!eventCallbackInfo.socketInfo.name.empty()) {
        napi_value jsName;
        napi_create_string_utf8(env, eventCallbackInfo.socketInfo.name.c_str(), NAPI_AUTO_LENGTH, &jsName);
        napi_set_named_property(env, jsPeerSocketInfoObject, "name", jsName);
    }

    if (!eventCallbackInfo.socketInfo.networkId.empty()) {
        napi_value jsNetworkId;
        napi_create_string_utf8(env, eventCallbackInfo.socketInfo.networkId.c_str(), NAPI_AUTO_LENGTH, &jsNetworkId);
        napi_set_named_property(env, jsPeerSocketInfoObject, "networkId", jsNetworkId);
    }

    if (!eventCallbackInfo.socketInfo.packageName.empty()) {
        napi_value jsPackageName;
        napi_create_string_utf8(
            env, eventCallbackInfo.socketInfo.packageName.c_str(), NAPI_AUTO_LENGTH, &jsPackageName);
        napi_set_named_property(env, jsPeerSocketInfoObject, "packageName", jsPackageName);
    }

    napi_value jsDataType;
    napi_create_int32(env, eventCallbackInfo.socketInfo.dataType, &jsDataType);
    napi_set_named_property(env, jsPeerSocketInfoObject, "dataType", jsDataType);

    napi_set_named_property(env, jsObject, "peerSocketInfo", jsPeerSocketInfoObject);
    return jsObject;
}

SoftbusChannelManager &SoftbusChannelManager::GetInstance()
{
    static auto instance = new SoftbusChannelManager();
    return *instance;
}

ISocketListener channelManagerListener = {
    .OnBind = SoftbusChannelManager::OnBind,
    .OnShutdown = SoftbusChannelManager::OnClose,
    .OnBytes = SoftbusChannelManager::OnBytes,
};

int32_t SoftbusChannelManager::InitSocket(SocketInfo info)
{
    TRANS_LOGI(TRANS_SDK, "start create server socket");
    int32_t socket = ::Socket(info);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", socket);
    return socket;
}

int32_t SoftbusChannelManager::Listen(int32_t sessionId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start listen server socket");
    int32_t ret = ::Listen(sessionId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

int32_t SoftbusChannelManager::Bind(int32_t sessionId, std::vector<QosTV> qosTVs)
{
    TRANS_LOGI(TRANS_SDK, "start bind server socket");
    int32_t ret = ::Bind(sessionId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), &channelManagerListener);
    TRANS_LOGI(TRANS_SDK, "finish, socket id: %{public}d", ret);
    return ret;
}

void SoftbusChannelManager::Close(int32_t sessionId)
{
    COMM_LOGI(COMM_SDK, "close socket=%{public}d", sessionId);
    ::Shutdown(sessionId);
    /* Drop the callbacks registered on this socket; they can never fire again and would
       otherwise stay alive until the process exits. */
    UnregisterAllOfSocket(sessionId);
}

void SoftbusChannelManager::NotifyListeners(const SoftbusCallbackInfo &callbackInfo)
{
    /* Snapshot the listener objects (not the raw tsfn handles): holding a shared_ptr keeps
       the listener - and therefore its threadsafe function - alive for the whole dispatch.
       Releasing the lock first avoids running user callbacks under mutex_ and lets an
       unregister that races with this dispatch destroy the listener only after we are done. */
    std::vector<std::shared_ptr<NapiSoftbusListener>> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto idx = static_cast<size_t>(callbackInfo.eventType);
        if (idx >= kEventTypeCount) {
            COMM_LOGE(COMM_SDK, "invalid event type=%{public}zu", idx);
            return;
        }
        auto it = listeners_.bySocket.find(callbackInfo.sessionId);
        if (it == listeners_.bySocket.end() || it->second[idx].empty()) {
            COMM_LOGD(COMM_SDK, "no listener for socket=%{public}d, event=%{public}zu",
                      callbackInfo.sessionId, idx);
            return;
        }
        snapshot = it->second[idx];
    }

    for (auto &listener : snapshot) {
        if (listener == nullptr) {
            continue;
        }
        napi_threadsafe_function tsfn = listener->GetCallbackCtx().tsfn;
        if (tsfn == nullptr) {
            continue;
        }
        auto *payload = new (std::nothrow) SoftbusCallbackInfo(callbackInfo);
        if (payload == nullptr) {
            COMM_LOGE(COMM_SDK, "alloc payload failed");
            continue;
        }
        napi_status status = napi_call_threadsafe_function(tsfn, payload, napi_tsfn_nonblocking);
        if (status != napi_ok) {
            COMM_LOGE(COMM_SDK, "call tsfn failed: %{public}d", static_cast<int32_t>(status));
            delete payload;
        }
    }
}

void SoftbusChannelManager::OnBind(int32_t socketId, PeerSocketInfo info)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusSocketInfo socketInfo{info.name, info.networkId, info.pkgName, info.dataType};
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BIND, socketInfo);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

void SoftbusChannelManager::OnBytes(int32_t socketId, const void *data, const uint32_t dataLen)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    std::shared_ptr<BytesDataBuffer> buffer = std::make_shared<BytesDataBuffer>(data, dataLen);
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_BYTES, buffer);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

void SoftbusChannelManager::OnClose(int32_t socketId, ShutdownReason reason)
{
    if (socketId <= 0) {
        TRANS_LOGE(TRANS_SDK, "invalid socketId: %{public}d", socketId);
        return;
    }
    SoftbusCallbackInfo callbackInfo(socketId, CallbackEventType::ON_CLOSE);
    SoftbusChannelManager::GetInstance().NotifyListeners(callbackInfo);
    TRANS_LOGI(TRANS_SDK, "add update channel task into handler");
}

bool SoftbusChannelManager::RegisterEventCallback(int32_t socketId, CallbackEventType type,
                                                 std::shared_ptr<NapiSoftbusListener> listener)
{
    if (listener == nullptr) {
        COMM_LOGE(COMM_SDK, "listener is nullptr");
        return false;
    }
    /* Reject a listener whose threadsafe function failed to be created; otherwise NotifyListeners
       would hand an invalid handle to napi_call_threadsafe_function. */
    if (listener->GetCallbackCtx().tsfn == nullptr) {
        COMM_LOGE(COMM_SDK, "listener tsfn is invalid");
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    auto idx = static_cast<size_t>(type);
    if (idx >= kEventTypeCount) {
        COMM_LOGE(COMM_SDK, "invalid event type=%{public}zu", idx);
        return false;
    }
    if (socketId < 0) {
        COMM_LOGE(COMM_SDK, "invalid socket id=%{public}d", socketId);
        return false;
    }
    auto &vec = listeners_.Of(socketId)[idx];
    if (vec.size() >= kMaxCallbacksPerEvent) {
        COMM_LOGE(COMM_SDK, "callback limit reached, socket=%{public}d, type=%{public}zu", socketId, idx);
        return false;
    }
    vec.push_back(listener);
    COMM_LOGI(COMM_SDK, "register ok, socket=%{public}d, type=%{public}zu, count=%{public}zu",
              socketId, idx, vec.size());
    return true;
}

/* Removes every registration of a socket (all event types). Returns the removed listeners so
   that the caller can release them outside the lock. */
std::vector<std::shared_ptr<NapiSoftbusListener>> SoftbusChannelManager::TakeAllOfSocket(int32_t socketId)
{
    std::vector<std::shared_ptr<NapiSoftbusListener>> collected;
    auto it = listeners_.bySocket.find(socketId);
    if (it == listeners_.bySocket.end()) {
        return collected;
    }
    for (auto &vec : it->second) {
        for (auto &listener : vec) {
            collected.push_back(listener);
        }
        vec.clear();
    }
    listeners_.EraseSocket(socketId);
    return collected;
}

void SoftbusChannelManager::UnregisterAllTypes()
{
    std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto &entry : listeners_.bySocket) {
            for (auto &vec : entry.second) {
                for (auto &listener : vec) {
                    toDelete.push_back(listener);
                }
                vec.clear();
            }
        }
        listeners_.bySocket.clear();
        COMM_LOGI(COMM_SDK, "unregister all: collected %{public}zu listeners", toDelete.size());
    }
    toDelete.clear();
}

void SoftbusChannelManager::UnregisterAllOfSocket(int32_t socketId)
{
    std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        toDelete = TakeAllOfSocket(socketId);
        COMM_LOGI(COMM_SDK, "unregister socket=%{public}d: collected %{public}zu listeners",
                  socketId, toDelete.size());
    }
    toDelete.clear();
}

void SoftbusChannelManager::UnregisterAllOfType(int32_t socketId, size_t idx)
{
    std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = listeners_.bySocket.find(socketId);
        if (it == listeners_.bySocket.end()) {
            return;
        }
        auto &vec = it->second[idx];
        for (auto &listener : vec) {
            toDelete.push_back(listener);
        }
        vec.clear();
        COMM_LOGI(COMM_SDK, "unregister socket=%{public}d, type=%{public}zu: collected %{public}zu listeners",
                  socketId, idx, toDelete.size());
    }
    toDelete.clear();
}

bool SoftbusChannelManager::IsListenerMatching(const std::shared_ptr<NapiSoftbusListener> &listener,
                                               napi_value target)
{
    napi_value stored = nullptr;
    CallbackContext ctx = listener->GetCallbackCtx();
    if (ctx.env == nullptr || ctx.callbackRef == nullptr) {
        return false;
    }
    if (napi_get_reference_value(ctx.env, ctx.callbackRef, &stored) != napi_ok) {
        return false;
    }
    bool equal = false;
    napi_strict_equals(ctx.env, stored, target, &equal);
    return equal;
}

void SoftbusChannelManager::UnregisterMatching(int32_t socketId, size_t idx, napi_value target)
{
    std::vector<std::shared_ptr<NapiSoftbusListener>> toDelete;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = listeners_.bySocket.find(socketId);
        if (it == listeners_.bySocket.end()) {
            return;
        }
        auto &vec = it->second[idx];
        auto newEnd = std::remove_if(vec.begin(), vec.end(),
                                     [&](const std::shared_ptr<NapiSoftbusListener> &listener) {
                                         if (IsListenerMatching(listener, target)) {
                                             toDelete.push_back(listener);
                                             return true;
                                         }
                                         return false;
                                     });
        vec.erase(newEnd, vec.end());
        COMM_LOGI(COMM_SDK, "unregister socket=%{public}d, type=%{public}zu: removed %{public}zu listeners",
                  socketId, idx, toDelete.size());
    }
    toDelete.clear();
}

void SoftbusChannelManager::UnregisterEventCallback(int32_t socketId, CallbackEventType type,
                                                   napi_value target)
{
    COMM_LOGI(COMM_SDK, "unregister begin, socket=%{public}d, type=%{public}d",
              socketId, static_cast<int32_t>(type));

    if (type == CallbackEventType::DEFAULT) {
        /* offConnect/offBytes/offClose without a callback and without a usable socket id:
           keep the historical "remove everything" behaviour only when no socket is given. */
        if (socketId < 0) {
            UnregisterAllTypes();
        } else {
            UnregisterAllOfSocket(socketId);
        }
        return;
    }
    auto idx = static_cast<size_t>(type);
    if (idx >= kEventTypeCount) {
        COMM_LOGE(COMM_SDK, "invalid event type=%{public}zu", idx);
        return;
    }
    if (socketId < 0) {
        COMM_LOGE(COMM_SDK, "invalid socket id=%{public}d", socketId);
        return;
    }
    if (target == nullptr) {
        UnregisterAllOfType(socketId, idx);
        return;
    }
    UnregisterMatching(socketId, idx, target);
}

/* ---- JsToInt32 ---- */
static bool JsToInt32(const napi_env &env, const napi_value &value, int32_t &strValue)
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

/* ---- JsToConnectionConfig ---- */
static bool JsToConnectionConfig(const napi_env &env, const napi_value &jsValue,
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

/* ---- ParseInt8Vector ---- */
/* Returns false on a type/parse error; true with an empty vector for a zero-length payload. */
static bool ParseInt8Vector(napi_env env, napi_value args, std::vector<uint8_t> &outData)
{
    bool isTypedArray = false;
    if (napi_is_typedarray(env, args, &isTypedArray) != napi_ok || !isTypedArray) {
        TRANS_LOGE(TRANS_SDK, "argument is not a typed array");
        return false;
    }

    napi_typedarray_type type;
    size_t length = 0;
    napi_value buffer = nullptr;
    size_t offset = 0;
    if (napi_get_typedarray_info(env, args, &type, &length, nullptr, &buffer, &offset) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_get_typedarray_info(env, args, &type, &length, nullptr, &buffer, &offset)");
        return false;
    }
    if (type != napi_uint8_array) {
        TRANS_LOGE(TRANS_SDK, "typed array is not uint8");
        return false;
    }

    uint8_t *data = nullptr;
    size_t total = 0;
    if (napi_get_arraybuffer_info(env, buffer, reinterpret_cast<void **>(&data), &total) != napi_ok) {
        TRANS_LOGE(TRANS_SDK,
                   "napi call failed, theCall: %{public}s",
                   "napi_get_arraybuffer_info(env, buffer, reinterpret_cast<void **>(&data), &total)");
        return false;
    }
    if (offset > total) {
        TRANS_LOGE(TRANS_SDK, "invalid offset=%{public}zu, total=%{public}zu", offset, total);
        return false;
    }
    length = std::min<size_t>(length, (total - offset) / sizeof(uint8_t));
    TRANS_LOGI(
        TRANS_SDK, "ParseInt8Vector len=%{public}zu, total=%{public}zu, offset=%{public}zu", length, total, offset);

    /* An empty payload is valid: callers may send a zero-length byte stream. Return an empty
       vector instead of failing on memcpy_s(nullptr, 0, ...), which reports ESNULLP. */
    outData.clear();
    if (length == 0 || data == nullptr) {
        return true;
    }

    outData.assign(length, 0);
    if (memcpy_s(outData.data(), outData.size() * sizeof(uint8_t),
        data + offset, length * sizeof(uint8_t)) != EOK) {
        TRANS_LOGE(TRANS_SDK, "memcpy failed, len=%{public}zu", length);
        outData.clear();
        return false;
    }
    return true;
}

/* ---- ParseUserDataArg ---- */
static bool ParseUserDataArg(napi_env env, size_t argc, napi_value *argv)
{
    if (argc < ARGS_THREE || argv[2] == nullptr) {
        return true;
    }
    bool isArrayBuffer = false;
    if (napi_is_arraybuffer(env, argv[2], &isArrayBuffer) != napi_ok || !isArrayBuffer) {
        TRANS_LOGE(TRANS_SDK, "JsToUserData: input is not an ArrayBuffer");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    void *data = nullptr;
    size_t byteLength = 0;
    if (napi_get_arraybuffer_info(env, argv[2], &data, &byteLength) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "JsToUserData: failed to get arraybuffer info");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    TRANS_LOGI(TRANS_SDK, "parse NAPI_Global_Bind userdata completed");
    return true;
}

/* ---- ParsePeerNetworkId ---- */
/* Reads a string property into a newly allocated, NUL-terminated buffer.
   Returns false (and leaves *out null) when the property is missing, not a string, empty
   or longer than maxLen. The caller owns the returned buffer (release via releaseSocketInfo). */
static bool ParseOptionalString(napi_env env, napi_value args, const char *propName, size_t maxLen,
                                char **out, bool allowEmpty)
{
    *out = nullptr;
    napi_value value = nullptr;
    if (napi_get_named_property(env, args, propName, &value) != napi_ok) {
        COMM_LOGE(COMM_SDK, "property %{public}s missing", propName);
        return false;
    }
    napi_valuetype valueType = napi_undefined;
    if (napi_typeof(env, value, &valueType) != napi_ok || valueType != napi_string) {
        COMM_LOGE(COMM_SDK, "property %{public}s is not a string", propName);
        return false;
    }
    size_t len = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &len) != napi_ok) {
        COMM_LOGE(COMM_SDK, "read length of %{public}s failed", propName);
        return false;
    }
    if (len > maxLen) {
        COMM_LOGE(COMM_SDK, "property %{public}s too long, len=%{public}zu, max=%{public}zu", propName, len, maxLen);
        return false;
    }
    if (len == 0) {
        if (!allowEmpty) {
            COMM_LOGE(COMM_SDK, "property %{public}s is empty", propName);
            return false;
        }
        return true;
    }
    char *buffer = new (std::nothrow) char[len + 1]();
    if (buffer == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc %{public}s failed", propName);
        return false;
    }
    size_t copied = 0;
    if (napi_get_value_string_utf8(env, value, buffer, len + 1, &copied) != napi_ok || copied != len) {
        COMM_LOGE(COMM_SDK, "copy %{public}s failed", propName);
        delete[] buffer;
        return false;
    }
    COMM_LOGI(COMM_SDK, "parse %{public}s ok, len=%{public}zu", propName, len);
    *out = buffer;
    return true;
}

/* peerNetworkId is optional in the IDL: absent/empty means "not specified". */
static bool ParsePeerNetworkId(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    napi_value value = nullptr;
    if (napi_get_named_property(env, args, "peerNetworkId", &value) != napi_ok) {
        return true;
    }
    napi_valuetype valueType = napi_undefined;
    if (napi_typeof(env, value, &valueType) != napi_ok || valueType == napi_undefined || valueType == napi_null) {
        return true;
    }
    if (!ParseOptionalString(env, args, "peerNetworkId", SOCKET_NETWORK_ID_MAX_LEN, &socketInfo.peerNetworkId, true)) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    return true;
}

/* ---- ParsePackageName ---- */
static bool ParsePackageName(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    if (!ParseOptionalString(env, args, "packageName", SOCKET_PKG_NAME_MAX_LEN, &socketInfo.pkgName, false)) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    return true;
}

/* ---- ParseDataType ---- */
static bool ParseDataType(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    napi_status status;
    napi_value dataTypeVal;
    status = napi_get_named_property(env, args, "dataType", &dataTypeVal);
    if (status != napi_ok) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    int32_t dataType;
    status = napi_get_value_int32(env, dataTypeVal, &dataType);
    if (status != napi_ok) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    if (dataType != static_cast<int>(TransDataType::DATA_TYPE_BYTES)) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    socketInfo.dataType = static_cast<::TransDataType>(dataType);
    TRANS_LOGI(TRANS_SDK, "socketInfo.dataType :[%{public}d]", socketInfo.dataType);
    return true;
}

/* ---- ParseSocketInfoTwo ---- */
static bool ParseSocketInfoTwo(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    if (!ParsePeerNetworkId(env, args, socketInfo)) {
        return false;
    }
    if (!ParsePackageName(env, args, socketInfo)) {
        return false;
    }
    return ParseDataType(env, args, socketInfo);
}

/* ---- ParseSocketInfo ---- */
static bool ParseSocketInfo(napi_env env, napi_value args, SocketInfo &socketInfo)
{
    if (!ParseOptionalString(env, args, "name", SOCKET_NAME_MAX_LEN, &socketInfo.name, false)) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    if (!ParseOptionalString(env, args, "peerName", SOCKET_NAME_MAX_LEN, &socketInfo.peerName, false)) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return false;
    }
    if (!ParseSocketInfoTwo(env, args, socketInfo)) {
        return false;
    }
    return true;
}

/* ---- releaseSocketInfo ---- */
static void releaseSocketInfo(SocketInfo &socketInfo)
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

/* ---- CheckEventType ---- */
static int32_t CheckEventType(const std::string &eventType)
{
    if (std::find(REGISTER_EVENT_TYPES.begin(), REGISTER_EVENT_TYPES.end(), eventType) == REGISTER_EVENT_TYPES.end()) {
        TRANS_LOGE(TRANS_SDK, "invalid event type not exist: %{public}s", eventType.c_str());
        return SOFTBUS_BASE_INVALID_PARAM;
    }

    if (!IsSystemApp()) {
        TRANS_LOGE(TRANS_SDK, "event type %{public}s only allow system app", eventType.c_str());
        return SOFTBUS_BASE_PERMISSION_SYSTEMAPI_ERR;
    }
    return SOFTBUS_OK;
}

/* ---- EventTypeFromString ---- */
static std::optional<CallbackEventType> EventTypeFromString(const std::string &eventType)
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

/* ---- ExecuteConnect ---- */
static void ExecuteConnect(napi_env env, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    if (asyncData == nullptr || env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "asyncData or env is nullptr");
        return;
    }

    int32_t sockId = asyncData->sessionId;
    std::vector<QosTV> qosTV = asyncData->qosTV;
    int32_t bindResult = Softbus::SoftbusChannelManager::GetInstance().Bind(sockId, qosTV);
    TRANS_LOGI(TRANS_SDK, "[DBG] connect Bind returned result=%{public}d, sockId=%{public}d", bindResult, sockId);
    asyncData->result = bindResult;
    asyncData->callbackExecuted = true;
}

/* ---- CompleteAsyncConnectWork ---- */
static void CompleteAsyncConnectWork(napi_env env, napi_status status, void *data)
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
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, ConvertToJsErrcode(connectResult)));
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind reject, result: %{public}d", connectResult);
    } else {
        napi_value connectResultObj;
        napi_create_int32(env, connectResult, &connectResultObj);
        napi_resolve_deferred(env, deferred, connectResultObj);
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_Bind resolve, result: %{public}d", connectResult);
    }
}

/* ---- ConnectAsync ---- */
static napi_value ConnectAsync(napi_env env, int32_t socketId, std::vector<QosTV> &qosTV)
{
    napi_deferred deferred;
    napi_value promise = nullptr;
    if (napi_create_promise(env, &deferred, &promise) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_promise(env, &deferred, &promise)");
        return nullptr;
    }

    AsyncConnectCallbackInfo *asyncCallbackInfo = new (std::nothrow) AsyncConnectCallbackInfo();
    if (asyncCallbackInfo == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc async context failed");
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }
    asyncCallbackInfo->deferred = deferred;
    asyncCallbackInfo->sessionId = socketId;
    asyncCallbackInfo->qosTV = qosTV;

    napi_value asyncResourceName = nullptr;
    if (napi_create_string_utf8(env, "connectAsync", NAPI_AUTO_LENGTH, &asyncResourceName) != napi_ok) {
        COMM_LOGE(COMM_SDK, "create async resource name failed");
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }

    napi_status status = napi_create_async_work(env,
                                                nullptr,
                                                asyncResourceName,
                                                ExecuteConnect,
                                                CompleteAsyncConnectWork,
                                                static_cast<void *>(asyncCallbackInfo),
                                                &asyncCallbackInfo->asyncWork);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create async work failed");
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }

    if (napi_queue_async_work(env, asyncCallbackInfo->asyncWork) != napi_ok) {
        COMM_LOGE(COMM_SDK, "queue async work failed");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }
    return promise;
}

/* ---- ExecuteSendBytes ---- */
static void ExecuteSendBytes(napi_env env, void *data)
{
    TRANS_LOGI(TRANS_SDK, "called.");
    AsyncConnectCallbackInfo *asyncData = static_cast<AsyncConnectCallbackInfo *>(data);
    if (asyncData == nullptr || env == nullptr) {
        TRANS_LOGE(TRANS_SDK, "asyncData or env is nullptr");
        return;
    }

    int32_t sockId = asyncData->sessionId;
    TRANS_LOGI(TRANS_SDK, "ExecuteSendBytes sessionid :[%{public}d]", sockId);

    std::vector<uint8_t> &bytesData = asyncData->bytesData;
    if (bytesData.empty()) {
        /* Nothing to send; treat as success instead of passing a null buffer down. */
        asyncData->result = SOFTBUS_OK;
        asyncData->callbackExecuted = true;
        return;
    }
    uint32_t dataLen = static_cast<uint32_t>(bytesData.size());
    int32_t sendBytesResult = ::SendBytes(sockId, bytesData.data(), dataLen);
    TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes sendBytesResult :[%{public}d]", sendBytesResult);

    asyncData->result = sendBytesResult;
    asyncData->callbackExecuted = true;
}

/* ---- CompleteSendBytes ---- */
static void CompleteSendBytes(napi_env env, napi_status status, void *data)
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
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, ConvertToJsErrcode(sendBytesResult)));
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes reject, result: %{public}d", sendBytesResult);
    } else {
        napi_value result;
        napi_create_int32(env, sendBytesResult, &result);
        napi_resolve_deferred(env, deferred, result);
        TRANS_LOGI(TRANS_SDK, "NAPI_Global_SendBytes resolve, result: %{public}d", sendBytesResult);
    }
}

/* ---- SendBytesAsync ---- */
static napi_value SendBytesAsync(napi_env env, int32_t socketId, std::vector<uint8_t> &data)
{
    TRANS_LOGI(TRANS_SDK, "SendBytesAsync sessionid :[%{public}d]", socketId);

    napi_deferred deferred;
    napi_value promise = nullptr;
    if (napi_create_promise(env, &deferred, &promise) != napi_ok) {
        TRANS_LOGE(TRANS_SDK, "napi call failed, theCall: %{public}s", "napi_create_promise(env, &deferred, &promise)");
        return nullptr;
    }

    AsyncConnectCallbackInfo *asyncCallbackInfo = new (std::nothrow) AsyncConnectCallbackInfo();
    if (asyncCallbackInfo == nullptr) {
        COMM_LOGE(COMM_SDK, "alloc async context failed");
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }
    asyncCallbackInfo->deferred = deferred;
    asyncCallbackInfo->sessionId = socketId;
    asyncCallbackInfo->bytesData = data;

    napi_value asyncResourceName = nullptr;
    if (napi_create_string_utf8(env, "sendBytesAsync", NAPI_AUTO_LENGTH, &asyncResourceName) != napi_ok) {
        COMM_LOGE(COMM_SDK, "create async resource name failed");
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }

    napi_status status = napi_create_async_work(env,
                                                nullptr,
                                                asyncResourceName,
                                                ExecuteSendBytes,
                                                CompleteSendBytes,
                                                static_cast<void *>(asyncCallbackInfo),
                                                &asyncCallbackInfo->asyncWork);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "create async work failed");
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }

    if (napi_queue_async_work(env, asyncCallbackInfo->asyncWork) != napi_ok) {
        COMM_LOGE(COMM_SDK, "queue async work failed");
        napi_delete_async_work(env, asyncCallbackInfo->asyncWork);
        delete asyncCallbackInfo;
        napi_reject_deferred(env, deferred, CreateBusinessErrorValue(env, SOFTBUS_BASE_INTERNAL_ERR));
        return promise;
    }
    return promise;
}

/* ---- RegisterSoftbusSessionCallback ---- */
static napi_value RegisterSoftbusSessionCallback(napi_env env, int32_t socketId, const std::string &eventType,
                                                               napi_value callback)
{
    TRANS_LOGE(TRANS_SDK, " RegisterSoftbusSessionCallback begin");
    TRANS_LOGE(TRANS_SDK, "called with eventType: %{public}s", eventType.c_str());

    // 1. Validate event type
    int32_t ret = CheckEventType(eventType);
    if (ret != SOFTBUS_OK) {
        ThrowBusinessError(env, ConvertToJsErrcode(ret));
        return nullptr;
    }

    // 2. Validate callback is callable
    if (callback == nullptr) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    bool isCallable = false;
    napi_status status = napi_is_callable(env, callback, &isCallable);
    if (status != napi_ok || !isCallable) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }

    // 3. Create reference
    napi_ref callbackRef;
    status = napi_create_reference(env, callback, 1, &callbackRef);
    if (status != napi_ok) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }

    // 4. Build context and register
    auto type = EventTypeFromString(eventType);
    if (!type.has_value()) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    CallbackContext ctx(env, callbackRef, type.value());
    std::shared_ptr<NapiSoftbusListener> listener = std::make_shared<NapiSoftbusListener>(callback, ctx);
    if (listener->GetCallbackCtx().tsfn == nullptr) {
        COMM_LOGE(COMM_SDK, "create listener failed");
        /* listener owns callbackRef; its destructor releases it. */
        ThrowBusinessError(env, SOFTBUS_BASE_INTERNAL_ERR);
        return nullptr;
    }
    if (!SoftbusChannelManager::GetInstance().RegisterEventCallback(socketId, type.value(), listener)) {
        COMM_LOGE(COMM_SDK, "register event callback failed, limit reached");
        /* listener holds callbackRef/tsfn; its destructor releases both. */
        listener.reset();
        ThrowBusinessError(env, SOFTBUS_BASE_CALLER_ERR);
        return nullptr;
    }

    napi_value undefined;
    napi_get_undefined(env, &undefined);
    TRANS_LOGE(TRANS_SDK, "RegisterSoftbusSessionCallback end");

    return undefined;
}

/* ---- UnregisterSoftbusSessionCallback ---- */
static napi_value UnregisterSoftbusSessionCallback(napi_env env, int32_t socketId, const std::string &eventType,
                                                                 napi_value callback)
{
    TRANS_LOGE(TRANS_SDK, "called with eventType: %{public}s", eventType.c_str());
    // 1. Validate event type
    int32_t ret = CheckEventType(eventType);
    if (ret != SOFTBUS_OK) {
        TRANS_LOGE(TRANS_SDK, "Invalid eventType: %{public}s", eventType.c_str());
        ThrowBusinessError(env, ConvertToJsErrcode(ret));
        return nullptr;
    }

    // 2. Convert event type to enum
    auto type = EventTypeFromString(eventType);
    if (!type.has_value()) {
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    CallbackEventType cet = type.value();

    // 3. Call Manager to unregister (callback can be nullptr)

    SoftbusChannelManager::GetInstance().UnregisterEventCallback(socketId, cet, callback);

    // 4. Return undefined
    napi_value undefined;
    napi_get_undefined(env, &undefined);
    return undefined;
}


/* ---- on/off shared helpers ---- */

static napi_value RegisterEventCallbackByInfo(napi_env env, napi_callback_info info, const std::string &eventType)
{
    COMM_LOGI(COMM_SDK, "%{public}s register start", eventType.c_str());
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_TWO) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    return RegisterSoftbusSessionCallback(env, socketId, eventType, argv[1]);
}

static napi_value UnregisterEventCallbackByInfo(napi_env env, napi_callback_info info, const std::string &eventType)
{
    COMM_LOGI(COMM_SDK, "%{public}s unregister start", eventType.c_str());
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    napi_value callback = (argc >= ARGS_TWO) ? argv[1] : nullptr;
    return UnregisterSoftbusSessionCallback(env, socketId, eventType, callback);
    napi_value undefined = nullptr;
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}


/* ---- error classification ---- */

/* softbus socket APIs return a non-negative socket id on success and a negative
   error code on failure, so any negative value is treated as an error. */
static bool IsSoftbusError(int32_t errCode)
{
    return errCode < SOFTBUS_OK;
}

/* ---- socket API entries (match @ohos.distributed.softbusBase.d.ts) ---- */

static napi_value NapiCreateSocket(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "createSocket start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_ONE;
    napi_value argv[ARGS_ONE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    napi_valuetype argType = napi_undefined;
    napi_typeof(env, argv[0], &argType);
    if (argType != napi_object) {
        COMM_LOGE(COMM_SDK, "argument must be SocketInfo object");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    SocketInfo socketInfo = {};
    if (!ParseSocketInfo(env, argv[0], socketInfo)) {
        COMM_LOGE(COMM_SDK, "parse socketInfo failed");
        releaseSocketInfo(socketInfo);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = SoftbusChannelManager::GetInstance().InitSocket(socketInfo);
    releaseSocketInfo(socketInfo);
    if (IsSoftbusError(socketId)) {
        COMM_LOGE(COMM_SDK, "init socket failed, errCode=%{public}d", socketId);
        ThrowBusinessError(env, ConvertToJsErrcode(socketId));
        return nullptr;
    }
    napi_value result = nullptr;
    if (napi_create_int32(env, socketId, &result) != napi_ok) {
        COMM_LOGE(COMM_SDK, "create result failed");
        return nullptr;
    }
    COMM_LOGI(COMM_SDK, "createSocket success, socketId=%{public}d", socketId);
    return result;
}

static napi_value NapiListen(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "listen start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_TWO) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    std::vector<QosTV> qosTVs;
    if (!JsToConnectionConfig(env, argv[1], qosTVs)) {
        COMM_LOGE(COMM_SDK, "parse connectionConfig failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t ret = SoftbusChannelManager::GetInstance().Listen(socketId, qosTVs);
    if (ret != SOFTBUS_OK) {
        COMM_LOGE(COMM_SDK, "listen failed, errCode=%{public}d", ret);
        ThrowBusinessError(env, ConvertToJsErrcode(ret));
        return nullptr;
    }
    COMM_LOGI(COMM_SDK, "listen success");
    return nullptr;
}

static napi_value NapiConnect(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "connect start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_THREE;
    napi_value argv[ARGS_THREE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_TWO) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    std::vector<QosTV> qosTVs;
    if (!JsToConnectionConfig(env, argv[1], qosTVs)) {
        COMM_LOGE(COMM_SDK, "parse connectionConfig failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (!ParseUserDataArg(env, argc, argv)) {
        return nullptr;
    }
    return ConnectAsync(env, socketId, qosTVs);
}

static napi_value NapiSendBytes(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "sendBytes start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_TWO;
    napi_value argv[ARGS_TWO] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_TWO) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    std::vector<uint8_t> bytesData;
    if (!ParseInt8Vector(env, argv[1], bytesData)) {
        COMM_LOGE(COMM_SDK, "parse data failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (bytesData.empty()) {
        COMM_LOGI(COMM_SDK, "send zero-length payload, socketId=%{public}d", socketId);
    }
    return SendBytesAsync(env, socketId, bytesData);
}

static napi_value NapiClose(napi_env env, napi_callback_info info)
{
    COMM_LOGI(COMM_SDK, "close start");
    if (!PreCheck(env)) {
        return nullptr;
    }
    size_t argc = ARGS_ONE;
    napi_value argv[ARGS_ONE] = { nullptr };
    napi_status status = napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "get cb info failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    if (argc < ARGS_ONE) {
        COMM_LOGE(COMM_SDK, "invalid argc=%{public}zu", argc);
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    int32_t socketId = -1;
    if (!JsToInt32(env, argv[0], socketId)) {
        COMM_LOGE(COMM_SDK, "parse socketId failed");
        ThrowBusinessError(env, SOFTBUS_BASE_INVALID_PARAM);
        return nullptr;
    }
    SoftbusChannelManager::GetInstance().Close(socketId);
    napi_value undefined = nullptr;
    (void)napi_get_undefined(env, &undefined);
    COMM_LOGI(COMM_SDK, "close success, socketId=%{public}d", socketId);
    return undefined;
}

static napi_value NapiOnConnect(napi_env env, napi_callback_info info)
{
    return RegisterEventCallbackByInfo(env, info, EVENT_CONNECT);
}

static napi_value NapiOnBytes(napi_env env, napi_callback_info info)
{
    return RegisterEventCallbackByInfo(env, info, EVENT_BYTES);
}

static napi_value NapiOnClose(napi_env env, napi_callback_info info)
{
    return RegisterEventCallbackByInfo(env, info, EVENT_CLOSE);
}

static napi_value NapiOffConnect(napi_env env, napi_callback_info info)
{
    return UnregisterEventCallbackByInfo(env, info, EVENT_CONNECT);
}

static napi_value NapiOffBytes(napi_env env, napi_callback_info info)
{
    return UnregisterEventCallbackByInfo(env, info, EVENT_BYTES);
}

static napi_value NapiOffClose(napi_env env, napi_callback_info info)
{
    return UnregisterEventCallbackByInfo(env, info, EVENT_CLOSE);
}


static void SetEnumInt32(napi_env env, napi_value obj, const char *name, int32_t value)
{
    napi_value val = nullptr;
    if (napi_create_int32(env, value, &val) == napi_ok) {
        (void)napi_set_named_property(env, obj, name, val);
    }
}

static napi_value CreatePerceptionTypeEnum(napi_env env)
{
    napi_value obj = nullptr;
    (void)napi_create_object(env, &obj);
    SetEnumInt32(env, obj, "PERCEPTION_TYPE_COLLABORATIVE_WAKE", (int32_t)PERCEPTION_TYPE_COLLABORATIVE_WAKE);
    return obj;
}

static napi_value CreatePerceptionCycleEnum(napi_env env)
{
    napi_value obj = nullptr;
    (void)napi_create_object(env, &obj);
    SetEnumInt32(env, obj, "PERCEPTION_CYCLE_LOW", (int32_t)PERCEPTION_CYCLE_LOW);
    SetEnumInt32(env, obj, "PERCEPTION_CYCLE_MEDIUM", (int32_t)PERCEPTION_CYCLE_MEDIUM);
    SetEnumInt32(env, obj, "PERCEPTION_CYCLE_HIGH", (int32_t)PERCEPTION_CYCLE_HIGH);
    return obj;
}


void ExportPerceptionFunctions(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("startPerceptionAdv", NapiStartPerceptionAdv),
        DECLARE_NAPI_FUNCTION("setPerceptionAdvHighFreq", NapiSetPerceptionAdvHighFreq),
        DECLARE_NAPI_FUNCTION("stopPerceptionAdv", NapiStopPerceptionAdv),
        DECLARE_NAPI_FUNCTION("startPerceptionScan", NapiStartPerceptionScan),
        DECLARE_NAPI_FUNCTION("stopPerceptionScan", NapiStopPerceptionScan),
        DECLARE_NAPI_FUNCTION("getPerceptionDeviceList", NapiGetPerceptionDeviceList),
    };
    napi_status status = napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "define perception properties failed");
        return;
    }
    (void)napi_set_named_property(env, exports, "PerceptionType", CreatePerceptionTypeEnum(env));
    (void)napi_set_named_property(env, exports, "PerceptionCycle", CreatePerceptionCycleEnum(env));
    COMM_LOGI(COMM_SDK, "perception functions exported");
}

/* ---- socket export ---- */

static void ExportSocketFunctions(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("createSocket", NapiCreateSocket),
        DECLARE_NAPI_FUNCTION("listen", NapiListen),
        DECLARE_NAPI_FUNCTION("connect", NapiConnect),
        DECLARE_NAPI_FUNCTION("sendBytes", NapiSendBytes),
        DECLARE_NAPI_FUNCTION("close", NapiClose),
        DECLARE_NAPI_FUNCTION("onConnect", NapiOnConnect),
        DECLARE_NAPI_FUNCTION("onBytes", NapiOnBytes),
        DECLARE_NAPI_FUNCTION("onClose", NapiOnClose),
        DECLARE_NAPI_FUNCTION("offConnect", NapiOffConnect),
        DECLARE_NAPI_FUNCTION("offBytes", NapiOffBytes),
        DECLARE_NAPI_FUNCTION("offClose", NapiOffClose),
    };
    napi_status status = napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    if (status != napi_ok) {
        COMM_LOGE(COMM_SDK, "define socket properties failed");
        return;
    }
    COMM_LOGI(COMM_SDK, "socket functions exported");
}

static napi_value CreateQosTypeEnum(napi_env env)
{
    napi_value obj = nullptr;
    (void)napi_create_object(env, &obj);
    SetEnumInt32(env, obj, "QOS_TYPE_MIN_BW", (int32_t)QOS_TYPE_MIN_BW);
    SetEnumInt32(env, obj, "QOS_TYPE_MAX_WAIT_TIMEOUT", (int32_t)QOS_TYPE_MAX_WAIT_TIMEOUT);
    SetEnumInt32(env, obj, "QOS_TYPE_MIN_LATENCY", (int32_t)QOS_TYPE_MIN_LATENCY);
    SetEnumInt32(env, obj, "QOS_TYPE_MAX_IDLE_TIMEOUT", (int32_t)QOS_TYPE_MAX_IDLE_TIMEOUT);
    SetEnumInt32(env, obj, "QOS_TYPE_REUSE_BE", (int32_t)QOS_TYPE_REUSE_BE);
    return obj;
}

static napi_value CreateTransDataTypeEnum(napi_env env)
{
    napi_value obj = nullptr;
    (void)napi_create_object(env, &obj);
    SetEnumInt32(env, obj, "DATA_TYPE_BYTES", (int32_t)DATA_TYPE_BYTES);
    return obj;
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    ExportPerceptionFunctions(env, exports);
    ExportSocketFunctions(env, exports);
    (void)napi_set_named_property(env, exports, "QosType", CreateQosTypeEnum(env));
    (void)napi_set_named_property(env, exports, "TransDataType", CreateTransDataTypeEnum(env));
    COMM_LOGI(COMM_SDK, "softbusBase module exported");
    return exports;
}
EXTERN_C_END

static napi_module softbusBaseModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "distributed.softbusbase",
    .nm_priv = ((void *)0),
    .reserved = { 0 },
};

extern "C" __attribute__((constructor)) void RegisterSoftbusBaseModule(void)
{
    napi_module_register(&softbusBaseModule);
}

} // namespace Softbus
} // namespace Communication
