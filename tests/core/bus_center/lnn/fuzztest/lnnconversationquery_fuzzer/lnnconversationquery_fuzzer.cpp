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

#include "lnnconversationquery_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>
#include <vector>

#include "lnn_conversation_query.cpp"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

#define FUZZ_CLOUD_PAYLOAD_MAX_LEN 512
#define FUZZ_MSG_MAX_LEN 2048
#define FUZZ_UNPACK_DATA_MAX_LEN 256
#define FUZZ_MIN_PAYLOAD_LEN 2
#define FUZZ_SLICE_COUNT 2
#define FUZZ_MUTATE_COUNT_MAX 2
#define FUZZ_MUTATE_BYTE_MAX 255
#define FUZZ_TLV_NAME_TOO_LONG_LEN 0xC8
#define FUZZ_TLV_NAME_TRUNCATED_LEN 0x64
#define FUZZ_TLV_ERR_CODE_LEN 4
#define FUZZ_TLV_ERR_CODE_BAD_LEN 5
#define FUZZ_LANE_HANDLE_MAX 1000
#define FUZZ_CACHE_MSG_MAX_LEN 128
#define FUZZ_CACHE_NODE_DATA_SIZE 16
#define FUZZ_DEVICE_ARRAY_SIZE 4
#define FUZZ_DEVICE_LIST_SIZE 2
#define FUZZ_DEVICE_IDX_2 2
#define FUZZ_DEVICE_IDX_3 3
#define FUZZ_BASIC_INFO_NUM 2
#define FUZZ_PRINT_LEN_MAX 1024
#define FUZZ_DFX_BEGIN_TIME_MAX 1000

namespace OHOS {

static void AppendBe32(std::vector<uint8_t> &buf, uint32_t value)
{
    buf.push_back((value >> FUZZ_BYTE_SHIFT_24) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_16) & FUZZ_BYTE_MASK);
    buf.push_back((value >> FUZZ_BYTE_SHIFT_8) & FUZZ_BYTE_MASK);
    buf.push_back(value & FUZZ_BYTE_MASK);
}

static std::vector<uint8_t> MakeTlvField(uint8_t type, uint16_t valueLen)
{
    std::vector<uint8_t> buf;
    buf.push_back(type);
    buf.push_back(static_cast<uint8_t>(valueLen & FUZZ_BYTE_MASK));
    buf.push_back(static_cast<uint8_t>((valueLen >> FUZZ_BYTE_SHIFT_8) & FUZZ_BYTE_MASK));
    return buf;
}

static bool FillConversationBusiness(FuzzedDataProvider &provider, ConversationBusiness &info)
{
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    std::string bundleName = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, BUNDLE_NAME_LEN - 1));
    std::string abilityName = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, ABILITY_NAME_LEN - 1));
    if (strcpy_s(info.bundleName, BUNDLE_NAME_LEN, bundleName.c_str()) != EOK ||
        strcpy_s(info.abilityName, ABILITY_NAME_LEN, abilityName.c_str()) != EOK) {
        return false;
    }
    return true;
}

static bool FillNodeInfo(NodeInfo &info, const std::string &networkId, const std::string &udid)
{
    (void)memset_s(&info, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    if (strncpy_s(info.networkId, NETWORK_ID_BUF_LEN, networkId.c_str(), networkId.size()) != EOK ||
        strncpy_s(info.deviceInfo.deviceUdid, UDID_BUF_LEN, udid.c_str(), udid.size()) != EOK) {
        return false;
    }
    return true;
}

static bool FillDeviceNodeInfo(DeviceNodeInfo &info, const std::string &udid, bool nearby)
{
    (void)memset_s(&info, sizeof(DeviceNodeInfo), 0, sizeof(DeviceNodeInfo));
    if (strncpy_s(info.udid, UDID_BUF_LEN, udid.c_str(), udid.size()) != EOK) {
        return false;
    }
    info.nearby = nearby;
    return true;
}

bool LnnOnRecvCloudQueryInfoTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_DATA_LEN));
    OnRecvCloudQueryInfo(udid.c_str(), data.c_str(), static_cast<uint32_t>(data.size()));
    return true;
}

bool LnnOnRecvCloudQueryStructuredTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    uint32_t payloadLen = provider.ConsumeIntegralInRange<uint32_t>(FUZZ_MIN_PAYLOAD_LEN,
        FUZZ_CLOUD_PAYLOAD_MAX_LEN);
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
    OnRecvCloudQueryInfo(udid.c_str(), reinterpret_cast<const char *>(first.data()),
        static_cast<uint32_t>(first.size()));

    std::vector<uint8_t> second;
    AppendBe32(second, msgId);
    AppendBe32(second, static_cast<uint32_t>(payload.size()) - half);
    AppendBe32(second, half);
    AppendBe32(second, static_cast<uint32_t>(payload.size()));
    second.insert(second.end(), payload.begin() + half, payload.end());
    OnRecvCloudQueryInfo(udid.c_str(), reinterpret_cast<const char *>(second.data()),
        static_cast<uint32_t>(second.size()));
    return true;
}

