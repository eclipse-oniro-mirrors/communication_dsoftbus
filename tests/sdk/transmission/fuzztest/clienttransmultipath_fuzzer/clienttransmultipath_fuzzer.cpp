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

#include "clienttransmultipath_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>

#include "client_trans_multipath_manager.h"
#include "client_trans_session_manager.h"
#include "client_trans_socket_manager.h"
#include "softbus_adapter_mem.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_trans_def.h"

namespace OHOS {

// Bounded, semantically valid fuzz input ranges.
static constexpr int32_t ROUTE_TYPE_TEST_MAX = 4;
static constexpr int32_t LINK_TYPE_TEST_MAX = 4;
static constexpr int32_t CHANGE_TYPE_TEST_MAX = 4;
static constexpr int32_t CHANNEL_TYPE_TEST_MAX = 5;
static constexpr int32_t TEST_CHANNEL_ID_MAX = 100;
static constexpr size_t SESSION_NAME_TEST_MAX = SESSION_NAME_SIZE_MAX - 1;

struct MultipathCtx {
    SessionInfo *session = nullptr;
    int32_t sessionId = -1;
    std::string sessionName;
};

static void FillSessionNode(FuzzedDataProvider &provider, SessionInfo &node)
{
    // fully zeroed struct plus bounded, self-consistent fields
    (void)memset_s(&node, sizeof(SessionInfo), 0, sizeof(SessionInfo));
    node.routeType = provider.ConsumeIntegralInRange<int32_t>(-1, ROUTE_TYPE_TEST_MAX);
    node.routeTypeReserve = provider.ConsumeIntegralInRange<int32_t>(-1, ROUTE_TYPE_TEST_MAX);
    node.channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    node.channelIdReserve = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    node.channelType = static_cast<ChannelType>(
        provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX));
    node.channelTypeReserve = static_cast<ChannelType>(
        provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX));
    node.ctrlWiredStatus = static_cast<CtrlChannelStatus>(
        provider.ConsumeIntegralInRange<int32_t>(0, CTRL_CH_STATUS_DOWN));
    node.ctrlWirelessStatus = static_cast<CtrlChannelStatus>(
        provider.ConsumeIntegralInRange<int32_t>(0, CTRL_CH_STATUS_DOWN));
    node.enableMultipath = provider.ConsumeBool();
    node.isAsync = provider.ConsumeBool();
}

static void EnsureClientInit(void)
{
    // TransClientInit is not idempotent, run it once for the whole fuzz process
    static bool inited = false;
    if (!inited) {
        (void)TransClientInit();
        inited = true;
    }
}

static bool SetupSession(FuzzedDataProvider &provider, MultipathCtx &ctx)
{
    EnsureClientInit();
    size_t nameLen = provider.ConsumeIntegralInRange<size_t>(1, SESSION_NAME_TEST_MAX);
    std::string name = provider.ConsumeRandomLengthString(nameLen);
    if (name.empty()) {
        name = "fuzz_multipath_session";
    }
    ISessionListener listener;
    (void)memset_s(&listener, sizeof(listener), 0, sizeof(listener));
    uint64_t timestamp = 0;
    if (ClientAddSessionServer(SEC_TYPE_PLAINTEXT, "fuzz_pkg", name.c_str(), &listener, &timestamp) != SOFTBUS_OK) {
        return false;
    }
    ctx.session = static_cast<SessionInfo *>(SoftBusCalloc(sizeof(SessionInfo)));
    if (ctx.session == nullptr) {
        (void)ClientDeleteSessionServer(SEC_TYPE_PLAINTEXT, name.c_str());
        return false;
    }
    FillSessionNode(provider, *ctx.session);
    if (ClientAddNewSession(name.c_str(), ctx.session) != SOFTBUS_OK) {
        SoftBusFree(ctx.session);
        ctx.session = nullptr;
        (void)ClientDeleteSessionServer(SEC_TYPE_PLAINTEXT, name.c_str());
        return false;
    }
    ctx.sessionId = ctx.session->sessionId;
    ctx.sessionName = name;
    return true;
}

static void CleanupSession(const MultipathCtx &ctx)
{
    if (ctx.sessionId >= 0) {
        (void)ClientDeleteSession(ctx.sessionId);
    }
    if (!ctx.sessionName.empty()) {
        (void)ClientDeleteSessionServer(SEC_TYPE_PLAINTEXT, ctx.sessionName.c_str());
    }
}

static int32_t PickSessionId(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    if (ctx.sessionId >= 0 && provider.ConsumeBool()) {
        return ctx.sessionId;
    }
    return provider.ConsumeIntegral<int32_t>();
}

// -------- enable/strategy property flow --------
static void TestMultipathSetEnabledFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t socket = PickSessionId(provider, ctx);
    bool enabled = provider.ConsumeBool();
    (void)TransMultipathSetEnabled(socket, enabled);
    bool outEnabled = false;
    (void)TransMultipathGetEnabled(socket, &outEnabled);
    (void)TransMultipathGetEnabled(-1, nullptr);
}

