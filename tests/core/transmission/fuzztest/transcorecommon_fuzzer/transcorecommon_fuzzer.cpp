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

#include "transcorecommon_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>

#include "softbus_adapter_mem.h"
#include "softbus_adapter_socket.h"
#include "softbus_def.h"
#include "softbus_error_code.h"
#include "softbus_proxychannel_message_struct.h"
#include "trans_assemble_tlv.h"
#include "trans_pending_pkt.h"
#include "trans_proxy_process_data.h"
#include "trans_session_ipc_adapter.h"
#include "trans_split_serviceid.h"

namespace OHOS {

// Bounded fuzz input ranges: keep allocations small and lengths consistent.
static constexpr uint8_t TLV_ELEMENT_SLOT_COUNT = 8;
static constexpr uint8_t MAX_TLV_ELEMENT_COUNT = 7; // must stay < TLV_ELEMENT_SLOT_COUNT
static constexpr size_t MAX_TLV_VALUE_LEN = 64;     // TLV value length is carried in a uint8 field
static constexpr int32_t TEST_PENDING_ID_MAX = 100;
static constexpr size_t MAX_PROXY_BUFFER_LEN = 256;
static constexpr size_t MAX_STRING_TEST_LEN = 256;
static constexpr int32_t TEST_SLICE_NUM = 3;
static constexpr int32_t TEST_SLICE_SEQ = 2;        // correlated: TEST_SLICE_SEQ < TEST_SLICE_NUM
static constexpr size_t SESSION_KEY_INPUT_MAX_LEN = SESSION_KEY_LENGTH - 1;
static constexpr size_t PROBE_BUFFER_LEN = 16;

// -------- TLV assemble/release flow --------
static void TestAssembleTlvData(FuzzedDataProvider &provider)
{
    DataHead head;
    (void)memset_s(&head, sizeof(DataHead), 0, sizeof(DataHead));
    TlvElement elements[TLV_ELEMENT_SLOT_COUNT];
    (void)memset_s(elements, sizeof(elements), 0, sizeof(elements));
    head.tlvElement = reinterpret_cast<uint8_t *>(elements);

    int32_t bufferSize = 0;
    uint8_t count = provider.ConsumeIntegralInRange<uint8_t>(0, MAX_TLV_ELEMENT_COUNT);
    for (uint8_t i = 0; i < count; i++) {
        // any uint8 type is accepted; valueLen is bounded and bufferLen always
        // equals the real buffer size, so len/data stay correlated.
        uint8_t type = provider.ConsumeIntegral<uint8_t>();
        size_t valueLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_TLV_VALUE_LEN);
        std::vector<uint8_t> buf = provider.ConsumeBytes<uint8_t>(valueLen);
        if (buf.empty()) {
            break;
        }
        uint8_t len = static_cast<uint8_t>(buf.size());
        (void)TransAssembleTlvData(&head, type, buf.data(), len, &bufferSize);
    }
    ReleaseTlvValueBuffer(&head);

    // invalid-parameter guard probes: null pointers and zero bufferLen
    uint8_t probe[PROBE_BUFFER_LEN] = { 0 };
    (void)TransAssembleTlvData(nullptr, 0, nullptr, 0, nullptr);
    (void)TransAssembleTlvData(&head, 0, probe, 0, &bufferSize);
    (void)TransAssembleTlvData(&head, 0, nullptr, PROBE_BUFFER_LEN, &bufferSize);
    (void)TransAssembleTlvData(&head, 0, probe, PROBE_BUFFER_LEN, nullptr);
}

// -------- pending packet lifecycle, one pending type per flow --------
static void TestPendingPktProxy(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    int32_t seq = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    (void)PendingInit(PENDING_TYPE_PROXY);
    (void)AddPendingPacket(channelId, seq, PENDING_TYPE_PROXY);
    (void)SetPendingPacket(channelId, seq, PENDING_TYPE_PROXY);
    DelPendingPacketbyChannelId(channelId, seq, PENDING_TYPE_PROXY);
    (void)DelPendingPacket(channelId, PENDING_TYPE_PROXY);
    PendingDeinit(PENDING_TYPE_PROXY);
}

static void TestPendingPktDirect(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    int32_t seq = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    (void)PendingInit(PENDING_TYPE_DIRECT);
    (void)AddPendingPacket(channelId, seq, PENDING_TYPE_DIRECT);
    (void)SetPendingPacket(channelId, seq, PENDING_TYPE_DIRECT);
    (void)DelPendingPacket(channelId, PENDING_TYPE_DIRECT);
    DelPendingPacketbyChannelId(channelId, seq, PENDING_TYPE_DIRECT);
    PendingDeinit(PENDING_TYPE_DIRECT);
}

