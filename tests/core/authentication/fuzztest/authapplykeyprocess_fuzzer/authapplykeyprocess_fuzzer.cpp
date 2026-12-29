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

#include "authapplykeyprocess_fuzzer.h"
#include <cstddef>
#include <cstring>
#include <fuzzer/FuzzedDataProvider.h>
#include <securec.h>

#include "auth_apply_key_process.c"
#include "auth_apply_key_process.h"
#include "auth_manager.h"
#include "comm_log.h"
#include "lnn_local_net_ledger.h"
#include "fuzz_environment.h"
#include "softbus_access_token_test.h"

#define BUF_LEN            30
#define OPERATION_CODE     25
#define AUTH_LINK_TYPE_MIN AUTH_LINK_TYPE_WIFI
#define AUTH_LINK_TYPE_MAX AUTH_LINK_TYPE_MAX
#define VALID_FINISH_JSON  "{\"peerUserId\":\"123456789012345678901234567890123\"}"
#define VALID_ACL_JSON     "{\"account_auth\":\"abcdefghij\",\"udid_auth\":\"0123456789\",\"business_type\":0}"

using namespace std;

namespace {
void FuzzOnGenSuccess(uint32_t requestId, uint8_t *applyKey, uint32_t applyKeyLen)
{
    (void)requestId;
    (void)applyKey;
    (void)applyKeyLen;
}

void FuzzOnGenFailed(uint32_t requestId, int32_t reason)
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

void SetApplyKeyNegoInfo(
    FuzzedDataProvider &provider, uint32_t requestId, bool isRecv, const GenApplyKeyStartState state)
{
    uint32_t len = provider.ConsumeIntegral<uint32_t>();
    vector<uint8_t> applyKey = provider.ConsumeRemainingBytes<uint8_t>();
    string accountHashBuf = provider.ConsumeRandomLengthString(len);
    SetNegoInfoRecvSessionKey(requestId, isRecv, applyKey.data(), applyKey.size());
    SetNegoInfoRecvCloseAck(requestId, isRecv);
    SetNegoInfoRecvFinish(requestId, isRecv, (char *)accountHashBuf.c_str());
    SetApplyKeyStartState(requestId, state);
}

void ProcessApplyKeyNegoCallback(FuzzedDataProvider &provider, uint32_t requestId, bool isServer)
{
    ApplyKeyNegoInstance instance;
    (void)memset_s(&instance, sizeof(ApplyKeyNegoInstance), 0, sizeof(ApplyKeyNegoInstance));
    instance.requestId = requestId;
    instance.isServer = isServer;
    instance.state = GEN_APPLY_KEY_STATE_START;
    instance.negoInfo.isRecvSessionKeyEvent = provider.ConsumeBool();
    instance.negoInfo.isRecvFinishEvent = provider.ConsumeBool();
    instance.negoInfo.isRecvCloseAckEvent = provider.ConsumeBool();
    string accountHash = provider.ConsumeRandomLengthString(D2D_ACCOUNT_HASH_STR_LEN - 1);
    if (strcpy_s(instance.info.accountHash, D2D_ACCOUNT_HASH_STR_LEN, accountHash.c_str()) != EOK) {
        return;
    }
    string udidHash = provider.ConsumeRandomLengthString(D2D_UDID_HASH_STR_LEN - 1);
    if (strcpy_s(instance.info.udidHash, D2D_UDID_HASH_STR_LEN, udidHash.c_str()) != EOK) {
        return;
    }
    string peerAccountHash = provider.ConsumeRandomLengthString(SHA_256_HEX_HASH_LEN - 1);
    if (strcpy_s(instance.info.peerAccountHash, SHA_256_HEX_HASH_LEN, peerAccountHash.c_str()) != EOK) {
        return;
    }
    instance.info.type = BUSINESS_TYPE_D2D;
    instance.genCb.onGenSuccess = FuzzOnGenSuccess;
    instance.genCb.onGenFailed = FuzzOnGenFailed;
    PrintfNegoInstance(&instance);
    PrintfNegoInstance(nullptr);

    SyncGenApplyKeyResult res;
    (void)memset_s(&res, sizeof(SyncGenApplyKeyResult), 0, sizeof(SyncGenApplyKeyResult));
    res.requestId = requestId;
    res.isGenApplyKeySuccess = provider.ConsumeBool();
    res.reason = provider.ConsumeIntegral<int32_t>();
    HandleAsyncNegoResult(&instance, &res);
    HandleAsyncNegoSuccess(&instance, &res);
    HandleAsyncNegoFailure(&instance, &res);

    SyncGenApplyKeyResult *asyncRes =
        static_cast<SyncGenApplyKeyResult *>(SoftBusCalloc(sizeof(SyncGenApplyKeyResult)));
    if (asyncRes != nullptr) {
        (void)memset_s(asyncRes, sizeof(SyncGenApplyKeyResult), 0, sizeof(SyncGenApplyKeyResult));
        asyncRes->requestId = requestId;
        asyncRes->isGenApplyKeySuccess = provider.ConsumeBool();
        asyncRes->reason = provider.ConsumeIntegral<int32_t>();
        AsyncCallbackGenResultReceived(static_cast<void *>(asyncRes));
    }
    AsyncCallbackGenResultReceived(nullptr);

    GenApplyKeyTimeoutProcess((void *)(uintptr_t)requestId);

    string checkHash = provider.ConsumeRandomLengthString(SHA_256_HEX_HASH_LEN);
    CheckAccountHashWithHichain(checkHash.c_str(), &instance);

    InitApplyKeyNegoInstance(requestId, provider.ConsumeIntegral<uint32_t>(), isServer, &instance);
}

static void ProcessCommConnAndData(FuzzedDataProvider &provider, uint32_t connId, const string &data, uint32_t len)
{
    ConnectionInfo connInfo;
    (void)memset_s(&connInfo, sizeof(ConnectionInfo), 0, sizeof(ConnectionInfo));
    connInfo.type = CONNECT_P2P;
    connInfo.isAvailable = provider.ConsumeIntegral<int32_t>();
    OnCommConnected(connId, &connInfo);
    int64_t seq = provider.ConsumeIntegral<int64_t>();
    OnCommDataReceived(connId, MODULE_AUTH_CHANNEL, seq, (char *)data.c_str(), len);
    OnCommDataReceived(connId, MODULE_AUTH_MSG, seq, (char *)data.c_str(), len);
    OnCommDataReceived(connId, MODULE_CONNECTION, seq, (char *)data.c_str(), len);
    OnCommDisconnected(connId, &connInfo);
}

static void ProcessFindApplyKey(const RequestBusinessInfo &reqBusInfo, vector<uint8_t> &applyKey,
    const string &localAccountShortHash)
{
    AuthFindApplyKey(&reqBusInfo, const_cast<uint8_t *>(applyKey.data()),
        const_cast<char *>(localAccountShortHash.c_str()), localAccountShortHash.length());
}

void ProcessApplyKeyInfo(FuzzedDataProvider &provider, RequestBusinessInfo reqBusInfo, int32_t channelId,
    uint32_t requestId, uint32_t connId)
{
    uint32_t len = provider.ConsumeIntegral<uint32_t>();
    string data = provider.ConsumeRandomLengthString(len);
    UnpackApplyKeyAclParam(data.c_str(), len, &reqBusInfo);
    int32_t reason = provider.ConsumeIntegral<int32_t>();
    UpdateAllGenCbCallback(&reqBusInfo, true, reason);
    string accountHashBuf = provider.ConsumeRandomLengthString(len);
    string accountString = provider.ConsumeRandomLengthString(len);
    GenerateAccountHash((char *)accountString.c_str(), (char *)accountHashBuf.c_str(), accountHashBuf.length());
    string localUdidShortHash = provider.ConsumeRandomLengthString(len);
    string localAccountShortHash = provider.ConsumeRandomLengthString(len);
    GetUdidAndAccountShortHash((char *)localUdidShortHash.c_str(), localUdidShortHash.length(),
        (char *)localAccountShortHash.c_str(), localAccountShortHash.length());
    bool isGreater = true;
    ProcessApplyKeyNegoState(&reqBusInfo, &isGreater);
    StartApplyKeyHichain(connId, &reqBusInfo, requestId);
    SendApplyKeyNegoDeviceId(connId, &reqBusInfo, requestId);
    vector<uint8_t> applyKey = provider.ConsumeRemainingBytes<uint8_t>();
    ProcessCommConnAndData(provider, connId, data, len);
    ProcessFindApplyKey(reqBusInfo, applyKey, localAccountShortHash);
    GenApplyKeySeq();
    uint64_t time = provider.ConsumeIntegral<uint64_t>();
    AuthIsApplyKeyExpired(time);
    char udidShortHashBuf[D2D_UDID_HASH_STR_LEN] = { 0 };
    GenerateUdidShortHash(udidShortHashBuf, D2D_UDID_HASH_STR_LEN);
    char accountShortHashBuf[D2D_ACCOUNT_HASH_STR_LEN] = { 0 };
    GenerateAccountShortHash(accountShortHashBuf, D2D_ACCOUNT_HASH_STR_LEN);
    GenApplyKeyCallback genCb;
    (void)memset_s(&genCb, sizeof(GenApplyKeyCallback), 0, sizeof(GenApplyKeyCallback));
    genCb.onGenSuccess = FuzzOnGenSuccess;
    genCb.onGenFailed = FuzzOnGenFailed;
    AuthGenApplyKey(&reqBusInfo, requestId, connId, &genCb);
    AuthGenApplyKey(nullptr, requestId, connId, &genCb);
    AuthGenApplyKey(&reqBusInfo, requestId, connId, nullptr);
    AuthFindApplyKey(nullptr, const_cast<uint8_t *>(applyKey.data()),
        const_cast<char *>(localAccountShortHash.c_str()), localAccountShortHash.length());
    AuthFindApplyKey(&reqBusInfo, nullptr, const_cast<char *>(localAccountShortHash.c_str()),
        localAccountShortHash.length());
    AuthFindApplyKey(&reqBusInfo, const_cast<uint8_t *>(applyKey.data()), nullptr,
        localAccountShortHash.length());
}

static bool InitReqBusInfo(FuzzedDataProvider &provider, RequestBusinessInfo &reqBusInfo)
{
    (void)memset_s(&reqBusInfo, sizeof(RequestBusinessInfo), 0, sizeof(RequestBusinessInfo));
    string udidHash = provider.ConsumeRandomLengthString(D2D_UDID_HASH_STR_LEN - 1);
    if (strcpy_s(reqBusInfo.udidHash, D2D_UDID_HASH_STR_LEN, udidHash.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s udidHash failed !");
        return false;
    }
    string accountHash = provider.ConsumeRandomLengthString(D2D_ACCOUNT_HASH_STR_LEN - 1);
    if (strcpy_s(reqBusInfo.accountHash, D2D_ACCOUNT_HASH_STR_LEN, accountHash.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s accountHash failed !");
        return false;
    }
    string peerAccountHash = provider.ConsumeRandomLengthString(SHA_256_HEX_HASH_LEN - 1);
    if (strcpy_s(reqBusInfo.peerAccountHash, SHA_256_HEX_HASH_LEN, peerAccountHash.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s peerAccountHash failed !");
        return false;
    }
    reqBusInfo.type = BUSINESS_TYPE_D2D;
    return true;
}

void ProcessApplyKey(FuzzedDataProvider &provider, AuthSessionInfo &sessionInfo, int64_t authSeq, uint32_t requestId)
{
    vector<uint8_t> data = provider.ConsumeRemainingBytes<uint8_t>();
    RequestBusinessInfo reqBusInfo;
    if (!InitReqBusInfo(provider, reqBusInfo)) {
        return;
    }
    GetSameApplyKeyInstanceNum(&reqBusInfo);
    SetApplyKeyStartState(requestId, GEN_APPLY_KEY_STATE_START);
    int32_t channelId = provider.ConsumeIntegral<int32_t>();
    GenApplyKeyCallback genCb;
    (void)memset_s(&genCb, sizeof(GenApplyKeyCallback), 0, sizeof(GenApplyKeyCallback));
    genCb.onGenSuccess = FuzzOnGenSuccess;
    genCb.onGenFailed = FuzzOnGenFailed;
    CreateApplyKeyNegoInstance(&reqBusInfo, requestId, (uint32_t)channelId, sessionInfo.isServer, &genCb);
    uint32_t secondReqId = requestId ^ 0x5a5au;
    ProcessApplyKeyDeviceId(channelId, secondReqId, VALID_ACL_JSON, strlen(VALID_ACL_JSON));
    ProcessApplyKeyDeviceId(channelId, requestId, data.data(), data.size());
    ProcessApplyKeyData((uint32_t)channelId, data.data(), data.size());
    AuthDataHead authDataHead = {
        .dataType = provider.ConsumeIntegralInRange<uint32_t>(DATA_TYPE_AUTH, DATA_TYPE_APPLY_KEY_CONNECTION),
        .module = (int32_t)provider.ConsumeIntegralInRange<int32_t>(MODULE_MIN, MODULE_MAX),
        .seq = authSeq,
        .flag = sessionInfo.isConnectServer ? SERVER_SIDE_FLAG : CLIENT_SIDE_FLAG,
        .len = data.size(),
    };
    ApplyKeyMsgHandler(channelId, requestId, &authDataHead, data.data(), data.size());
    ApplyKeyNegoInstance applykeyinstance;
    uint32_t connId = provider.ConsumeIntegral<uint32_t>();
    (void)memset_s(&applykeyinstance, sizeof(ApplyKeyNegoInstance), 0, sizeof(ApplyKeyNegoInstance));
    applykeyinstance.connId = connId;
    applykeyinstance.requestId = requestId;
    applykeyinstance.state = GEN_APPLY_KEY_STATE_START;
    GetGenApplyKeyInstanceByReq(requestId, &applykeyinstance);
    GetGenApplyKeyInstanceByChannel(channelId, &applykeyinstance);
    ProcessApplyKeyInfo(provider, reqBusInfo, channelId, requestId, connId);
    PostApplyKeyData(connId, true, &authDataHead, data.data());
    SendApplyKeyNegoCloseAckEvent(channelId, requestId, true);
    OnTransmitted(authSeq, data.data(), data.size());
    AuthGenApplyKeyStartTimeout(requestId);
    ProcessApplyKeyCloseAckData((uint32_t)channelId, data.data(), data.size());
    vector<uint8_t> sessionKey = provider.ConsumeRemainingBytes<uint8_t>();
    OnSessionKeyReturned(authSeq, sessionKey.data(), sessionKey.size());
    OnSessionKeyReturned((int64_t)requestId, sessionKey.data(), sessionKey.size());
}

bool AuthApplyKeyProcessFuzzTest(FuzzedDataProvider &provider)
{
    AuthSessionInfo sessionInfo;
    (void)memset_s(&sessionInfo, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
    sessionInfo.isServer = provider.ConsumeBool();
    string udid = provider.ConsumeRandomLengthString(UDID_BUF_LEN - 1);
    string uuid = provider.ConsumeRandomLengthString(UUID_BUF_LEN - 1);
    if (strcpy_s(sessionInfo.udid, UDID_BUF_LEN, udid.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s udid failed !");
        return false;
    }
    if (strcpy_s(sessionInfo.uuid, UUID_BUF_LEN, uuid.c_str()) != EOK) {
        COMM_LOGE(COMM_TEST, "strcpy_s uuid failed !");
        return false;
    }
    sessionInfo.connInfo.type =
        (AuthLinkType)provider.ConsumeIntegralInRange<uint32_t>(AUTH_LINK_TYPE_MIN, AUTH_LINK_TYPE_MAX);
    sessionInfo.connId = (uint64_t)sessionInfo.connInfo.type << INT32_BIT_NUM;
    sessionInfo.isConnectServer = provider.ConsumeBool();
    ApplyKeyNegoInit();
    InitApplyKeyNegoInstanceList();
    uint32_t requestId = provider.ConsumeIntegral<uint32_t>();
    int64_t authSeq = provider.ConsumeIntegral<int64_t>();
    string reqParams = provider.ConsumeRandomLengthString(BUF_LEN);
    OnRequest(authSeq, OPERATION_CODE, reqParams.c_str());
    PackApplyKeyAclParam(BUSINESS_TYPE_D2D);
    ProcessApplyKey(provider, sessionInfo, authSeq, requestId);
    SetApplyKeyNegoInfo(provider, requestId, true, GEN_APPLY_KEY_STATE_START);
    SetApplyKeyNegoInfo(provider, requestId, true, GEN_APPLY_KEY_STATE_UNKNOW);
    ApplyKeyGetLightAccountInstance();
    OnGenSuccess(requestId);
    ProcessApplyKeyNegoCallback(provider, requestId, sessionInfo.isServer);
    uint32_t len = provider.ConsumeIntegral<uint32_t>();
    string returnData = provider.ConsumeRandomLengthString(len);
    int32_t operationCode = provider.ConsumeIntegral<int32_t>();
    OnFinished(authSeq, operationCode, returnData.c_str());
    OnFinished((int64_t)requestId, operationCode, VALID_FINISH_JSON);
    int32_t errCode = provider.ConsumeIntegral<int32_t>();
    OnError(authSeq, operationCode, errCode, returnData.c_str());
    OnError((int64_t)requestId, operationCode, errCode, returnData.c_str());
    DeleteApplyKeyNegoInstance(requestId);
    DeleteApplyKeyNegoInstance(requestId ^ 0x5a5au);
    ApplyKeyNegoDeinit();
    DeInitApplyKeyNegoInstanceList();
    RequireApplyKeyNegoListLock();
    ReleaseApplyKeyNegoListLock();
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
    if (!OHOS::AuthApplyKeyProcessFuzzTest(provider)) {
        return -1;
    }
    return 0;
}