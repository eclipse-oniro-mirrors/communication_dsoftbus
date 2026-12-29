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

#include "authukmanager_fuzzer.h"

#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>

#include "auth_uk_manager.c"
#include "fuzz_environment.h"
#include "lnn_local_net_ledger.h"

#define VALID_UK_ACL_JSON "{\"peerUdid\":\"peerudid123\",\"udid\":\"localudid123\",\"peerUserId\":100," \
    "\"userId\":200,\"peerConnDeviceId\":300,\"deviceId\":400,\"peer_account_id\":\"acc01\"," \
    "\"local_account_id\":\"acc02\",\"isClient\":true}"

using namespace std;

namespace {
void FuzzUkOnGenSuccess(uint32_t requestId, int32_t ukId)
{
    (void)requestId;
    (void)ukId;
}

void FuzzUkOnGenFailed(uint32_t requestId, int32_t reason)
{
    (void)requestId;
    (void)reason;
}
} // namespace

namespace {

class TestEnv {
public:
    TestEnv()
    {
        AuthCommonInit();
        (void)LnnInitLocalLedger();
        isInited_ = true;
    }
    ~TestEnv()
    {
        AuthCommonDeinit();
        isInited_ = false;
    }

    bool IsEnvInited(void)
    {
        return isInited_;
    }

private:
    volatile bool isInited_ = false;
};
} // namespace