bool LnnOnRecvCloudQuerySingleSliceTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_CLOUD_PAYLOAD_MAX_LEN));
    std::vector<uint8_t> packet;
    AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(packet, static_cast<uint32_t>(payload.size()));
    AppendBe32(packet, 0);
    AppendBe32(packet, static_cast<uint32_t>(payload.size()));
    packet.insert(packet.end(), payload.begin(), payload.end());
    OnRecvCloudQueryInfo(udid.c_str(), reinterpret_cast<const char *>(packet.data()),
        static_cast<uint32_t>(packet.size()));
    return true;
}

bool LnnRegisterUnregisterListenerTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    (void)LnnRegisterConversationListener(&info);
    (void)LnnUnregisterConversationListener(&info);
    return true;
}

bool LnnGetTrustedDevicesTest(FuzzedDataProvider &provider)
{
    (void)provider;
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    int32_t ret = LnnGetTrustedDevices(&info, &nums);
    if (ret == SOFTBUS_OK && info != nullptr) {
        SoftBusFree(info);
    }
    return true;
}

bool LnnPostConversationDataTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_DATA_LEN));
    (void)LnnPostConversationData(networkId.c_str(), &info, data.c_str(), static_cast<uint32_t>(data.size()));
    return true;
}

bool LnnDestroyNearFieldChannelTest(FuzzedDataProvider &provider)
{
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    (void)DestroyNearFieldChannel(udid.c_str());
    return true;
}

bool LnnPackCloudQueryDataTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MSG_MAX_LEN));
    CloudQueryDataPack pack = { msg.c_str(), static_cast<uint32_t>(msg.size()),
        provider.ConsumeBool(), &info, provider.ConsumeBool(), provider.ConsumeIntegral<int32_t>() };
    uint8_t *buffer = nullptr;
    uint32_t bufferLen = 0;
    (void)PackCloudQueryData(&buffer, &bufferLen, &pack);
    if (buffer != nullptr) {
        SoftBusFree(buffer);
    }
    return true;
}

bool LnnPackAndCompressCloudMsgTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MSG_MAX_LEN));
    CloudMsgOutput output = { nullptr, 0 };
    AckMsgInfo ackInfo = { provider.ConsumeBool(), provider.ConsumeIntegral<uint32_t>(),
        provider.ConsumeIntegral<int32_t>() };
    (void)PackAndCompressCloudMsg(msg.c_str(), static_cast<uint32_t>(msg.size()), &info, &output,
        provider.ConsumeBool() ? &ackInfo : nullptr);
    if (output.packData != nullptr) {
        SoftBusFree(output.packData);
    }
    output = { nullptr, 0 };
    (void)PackCloudQueryDataWithCompress(msg.c_str(), static_cast<uint32_t>(msg.size()), &info, &output,
        provider.ConsumeBool() ? &ackInfo : nullptr);
    if (output.packData != nullptr) {
        SoftBusFree(output.packData);
    }
    output = { nullptr, 0 };
    (void)PackCloudQueryDataWithoutCompress(msg.c_str(), static_cast<uint32_t>(msg.size()), &info, &output,
        provider.ConsumeBool() ? &ackInfo : nullptr);
    if (output.packData != nullptr) {
        SoftBusFree(output.packData);
    }
    return true;
}

bool LnnUnpackCloudQueryDataTest(FuzzedDataProvider &provider)
{
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_CLOUD_PAYLOAD_MAX_LEN));
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    CloudQueryDataPack pack = { nullptr, 0, false, &info };
    bool isNeedCompress = false;
    (void)UnpackCloudQueryData(reinterpret_cast<const uint8_t *>(data.data()),
        static_cast<uint32_t>(data.size()), &pack, &isNeedCompress);
    if (pack.msg != nullptr) {
        SoftBusFree(const_cast<char *>(pack.msg));
    }
    return true;
}

bool LnnUnPackAndDeCompressCloudMsgTest(FuzzedDataProvider &provider)
{
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_CLOUD_PAYLOAD_MAX_LEN));
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    CloudQueryDataPack pack = { nullptr, 0, false, &info };
    UnPackDeCompressOutput output = { nullptr, 0, nullptr };
    int32_t ret = UnPackAndDeCompressCloudMsg(reinterpret_cast<const uint8_t *>(data.data()),
        static_cast<uint32_t>(data.size()), &pack, &output);
    if (ret == SOFTBUS_OK) {
        if (output.decompressData != nullptr) {
            SoftBusFree(output.decompressData);
        }
        if (pack.msg != nullptr) {
            SoftBusFree(const_cast<char *>(pack.msg));
        }
    }
    return true;
}

static void UnpackPackedBufferWithMutation(FuzzedDataProvider &provider, uint8_t *buffer, uint32_t bufferLen)
{
    ConversationBusiness outInfo;
    (void)memset_s(&outInfo, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    CloudQueryDataPack outPack = { nullptr, 0, false, &outInfo };
    bool isNeedCompress = false;
    (void)UnpackCloudQueryData(buffer, bufferLen, &outPack, &isNeedCompress);
    if (outPack.msg != nullptr) {
        SoftBusFree(const_cast<char *>(outPack.msg));
        outPack.msg = nullptr;
    }

    if (bufferLen > 0) {
        uint32_t mutateCount = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_MUTATE_COUNT_MAX);
        for (uint32_t i = 0; i < mutateCount; i++) {
            uint32_t pos = provider.ConsumeIntegralInRange<uint32_t>(0, bufferLen - 1);
            buffer[pos] = provider.ConsumeIntegralInRange<uint8_t>(0, FUZZ_MUTATE_BYTE_MAX);
        }
        outPack = { nullptr, 0, false, &outInfo };
        isNeedCompress = false;
        (void)UnpackCloudQueryData(buffer, bufferLen, &outPack, &isNeedCompress);
        if (outPack.msg != nullptr) {
            SoftBusFree(const_cast<char *>(outPack.msg));
            outPack.msg = nullptr;
        }
    }
}

