/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <gtest/gtest.h>
#include <unistd.h>

#include "disc_interface.h"
#include "disc_log.h"
#include "disc_usb_dispatcher.c"
#include "disc_usb_dispatcher.h"
#include "g_enhance_disc_func.h"
#include "softbus_common.h"
#include "softbus_error_code.h"

using namespace testing::ext;

namespace OHOS {
typedef struct {
    int32_t publishCnt;
    int32_t startScanCnt;
    int32_t unpublishCnt;
    int32_t stopScanCnt;
    int32_t startAdvertiseCnt;
    int32_t subscribeCnt;
    int32_t unsubscribeCnt;
    int32_t stopAdvertiseCnt;
    int32_t linkStatusChangedCnt;
    int32_t updateLocalDeviceInfoCnt;
} InterfaceFunCnt;

#define CONCERNED_CAPABILITY 1

static InterfaceFunCnt g_interfaceFunCnt = {
    .publishCnt = 0,
    .startScanCnt = 0,
    .unpublishCnt = 0,
    .stopScanCnt = 0,
    .startAdvertiseCnt = 0,
    .subscribeCnt = 0,
    .unsubscribeCnt = 0,
    .stopAdvertiseCnt = 0,
    .linkStatusChangedCnt = 0,
    .updateLocalDeviceInfoCnt = 0
};

static bool IsConcernA(uint32_t capability)
{
    return capability == CONCERNED_CAPABILITY;
}

static int32_t PublishA(const PublishOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.publishCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t StartScanA(const PublishOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.startScanCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t UnpublishA(const PublishOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.unpublishCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t StopScanA(const PublishOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.stopScanCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t StartAdvertiseA(const SubscribeOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.startAdvertiseCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t SubscribeA(const SubscribeOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.subscribeCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t UnsubscribeA(const SubscribeOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.unsubscribeCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static int32_t StopAdvertiseA(const SubscribeOption *option)
{
    if (IsConcernA(option->capabilityBitmap[0])) {
        g_interfaceFunCnt.stopAdvertiseCnt += 1;
        return SOFTBUS_OK;
    }
    return SOFTBUS_DISCOVER_TEST_CASE_ERRCODE;
}

static void LinkStatusChangedA(LinkStatus status, int32_t ifnameIdx)
{
    (void)status;
    (void)ifnameIdx;
    g_interfaceFunCnt.linkStatusChangedCnt += 1;
}

static void UpdateLocalDeviceInfoA(InfoTypeChanged type)
{
    (void)type;
    g_interfaceFunCnt.updateLocalDeviceInfoCnt += 1;
}

static PublishOption g_pOption0 = {
    .freq = 1,
    .capabilityBitmap = {0},
    .capabilityData = nullptr,
    .dataLen = 0,
    .ranging = true
};

static SubscribeOption g_sOption0 = {
    .freq = 1,
    .isSameAccount = true,
    .isWakeRemote = false,
    .capabilityBitmap = { 0 },
    .capabilityData = nullptr,
    .dataLen = 0
};

static PublishOption g_pOption1 = {
    .freq = 1,
    .capabilityBitmap = {CONCERNED_CAPABILITY},
    .capabilityData = nullptr,
    .dataLen = 0,
    .ranging = true
};

static SubscribeOption g_sOption1 = {
    .freq = 1,
    .isSameAccount = true,
    .isWakeRemote = false,
    .capabilityBitmap = { CONCERNED_CAPABILITY },
    .capabilityData = nullptr,
    .dataLen = 0
};

static DiscoveryFuncInterface g_discoveryFuncA = {
    .Publish = PublishA,
    .StartScan = StartScanA,
    .Unpublish = UnpublishA,
    .StopScan = StopScanA,
    .StartAdvertise = StartAdvertiseA,
    .Subscribe = SubscribeA,
    .Unsubscribe = UnsubscribeA,
    .StopAdvertise = StopAdvertiseA,
    .LinkStatusChanged = LinkStatusChangedA,
    .UpdateLocalDeviceInfo = UpdateLocalDeviceInfoA,
};

static DiscoveryUsbDispatcherInterface g_usbInterfaceA = {
    .IsConcern = IsConcernA,
    .mediumInterface = &g_discoveryFuncA,
};

static DiscoveryUsbDispatcherInterface g_usbInterfaceC = {
    .IsConcern = nullptr,
    .mediumInterface = nullptr,
};

static void UsbResetFunCnt(void)
{
    g_interfaceFunCnt.publishCnt = 0;
    g_interfaceFunCnt.startScanCnt = 0;
    g_interfaceFunCnt.unpublishCnt = 0;
    g_interfaceFunCnt.stopScanCnt = 0;
    g_interfaceFunCnt.startAdvertiseCnt = 0;
    g_interfaceFunCnt.subscribeCnt = 0;
    g_interfaceFunCnt.unsubscribeCnt = 0;
    g_interfaceFunCnt.stopAdvertiseCnt = 0;
    g_interfaceFunCnt.linkStatusChangedCnt = 0;
    g_interfaceFunCnt.updateLocalDeviceInfoCnt = 0;
}

static DiscoveryFuncInterface *UsbInitForTest(DiscoveryUsbDispatcherInterface *interface)
{
    g_dispatcherSize = 0;
    g_usbDispatchers[0] = interface;
    g_dispatcherSize = 1;
    return &g_discUsbFrameFuncInterface;
}

class DiscUsbDispatcherTest : public testing::Test {
public:
    DiscUsbDispatcherTest() { }
    ~DiscUsbDispatcherTest() { }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void DiscUsbDispatcherTest::SetUpTestCase(void) { }

void DiscUsbDispatcherTest::TearDownTestCase(void) { }

void DiscUsbDispatcherTest::SetUp(void)
{
    DiscUsbDispatcherDeinit();
    UsbResetFunCnt();
}

void DiscUsbDispatcherTest::TearDown(void)
{
    DiscUsbDispatcherDeinit();
    DiscEnhanceFuncList *pfnDiscEnhanceFuncList = DiscEnhanceFuncListGet();
    if (pfnDiscEnhanceFuncList != nullptr) {
        pfnDiscEnhanceFuncList->discUsbInit = nullptr;
        pfnDiscEnhanceFuncList->discUsbDeinit = nullptr;
    }
}

/*
 * @tc.name: UsbDispatchPublish001
 * @tc.desc: test publish dispatch of active and passive mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchPublish001, TestSize.Level1)
{
    DiscoveryFuncInterface *interface = UsbInitForTest(&g_usbInterfaceA);
    ASSERT_NE(interface, nullptr);
    int32_t ret = interface->Publish(&g_pOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.publishCnt, 1);

    ret = interface->StartScan(&g_pOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.startScanCnt, 1);
}

/*
 * @tc.name: UsbDispatchUnpublish001
 * @tc.desc: test unpublish dispatch of active and passive mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchUnpublish001, TestSize.Level1)
{
    DiscoveryFuncInterface *interface = UsbInitForTest(&g_usbInterfaceA);
    ASSERT_NE(interface, nullptr);
    int32_t ret = interface->Unpublish(&g_pOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.unpublishCnt, 1);

    ret = interface->StopScan(&g_pOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.stopScanCnt, 1);
}

/*
 * @tc.name: UsbDispatchDiscovery001
 * @tc.desc: test subscribe dispatch of active and passive mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchDiscovery001, TestSize.Level1)
{
    DiscoveryFuncInterface *interface = UsbInitForTest(&g_usbInterfaceA);
    ASSERT_NE(interface, nullptr);
    int32_t ret = interface->StartAdvertise(&g_sOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.startAdvertiseCnt, 1);

    ret = interface->Subscribe(&g_sOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.subscribeCnt, 1);
}

/*
 * @tc.name: UsbDispatchStopDiscovery001
 * @tc.desc: test stop discovery dispatch of active and passive mode
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchStopDiscovery001, TestSize.Level1)
{
    DiscoveryFuncInterface *interface = UsbInitForTest(&g_usbInterfaceA);
    ASSERT_NE(interface, nullptr);
    int32_t ret = interface->StopAdvertise(&g_sOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.stopAdvertiseCnt, 1);

    ret = interface->Unsubscribe(&g_sOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.unsubscribeCnt, 1);
}

/*
 * @tc.name: UsbDispatchPublishOptionWithNull001
 * @tc.desc: test UsbDispatchPublishOption with null option
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchPublishOptionWithNull001, TestSize.Level1)
{
    int32_t ret = UsbDispatchPublishOption(nullptr, DISCOVER_MODE_ACTIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = UsbDispatchPublishOption(nullptr, DISCOVER_MODE_PASSIVE, UNPUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = UsbDispatchPublishOption(nullptr, DISCOVER_MODE_ACTIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: UsbDispatchPublishOptionWithNoInterface001
 * @tc.desc: test UsbDispatchPublishOption with no dispatcher registered
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchPublishOptionWithNoInterface001, TestSize.Level1)
{
    g_dispatcherSize = 0;
    int32_t ret = UsbDispatchPublishOption(&g_pOption1, DISCOVER_MODE_ACTIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchPublishOption(&g_pOption1, DISCOVER_MODE_PASSIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchPublishOption(&g_pOption1, DISCOVER_MODE_ACTIVE, UNPUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
}

/*
 * @tc.name: UsbDispatchPublishOptionWithUnsupportedType001
 * @tc.desc: test UsbDispatchPublishOption with subscribe type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchPublishOptionWithUnsupportedType001, TestSize.Level1)
{
    (void)UsbInitForTest(&g_usbInterfaceA);
    int32_t ret = UsbDispatchPublishOption(&g_pOption1, DISCOVER_MODE_ACTIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchPublishOption(&g_pOption1, DISCOVER_MODE_PASSIVE, STOPDISCOVERY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    EXPECT_EQ(g_interfaceFunCnt.publishCnt, 0);
    EXPECT_EQ(g_interfaceFunCnt.startScanCnt, 0);
}

/*
 * @tc.name: UsbDispatchPublishOptionWithUnconcernedCapability001
 * @tc.desc: test UsbDispatchPublishOption with capability unconcerned
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchPublishOptionWithUnconcernedCapability001, TestSize.Level1)
{
    (void)UsbInitForTest(&g_usbInterfaceA);
    int32_t ret = UsbDispatchPublishOption(&g_pOption0, DISCOVER_MODE_ACTIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchPublishOption(&g_pOption0, DISCOVER_MODE_PASSIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    EXPECT_EQ(g_interfaceFunCnt.publishCnt, 0);
    EXPECT_EQ(g_interfaceFunCnt.startScanCnt, 0);
}

/*
 * @tc.name: UsbDispatchSubscribeOptionWithNull001
 * @tc.desc: test UsbDispatchSubscribeOption with null option
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchSubscribeOptionWithNull001, TestSize.Level1)
{
    int32_t ret = UsbDispatchSubscribeOption(nullptr, DISCOVER_MODE_ACTIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = UsbDispatchSubscribeOption(nullptr, DISCOVER_MODE_PASSIVE, STOPDISCOVERY_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = UsbDispatchSubscribeOption(nullptr, DISCOVER_MODE_ACTIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: UsbDispatchSubscribeOptionWithNoInterface001
 * @tc.desc: test UsbDispatchSubscribeOption with no dispatcher registered
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchSubscribeOptionWithNoInterface001, TestSize.Level1)
{
    g_dispatcherSize = 0;
    int32_t ret = UsbDispatchSubscribeOption(&g_sOption1, DISCOVER_MODE_ACTIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchSubscribeOption(&g_sOption1, DISCOVER_MODE_PASSIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchSubscribeOption(&g_sOption1, DISCOVER_MODE_ACTIVE, STOPDISCOVERY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
}

/*
 * @tc.name: UsbDispatchSubscribeOptionWithUnsupportedType001
 * @tc.desc: test UsbDispatchSubscribeOption with publish type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchSubscribeOptionWithUnsupportedType001, TestSize.Level1)
{
    (void)UsbInitForTest(&g_usbInterfaceA);
    int32_t ret = UsbDispatchSubscribeOption(&g_sOption1, DISCOVER_MODE_ACTIVE, PUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchSubscribeOption(&g_sOption1, DISCOVER_MODE_PASSIVE, UNPUBLISH_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    EXPECT_EQ(g_interfaceFunCnt.startAdvertiseCnt, 0);
    EXPECT_EQ(g_interfaceFunCnt.subscribeCnt, 0);
}

/*
 * @tc.name: UsbDispatchSubscribeOptionWithUnconcernedCapability001
 * @tc.desc: test UsbDispatchSubscribeOption with capability unconcerned
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchSubscribeOptionWithUnconcernedCapability001, TestSize.Level1)
{
    (void)UsbInitForTest(&g_usbInterfaceA);
    int32_t ret = UsbDispatchSubscribeOption(&g_sOption0, DISCOVER_MODE_ACTIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    ret = UsbDispatchSubscribeOption(&g_sOption0, DISCOVER_MODE_PASSIVE, STARTDISCOVERTY_FUNC);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    EXPECT_EQ(g_interfaceFunCnt.startAdvertiseCnt, 0);
    EXPECT_EQ(g_interfaceFunCnt.subscribeCnt, 0);
}

/*
 * @tc.name: FindUsbFuncInterface001
 * @tc.desc: test FindDiscoveryFuncInterface with invalid dispatcher and no dispatcher
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, FindUsbFuncInterface001, TestSize.Level1)
{
    g_dispatcherSize = 0;
    DiscoveryFuncInterface *disItf = FindDiscoveryFuncInterface(CONCERNED_CAPABILITY);
    EXPECT_EQ(disItf, nullptr);

    g_usbDispatchers[0] = nullptr;
    g_dispatcherSize = 1;
    disItf = FindDiscoveryFuncInterface(CONCERNED_CAPABILITY);
    EXPECT_EQ(disItf, nullptr);

    g_usbDispatchers[0] = &g_usbInterfaceC;
    disItf = FindDiscoveryFuncInterface(CONCERNED_CAPABILITY);
    EXPECT_EQ(disItf, nullptr);

    g_usbDispatchers[0] = &g_usbInterfaceA;
    disItf = FindDiscoveryFuncInterface(CONCERNED_CAPABILITY);
    EXPECT_EQ(disItf, &g_discoveryFuncA);
    g_usbDispatchers[0] = nullptr;
}

/*
 * @tc.name: UsbDispatchLinkStatusChanged001
 * @tc.desc: test UsbDispatchLinkStatusChanged with no dispatcher and null callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchLinkStatusChanged001, TestSize.Level1)
{
    g_dispatcherSize = 0;
    g_interfaceFunCnt.linkStatusChangedCnt = 0;
    UsbDispatchLinkStatusChanged(LINK_STATUS_UP, 0);
    EXPECT_EQ(g_interfaceFunCnt.linkStatusChangedCnt, 0);

    g_dispatcherSize = 1;
    g_usbDispatchers[0] = &g_usbInterfaceC;
    UsbDispatchLinkStatusChanged(LINK_STATUS_UP, 0);
    EXPECT_EQ(g_interfaceFunCnt.linkStatusChangedCnt, 0);

    g_usbInterfaceC.mediumInterface = &g_discoveryFuncA;
    UsbDispatchLinkStatusChanged(LINK_STATUS_DOWN, 1);
    EXPECT_EQ(g_interfaceFunCnt.linkStatusChangedCnt, 1);
    g_usbInterfaceC.mediumInterface = nullptr;
    g_usbDispatchers[0] = nullptr;
}

/*
 * @tc.name: UsbDispatchUpdateLocalDeviceInfo001
 * @tc.desc: test UsbDispatchUpdateLocalDeviceInfo with no dispatcher and null callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, UsbDispatchUpdateLocalDeviceInfo001, TestSize.Level1)
{
    g_dispatcherSize = 0;
    g_interfaceFunCnt.updateLocalDeviceInfoCnt = 0;
    UsbDispatchUpdateLocalDeviceInfo(TYPE_LOCAL_DEVICE_NAME);
    EXPECT_EQ(g_interfaceFunCnt.updateLocalDeviceInfoCnt, 0);

    g_dispatcherSize = 1;
    g_usbDispatchers[0] = &g_usbInterfaceC;
    UsbDispatchUpdateLocalDeviceInfo(TYPE_LOCAL_DEVICE_NAME);
    EXPECT_EQ(g_interfaceFunCnt.updateLocalDeviceInfoCnt, 0);

    g_usbInterfaceC.mediumInterface = &g_discoveryFuncA;
    UsbDispatchUpdateLocalDeviceInfo(TYPE_ACCOUNT);
    EXPECT_EQ(g_interfaceFunCnt.updateLocalDeviceInfoCnt, 1);
    g_usbInterfaceC.mediumInterface = nullptr;
    g_usbDispatchers[0] = nullptr;
}

/*
 * @tc.name: DfxRecordUsbInitEnd001
 * @tc.desc: test DfxRecordUsbInitEnd with different stage and reason
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, DfxRecordUsbInitEnd001, TestSize.Level1)
{
    int32_t stage = EVENT_STAGE_INIT;
    int32_t reason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(DfxRecordUsbInitEnd(stage, reason));

    reason = SOFTBUS_ERR;
    EXPECT_NO_FATAL_FAILURE(DfxRecordUsbInitEnd(stage, reason));

    stage = EVENT_STAGE_USB_INIT;
    EXPECT_NO_FATAL_FAILURE(DfxRecordUsbInitEnd(stage, reason));
    reason = SOFTBUS_OK;
    EXPECT_NO_FATAL_FAILURE(DfxRecordUsbInitEnd(stage, reason));
}

/*
 * @tc.name: DiscUsbDispatcherInit001
 * @tc.desc: test DiscUsbDispatcherInit with null callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, DiscUsbDispatcherInit001, TestSize.Level1)
{
    g_dispatcherSize = 1;
    g_usbDispatchers[0] = &g_usbInterfaceA;
    DiscoveryFuncInterface *interface = DiscUsbDispatcherInit(nullptr);
    EXPECT_EQ(interface, nullptr);
    EXPECT_EQ(g_dispatcherSize, 1);
    EXPECT_EQ(g_usbDispatchers[0], &g_usbInterfaceA);
    g_dispatcherSize = 0;
    g_usbDispatchers[0] = nullptr;
}

DiscoveryUsbDispatcherInterface *DiscUsbInitStub(DiscInnerCallback *discInnerCb)
{
    (void)discInnerCb;
    return &g_usbInterfaceA;
}

/*
 * @tc.name: DiscUsbDispatcherInit002
 * @tc.desc: test DiscUsbDispatcherInit with enhance func registered
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, DiscUsbDispatcherInit002, TestSize.Level1)
{
    DiscInnerCallback discInnerCb = {};
    DiscEnhanceFuncList *pfnDiscEnhanceFuncList = DiscEnhanceFuncListGet();
    ASSERT_NE(pfnDiscEnhanceFuncList, nullptr);
    pfnDiscEnhanceFuncList->discUsbInit = DiscUsbInitStub;
    DiscoveryFuncInterface *interface = DiscUsbDispatcherInit(&discInnerCb);
    EXPECT_NE(interface, nullptr);
    EXPECT_EQ(g_dispatcherSize, 1);
    ASSERT_EQ(g_usbDispatchers[0], &g_usbInterfaceA);

    int32_t ret = interface->Publish(&g_pOption1);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(g_interfaceFunCnt.publishCnt, 1);

    DiscUsbDispatcherDeinit();
    EXPECT_EQ(g_dispatcherSize, 0);
    pfnDiscEnhanceFuncList->discUsbInit = nullptr;
}

/*
 * @tc.name: DiscUsbDispatcherInit003
 * @tc.desc: test DiscUsbDispatcherInit with enhance func not registered, use fallback interface
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, DiscUsbDispatcherInit003, TestSize.Level1)
{
    DiscInnerCallback discInnerCb = {};
    DiscEnhanceFuncList *pfnDiscEnhanceFuncList = DiscEnhanceFuncListGet();
    ASSERT_NE(pfnDiscEnhanceFuncList, nullptr);
    pfnDiscEnhanceFuncList->discUsbInit = nullptr;
    DiscoveryFuncInterface *interface = DiscUsbDispatcherInit(&discInnerCb);
    EXPECT_NE(interface, nullptr);
    EXPECT_EQ(g_dispatcherSize, 1);
    EXPECT_NE(g_usbDispatchers[0], nullptr);

    int32_t ret = interface->Publish(&g_pOption1);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);

    DiscUsbDispatcherDeinit();
    EXPECT_EQ(g_dispatcherSize, 0);
}

/*
 * @tc.name: DiscUsbDispatcherDeinit001
 * @tc.desc: test DiscUsbDispatcherDeinit clears dispatchers
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscUsbDispatcherTest, DiscUsbDispatcherDeinit001, TestSize.Level1)
{
    (void)UsbInitForTest(&g_usbInterfaceA);
    EXPECT_EQ(g_dispatcherSize, 1);
    DiscUsbDispatcherDeinit();
    EXPECT_EQ(g_dispatcherSize, 0);
    EXPECT_EQ(g_usbDispatchers[0], nullptr);

    int32_t ret = g_discUsbFrameFuncInterface.Publish(&g_pOption1);
    EXPECT_EQ(SOFTBUS_DISCOVER_USB_DISPATCHER_FAILED, ret);
    EXPECT_EQ(g_interfaceFunCnt.publishCnt, 0);
}
} // namespace OHOS