static void TestPendingPktUdp(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    int32_t seq = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    (void)PendingInit(PENDING_TYPE_UDP);
    (void)AddPendingPacket(channelId, seq, PENDING_TYPE_UDP);
    (void)SetPendingPacket(channelId, seq, PENDING_TYPE_UDP);
    (void)DelPendingPacket(channelId, PENDING_TYPE_UDP);
    DelPendingPacketbyChannelId(channelId, seq, PENDING_TYPE_UDP);
    PendingDeinit(PENDING_TYPE_UDP);
}

static void TestPendingPktInvalidType(FuzzedDataProvider &provider)
{
    int32_t type = provider.ConsumeIntegralInRange<int32_t>(-2, PENDING_TYPE_BUTT + 1);
    int32_t channelId = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    int32_t seq = provider.ConsumeIntegralInRange<int32_t>(-1, TEST_PENDING_ID_MAX);
    (void)PendingInit(type);
    (void)AddPendingPacket(channelId, seq, type);
    (void)SetPendingPacket(channelId, seq, type);
    (void)DelPendingPacket(channelId, type);
    DelPendingPacketbyChannelId(channelId, seq, type);
    PendingDeinit(type);
}

// -------- slice head unpack flow --------
static void TestSliceHeadUnpack(FuzzedDataProvider &provider)
{
    SliceHead slice;
    (void)memset_s(&slice, sizeof(slice), 0, sizeof(slice));
    slice.priority = provider.ConsumeIntegral<int32_t>();
    slice.sliceNum = provider.ConsumeIntegral<int32_t>();
    slice.sliceSeq = provider.ConsumeIntegral<int32_t>();
    slice.reserved = provider.ConsumeIntegral<int32_t>();
    TransUnPackSliceHead(&slice);
    TransUnPackSliceHead(nullptr);
}

// -------- slice head validity check flow --------
static void TestSliceHeadCheck(FuzzedDataProvider &provider)
{
    SliceHead slice;
    (void)memset_s(&slice, sizeof(slice), 0, sizeof(slice));
    // valid combination: valid priority and sliceSeq < sliceNum
    slice.priority = provider.ConsumeIntegralInRange<int32_t>(0, PROXY_CHANNEL_PRIORITY_BUTT - 1);
    slice.sliceNum = TEST_SLICE_NUM;
    slice.sliceSeq = TEST_SLICE_SEQ;
    (void)TransProxyCheckSliceHead(&slice);
    // invalid combinations: bad priority and sliceSeq >= sliceNum
    slice.priority = provider.ConsumeIntegralInRange<int32_t>(-1, PROXY_CHANNEL_PRIORITY_BUTT);
    slice.sliceNum = provider.ConsumeIntegralInRange<int32_t>(0, TEST_SLICE_NUM);
    slice.sliceSeq = provider.ConsumeIntegralInRange<int32_t>(0, TEST_SLICE_NUM);
    (void)TransProxyCheckSliceHead(&slice);
    (void)TransProxyCheckSliceHead(nullptr);
}

// -------- proxy pack flow (inData/inLen stay correlated) --------
static void TestTransProxyPackBytes(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegral<int32_t>();
    SessionPktType flag = static_cast<SessionPktType>(provider.ConsumeIntegral<int32_t>());
    int32_t seq = provider.ConsumeIntegral<int32_t>();
    char sessionKey[SESSION_KEY_LENGTH] = { 0 };
    std::string key = provider.ConsumeBytesAsString(SESSION_KEY_INPUT_MAX_LEN);
    if (strcpy_s(sessionKey, SESSION_KEY_LENGTH, key.c_str()) != EOK) {
        return;
    }
    size_t payloadLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_PROXY_BUFFER_LEN);
    std::vector<uint8_t> payload = provider.ConsumeBytes<uint8_t>(payloadLen);
    if (payload.empty()) {
        return;
    }
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    dataInfo.inData = payload.data();
    dataInfo.inLen = static_cast<uint32_t>(payload.size());
    // outData ownership: callee frees it internally on error paths without
    // nulling the pointer, so only release it when the call succeeds.
    if (TransProxyPackBytes(channelId, &dataInfo, sessionKey, flag, seq) == SOFTBUS_OK) {
        SoftBusFree(dataInfo.outData);
    }
    dataInfo.outData = nullptr;
    (void)TransProxyPackBytes(channelId, nullptr, nullptr, flag, seq);
    (void)TransProxyPackBytes(channelId, &dataInfo, nullptr, flag, seq);
}