static void CompressedPackUnpackRoundTrip(FuzzedDataProvider &provider, const std::string &msg,
    const ConversationBusiness &info)
{
    CloudMsgOutput compressOutput = { nullptr, 0 };
    AckMsgInfo compressAckInfo = { false, 0, provider.ConsumeIntegral<int32_t>() };
    if (PackCloudQueryDataWithCompress(msg.c_str(), static_cast<uint32_t>(msg.size()), &info,
        &compressOutput, &compressAckInfo) != SOFTBUS_OK || compressOutput.packData == nullptr) {
        return;
    }
    ConversationBusiness outInfo;
    (void)memset_s(&outInfo, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    CloudQueryDataPack compressOutPack = { nullptr, 0, false, &outInfo };
    UnPackDeCompressOutput decompressOutput = { nullptr, 0, nullptr };
    int32_t ret = UnPackAndDeCompressCloudMsg(compressOutput.packData, compressOutput.packLen,
        &compressOutPack, &decompressOutput);
    if (ret == SOFTBUS_OK) {
        if (decompressOutput.decompressData != nullptr) {
            SoftBusFree(decompressOutput.decompressData);
        }
        if (compressOutPack.msg != nullptr) {
            SoftBusFree(const_cast<char *>(compressOutPack.msg));
        }
    }
    SoftBusFree(compressOutput.packData);
}

bool LnnPackUnpackRoundTripTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_UNPACK_DATA_MAX_LEN));
    CloudQueryDataPack pack = { msg.c_str(), static_cast<uint32_t>(msg.size()), false, &info,
        false, provider.ConsumeIntegral<int32_t>() };
    uint8_t *buffer = nullptr;
    uint32_t bufferLen = 0;
    if (PackCloudQueryData(&buffer, &bufferLen, &pack) != SOFTBUS_OK || buffer == nullptr) {
        if (buffer != nullptr) {
            SoftBusFree(buffer);
        }
        return true;
    }
    UnpackPackedBufferWithMutation(provider, buffer, bufferLen);
    SoftBusFree(buffer);
    CompressedPackUnpackRoundTrip(provider, msg, info);
    return true;
}

bool LnnUnpackTlvDirectTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    const uint8_t *raw = reinterpret_cast<const uint8_t *>(data.data());
    uint32_t length = static_cast<uint32_t>(data.size());
    CloudQueryDataPack pack = { nullptr, 0, false, &info };

    uint32_t offset = provider.ConsumeIntegralInRange<uint32_t>(0, length);
    (void)UnpackTlvErrorCode(raw, length, &pack, &offset);
    offset = provider.ConsumeIntegralInRange<uint32_t>(0, length);
    (void)UnpackTlvBundleName(raw, length, &pack, &offset);
    offset = provider.ConsumeIntegralInRange<uint32_t>(0, length);
    (void)UnpackTlvAbilityName(raw, length, &pack, &offset);

    uint32_t headerOffset = 0;
    uint16_t optionLen = 0;
    bool isNeedCompress = false;
    UnpackHeaderContext ctx = { &pack, &isNeedCompress, &headerOffset, &optionLen };
    (void)UnpackCloudQueryHeader(raw, length, &ctx);

    std::vector<uint8_t> valid = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_BUNDLE_NAME), 1);
    valid.push_back('a');
    std::vector<uint8_t> abilityField = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ABILITY_NAME), 1);
    abilityField.push_back('b');
    valid.insert(valid.end(), abilityField.begin(), abilityField.end());
    std::vector<uint8_t> errorCodeField = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ERROR_CODE),
        FUZZ_TLV_ERR_CODE_LEN);
    errorCodeField.push_back(1);
    errorCodeField.push_back(0);
    errorCodeField.push_back(0);
    errorCodeField.push_back(0);
    valid.insert(valid.end(), errorCodeField.begin(), errorCodeField.end());
    uint32_t validOffset = 0;
    (void)UnpackTlvBundleName(valid.data(), static_cast<uint32_t>(valid.size()), &pack, &validOffset);
    (void)UnpackTlvAbilityName(valid.data(), static_cast<uint32_t>(valid.size()), &pack, &validOffset);
    (void)UnpackTlvErrorCode(valid.data(), static_cast<uint32_t>(valid.size()), &pack, &validOffset);
    return true;
}