static void TestMultipathSetStrategy(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t socket = PickSessionId(provider, ctx);
    MultipathStrategy strategy = static_cast<MultipathStrategy>(
        provider.ConsumeIntegralInRange<int32_t>(0, MULTIPATH_STRATEGY_MAX));
    (void)TransMultipathSetStrategy(socket, strategy);
    (void)TransMultipathSetStrategy(-1, MULTIPATH_STRATEGY_MAX);
}

static void TestMultipathCheckAndEnable(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t socket = PickSessionId(provider, ctx);
    QosTV qos[QOS_TYPE_BUTT];
    (void)memset_s(qos, sizeof(qos), 0, sizeof(qos));
    qos[0].qos = QOS_TYPE_MIN_BW;
    qos[0].value = provider.ConsumeIntegral<int32_t>();
    (void)TransMultipathCheckAndEnable(socket, qos, 1);
    (void)TransMultipathCheckAndEnable(socket, nullptr, 0);
}

// -------- channel binding flow --------
static void TestMultipathSetChannel(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX);
    (void)TransMultipathSetChannel(sessionId, channelId, channelType);
    (void)TransMultipathSetChannel(-1, -1, -1);
}

static void TestMultipathReserveChannelFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    ChannelInfo channel;
    (void)memset_s(&channel, sizeof(ChannelInfo), 0, sizeof(ChannelInfo));
    channel.channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    channel.channelType = provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX);
    channel.routeType = provider.ConsumeIntegralInRange<int32_t>(-1, ROUTE_TYPE_TEST_MAX);
    (void)TransMultipathUpdateReserveChannel(sessionId, &channel);
    int32_t outChannelId = 0;
    int32_t outChannelType = 0;
    int32_t routeType = 0;
    (void)TransMultipathGetReserveChannel(sessionId, &outChannelId, &outChannelType, &routeType);
    (void)TransMultipathClearReserveChannel(sessionId);
    (void)TransMultipathGetReserveChannel(-1, nullptr, nullptr, nullptr);
    (void)TransMultipathClearReserveChannel(-1);
}

// -------- route/channel query flow --------
static void TestMultipathGetRouteType(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t mainRouteType = 0;
    int32_t reserveRouteType = 0;
    (void)TransMultipathGetRouteType(sessionId, &mainRouteType, &reserveRouteType);
    (void)TransMultipathGetRouteType(-1, nullptr, nullptr);
}

static void TestMultipathGetChannelRole(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    ChannelUseChooseState useType = CHANNEL_USE_CHOOSE_INIT;
    (void)TransMultipathGetChannelRole(sessionId, channelId, &useType);
    (void)TransMultipathGetChannelRole(-1, -1, nullptr);
}

static void TestMultipathIsSessionActive(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    std::string sessionName = provider.ConsumeRandomLengthString(SESSION_NAME_TEST_MAX);
    int32_t multipathSessionId = 0;
    (void)TransMultipathIsSessionActive(sessionName.c_str(), &multipathSessionId);
    if (!ctx.sessionName.empty()) {
        (void)TransMultipathIsSessionActive(ctx.sessionName.c_str(), &multipathSessionId);
    }
}

// -------- link up/down state flow --------
static void TestMultipathLinkStateFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    (void)TransMultipathMarkDown(sessionId, channelId);
    (void)TransMultipathMarkUp(sessionId, channelId);
    (void)TransMultipathIsOtherUp(sessionId, channelId);
    (void)TransMultipathMarkDown(-1, -1);
    (void)TransMultipathMarkUp(-1, -1);
    (void)TransMultipathIsOtherUp(-1, -1);
}

// -------- control channel selection flow --------
static void TestMultipathCtrlChannelFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    int32_t outChannelId = 0;
    int32_t outChannelType = 0;
    (void)TransMultipathSelectCtrlChannel(sessionId, &outChannelId, &outChannelType);
    int32_t altChannelId = 0;
    int32_t altChannelType = 0;
    (void)TransMultipathGetOtherCtrlChannel(sessionId, channelId, &altChannelId, &altChannelType);
    (void)TransMultipathSelectCtrlChannel(-1, nullptr, nullptr);
    (void)TransMultipathGetOtherCtrlChannel(-1, -1, nullptr, nullptr);
}

// -------- channel close flow --------
static void TestMultipathChannelCloseFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t sessionId = PickSessionId(provider, ctx);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX);
    int32_t surviveChannelId = 0;
    int32_t surviveChannelType = 0;
    int32_t deadRouteType = 0;
    (void)TransMultipathHandleChannelClose(sessionId, channelId, &surviveChannelId,
        &surviveChannelType, &deadRouteType);
    (void)TransMultipathHandleChannelClose(-1, -1, nullptr, nullptr, nullptr);
    (void)TransMultipathCloseDeadChannel(sessionId, channelId, channelType, provider.ConsumeBool());
    (void)TransMultipathCloseDeadChannel(-1, -1, -1, false);
}

