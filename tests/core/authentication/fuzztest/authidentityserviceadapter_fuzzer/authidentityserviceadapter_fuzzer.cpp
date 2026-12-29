/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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
#include "authidentityserviceadapter_fuzzer.h"

#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>
#include <cstdio>
#include <cstdlib>

#include "auth_common_struct.h"
#include "auth_identity_service_adapter.c"
#include "comm_log.h"
#include "fuzz_environment.h"
#include "lnn_local_net_ledger.h"

#define CREATE_LIST_LEN 65

using namespace std;

namespace {
class TestEnv {
public:
    TestEnv()
    {
        (void)LnnInitLocalLedger();
        isInited_ = true;
    }
    ~TestEnv()
    {
        isInited_ = false;
    }

    bool IsEnvInited()
    {
        return isInited_;
    }

private:
    volatile bool isInited_ = false;
};
} // namespace
namespace OHOS {

void ProcessCredInfoAndQuery(FuzzedDataProvider &provider, HiChainAuthParam &hiChainParam, SoftBusCredInfo &credInfo)
{
    IdServiceGenerateAuthParam(&hiChainParam);
    IdServiceGenerateAuthParam(nullptr);
    IdServiceCopyCredId(hiChainParam.credId);
    int32_t credType = provider.ConsumeIntegral<int32_t>();
    IdServiceGetCredTypeByCredId(hiChainParam.peerUserId, hiChainParam.credId, &credType);
    IdServiceGetCredTypeByCredId(hiChainParam.peerUserId, nullptr, &credType);
    string credList = provider.ConsumeRandomLengthString(CREATE_LIST_LEN);
    IdServiceGetCredIdFromCredList(hiChainParam.peerUserId, credList.c_str());
    static const char *validCredIdList = "[\"B\",\"A\",\"C1\",\"C\"]";
    IdServiceGetCredIdFromCredList(hiChainParam.peerUserId, validCredIdList);
    IdServiceGetCredIdFromCredList(hiChainParam.peerUserId, nullptr);
    IsInvalidCredList(credList.c_str());
    IsInvalidCredList(nullptr);
    string strCredInfo = provider.ConsumeRandomLengthString(CREATE_LIST_LEN);
    OnCredAdd(hiChainParam.credId, strCredInfo.c_str());
    OnCredAdd(nullptr, nullptr);
    OnCredDelete(hiChainParam.credId, strCredInfo.c_str());
    OnCredDelete(nullptr, nullptr);
    IdServiceHandleCredAdd(hiChainParam.credId, strCredInfo.c_str());
    IsLocalCredInfo(hiChainParam.udid);
    OnCredUpdate(hiChainParam.credId, strCredInfo.c_str());
    OnCredUpdate(nullptr, nullptr);
    GetCredInfoFromJson(strCredInfo.c_str(), &credInfo);
    static const char *validCredInfoJson =
        "{\"credType\":3,\"subject\":1,\"deviceId\":\"deviceIdStub\",\"userId\":\"userIdStub\","
        "\"authorizedScope\":2}";
    GetCredInfoFromJson(validCredInfoJson, &credInfo);
    GetCredInfoFromJson("{\"credType\":2", &credInfo);
    GetCredInfoByUserIdAndCredId(hiChainParam.peerUserId, hiChainParam.credId, &credInfo);
    GetCredInfoByUserIdAndCredId(hiChainParam.peerUserId, nullptr, &credInfo);
}

void ProcessCredQueryParam(FuzzedDataProvider &provider, HiChainAuthParam &hiChainParam,
    const string &shortUdidHash, const string &shortAccountIdHash)
{
    IdServiceIsPotentialTrustedDevice(shortUdidHash.c_str(), shortAccountIdHash.c_str(), true);
    IdServiceIsPotentialTrustedDevice(nullptr, nullptr, false);
    IdServiceIsPotentialTrustedDevice(shortUdidHash.c_str(), shortAccountIdHash.c_str(), false);
    char *credListOut = nullptr;
    AuthIdServiceQueryCredential(
        hiChainParam.peerUserId, shortUdidHash.c_str(), shortAccountIdHash.c_str(), true, &credListOut);
    IdServiceDestroyCredentialList(&credListOut);
    credListOut = nullptr;
    AuthIdServiceQueryCredential(
        hiChainParam.peerUserId, shortUdidHash.c_str(), shortAccountIdHash.c_str(), false, &credListOut);
    IdServiceDestroyCredentialList(&credListOut);
    credListOut = nullptr;
    AuthIdServiceQueryCredential(
        hiChainParam.peerUserId, nullptr, nullptr, true, &credListOut);
    IdServiceDestroyCredentialList(&credListOut);
    credListOut = nullptr;
    IdServiceQueryCredential(
        hiChainParam.peerUserId, shortUdidHash.c_str(), shortAccountIdHash.c_str(), true, &credListOut);
    IdServiceDestroyCredentialList(&credListOut);
    credListOut = nullptr;
    IdServiceQueryCredential(
        hiChainParam.peerUserId, shortUdidHash.c_str(), shortAccountIdHash.c_str(), false, &credListOut);
    IdServiceDestroyCredentialList(&credListOut);
    credListOut = nullptr;
    IdServiceGenerateQueryParam(shortUdidHash.c_str(), shortAccountIdHash.c_str(), true);
    IdServiceGenerateQueryParam(shortUdidHash.c_str(), shortAccountIdHash.c_str(), false);
    IdServiceGenerateQueryParam(nullptr, nullptr, true);
}

void ProcessCredTypeAndAuth(FuzzedDataProvider &provider, HiChainAuthParam &hiChainParam, SoftBusCredInfo &credInfo,
    const string &shortUdidHash)
{
    int32_t peerUserId = provider.ConsumeIntegral<int32_t>();
    int32_t credTypeEnum = provider.ConsumeIntegralInRange<int32_t>(ACCOUNT_RELATED, ACCOUNT_BUTT);
    string peerAccountId = provider.ConsumeRandomLengthString(MAX_ACCOUNT_HASH_LEN);
    IdServiceGenerateQueryParamByCredType(peerUserId, shortUdidHash.c_str(),
        (SoftbusCredType)credTypeEnum, peerAccountId.c_str());
    IdServiceGenerateQueryParamByCredType(peerUserId, shortUdidHash.c_str(),
        (SoftbusCredType)credTypeEnum, nullptr);
    QueryCredentialFailedLog(provider.ConsumeIntegral<int32_t>());
    int32_t localUserId = provider.ConsumeIntegral<int32_t>();
    IdServiceGetCredIdByCredType(localUserId, peerUserId, credTypeEnum,
        shortUdidHash.c_str(), peerAccountId.c_str());
    IdServiceGetCredIdByCredType(localUserId, peerUserId, credTypeEnum,
        nullptr, peerAccountId.c_str());
    IdServiceDestroyCredentialList(nullptr);
    string udidForCredInfo = provider.ConsumeRandomLengthString(UDID_BUF_LEN);
    IdServiceGetCredInfoByUdid(udidForCredInfo.c_str(), &credInfo);
    IdServiceGetCredInfoByUdid(nullptr, &credInfo);
    IdServiceGetCredInfoByUdid(udidForCredInfo.c_str(), nullptr);
    string authParams = provider.ConsumeRandomLengthString(CREATE_LIST_LEN);
    DeviceAuthCallback cb;
    (void)memset_s(&cb, sizeof(DeviceAuthCallback), 0, sizeof(DeviceAuthCallback));
    int64_t peerAuthReqId = static_cast<int64_t>(hiChainParam.peerUserId);
    IdServiceAuthCredential(hiChainParam.peerUserId, peerAuthReqId,
        authParams.c_str(), &cb);
    IdServiceAuthCredential(hiChainParam.peerUserId, peerAuthReqId,
        nullptr, &cb);
    IdServiceAuthCredential(hiChainParam.peerUserId, peerAuthReqId,
        authParams.c_str(), nullptr);
    vector<uint8_t> credData = provider.ConsumeRemainingBytes<uint8_t>();
    IdServiceProcessCredData(peerAuthReqId, credData.data(), credData.size(), &cb);
    IdServiceProcessCredData(peerAuthReqId, nullptr, credData.size(), &cb);
    IdServiceProcessCredData(peerAuthReqId, credData.data(), credData.size(), nullptr);
}

void ProcessServiceGetCred(FuzzedDataProvider &provider, HiChainAuthParam &hiChainParam, SoftBusCredInfo &credInfo)
{
    ProcessCredInfoAndQuery(provider, hiChainParam, credInfo);
    string shortUdidHash = provider.ConsumeRandomLengthString(UDID_HASH_LEN);
    string shortAccountIdHash = provider.ConsumeRandomLengthString(MAX_ACCOUNT_HASH_LEN);
    ProcessCredQueryParam(provider, hiChainParam, shortUdidHash, shortAccountIdHash);
    ProcessCredTypeAndAuth(provider, hiChainParam, credInfo, shortUdidHash);
}

bool AuthIdentityServiceAdapterFuzzTest(FuzzedDataProvider &provider)
{
    HiChainAuthParam hiChainParam;
    (void)memset_s(&hiChainParam, sizeof(HiChainAuthParam), 0, sizeof(HiChainAuthParam));
    hiChainParam.peerUserId = provider.ConsumeIntegral<int32_t>();
    string udid = provider.ConsumeRandomLengthString(UDID_BUF_LEN - 1);
    if (strcpy_s(hiChainParam.udid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s udid failed!");
        return false;
    }
    string uid = provider.ConsumeRandomLengthString(MAX_ACCOUNT_HASH_LEN - 1);
    if (strcpy_s(hiChainParam.uid, MAX_ACCOUNT_HASH_LEN, uid.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s uid failed!");
        return false;
    }
    string credId = provider.ConsumeRandomLengthString(MAX_CRED_ID_SIZE - 1);
    if (strcpy_s(hiChainParam.credId, MAX_CRED_ID_SIZE, credId.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s credId failed!");
        return false;
    }
    SoftBusCredInfo credInfo;
    credInfo.credIdType = ACCOUNT_SHARED;
    (void)memset_s(&credInfo, sizeof(SoftBusCredInfo), 0, sizeof(SoftBusCredInfo));
    if (strcpy_s(credInfo.udid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s udid failed!");
        return false;
    }
    string userId = provider.ConsumeRandomLengthString(MAX_ACCOUNT_HASH_LEN - 1);
    if (strcpy_s(credInfo.userId, MAX_ACCOUNT_HASH_LEN, userId.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s uid failed!");
        return false;
    }
    IdServiceGetCredMgrInstance();
    IdServiceGetCredAuthInstance();
    IdServiceRegCredMgr();
    IdServiceUnRegCredMgr();
    ProcessServiceGetCred(provider, hiChainParam, credInfo);
    return true;
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int32_t LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static TestEnv env;
    if (!env.IsEnvInited()) {
        return -1;
    }
    FuzzedDataProvider provider(data, size);
    /* Run your code on data */

    if (!OHOS::AuthIdentityServiceAdapterFuzzTest(provider)) {
        return -1;
    }
    return 0;
}