static void UnpackTlvAbilityNameBranchTest(CloudQueryDataPack *pack)
{
    uint32_t offset = 0;
    std::vector<uint8_t> abilityOnlyType;
    abilityOnlyType.push_back(static_cast<uint8_t>(TLV_TYPE_ABILITY_NAME));
    (void)UnpackTlvAbilityName(abilityOnlyType.data(), static_cast<uint32_t>(abilityOnlyType.size()),
        pack, &offset);

    std::vector<uint8_t> abilityTooLong = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ABILITY_NAME),
        FUZZ_TLV_NAME_TOO_LONG_LEN);
    offset = 0;
    (void)UnpackTlvAbilityName(abilityTooLong.data(), static_cast<uint32_t>(abilityTooLong.size()),
        pack, &offset);

    std::vector<uint8_t> abilityTruncated = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ABILITY_NAME),
        FUZZ_TLV_NAME_TRUNCATED_LEN);
    offset = 0;
    (void)UnpackTlvAbilityName(abilityTruncated.data(), static_cast<uint32_t>(abilityTruncated.size()),
        pack, &offset);

    std::vector<uint8_t> abilityEmpty = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ABILITY_NAME), 0);
    offset = 0;
    (void)UnpackTlvAbilityName(abilityEmpty.data(), static_cast<uint32_t>(abilityEmpty.size()),
        pack, &offset);
}

static void UnpackTlvBundleNameBranchTest(CloudQueryDataPack *pack)
{
    uint32_t offset = 0;
    std::vector<uint8_t> bundleOnlyType;
    bundleOnlyType.push_back(static_cast<uint8_t>(TLV_TYPE_BUNDLE_NAME));
    (void)UnpackTlvBundleName(bundleOnlyType.data(), static_cast<uint32_t>(bundleOnlyType.size()),
        pack, &offset);

    std::vector<uint8_t> bundleTooLong = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_BUNDLE_NAME),
        FUZZ_TLV_NAME_TOO_LONG_LEN);
    offset = 0;
    (void)UnpackTlvBundleName(bundleTooLong.data(), static_cast<uint32_t>(bundleTooLong.size()),
        pack, &offset);

    std::vector<uint8_t> bundleTruncated = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_BUNDLE_NAME),
        FUZZ_TLV_NAME_TRUNCATED_LEN);
    offset = 0;
    (void)UnpackTlvBundleName(bundleTruncated.data(), static_cast<uint32_t>(bundleTruncated.size()),
        pack, &offset);

    std::vector<uint8_t> bundleEmpty = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_BUNDLE_NAME), 0);
    offset = 0;
    (void)UnpackTlvBundleName(bundleEmpty.data(), static_cast<uint32_t>(bundleEmpty.size()),
        pack, &offset);
}

static void UnpackTlvErrorCodeBranchTest(CloudQueryDataPack *pack)
{
    uint32_t offset = 0;
    std::vector<uint8_t> errorCodeOnlyType;
    errorCodeOnlyType.push_back(static_cast<uint8_t>(TLV_TYPE_ERROR_CODE));
    (void)UnpackTlvErrorCode(errorCodeOnlyType.data(), static_cast<uint32_t>(errorCodeOnlyType.size()),
        pack, &offset);

    std::vector<uint8_t> errorCodeBadLen = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ERROR_CODE),
        FUZZ_TLV_ERR_CODE_BAD_LEN);
    offset = 0;
    (void)UnpackTlvErrorCode(errorCodeBadLen.data(), static_cast<uint32_t>(errorCodeBadLen.size()),
        pack, &offset);

    std::vector<uint8_t> errorCodeTruncated = MakeTlvField(static_cast<uint8_t>(TLV_TYPE_ERROR_CODE),
        FUZZ_TLV_ERR_CODE_LEN);
    offset = 0;
    (void)UnpackTlvErrorCode(errorCodeTruncated.data(), static_cast<uint32_t>(errorCodeTruncated.size()),
        pack, &offset);
}

bool LnnUnpackTlvBranchTest(FuzzedDataProvider &provider)
{
    (void)provider;
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    CloudQueryDataPack pack = { nullptr, 0, false, &info };
    UnpackTlvAbilityNameBranchTest(&pack);
    UnpackTlvBundleNameBranchTest(&pack);
    UnpackTlvErrorCodeBranchTest(&pack);
    return true;
}

bool LnnAckWaitTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    (void)AddAckWaitItem(msgId, udid.c_str(), &info);
    (void)AddAckWaitItem(msgId, udid.c_str(), &info);
    CompleteAckWait(msgId, provider.ConsumeIntegral<int32_t>());
    (void)WaitForAck(msgId);
    (void)WaitForAck(provider.ConsumeIntegral<uint32_t>());
    RemoveAckWaitItem(msgId, provider.ConsumeBool());
    return true;
}

bool LnnNearFieldChannelTest(FuzzedDataProvider &provider)
{
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    uint32_t laneHandle = provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_LANE_HANDLE_MAX);
    (void)AddNearFieldChannelNode(networkId.c_str(), laneHandle);
    char gotNetworkId[NETWORK_ID_BUF_LEN] = { 0 };
    (void)GetNearFieldNetworkIdByLaneHandle(laneHandle, gotNetworkId);
    uint32_t gotLaneHandle = 0;
    (void)GetNearFieldLaneHandleByNetworkId(networkId.c_str(), &gotLaneHandle);
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_CACHE_MSG_MAX_LEN));
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    SendParam cacheParam = { udid.c_str(), &info, msg.c_str(), static_cast<uint32_t>(msg.size()), provider.ConsumeIntegral<uint32_t>() };
    (void)AddSendMsgCache(cacheParam, networkId.c_str());
    OnLaneAllocSuccess(laneHandle, nullptr);
    OnLaneAllocFail(laneHandle, provider.ConsumeIntegral<int32_t>());
    DelNearFieldChannelNodeByLaneHandle(laneHandle);
    DelSendMsgCacheByNetworkId(networkId.c_str());
    return true;
}

