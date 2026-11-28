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

#include <gtest/gtest.h>
#include <dlfcn.h>
#include <cstring>
#include <string>
#include <unordered_map>
#include <gmock/gmock.h>
#define private public // NOLINT(readability-identifier-naming)
#include "wifi_direct_init.h"
#undef private
#include "softbus_error_code.h"

using namespace testing::ext;
using namespace testing;
using ::testing::_;
using ::testing::Invoke;

namespace OHOS::SoftBus {
class MockDlsym {
public:
    MOCK_METHOD(void *, dlopen, (const char *fileName, int flag));
    MOCK_METHOD(void *, dlsym, (void *handle, const char *symbol));
};

NiceMock<MockDlsym> *mockDlsym = nullptr;

extern "C" {
// mock dlopen
void *dlopen(const char *fileName, int flag)
{
    if (mockDlsym == nullptr) {
        mockDlsym = new NiceMock<MockDlsym>();
    }
    return mockDlsym->dlopen(fileName, flag);
}

// mock dlsym
void *dlsym(void *handle, const char *symbol)
{
    if (mockDlsym == nullptr) {
        mockDlsym = new NiceMock<MockDlsym>();
    }
    return mockDlsym->dlsym(handle, symbol);
}
}

class WifiDirectInitTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp() override { }
    void TearDown() override { }
};
void WifiDirectInitTest::SetUpTestCase() {};
void WifiDirectInitTest::TearDownTestCase() {};

void AddAuthConnectionTest(const LnnEventBasicInfo *info)
{
    (void)info;
}

static constexpr uint32_t STUB_AUTH_GEN_REQUEST_ID = 100;
static constexpr uint64_t STUB_LNN_FEATURE_CAPABILTY = 200;