namespace OHOS {
static bool InitAclInfo(FuzzedDataProvider &provider, AuthACLInfo &acl)
{
    (void)memset_s(&acl, sizeof(AuthACLInfo), 0, sizeof(AuthACLInfo));
    string udid = provider.ConsumeRandomLengthString(UDID_BUF_LEN - 1);
    if (strcpy_s(acl.sourceUdid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        return false;
    }
    if (strcpy_s(acl.sinkUdid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        return false;
    }
    string srcAccountId = provider.ConsumeRandomLengthString(ACCOUNT_ID_BUF_LEN - 1);
    if (strcpy_s(acl.sourceAccountId, ACCOUNT_ID_BUF_LEN, srcAccountId.c_str()) != EOK) {
        return false;
    }
    string sinkAccountId = provider.ConsumeRandomLengthString(ACCOUNT_ID_BUF_LEN - 1);
    if (strcpy_s(acl.sinkAccountId, ACCOUNT_ID_BUF_LEN, sinkAccountId.c_str()) != EOK) {
        return false;
    }
    acl.isServer = provider.ConsumeBool();
    acl.sourceUserId = provider.ConsumeIntegral<int32_t>();
    acl.sinkUserId = provider.ConsumeIntegral<int32_t>();
    acl.sourceTokenId = provider.ConsumeIntegral<int64_t>();
    acl.sinkTokenId = provider.ConsumeIntegral<int64_t>();
    return true;
}

static void ProcessUkInstanceOps(FuzzedDataProvider &provider, uint32_t requestId, uint32_t channelId,
    AuthACLInfo &acl, const AuthGenUkCallback &cb)
{
    AuthGenUkIdByAclInfo(&acl, requestId, &cb);
    AuthGenUkIdByAclInfo(nullptr, requestId, &cb);
    AuthGenUkIdByAclInfo(&acl, requestId, nullptr);
    CreateUkNegotiateInstance(requestId, channelId, &acl, &cb);
    PrintfAuthAclInfo(requestId, channelId, &acl);
    PrintfAuthAclInfo(requestId, channelId, nullptr);
    CheckAclInfoIsEmpty(&acl);
    CheckAclInfoIsEmpty(nullptr);
    GetSameUkInstanceNum(&acl);
    UkNegotiateInstance instance;
    (void)memset_s(&instance, sizeof(UkNegotiateInstance), 0, sizeof(UkNegotiateInstance));
    GetGenUkInstanceByReq(requestId, &instance);
    GetGenUkInstanceByChannel(channelId, &instance);
    GetGenUkInstanceByChannel(channelId, nullptr);
    GetUkNegotiateInfo(requestId);
    instance.info.isServer = provider.ConsumeBool();
    UpdateUkNegotiateInfo(requestId, &instance);
    UpdateUkNegotiateInfo(requestId, nullptr);
    SendUkNegoDeviceId(&instance);
}

static void ProcessUkAclCompare(FuzzedDataProvider &provider, const AuthACLInfo &acl, AuthACLInfo &newAcl)
{
    bool isSameSide = provider.ConsumeBool();
    CompareByAllAcl(&acl, &newAcl, isSameSide);
    CompareByAllAcl(nullptr, &newAcl, isSameSide);
    CompareByAclDiffAccountWithUserLevel(&acl, &newAcl, isSameSide);
    CompareByAclDiffAccount(&acl, &newAcl, isSameSide);
    CompareByAclSameAccount(&acl, &newAcl, isSameSide);
    CompareByAclSameAccount(nullptr, &newAcl, isSameSide);
    AclMappedFields mappedFields;
    (void)memset_s(&mappedFields, sizeof(AclMappedFields), 0, sizeof(AclMappedFields));
    MapAclFields(&acl, isSameSide, &mappedFields);
    MapAclFields(&newAcl, !isSameSide, &mappedFields);
    CompareAclFields(&acl, &newAcl, isSameSide,
        ACL_COMPARE_UDID | ACL_COMPARE_USER_ID | ACL_COMPARE_TOKEN_ID | ACL_COMPARE_ACCOUNT_ID);
    CompareAclFields(nullptr, &newAcl, isSameSide, ACL_COMPARE_UDID);
    CompareAclFields(&acl, nullptr, isSameSide, ACL_COMPARE_USER_ID);
    JudgeSameAccountByAcl(&acl);
    JudgeSameAccountByAcl(nullptr);
}

static void ProcessUkAuthParam(FuzzedDataProvider &provider, uint32_t requestId, uint32_t channelId,
    const AuthACLInfo &acl, AuthACLInfo &newAcl)
{
    NodeInfo nodeInfo;
    (void)memset_s(&nodeInfo, sizeof(NodeInfo), 0, sizeof(NodeInfo));
    HiChainAuthMode authMode =
        (HiChainAuthMode)provider.ConsumeIntegralInRange<uint32_t>(HICHAIN_AUTH_DEVICE, HICHAIN_AUTH_BUTT);
    HiChainAuthParam authParam;
    (void)memset_s(&authParam, sizeof(HiChainAuthParam), 0, sizeof(HiChainAuthParam));
    GenerateAuthParam(&nodeInfo, &nodeInfo, &acl, authMode, &authParam);
    GenerateAuthParam(nullptr, &nodeInfo, &acl, authMode, &authParam);
    GenerateAuthParam(&nodeInfo, nullptr, &acl, authMode, &authParam);
    GenerateAuthParam(&nodeInfo, &nodeInfo, nullptr, authMode, &authParam);
    GenerateAuthParam(&nodeInfo, &nodeInfo, &acl, authMode, nullptr);
    GetLocalUserIdByAclInfo(&acl);
    GetLocalUserIdByAclInfo(nullptr);
    GetUkNegoAuthParamInfo(&acl, authMode, &authParam);
    GetUkNegoAuthParamInfo(nullptr, authMode, &authParam);
    GetUkNegoAuthParamInfo(&acl, authMode, nullptr);
    ProcessAuthHichainParam(requestId, &acl, authMode);
    ProcessAuthHichainParam(requestId, nullptr, authMode);
    bool isGreater = true;
    ProcessUkNegoState(&acl, &isGreater);
    ProcessUkNegoState(nullptr, &isGreater);
    UkNegotiateInstance instance;
    (void)memset_s(&instance, sizeof(UkNegotiateInstance), 0, sizeof(UkNegotiateInstance));
    UpdateExistAclInfo(channelId, requestId, acl, &instance);
    UpdateExistAclInfo(channelId, requestId, acl, nullptr);
    int32_t ukId = 0;
    AuthFindUkIdByAclInfo(&acl, &ukId);
    AuthFindUkIdByAclInfo(nullptr, &ukId);
    AuthFindUkIdByAclInfo(&acl, nullptr);
    DeleteUkNegotiateInstance(requestId);
    AuthGenUkCallback cbRetry;
    (void)memset_s(&cbRetry, sizeof(AuthGenUkCallback), 0, sizeof(AuthGenUkCallback));
    cbRetry.onGenSuccess = FuzzUkOnGenSuccess;
    cbRetry.onGenFailed = FuzzUkOnGenFailed;
    CreateUkNegotiateInstance(requestId, channelId, &acl, &cbRetry);
    CheckAclWithLocalUdid(&acl, &newAcl);
    CheckAclWithLocalUdid(nullptr, &newAcl);
    CheckAclWithLocalUdid(&acl, nullptr);
}

static bool AuthUkManagerFuzzTestPart1(FuzzedDataProvider &provider, uint32_t &requestId, uint32_t &channelId)
{
    AuthACLInfo acl;
    if (!InitAclInfo(provider, acl)) {
        return false;
    }
    AuthGenUkCallback cb;
    (void)memset_s(&cb, sizeof(AuthGenUkCallback), 0, sizeof(AuthGenUkCallback));
    cb.onGenSuccess = FuzzUkOnGenSuccess;
    cb.onGenFailed = FuzzUkOnGenFailed;
    ProcessUkInstanceOps(provider, requestId, channelId, acl, cb);
    AuthACLInfo newAcl;
    if (!InitAclInfo(provider, newAcl)) {
        return false;
    }
    ProcessUkAclCompare(provider, acl, newAcl);
    ProcessUkAuthParam(provider, requestId, channelId, acl, newAcl);
    return true;
}

static void ProcessUkMsgHandler(FuzzedDataProvider &provider, uint32_t requestId, uint32_t &channelId)
{
    AuthDataHead head;
    (void)memset_s(&head, sizeof(AuthDataHead), 0, sizeof(AuthDataHead));
    head.dataType = static_cast<AuthDataType>(
        provider.ConsumeIntegralInRange<uint32_t>(DATA_TYPE_AUTH, DATA_TYPE_APPLY_KEY_CONNECTION));
    size_t dataLen = provider.ConsumeIntegralInRange<size_t>(0, 1024);
    vector<uint8_t> data = provider.ConsumeBytes<uint8_t>(dataLen);
    UkMsgHandler(channelId, requestId, &head, data.data(), data.size());
    UkMsgHandler(channelId, requestId, nullptr, data.data(), data.size());
    UkMsgHandler(channelId, requestId, &head, nullptr, data.size());
    head.dataType = DATA_TYPE_DEVICE_ID;
    head.len = strlen(VALID_UK_ACL_JSON);
    UkMsgHandler(channelId, requestId, &head, VALID_UK_ACL_JSON, strlen(VALID_UK_ACL_JSON));
}

static bool AuthUkManagerFuzzTestPart2(FuzzedDataProvider &provider, uint32_t &requestId, uint32_t &channelId)
{
    SyncGenUkResult *para = (SyncGenUkResult *)SoftBusMalloc(sizeof(SyncGenUkResult));
    if (para == nullptr) {
        return false;
    }
    (void)memset_s(para, sizeof(SyncGenUkResult), 0, sizeof(SyncGenUkResult));
    para->requestId = requestId;
    para->isGenUkSuccess = provider.ConsumeBool();
    AsyncCallGenUkResultReceived(para);
    AsyncCallGenUkResultReceived(nullptr);
    /* instance may have been deleted by AsyncCallGenUkResultReceived, re-create it */
    AuthGenUkCallback cbRetry;
    (void)memset_s(&cbRetry, sizeof(AuthGenUkCallback), 0, sizeof(AuthGenUkCallback));
    cbRetry.onGenSuccess = FuzzUkOnGenSuccess;
    cbRetry.onGenFailed = FuzzUkOnGenFailed;
    AuthACLInfo retryAcl;
    (void)memset_s(&retryAcl, sizeof(AuthACLInfo), 0, sizeof(AuthACLInfo));
    CreateUkNegotiateInstance(requestId, channelId, &retryAcl, &cbRetry);
    ProcessUkMsgHandler(provider, requestId, channelId);
    OnGenSuccess(requestId);
    OnGenFailed(requestId, 0);

    uint32_t dataLen = provider.ConsumeIntegral<uint32_t>();
    vector<uint8_t> deviceIdData = provider.ConsumeBytes<uint8_t>(dataLen);
    ProcessUkDeviceId(channelId, requestId, deviceIdData.data(), deviceIdData.size());
    ProcessUkDeviceId(channelId, requestId, nullptr, deviceIdData.size());
    ProcessUkDeviceId(channelId, requestId, VALID_UK_ACL_JSON, strlen(VALID_UK_ACL_JSON));
    vector<uint8_t> data = provider.ConsumeBytes<uint8_t>(dataLen);
    ProcessUkData(requestId, data.data(), data.size());
    ProcessCloseAckData(requestId, data.data(), data.size());
    SendUkNegoCloseAckEvent(channelId, requestId);
    AuthACLInfo emptyAcl;
    (void)memset_s(&emptyAcl, sizeof(AuthACLInfo), 0, sizeof(AuthACLInfo));
    UpdateAllGenCbCallback(&emptyAcl, provider.ConsumeBool(), provider.ConsumeIntegral<int32_t>(),
        provider.ConsumeIntegral<int32_t>());
    int32_t inLen = provider.ConsumeIntegral<int32_t>();
    AuthGetUkDecryptSize(inLen);
    vector<uint8_t> outData(data.size() + OVERHEAD_LEN);
    uint32_t outLen = outData.size();
    int32_t ukId = provider.ConsumeIntegral<int32_t>();
    AuthEncryptByUkId(ukId, data.data(), data.size(), outData.data(), &outLen);
    AuthEncryptByUkId(ukId, nullptr, data.size(), outData.data(), &outLen);
    AuthEncryptByUkId(ukId, data.data(), 0, outData.data(), &outLen);
    AuthEncryptByUkId(ukId, data.data(), data.size(), nullptr, &outLen);
    AuthDecryptByUkId(ukId, data.data(), data.size(), outData.data(), &outLen);
    AuthDecryptByUkId(ukId, nullptr, data.size(), outData.data(), &outLen);
    AuthDecryptByUkId(ukId, data.data(), 0, outData.data(), &outLen);
    return true;
}

static void AuthUkManagerFuzzTestPart3(FuzzedDataProvider &provider, uint32_t &requestId, uint32_t &channelId)
{
    uint64_t timeTest = provider.ConsumeIntegral<uint64_t>();
    AuthIsUkExpired(timeTest);
    GenUkSeq();
    uint8_t data[SESSION_KEY_LENGTH] = { 0 };
    int64_t authSeq = provider.ConsumeIntegral<int64_t>();
    OnSessionKeyReturned(authSeq, data, SESSION_KEY_LENGTH);
    OnSessionKeyReturned(authSeq, nullptr, SESSION_KEY_LENGTH);
    OnSessionKeyReturned((int64_t)requestId, data, SESSION_KEY_LENGTH);
    OnTransmitted(authSeq, data, SESSION_KEY_LENGTH);
    OnTransmitted(authSeq, nullptr, 0);
    OnTransmitted((int64_t)requestId, data, SESSION_KEY_LENGTH);
    OnRequest(authSeq, 0, nullptr);
    OnFinished(authSeq, 0, nullptr);
    OnFinished((int64_t)requestId, 0, nullptr);
    OnError(authSeq, 0, 0, nullptr);
    OnError((int64_t)requestId, 0, 0, nullptr);

    SecurityOnSessionOpened(channelId, 0, nullptr, SOFTBUS_OK);
    SecurityOnSessionOpened(channelId, 0, nullptr, provider.ConsumeIntegral<int32_t>());
    SecurityOnBytesReceived(channelId, (void *)data, SESSION_KEY_LENGTH);
    SecurityOnBytesReceived(channelId, nullptr, 0);
    SecuritySetChannelInfoByReqId(requestId, channelId, 0);
    SecurityOnSessionClosed(channelId);

    string peerNetworkId = provider.ConsumeRandomLengthString(NETWORK_ID_BUF_LEN);
    IsNeedSinkGenerateUk(peerNetworkId.c_str());
    IsNeedSinkGenerateUk(nullptr);
}

bool AuthUkManagerFuzzTest(FuzzedDataProvider &provider)
{
    UkNegotiateInit();
    UkNegotiateSessionInit();
    uint32_t requestId = provider.ConsumeIntegral<uint32_t>();
    uint32_t channelId = provider.ConsumeIntegral<uint32_t>();
    if (!AuthUkManagerFuzzTestPart1(provider, requestId, channelId)) {
        return false;
    }
    if (!AuthUkManagerFuzzTestPart2(provider, requestId, channelId)) {
        return false;
    }
    AuthUkManagerFuzzTestPart3(provider, requestId, channelId);

    UkNegotiateDeinit();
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
    if (!OHOS::AuthUkManagerFuzzTest(provider)) {
        return -1;
    }

    return 0;
}