bool LnnNearFieldDataRecvTest(FuzzedDataProvider &provider)
{
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(FRAGMENT_HEADER_LEN, FUZZ_CLOUD_PAYLOAD_MAX_LEN));
    if (payload.size() < FRAGMENT_HEADER_LEN) {
        return false;
    }
    AuthHandle authHandle;
    (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    authHandle.type = provider.ConsumeBool() ? AUTH_LINK_TYPE_ENHANCED_P2P : AUTH_LINK_TYPE_WIFI;
    authHandle.authId = provider.ConsumeIntegral<int64_t>();
    AuthTransData transData = {
        .module = provider.ConsumeBool() ? MODULE_AGENT_COMMUNICATION : MODULE_HICHAIN,
        .flag = 0,
        .seq = 0,
        .len = static_cast<uint32_t>(payload.size()),
        .data = reinterpret_cast<const uint8_t *>(payload.c_str()),
    };
    OnNearFieldDataRecv(authHandle, &transData);
    (void)ValidateNearFieldDataRecvParams(&transData, authHandle);
    DataFragmentInfo header = { 0 };
    (void)ParseAndValidateFragmentHeader(&transData, &header);
    AuthManager authManager;
    (void)memset_s(&authManager, sizeof(AuthManager), 0, sizeof(AuthManager));
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    if (strncpy_s(authManager.udid, UDID_BUF_LEN, udid.c_str(), udid.size()) != EOK) {
        return false;
    }
    ProcessNearFieldReceivedData(FUZZ_ONLINE_NETWORK_ID, &transData, &header);
    OnNearFieldDisconnected(authHandle);
    return true;
}

static bool FillBasicInfoForSort(NodeInfo basicInfo[])
{
    if (!FillNodeInfo(basicInfo[0], FUZZ_ONLINE_NETWORK_ID, "udidA") ||
        !FillNodeInfo(basicInfo[1], "fuzzNetworkId02", "udidB")) {
        return false;
    }
    (void)LnnSetFeatureCapability(&basicInfo[0].feature, BIT_SUPPORT_AGENT_COMMUNICATION);
    (void)LnnSetFeatureCapability(&basicInfo[1].feature, BIT_SUPPORT_AGENT_COMMUNICATION);
    basicInfo[0].accountId = FUZZ_LOCAL_ACCOUNT_ID;
    basicInfo[1].accountId = FUZZ_LOCAL_ACCOUNT_ID;
    if (strncpy_s(basicInfo[0].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "fuzzDeviceA",
        strlen("fuzzDeviceA")) != EOK ||
        strncpy_s(basicInfo[1].deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, "fuzzDeviceB",
            strlen("fuzzDeviceB")) != EOK) {
        return false;
    }
    return true;
}

bool LnnDeviceCacheTest(FuzzedDataProvider &provider)
{
    DeviceNodeInfo infoArray[FUZZ_DEVICE_ARRAY_SIZE];
    std::string udidA = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, MAX_FUZZ_STR_LEN));
    std::string udidB = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, MAX_FUZZ_STR_LEN));
    if (!FillDeviceNodeInfo(infoArray[0], udidA, true) ||
        !FillDeviceNodeInfo(infoArray[1], udidB, false) ||
        !FillDeviceNodeInfo(infoArray[FUZZ_DEVICE_IDX_2], udidA, false) ||
        !FillDeviceNodeInfo(infoArray[FUZZ_DEVICE_IDX_3], udidB, provider.ConsumeBool())) {
        return false;
    }
    UpdateDeviceCache(infoArray, FUZZ_DEVICE_ARRAY_SIZE);
    (void)IsDeviceInCache(udidA);
    (void)FilterByCache(infoArray, FUZZ_DEVICE_ARRAY_SIZE);
    (void)QueryAllDevicesUdidAndFilter(infoArray, FUZZ_DEVICE_ARRAY_SIZE);
    char deviceList[FUZZ_DEVICE_LIST_SIZE][UDID_BUF_LEN] = { { 0 } };
    if (strncpy_s(deviceList[0], UDID_BUF_LEN, udidA.c_str(), udidA.size()) != EOK ||
        strncpy_s(deviceList[1], UDID_BUF_LEN, udidB.c_str(), udidB.size()) != EOK) {
        return false;
    }
    (void)FilterDevicesByUdid(infoArray, FUZZ_DEVICE_ARRAY_SIZE, deviceList, FUZZ_DEVICE_LIST_SIZE);
    (void)IsDeviceInList(udidA.c_str(), deviceList, FUZZ_DEVICE_LIST_SIZE);
    DeviceNodeInfo *actualArray = nullptr;
    (void)ReallocateDeviceInfoArray(infoArray, &actualArray, FUZZ_DEVICE_ARRAY_SIZE);
    if (actualArray != nullptr) {
        SoftBusFree(actualArray);
    }
    NodeInfo basicInfo[FUZZ_BASIC_INFO_NUM];
    if (!FillBasicInfoForSort(basicInfo)) {
        return false;
    }
    basicInfo[0].lastCommTimestamp = provider.ConsumeIntegral<uint64_t>();
    basicInfo[1].lastCommTimestamp = provider.ConsumeIntegral<uint64_t>();
    SortInfoArrayByTimestamp(basicInfo, FUZZ_BASIC_INFO_NUM, infoArray, FUZZ_DEVICE_ARRAY_SIZE);
    (void)CompareDeviceForSort(&infoArray[0], &infoArray[1], provider.ConsumeIntegral<uint64_t>(),
        provider.ConsumeIntegral<uint64_t>());
    int32_t index = 0;
    (void)CollectCloudDevices(basicInfo, FUZZ_BASIC_INFO_NUM, infoArray, &index);
    (void)IsLocalDeviceInfo(udidA.c_str());
    (void)IsLocalDeviceId(udidA.c_str());
    return true;
}

bool LnnMsgIdAndSendTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MSG_MAX_LEN));
    uint32_t msgId = 0;
    SendParam farFieldParam = { udid.c_str(), &info, msg.c_str(), static_cast<uint32_t>(msg.size()), provider.ConsumeIntegral<uint32_t>() };
    (void)LnnSendCtrlMsgByFarField(farFieldParam, udid.c_str(), nullptr, nullptr);
    AckMsgInfo ackInfo = { true, provider.ConsumeIntegral<uint32_t>(), provider.ConsumeIntegral<int32_t>() };
    (void)LnnSendCtrlMsgByFarField(farFieldParam, udid.c_str(), &ackInfo, nullptr);
    SendParam nearFieldParam = { udid.c_str(), &info, msg.c_str(), static_cast<uint32_t>(msg.size()), provider.ConsumeIntegral<uint32_t>() };
    (void)LnnSendCtrlMsgByNearField(nearFieldParam, networkId.c_str());
    (void)SendNearFieldMsg(nearFieldParam, networkId.c_str(), nullptr);

    CloudMsgOutput output = { nullptr, 0 };
    (void)PackAndCompressCloudMsg(msg.c_str(), static_cast<uint32_t>(msg.size()), &info, &output, nullptr);
    if (output.packData != nullptr) {
        uint8_t *fragmentData = nullptr;
        uint32_t totalLen = 0;
        (void)CreateFragmentDataForNearField(provider.ConsumeIntegral<uint32_t>(), &output,
            &fragmentData, &totalLen);
        if (fragmentData != nullptr) {
            AuthHandle authHandle;
            (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
            (void)SendNearFieldFragmentData(networkId.c_str(), authHandle, fragmentData, totalLen);
            SoftBusFree(fragmentData);
        }
        SoftBusFree(output.packData);
    }
    (void)CreateNearFieldChannel(networkId.c_str());
    DelNearFieldChannelNodeByLaneHandle(FUZZ_MOCK_LANE_HANDLE);
    return true;
}

bool LnnSendNearFieldMsgDeepTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_UNPACK_DATA_MAX_LEN));
    AckMsgInfo ackInfo = { true, provider.ConsumeIntegral<uint32_t>(), provider.ConsumeIntegral<int32_t>() };
    (void)SendNearFieldMsg(nearFieldParam, FUZZ_ONLINE_NETWORK_ID3, &ackInfo);
    return true;
}

bool LnnOnNearFieldDataRecvDeepTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_UNPACK_DATA_MAX_LEN));
    CloudQueryDataPack pack = { payload.c_str(), static_cast<uint32_t>(payload.size()), false, &info,
        provider.ConsumeBool(), provider.ConsumeIntegral<int32_t>() };
    uint8_t *packed = nullptr;
    uint32_t packedLen = 0;
    if (PackCloudQueryData(&packed, &packedLen, &pack) == SOFTBUS_OK && packed != nullptr) {
        payload.assign(reinterpret_cast<const char *>(packed), packedLen);
    }
    if (packed != nullptr) {
        SoftBusFree(packed);
    }

    std::vector<uint8_t> packet;
    AppendBe32(packet, provider.ConsumeIntegral<uint32_t>());
    AppendBe32(packet, static_cast<uint32_t>(payload.size()));
    AppendBe32(packet, 0);
    AppendBe32(packet, static_cast<uint32_t>(payload.size()));
    packet.insert(packet.end(), payload.begin(), payload.end());

    AuthTransData transData = {
        .module = MODULE_AGENT_COMMUNICATION,
        .flag = 0,
        .seq = 0,
        .len = static_cast<uint32_t>(packet.size()),
        .data = reinterpret_cast<const uint8_t *>(packet.data()),
    };
    AuthHandle authHandle;
    (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    authHandle.authId = FUZZ_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    OnNearFieldDataRecv(authHandle, &transData);
    return true;
}

