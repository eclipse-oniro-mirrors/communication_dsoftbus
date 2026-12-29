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

#include "lnncloudqueryfragment_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <fuzzer/FuzzedDataProvider.h>
#include <vector>

#include "lnn_cloud_query_fragment.c"
#include "softbus_adapter_mem.h"

#define FUZZ_BUFFER_EXTRA_LEN 8
#define FUZZ_MIN_PAYLOAD_LEN 2
#define FUZZ_SLICE_COUNT 2
#define FUZZ_FRAGMENT_TOTAL_MAX_LEN 256
#define FUZZ_FRAGMENT_PAYLOAD_MAX_LEN 128
#define FUZZ_SLICE_TOTAL_MAX 32

namespace OHOS {

static void AppendBe32(std::vector<uint8_t> &buf, uint32_t value)
{
    buf.push_back((value >> FUZZ_BYTE_SHIFT_24) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_16) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_8) & FUZZ_BYTE_MASK);
    buf.push_back(value & FUZZ_BYTE_MASK);
}

static void RunDataAggregate(const std::vector<uint8_t> &packet, uint8_t **assembledData)
{
    uint32_t assembledLen = 0;
    uint32_t msgId = 0;
    (void)DataAggregate(packet.data(), static_cast<uint32_t>(packet.size()), assembledData, &assembledLen, &msgId);
}

bool LnnDataSliceTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    DataFragmentMsgInfo info = { nullptr, 0, 0, 0 };
    uint32_t dataLen = provider.ConsumeIntegralInRange<uint32_t>(1, MAX_FUZZ_DATA_LEN);
    std::string data = provider.ConsumeBytesAsString(dataLen);
    info.data = reinterpret_cast<const uint8_t *>(data.c_str());
    info.dataLen = static_cast<uint32_t>(data.size());
    info.sliceLen = provider.ConsumeIntegralInRange<uint32_t>(1, MAX_SLICE_LEN);
    info.msgId = provider.ConsumeIntegral<uint32_t>();
    (void)DataSlice(udid.c_str(), &info, nullptr, provider.ConsumeBool());
    return true;
}

bool LnnDataAggregateTest(FuzzedDataProvider &provider)
{
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_DATA_LEN));
    uint8_t *assembledData = nullptr;
    uint32_t assembledLen = 0;
    uint32_t msgId = 0;
    (void)DataAggregate(reinterpret_cast<const uint8_t *>(data.data()), static_cast<uint32_t>(data.size()),
        &assembledData, &assembledLen, &msgId);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
    }
    return true;
}

bool LnnWriteFragmentHeaderTest(FuzzedDataProvider &provider)
{
    uint8_t buffer[FRAGMENT_HEADER_LEN + FUZZ_BUFFER_EXTRA_LEN] = { 0 };
    DataFragmentInfo header = { 0 };
    header.msgId = provider.ConsumeIntegral<uint32_t>();
    header.size = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_SLICE_LEN);
    header.offset = provider.ConsumeIntegral<uint32_t>();
    header.total = provider.ConsumeIntegral<uint32_t>();
    (void)WriteFragmentHeader(buffer, sizeof(buffer), &header);
    return true;
}

bool LnnParseFragmentHeaderTest(FuzzedDataProvider &provider)
{
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FRAGMENT_HEADER_LEN + FUZZ_BUFFER_EXTRA_LEN));
    DataFragmentInfo header = { 0 };
    (void)ParseFragmentHeader(reinterpret_cast<const uint8_t *>(data.data()),
        static_cast<uint32_t>(data.size()), &header);
    return true;
}

bool LnnGenerateMsgIdTest(FuzzedDataProvider &provider)
{
    (void)provider;
    (void)GenerateMsgId();
    return true;
}

static void RunRandomFragmentAggregate(FuzzedDataProvider &provider)
{
    uint8_t *assembledData = nullptr;
    std::string fuzzPayload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAGMENT_PAYLOAD_MAX_LEN));
    std::vector<uint8_t> random;
    AppendBe32(random, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(random, static_cast<uint32_t>(fuzzPayload.size()));
    AppendBe32(random, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(random, provider.ConsumeIntegral<uint32_t>());
    random.insert(random.end(), fuzzPayload.begin(), fuzzPayload.end());
    RunDataAggregate(random, &assembledData);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
    }
}

bool LnnDataAggregateStructuredTest(FuzzedDataProvider &provider)
{
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    uint8_t *assembledData = nullptr;

    uint32_t payloadLen = provider.ConsumeIntegralInRange<uint32_t>(FUZZ_MIN_PAYLOAD_LEN,
        FUZZ_FRAGMENT_TOTAL_MAX_LEN);
    std::string payload = provider.ConsumeBytesAsString(payloadLen);
    if (payload.size() < FUZZ_MIN_PAYLOAD_LEN) {
        return false;
    }
    uint32_t half = static_cast<uint32_t>(payload.size()) / FUZZ_SLICE_COUNT;
    std::vector<uint8_t> first;
    AppendBe32(first, msgId);
    AppendBe32(first, half);
    AppendBe32(first, 0);
    AppendBe32(first, static_cast<uint32_t>(payload.size()));
    first.insert(first.end(), payload.begin(), payload.begin() + half);
    RunDataAggregate(first, &assembledData);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
        assembledData = nullptr;
    }

    std::vector<uint8_t> second;
    AppendBe32(second, msgId);
    AppendBe32(second, static_cast<uint32_t>(payload.size()) - half);
    AppendBe32(second, half);
    AppendBe32(second, static_cast<uint32_t>(payload.size()));
    second.insert(second.end(), payload.begin() + half, payload.end());
    RunDataAggregate(second, &assembledData);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
        assembledData = nullptr;
    }

    RunRandomFragmentAggregate(provider);
    return true;
}

