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

#include "lnnfragmentrecv_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <fuzzer/FuzzedDataProvider.h>
#include <vector>

#include "lnn_fragment_recv.c"
#include "softbus_adapter_mem.h"

#define FUZZ_MODULE_TYPE_RANGE_MAX 2
#define FUZZ_MAX_FRAG_COUNT 3
#define FUZZ_FRAGMENT_PAYLOAD_MAX_LEN 128
#define FUZZ_FRAG_PAYLOAD_MAX_LEN 256

namespace OHOS {

static void SafeRecvCallback(const char *udid, const char *data, uint32_t dataLen,
    ConversationChannelType channelType, uint32_t businessType)
{
    (void)udid;
    (void)data;
    (void)dataLen;
    (void)channelType;
    (void)businessType;
}

static void AppendBe32(std::vector<uint8_t> &buf, uint32_t value)
{
    buf.push_back((value >> FUZZ_BYTE_SHIFT_24) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_16) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_8) & FUZZ_BYTE_MASK);
    buf.push_back(value & FUZZ_BYTE_MASK);
}

bool LnnFragmentRecvProcessTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    uint32_t dataLen = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_DATA_LEN);
    std::string data = provider.ConsumeBytesAsString(dataLen);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(0, CONVERSATION_MAX - 1);
    (void)FragmentRecvProcess(udid.c_str(), reinterpret_cast<const uint8_t *>(data.data()),
        static_cast<uint32_t>(data.size()), static_cast<ConversationChannelType>(channelType), SafeRecvCallback);
    return true;
}

bool LnnFragmentRecvStructuredTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    uint32_t moduleType = provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MODULE_TYPE_RANGE_MAX);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(0, CONVERSATION_MAX - 1);
    std::vector<uint8_t> packet;
    if (moduleType == 0) {
        uint32_t payloadLen = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAG_PAYLOAD_MAX_LEN);
        std::string payload = provider.ConsumeBytesAsString(payloadLen);
        AppendBe32(packet, FUZZ_FAR_FIELD_MAGIC);
        AppendBe32(packet, moduleType);
        AppendBe32(packet, static_cast<uint32_t>(payload.size()));
        packet.insert(packet.end(), payload.begin(), payload.end());
    } else {
        uint32_t fragCount = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_MAX_FRAG_COUNT);
        for (uint32_t i = 0; i < fragCount; i++) {
            uint32_t payloadLen = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAGMENT_PAYLOAD_MAX_LEN);
            std::string payload = provider.ConsumeBytesAsString(payloadLen);
            AppendBe32(packet, FUZZ_FAR_FIELD_MAGIC);
            AppendBe32(packet, moduleType);
            AppendBe32(packet, static_cast<uint32_t>(payload.size()));
            AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
            AppendBe32(packet, provider.ConsumeBool() ? static_cast<uint32_t>(payload.size())
                : provider.ConsumeIntegralInRange<uint32_t>(1, MAX_SLICE_LEN + 1));
            AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
            AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
            packet.insert(packet.end(), payload.begin(), payload.end());
        }
    }
    (void)FragmentRecvProcess(udid.c_str(), packet.data(), static_cast<uint32_t>(packet.size()),
        static_cast<ConversationChannelType>(channelType), SafeRecvCallback);
    return true;
}

bool LnnFragmentRecvClearTest(FuzzedDataProvider &provider)
{
    FragmentRecvClear(provider.ConsumeIntegral<uint32_t>());
    FragmentRecvClearAll();
    return true;
}

bool LnnFragmentRecvReinitTest(FuzzedDataProvider &provider)
{
    (void)provider;
    FragmentRecvInit();
    FragmentRecvDeinit();
    FragmentRecvInit();
    return true;
}

bool LnnFragmentRecvContextTest(FuzzedDataProvider &provider)
{
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    uint32_t moduleType = provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MODULE_TYPE_RANGE_MAX);
    FragmentRecvContext *ctx = CreateFragmentContext(msgId, moduleType);
    if (ctx != nullptr) {
        DestroyFragmentContext(ctx);
    }
    (void)FindFragmentContext(provider.ConsumeIntegral<uint32_t>());
    (void)GetOrCreateFragmentContext(msgId, moduleType);
    CleanupTimeoutContexts();
    return true;
}

bool LnnExtractFragmentDataTest(FuzzedDataProvider &provider)
{
    std::vector<uint8_t> data(FAR_FIELD_PKT_HEAD_SIZE + FRAGMENT_HEADER_LEN, 0);
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    data.insert(data.end(), payload.begin(), payload.end());
    uint8_t *buffer = nullptr;
    uint32_t fragmentDataSize = 0;
    uint32_t fragmentTotalSize = FAR_FIELD_PKT_HEAD_SIZE + FRAGMENT_HEADER_LEN +
        static_cast<uint32_t>(payload.size());
    (void)ExtractFragmentData(data.data(), 0, fragmentTotalSize, &buffer, &fragmentDataSize);
    if (buffer != nullptr) {
        SoftBusFree(buffer);
    }
    return true;
}

bool LnnProcessSingleFragmentTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    uint32_t moduleType = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_MODULE_TYPE_RANGE_MAX);
    int32_t channelType = provider.ConsumeIntegralInRange<int32_t>(0, CONVERSATION_MAX - 1);
    uint32_t payloadLen = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAGMENT_PAYLOAD_MAX_LEN);
    std::string payload = provider.ConsumeBytesAsString(payloadLen);
    std::vector<uint8_t> packet;
    AppendBe32(packet, FUZZ_FAR_FIELD_MAGIC);
    AppendBe32(packet, moduleType);
    AppendBe32(packet, static_cast<uint32_t>(payload.size()));
    AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(packet, provider.ConsumeBool() ? static_cast<uint32_t>(payload.size())
        : provider.ConsumeIntegralInRange<uint32_t>(1, MAX_SLICE_LEN + 1));
    AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
    packet.insert(packet.end(), payload.begin(), payload.end());
    uint32_t offset = 0;
    SingleFragmentData single = { udid.c_str(), packet.data(),
        static_cast<uint32_t>(packet.size()), &offset };
    (void)ProcessSingleFragment(&single, static_cast<ConversationChannelType>(channelType), SafeRecvCallback);
    return true;
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static OHOS::TestEnv env;
    if (!env.IsInited()) {
        return 0;
    }
    FuzzedDataProvider provider(data, size);
    OHOS::LnnFragmentRecvProcessTest(provider);
    OHOS::LnnFragmentRecvStructuredTest(provider);
    OHOS::LnnFragmentRecvClearTest(provider);
    OHOS::LnnFragmentRecvReinitTest(provider);
    OHOS::LnnFragmentRecvContextTest(provider);
    OHOS::LnnExtractFragmentDataTest(provider);
    OHOS::LnnProcessSingleFragmentTest(provider);
    return 0;
}