bool LnnOnNearFieldDisconnectedDeepTest(FuzzedDataProvider &provider)
{
    (void)provider;
    (void)AddNearFieldChannelNode(FUZZ_ONLINE_NETWORK_ID3, FUZZ_MOCK_LANE_HANDLE);
    AuthHandle authHandle;
    (void)memset_s(&authHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    authHandle.authId = FUZZ_AUTH_ID;
    authHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    OnNearFieldDisconnected(authHandle);

    AuthHandle unknownHandle;
    (void)memset_s(&unknownHandle, sizeof(AuthHandle), 0, sizeof(AuthHandle));
    unknownHandle.authId = FUZZ_AUTH_ID2;
    unknownHandle.type = AUTH_LINK_TYPE_ENHANCED_P2P;
    OnNearFieldDisconnected(unknownHandle);
    return true;
}

bool LnnCacheAndReplayTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    (void)memset_s(&info, sizeof(ConversationBusiness), 0, sizeof(ConversationBusiness));
    if (strcpy_s(info.bundleName, BUNDLE_NAME_LEN, "SoftBusServerStubTest") != EOK ||
        strcpy_s(info.abilityName, ABILITY_NAME_LEN, "SoftBusServerStubTest") != EOK) {
        return false;
    }
    const char *udid = "test_udid";
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_CACHE_MSG_MAX_LEN));
    (void)AddReceivedMsgCache(udid, data.c_str(), static_cast<uint32_t>(data.size()), &info,
        static_cast<ConversationChannelType>(provider.ConsumeIntegralInRange<int32_t>(0, CONVERSATION_MAX - 1)));
    (void)AddReceivedMsgCache(udid, data.c_str(), 0, &info, CONVERSATION_FAR_FIELD_PUSH);
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    (void)CheckAndUpdateReplay(udid, msgId);
    (void)CheckAndUpdateReplay(udid, msgId);
    (void)CheckAndUpdateReplay(nullptr, msgId);
    std::vector<uint32_t> recentMsgIds = { provider.ConsumeIntegral<uint32_t>(), msgId };
    (void)IsMsgIdInRecentList(recentMsgIds, msgId, udid);
    ProcessCachedMessages(&info);
    std::vector<CloudQueryMsgCache> tempVec;
    CloudQueryMsgCache node;
    (void)memset_s(&node, sizeof(CloudQueryMsgCache), 0, sizeof(CloudQueryMsgCache));
    node.data = static_cast<char *>(SoftBusCalloc(FUZZ_CACHE_NODE_DATA_SIZE));
    node.length = FUZZ_CACHE_NODE_DATA_SIZE;
    tempVec.push_back(node);
    FreeTempCacheVec(tempVec);
    FreeCacheNodeWithoutLock(nullptr);
    ClearExpiredCacheWithoutLock();
    return true;
}

bool LnnSupportAndInfoTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    NodeInfo nodeInfo;
    if (!FillNodeInfo(nodeInfo, "networkIdFuzz", "udidFuzz")) {
        return false;
    }
    nodeInfo.accountId = provider.ConsumeIntegral<int64_t>();
    nodeInfo.aclState = static_cast<AclWriteState>(
        provider.ConsumeIntegralInRange<uint32_t>(0, ACL_NEED_DELAY_CHECK_WITH_CAR));
    nodeInfo.feature = provider.ConsumeIntegral<uint64_t>();
    (void)IsSupportNearField(&nodeInfo);
    (void)IsSupportFarField(&nodeInfo);
    (void)IsSameAccount(provider.ConsumeIntegral<int64_t>());
    (void)IsRegisterListener(&info);
    (void)IsProcExist(&info);
    (void)PullUpHap(&info);
    (void)LnnLoadAbilityAdapter();
    NodeInfo remoteInfo;
    (void)memset_s(&remoteInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    std::string deviceId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    (void)GetDeviceNodeInfo(deviceId.c_str(), &remoteInfo);
    (void)PrintAndGetDeviceNodeInfo(provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_PRINT_LEN_MAX),
        deviceId.c_str(), &remoteInfo);
    LnnEventExtra extra = { 0 };
    DfxRecordPostConversationData(provider.ConsumeIntegralInRange<uint64_t>(0, FUZZ_DFX_BEGIN_TIME_MAX),
        provider.ConsumeIntegral<int32_t>(), &extra);
    DfxRecordPostConversationData(0, 0, nullptr);
    HandleHmlLinkTimeout(nullptr);
    HandleHmlLinkTimeout(static_cast<const void *>(deviceId.c_str()));
    char timeoutParam = 0;
    (void)RemoveMessageHmlLinkTimeOutCustom(nullptr, &timeoutParam);
    (void)RemoveMessageHmlLinkTimeOutCustom(static_cast<const void *>("a"), &timeoutParam);
    return true;
}

bool LnnProcessReceivedDataTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string udid = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, MAX_FUZZ_STR_LEN));
    std::string actualMsg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(1, FUZZ_CACHE_MSG_MAX_LEN));
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    result.msg = actualMsg.c_str();
    result.msgLen = static_cast<uint32_t>(actualMsg.size());
    (void)CheckAndSendPrimaryUserAck(udid.c_str(), &info, provider.ConsumeIntegral<uint32_t>());
    (void)ProcessFarFieldReceivedMsg(udid.c_str(), provider.ConsumeIntegral<uint32_t>(), &result);
    (void)ProcessNearFieldUnpackedMsg(FUZZ_ONLINE_NETWORK_ID,
        static_cast<ConversationChannelType>(provider.ConsumeIntegralInRange<int32_t>(0, CONVERSATION_MAX - 1)),
        provider.ConsumeIntegral<uint32_t>(), &result);
    return true;
}

