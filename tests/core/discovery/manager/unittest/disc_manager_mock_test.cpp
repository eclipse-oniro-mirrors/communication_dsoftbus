/*
 * Copyright (c) 2022-2024 Huawei Device Co., Ltd.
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

#include <csignal>
#include <cstring>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <thread>
#include <unistd.h>

#include "ble_mock.h"
#include "coap_mock.h"
#include "constraint_mock.h"
#include "disc_interface.h"
#include "disc_log.h"
#include "disc_manager.h"
#include "softbus_error_code.h"
#include "usb_mock.h"
#include "nfc_mock.h"

using namespace testing::ext;
using testing::Return;

extern "C" {
int32_t ClientOnPublishLNNResult(const char *pkgName, int32_t pid, int32_t publishId, int32_t reason)
{
    (void)pkgName;
    (void)pid;
    (void)publishId;
    (void)reason;
    return SOFTBUS_OK;
}

int32_t ClientOnRefreshLNNResult(const char *pkgName, int32_t pid, int32_t refreshId, int32_t reason)
{
    (void)pkgName;
    (void)pid;
    (void)refreshId;
    (void)reason;
    return SOFTBUS_OK;
}
}

namespace {
uint32_t g_segmentFaultCount = 0;

void SignalHandler(int32_t sig, siginfo_t *info, void *context)
{
    (void)sig;
    (void)info;
    (void)context;
    g_segmentFaultCount++;
}
} // namespace

namespace OHOS {
class DiscManagerMockTest : public testing::Test {
public:
    static void SetUpTestCase()
    {
        globalConstraintMock_ = new ConstraintMock();
        globalConstraintMock_->SetupStub();
    }

    static void TearDownTestCase()
    {
        delete globalConstraintMock_;
        globalConstraintMock_ = nullptr;
    }

    void SetUp() override { }

    void TearDown() override { }

    static void OnDeviceFoundInner(const DeviceInfo *device, const InnerDeviceInfoAddtions *additions)
    {
        innerDeviceInfo_ = *device;
    }

    static int32_t OnDeviceFound(const char *packageName, const DeviceInfo *device,
                                 const InnerDeviceInfoAddtions *additions, int32_t subscribeId)
    {
        (void)subscribeId;
        callbackPackageName_ = packageName;
        deviceInfo_ = *device;
        return SOFTBUS_OK;
    }

    static void DiscMgrInitFuncMock()
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        UsbMock usbMock;
        usbMock.SetupStub();
        NfcMock nfcMock;
        nfcMock.SetupStub();
        EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    }

    static void DiscMgrDeInitFuncMock()
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        UsbMock usbMock;
        usbMock.SetupStub();
        NfcMock nfcMock;
        nfcMock.SetupStub();
        DiscMgrDeinit();
    }

    static inline DiscInnerCallback innerCallback_ { OnDeviceFoundInner };
    static inline IServerDiscInnerCallback serverCallback_ { OnDeviceFound };
    static inline DeviceInfo innerDeviceInfo_;
    static inline DeviceInfo deviceInfo_;

    static constexpr int32_t PUBLISH_ID1 = 1;
    static constexpr int32_t PUBLISH_ID2 = 2;
    static constexpr int32_t PUBLISH_ID3 = 3;
    static constexpr int32_t PUBLISH_ID4 = 4;
    static constexpr int32_t PUBLISH_ID5 = 5;
    static constexpr int32_t PUBLISH_ID6 = 6;
    static constexpr int32_t PUBLISH_ID7 = 7;
    static constexpr int32_t PUBLISH_ID8 = 8;

    static constexpr int32_t SUBSCRIBE_ID1 = 1;
    static constexpr int32_t SUBSCRIBE_ID2 = 2;
    static constexpr int32_t SUBSCRIBE_ID3 = 3;
    static constexpr int32_t SUBSCRIBE_ID4 = 4;
    static constexpr int32_t SUBSCRIBE_ID5 = 5;
    static constexpr int32_t SUBSCRIBE_ID6 = 6;
    static constexpr int32_t SUBSCRIBE_ID7 = 7;
    static constexpr int32_t SUBSCRIBE_ID8 = 8;

    static inline std::string callbackPackageName_;
    static inline const char *packageName_ = "TestPackage";
    static inline const char *packageName1_ = "TestPackage1";
    static inline const char *largePackageName_ = "aaaaaaaaabbbbbbbbccccccccddddddddaaaaaaaaabbbbbbbbccccccccdddddddde";
    static inline ConstraintMock *globalConstraintMock_ = nullptr;
};

/*
 * @tc.name: DiscManagerInit001
 * @tc.desc: discovery manager init failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscManagerInit001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscManagerInit001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    EXPECT_CALL(bleMock, DiscBleInit).WillRepeatedly(Return(nullptr));
    CoapMock coapMock;
    coapMock.SetupStub();
    EXPECT_CALL(coapMock, DiscCoapInit).WillRepeatedly(Return(nullptr));
    UsbMock usbMock;
    usbMock.SetupStub();
    EXPECT_CALL(usbMock, DiscUsbDispatcherInit).WillRepeatedly(Return(nullptr));
    NfcMock nfcMock;
    nfcMock.SetupStub();
    EXPECT_CALL(nfcMock, DiscNfcDispatcherInit).WillRepeatedly(Return(nullptr));

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscManagerInit001 end ----");
}

/*
 * @tc.name: DiscManagerInit002
 * @tc.desc: discovery manager init success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscManagerInit002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscManagerInit002 begin ----");
    DiscMgrInitFuncMock();
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscManagerInit002 end ----");
}

/*
 * @tc.name: DiscSetDiscoverCallback001
 * @tc.desc: set discovery callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSetDiscoverCallback001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallback001 begin ----");
    DiscMgrInitFuncMock();
    EXPECT_EQ(DiscSetDiscoverCallback(static_cast<DiscModule>(0), &innerCallback_), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscSetDiscoverCallback(static_cast<DiscModule>(MODULE_MAX + 1), &innerCallback_), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, nullptr), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallback001 end ----");
}

/*
 * @tc.name: DiscPublish001
 * @tc.desc: invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublish001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublish001 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = 0;
    EXPECT_EQ(DiscPublish(static_cast<DiscModule>(0), &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscPublish(static_cast<DiscModule>(MODULE_MAX + 1), &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscPublish(MODULE_LNN, nullptr), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_PASSIVE;
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = USB;
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.medium = BLE;
    info.freq = FREQ_BUTT;
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.freq = LOW;
    info.capabilityData = nullptr;
    info.dataLen = 10;
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = "test";
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscPublish001 end ----");
}

/*
 * @tc.name: DiscPublish002
 * @tc.desc: inner active publish
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublish002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublish002 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = 0;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.publishId = PUBLISH_ID1;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_OK);
    }

    info.publishId = PUBLISH_ID2;
    info.medium = COAP;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.publishId = PUBLISH_ID3;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublish002 end ----");
}

/*
 * @tc.name: DiscStartScan001
 * @tc.desc: invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartScan001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartScan001 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = 0;
    EXPECT_EQ(DiscStartScan(static_cast<DiscModule>(0), &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartScan(static_cast<DiscModule>(MODULE_MAX + 1), &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartScan(MODULE_LNN, nullptr, 0), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_ACTIVE;
    EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = USB;
    EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.medium = BLE;
    info.freq = FREQ_BUTT;
    EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.freq = LOW;
    info.capabilityData = nullptr;
    info.dataLen = 10;
    EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = "test";
    EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscStartScan001 end ----");
}

/*
 * @tc.name: DiscStartScan002
 * @tc.desc: inner passive publish
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartScan002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartScan002 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = 0;
    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    info.publishId = PUBLISH_ID4;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, StartScan).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.publishId = PUBLISH_ID5;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);
    }

    info.publishId = PUBLISH_ID6;
    info.medium = COAP;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartScan).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.publishId = PUBLISH_ID7;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartScan002 end ----");
}

/*
 * @tc.name: DiscUnpublish001
 * @tc.desc: cancel publish
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscUnpublish001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscUnpublish001 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = 0;
    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    EXPECT_EQ(DiscUnpublish(static_cast<DiscModule>(0), 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscUnpublish(static_cast<DiscModule>(MODULE_MAX + 1), 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscUnpublish(MODULE_LNN, -1, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);

    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        // excute publish before unpublish, to keep g_publishInfoList not NULL
        info.publishId = PUBLISH_ID1;
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);
        info.publishId = PUBLISH_ID5;
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);
        EXPECT_CALL(bleMock, Unpublish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_CALL(bleMock, StopScan).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));

        EXPECT_EQ(DiscUnpublish(MODULE_LNN, PUBLISH_ID1, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
        EXPECT_EQ(DiscUnpublish(MODULE_LNN, PUBLISH_ID5, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        info.publishId = PUBLISH_ID3;
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);
        info.publishId = PUBLISH_ID7;
        EXPECT_EQ(DiscStartScan(MODULE_LNN, &info, 0), SOFTBUS_OK);

        EXPECT_EQ(DiscUnpublish(MODULE_LNN, PUBLISH_ID3, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscUnpublish(MODULE_LNN, PUBLISH_ID7, 0), SOFTBUS_OK);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscUnpublish001 end ----");
}

/*
 * @tc.name: DiscStartAdvertise001
 * @tc.desc: inner active subscribe
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartAdvertise001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartAdvertise001 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = 0;
    EXPECT_EQ(DiscStartAdvertise(static_cast<DiscModule>(0), &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartAdvertise(static_cast<DiscModule>(MODULE_MAX + 1), &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, nullptr, 0), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_PASSIVE;
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = USB;
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.medium = BLE;
    info.freq = FREQ_BUTT;
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.freq = LOW;
    info.capabilityData = nullptr;
    info.dataLen = 10;
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = "test";
    EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscStartAdvertise001 end ----");
}

/*
 * @tc.name: DiscStartAdvertise002
 * @tc.desc: inner active subscribe
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartAdvertise002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartAdvertise002 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = 0;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.subscribeId = SUBSCRIBE_ID1;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
    }

    info.subscribeId = SUBSCRIBE_ID2;
    info.medium = COAP;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.subscribeId = SUBSCRIBE_ID3;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartAdvertise002 end ----");
}

/*
 * @tc.name: DiscSubscribe001
 * @tc.desc: invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSubscribe001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSubscribe001 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = 0;
    EXPECT_EQ(DiscSubscribe(static_cast<DiscModule>(0), &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscSubscribe(static_cast<DiscModule>(MODULE_MAX + 1), &info), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, nullptr), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_ACTIVE;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = COAP1;
    EXPECT_NE(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.medium = BLE;
    info.freq = FREQ_BUTT;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.freq = LOW;
    info.capabilityData = nullptr;
    info.dataLen = 10;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = "test";
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscSubscribe001 end ----");
}

/*
 * @tc.name: DiscSubscribe002
 * @tc.desc: inner passive subscribe
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSubscribe002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSubscribe002 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = 0;
    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    info.subscribeId = SUBSCRIBE_ID4;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, Subscribe).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.subscribeId = SUBSCRIBE_ID5;
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
    }

    info.subscribeId = SUBSCRIBE_ID6;
    info.medium = COAP;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, Subscribe).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    info.subscribeId = SUBSCRIBE_ID7;
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscSubscribe002 end ----");
}

/*
 * @tc.name: DiscStopAdvertise001
 * @tc.desc: stop advertise
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStopAdvertise001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStopAdvertise001 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = 0;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = MEDIUM_BUTT;
    info.freq = LOW;
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    info.capability = "osdCapability";

    EXPECT_EQ(DiscStopAdvertise(static_cast<DiscModule>(0), 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStopAdvertise(static_cast<DiscModule>(MODULE_MAX + 1), 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, -1, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);

    {
        BleMock bleMock;
        bleMock.SetupStub();
        // excute advertise before stopadvertise, to keep g_discoveryInfoList not NULL
        info.medium = BLE;
        info.subscribeId = SUBSCRIBE_ID1;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
        info.subscribeId = SUBSCRIBE_ID5;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);

        EXPECT_CALL(bleMock, StopAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_CALL(bleMock, Unsubscribe).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));

        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID1, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID5, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        info.medium = COAP;
        info.subscribeId = SUBSCRIBE_ID3;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
        info.subscribeId = SUBSCRIBE_ID7;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);

        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID3, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID7, 0), SOFTBUS_OK);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStopAdvertise001 end ----");
}

/*
 * @tc.name: DiscPublishService001
 * @tc.desc: active publish
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishService001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishService001 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.medium = BLE;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.freq = LOW;
    info.capability = "test";
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;

    EXPECT_EQ(DiscPublishService(nullptr, &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscPublishService(packageName_, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscPublishService(largePackageName_, &info, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    info.publishId = PUBLISH_ID8;
    info.capability = "osdCapability";
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_DUPLICATE_PARAM);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishService001 end ----");
}

/*
 * @tc.name: DiscUnPublishService001
 * @tc.desc: cancel publish
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscUnPublishService001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscUnPublishService001 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info;
    info.publishId = PUBLISH_ID8;
    info.medium = BLE;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.freq = LOW;
    info.capability = "osdCapability";
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;

    EXPECT_EQ(DiscUnPublishService(nullptr, 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscUnPublishService(largePackageName_, 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscUnPublishService(packageName_, -1, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        EXPECT_CALL(bleMock, Unpublish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscUnPublishService(packageName_, PUBLISH_ID8, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscUnPublishService(packageName_, PUBLISH_ID8, 0), SOFTBUS_OK);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscUnPublishService001 end ----");
}

/*
 * @tc.name: DiscStartDiscovery001
 * @tc.desc: start active discovery
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartDiscovery001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishService001 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.medium = BLE;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.freq = LOW;
    info.capability = "test";
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;

    EXPECT_EQ(DiscStartDiscovery(nullptr, &info, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartDiscovery(largePackageName_, &info, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartDiscovery(packageName_, nullptr, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartDiscovery(packageName_, &info, nullptr, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);

    info.subscribeId = SUBSCRIBE_ID8;
    info.capability = "osdCapability";
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0),
        SOFTBUS_DISCOVER_MANAGER_DUPLICATE_PARAM);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartDiscovery001 end ----");
}

/*
 * @tc.name: DiscStopDiscovery001
 * @tc.desc: stop discovery
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStopDiscovery001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStopDiscovery001 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info;
    info.subscribeId = SUBSCRIBE_ID8;
    info.medium = BLE;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.freq = LOW;
    info.capability = "osdCapability";
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;

    EXPECT_EQ(DiscStopDiscovery(nullptr, 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStopDiscovery(largePackageName_, 0, 0), SOFTBUS_INVALID_PARAM);
    EXPECT_EQ(DiscStopDiscovery(packageName_, -1, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_CALL(bleMock, StopAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_EQ(DiscStopDiscovery(packageName_, SUBSCRIBE_ID8, 0), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
        EXPECT_EQ(DiscStopDiscovery(packageName_, SUBSCRIBE_ID8, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);
    }

    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStopDiscovery(packageName_, PUBLISH_ID8, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStopDiscovery(packageName_, PUBLISH_ID8, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);
    }

    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStopDiscovery001 end ----");
}

/*
 * @tc.name: DiscConcurrentRequests001
 * @tc.desc: test with concurrent requests
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConcurrentRequests001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConcurrentRequests001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();

    struct sigaction sa = {};
    sa.sa_flags = SA_SIGINFO;
    sa.sa_sigaction = SignalHandler;
    sigemptyset(&sa.sa_mask);
    ASSERT_NE(sigaction(SIGSEGV, &sa, nullptr), -1);

    SubscribeInfo subscribeInfo = {
        .subscribeId = 1,
        .mode = DISCOVER_MODE_PASSIVE,
        .medium = BLE,
        .freq = LOW,
        .capability = "osdCapability",
    };
    PublishInfo publishInfo = {
        .publishId = 1,
        .mode = DISCOVER_MODE_PASSIVE,
        .medium = BLE,
        .freq = LOW,
        .capability = "osdCapability",
    };

    uint32_t loopCount = 100;
    uint32_t waitSeconds = 10;
    g_segmentFaultCount = 0;
    for (uint32_t i = 0; i < loopCount; ++i) {
        std::thread(DiscStartDiscovery, packageName_, &subscribeInfo, &serverCallback_, 0).detach();
        std::thread(DiscStopDiscovery, packageName_, subscribeInfo.subscribeId, 0).detach();
        std::thread(DiscPublishService, packageName_, &publishInfo, 0).detach();
        std::thread(DiscUnPublishService, packageName_, publishInfo.publishId, 0).detach();

        std::thread(DiscStartAdvertise, MODULE_LNN, &subscribeInfo, 0).detach();
        std::thread(DiscStopAdvertise, MODULE_LNN, subscribeInfo.subscribeId, 0).detach();
        std::thread(DiscStartScan, MODULE_LNN, &publishInfo, 0).detach();
        std::thread(DiscUnpublish, MODULE_LNN, publishInfo.publishId, 0).detach();
    }

    std::this_thread::sleep_for(std::chrono::seconds(waitSeconds));
    EXPECT_EQ(g_segmentFaultCount, 0);
    DISC_LOGI(DISC_TEST, "DiscConcurrentRequests001 end ----");
}

/*
 * @tc.name: DiscMgrDeathCallback001
 * @tc.desc: client death handler
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscMgrDeathCallback001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallback001 begin ----");
    DiscMgrInitFuncMock();
    {
        SubscribeInfo info;
        info.subscribeId = SUBSCRIBE_ID8;
        info.medium = BLE;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStartDiscovery(packageName1_, &info, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
        DiscMgrDeathCallback(packageName1_, 0);

        DeviceInfo deviceInfo;
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << OSD_CAPABILITY_BITMAP;
        BleMock::InjectDeviceFoundEvent(&deviceInfo);
        EXPECT_EQ(callbackPackageName_, packageName_);
        EXPECT_EQ(deviceInfo_.capabilityBitmapNum, deviceInfo.capabilityBitmapNum);
        EXPECT_EQ(innerDeviceInfo_.capabilityBitmapNum, deviceInfo.capabilityBitmapNum);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallback001 end ----");
}

/*
 * @tc.name: DiscManagerDeinit001
 * @tc.desc: discovery manager init success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscManagerDeinit001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscManagerDeinit001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    CoapMock coapMock;
    coapMock.SetupStub();
    UsbMock usbMock;
    usbMock.SetupStub();
    NfcMock nfcMock;
    nfcMock.SetupStub();

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscManagerDeinit001 end ----");
}

/*
 * @tc.name: ModifyCapabilityCallTimes001
 * @tc.desc: test ModifyCapabilityCallTimes add and subtract
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, ModifyCapabilityCallTimes001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "ModifyCapabilityCallTimes001 begin ----");
    DiscMgrInitFuncMock();
    {
        PublishInfo info;
        info.publishId = PUBLISH_ID1;
        info.medium = COAP;
        info.mode = DISCOVER_MODE_PASSIVE;
        info.freq = LOW;
        info.capability = "nfc_share";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartScan).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_CALL(coapMock, StopScan).WillRepeatedly(Return(SOFTBUS_OK));

        // First publish should succeed
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        // Unpublish
        EXPECT_EQ(DiscUnPublishService(packageName_, PUBLISH_ID1, 0), SOFTBUS_OK);
        // Second publish should succeed again
        info.publishId = PUBLISH_ID2;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscUnPublishService(packageName_, PUBLISH_ID2, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "ModifyCapabilityCallTimes001 end ----");
}

/*
 * @tc.name: CheckRequestValid001
 * @tc.desc: test CheckRequestValid with capability having maxTimes limit (32)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, CheckRequestValid001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "CheckRequestValid001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartScan).WillRepeatedly(Return(SOFTBUS_OK));

        // Test with osd capability (maxTimes = 32)
        // First 32 publishes should succeed
        for (int i = 0; i < 32; i++) {
            PublishInfo info;
            info.publishId = PUBLISH_ID1 + i;
            info.medium = COAP;
            info.mode = DISCOVER_MODE_PASSIVE;
            info.freq = LOW;
            info.capability = "osdCapability";
            info.capabilityData = (uint8_t *)"test";
            info.dataLen = 4;
            EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        }
        // 33rd publish with same capability should fail due to maxTimes limit
        PublishInfo info;
        info.publishId = PUBLISH_ID1 + 32;
        info.medium = COAP;
        info.mode = DISCOVER_MODE_PASSIVE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_CALLTIMES_MAX_ERR);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "CheckRequestValid001 end ----");
}

/*
 * @tc.name: CheckRequestValid002
 * @tc.desc: test CheckRequestValid duplicate id check
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, CheckRequestValid002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "CheckRequestValid002 begin ----");
    DiscMgrInitFuncMock();
    {
        PublishInfo info;
        info.publishId = PUBLISH_ID1;
        info.medium = COAP;
        info.mode = DISCOVER_MODE_PASSIVE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartScan).WillRepeatedly(Return(SOFTBUS_OK));

        // First publish should succeed
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        // Second publish with same ID should fail
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_DUPLICATE_PARAM);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "CheckRequestValid002 end ----");
}

/*
 * @tc.name: CheckRequestValid003
 * @tc.desc: test CheckRequestValid with unlimited capability
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, CheckRequestValid003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "CheckRequestValid003 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, StartScan).WillRepeatedly(Return(SOFTBUS_OK));

        // Test with hicall capability (NO_LIMITED_TIMES)
        for (int i = 0; i < 5; i++) {
            PublishInfo info;
            info.publishId = PUBLISH_ID1 + i;
            info.medium = COAP;
            info.mode = DISCOVER_MODE_PASSIVE;
            info.freq = LOW;
            info.capability = "hicall";
            info.capabilityData = (uint8_t *)"test";
            info.dataLen = 4;

            EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        }
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "CheckRequestValid003 end ----");
}
/*
 * @tc.name: DiscConstraintEventInit001
 * @tc.desc: test DiscConstraintEventInit success
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventInit001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit001 begin ----");
    ConstraintMock constraintMock;
    constraintMock.SetupStub();
    EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit001 end ----");
}

/*
 * @tc.name: DiscConstraintEventInit002
 * @tc.desc: test DiscConstraintEventInit failed when register returns error
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventInit002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit002 begin ----");
    ConstraintMock constraintMock;
    EXPECT_CALL(constraintMock, LnnRegisterEventHandler(testing::_, testing::_))
        .WillRepeatedly(Return(SOFTBUS_NOT_IMPLEMENT));
    EXPECT_NE(DiscConstraintEventInit(), SOFTBUS_OK);
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit002 end ----");
}

/*
 * @tc.name: DiscConstraintEventDeInit001
 * @tc.desc: test DiscConstraintEventDeInit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventDeInit001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventDeInit001 begin ----");
    ConstraintMock constraintMock;
    constraintMock.SetupStub();
    EXPECT_NO_FATAL_FAILURE(DiscConstraintEventDeInit());
    DISC_LOGI(DISC_TEST, "DiscConstraintEventDeInit001 end ----");
}

/*
 * @tc.name: DiscIsOsAccountConstraint001
 * @tc.desc: test DiscIsOsAccountConstraint returns false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscIsOsAccountConstraint001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscIsOsAccountConstraint001 begin ----");
    ConstraintMock constraintMock;
    EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(false));
    EXPECT_FALSE(DiscIsOsAccountConstraint());
    DISC_LOGI(DISC_TEST, "DiscIsOsAccountConstraint001 end ----");
}

/*
 * @tc.name: DiscIsOsAccountConstraint002
 * @tc.desc: test DiscIsOsAccountConstraint returns true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscIsOsAccountConstraint002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscIsOsAccountConstraint002 begin ----");
    ConstraintMock constraintMock;
    EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(true));
    EXPECT_TRUE(DiscIsOsAccountConstraint());
    DISC_LOGI(DISC_TEST, "DiscIsOsAccountConstraint002 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler001
 * @tc.desc: test ConstraintEventChangeHandler with null info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler001 begin ----");
    ConstraintMock constraintMock;
    constraintMock.SetupStub();
    EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(false));
    // trigger with null - handler should handle gracefully
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler001 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler002
 * @tc.desc: test ConstraintEventChangeHandler ignores non CONSTRAINT_ENABLE event
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler002 begin ----");
    ConstraintMock constraintMock;
    constraintMock.SetupStub();
    EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);
    // no BLE mock setup, so if handler were to invoke stop/restart it would crash
    // trigger constraint event false -> false (no state change, should be no-op)
    EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(false));
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler002 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler003
 * @tc.desc: test constraint state changes from false to true (enable constraint)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler003 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        constraintMock.SetupStub();

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        // publish and start discovery first
        PublishInfo pubInfo;
        pubInfo.publishId = PUBLISH_ID1;
        pubInfo.medium = BLE;
        pubInfo.mode = DISCOVER_MODE_ACTIVE;
        pubInfo.freq = LOW;
        pubInfo.capability = "osdCapability";
        pubInfo.capabilityData = (uint8_t *)"test";
        pubInfo.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &pubInfo, 0), SOFTBUS_OK);

        SubscribeInfo subInfo;
        subInfo.subscribeId = SUBSCRIBE_ID1;
        subInfo.medium = BLE;
        subInfo.mode = DISCOVER_MODE_ACTIVE;
        subInfo.freq = LOW;
        subInfo.capability = "osdCapability";
        subInfo.capabilityData = (uint8_t *)"test";
        subInfo.dataLen = 4;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &subInfo, &serverCallback_, 0), SOFTBUS_OK);

        // init constraint event to register handler
        EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);

        // trigger constraint enable: false -> true should stop all publish/discovery
        EXPECT_CALL(bleMock, Unpublish).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_CALL(bleMock, StopAdvertise).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(true));
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler003 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler004
 * @tc.desc: test constraint state changes from true to false (disable constraint)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler004, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler004 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        constraintMock.SetupStub();

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        // publish first
        PublishInfo pubInfo;
        pubInfo.publishId = PUBLISH_ID1;
        pubInfo.medium = BLE;
        pubInfo.mode = DISCOVER_MODE_ACTIVE;
        pubInfo.freq = LOW;
        pubInfo.capability = "osdCapability";
        pubInfo.capabilityData = (uint8_t *)"test";
        pubInfo.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &pubInfo, 0), SOFTBUS_OK);

        SubscribeInfo subInfo;
        subInfo.subscribeId = SUBSCRIBE_ID1;
        subInfo.medium = BLE;
        subInfo.mode = DISCOVER_MODE_ACTIVE;
        subInfo.freq = LOW;
        subInfo.capability = "osdCapability";
        subInfo.capabilityData = (uint8_t *)"test";
        subInfo.dataLen = 4;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &subInfo, &serverCallback_, 0), SOFTBUS_OK);

        EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);

        // first enable constraint (false -> true)
        EXPECT_CALL(bleMock, Unpublish).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_CALL(bleMock, StopAdvertise).WillRepeatedly(Return(SOFTBUS_OK));
        ConstraintMock::TriggerConstraintEvent(true);

        // then disable constraint (true -> false) should restart
        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_CALL(bleMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_OK));
        EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(false));
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler004 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler005
 * @tc.desc: test same constraint state does not trigger action
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler005, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler005 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        constraintMock.SetupStub();

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);

        // trigger same state twice: false -> false, no BLE calls expected
        ConstraintMock::TriggerConstraintEvent(false);
        ConstraintMock::TriggerConstraintEvent(false);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler005 end ----");
}

/*
 * @tc.name: DiscPublishConstraint001
 * @tc.desc: test InnerPublishService under constraint mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishConstraint001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishConstraint001 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(true));

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        PublishInfo info;
        info.publishId = PUBLISH_ID1;
        info.medium = BLE;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        // Under constraint, Publish should succeed but not call BLE publish
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishConstraint001 end ----");
}

/*
 * @tc.name: DiscStartDiscoveryConstraint001
 * @tc.desc: test InnerStartDiscovery under constraint mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartDiscoveryConstraint001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryConstraint001 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(true));

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info;
        info.subscribeId = SUBSCRIBE_ID1;
        info.medium = BLE;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryConstraint001 end ----");
}

/*
 * @tc.name: DiscOnDeviceFoundConstraint001
 * @tc.desc: test DiscOnDeviceFound under constraint mode discards device
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscOnDeviceFoundConstraint001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundConstraint001 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(true));

        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info;
        info.subscribeId = SUBSCRIBE_ID1;
        info.medium = BLE;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_OK);

        DeviceInfo deviceInfo;
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << OSD_CAPABILITY_BITMAP;

        // Under constraint, device found event should be discarded
        // callbackPackageName_ should NOT be updated
        callbackPackageName_ = "";
        BleMock::InjectDeviceFoundEvent(&deviceInfo);
        EXPECT_NE(callbackPackageName_, packageName_);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundConstraint001 end ----");
}

/*
 * @tc.name: DiscManagerInit003
 * @tc.desc: init twice and deinit when not inited
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscManagerInit003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscManagerInit003 begin ----");
    DiscMgrInitFuncMock();
    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    DiscMgrDeInitFuncMock();
    EXPECT_NO_FATAL_FAILURE(DiscMgrDeinit());
    DISC_LOGI(DISC_TEST, "DiscManagerInit003 end ----");
}

/*
 * @tc.name: DiscPublishInterfaceNull001
 * @tc.desc: publish/subscribe fail when medium interface is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishInterfaceNull001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishInterfaceNull001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    EXPECT_CALL(bleMock, DiscBleInit).WillRepeatedly(Return(nullptr));
    CoapMock coapMock;
    coapMock.SetupStub();
    EXPECT_CALL(coapMock, DiscCoapInit).WillRepeatedly(Return(nullptr));
    UsbMock usbMock;
    usbMock.SetupStub();
    EXPECT_CALL(usbMock, DiscUsbDispatcherInit).WillRepeatedly(Return(nullptr));
    NfcMock nfcMock;
    nfcMock.SetupStub();
    EXPECT_CALL(nfcMock, DiscNfcDispatcherInit).WillRepeatedly(Return(nullptr));
    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);

    PublishInfo info = {};
    info.publishId = 1;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capability = "hicall";
    info.capabilityData = nullptr;
    info.dataLen = 0;
    EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);

    SubscribeInfo subInfo = {};
    subInfo.subscribeId = 1;
    subInfo.mode = DISCOVER_MODE_PASSIVE;
    subInfo.medium = BLE;
    subInfo.freq = LOW;
    subInfo.capability = "hicall";
    subInfo.capabilityData = nullptr;
    subInfo.dataLen = 0;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &subInfo), SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscPublishInterfaceNull001 end ----");
}

/*
 * @tc.name: DiscPublishParam002
 * @tc.desc: publish with invalid capabilityData combos
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishParam002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishParam002 begin ----");
    DiscMgrInitFuncMock();
    PublishInfo info = {};
    info.publishId = 1;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capability = "hicall";

    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 0;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

    static uint8_t notCString[] = "testtest";
    info.capabilityData = notCString;
    info.dataLen = 4;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

    static uint8_t lenMismatch[] = { 'a', '\0', '\0' };
    info.capabilityData = lenMismatch;
    info.dataLen = 2;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

    info.capabilityData = (uint8_t *)"test";
    info.dataLen = MAX_CAPABILITYDATA_LEN + 1;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = nullptr;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishParam002 end ----");
}

/*
 * @tc.name: DiscSubscribeParam002
 * @tc.desc: subscribe with invalid capabilityData combos
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSubscribeParam002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSubscribeParam002 begin ----");
    DiscMgrInitFuncMock();
    SubscribeInfo info = {};
    info.subscribeId = 1;
    info.mode = DISCOVER_MODE_PASSIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capability = "hicall";

    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 0;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    static uint8_t notCString[] = "testtest";
    info.capabilityData = notCString;
    info.dataLen = 4;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    static uint8_t lenMismatch[] = { 'a', '\0', '\0' };
    info.capabilityData = lenMismatch;
    info.dataLen = 2;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.capabilityData = (uint8_t *)"test";
    info.dataLen = MAX_CAPABILITYDATA_LEN + 1;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_INVALID_PARAM);

    info.capabilityData = nullptr;
    info.dataLen = 0;
    info.capability = nullptr;
    EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscSubscribeParam002 end ----");
}

/*
 * @tc.name: DiscUsbNfcMedium001
 * @tc.desc: subscribe via USB medium and publish via NFC medium
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscUsbNfcMedium001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscUsbNfcMedium001 begin ----");
    DiscMgrInitFuncMock();
    {
        UsbMock usbMock;
        usbMock.SetupStub();
        SubscribeInfo info = {};
        info.subscribeId = 20;
        info.mode = DISCOVER_MODE_PASSIVE;
        info.medium = USB;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, 20, 0), SOFTBUS_OK);

        EXPECT_CALL(usbMock, Subscribe).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        info.subscribeId = 21;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }
    {
        NfcMock nfcMock;
        nfcMock.SetupStub();
        PublishInfo info = {};
        info.publishId = 22;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = NFC;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_OK);
        EXPECT_EQ(DiscUnpublish(MODULE_LNN, 22, 0), SOFTBUS_OK);

        EXPECT_CALL(nfcMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        info.publishId = 23;
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_TEST_CASE_ERRCODE);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscUsbNfcMedium001 end ----");
}

/*
 * @tc.name: DiscAutoMediumBothFail001
 * @tc.desc: AUTO medium publish fails on both coap and ble
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscAutoMediumBothFail001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscAutoMediumBothFail001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        PublishInfo info = {};
        info.publishId = 30;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = AUTO;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscPublish(MODULE_LNN, &info), SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscAutoMediumBothFail001 end ----");
}

/*
 * @tc.name: DiscStopPidMismatch001
 * @tc.desc: stop publish/discovery with a different calling pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStopPidMismatch001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStopPidMismatch001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        SubscribeInfo info = {};
        info.subscribeId = 40;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 100), SOFTBUS_OK);
        EXPECT_EQ(DiscStopDiscovery(packageName_, 40, 200), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);
        EXPECT_EQ(DiscStopDiscovery(packageName_, 40, 100), SOFTBUS_OK);
    }
    {
        BleMock bleMock;
        bleMock.SetupStub();
        PublishInfo info = {};
        info.publishId = 41;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 100), SOFTBUS_OK);
        EXPECT_EQ(DiscUnPublishService(packageName_, 41, 200), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);
        EXPECT_EQ(DiscUnPublishService(packageName_, 41, 100), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStopPidMismatch001 end ----");
}

/*
 * @tc.name: DiscMgrDeathCallback002
 * @tc.desc: death callback with invalid params and pid filters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscMgrDeathCallback002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallback002 begin ----");
    DiscMgrDeathCallback(nullptr, 0);
    DiscMgrDeathCallback("MODULE_LNN", 0);
    DiscMgrDeathCallback(packageName_, 0);
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        SubscribeInfo info = {};
        info.subscribeId = 50;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 100), SOFTBUS_OK);
        EXPECT_EQ(DiscStartDiscovery(packageName1_, &info, &serverCallback_, 100), SOFTBUS_OK);
        DiscMgrDeathCallback(packageName_, getpid());
        DiscMgrDeathCallback(packageName_, 100);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallback002 end ----");
}

/*
 * @tc.name: DiscLinkStatusChanged001
 * @tc.desc: link status changed on different mediums
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscLinkStatusChanged001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscLinkStatusChanged001 begin ----");
    DiscMgrInitFuncMock();
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(coapMock, LinkStatusChanged).WillRepeatedly(Return());
        DiscLinkStatusChanged(LINK_STATUS_UP, COAP, 0);
        DiscLinkStatusChanged(LINK_STATUS_UP, BLE, 0);
    }
    DiscMgrDeInitFuncMock();
    DiscLinkStatusChanged(LINK_STATUS_UP, COAP, 0);
    DISC_LOGI(DISC_TEST, "DiscLinkStatusChanged001 end ----");
}

/*
 * @tc.name: DiscPublishDumpOverflow001
 * @tc.desc: dump info list overflow when ids exceed dump buffer
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishDumpOverflow001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishDumpOverflow001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        PublishInfo info = {};
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        for (int i = 0; i < 90; i++) {
            info.publishId = 200 + i;
            EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_OK);
        }
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishDumpOverflow001 end ----");
}

/*
 * @tc.name: DiscDdmpCapability001
 * @tc.desc: ddmp capability updates start discovery time on repeated reports
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscDdmpCapability001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscDdmpCapability001 begin ----");
    DiscMgrInitFuncMock();
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
        SubscribeInfo info = {};
        info.mode = DISCOVER_MODE_PASSIVE;
        info.medium = COAP;
        info.freq = LOW;
        info.capability = "ddmpCapability";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        info.subscribeId = 60;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
        info.subscribeId = 61;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);

        DeviceInfo deviceInfo = {};
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << DDMP_CAPABILITY_BITMAP;
        BleMock::InjectDeviceFoundEvent(&deviceInfo);

        info.subscribeId = 62;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscDdmpCapability001 end ----");
}

/*
 * @tc.name: DiscDeviceFoundAddrTypes001
 * @tc.desc: device found event with all address types and invalid addrNum
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscDeviceFoundAddrTypes001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscDeviceFoundAddrTypes001 begin ----");
    DiscMgrInitFuncMock();
    {
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
        SubscribeInfo info = {};
        info.subscribeId = 70;
        info.mode = DISCOVER_MODE_PASSIVE;
        info.medium = COAP;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);

        DeviceInfo devInfo = {};
        devInfo.capabilityBitmapNum = 1;
        devInfo.capabilityBitmap[0] = 1 << HICALL_CAPABILITY_BITMAP;
        devInfo.addrNum = 5;
        devInfo.addr[0].type = CONNECTION_ADDR_BR;
        devInfo.addr[1].type = CONNECTION_ADDR_BLE;
        devInfo.addr[2].type = CONNECTION_ADDR_WLAN;
        devInfo.addr[3].type = CONNECTION_ADDR_ETH;
        devInfo.addr[4].type = CONNECTION_ADDR_USB;
        BleMock::InjectDeviceFoundEvent(&devInfo);

        info.subscribeId = 71;
        EXPECT_EQ(DiscSubscribe(MODULE_LNN, &info), SOFTBUS_OK);
        DeviceInfo devInfo2 = {};
        devInfo2.capabilityBitmapNum = 1;
        devInfo2.capabilityBitmap[0] = 1 << HICALL_CAPABILITY_BITMAP;
        devInfo2.addrNum = CONNECTION_ADDR_MAX + 1;
        BleMock::InjectDeviceFoundEvent(&devInfo2);

        BleMock::InjectDeviceFoundEvent(nullptr, nullptr);
        BleMock::InjectDeviceFoundEvent(&devInfo2, nullptr);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscDeviceFoundAddrTypes001 end ----");
}

/*
 * @tc.name: DiscSetDiscoverCallback002
 * @tc.desc: inner subscribe on item with existing inner callback keeps old callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSetDiscoverCallback002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallback002 begin ----");
    DiscMgrInitFuncMock();
    EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
    {
        BleMock bleMock;
        bleMock.SetupStub();
        SubscribeInfo info = {};
        info.subscribeId = 95;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "hicall";
        info.capabilityData = nullptr;
        info.dataLen = 0;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallback002 end ----");
}

/*
 * @tc.name: DiscConstraintEventInit003
 * @tc.desc: constraint event init fails on multi screen handler register
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventInit003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit003 begin ----");
    ConstraintMock constraintMock;
    EXPECT_CALL(constraintMock, LnnRegisterEventHandler(testing::_, testing::_))
        .WillOnce(Return(SOFTBUS_OK))
        .WillOnce(Return(SOFTBUS_NOT_IMPLEMENT));
    EXPECT_CALL(constraintMock, LnnUnregisterEventHandler(testing::_, testing::_))
        .WillRepeatedly([](LnnEventType event, LnnEventHandler handler) { (void)event; (void)handler; });
    EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_NOT_IMPLEMENT);
    DISC_LOGI(DISC_TEST, "DiscConstraintEventInit003 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler006
 * @tc.desc: constraint event handler with null info and wrong event type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler006, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler006 begin ----");
    ConstraintMock constraintMock;
    constraintMock.SetupStub();
    EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);
    EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEventWithInfo(nullptr));
    LnnConstraintChangeEvent wrongEvent = {};
    wrongEvent.basic.event = static_cast<LnnEventType>(LNN_EVENT_CONSTRAINT_ENABLE + 100);
    wrongEvent.isConstraint = true;
    EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEventWithInfo(&wrongEvent.basic));
    DiscConstraintEventDeInit();
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler006 end ----");
}

/*
 * @tc.name: DiscConstraintEventHandler007
 * @tc.desc: constraint stop and restart with interface failures
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscConstraintEventHandler007, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler007 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        constraintMock.SetupStub();
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        PublishInfo pubInfo = {};
        pubInfo.publishId = 80;
        pubInfo.mode = DISCOVER_MODE_ACTIVE;
        pubInfo.medium = BLE;
        pubInfo.freq = LOW;
        pubInfo.capability = "osdCapability";
        pubInfo.capabilityData = (uint8_t *)"test";
        pubInfo.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &pubInfo, 0), SOFTBUS_OK);

        SubscribeInfo subInfo = {};
        subInfo.subscribeId = 81;
        subInfo.mode = DISCOVER_MODE_ACTIVE;
        subInfo.medium = BLE;
        subInfo.freq = LOW;
        subInfo.capability = "osdCapability";
        subInfo.capabilityData = nullptr;
        subInfo.dataLen = 0;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &subInfo, &serverCallback_, 0), SOFTBUS_OK);

        EXPECT_EQ(DiscConstraintEventInit(), SOFTBUS_OK);
        EXPECT_CALL(bleMock, Unpublish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_CALL(bleMock, StopAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(true));

        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_CALL(bleMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_DISCOVER_TEST_CASE_ERRCODE));
        EXPECT_NO_FATAL_FAILURE(ConstraintMock::TriggerConstraintEvent(false));
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscConstraintEventHandler007 end ----");
}

/*
 * @tc.name: DiscStopConstraint001
 * @tc.desc: unpublish and stop discovery under constraint mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStopConstraint001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStopConstraint001 begin ----");
    DiscMgrInitFuncMock();
    {
        ConstraintMock constraintMock;
        EXPECT_CALL(constraintMock, LnnIsOsAccountConstraint()).WillRepeatedly(Return(true));
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        PublishInfo pubInfo = {};
        pubInfo.publishId = 90;
        pubInfo.mode = DISCOVER_MODE_ACTIVE;
        pubInfo.medium = BLE;
        pubInfo.freq = LOW;
        pubInfo.capability = "osdCapability";
        pubInfo.capabilityData = nullptr;
        pubInfo.dataLen = 0;
        EXPECT_EQ(DiscPublishService(packageName_, &pubInfo, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscUnPublishService(packageName_, 90, 0), SOFTBUS_OK);

        SubscribeInfo subInfo = {};
        subInfo.subscribeId = 91;
        subInfo.mode = DISCOVER_MODE_ACTIVE;
        subInfo.medium = BLE;
        subInfo.freq = LOW;
        subInfo.capability = "osdCapability";
        subInfo.capabilityData = nullptr;
        subInfo.dataLen = 0;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &subInfo, &serverCallback_, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscStopDiscovery(packageName_, 91, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStopConstraint001 end ----");
}

/*
 * @tc.name: DiscDeviceInfoChangedTest001
 * @tc.desc: test local device info changed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscDeviceInfoChangedTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscDeviceInfoChangedTest001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    CoapMock coapMock;
    coapMock.SetupStub();
    UsbMock usbMock;
    usbMock.SetupStub();
    NfcMock nfcMock;
    nfcMock.SetupStub();

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    EXPECT_CALL(bleMock, UpdateLocalDeviceInfo(TYPE_LOCAL_DEVICE_NAME)).Times(1);
    EXPECT_CALL(coapMock, UpdateLocalDeviceInfo(TYPE_LOCAL_DEVICE_NAME)).Times(1);
    DiscDeviceInfoChanged(TYPE_LOCAL_DEVICE_NAME);
    DiscMgrDeinit();
    DiscDeviceInfoChanged(TYPE_ACCOUNT);
    DISC_LOGI(DISC_TEST, "DiscDeviceInfoChangedTest001 end ----");
}

/*
 * @tc.name: DiscInnerDeviceFoundNoCbTest001
 * @tc.desc: test device found of inner module without callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscInnerDeviceFoundNoCbTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscInnerDeviceFoundNoCbTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID7;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);

        DeviceInfo deviceInfo = {};
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << OSD_CAPABILITY_BITMAP;
        deviceInfo.addrNum = 1;
        deviceInfo.addr[0].type = CONNECTION_ADDR_ETH;
        innerDeviceInfo_.capabilityBitmapNum = 0;
        BleMock::InjectDeviceFoundEvent(&deviceInfo);
        EXPECT_EQ(innerDeviceInfo_.capabilityBitmapNum, 0);

        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID7, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscInnerDeviceFoundNoCbTest001 end ----");
}

/*
 * @tc.name: DiscLinkStatusChangedTest001
 * @tc.desc: test link status changed with coap and other medium
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscLinkStatusChangedTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscLinkStatusChangedTest001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    CoapMock coapMock;
    coapMock.SetupStub();
    UsbMock usbMock;
    usbMock.SetupStub();
    NfcMock nfcMock;
    nfcMock.SetupStub();

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    EXPECT_CALL(coapMock, LinkStatusChanged(LINK_STATUS_UP, 0)).Times(1);
    DiscLinkStatusChanged(LINK_STATUS_UP, COAP, 0);
    EXPECT_CALL(bleMock, LinkStatusChanged(testing::_, testing::_)).Times(0);
    DiscLinkStatusChanged(LINK_STATUS_DOWN, BLE, 0);
    DiscMgrDeinit();
    DiscLinkStatusChanged(LINK_STATUS_DOWN, COAP, 0);
    DISC_LOGI(DISC_TEST, "DiscLinkStatusChangedTest001 end ----");
}

/*
 * @tc.name: DiscMgrDeathCallbackInvalidTest001
 * @tc.desc: test death callback with invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscMgrDeathCallbackInvalidTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallbackInvalidTest001 begin ----");
    DiscMgrDeathCallback(packageName_, 0);
    DiscMgrInitFuncMock();
    {
        DiscMgrDeathCallback(nullptr, 0);
        DiscMgrDeathCallback("MODULE_LNN", 0);
        DiscMgrDeathCallback(packageName_, static_cast<int32_t>(getpid()));
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscMgrDeathCallbackInvalidTest001 end ----");
}

/*
 * @tc.name: DiscMgrDoubleInitTest001
 * @tc.desc: test init and deinit twice
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscMgrDoubleInitTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscMgrDoubleInitTest001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    CoapMock coapMock;
    coapMock.SetupStub();
    UsbMock usbMock;
    usbMock.SetupStub();
    NfcMock nfcMock;
    nfcMock.SetupStub();

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    DiscMgrDeinit();
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscMgrDoubleInitTest001 end ----");
}

/*
 * @tc.name: DiscOnDeviceFoundAddrTest001
 * @tc.desc: test device found with br and ble address info
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscOnDeviceFoundAddrTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundAddrTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID5;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);

        DeviceInfo deviceInfo = {};
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << OSD_CAPABILITY_BITMAP;
        deviceInfo.addrNum = 2;
        deviceInfo.addr[0].type = CONNECTION_ADDR_BR;
        deviceInfo.addr[1].type = CONNECTION_ADDR_BLE;
        BleMock::InjectDeviceFoundEvent(&deviceInfo);
        EXPECT_EQ(innerDeviceInfo_.capabilityBitmapNum, deviceInfo.capabilityBitmapNum);

        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID5, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundAddrTest001 end ----");
}

/*
 * @tc.name: DiscOnDeviceFoundAddrTest002
 * @tc.desc: test device found with wlan address and unknown address type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscOnDeviceFoundAddrTest002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundAddrTest002 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID6;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscStartAdvertise(MODULE_LNN, &info, 0), SOFTBUS_OK);
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);

        DeviceInfo deviceInfo = {};
        deviceInfo.capabilityBitmapNum = 1;
        deviceInfo.capabilityBitmap[0] = 1 << OSD_CAPABILITY_BITMAP;
        deviceInfo.addrNum = 2;
        deviceInfo.addr[0].type = CONNECTION_ADDR_WLAN;
        deviceInfo.addr[1].type = CONNECTION_ADDR_SESSION;
        BleMock::InjectDeviceFoundEvent(&deviceInfo);
        EXPECT_EQ(innerDeviceInfo_.capabilityBitmapNum, deviceInfo.capabilityBitmapNum);

        EXPECT_EQ(DiscStopAdvertise(MODULE_LNN, SUBSCRIBE_ID6, 0), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscOnDeviceFoundAddrTest002 end ----");
}

/*
 * @tc.name: DiscPublishServiceAutoFailTest001
 * @tc.desc: test publish with AUTO medium, all medium publish failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishServiceAutoFailTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishServiceAutoFailTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(bleMock, Publish).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
        EXPECT_CALL(coapMock, Publish).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));

        PublishInfo info = {};
        info.publishId = PUBLISH_ID2;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = AUTO;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishServiceAutoFailTest001 end ----");
}

/*
 * @tc.name: DiscPublishServiceCheckInfoTest001
 * @tc.desc: test CheckPublishInfo with illegal capability data and null capability
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishServiceCheckInfoTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishServiceCheckInfoTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        PublishInfo info = {};
        info.publishId = PUBLISH_ID1;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";

        // capabilityData is not NULL, but dataLen is zero
        info.capabilityData = (uint8_t *)"capdata1";
        info.dataLen = 0;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

        // capabilityData is not a c-string, the byte at dataLen is not '\0'
        info.dataLen = 4;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

        // capabilityData length is not equal to dataLen
        char capData[8] = "abc";
        info.capabilityData = (uint8_t *)capData;
        info.dataLen = 5;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_INVALID_PARAM);

        // capability is NULL, info node can not be created
        info.capabilityData = nullptr;
        info.dataLen = 0;
        info.capability = nullptr;
        EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscPublishServiceCheckInfoTest001 end ----");
}

/*
 * @tc.name: DiscPublishServiceNullBleInterfaceTest001
 * @tc.desc: test publish when ble interface is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscPublishServiceNullBleInterfaceTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscPublishServiceNullBleInterfaceTest001 begin ----");
    BleMock bleMock;
    bleMock.SetupStub();
    EXPECT_CALL(bleMock, DiscBleInit(testing::NotNull())).WillRepeatedly(Return(nullptr));
    CoapMock coapMock;
    coapMock.SetupStub();
    UsbMock usbMock;
    usbMock.SetupStub();
    NfcMock nfcMock;
    nfcMock.SetupStub();

    EXPECT_EQ(DiscMgrInit(), SOFTBUS_OK);
    PublishInfo info = {};
    info.publishId = PUBLISH_ID3;
    info.mode = DISCOVER_MODE_ACTIVE;
    info.medium = BLE;
    info.freq = LOW;
    info.capability = "osdCapability";
    info.capabilityData = (uint8_t *)"test";
    info.dataLen = 4;
    EXPECT_EQ(DiscPublishService(packageName_, &info, 0), SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);
    DiscMgrDeinit();
    DISC_LOGI(DISC_TEST, "DiscPublishServiceNullBleInterfaceTest001 end ----");
}

/*
 * @tc.name: DiscSetDiscoverCallbackInnerCbTest001
 * @tc.desc: test set inner callback with empty callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscSetDiscoverCallbackInnerCbTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallbackInnerCbTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        DiscInnerCallback emptyCallback = { nullptr };
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &innerCallback_), SOFTBUS_OK);
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_LNN, &emptyCallback), SOFTBUS_OK);
        EXPECT_EQ(DiscSetDiscoverCallback(MODULE_CONN, &emptyCallback), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscSetDiscoverCallbackInnerCbTest001 end ----");
}

/*
 * @tc.name: DiscStartDiscoveryAutoFailTest001
 * @tc.desc: test discovery with AUTO medium, all medium discovery failed
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartDiscoveryAutoFailTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryAutoFailTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();
        EXPECT_CALL(bleMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));
        EXPECT_CALL(coapMock, StartAdvertise).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID2;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = AUTO;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0),
            SOFTBUS_DISCOVER_MANAGER_INNERFUNCTION_FAIL);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryAutoFailTest001 end ----");
}

/*
 * @tc.name: DiscStartDiscoveryCheckInfoTest001
 * @tc.desc: test CheckSubscribeInfo with illegal capability data and null capability
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStartDiscoveryCheckInfoTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryCheckInfoTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID3;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";

        // capabilityData is not NULL, but dataLen is zero
        info.capabilityData = (uint8_t *)"capdata1";
        info.dataLen = 0;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);

        // capabilityData is not a c-string, the byte at dataLen is not '\0'
        info.dataLen = 4;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);

        // capabilityData length is not equal to dataLen
        char capData[8] = "abc";
        info.capabilityData = (uint8_t *)capData;
        info.dataLen = 5;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0), SOFTBUS_INVALID_PARAM);

        // capability is NULL, info node can not be created
        info.capabilityData = nullptr;
        info.dataLen = 0;
        info.capability = nullptr;
        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 0),
            SOFTBUS_DISCOVER_MANAGER_INFO_NOT_CREATE);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStartDiscoveryCheckInfoTest001 end ----");
}

/*
 * @tc.name: DiscStopDiscoveryPidMismatchTest001
 * @tc.desc: test stop discovery with different pid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscManagerMockTest, DiscStopDiscoveryPidMismatchTest001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscStopDiscoveryPidMismatchTest001 begin ----");
    DiscMgrInitFuncMock();
    {
        BleMock bleMock;
        bleMock.SetupStub();
        CoapMock coapMock;
        coapMock.SetupStub();

        SubscribeInfo info = {};
        info.subscribeId = SUBSCRIBE_ID4;
        info.mode = DISCOVER_MODE_ACTIVE;
        info.medium = BLE;
        info.freq = LOW;
        info.capability = "osdCapability";
        info.capabilityData = (uint8_t *)"test";
        info.dataLen = 4;

        EXPECT_EQ(DiscStartDiscovery(packageName_, &info, &serverCallback_, 100), SOFTBUS_OK);
        EXPECT_EQ(DiscStopDiscovery(packageName_, SUBSCRIBE_ID4, 200), SOFTBUS_DISCOVER_MANAGER_INFO_NOT_DELETE);
        EXPECT_EQ(DiscStopDiscovery(packageName_, SUBSCRIBE_ID4, 100), SOFTBUS_OK);
    }
    DiscMgrDeInitFuncMock();
    DISC_LOGI(DISC_TEST, "DiscStopDiscoveryPidMismatchTest001 end ----");
}

} // namespace OHOS
