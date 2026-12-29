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
 
#include "handleconversationpost_fuzzer.h"
 
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>
#include "accesstoken_kit.h"
#include "comm_log.h"
#include "message_parcel.h"
#include "softbus_error_code.h"
#include "softbus_server.h"
#include "softbus_server_ipc_interface_code.h"
#include "system_ability_definition.h"
#include "tokenid_kit.h"
 
using namespace std;

extern "C" {
bool GetServerIsInit(void)
{
    return true;
}
} // extern "C"

const char *HAP_BUNDLE_NAME = "SoftBusServerStubTest";

namespace OHOS {
namespace Security {
namespace AccessToken {
ATokenTypeEnum AccessTokenKit::GetTokenTypeFlag(AccessTokenID tokenID)
{
    (void)tokenID;
    return ATokenTypeEnum::TOKEN_HAP;
}

int32_t AccessTokenKit::VerifyAccessToken(AccessTokenID tokenID, const std::string &permissionName)
{
    (void)tokenID;
    (void)permissionName;
    return 0;
}

int32_t AccessTokenKit::GetHapTokenInfo(AccessTokenID tokenID, HapTokenInfo &hapTokenInfoRes)
{
    (void)tokenID;
    hapTokenInfoRes.bundleName = HAP_BUNDLE_NAME;
    return 0;
}

bool TokenIdKit::IsSystemAppByFullTokenID(uint64_t fullTokenId)
{
    (void)fullTokenId;
    return true;
}
} // namespace AccessToken
} // namespace Security
} // namespace OHOS

namespace OHOS {

const std::u16string SOFTBUS_SERVER_INTERFACE_TOKEN = u"OHOS.ISoftBusServer";

bool HandleConversationPostFuzzTestNormal(FuzzedDataProvider &provider)
{
    MessageParcel data;
    MessageParcel reply;
    MessageOption option;
    sptr<OHOS::SoftBusServerStub> stub = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    if (stub == nullptr) {
        return false;
    }
 
    string msg = provider.ConsumeRandomLengthString();
    uint32_t len = static_cast<uint32_t>(msg.size());
    string networkId = provider.ConsumeRandomLengthString();
    string abilityName = provider.ConsumeRandomLengthString();
    string bundleName = provider.ConsumeRandomLengthString();

    data.WriteInterfaceToken(SOFTBUS_SERVER_INTERFACE_TOKEN);
    data.WriteUint32(len);
    data.WriteRawData(msg.c_str(), len);
    data.WriteCString(networkId.c_str());
    data.WriteCString(abilityName.c_str());
    data.WriteCString(bundleName.c_str());

    stub->OnRemoteRequest(SERVER_POST_CONVERSATION_DATA, data, reply, option);
    return true;
}

bool HandleConversationPostFuzzTestValid(FuzzedDataProvider &provider)
{
    MessageParcel data;
    MessageParcel reply;
    MessageOption option;
    sptr<OHOS::SoftBusServerStub> stub = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    if (stub == nullptr) {
        return false;
    }
    string msg = provider.ConsumeRandomLengthString(1024);
    uint32_t len = static_cast<uint32_t>(msg.size());
    string deviceId = provider.ConsumeBytesAsString(NETWORK_ID_BUF_LEN - 1);
    string abilityName = provider.ConsumeBytesAsString(ABILITY_NAME_LEN - 1);
    data.WriteInterfaceToken(SOFTBUS_SERVER_INTERFACE_TOKEN);
    data.WriteUint32(len);
    data.WriteRawData(msg.c_str(), len);
    data.WriteCString(deviceId.c_str());
    data.WriteCString(abilityName.c_str());
    data.WriteCString(HAP_BUNDLE_NAME);
    int32_t ret = stub->OnRemoteRequest(SERVER_POST_CONVERSATION_DATA, data, reply, option);
    if (ret != SOFTBUS_OK) {
        COMM_LOGE(COMM_SVC, "HandleConversationPostFuzzTestValid not covered, ret=%{public}d", ret);
    }
    return true;
}

bool HandleConversationPostFuzzTestLenMismatch(FuzzedDataProvider &provider)
{
    MessageParcel data;
    MessageParcel reply;
    MessageOption option;
    sptr<OHOS::SoftBusServerStub> stub = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    if (stub == nullptr) {
        return false;
    }
    uint32_t len = provider.ConsumeIntegral<uint32_t>();
    string msg = provider.ConsumeRandomLengthString(1024);
    data.WriteInterfaceToken(SOFTBUS_SERVER_INTERFACE_TOKEN);
    data.WriteUint32(len);
    data.WriteRawData(msg.c_str(), msg.size());
    stub->OnRemoteRequest(SERVER_POST_CONVERSATION_DATA, data, reply, option);
    return true;
}

bool HandleConversationPostFuzzTestOverflow(FuzzedDataProvider &provider)
{
    MessageParcel data;
    MessageParcel reply;
    MessageOption option;
    sptr<OHOS::SoftBusServerStub> stub = new OHOS::SoftBusServer(SOFTBUS_SERVER_SA_ID, true);
    if (stub == nullptr) {
        return false;
    }
    string msg = provider.ConsumeRandomLengthString(1024);
    uint32_t len = static_cast<uint32_t>(msg.size());
    string deviceId = provider.ConsumeBytesAsString(NETWORK_ID_BUF_LEN + 10);
    string abilityName = provider.ConsumeBytesAsString(ABILITY_NAME_LEN + 10);
    string bundleName = provider.ConsumeBytesAsString(BUNDLE_NAME_LEN + 10);
    data.WriteInterfaceToken(SOFTBUS_SERVER_INTERFACE_TOKEN);
    data.WriteUint32(len);
    data.WriteRawData(msg.c_str(), len);
    data.WriteCString(deviceId.c_str());
    data.WriteCString(abilityName.c_str());
    data.WriteCString(bundleName.c_str());
    stub->OnRemoteRequest(SERVER_POST_CONVERSATION_DATA, data, reply, option);
    return true;
}
 
bool HandleConversationPostFuzzTest(FuzzedDataProvider &provider)
{
    bool result = true;
    result = HandleConversationPostFuzzTestNormal(provider) && result;
    result = HandleConversationPostFuzzTestValid(provider) && result;
    result = HandleConversationPostFuzzTestLenMismatch(provider) && result;
    result = HandleConversationPostFuzzTestOverflow(provider) && result;
    return result;
}
 
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    OHOS::HandleConversationPostFuzzTest(provider);
    return 0;
}
} // namespace OHOS