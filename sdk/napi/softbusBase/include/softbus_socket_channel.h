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

#ifndef SOFTBUS_SOCKET_CHANNEL_H
#define SOFTBUS_SOCKET_CHANNEL_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "socket.h"

namespace OHOS {
namespace Softbus {

/* ---- callback data types shared by the NAPI and taihe bindings ---- */

enum class CallbackEventType : int32_t { ON_BIND = 0, ON_BYTES = 1, ON_CLOSE = 2, DEFAULT = 3 };

static constexpr size_t K_EVENT_TYPE_COUNT = 3;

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
    static const uint32_t maxBufferSize = 80 * 1024 * 1024;
};

struct SoftbusSocketInfo {
    std::string name;
    std::string networkId;
    std::string packageName;
    int32_t dataType = 0;
};

struct SoftbusCallbackInfo {
    int32_t socketId = -1;
    CallbackEventType eventType;
    SoftbusSocketInfo socketInfo;
    std::shared_ptr<BytesDataBuffer> data = nullptr;

    explicit SoftbusCallbackInfo(int32_t sid, CallbackEventType evt) : socketId(sid), eventType(evt)
    {}

    SoftbusCallbackInfo(int32_t sid, CallbackEventType evt, std::shared_ptr<BytesDataBuffer> d)
        : socketId(sid), eventType(evt), data(std::move(d))
    {}

    SoftbusCallbackInfo(int32_t sid, CallbackEventType evt, SoftbusSocketInfo info)
        : socketId(sid), eventType(evt), socketInfo(std::move(info))
    {}
};

/* ---- language-neutral socket channel manager ---- */

/*
 * Listener stores whatever the binding needs to dispatch an event (a threadsafe function
 * handle for NAPI, a std::function for taihe). The two bindings differ only in how a
 * callback is invoked, so Dispatch is supplied by the concrete subclass; everything else
 * (socket lifecycle, the eventType listener table, register/unregister/close cleanup) is
 * identical and lives here.
 *
 * Template on Listener so that no virtual call is needed on the dispatch path.
 */
template <typename Listener>
class SoftbusSocketChannel {
public:
    using ListenerPtr = std::shared_ptr<Listener>;

    SoftbusSocketChannel() = default;
    virtual ~SoftbusSocketChannel() = default;

    SoftbusSocketChannel(const SoftbusSocketChannel &) = delete;
    SoftbusSocketChannel &operator=(const SoftbusSocketChannel &) = delete;

    int32_t InitSocket(SocketInfo info)
    {
        return ::Socket(info);
    }

    int32_t Listen(int32_t socketId, std::vector<QosTV> qosTVs)
    {
        return ::Listen(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), GetSocketListener());
    }

    int32_t Bind(int32_t socketId, std::vector<QosTV> qosTVs)
    {
        return ::Bind(socketId, qosTVs.data(), static_cast<uint32_t>(qosTVs.size()), GetSocketListener());
    }

    void Close(int32_t socketId)
    {
        ::Shutdown(socketId);
        /* Release the callbacks registered on this socket; they can never fire again. Sockets
           accepted from a listening one are released through OnClose instead. */
        UnregisterAllOfSocket(socketId);
    }

