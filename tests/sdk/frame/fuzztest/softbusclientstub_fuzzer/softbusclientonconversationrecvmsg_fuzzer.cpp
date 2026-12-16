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

#include "softbusclientstub_fuzzer.h"

#include <cstdint>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>

#include "fuzz_data_generator.h"
#include "softbus_access_token_adapter.h"
#include "softbus_adapter_mem.h"
#include "softbus_app_info.h"
#include "softbus_client_stub.h"
#include "softbus_server_ipc_interface_code.h"

namespace OHOS {

const std::u16string SOFTBUS_CLIENT_STUB_INTERFACE_TOKEN = u"OHOS.ISoftBusClient";

bool OnConversationRecvMsgInnerTest(FuzzedDataProvider &provider)
{
    sptr<OHOS::SoftBusClientStub> softBusClientStub = new OHOS::SoftBusClientStub();
    if (softBusClientStub == nullptr) {
        return false;
    }
    MessageParcel datas;
    MessageParcel reply;
    MessageOption option;
    datas.WriteInterfaceToken(SOFTBUS_CLIENT_STUB_INTERFACE_TOKEN);

    std::string abilityName = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, ABILITY_NAME_LEN));
    datas.WriteCString(abilityName.c_str());

    std::string bundleName = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, BUNDLE_NAME_LEN));
    datas.WriteCString(bundleName.c_str());

    std::string deviceId = provider.ConsumeBytesAsString(
        provider.ConsumeIntegralInRange<uint32_t>(0, NETWORK_ID_BUF_LEN));
    datas.WriteCString(deviceId.c_str());

    uint32_t msgLen = provider.ConsumeIntegral<uint32_t>();
    if (msgLen == 0) {
        return false;
    }
    std::string msg = provider.ConsumeBytesAsString(msgLen - 1);
    datas.WriteUint32(msg.size());
    datas.WriteRawData(msg.c_str(), msg.size());

    softBusClientStub->OnRemoteRequest(CLIENT_ON_CONVERSATION_RECV_MSG, datas, reply, option);
    return true;
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int32_t LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static OHOS::TestEnv env;
    if (!env.IsInited()) {
        return 0;
    }
    FuzzedDataProvider provider(data, size);
    OHOS::OnConversationRecvMsgInnerTest(provider);
    return 0;
}