static int32_t StubRegAuthTransListener(int32_t, const AuthTransListener *) { return SOFTBUS_OK; }
static int32_t StubAuthGetDeviceUuid(int64_t, char *, uint16_t) { return SOFTBUS_OK; }
static int32_t StubAuthPostTransData(AuthHandle, const AuthTransData *) { return SOFTBUS_OK; }
static void StubAuthCloseConn(AuthHandle) {}
static int32_t StubAuthGetMetaType(int64_t, bool *) { return SOFTBUS_OK; }
static int32_t StubAuthStartListeningForWifiDirect(AuthLinkType, const char *, int32_t, ListenerModule *)
{
    return SOFTBUS_OK;
}
static void StubAuthStopListeningForWifiDirect(AuthLinkType, ListenerModule) {}
static uint32_t StubAuthGenRequestId(void) { return STUB_AUTH_GEN_REQUEST_ID; }
static int32_t StubAuthOpenConn(const AuthConnInfo *, uint32_t, const AuthConnCallback *, bool) { return SOFTBUS_OK; }
static int32_t StubLnnConvertDLidToUdid(const char *, IdCategory, char *, uint32_t) { return SOFTBUS_OK; }
static void StubAuthStopListening(AuthLinkType) {}
static int32_t StubTransProxyPipelineRegisterListener(TransProxyPipelineMsgType, const ITransProxyPipelineListener *)
{
    return SOFTBUS_OK;
}
static int32_t StubTransProxyPipelineGetUuidByChannelId(int32_t, char *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubTransProxyPipelineSendMessage(int32_t, const uint8_t *, uint32_t, TransProxyPipelineMsgType)
{
    return SOFTBUS_OK;
}
static LnnEnhanceFuncList *StubLnnEnhanceFuncListGet(void)
{
    static LnnEnhanceFuncList instance;
    return &instance;
}
static int32_t StubLnnGetRemoteStrInfo(const char *, InfoKey, char *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubLnnGetNetworkIdByUuid(const char *, char *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubLnnGetLocalStrInfo(InfoKey, char *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubLnnGetLocalNumU64Info(InfoKey, uint64_t *) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteByteInfo(const char *, InfoKey, uint8_t *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteBoolInfoIgnoreOnline(const char *, InfoKey, bool *) { return SOFTBUS_OK; }
static uint64_t StubLnnGetFeatureCapabilty(void) { return STUB_LNN_FEATURE_CAPABILTY; }
static bool StubIsFeatureSupport(uint64_t, FeatureCapability) { return true; }
static int32_t StubLnnSetLocalStrInfo(InfoKey, const char *) { return SOFTBUS_OK; }
static bool StubLnnGetOnlineStateById(const char *, IdCategory) { return true; }
static int32_t StubLnnSetLocalNumInfo(InfoKey, int32_t) { return SOFTBUS_OK; }
static int32_t StubLnnSyncP2pInfo(void) { return SOFTBUS_OK; }
static int32_t StubLnnGetOsTypeByNetworkId(const char *, int32_t *) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteNumInfo(const char *, InfoKey, int32_t *) { return SOFTBUS_OK; }
static int32_t StubLnnGetLocalNumInfo(InfoKey, int32_t *) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteNumU64Info(const char *, InfoKey, uint64_t *) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteNodeInfoById(const char *, IdCategory, NodeInfo *) { return SOFTBUS_OK; }
static int32_t StubLnnGetRemoteNodeInfoByKey(const char *, NodeInfo *) { return SOFTBUS_OK; }
static int32_t StubLnnGetAllOnlineNodeInfo(NodeBasicInfo **, int32_t *) { return SOFTBUS_OK; }
static int32_t StubLnnRegisterEventHandler(LnnEventType, LnnEventHandler) { return SOFTBUS_OK; }
static int32_t StubLnnGetLocalBoolInfo(InfoKey, bool *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubLnnConvertDlId(const char *, IdCategory, IdCategory, char *, uint32_t) { return SOFTBUS_OK; }
static int32_t StubGetConnectionIdByHandle(AuthHandle) { return SOFTBUS_OK; }
static int32_t StubConnSetKeepaliveByConnectionId(uint32_t, bool) { return SOFTBUS_OK; }

static const std::unordered_map<std::string, void *> &GetAuthSymbolMap()
{
    static const std::unordered_map<std::string, void *> map = {
        { "RegAuthTransListener", reinterpret_cast<void *>(StubRegAuthTransListener) },
        { "AuthGetDeviceUuid", reinterpret_cast<void *>(StubAuthGetDeviceUuid) },
        { "AuthPostTransData", reinterpret_cast<void *>(StubAuthPostTransData) },
        { "AuthCloseConn", reinterpret_cast<void *>(StubAuthCloseConn) },
        { "AuthGetMetaType", reinterpret_cast<void *>(StubAuthGetMetaType) },
        { "AuthStartListeningForWifiDirect", reinterpret_cast<void *>(StubAuthStartListeningForWifiDirect) },
        { "AuthStopListeningForWifiDirect", reinterpret_cast<void *>(StubAuthStopListeningForWifiDirect) },
        { "AuthGenRequestId", reinterpret_cast<void *>(StubAuthGenRequestId) },
        { "AuthOpenConn", reinterpret_cast<void *>(StubAuthOpenConn) },
        { "LnnConvertDLidToUdid", reinterpret_cast<void *>(StubLnnConvertDLidToUdid) },
        { "AuthStopListening", reinterpret_cast<void *>(StubAuthStopListening) },
        { "TransProxyPipelineRegisterListener", reinterpret_cast<void *>(StubTransProxyPipelineRegisterListener) },
        { "TransProxyPipelineGetUuidByChannelId", reinterpret_cast<void *>(StubTransProxyPipelineGetUuidByChannelId) },
        { "TransProxyPipelineSendMessage", reinterpret_cast<void *>(StubTransProxyPipelineSendMessage) },
        { "LnnEnhanceFuncListGet", reinterpret_cast<void *>(StubLnnEnhanceFuncListGet) },
        { "LnnGetFeatureCapabilty", reinterpret_cast<void *>(StubLnnGetFeatureCapabilty) },
        { "IsFeatureSupport", reinterpret_cast<void *>(StubIsFeatureSupport) },
        { "LnnGetOnlineStateById", reinterpret_cast<void *>(StubLnnGetOnlineStateById) },
        { "GetConnectionIdByHandle", reinterpret_cast<void *>(StubGetConnectionIdByHandle) },
        { "ConnSetKeepaliveByConnectionId", reinterpret_cast<void *>(StubConnSetKeepaliveByConnectionId) },
    };
    return map;
}

static const std::unordered_map<std::string, void *> &GetLnnSymbolMap()
{
    static const std::unordered_map<std::string, void *> map = {
        { "LnnGetRemoteStrInfo", reinterpret_cast<void *>(StubLnnGetRemoteStrInfo) },
        { "LnnGetNetworkIdByUuid", reinterpret_cast<void *>(StubLnnGetNetworkIdByUuid) },
        { "LnnGetLocalStrInfo", reinterpret_cast<void *>(StubLnnGetLocalStrInfo) },
        { "LnnGetLocalNumU64Info", reinterpret_cast<void *>(StubLnnGetLocalNumU64Info) },
        { "LnnGetRemoteByteInfo", reinterpret_cast<void *>(StubLnnGetRemoteByteInfo) },
        { "LnnGetRemoteBoolInfoIgnoreOnline", reinterpret_cast<void *>(StubLnnGetRemoteBoolInfoIgnoreOnline) },
        { "LnnSetLocalStrInfo", reinterpret_cast<void *>(StubLnnSetLocalStrInfo) },
        { "LnnSetLocalNumInfo", reinterpret_cast<void *>(StubLnnSetLocalNumInfo) },
        { "LnnSyncP2pInfo", reinterpret_cast<void *>(StubLnnSyncP2pInfo) },
        { "LnnGetOsTypeByNetworkId", reinterpret_cast<void *>(StubLnnGetOsTypeByNetworkId) },
        { "LnnGetRemoteNumInfo", reinterpret_cast<void *>(StubLnnGetRemoteNumInfo) },
        { "LnnGetLocalNumInfo", reinterpret_cast<void *>(StubLnnGetLocalNumInfo) },
        { "LnnGetRemoteNumU64Info", reinterpret_cast<void *>(StubLnnGetRemoteNumU64Info) },
        { "LnnGetRemoteNodeInfoById", reinterpret_cast<void *>(StubLnnGetRemoteNodeInfoById) },
        { "LnnGetRemoteNodeInfoByKey", reinterpret_cast<void *>(StubLnnGetRemoteNodeInfoByKey) },
        { "LnnGetAllOnlineNodeInfo", reinterpret_cast<void *>(StubLnnGetAllOnlineNodeInfo) },
        { "LnnRegisterEventHandler", reinterpret_cast<void *>(StubLnnRegisterEventHandler) },
        { "LnnGetLocalBoolInfo", reinterpret_cast<void *>(StubLnnGetLocalBoolInfo) },
        { "LnnConvertDlId", reinterpret_cast<void *>(StubLnnConvertDlId) },
    };
    return map;
}

static void *DlsymSuccessInvoke(void *, const char *symbol)
{
    if (symbol == nullptr) {
        return nullptr;
    }
    const auto &authMap = GetAuthSymbolMap();
    auto it = authMap.find(symbol);
    if (it != authMap.end()) {
        return it->second;
    }
    const auto &lnnMap = GetLnnSymbolMap();
    it = lnnMap.find(symbol);
    if (it != lnnMap.end()) {
        return it->second;
    }
    return nullptr;
}

static void ResetSoState(DBinderSoftbusServer &server)
{
    server.isLoaded_ = false;
    server.soHandle_ = nullptr;
    server.regAuthTransListenerFunc_ = nullptr;
    server.authGetDeviceUuidFunc_ = nullptr;
    server.authPostTransDataFunc_ = nullptr;
    server.authCloseConnFunc_ = nullptr;
    server.authGetMetaTypeFunc_ = nullptr;
    server.authStartListeningForWifiDirectFunc_ = nullptr;
    server.authStopListeningForWifiDirectFunc_ = nullptr;
    server.authGenRequestIdFunc_ = nullptr;
    server.authOpenConnFunc_ = nullptr;
    server.lnnConvertDLidToUdidFunc_ = nullptr;
    server.transProxyPipelineRegisterListenerFunc_ = nullptr;
    server.transProxyPipelineGetUuidByChannelIdFunc_ = nullptr;
    server.transProxyPipelineSendMessageFunc_ = nullptr;
    server.lnnEnhanceFuncListGetFunc_ = nullptr;
    server.lnnGetRemoteStrInfoFunc_ = nullptr;
    server.lnnGetNetworkIdByUuidFunc_ = nullptr;
    server.lnnGetLocalStrInfoFunc_ = nullptr;
    server.lnnGetLocalNumU64InfoFunc_ = nullptr;
    server.lnnGetRemoteByteInfoFunc_ = nullptr;
    server.lnnGetRemoteBoolInfoIgnoreOnlineFunc_ = nullptr;
    server.authStopListeningFunc_ = nullptr;
    server.lnnGetFeatureCapabiltyFunc_ = nullptr;
    server.isFeatureSupportFunc_ = nullptr;
    server.lnnSetLocalStrInfoFunc_ = nullptr;
    server.lnnGetOnlineStateByIdFunc_ = nullptr;
    server.lnnSetLocalNumInfoFunc_ = nullptr;
    server.lnnSyncP2pInfoFunc_ = nullptr;
    server.lnnGetOsTypeByNetworkIdFunc_ = nullptr;
    server.lnnGetRemoteNumInfoFunc_ = nullptr;
    server.lnnGetLocalNumInfoFunc_ = nullptr;
    server.lnnGetRemoteNumU64InfoFunc_ = nullptr;
    server.lnnGetRemoteNodeInfoByIdFunc_ = nullptr;
    server.lnnGetRemoteNodeInfoByKeyFunc_ = nullptr;
    server.lnnGetAllOnlineNodeInfoFunc_ = nullptr;
    server.lnnRegisterEventHandlerFunc_ = nullptr;
    server.lnnGetLocalBoolInfoFunc_ = nullptr;
    server.lnnConvertDlIdFunc_ = nullptr;
    server.getConnectionIdByHandleFunc_ = nullptr;
    server.connSetKeepaliveByConnectionIdFunc_ = nullptr;
}

/*
 * @tc.name: ReAuthTransListener
 * @tc.desc: test register listerner
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, ReAuthTransListener001, TestSize.Level1)
{
    mockDlsym = new NiceMock<MockDlsym>();
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().RegAuthTransListener(MODULE_P2P_LINK, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);

    ret = 1;
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return((void *)&ret));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    ret = DBinderSoftbusServer::GetInstance().RegAuthTransListener(MODULE_P2P_LINK, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthGetDeviceUuid
 * @tc.desc: test get device uuid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthGetDeviceUuid002, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().AuthGetDeviceUuid(1, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthPostTransData AuthCloseConn
 * @tc.desc: test post data, close connection
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthPostTransData003, TestSize.Level1)
{
    AuthHandle handle = {
        .authId = 1,
        .type = 1,
    };
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    DBinderSoftbusServer::GetInstance().AuthCloseConn(handle);
    int32_t ret = DBinderSoftbusServer::GetInstance().AuthPostTransData(handle, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthGetMetaType
 * @tc.desc: test get meta data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthGetMetaType004, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().AuthGetMetaType(1, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthStartListeningForWifiDirect AuthStopListeningForWifiDirect AuthStopListening
 * @tc.desc: test start listening, stop listening
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthStartListeningForWifiDirect005, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    DBinderSoftbusServer::GetInstance().AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    DBinderSoftbusServer::GetInstance().AuthStopListening(AUTH_LINK_TYPE_P2P);
    int32_t ret =
        DBinderSoftbusServer::GetInstance().AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 1, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthGenRequestId
 * @tc.desc: test get GenRequestId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthGenRequestId006, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    uint32_t ret = DBinderSoftbusServer::GetInstance().AuthGenRequestId();
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: AuthOpenConn
 * @tc.desc: test open connection
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthOpenConn007, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().AuthOpenConn(nullptr, 1, nullptr, true);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnConvertDLidToUdid
 * @tc.desc: test dlid convert to udid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnConvertDLidToUdid008, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    char remoteUdid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(DBinderSoftbusServer::GetInstance().LnnConvertDLidToUdid(
        nullptr, CATEGORY_UDID, remoteUdid, UDID_BUF_LEN), SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: TransProxyPipelineRegisterListener
 * @tc.desc: test register listener
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, TransProxyPipelineRegisterListener009, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: TransProxyPipelineGetUuidByChannelId
 * @tc.desc: test get uuid by channelid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, TransProxyPipelineGetUuidByChannelId010, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().TransProxyPipelineGetUuidByChannelId(1, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: TransProxyPipelineSendMessage
 * @tc.desc: test send message
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, TransProxyPipelineSendMessage011, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().TransProxyPipelineSendMessage(1, nullptr, 1, MSG_TYPE_P2P_NEGO);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnEnhanceFuncListGet
 * @tc.desc: test get enhance funclist
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnEnhanceFuncListGet012, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = DBinderSoftbusServer::GetInstance().LnnEnhanceFuncListGet();
    EXPECT_EQ(pfnLnnEnhanceFuncList, nullptr);
}

/*
 * @tc.name: LnnGetRemoteStrInfo
 * @tc.desc: test get remote strInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteStrInfo013, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteStrInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetNetworkIdByUuid
 * @tc.desc: test get networkid by uuid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetNetworkIdByUuid014, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetNetworkIdByUuid(nullptr, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetLocalStrInfo
 * @tc.desc: test get local strInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetLocalStrInfo015, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetLocalNumU64Info
 * @tc.desc: test get local NumU64Info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetLocalNumU64Info016, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetLocalNumU64Info(STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteByteInfo
 * @tc.desc: test get remote byteInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteByteInfo017, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteByteInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteBoolInfoIgnoreOnline
 * @tc.desc: test get remote boolInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteBoolInfoIgnoreOnline018, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret =
        DBinderSoftbusServer::GetInstance().LnnGetRemoteBoolInfoIgnoreOnline(nullptr, STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetFeatureCapabilty
 * @tc.desc: test get feature capabilty
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetFeatureCapabilty019, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    uint64_t ret = DBinderSoftbusServer::GetInstance().LnnGetFeatureCapabilty();
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: IsFeatureSupport
 * @tc.desc: test is feature support
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, IsFeatureSupport020, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    bool isFeature = DBinderSoftbusServer::GetInstance().IsFeatureSupport(1, BIT_WIFI_P2P_REUSE);
    EXPECT_EQ(isFeature, false);
}

/*
 * @tc.name: LnnSetLocalStrInfo
 * @tc.desc: test set local strInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnSetLocalStrInfo021, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetOnlineStateById
 * @tc.desc: test get onlineState by id
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetOnlineStateById022, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    bool isGetId = DBinderSoftbusServer::GetInstance().LnnGetOnlineStateById(nullptr, CATEGORY_UDID);
    EXPECT_EQ(isGetId, false);
}

/*
 * @tc.name: LnnSetLocalNumInfo
 * @tc.desc: test set local numInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnSetLocalNumInfo023, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnSetLocalNumInfo(STRING_KEY_DEV_UDID, 1);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnSyncP2pInfo
 * @tc.desc: test sync p2p info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnSyncP2pInfo024, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnSyncP2pInfo();
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetOsTypeByNetworkId
 * @tc.desc: test get os type by networkid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetOsTypeByNetworkId025, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetOsTypeByNetworkId(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteNumInfo
 * @tc.desc: test get remote numInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteNumInfo026, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteNumInfo(nullptr, STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetLocalNumInfo
 * @tc.desc: test get local numInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetLocalNumInfo027, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetLocalNumInfo(STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteNumU64Info
 * @tc.desc: test get remote numU64Info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteNumU64Info028, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteNumU64Info(nullptr, STRING_KEY_DEV_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteNodeInfoById
 * @tc.desc: test get remote nodeInfo bt id
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteNodeInfoById029, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteNodeInfoById(nullptr, CATEGORY_UDID, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetRemoteNodeInfoByKey
 * @tc.desc: test get remote nodeInfo by key
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetRemoteNodeInfoByKey030, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetRemoteNodeInfoByKey(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetAllOnlineNodeInfo
 * @tc.desc: get all online nodeInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetAllOnlineNodeInfo031, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetAllOnlineNodeInfo(nullptr, nullptr);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnRegisterEventHandler
 * @tc.desc: register event handler, last test delete mockDlsym.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnRegisterEventHandler032, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret =
        DBinderSoftbusServer::GetInstance().LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnGetLocalBoolInfo
 * @tc.desc: test LnnGetLocalBoolInfo
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetLocalBoolInfo, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnGetLocalBoolInfo(BOOL_KEY_SCREEN_STATUS, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: LnnConvertDlId
 * @tc.desc: test LnnConvertDlId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnConvertDlId, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().LnnConvertDlId(nullptr, CATEGORY_UDID, CATEGORY_UDID, nullptr, 0);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: GetConnectionIdByHandle
 * @tc.desc: test GetConnectionIdByHandle.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, GetConnectionIdByHandle, TestSize.Level1)
{
    AuthHandle handle = {
        .authId = 1,
        .type = 1,
    };
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().GetConnectionIdByHandle(handle);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
}

/*
 * @tc.name: ConnSetKeepaliveByConnectionId
 * @tc.desc: test ConnSetKeepaliveByConnectionId
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, ConnSetKeepaliveByConnectionId, TestSize.Level1)
{
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    int32_t ret = DBinderSoftbusServer::GetInstance().ConnSetKeepaliveByConnectionId(1, false);
    EXPECT_EQ(ret, SOFTBUS_WIFI_DIRECT_DLSYM_FAILED);
    delete mockDlsym;
    mockDlsym = nullptr;
}

/*
 * @tc.name: ExitFlagBranch033
 * @tc.desc: test exitFlag_ true branch for auth/trans methods (CHECK_INSTANCE_EXIT)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, ExitFlagBranch033, TestSize.Level1)
{
    mockDlsym = new NiceMock<MockDlsym>();
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return((void *)0x1));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    auto &server = DBinderSoftbusServer::GetInstance();
    server.exitFlag_ = true;
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.AuthPostTransData(handle, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    server.AuthCloseConn(handle);
    EXPECT_EQ(server.AuthGetMetaType(1, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 1, nullptr),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    EXPECT_EQ(server.AuthGenRequestId(), static_cast<uint32_t>(SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT));
    EXPECT_EQ(server.AuthOpenConn(nullptr, 1, nullptr, true), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    char remoteUdid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(server.LnnConvertDLidToUdid(nullptr, CATEGORY_UDID, remoteUdid, UDID_BUF_LEN),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    server.AuthStopListening(AUTH_LINK_TYPE_P2P);
    EXPECT_EQ(server.TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, nullptr),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.TransProxyPipelineGetUuidByChannelId(1, nullptr, 1), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.TransProxyPipelineSendMessage(1, nullptr, 1, MSG_TYPE_P2P_NEGO),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnEnhanceFuncListGet(), nullptr);
    EXPECT_FALSE(server.OpenSoftbusServerSo());

    server.exitFlag_ = false;
}

/*
 * @tc.name: ExitFlagBranch033B
 * @tc.desc: test exitFlag_ true branch for lnn methods (CHECK_INSTANCE_EXIT)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, ExitFlagBranch033B, TestSize.Level1)
{
    auto &server = DBinderSoftbusServer::GetInstance();
    server.exitFlag_ = true;
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.LnnGetRemoteStrInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetNetworkIdByUuid(nullptr, nullptr, 1), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetLocalNumU64Info(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteByteInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteBoolInfoIgnoreOnline(nullptr, STRING_KEY_DEV_UDID, nullptr),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetFeatureCapabilty(), static_cast<uint64_t>(SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT));
    EXPECT_EQ(server.IsFeatureSupport(1, BIT_WIFI_P2P_REUSE), false);
    EXPECT_EQ(server.LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetOnlineStateById(nullptr, CATEGORY_UDID), false);
    EXPECT_EQ(server.LnnSetLocalNumInfo(STRING_KEY_DEV_UDID, 1), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetOsTypeByNetworkId(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteNumInfo(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetLocalNumInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteNumU64Info(nullptr, STRING_KEY_DEV_UDID, nullptr),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById(nullptr, CATEGORY_UDID, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoByKey(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetAllOnlineNodeInfo(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnGetLocalBoolInfo(BOOL_KEY_SCREEN_STATUS, nullptr, 0), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.LnnConvertDlId(nullptr, CATEGORY_UDID, CATEGORY_UDID, nullptr, 0),
        SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.GetConnectionIdByHandle(handle), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);
    EXPECT_EQ(server.ConnSetKeepaliveByConnectionId(1, false), SOFTBUS_WIFI_DIRECT_INSTANCE_EXIT);

    server.exitFlag_ = false;
}

/*
 * @tc.name: DlopenFailedBranch034
 * @tc.desc: test dlopen failed branch for auth/trans methods (SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, DlopenFailedBranch034, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.AuthPostTransData(handle, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    server.AuthCloseConn(handle);
    EXPECT_EQ(server.AuthGetMetaType(1, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 1, nullptr),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    EXPECT_EQ(server.AuthGenRequestId(), static_cast<uint32_t>(SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED));
    EXPECT_EQ(server.AuthOpenConn(nullptr, 1, nullptr, true), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    char remoteUdid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(server.LnnConvertDLidToUdid(nullptr, CATEGORY_UDID, remoteUdid, UDID_BUF_LEN),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    server.AuthStopListening(AUTH_LINK_TYPE_P2P);
    EXPECT_EQ(server.TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, nullptr),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.TransProxyPipelineGetUuidByChannelId(1, nullptr, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.TransProxyPipelineSendMessage(1, nullptr, 1, MSG_TYPE_P2P_NEGO),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnEnhanceFuncListGet(), nullptr);
}

/*
 * @tc.name: DlopenFailedBranch034B
 * @tc.desc: test dlopen failed branch for lnn methods (SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, DlopenFailedBranch034B, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    auto &server = DBinderSoftbusServer::GetInstance();
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.LnnGetRemoteStrInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetNetworkIdByUuid(nullptr, nullptr, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetLocalNumU64Info(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteByteInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteBoolInfoIgnoreOnline(nullptr, STRING_KEY_DEV_UDID, nullptr),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetFeatureCapabilty(), static_cast<uint64_t>(SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED));
    EXPECT_EQ(server.IsFeatureSupport(1, BIT_WIFI_P2P_REUSE), false);
    EXPECT_EQ(server.LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetOnlineStateById(nullptr, CATEGORY_UDID), false);
    EXPECT_EQ(server.LnnSetLocalNumInfo(STRING_KEY_DEV_UDID, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetOsTypeByNetworkId(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteNumInfo(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetLocalNumInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteNumU64Info(nullptr, STRING_KEY_DEV_UDID, nullptr),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById(nullptr, CATEGORY_UDID, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoByKey(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetAllOnlineNodeInfo(nullptr, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetLocalBoolInfo(BOOL_KEY_SCREEN_STATUS, nullptr, 0), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnConvertDlId(nullptr, CATEGORY_UDID, CATEGORY_UDID, nullptr, 0),
        SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.GetConnectionIdByHandle(handle), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.ConnSetKeepaliveByConnectionId(1, false), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
}

/*
 * @tc.name: SuccessPath035
 * @tc.desc: test dlsym success path for all methods (function called via dlsym)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, SuccessPath035, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return((void *)0x2));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.AuthPostTransData(handle, nullptr), SOFTBUS_OK);
    server.AuthCloseConn(handle);
    EXPECT_EQ(server.AuthGetMetaType(1, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 1, nullptr), SOFTBUS_OK);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    EXPECT_EQ(server.AuthGenRequestId(), STUB_AUTH_GEN_REQUEST_ID);
    EXPECT_EQ(server.AuthOpenConn(nullptr, 1, nullptr, true), SOFTBUS_OK);
    char remoteUdid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(server.LnnConvertDLidToUdid(nullptr, CATEGORY_UDID, remoteUdid, UDID_BUF_LEN), SOFTBUS_OK);
    server.AuthStopListening(AUTH_LINK_TYPE_P2P);
    EXPECT_EQ(server.TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.TransProxyPipelineGetUuidByChannelId(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.TransProxyPipelineSendMessage(1, nullptr, 1, MSG_TYPE_P2P_NEGO), SOFTBUS_OK);
    EXPECT_EQ(server.LnnEnhanceFuncListGet(), StubLnnEnhanceFuncListGet());
    EXPECT_EQ(server.LnnGetRemoteStrInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetNetworkIdByUuid(nullptr, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumU64Info(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteByteInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteBoolInfoIgnoreOnline(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetFeatureCapabilty(), STUB_LNN_FEATURE_CAPABILTY);
    EXPECT_EQ(server.IsFeatureSupport(1, BIT_WIFI_P2P_REUSE), true);
    EXPECT_EQ(server.LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetOnlineStateById(nullptr, CATEGORY_UDID), true);
    EXPECT_EQ(server.LnnSetLocalNumInfo(STRING_KEY_DEV_UDID, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetOsTypeByNetworkId(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumInfo(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumU64Info(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById(nullptr, CATEGORY_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoByKey(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetAllOnlineNodeInfo(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalBoolInfo(BOOL_KEY_SCREEN_STATUS, nullptr, 0), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId(nullptr, CATEGORY_UDID, CATEGORY_UDID, nullptr, 0), SOFTBUS_OK);
    EXPECT_EQ(server.GetConnectionIdByHandle(handle), SOFTBUS_OK);
    EXPECT_EQ(server.ConnSetKeepaliveByConnectionId(1, false), SOFTBUS_OK);
}

/*
 * @tc.name: ReusePath036
 * @tc.desc: test reuse cached function pointer path (func_ != nullptr, dlsym not called)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, ReusePath036, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Return(nullptr));
    auto &server = DBinderSoftbusServer::GetInstance();
    AuthHandle handle = { .authId = 1, .type = 1 };

    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.AuthPostTransData(handle, nullptr), SOFTBUS_OK);
    server.AuthCloseConn(handle);
    EXPECT_EQ(server.AuthGetMetaType(1, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 1, nullptr), SOFTBUS_OK);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    EXPECT_EQ(server.AuthGenRequestId(), STUB_AUTH_GEN_REQUEST_ID);
    EXPECT_EQ(server.AuthOpenConn(nullptr, 1, nullptr, true), SOFTBUS_OK);
    char remoteUdid[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(server.LnnConvertDLidToUdid(nullptr, CATEGORY_UDID, remoteUdid, UDID_BUF_LEN), SOFTBUS_OK);
    server.AuthStopListening(AUTH_LINK_TYPE_P2P);
    EXPECT_EQ(server.TransProxyPipelineRegisterListener(MSG_TYPE_P2P_NEGO, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.TransProxyPipelineGetUuidByChannelId(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.TransProxyPipelineSendMessage(1, nullptr, 1, MSG_TYPE_P2P_NEGO), SOFTBUS_OK);
    EXPECT_EQ(server.LnnEnhanceFuncListGet(), StubLnnEnhanceFuncListGet());
    EXPECT_EQ(server.LnnGetRemoteStrInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetNetworkIdByUuid(nullptr, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumU64Info(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteByteInfo(nullptr, STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteBoolInfoIgnoreOnline(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetFeatureCapabilty(), STUB_LNN_FEATURE_CAPABILTY);
    EXPECT_EQ(server.IsFeatureSupport(1, BIT_WIFI_P2P_REUSE), true);
    EXPECT_EQ(server.LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetOnlineStateById(nullptr, CATEGORY_UDID), true);
    EXPECT_EQ(server.LnnSetLocalNumInfo(STRING_KEY_DEV_UDID, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetOsTypeByNetworkId(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumInfo(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumInfo(STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumU64Info(nullptr, STRING_KEY_DEV_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById(nullptr, CATEGORY_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoByKey(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetAllOnlineNodeInfo(nullptr, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalBoolInfo(BOOL_KEY_SCREEN_STATUS, nullptr, 0), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId(nullptr, CATEGORY_UDID, CATEGORY_UDID, nullptr, 0), SOFTBUS_OK);
    EXPECT_EQ(server.GetConnectionIdByHandle(handle), SOFTBUS_OK);
    EXPECT_EQ(server.ConnSetKeepaliveByConnectionId(1, false), SOFTBUS_OK);

    delete mockDlsym;
    mockDlsym = nullptr;
}

/*
 * @tc.name: OpenSoftbusServerSoAlreadyLoaded037
 * @tc.desc: test OpenSoftbusServerSo when isLoaded_ is true and soHandle_ is not null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, OpenSoftbusServerSoAlreadyLoaded037, TestSize.Level1)
{
    mockDlsym = new NiceMock<MockDlsym>();
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    server.isLoaded_ = true;
    server.soHandle_ = reinterpret_cast<void *>(0x10);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).Times(0);
    EXPECT_TRUE(server.OpenSoftbusServerSo());
    EXPECT_TRUE(server.isLoaded_);
}

/*
 * @tc.name: OpenSoftbusServerSoDlopenFail038
 * @tc.desc: test OpenSoftbusServerSo when dlopen returns nullptr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, OpenSoftbusServerSoDlopenFail038, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    EXPECT_FALSE(server.OpenSoftbusServerSo());
    EXPECT_FALSE(server.isLoaded_);
    EXPECT_EQ(server.soHandle_, nullptr);
}

/*
 * @tc.name: OpenSoftbusServerSoDlopenSuccess039
 * @tc.desc: test OpenSoftbusServerSo when dlopen returns valid handle
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, OpenSoftbusServerSoDlopenSuccess039, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x20)));
    EXPECT_TRUE(server.OpenSoftbusServerSo());
    EXPECT_TRUE(server.isLoaded_);
    EXPECT_EQ(server.soHandle_, reinterpret_cast<void *>(0x20));
}

/*
 * @tc.name: OpenSoftbusServerSoExitFlag040
 * @tc.desc: test OpenSoftbusServerSo when exitFlag_ is true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, OpenSoftbusServerSoExitFlag040, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    server.exitFlag_ = true;
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).Times(0);
    EXPECT_FALSE(server.OpenSoftbusServerSo());
    server.exitFlag_ = false;
}

/*
 * @tc.name: PartialResetCachedFunc041
 * @tc.desc: test cached function works after isLoaded_ reset (func_ != nullptr, dlopen not called)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, PartialResetCachedFunc041, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x30)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_OK);
    server.isLoaded_ = false;
    server.soHandle_ = nullptr;
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_OK);
}

/*
 * @tc.name: MixedCachedUncached042
 * @tc.desc: test cached methods work while uncached method hits dlopen fail
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, MixedCachedUncached042, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(nullptr));
    AuthHandle handle = { .authId = 1, .type = 1 };
    EXPECT_EQ(server.RegAuthTransListener(MODULE_P2P_LINK, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthGetDeviceUuid(1, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnSyncP2pInfo(), SOFTBUS_OK);
    EXPECT_EQ(server.AuthPostTransData(handle, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.AuthGetMetaType(1, nullptr), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_DEV_UDID, nullptr, 1), SOFTBUS_WIFI_DIRECT_DLOPEN_FAILED);
}

/*
 * @tc.name: AuthStartListeningMultiType043
 * @tc.desc: test AuthStartListeningForWifiDirect and stop with different AuthLinkType values
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, AuthStartListeningMultiType043, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x40)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_WIFI, nullptr, 8080, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_BR, nullptr, 8081, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_BLE, nullptr, 8082, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_P2P, nullptr, 8083, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_ENHANCED_P2P, nullptr, 8084, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.AuthStartListeningForWifiDirect(AUTH_LINK_TYPE_SLE, nullptr, 8085, nullptr), SOFTBUS_OK);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_WIFI, AUTH_P2P);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_BR, AUTH);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_BLE, PROXY);
    server.AuthStopListeningForWifiDirect(AUTH_LINK_TYPE_P2P, AUTH_P2P);
    server.AuthStopListening(AUTH_LINK_TYPE_WIFI);
    server.AuthStopListening(AUTH_LINK_TYPE_BR);
    server.AuthStopListening(AUTH_LINK_TYPE_BLE);
    server.AuthStopListening(AUTH_LINK_TYPE_P2P);
}

/*
 * @tc.name: IsFeatureSupportMultiCapa044
 * @tc.desc: test IsFeatureSupport with different FeatureCapability values
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, IsFeatureSupportMultiCapa044, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x50)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_WIFI_P2P_REUSE));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_BR_DUP));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_WIFI_DIRECT_TLV_NEGOTIATION));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_META_NODE_CAPABILITY));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_INFO_COMPRESS));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_COC_CONNECT_CAPABILITY));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_BLE_DIRECT_ONLINE));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_SUPPORT_SLE_CAPABILITY));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_SUPPORT_VIRTUAL_LINK));
    EXPECT_TRUE(server.IsFeatureSupport(0xFF, BIT_SUPPORT_PUSH));
    EXPECT_TRUE(server.LnnGetOnlineStateById("udid", CATEGORY_UDID));
    EXPECT_TRUE(server.LnnGetOnlineStateById("uuid", CATEGORY_UUID));
    EXPECT_TRUE(server.LnnGetOnlineStateById("networkid", CATEGORY_NETWORK_ID));
}

/*
 * @tc.name: LnnConvertDlIdMultiCategory045
 * @tc.desc: test LnnConvertDlId with different IdCategory combinations
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnConvertDlIdMultiCategory045, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x60)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    char buf[UDID_BUF_LEN] = { 0 };
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_UDID, CATEGORY_UDID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_UDID, CATEGORY_NETWORK_ID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_NETWORK_ID, CATEGORY_UDID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_UUID, CATEGORY_UDID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_UUID, CATEGORY_NETWORK_ID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDlId("test_id", CATEGORY_NETWORK_ID, CATEGORY_UUID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDLidToUdid("test_id", CATEGORY_UDID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDLidToUdid("test_id", CATEGORY_UUID, buf, UDID_BUF_LEN), SOFTBUS_OK);
    EXPECT_EQ(server.LnnConvertDLidToUdid("test_id", CATEGORY_NETWORK_ID, buf, UDID_BUF_LEN), SOFTBUS_OK);
}

/*
 * @tc.name: LnnGetNumInfoMultiKey046
 * @tc.desc: test LnnGetLocal/Remote NumInfo with different InfoKey values
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnGetNumInfoMultiKey046, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x70)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    int32_t numInfo = 0;
    EXPECT_EQ(server.LnnGetLocalNumInfo(NUM_KEY_SESSION_PORT, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumInfo(NUM_KEY_AUTH_PORT, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumInfo(NUM_KEY_PROXY_PORT, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalNumInfo(NUM_KEY_DEV_TYPE_ID, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumInfo("network_id", NUM_KEY_SESSION_PORT, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumInfo("network_id", NUM_KEY_AUTH_PORT, &numInfo), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumInfo("network_id", NUM_KEY_OS_TYPE, &numInfo), SOFTBUS_OK);
    uint64_t numU64Info = 0;
    EXPECT_EQ(server.LnnGetLocalNumU64Info(NUM_KEY_FEATURE_CAPA, &numU64Info), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNumU64Info("network_id", NUM_KEY_FEATURE_CAPA, &numU64Info), SOFTBUS_OK);
}

/*
 * @tc.name: LnnRegisterEventHandlerMultiEvent047
 * @tc.desc: test LnnRegisterEventHandler with different LnnEventType values
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectInitTest, LnnRegisterEventHandlerMultiEvent047, TestSize.Level1)
{
    ASSERT_NE(mockDlsym, nullptr);
    auto &server = DBinderSoftbusServer::GetInstance();
    ResetSoState(server);
    EXPECT_CALL(*mockDlsym, dlopen(_, _)).WillRepeatedly(Return(reinterpret_cast<void *>(0x80)));
    EXPECT_CALL(*mockDlsym, dlsym(_, _)).WillRepeatedly(Invoke(DlsymSuccessInvoke));
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_IP_ADDR_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_WIFI_STATE_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_BT_STATE_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_NODE_ONLINE_STATE_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_NETWORKID_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_DEVICE_INFO_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnRegisterEventHandler(LNN_EVENT_SLE_STATE_CHANGED, AddAuthConnectionTest), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_HICE_VERSION, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_UUID, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetLocalStrInfo(STRING_KEY_BT_MAC, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteStrInfo("network_id", STRING_KEY_DEV_NAME, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteByteInfo("network_id", BYTE_KEY_ACCOUNT_HASH, nullptr, 1), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById("udid", CATEGORY_UDID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoById("uuid", CATEGORY_UUID, nullptr), SOFTBUS_OK);
    EXPECT_EQ(server.LnnGetRemoteNodeInfoByKey("network_id", nullptr), SOFTBUS_OK);

    delete mockDlsym;
    mockDlsym = nullptr;
}
} // namespace OHOS::SoftBus