    bool RegisterEventCallback(int32_t socketId, CallbackEventType type, ListenerPtr listener)
    {
        if (listener == nullptr) {
            return false;
        }
        if (socketId < 0) {
            return false;
        }
        auto idx = static_cast<size_t>(type);
        if (idx >= K_EVENT_TYPE_COUNT) {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        auto &vec = listeners_[idx];
        if (vec.size() >= K_MAX_CALLBACKS_PER_EVENT) {
            return false;
        }
        vec.push_back(Registration{socketId, std::move(listener)});
        return true;
    }

    /* Snapshot of the listeners to notify for one event type, taken under the lock so that the
       caller can dispatch outside it: user callbacks may be slow or re-enter the register/
       unregister paths, and holding mutex_ across them would deadlock.

       The table is keyed by event type only, never by socketId. That mirrors the transmission
       layer, where a listener belongs to the session server - one ISocketListener per
       sessionName, see ClientSessionServer::listener in
       client_trans_session_manager_struct.h - and not to a single connection: ::Listen and
       ::Bind hand out a NEW fd for every accepted connection, so the OnBind/OnBytes/OnShutdown
       callbacks carry that new fd while the app registered its callbacks on the one it created.
       Keying the table by socketId would therefore never match on the server side and would
       silently drop every event. socketId is still kept on each registration so that
       offConnect/offReceiveBytes/offClose and close can remove exactly the callbacks of one socket. */
    std::vector<ListenerPtr> Snapshot(CallbackEventType type)
    {
        std::vector<ListenerPtr> snapshot;
        auto idx = static_cast<size_t>(type);
        if (idx >= K_EVENT_TYPE_COUNT) {
            return snapshot;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot.reserve(listeners_[idx].size());
        for (auto &registration : listeners_[idx]) {
            snapshot.push_back(registration.listener);
        }
        return snapshot;
    }

    /* Removes and returns the listeners of (socketId, eventType), or of every event type of
       that socket when type is DEFAULT. */
    std::vector<ListenerPtr> Take(int32_t socketId, CallbackEventType type)
    {
        std::vector<ListenerPtr> taken;
        std::lock_guard<std::mutex> lock(mutex_);
        if (type == CallbackEventType::DEFAULT) {
            for (auto &vec : listeners_) {
                TakeFrom(vec, socketId, taken);
            }
            return taken;
        }
        auto idx = static_cast<size_t>(type);
        if (idx >= K_EVENT_TYPE_COUNT) {
            return taken;
        }
        TakeFrom(listeners_[idx], socketId, taken);
        return taken;
    }

    void UnregisterAllOfSocket(int32_t socketId)
    {
        auto taken = Take(socketId, CallbackEventType::DEFAULT);
        taken.clear();
    }

    /* Removes every listener of one (socketId, eventType). */
    void UnregisterAllOfType(int32_t socketId, CallbackEventType type)
    {
        auto taken = Take(socketId, type);
        taken.clear();
    }

    void UnregisterAllTypes()
    {
        std::vector<ListenerPtr> taken;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto &vec : listeners_) {
                for (auto &registration : vec) {
                    taken.push_back(registration.listener);
                }
                vec.clear();
            }
        }
        taken.clear();
    }

protected:
    /* Dispatches one event to one listener using the binding's own mechanism (a threadsafe
       function call for NAPI, a direct std::function call for taihe). */
    virtual void Dispatch(const ListenerPtr &listener, const SoftbusCallbackInfo &info) = 0;

    /* The ISocketListener handed to ::Listen/::Bind; implemented by the binding because the
       callbacks are static members of the concrete manager. */
    virtual const ISocketListener *GetSocketListener() const = 0;

    /* Shared body of the OnBind/OnBytes/OnClose callbacks: hand the event to every listener
       registered for its type. callbackInfo.socketId is passed through as-is so the app can tell
       which connection the event belongs to; it is not used to look the listeners up. */
    void NotifyListeners(const SoftbusCallbackInfo &callbackInfo)
    {
        auto snapshot = Snapshot(callbackInfo.eventType);
        for (auto &listener : snapshot) {
            if (listener != nullptr) {
                Dispatch(listener, callbackInfo);
            }
        }
    }

private:
    static constexpr size_t K_MAX_CALLBACKS_PER_EVENT = 10;

    /* One registration: the callback plus the socket it was registered on. socketId is not
       used for dispatch (see Snapshot), only to let the unregister paths - and Close - drop
       exactly the callbacks of one socket without touching the others. */
    struct Registration {
        int32_t socketId;
        ListenerPtr listener;
    };

    /* Moves the registrations of `socketId` out of one event list into `taken`. */
    static void TakeFrom(std::vector<Registration> &vec, int32_t socketId, std::vector<ListenerPtr> &taken)
    {
        auto match = [socketId](const Registration &registration) {
            return registration.socketId == socketId;
        };
        auto it = std::find_if(vec.begin(), vec.end(), match);
        while (it != vec.end()) {
            taken.push_back(std::move(it->listener));
            it = vec.erase(it);
            it = std::find_if(it, vec.end(), match);
        }
    }

    std::mutex mutex_;
    std::array<std::vector<Registration>, K_EVENT_TYPE_COUNT> listeners_;
};

/* Builds the event objects for the three socket callbacks; shared by both bindings. */
inline SoftbusCallbackInfo MakeBindCallbackInfo(int32_t socketId, PeerSocketInfo info)
{
    SoftbusSocketInfo socketInfo{info.name, info.networkId, info.pkgName, info.dataType};
    return SoftbusCallbackInfo(socketId, CallbackEventType::ON_BIND, std::move(socketInfo));
}

inline SoftbusCallbackInfo MakeBytesCallbackInfo(int32_t socketId, const void *data, uint32_t dataLen)
{
    auto buffer = std::make_shared<BytesDataBuffer>(data, dataLen);
    return SoftbusCallbackInfo(socketId, CallbackEventType::ON_BYTES, std::move(buffer));
}

inline SoftbusCallbackInfo MakeCloseCallbackInfo(int32_t socketId)
{
    return SoftbusCallbackInfo(socketId, CallbackEventType::ON_CLOSE);
}

} // namespace Softbus
} // namespace OHOS

#endif // SOFTBUS_SOCKET_CHANNEL_H
