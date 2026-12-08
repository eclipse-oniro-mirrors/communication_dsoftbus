/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <securec.h>
#include <string>
#include <thread>

#include "data/link_manager.h"
#include "dsoftbus_enhance_interface.h"
#include "g_enhance_lnn_func.h"
#include "softbus_adapter_mem.h"
#include "wifi_direct_mock.h"
#include "wifi_direct_utils.h"
#include "wifi_direct_init.h"

using namespace testing::ext;
using testing::_;
using ::testing::Return;

constexpr int32_t FREQ3 = 5300;
constexpr int32_t WAIT_SERIAL_THREAD_MS = 100;

extern "C" {
int32_t LnnGetRecommendChannel(const char *udid, int32_t *preferChannel);
}

namespace OHOS::SoftBus {
class WifiDirectUtilsPart2Test : public testing::Test {
public:
    static void SetUpTestCase() { }
    static void TearDownTestCase() { }
    void SetUp() override { }
    void TearDown() override { }
};
/*
 * @tc.name: CheckLinkAtDfsChannelConflictLocalOsTest
 * @tc.desc: test CheckLinkAtDfsChannelConflict when remote os type equals local os type or link type mismatches
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, CheckLinkAtDfsChannelConflictLocalOsTest, TestSize.Level1)
{
    std::string uuid = "0123456789ABCDEF";
    std::string remoteDeviceId = "localOsDevice";
    int32_t frequency = FREQ3;
    int32_t osType = OH_OS_TYPE;
    WifiDirectInterfaceMock mock;

    EXPECT_CALL(mock, LnnGetNetworkIdByUuid(_, _, _))
        .WillRepeatedly([](const std::string &uuid, char *buf, uint32_t len) {
            (void)strcpy_s(buf, len, "networkId");
            return SOFTBUS_OK;
        });
    EXPECT_CALL(mock, LnnGetOsTypeByNetworkId(_, _))
        .WillRepeatedly([&osType](const char *networkId, int32_t *type) {
            *type = osType;
            return SOFTBUS_OK;
        });
    LinkManager::GetInstance().ProcessIfAbsent(
        InnerLink::LinkType::P2P, remoteDeviceId, [frequency](InnerLink &innerLink) {
            innerLink.SetFrequency(frequency);
        });
    auto ret = WifiDirectUtils::CheckLinkAtDfsChannelConflict(uuid, InnerLink::LinkType::P2P);
    EXPECT_EQ(ret, false);

    ret = WifiDirectUtils::CheckLinkAtDfsChannelConflict(uuid, InnerLink::LinkType::HML);
    EXPECT_EQ(ret, false);

    LinkManager::GetInstance().RemoveLink(InnerLink::LinkType::P2P, remoteDeviceId);
}

/*
 * @tc.name: SerialParallelFlowBlockTest
 * @tc.desc: test serial flow is blocked while parallel flow holds the lock
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, SerialParallelFlowBlockTest, TestSize.Level1)
{
    std::atomic<bool> serialDone = false;

    WifiDirectUtils::ParallelFlowEnter();
    std::thread serialThread([&serialDone]() {
        WifiDirectUtils::SerialFlowEnter();
        serialDone = true;
        WifiDirectUtils::SerialFlowExit();
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(WAIT_SERIAL_THREAD_MS));
    EXPECT_EQ(serialDone.load(), false);

    WifiDirectUtils::ParallelFlowExit();
    serialThread.join();
    EXPECT_EQ(serialDone.load(), true);
}

/*
 * @tc.name: GetRecommendChannelFromLnnSuccessTest
 * @tc.desc: test GetRecommendChannelFromLnn when enhance function is implemented
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetRecommendChannelFromLnnSuccessTest, TestSize.Level1)
{
    std::string networkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = DBinderSoftbusServer::GetInstance().LnnEnhanceFuncListGet();
    ASSERT_NE(pfnLnnEnhanceFuncList, nullptr);
    auto originRecommendChannelFunc = pfnLnnEnhanceFuncList->lnnGetRecommendChannel;
    pfnLnnEnhanceFuncList->lnnGetRecommendChannel = LnnGetRecommendChannel;
    EXPECT_CALL(mock, LnnGetRecommendChannel(_, _))
        .WillRepeatedly([](const char *udid, int32_t *preferChannel) {
            *preferChannel = 36;
            return SOFTBUS_OK;
        });

    auto ret = WifiDirectUtils::GetRecommendChannelFromLnn(networkId);
    EXPECT_EQ(ret, 36);

    EXPECT_CALL(mock, LnnGetRecommendChannel(_, _)).WillRepeatedly(Return(SOFTBUS_ERR));
    ret = WifiDirectUtils::GetRecommendChannelFromLnn(networkId);
    EXPECT_EQ(ret, SOFTBUS_ERR);
    pfnLnnEnhanceFuncList->lnnGetRecommendChannel = originRecommendChannelFunc;
}

/*
 * @tc.name: GetRecommendChannelFromLnnNotImplementTest
 * @tc.desc: test GetRecommendChannelFromLnn when enhance function is not implemented
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetRecommendChannelFromLnnNotImplementTest, TestSize.Level1)
{
    std::string networkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = DBinderSoftbusServer::GetInstance().LnnEnhanceFuncListGet();
    ASSERT_NE(pfnLnnEnhanceFuncList, nullptr);
    auto originRecommendChannelFunc = pfnLnnEnhanceFuncList->lnnGetRecommendChannel;
    pfnLnnEnhanceFuncList->lnnGetRecommendChannel = nullptr;

    auto ret = WifiDirectUtils::GetRecommendChannelFromLnn(networkId);
    EXPECT_EQ(ret, SOFTBUS_NOT_IMPLEMENT);
    pfnLnnEnhanceFuncList->lnnGetRecommendChannel = originRecommendChannelFunc;
}

/*
 * @tc.name: GetLocalPtkFailedTest
 * @tc.desc: test GetLocalPtk when both ptk and default ptk are unavailable
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetLocalPtkFailedTest, TestSize.Level1)
{
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = DBinderSoftbusServer::GetInstance().LnnEnhanceFuncListGet();
    ASSERT_NE(pfnLnnEnhanceFuncList, nullptr);
    auto originDefaultPtkFunc = pfnLnnEnhanceFuncList->lnnGetLocalDefaultPtkByUuid;
    auto originPtkFunc = pfnLnnEnhanceFuncList->lnnGetLocalPtkByUuid;
    pfnLnnEnhanceFuncList->lnnGetLocalDefaultPtkByUuid = LnnGetLocalDefaultPtkByUuid;
    pfnLnnEnhanceFuncList->lnnGetLocalPtkByUuid = LnnGetLocalPtkByUuid;
    std::string remoteNetworkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetLocalPtkByUuid(_, _, _)).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_CALL(mock, LnnGetLocalDefaultPtkByUuid(_, _, _)).WillRepeatedly(Return(SOFTBUS_ERR));
    EXPECT_TRUE(WifiDirectUtils::GetLocalPtk(remoteNetworkId).empty());

    EXPECT_CALL(mock, LnnGetLocalPtkByUuid(_, _, _)).WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    EXPECT_TRUE(WifiDirectUtils::GetLocalPtk(remoteNetworkId).empty());
    pfnLnnEnhanceFuncList->lnnGetLocalDefaultPtkByUuid = originDefaultPtkFunc;
    pfnLnnEnhanceFuncList->lnnGetLocalPtkByUuid = originPtkFunc;
}

/*
 * @tc.name: RemoteMacToDeviceIdAllOnlineNodeFailedTest
 * @tc.desc: test RemoteMacToDeviceId when get online node info fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, RemoteMacToDeviceIdAllOnlineNodeFailedTest, TestSize.Level1)
{
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetAllOnlineNodeInfo(_, _)).WillOnce(Return(SOFTBUS_ERR));
    auto ret = WifiDirectUtils::RemoteMacToDeviceId("11:22:33:44:55:66");
    EXPECT_EQ(ret, "");
}

/*
 * @tc.name: RemoteMacToDeviceIdSkipTest
 * @tc.desc: test RemoteMacToDeviceId when remote mac is not match any online node
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, RemoteMacToDeviceIdSkipTest, TestSize.Level1)
{
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetAllOnlineNodeInfo(_, _))
        .WillOnce([](NodeBasicInfo **info, int32_t *infoNum) {
            *infoNum = 2;
            *info = static_cast<NodeBasicInfo *>(SoftBusMalloc(sizeof(NodeBasicInfo) * 2));
            (void)memset_s(*info, sizeof(NodeBasicInfo) * 2, 0, sizeof(NodeBasicInfo) * 2);
            (void)strcpy_s((*info)[0].networkId, NETWORK_ID_BUF_LEN, "networkId0");
            (void)strcpy_s((*info)[1].networkId, NETWORK_ID_BUF_LEN, "networkId1");
            return SOFTBUS_OK;
        });
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_ERR));

    auto ret = WifiDirectUtils::RemoteMacToDeviceId("11:22:33:44:55:66");
    EXPECT_EQ(ret, "");
}

/*
 * @tc.name: RemoteMacToDeviceIdMatchTest
 * @tc.desc: test RemoteMacToDeviceId when remote mac matches an online node
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, RemoteMacToDeviceIdMatchTest, TestSize.Level1)
{
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetAllOnlineNodeInfo(_, _))
        .WillOnce([](NodeBasicInfo **info, int32_t *infoNum) {
            *infoNum = 2;
            *info = static_cast<NodeBasicInfo *>(SoftBusMalloc(sizeof(NodeBasicInfo) * 2));
            (void)memset_s(*info, sizeof(NodeBasicInfo) * 2, 0, sizeof(NodeBasicInfo) * 2);
            (void)strcpy_s((*info)[0].networkId, NETWORK_ID_BUF_LEN, "networkId0");
            (void)strcpy_s((*info)[1].networkId, NETWORK_ID_BUF_LEN, "networkId1");
            return SOFTBUS_OK;
        });
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _))
        .WillRepeatedly([](const std::string &networkId, InfoKey key, char *info, uint32_t len) {
            (void)strcpy_s(info, len, "11:22:33:44:55:66");
            return SOFTBUS_OK;
        });

    auto ret = WifiDirectUtils::RemoteMacToDeviceId("11:22:33:44:55:66");
    EXPECT_EQ(ret, "11:22:33:44:55:66");
}

/*
 * @tc.name: GetLocalPtkFuncPointerNullTest
 * @tc.desc: test GetLocalPtk when lnnGetLocalPtkByUuid is not implemented
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetLocalPtkFuncPointerNullTest, TestSize.Level1)
{
    std::string remoteNetworkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->lnnGetLocalPtkByUuid = nullptr;

    auto ret = WifiDirectUtils::GetLocalPtk(remoteNetworkId);
    EXPECT_EQ(ret.size(), static_cast<size_t>(16));
    pfnLnnEnhanceFuncList->lnnGetLocalPtkByUuid = LnnGetLocalPtkByUuid;
}

/*
 * @tc.name: GetLocalPtkDefaultFuncPointerNullTest
 * @tc.desc: test GetLocalPtk when lnnGetLocalDefaultPtkByUuid is not implemented
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetLocalPtkDefaultFuncPointerNullTest, TestSize.Level1)
{
    std::string remoteNetworkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetLocalPtkByUuid(_, _, _)).WillRepeatedly(Return(SOFTBUS_NOT_FIND));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->lnnGetLocalDefaultPtkByUuid = nullptr;

    auto ret = WifiDirectUtils::GetLocalPtk(remoteNetworkId);
    EXPECT_EQ(ret.size(), static_cast<size_t>(16));
    pfnLnnEnhanceFuncList->lnnGetLocalDefaultPtkByUuid = LnnGetLocalDefaultPtkByUuid;
}

/*
 * @tc.name: GetRemotePtkDefaultFuncPointerNullTest
 * @tc.desc: test GetRemotePtk when lnnGetRemoteDefaultPtkByUuid is not implemented
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(WifiDirectUtilsPart2Test, GetRemotePtkDefaultFuncPointerNullTest, TestSize.Level1)
{
    std::string remoteNetworkId = "testNetworkId";
    WifiDirectInterfaceMock mock;
    EXPECT_CALL(mock, LnnGetRemoteStrInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(mock, LnnGetRemoteByteInfo(_, _, _, _)).WillRepeatedly(Return(SOFTBUS_OK));
    LnnEnhanceFuncList *pfnLnnEnhanceFuncList = LnnEnhanceFuncListGet();
    pfnLnnEnhanceFuncList->lnnGetRemoteDefaultPtkByUuid = nullptr;

    auto ret = WifiDirectUtils::GetRemotePtk(remoteNetworkId);
    EXPECT_EQ(ret.size(), static_cast<size_t>(16));
    pfnLnnEnhanceFuncList->lnnGetRemoteDefaultPtkByUuid = LnnGetRemoteDefaultPtkByUuid;
}

} // namespace OHOS::SoftBus