bool LnnCreateFragmentBufferTest(FuzzedDataProvider &provider)
{
    DataFragmentInfo header = { 0 };
    header.msgId = provider.ConsumeIntegral<uint32_t>();
    header.offset = provider.ConsumeIntegral<uint32_t>();
    header.total = provider.ConsumeIntegral<uint32_t>();
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_FRAGMENT_PAYLOAD_MAX_LEN));
    header.size = static_cast<uint32_t>(data.size());
    uint8_t *buffer = nullptr;
    uint32_t bufferLen = 0;
    (void)CreateFragmentBuffer(&header, reinterpret_cast<const uint8_t *>(data.data()), &buffer, &bufferLen);
    if (buffer != nullptr) {
        SoftBusFree(buffer);
    }
    return true;
}

bool LnnFragmentContextTest(FuzzedDataProvider &provider)
{
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    uint32_t total = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAGMENT_TOTAL_MAX_LEN);
    uint32_t sliceTotal = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_SLICE_TOTAL_MAX);
    FragmentContext *ctx = CreateFragmentContext(msgId, total, sliceTotal);
    if (ctx != nullptr) {
        FragmentContext *found = nullptr;
        (void)FindFragmentContext(msgId, &found);
        uint8_t *assembledData = nullptr;
        uint32_t assembledLen = 0;
        (void)AssembleData(ctx, &assembledData, &assembledLen);
        if (assembledData != nullptr) {
            SoftBusFree(assembledData);
        }
        ClearFragmentContext(ctx);
    }
    FragmentContext *notFound = nullptr;
    (void)FindFragmentContext(provider.ConsumeIntegral<uint32_t>(), &notFound);
    uint32_t count = 0;
    CleanupTimeoutFragmentContexts(&count);
    return true;
}

bool LnnWriteFragmentToContextTest(FuzzedDataProvider &provider)
{
    DataFragmentInfo header = { 0 };
    header.msgId = provider.ConsumeIntegral<uint32_t>();
    header.offset = 0;
    header.total = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_FRAGMENT_TOTAL_MAX_LEN);
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    header.size = static_cast<uint32_t>(payload.size());
    uint8_t *assembledData = nullptr;
    uint32_t assembledLen = 0;
    ProcessFragmentInput input = { &header, reinterpret_cast<uint8_t *>(payload.data()),
        &assembledData, &assembledLen };
    (void)ProcessFragmentWithLock(&input);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
    }
    FragmentContext *ctx = nullptr;
    (void)FindOrCreateFragmentContext(&header, &ctx);
    if (ctx != nullptr) {
        ClearFragmentContext(ctx);
    }
    (void)ValidateFragmentHeader(&header, FRAGMENT_HEADER_LEN + header.size);
    return true;
}

bool LnnCreateFragmentDataCopyTest(FuzzedDataProvider &provider)
{
    std::vector<uint8_t> data(FRAGMENT_HEADER_LEN, 0);
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    data.insert(data.end(), payload.begin(), payload.end());
    uint8_t *copy = CreateFragmentDataCopy(data.data(), static_cast<uint32_t>(payload.size()));
    if (copy != nullptr) {
        SoftBusFree(copy);
    }
    return true;
}

bool LnnSendSingleSliceTest(FuzzedDataProvider &provider)
{
    DataFragmentInfo header = { 0 };
    header.msgId = provider.ConsumeIntegral<uint32_t>();
    header.offset = provider.ConsumeIntegral<uint32_t>();
    header.total = provider.ConsumeIntegral<uint32_t>();
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    header.size = static_cast<uint32_t>(data.size());
    (void)SendSingleSlice(&header, reinterpret_cast<const uint8_t *>(data.data()), udid.c_str(),
        nullptr, provider.ConsumeBool());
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
    OHOS::LnnDataSliceTest(provider);
    OHOS::LnnDataAggregateTest(provider);
    OHOS::LnnWriteFragmentHeaderTest(provider);
    OHOS::LnnParseFragmentHeaderTest(provider);
    OHOS::LnnGenerateMsgIdTest(provider);
    OHOS::LnnDataAggregateStructuredTest(provider);
    OHOS::LnnCreateFragmentBufferTest(provider);
    OHOS::LnnFragmentContextTest(provider);
    OHOS::LnnWriteFragmentToContextTest(provider);
    OHOS::LnnCreateFragmentDataCopyTest(provider);
    OHOS::LnnSendSingleSliceTest(provider);
    return 0;
}