// -------- proxy tlv parse flow (len equals the real buffer size) --------
static void TestTransProxyParseTlv(FuzzedDataProvider &provider)
{
    size_t dataLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_PROXY_BUFFER_LEN);
    std::vector<uint8_t> rawBuf = provider.ConsumeBytes<uint8_t>(dataLen);
    if (rawBuf.empty()) {
        return;
    }
    DataHeadTlvPacketHead tlvHead;
    (void)memset_s(&tlvHead, sizeof(tlvHead), 0, sizeof(tlvHead));
    uint32_t headLen = 0;
    (void)TransProxyParseTlv(static_cast<uint32_t>(rawBuf.size()),
        reinterpret_cast<const char *>(rawBuf.data()), &tlvHead, &headLen);
    (void)TransProxyParseTlv(0, reinterpret_cast<const char *>(rawBuf.data()), &tlvHead, &headLen);
    (void)TransProxyParseTlv(0, nullptr, nullptr, nullptr);
}

// -------- tlv packet head validation flow --------
static void TestTransProxyNoSubPacketTlvProc(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegral<int32_t>();
    DataHeadTlvPacketHead tlvHead;
    (void)memset_s(&tlvHead, sizeof(tlvHead), 0, sizeof(tlvHead));
    uint32_t headLen = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_PROXY_BUFFER_LEN);
    uint32_t len = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_PROXY_BUFFER_LEN);
    // head fields are pre-converted with HtoLl to survive TransUnPackTlvPackHead;
    // magic and dataLen are either consistent with len/headLen or deliberately random.
    bool validMagic = provider.ConsumeBool();
    tlvHead.magicNumber = validMagic ? SoftBusHtoLl(MAGIC_NUMBER) : provider.ConsumeIntegral<uint32_t>();
    if (provider.ConsumeBool() && len > headLen) {
        tlvHead.dataLen = SoftBusHtoLl(len - headLen);
    } else {
        tlvHead.dataLen = SoftBusHtoLl(provider.ConsumeIntegral<uint32_t>());
    }
    (void)TransProxyNoSubPacketTlvProc(channelId, len, &tlvHead, headLen);
    (void)TransProxyNoSubPacketTlvProc(channelId, 0, nullptr, 0);
}

// -------- plain packet head validation flow (buffer, len and dataLen) --------
static void TestTransProxyNoSubPacketProc(FuzzedDataProvider &provider)
{
    int32_t channelId = provider.ConsumeIntegral<int32_t>();
    size_t payloadLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_PROXY_BUFFER_LEN);
    std::vector<uint8_t> pktBuf(sizeof(PacketHead) + payloadLen, 0);
    PacketHead head;
    (void)memset_s(&head, sizeof(PacketHead), 0, sizeof(PacketHead));
    // magic and dataLen are either consistent with the wire buffer or invalid
    head.magicNumber = provider.ConsumeBool() ? static_cast<int32_t>(SoftBusHtoLl(MAGIC_NUMBER))
                                              : provider.ConsumeIntegral<int32_t>();
    uint32_t declaredLen = provider.ConsumeBool()
        ? static_cast<uint32_t>(payloadLen)
        : provider.ConsumeIntegralInRange<uint32_t>(0, MAX_PROXY_BUFFER_LEN);
    head.dataLen = static_cast<int32_t>(SoftBusHtoLl(declaredLen));
    if (memcpy_s(pktBuf.data(), pktBuf.size(), &head, sizeof(PacketHead)) != EOK) {
        return;
    }
    PacketHead outHead;
    (void)memset_s(&outHead, sizeof(PacketHead), 0, sizeof(PacketHead));
    (void)TransProxyNoSubPacketProc(&outHead, static_cast<uint32_t>(pktBuf.size()),
        reinterpret_cast<const char *>(pktBuf.data()), channelId);
    // short-len probe: buffer still holds a full PacketHead, so the read is safe
    (void)TransProxyNoSubPacketProc(&outHead, sizeof(PacketHead),
        reinterpret_cast<const char *>(pktBuf.data()), channelId);
    (void)TransProxyNoSubPacketProc(nullptr, 0, nullptr, channelId);
}

// -------- session data process flow --------
static void TestTransProxyProcessSessionData(FuzzedDataProvider &provider)
{
    size_t dataLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_PROXY_BUFFER_LEN);
    std::vector<uint8_t> rawBuf = provider.ConsumeBytes<uint8_t>(dataLen);
    if (rawBuf.empty()) {
        return;
    }
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    PacketHead dataHead;
    (void)memset_s(&dataHead, sizeof(PacketHead), 0, sizeof(PacketHead));
    // dataLen is either the real buffer size or a random value; the callee only
    // allocates from dataHead.dataLen and never reads the data buffer.
    dataHead.dataLen = provider.ConsumeBool()
        ? static_cast<int32_t>(rawBuf.size())
        : static_cast<int32_t>(provider.ConsumeIntegralInRange<size_t>(0, MAX_PROXY_BUFFER_LEN));
    if (TransProxyProcessSessionData(&dataInfo, &dataHead,
        reinterpret_cast<const char *>(rawBuf.data())) == SOFTBUS_OK) {
        SoftBusFree(dataInfo.outData);
    }
    dataInfo.outData = nullptr;
    (void)TransProxyProcessSessionData(&dataInfo, nullptr, reinterpret_cast<const char *>(rawBuf.data()));
    (void)TransProxyProcessSessionData(nullptr, &dataHead, nullptr);
    (void)TransProxyProcessSessionData(nullptr, nullptr, nullptr);
}