// -------- link event notification flow --------
static void TestMultipathOnEvent(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(-1, CHANNEL_TYPE_TEST_MAX);
    TransMultipathOnEvent(channelId, channelType,
        static_cast<uint8_t>(provider.ConsumeIntegralInRange<int32_t>(0, CHANGE_TYPE_TEST_MAX)),
        provider.ConsumeIntegralInRange<int32_t>(-1, LINK_TYPE_TEST_MAX),
        provider.ConsumeIntegral<int32_t>());
}

static void TestMultipathIsWiredRoute(FuzzedDataProvider &provider)
{
    (void)TransMultipathIsWiredRoute(provider.ConsumeIntegral<int32_t>());
}

static void TestMultipathGetAsyncCloseCount(FuzzedDataProvider &provider)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    (void)TransMultipathGetAsyncCloseCount();
}

// -------- node based control channel selection flow --------
static void TestMultipathNodeCtrlChannelFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    SessionInfo *node = ctx.session;
    if (node == nullptr) {
        return;
    }
    int32_t outChannelId = 0;
    int32_t outChannelType = 0;
    (void)TransMultipathSelectCtrlChannelOnNode(node, &outChannelId, &outChannelType);
    int32_t altChannelId = 0;
    int32_t altChannelType = 0;
    (void)TransMultipathGetOtherCtrlChannelOnNode(node, node->channelId, &altChannelId, &altChannelType);
    (void)TransMultipathSelectCtrlChannelOnNode(nullptr, nullptr, nullptr);
    (void)TransMultipathGetOtherCtrlChannelOnNode(nullptr, -1, nullptr, nullptr);
}

// -------- node based link up/down flow --------
static void TestMultipathNodeMarkFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_CHANNEL_ID_MAX);
    SessionInfo *node = ctx.session;
    if (node == nullptr) {
        return;
    }
    (void)TransMultipathMarkDownOnNode(node, channelId);
    (void)TransMultipathMarkUpOnNode(node, provider.ConsumeIntegralInRange<int32_t>(-1, ROUTE_TYPE_TEST_MAX));
    (void)TransMultipathClearChannelSlotOnNode(node, channelId);
    (void)TransMultipathMarkDownOnNode(nullptr, -1);
    (void)TransMultipathMarkUpOnNode(nullptr, -1);
    (void)TransMultipathClearChannelSlotOnNode(nullptr, -1);
}

// -------- node based reserve link down flow --------
static void TestMultipathNodeReserveDownFlow(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    SessionInfo *node = ctx.session;
    if (node == nullptr) {
        return;
    }
    bool onlyReserveLinkDown = false;
    (void)TransMultipathNeedDelReserve(node, node->routeType, &onlyReserveLinkDown);
    ListNode destroyList;
    ListInit(&destroyList);
    ClientSessionServer server;
    (void)memset_s(&server, sizeof(ClientSessionServer), 0, sizeof(ClientSessionServer));
    (void)TransMultipathDelReserveLinkDown(node, &server, &destroyList, node->routeType);
    ClientDestroySession(&destroyList, SHUTDOWN_REASON_LOCAL);
    (void)TransMultipathNeedDelReserve(nullptr, -1, nullptr);
    (void)TransMultipathDelReserveLinkDown(nullptr, nullptr, nullptr, -1);
}

// -------- node closing state update flow --------
static void TestMultipathUpdateClosingState(FuzzedDataProvider &provider, const MultipathCtx &ctx)
{
    SessionInfo *node = ctx.session;
    if (node == nullptr) {
        return;
    }
    TransMultipathUpdateClosingState(node, provider.ConsumeBool());
    TransMultipathUpdateClosingState(nullptr, false);
}

} // namespace OHOS

extern "C" int32_t LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr || size == 0) {
        return 0;
    }
    FuzzedDataProvider provider(data, size);
    OHOS::MultipathCtx ctx;
    if (!OHOS::SetupSession(provider, ctx)) {
        OHOS::CleanupSession(ctx);
        return 0;
    }
    OHOS::TestMultipathSetEnabledFlow(provider, ctx);
    OHOS::TestMultipathSetStrategy(provider, ctx);
    OHOS::TestMultipathCheckAndEnable(provider, ctx);
    OHOS::TestMultipathSetChannel(provider, ctx);
    OHOS::TestMultipathReserveChannelFlow(provider, ctx);
    OHOS::TestMultipathGetRouteType(provider, ctx);
    OHOS::TestMultipathGetChannelRole(provider, ctx);
    OHOS::TestMultipathIsSessionActive(provider, ctx);
    OHOS::TestMultipathLinkStateFlow(provider, ctx);
    OHOS::TestMultipathCtrlChannelFlow(provider, ctx);
    OHOS::TestMultipathChannelCloseFlow(provider, ctx);
    OHOS::TestMultipathOnEvent(provider, ctx);
    OHOS::TestMultipathIsWiredRoute(provider);
    OHOS::TestMultipathGetAsyncCloseCount(provider);
    OHOS::TestMultipathNodeCtrlChannelFlow(provider, ctx);
    OHOS::TestMultipathNodeMarkFlow(provider, ctx);
    OHOS::TestMultipathNodeReserveDownFlow(provider, ctx);
    OHOS::TestMultipathUpdateClosingState(provider, ctx);
    OHOS::CleanupSession(ctx);
    return 0;
}