bool LnnTryAggregateFragmentTest(FuzzedDataProvider &provider)
{
    std::string data = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_CLOUD_PAYLOAD_MAX_LEN));
    uint8_t *assembledData = nullptr;
    uint32_t assembledLen = 0;
    uint32_t msgId = 0;
    FragmentAggregateResult result = { &assembledData, &assembledLen, &msgId };
    (void)TryAggregateFragment(data.c_str(), static_cast<uint32_t>(data.size()), &result);
    if (assembledData != nullptr) {
        SoftBusFree(assembledData);
    }
    return true;
}
bool LnnOnRecvConversationSyncInfoTest(FuzzedDataProvider &provider)
{
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    uint32_t len = provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_CLOUD_PAYLOAD_MAX_LEN);
    std::vector<uint8_t> msg = provider.ConsumeBytes<uint8_t>(len);
    OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, networkId.c_str(), msg.data(), len);
    return true;
}

bool LnnUnpackAndProcessTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string payload = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_UNPACK_DATA_MAX_LEN));
    UnpackedMsg result;
    (void)memset_s(&result, sizeof(UnpackedMsg), 0, sizeof(UnpackedMsg));
    if (UnpackReceivedMsg(reinterpret_cast<const uint8_t *>(payload.c_str()),
        static_cast<uint32_t>(payload.size()), &result) == SOFTBUS_OK) {
        (void)DeliverMsgToBusiness(FUZZ_ONLINE_NETWORK_ID, CONVERSATION_NEAR_FIELD_SYNC_INFO, &result);
        FreeUnpackedMsg(&result);
    }
    return true;
}

bool LnnSendCtrlMsgBySyncInfoTest(FuzzedDataProvider &provider)
{
    ConversationBusiness info;
    if (!FillConversationBusiness(provider, info)) {
        return false;
    }
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    std::string msg = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MSG_MAX_LEN));
    SendParam param = { networkId.c_str(), &info, msg.c_str(),
        static_cast<uint32_t>(msg.size()), provider.ConsumeIntegral<uint32_t>() };
    AckMsgInfo ackInfo = { provider.ConsumeBool(), provider.ConsumeIntegral<uint32_t>(),
        provider.ConsumeIntegral<int32_t>() };
    (void)LnnSendCtrlMsgBySyncInfo(param, networkId.c_str(),
        provider.ConsumeBool() ? &ackInfo : nullptr);
    return true;
}

bool LnnIsReplayMsgTest(FuzzedDataProvider &provider)
{
    std::string networkId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN - 1));
    uint32_t msgId = provider.ConsumeIntegral<uint32_t>();
    (void)IsReplayMsg(networkId.c_str(), msgId);
    (void)IsReplayMsg(nullptr, msgId);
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
    OHOS::LnnOnRecvCloudQueryInfoTest(provider);
    OHOS::LnnOnRecvCloudQueryStructuredTest(provider);
    OHOS::LnnOnRecvCloudQuerySingleSliceTest(provider);
    OHOS::LnnRegisterUnregisterListenerTest(provider);
    OHOS::LnnGetTrustedDevicesTest(provider);
    OHOS::LnnPostConversationDataTest(provider);
    OHOS::LnnDestroyNearFieldChannelTest(provider);
    OHOS::LnnPackCloudQueryDataTest(provider);
    OHOS::LnnPackAndCompressCloudMsgTest(provider);
    OHOS::LnnUnpackCloudQueryDataTest(provider);
    OHOS::LnnUnPackAndDeCompressCloudMsgTest(provider);
    OHOS::LnnPackUnpackRoundTripTest(provider);
    OHOS::LnnUnpackTlvDirectTest(provider);
    OHOS::LnnUnpackTlvBranchTest(provider);
    OHOS::LnnAckWaitTest(provider);
    OHOS::LnnNearFieldChannelTest(provider);
    OHOS::LnnNearFieldDataRecvTest(provider);
    OHOS::LnnDeviceCacheTest(provider);
    OHOS::LnnMsgIdAndSendTest(provider);
    OHOS::LnnSendNearFieldMsgDeepTest(provider);
    OHOS::LnnOnNearFieldDataRecvDeepTest(provider);
    OHOS::LnnOnNearFieldDisconnectedDeepTest(provider);
    OHOS::LnnCacheAndReplayTest(provider);
    OHOS::LnnSupportAndInfoTest(provider);
    OHOS::LnnProcessReceivedDataTest(provider);
    OHOS::LnnTryAggregateFragmentTest(provider);
    OHOS::LnnOnRecvConversationSyncInfoTest(provider);
    OHOS::LnnUnpackAndProcessTest(provider);
    OHOS::LnnSendCtrlMsgBySyncInfoTest(provider);
    OHOS::LnnIsReplayMsgTest(provider);
    return 0;
}