// -------- proc data flow --------
static void TestTransProxyProcData(FuzzedDataProvider &provider)
{
    size_t dataLen = provider.ConsumeIntegralInRange<size_t>(1, MAX_PROXY_BUFFER_LEN);
    std::vector<uint8_t> rawBuf = provider.ConsumeBytes<uint8_t>(dataLen);
    if (rawBuf.empty()) {
        return;
    }
    ProxyDataInfo dataInfo;
    (void)memset_s(&dataInfo, sizeof(ProxyDataInfo), 0, sizeof(ProxyDataInfo));
    DataHeadTlvPacketHead tlvHead;
    (void)memset_s(&tlvHead, sizeof(tlvHead), 0, sizeof(tlvHead));
    // dataLen is either the real buffer size or a random value; the callee only
    // allocates from dataHead.dataLen and never reads the data buffer.
    // TransProxyProcData has no NULL guard (real callers pass a stack struct),
    // so only valid pointers are used here to keep the fuzzer crash-free.
    tlvHead.dataLen = provider.ConsumeBool()
        ? static_cast<uint32_t>(rawBuf.size())
        : provider.ConsumeIntegralInRange<uint32_t>(0, MAX_PROXY_BUFFER_LEN);
    if (TransProxyProcData(&dataInfo, &tlvHead,
        reinterpret_cast<const char *>(rawBuf.data())) == SOFTBUS_OK) {
        SoftBusFree(dataInfo.outData);
    }
    dataInfo.outData = nullptr;
}

// -------- service id split flow --------
static void TestSplitToGetServiceId(FuzzedDataProvider &provider)
{
    std::string s = provider.ConsumeRandomLengthString(MAX_STRING_TEST_LEN);
    int64_t serviceId = 0;
    (void)SplitToGetServiceId(s.c_str(), &serviceId);
    (void)SplitToGetServiceId("serviceId_123", &serviceId);
    (void)SplitToGetServiceId("serviceId_-123", &serviceId);
    (void)SplitToGetServiceId("serviceId_9223372036854775807", &serviceId);
    (void)SplitToGetServiceId("serviceId_9223372036854775808", &serviceId);
    (void)SplitToGetServiceId("serviceId_", &serviceId);
    (void)SplitToGetServiceId("serviceId_notnum", &serviceId);
}

// -------- service id containment check flow --------
static void TestCheckNameContainServiceId(FuzzedDataProvider &provider)
{
    std::string s = provider.ConsumeRandomLengthString(MAX_STRING_TEST_LEN);
    (void)CheckNameContainServiceId(s.c_str());
    (void)CheckNameContainServiceId("serviceId_1");
    (void)CheckNameContainServiceId("serviceId");
    (void)CheckNameContainServiceId("");
}

// -------- ipc adapter flow --------
static void TestTransGetCallingFullTokenId(FuzzedDataProvider &provider)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    uint64_t callingFullTokenId = 0;
    (void)TransGetCallingFullTokenId(&callingFullTokenId);
    (void)TransGetCallingFullTokenId(nullptr);
}

} // namespace OHOS

extern "C" int32_t LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr || size == 0) {
        return 0;
    }
    FuzzedDataProvider provider(data, size);
    OHOS::TestAssembleTlvData(provider);
    OHOS::TestPendingPktProxy(provider);
    OHOS::TestPendingPktDirect(provider);
    OHOS::TestPendingPktUdp(provider);
    OHOS::TestPendingPktInvalidType(provider);
    OHOS::TestSliceHeadUnpack(provider);
    OHOS::TestSliceHeadCheck(provider);
    OHOS::TestTransProxyPackBytes(provider);
    OHOS::TestTransProxyParseTlv(provider);
    OHOS::TestTransProxyNoSubPacketTlvProc(provider);
    OHOS::TestTransProxyNoSubPacketProc(provider);
    OHOS::TestTransProxyProcessSessionData(provider);
    OHOS::TestTransProxyProcData(provider);
    OHOS::TestSplitToGetServiceId(provider);
    OHOS::TestCheckNameContainServiceId(provider);
    OHOS::TestTransGetCallingFullTokenId(provider);
    return 0;
}
