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
#include <securec.h>
#include <unistd.h>

#include "bus_center_info_key.h"
#include "disc_log.h"
#include "disc_manager.h"
#include "disc_nstackx_adapter.h"
#include "disc_nstackx_adapter_mock.h"
#include "nstackx_error.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

using namespace testing::ext;
using testing::Return;

static bool isDeviceFound = false;
namespace OHOS {

class DiscNstackxAdapterTest : public testing::Test {
public:
    DiscNstackxAdapterTest() { }
    ~DiscNstackxAdapterTest() { }
    static void SetUpTestCase() { }
    static void TearDownTestCase() { }
    void SetUp() override { }
    void TearDown() override { }
};

static constexpr uint32_t OSD_CAPABILITY = 128;

static NSTACKX_DeviceInfo g_testNstackxInfo = {
    .deviceId = "{UDID:123456789012345}",
    .deviceName = "OpenHarmonyDevice",
    .capabilityBitmapNum = 1,
    .capabilityBitmap = { OSD_CAPABILITY },
    .deviceType = 0,
    .mode = DISCOVER_MODE,
    .update = 1,
    .reserved = 0,
    .networkName = "wlan0",
    .discoveryType = NSTACKX_DISCOVERY_TYPE_ACTIVE,
    .businessType = NSTACKX_BUSINESS_TYPE_NULL,
    .reservedInfo = "reserved"
};

static void OnDeviceFoundTest(const DeviceInfo *device, const InnerDeviceInfoAddtions *additions)
{
    (void)device;
    (void)additions;
    DISC_LOGI(DISC_TEST, "OnDeviceFoundTest in");
    isDeviceFound = true;
}

static DiscInnerCallback g_discInnerCb = {
    .OnDeviceFound = OnDeviceFoundTest,
};

/*
 * @tc.name: DiscCoapAdapterInit001
 * @tc.desc: Test DiscNstackxInit should return SOFTBUS_OK when repeat init
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterInit001, TestSize.Level1)
{
    DiscNstackxDeinit();
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    // repeat init
    ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: DiscCoapAdapterDeInit001
 * @tc.desc: Test DiscNstackxInit should return SOFTBUS_OK after repeat deinit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterDeInit001, TestSize.Level1)
{
    DiscNstackxDeinit();
    DiscNstackxDeinit();
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    // repeat init
    ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapAdapterRegCb001
 * @tc.desc: Test DiscCoapRegisterCb should return SOFTBUS_INVALID_PARAM when given invalid DiscInnerCallback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterRegCb001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = DiscCoapRegisterCb(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapAdapterRegCapa001
 * @tc.desc: Test DiscCoapRegisterCapability should return SOFTBUS_INVALID_PARAM
 *           when given invalid capabilityBitmapNum,
 *           should return SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL when given exceed max capabilityBitmapNum,
 *           should return SOFTBUS_OK when given valid capabilityBitmapNum
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterRegCapa001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    uint32_t capaBitmap[] = { 128 };
    uint32_t bitmapCount = 1;
    uint32_t invalidCount = 3;
    ret = DiscCoapRegisterCapability(0, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscCoapRegisterCapability(invalidCount, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = DiscCoapRegisterCapability(bitmapCount, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapAdapterSetFilter001
 * @tc.desc: Test DiscCoapSetFilterCapability should return SOFTBUS_INVALID_PARAM
 *           when given invalid capabilityBitmapNum,
 *           should return SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL when given exceed max capabilityBitmapNum,
 *           should return SOFTBUS_OK when given valid capabilityBitmapNum
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterSetFilter001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    uint32_t capaBitmap[] = { 128 };
    uint32_t bitmapCount = 1;
    uint32_t invalidCount = 3;
    ret = DiscCoapSetFilterCapability(0, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscCoapSetFilterCapability(invalidCount, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = DiscCoapSetFilterCapability(bitmapCount, capaBitmap);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapRegisterServiceData001
 * @tc.desc: Test DiscCoapRegisterServiceData should return SOFTBUS_OK when DiscNstackxInit has started
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapRegisterServiceData001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    PublishOption option = {
        .freq = LOW,
    };
    ret = DiscCoapRegisterServiceData(&option, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapRegisterCapabilityData001
 * @tc.desc: Test DiscCoapRegisterCapabilityData should return SOFTBUS_OK when DiscNstackxInit has started
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapRegisterCapabilityData001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    const unsigned char capData[] = "{\"devHash\":\"1122334455667788990011223344556677889900\",\"nbVer\":9,"
                          "\"nick\":\"Mark\",\"OH\":1,\"abl\":2,\"icon\":0}";
    uint32_t len = strlen((const char *)capData);

    ret = DiscCoapRegisterCapabilityData(nullptr, len, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = DiscCoapRegisterCapabilityData(capData, 0, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);

    uint32_t capability = (1 << HICALL_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << PROFILE_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << HOMEVISIONPIC_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << CASTPLUS_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << AA_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << DVKIT_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << DDMP_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << OSD_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);

    capability = (1 << SHARE_CAPABILITY_BITMAP);
    ret = DiscCoapRegisterCapabilityData(capData, len, capability);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: DiscCoapModifyNstackThread001
 * @tc.desc: Test DiscCoapModifyNstackThread
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapModifyNstackThread001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    DiscCoapModifyNstackThread(LINK_STATUS_UP, WLAN_IF);

    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);
    DiscCoapModifyNstackThread(LINK_STATUS_UP, WLAN_IF);

    DiscCoapRecordLinkStatus(LINK_STATUS_UP, USB_IF);
    DiscCoapModifyNstackThread(LINK_STATUS_UP, USB_IF);

    DiscCoapModifyNstackThread(LINK_STATUS_DOWN, USB_IF);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, USB_IF);
    DiscCoapModifyNstackThread(LINK_STATUS_DOWN, USB_IF);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscCoapModifyNstackThread(LINK_STATUS_DOWN, WLAN_IF);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapSendRsp001
 * @tc.desc: Test DiscCoapSendRsp should return SOFTBUS_OK when linkup
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapSendRsp001, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_CALL(adapterMock, LnnGetLocalStrInfoByIfnameIdx).
        WillRepeatedly(AdapterMock::ActionOfLnnGetLocalStrInfoByIfnameIdx);

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    ret = DiscCoapSendRsp(nullptr, 0, false);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DeviceInfo devInfo = {};
    ret = DiscCoapSendRsp(&devInfo, 0, false);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);
    strcpy_s(devInfo.addr[0].info.ip.ip, IP_STR_MAX_LEN, "test");
    ret = DiscCoapSendRsp(&devInfo, 0, false);
    EXPECT_EQ(ret, SOFTBUS_OK);

    strcpy_s(devInfo.addr[0].info.ip.ip, IP_STR_MAX_LEN, "fe80::1111:2222:3333:4444");
    ret = DiscCoapSendRsp(&devInfo, 0, false);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscCoapRecordLinkStatus(LINK_STATUS_UP, USB_IF);
    ret = DiscCoapSendRsp(&devInfo, 0, false);
    EXPECT_EQ(ret, SOFTBUS_OK);

    strcpy_s(devInfo.addr[0].info.ip.ip, IP_STR_MAX_LEN, "192.168.1.1");
    ret = DiscCoapSendRsp(&devInfo, 0, false);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapAdapterFound001
 * @tc.desc: Test OnDeviceFound should be called when given invalid NSTACKX_DeviceInfo and deviceCount,
 *           should be called when given valid NSTACKX_DeviceInfo and deviceCount
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterFound001, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_CALL(adapterMock, NSTACKX_Init).WillRepeatedly(AdapterMock::ActionOfNstackInit);

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    adapterMock.InjectDeviceFoundEvent(nullptr, 0);
    EXPECT_TRUE(!isDeviceFound);

    adapterMock.InjectDeviceFoundEvent(&g_testNstackxInfo, 0);
    EXPECT_TRUE(!isDeviceFound);

    g_testNstackxInfo.update = 0;
    adapterMock.InjectDeviceFoundEvent(&g_testNstackxInfo, 1);
    EXPECT_TRUE(!isDeviceFound);

    g_testNstackxInfo.update = 1;
    g_testNstackxInfo.discoveryType = NSTACKX_DISCOVERY_TYPE_PASSIVE;
    g_testNstackxInfo.mode = DISCOVER_MODE;
    adapterMock.InjectDeviceFoundEvent(&g_testNstackxInfo, 1);
    EXPECT_TRUE(!isDeviceFound);

    g_testNstackxInfo.mode = PUBLISH_MODE_PROACTIVE;
    adapterMock.InjectDeviceFoundEvent(&g_testNstackxInfo, 1);
    EXPECT_TRUE(!isDeviceFound);

    g_testNstackxInfo.discoveryType = NSTACKX_DISCOVERY_TYPE_ACTIVE;
    adapterMock.InjectDeviceFoundEvent(&g_testNstackxInfo, 1);
    EXPECT_TRUE(!isDeviceFound);
}

/*
 * @tc.name: DiscCoapAdapterFound002
 * @tc.desc: Test DiscOnDeviceFound should reach the branch when given valid NSTACKX_DeviceInfo and DeviceCount
 *           when DiscCoapRegisterCb was given vaild callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterFound002, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_CALL(adapterMock, NSTACKX_Init).WillRepeatedly(AdapterMock::ActionOfNstackInit);

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo testDeviceList;
    testDeviceList.update = 1;
    testDeviceList.mode = PUBLISH_MODE_PROACTIVE;
    ret = strcpy_s(testDeviceList.deviceId, sizeof(testDeviceList.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(testDeviceList.reservedInfo, sizeof(testDeviceList.reservedInfo), "{\"version\":\"1.0.0\"}");
    EXPECT_EQ(ret, EOK);

    g_discInnerCb.OnDeviceFound = nullptr;
    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(!isDeviceFound);

    g_discInnerCb.OnDeviceFound = OnDeviceFoundTest;
    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);
}

/*
 * @tc.name: DiscCoapAdapterFound003
 * @tc.desc: Test DiscOnDeviceFound should reach the branch when given different network
 *           when DiscCoapRegisterCb was given vaild callback
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterFound003, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_CALL(adapterMock, NSTACKX_Init).WillRepeatedly(AdapterMock::ActionOfNstackInit);

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo testDeviceList;
    testDeviceList.update = 1;
    ret = strcpy_s(testDeviceList.deviceId, sizeof(testDeviceList.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(testDeviceList.reservedInfo, sizeof(testDeviceList.reservedInfo), "{\"version\":\"1.0.0\"}");
    EXPECT_EQ(ret, EOK);

    ret = strcpy_s(testDeviceList.networkName, sizeof(testDeviceList.networkName), "wlan0");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.networkName, sizeof(testDeviceList.networkName), "ncm0");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.networkName, sizeof(testDeviceList.networkName), "wwan0");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.networkName, sizeof(testDeviceList.networkName), "eth0");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.networkName, sizeof(testDeviceList.networkName), "net");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);
}

/*
 * @tc.name: DiscCoapAdapterParseResInfo001
 * @tc.desc: Test DiscParseReservedInfo when given different NSTACKX_DeviceInfo.reservedInfo,
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapAdapterParseResInfo001, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_CALL(adapterMock, NSTACKX_Init).WillRepeatedly(AdapterMock::ActionOfNstackInit);

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_discInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo testDeviceList;
    testDeviceList.update = 1;
    ret = strcpy_s(testDeviceList.deviceId, sizeof(testDeviceList.deviceId), "test");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.deviceId, sizeof(testDeviceList.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.reservedInfo, sizeof(testDeviceList.reservedInfo), "test");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.reservedInfo, sizeof(testDeviceList.reservedInfo), "{\"version\":\"1.0.0\"}");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);

    ret = strcpy_s(testDeviceList.reservedInfo, sizeof(testDeviceList.reservedInfo),
        "{\"version\":\"1.0.0\",\"bData\":{\"nickname\":\"Jane\"}}");
    EXPECT_EQ(ret, EOK);
    adapterMock.InjectDeviceFoundEvent(&testDeviceList, 1);
    EXPECT_TRUE(isDeviceFound);
}

static DeviceInfo g_spliceResultDevice = {};

static void OnSpliceDeviceFound(const DeviceInfo *device, const InnerDeviceInfoAddtions *additions)
{
    (void)additions;
    if (device == nullptr) {
        return;
    }
    g_spliceResultDevice = *device;
}

static DiscInnerCallback g_spliceInnerCb = {
    .OnDeviceFound = OnSpliceDeviceFound,
};

/*
 * @tc.name: DiscCoapStartDiscovery001
 * @tc.desc: Test DiscCoapStartDiscovery parameter validation and no link branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapStartDiscovery001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    DiscCoapOption option = {};
    option.freq = LOW;
    option.mode = ACTIVE_DISCOVERY;
    option.capability = 1 << DDMP_CAPABILITY_BITMAP;
    option.allCap = option.capability;

    ret = DiscCoapStartDiscovery(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DiscCoapMode invalidMode = static_cast<DiscCoapMode>(ACTIVE_DISCOVERY + 1);
    option.mode = invalidMode;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    option.mode = INVALID_MODE;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    option.mode = ACTIVE_PUBLISH;
    option.freq = -1;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    option.freq = FREQ_BUTT;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, USB_IF);
    option.freq = LOW;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_NETWORK_NOT_FOUND);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapStartDiscovery002
 * @tc.desc: Test DiscCoapStartDiscovery should fail when NSTACKX_StartDeviceDiscovery fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapStartDiscovery002, TestSize.Level1)
{
    AdapterMock adapterMock;
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);

    DiscCoapOption option = {};
    option.freq = LOW;
    option.capability = 1 << DDMP_CAPABILITY_BITMAP;
    option.allCap = option.capability;

    option.mode = ACTIVE_PUBLISH;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);

    option.mode = ACTIVE_DISCOVERY;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_DISCOVER_FAIL);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapStartDiscovery003
 * @tc.desc: Test DiscCoapStartDiscovery should succeed when NSTACKX_StartDeviceDiscovery succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapStartDiscovery003, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, NSTACKX_StartDeviceDiscovery(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);

    DiscCoapOption option = {};
    option.freq = LOW;
    option.capability = 1 << DDMP_CAPABILITY_BITMAP;
    option.allCap = option.capability;

    option.mode = ACTIVE_PUBLISH;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_OK);

    option.mode = ACTIVE_DISCOVERY;
    ret = DiscCoapStartDiscovery(&option);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapStopDiscovery001
 * @tc.desc: Test DiscCoapStopDiscovery failure and success branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapStopDiscovery001, TestSize.Level1)
{
    int32_t ret = DiscCoapStopDiscovery();
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);

    AdapterMock adapterMock;
    ON_CALL(adapterMock, NSTACKX_StopDeviceFind()).WillByDefault(Return(SOFTBUS_OK));
    ret = DiscCoapStopDiscovery();
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: DiscCoapRegisterBusinessData001
 * @tc.desc: Test DiscCoapRegisterBusinessData null param, failure and success branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapRegisterBusinessData001, TestSize.Level1)
{
    const unsigned char capData[] = "{\"devHash\":\"1122334455667788990011223344556677889900\"}";
    uint32_t len = sizeof(capData) - 1;

    int32_t ret = DiscCoapRegisterBusinessData(nullptr, len);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterBusinessData(capData, 0);
    EXPECT_EQ(ret, SOFTBUS_OK);

    AdapterMock adapterMock;
    ret = DiscCoapRegisterBusinessData(capData, len);
    EXPECT_EQ(ret, NSTACKX_EFAILED);

    ON_CALL(adapterMock, NSTACKX_RegisterBusinessData(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    ret = DiscCoapRegisterBusinessData(capData, len);
    EXPECT_EQ(ret, SOFTBUS_OK);
}

/*
 * @tc.name: DiscCoapUpdateLocalIp001
 * @tc.desc: Test DiscCoapUpdateLocalIp invalid status and ifnameIdx
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapUpdateLocalIp001, TestSize.Level1)
{
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(static_cast<LinkStatus>(LINK_STATUS_DOWN + 1), WLAN_IF));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(LINK_STATUS_UP, -1));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(LINK_STATUS_UP, MAX_IF + 1));
}

/*
 * @tc.name: DiscCoapUpdateLocalIp002
 * @tc.desc: Test DiscCoapUpdateLocalIp with link up registers device info to nstackx
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapUpdateLocalIp002, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, LnnGetLocalNumInfo(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int32_t *info) -> int32_t {
            if (key != NUM_KEY_DEV_TYPE_ID) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 0x0E;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalNum64Info(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int64_t *info) -> int32_t {
            if (key != NUM_KEY_ACCOUNT_LONG) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 1234567890L;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalNumInfoByIfnameIdx(testing::_, testing::_, testing::_)).WillByDefault(
        testing::Invoke([](InfoKey key, int32_t *info, int32_t ifIdx) -> int32_t {
            if (key != NUM_KEY_AUTH_PORT) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 1234;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalStrInfo(testing::_, testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, char *info, uint32_t len) -> int32_t {
            if (key != STRING_KEY_DEV_NAME && key != STRING_KEY_DEV_UDID) {
                return SOFTBUS_INVALID_PARAM;
            }
            const char *value = (key == STRING_KEY_DEV_NAME) ? "MyDevice" : "1111222233334444";
            return strncpy_s(info, len, value, strlen(value)) == EOK ? SOFTBUS_OK : SOFTBUS_MEM_ERR;
        }));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceV2(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceName(testing::_)).WillByDefault(Return(SOFTBUS_OK));

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);

    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(LINK_STATUS_UP, WLAN_IF));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateDevName());

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapUpdateLocalIp003
 * @tc.desc: Test DiscCoapUpdateLocalIp with link down uses loopback addresses
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapUpdateLocalIp003, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, LnnGetLocalNumInfo(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int32_t *info) -> int32_t {
            if (key != NUM_KEY_DEV_TYPE_ID) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 0x0E;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalNum64Info(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int64_t *info) -> int32_t {
            if (key != NUM_KEY_ACCOUNT_LONG) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 0L;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalNumInfoByIfnameIdx(testing::_, testing::_, testing::_)).WillByDefault(
        testing::Invoke([](InfoKey key, int32_t *info, int32_t ifIdx) -> int32_t {
            if (key != NUM_KEY_AUTH_PORT) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 0;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, LnnGetLocalStrInfo(testing::_, testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, char *info, uint32_t len) -> int32_t {
            if (key != STRING_KEY_DEV_NAME && key != STRING_KEY_DEV_UDID) {
                return SOFTBUS_INVALID_PARAM;
            }
            const char *value = (key == STRING_KEY_DEV_NAME) ? "" : "1111222233334444";
            return strncpy_s(info, len, value, strlen(value)) == EOK ? SOFTBUS_OK : SOFTBUS_MEM_ERR;
        }));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceV2(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceName(testing::_)).WillByDefault(Return(SOFTBUS_OK));

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(LINK_STATUS_DOWN, WLAN_IF));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateLocalIp(LINK_STATUS_DOWN, USB_IF));

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapUpdateDevName001
 * @tc.desc: Test DiscCoapUpdateDevName getter failure and success branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapUpdateDevName001, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateDevName());

    ON_CALL(adapterMock, LnnGetLocalStrInfo(testing::_, testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, char *info, uint32_t len) -> int32_t {
            if (key != STRING_KEY_DEV_NAME) {
                return SOFTBUS_INVALID_PARAM;
            }
            return strncpy_s(info, len, "MyDevice", strlen("MyDevice")) == EOK ? SOFTBUS_OK : SOFTBUS_MEM_ERR;
        }));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceName(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateDevName());
}

/*
 * @tc.name: DiscCoapUpdateAccount001
 * @tc.desc: Test DiscCoapUpdateAccount getter failure and success branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapUpdateAccount001, TestSize.Level1)
{
    AdapterMock adapterMock;
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateAccount());

    ON_CALL(adapterMock, LnnGetLocalNum64Info(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int64_t *info) -> int32_t {
            if (key != NUM_KEY_ACCOUNT_LONG) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 9876543210L;
            return SOFTBUS_OK;
        }));
    ON_CALL(adapterMock, NSTACKX_RegisterDeviceHash(testing::_)).WillByDefault(Return(SOFTBUS_OK));
    EXPECT_NO_FATAL_FAILURE(DiscCoapUpdateAccount());
}

/*
 * @tc.name: DiscCoapNotification001
 * @tc.desc: Test OnNotificationReceived callback registered by DiscNstackxInit
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapNotification001, TestSize.Level1)
{
    AdapterMock adapterMock;
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    NSTACKX_NotificationConfig notification = {};
    EXPECT_NO_FATAL_FAILURE(adapterMock.InjectNotificationEvent(&notification));

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapLinkStatusInvalid001
 * @tc.desc: Test DiscCoapRecordLinkStatus and DiscCoapModifyNstackThread with invalid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapLinkStatusInvalid001, TestSize.Level1)
{
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    EXPECT_NO_FATAL_FAILURE(DiscCoapRecordLinkStatus(static_cast<LinkStatus>(LINK_STATUS_DOWN + 1), WLAN_IF));
    EXPECT_NO_FATAL_FAILURE(DiscCoapRecordLinkStatus(LINK_STATUS_UP, -1));
    EXPECT_NO_FATAL_FAILURE(DiscCoapRecordLinkStatus(LINK_STATUS_UP, MAX_IF + 1));

    EXPECT_NO_FATAL_FAILURE(DiscCoapModifyNstackThread(static_cast<LinkStatus>(LINK_STATUS_DOWN + 1), WLAN_IF));
    EXPECT_NO_FATAL_FAILURE(DiscCoapModifyNstackThread(LINK_STATUS_UP, -1));
    EXPECT_NO_FATAL_FAILURE(DiscCoapModifyNstackThread(LINK_STATUS_UP, MAX_IF + 1));

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapModifyNstackThread002
 * @tc.desc: Test DiscCoapModifyNstackThread when NSTACKX_ThreadInit succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapModifyNstackThread002, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, NSTACKX_ThreadInit()).WillByDefault(Return(SOFTBUS_OK));
    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);

    DiscCoapRecordLinkStatus(LINK_STATUS_UP, WLAN_IF);
    EXPECT_NO_FATAL_FAILURE(DiscCoapModifyNstackThread(LINK_STATUS_UP, WLAN_IF));

    DiscCoapRecordLinkStatus(LINK_STATUS_DOWN, WLAN_IF);
    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapSpliceDisplayName001
 * @tc.desc: Test nickname is spliced with hyphen when found device is a different account
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapSpliceDisplayName001, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, LnnIsDefaultOhosAccount()).WillByDefault(Return(false));
    ON_CALL(adapterMock, LnnGetLocalNum64Info(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int64_t *info) -> int32_t {
            if (key != NUM_KEY_ACCOUNT_LONG) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 1234567890L;
            return SOFTBUS_OK;
        }));

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_spliceInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo deviceInfo = {};
    ret = strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "CoapDevice");
    EXPECT_EQ(ret, EOK);
    deviceInfo.update = 1;
    deviceInfo.mode = DISCOVER_MODE;
    deviceInfo.discoveryType = NSTACKX_DISCOVERY_TYPE_ACTIVE;
    ret = strcpy_s(deviceInfo.reservedInfo, sizeof(deviceInfo.reservedInfo),
        "{\"bData\":\"{\\\"nickName\\\":\\\"Jane\\\"}\"}");
    EXPECT_EQ(ret, EOK);
    (void)memset_s(&g_spliceResultDevice, sizeof(DeviceInfo), 0, sizeof(DeviceInfo));
    adapterMock.InjectDeviceFoundEvent(&deviceInfo, 1);
    EXPECT_EQ(strncmp(g_spliceResultDevice.devName, "Jane", strlen("Jane")), 0);
    size_t devNameLen = strlen(g_spliceResultDevice.devName);
    EXPECT_GE(devNameLen, strlen("Jane") + strlen("CoapDevice"));
    EXPECT_EQ(strcmp(g_spliceResultDevice.devName + devNameLen - strlen("CoapDevice"), "CoapDevice"), 0);

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapSpliceDisplayName002
 * @tc.desc: Test nickname is dropped when found device is the same account
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapSpliceDisplayName002, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, LnnIsDefaultOhosAccount()).WillByDefault(Return(false));
    ON_CALL(adapterMock, LnnGetLocalNum64Info(testing::_, testing::_)).WillByDefault(testing::Invoke(
        [](InfoKey key, int64_t *info) -> int32_t {
            if (key != NUM_KEY_ACCOUNT_LONG) {
                return SOFTBUS_INVALID_PARAM;
            }
            *info = 1234567890L;
            return SOFTBUS_OK;
        }));

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_spliceInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo deviceInfo = {};
    ret = strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "CoapDevice");
    EXPECT_EQ(ret, EOK);
    deviceInfo.update = 1;
    deviceInfo.mode = DISCOVER_MODE;
    deviceInfo.discoveryType = NSTACKX_DISCOVERY_TYPE_ACTIVE;
    ret = strcpy_s(deviceInfo.reservedInfo, sizeof(deviceInfo.reservedInfo),
        "{\"bData\":\"{\\\"nickName\\\":\\\"Jane\\\"}\",\"hwAccountHashVal\":\"1234567890\"}");
    EXPECT_EQ(ret, EOK);
    (void)memset_s(&g_spliceResultDevice, sizeof(DeviceInfo), 0, sizeof(DeviceInfo));
    adapterMock.InjectDeviceFoundEvent(&deviceInfo, 1);
    EXPECT_STREQ(g_spliceResultDevice.devName, "CoapDevice");

    DiscNstackxDeinit();
}

/*
 * @tc.name: DiscCoapSpliceDisplayName003
 * @tc.desc: Test nickname path when local account getter fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscNstackxAdapterTest, DiscCoapSpliceDisplayName003, TestSize.Level1)
{
    AdapterMock adapterMock;
    ON_CALL(adapterMock, LnnIsDefaultOhosAccount()).WillByDefault(Return(false));

    int32_t ret = DiscNstackxInit();
    ASSERT_EQ(ret, SOFTBUS_OK);
    ret = DiscCoapRegisterCb(&g_spliceInnerCb);
    EXPECT_EQ(ret, SOFTBUS_OK);

    NSTACKX_DeviceInfo deviceInfo = {};
    ret = strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "{\"UDID\":\"abcde\"}");
    EXPECT_EQ(ret, EOK);
    ret = strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "CoapDevice");
    EXPECT_EQ(ret, EOK);
    deviceInfo.update = 1;
    deviceInfo.mode = DISCOVER_MODE;
    deviceInfo.discoveryType = NSTACKX_DISCOVERY_TYPE_ACTIVE;
    ret = strcpy_s(deviceInfo.reservedInfo, sizeof(deviceInfo.reservedInfo),
        "{\"bData\":\"{\\\"nickName\\\":\\\"Jane\\\"}\"}");
    EXPECT_EQ(ret, EOK);
    (void)memset_s(&g_spliceResultDevice, sizeof(DeviceInfo), 0, sizeof(DeviceInfo));
    adapterMock.InjectDeviceFoundEvent(&deviceInfo, 1);
    EXPECT_EQ(g_spliceResultDevice.devName[0], '\0');

    DiscNstackxDeinit();
}
} // namespace OHOS
