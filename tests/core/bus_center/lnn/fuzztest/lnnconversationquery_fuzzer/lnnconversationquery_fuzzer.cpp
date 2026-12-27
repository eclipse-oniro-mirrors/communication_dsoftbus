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

#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>

#include "comm_log.h"
#include "lnn_conversation_query.h"
#include "lnn_sync_info_manager_struct.h"
#include "securec.h"
#include "softbus_adapter_mem.h"
#include "softbus_common.h"
#include "softbus_error_code.h"

#define FUZZ_MAX_DATA_LEN 4096

using namespace std;
namespace OHOS {

static void FuzzPostConversationData(FuzzedDataProvider &provider)
{
    string deviceId = provider.ConsumeBytesAsString(NETWORK_ID_BUF_LEN - 1);
    string data = provider.ConsumeRandomLengthString(FUZZ_MAX_DATA_LEN);
    uint32_t len = static_cast<uint32_t>(data.size());

    ConversationBusiness info = {};
    string abilityName = provider.ConsumeBytesAsString(ABILITY_NAME_LEN - 1);
    string bundleName = provider.ConsumeBytesAsString(BUNDLE_NAME_LEN - 1);
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, abilityName.c_str());
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, bundleName.c_str());

    (void)LnnPostConversationData(deviceId.c_str(), &info, data.c_str(), len);
}

static void FuzzRegisterUnregisterListener(FuzzedDataProvider &provider)
{
    ConversationBusiness info = {};
    string abilityName = provider.ConsumeBytesAsString(ABILITY_NAME_LEN - 1);
    string bundleName = provider.ConsumeBytesAsString(BUNDLE_NAME_LEN - 1);
    (void)strcpy_s(info.abilityName, ABILITY_NAME_LEN, abilityName.c_str());
    (void)strcpy_s(info.bundleName, BUNDLE_NAME_LEN, bundleName.c_str());

    (void)LnnRegisterConversationListener(&info);
    (void)LnnUnregisterConversationListener(&info);
}

static void FuzzOnRecvCloudQueryInfo(FuzzedDataProvider &provider)
{
    string udid = provider.ConsumeBytesAsString(UDID_BUF_LEN - 1);
    string data = provider.ConsumeRandomLengthString(FUZZ_MAX_DATA_LEN);
    uint32_t len = static_cast<uint32_t>(data.size());

    OnRecvCloudQueryInfo(udid.c_str(), data.c_str(), len);
}

static void FuzzOnRecvConversationSyncInfo(FuzzedDataProvider &provider)
{
    string networkId = provider.ConsumeBytesAsString(NETWORK_ID_BUF_LEN - 1);
    uint32_t len = provider.ConsumeIntegralInRange<uint32_t>(0, FUZZ_MAX_DATA_LEN);
    vector<uint8_t> msg = provider.ConsumeBytes<uint8_t>(len);

    OnRecvConversationSyncInfo(LNN_INFO_TYPE_CONVERSATION, networkId.c_str(), msg.data(), len);
}

static void FuzzGetTrustedDevices(FuzzedDataProvider &provider)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    DeviceNodeInfo *info = nullptr;
    int32_t nums = 0;
    (void)LnnGetTrustedDevices(&info, &nums);
    if (info != nullptr) {
        SoftBusFree(info);
    }
}

static void FuzzDestroyNearFieldChannel(FuzzedDataProvider &provider)
{
    string networkId = provider.ConsumeBytesAsString(NETWORK_ID_BUF_LEN - 1);
    (void)DestroyNearFieldChannel(networkId.c_str());
}

static void FuzzInitDeinit(FuzzedDataProvider &provider)
{
    (void)provider.ConsumeIntegral<uint8_t>();
    (void)InitConversationQuery();
    DeinitConversationQuery();
}

static void LnnConversationQueryFuzzTest(FuzzedDataProvider &provider)
{
    FuzzPostConversationData(provider);
    FuzzRegisterUnregisterListener(provider);
    FuzzOnRecvCloudQueryInfo(provider);
    FuzzOnRecvConversationSyncInfo(provider);
    FuzzGetTrustedDevices(provider);
    FuzzDestroyNearFieldChannel(provider);
    FuzzInitDeinit(provider);
}

} // namespace OHOS

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    OHOS::LnnConversationQueryFuzzTest(provider);
    return 0;
}
