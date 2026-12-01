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

#include <gtest/gtest.h>
#include <securec.h>
#include <unistd.h>

#include "disc_coap.h"
#include "disc_manager.h"
#include "disc_nstackx_adapter.h"
#include "disc_coap_mock.h"
#include "nstackx.h"
#include "nstackx_error.h"
#include "json_payload.h"
#include "nstackx_device.h"
#include "nstackx_device_remote.h"
#include "nstackx_dfinder_mgt_msg_log.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"

using namespace testing::ext;
using testing::Return;
namespace OHOS {

static constexpr uint32_t DDMP_CAPABILITY = 64;
static constexpr uint32_t OSD_CAPABILITY = 128;

static DiscoveryFuncInterface *g_discCoapFuncInterface = nullptr;

class DiscCoapTest : public testing::Test {
public:
    DiscCoapTest() { }
    ~DiscCoapTest() { }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override { }
    void TearDown() override { }
};

void DiscCoapTest::SetUpTestCase(void) { }

void DiscCoapTest::TearDownTestCase(void) { }

static DiscInnerCallback g_discInnerCb = { .OnDeviceFound = nullptr };

static PublishOption g_testPubOption = {
    .freq = LOW,
    .capabilityBitmap = { DDMP_CAPABILITY },
    .capabilityData = nullptr,
    .dataLen = 0,
    .ranging = false
};

static SubscribeOption g_testSubOption = { .freq = LOW,
    .isSameAccount = false,
    .isWakeRemote = false,
    .capabilityBitmap = { OSD_CAPABILITY },
    .capabilityData = nullptr,
    .dataLen = 0 };

/*
 * @tc.name: CoapPublish001
 * @tc.desc: Test DiscCoapPublish and DiscCoapUnpublish should return SOFTBUS_INVALID_PARAM when given nullptr,
 *           should return SOFTBUS_OK when given valid PublishOption
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapPublish001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    EXPECT_CALL(discCoapMock, LnnGetLocalNumInfo).WillRepeatedly(Return(SOFTBUS_OK));
    EXPECT_CALL(discCoapMock, LnnGetLocalStrInfoByIfnameIdx).WillRepeatedly(Return(SOFTBUS_INVALID_PARAM));

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);

    g_discCoapFuncInterface->LinkStatusChanged((LinkStatus)(-1), WLAN_IF);
    int32_t ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_PUBLISH_FAIL);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, USB_IF + 1);
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_PUBLISH_FAIL);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, WLAN_IF);
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_DOWN, WLAN_IF);
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_PUBLISH_FAIL);

    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapPublish002
 * @tc.desc: Test DiscCoapPublish and DiscCoapUnpublish should return SOFTBUS_INVALID_PARAM when given nullptr,
 *           should return SOFTBUS_OK when given valid PublishOption
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapPublish002, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    int32_t ret = g_discCoapFuncInterface->Publish(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = g_discCoapFuncInterface->Unpublish(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    g_testPubOption.capabilityBitmap[0] = (1 << APPROACH_CAPABILITY_BITMAP);
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_CANCEL_CAP_FAIL);

    g_testPubOption.capabilityBitmap[0] = DDMP_CAPABILITY;
    g_testPubOption.ranging = true;
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    g_testPubOption.ranging = false;
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapPublish003
 * @tc.desc: Test DiscCoapPublish and DiscCoapUnpublish should return
 *           SOFTBUS_INVALID_PARAM when given nullptr g_publishMgr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapPublish003, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    DiscoveryFuncInterface *tmp = DiscCoapInit(nullptr);
    EXPECT_EQ(tmp, nullptr);
    int32_t ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapPublish004
 * @tc.desc: Test DiscCoapPublish and DiscCoapUnpublish should return
 *           not SOFTBUS_OK when given invalid PublishOption.freq
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapPublish004, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);

    g_testPubOption.freq = LOW - 1;
    int32_t ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    g_testPubOption.freq = FREQ_BUTT + 1;
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_NE(ret, SOFTBUS_OK);

    g_testPubOption.freq = LOW;
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapPublish005
 * @tc.desc: Test DiscCoapPublish and DiscCoapUnpublish should return
 *           SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL when given NSTACKX_INIT_STATE_START g_nstackInitState,
 *           should not return SOFTBUS_OK when given capabilityBitmap {0} and NSTACKX_INIT_STATE_START g_nstackInitState
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapPublish005, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);

    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL);

    g_testPubOption.capabilityBitmap[0] = 0;
    ret = g_discCoapFuncInterface->Publish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->Unpublish(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
    g_testPubOption.capabilityBitmap[0] = DDMP_CAPABILITY;
}

/*
 * @tc.name: CoapStartScan001
 * @tc.desc: test DiscCoapStartScan and DiscCoapStopScan should return SOFTBUS_INVALID_PARAM when given nullptr,
 *           should return SOFTBUS_OK when given valid PublishOption
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartScan001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = g_discCoapFuncInterface->StartScan(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = g_discCoapFuncInterface->StopScan(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_testPubOption.ranging = true;
    ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    g_testPubOption.ranging = false;
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapStartScan002
 * @tc.desc: Test DiscCoapStartScan and DiscCoapStopScan should return
 *           SOFTBUS_INVALID_PARAM when given nullptr g_publishMgr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartScan002, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    DiscoveryFuncInterface *tmp = DiscCoapInit(nullptr);
    EXPECT_EQ(tmp, nullptr);
    int32_t ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapStartScan003
 * @tc.desc: Test DiscCoapStartScan and DiscCoapStopScan when should return
 *           SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL when given NSTACKX_INIT_STATE_START g_nstackInitState,
 *           should not return SOFTBUS_OK when given capabilityBitmap {0} and NSTACKX_INIT_STATE_START g_nstackInitState
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartScan003, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
    ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL);

    g_testPubOption.capabilityBitmap[0] = 0;
    ret = g_discCoapFuncInterface->StartScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_START_PUBLISH_FAIL);
    ret = g_discCoapFuncInterface->StopScan(&g_testPubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_REGISTER_CAP_FAIL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
    g_testPubOption.capabilityBitmap[0] = DDMP_CAPABILITY;
}

/*
 * @tc.name: CoapStartAdvertise001
 * @tc.desc: Test DiscCoapStartAdvertise and DiscCoapStopAdvertise
 *           should return SOFTBUS_INVALID_PARAM when given nullptr,
 *           should return SOFTBUS_OK when given valid SubscribeOption
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartAdvertise001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    int32_t ret = g_discCoapFuncInterface->StartAdvertise(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = g_discCoapFuncInterface->StopAdvertise(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_DOWN, 0);
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapStartAdvertise002
 * @tc.desc: Test DiscCoapStartAdvertise and DiscCoapStopAdvertise should return
 *           SOFTBUS_INVALID_PARAM when given nullptr g_publishMgr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartAdvertise002, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    DiscoveryFuncInterface *tmp = DiscCoapInit(nullptr);
    EXPECT_EQ(tmp, nullptr);
    int32_t ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapStartAdvertise003
 * @tc.desc: Test DiscCoapStartAdvertise and DiscCoapStopAdvertise should return
 *           not SOFTBUS_OK when given invalid SubscribeOption.freq,
 *           should return not SOFTBUS_OK when given invalid SubscribeOption.freq
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartAdvertise003, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);

    g_testSubOption.freq = LOW - 1;
    int32_t ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    g_testSubOption.freq = FREQ_BUTT + 1;
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_NE(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_NE(ret, SOFTBUS_OK);

    g_testSubOption.freq = LOW;
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapStartAdvertise004
 * @tc.desc: Test DiscCoapStartAdvertise and DiscCoapStopAdvertise should return
 *           SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL when given NSTACKX_INIT_STATE_START g_nstackInitState,
 *           should return SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL when given capabilityBitmap {0} and
 *           NSTACKX_INIT_STATE_START g_nstackInitState
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapStartAdvertise004, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);

    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL);

    g_testSubOption.capabilityBitmap[0] = 0;
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
    g_testSubOption.capabilityBitmap[0] = OSD_CAPABILITY;
}

/*
 * @tc.name: CoapSubscribe001
 * @tc.desc: test DiscCoapSubscribe and DiscCoapUnsubscribe should return SOFTBUS_INVALID_PARAM when given nullptr,
 *           should return SOFTBUS_OK when given valid SubscribeOption
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapSubscribe001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = g_discCoapFuncInterface->Subscribe(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = g_discCoapFuncInterface->Unsubscribe(nullptr);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = g_discCoapFuncInterface->Subscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unsubscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapSubscribe002
 * @tc.desc: Test DiscCoapSubscribe and DiscCoapUnsubscribe should return
 *           SOFTBUS_INVALID_PARAM when given nullptr g_publishMgr
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapSubscribe002, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    DiscoveryFuncInterface *tmp = DiscCoapInit(nullptr);
    EXPECT_EQ(tmp, nullptr);
    int32_t ret = g_discCoapFuncInterface->Subscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);
    ret = g_discCoapFuncInterface->Unsubscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_LOCK_ERR);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapSubscribe003
 * @tc.desc: Test DiscCoapSubscribe and DiscCoapUnsubscribe should return
 *           SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL when given NSTACKX_INIT_STATE_START g_nstackInitState,
 *           should return SOFTBUS_OK when given capabilityBitmap {0} and NSTACKX_INIT_STATE_START g_nstackInitState
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, CoapSubscribe003, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    int32_t ret = DiscNstackxInit();
    EXPECT_EQ(ret, SOFTBUS_OK);

    ret = g_discCoapFuncInterface->Subscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unsubscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscNstackxDeinit();
    ret = g_discCoapFuncInterface->Subscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL);
    ret = g_discCoapFuncInterface->Unsubscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_SET_FILTER_CAP_FAIL);

    g_testSubOption.capabilityBitmap[0] = 0;
    ret = g_discCoapFuncInterface->Subscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->Unsubscribe(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
    g_testSubOption.capabilityBitmap[0] = OSD_CAPABILITY;
}

/*
 * @tc.name: CoapLinkStatusChanged001
 * @tc.desc: Test DiscCoapLinkStatusChanged should return SOFTBUS_OK when given LINK_STATUS_UP,
 *           should return SOFTBUS_OK when given LINK_STATUS_DOWN LinkStatus
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, testCoapLinkStatusChanged001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    int32_t ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_DOWN, 0);
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_COAP_STOP_DISCOVER_FAIL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: CoapUpdateLocalDevInfo001
 * @tc.desc: Test DiscCoapUpdateLocalDevInfo should return SOFTBUS_OK when given TYPE_LOCAL_DEVICE_NAME,
 *           should return SOFTBUS_OK when given TYPE_ACCOUNT InfoTypeChanged
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, testCoapUpdateLocalDevInfo001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, 0);
    int32_t ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_discCoapFuncInterface->UpdateLocalDeviceInfo(TYPE_LOCAL_DEVICE_NAME);
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    g_discCoapFuncInterface->UpdateLocalDeviceInfo(TYPE_ACCOUNT);
    ret = g_discCoapFuncInterface->StartAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);
    ret = g_discCoapFuncInterface->StopAdvertise(&g_testSubOption);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}


/*
 * @tc.name: CoapUpdateLocalIp001
 * @tc.desc: Test DiscCoapUpdateLocalIp should set local device info and
 *           reach SetLocalLinkInfo on link status change
 * @tc.type: FUNC
 * @tc.require:
 */

HWTEST_F(DiscCoapTest, CoapUpdateLocalIp001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();
    EXPECT_CALL(discCoapMock, LnnGetLocalNumInfo(NUM_KEY_DEV_TYPE_ID, testing::_))
        .Times(2)
        .WillRepeatedly(DiscCoapMock::ActionOfLnnGetLocalNumInfo);
    EXPECT_CALL(discCoapMock, LnnGetLocalStrInfoByIfnameIdx)
        .Times(testing::AtLeast(1))
        .WillRepeatedly(DiscCoapMock::ActionOfLnnGetLocalStrInfoByIfnameIdx);

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);

    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, WLAN_IF);
    g_discCoapFuncInterface->LinkStatusChanged(LINK_STATUS_UP, WLAN_IF);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: NstackxRegisterDeviceV2VersionNull001
 * @tc.desc: NSTACKX_RegisterDeviceV2 returns NSTACKX_EINVAL when version is NULL,
 *           covering the version==NULL failure branch in RegisterDeviceWithType
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxRegisterDeviceV2VersionNull001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();
    EXPECT_CALL(discCoapMock, LnnGetLocalNumInfo(NUM_KEY_DEV_TYPE_ID, testing::_))
        .WillRepeatedly(DiscCoapMock::ActionOfLnnGetLocalNumInfo);

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);

    static NSTACKX_InterfaceInfo ifInfo;
    (void)memset_s(&ifInfo, sizeof(ifInfo), 0, sizeof(ifInfo));
    (void)strcpy_s(ifInfo.networkName, sizeof(ifInfo.networkName), "wlan0");
    (void)strcpy_s(ifInfo.networkIpAddr, sizeof(ifInfo.networkIpAddr), "192.168.1.1");
    NSTACKX_LocalDeviceInfoV2 info = {
        .name = "testName",
        .deviceId = "testDeviceId",
        .version = nullptr,
        .localIfInfo = &ifInfo,
        .ifNums = 1,
        .deviceType = 0,
        .deviceHash = 0,
        .hasDeviceHash = true,
        .businessType = 0,
    };
    int32_t ret = NSTACKX_RegisterDeviceV2(&info);
    EXPECT_EQ(ret, NSTACKX_EINVAL);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: NstackxRegisterDeviceV2VersionTooLong001
 * @tc.desc: NSTACKX_RegisterDeviceV2 fails when version length >= NSTACKX_MAX_HICOM_VERSION(16),
 *           covering RegisterStrFieldValidate len>=maxlen failure branch and/or
 *           CopyDeviceInfoV2 strcpy_s failure branch
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxRegisterDeviceV2VersionTooLong001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();
    EXPECT_CALL(discCoapMock, LnnGetLocalNumInfo(NUM_KEY_DEV_TYPE_ID, testing::_))
        .WillRepeatedly(DiscCoapMock::ActionOfLnnGetLocalNumInfo);

    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);

    static NSTACKX_InterfaceInfo ifInfo;
    (void)memset_s(&ifInfo, sizeof(ifInfo), 0, sizeof(ifInfo));
    (void)strcpy_s(ifInfo.networkName, sizeof(ifInfo.networkName), "wlan0");
    (void)strcpy_s(ifInfo.networkIpAddr, sizeof(ifInfo.networkIpAddr), "192.168.1.1");
    /* NSTACKX_MAX_HICOM_VERSION = 16; a 16-char version triggers len >= maxlen */
    NSTACKX_LocalDeviceInfoV2 info = {
        .name = "testName",
        .deviceId = "testDeviceId",
        .version = "0123456789abcdef",
        .localIfInfo = &ifInfo,
        .ifNums = 1,
        .deviceType = 0,
        .deviceHash = 0,
        .hasDeviceHash = true,
        .businessType = 0,
    };
    int32_t ret = NSTACKX_RegisterDeviceV2(&info);
    EXPECT_NE(ret, NSTACKX_EOK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}

/*
 * @tc.name: NstackxParseServiceDiscoverVersion001
 * @tc.desc: ParseServiceDiscover with JSON missing/valid/too-long hicomversion,
 *           covering ParseDeviceJsonData version branches (B10 both outcomes, B11 both outcomes)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxParseServiceDiscoverVersion001, TestSize.Level1)
{
    DeviceInfo dev;
    char *remoteUrl = nullptr;

    /* B10 true: JSON without hicomversion → !cJSON_IsString||!strlen true, return EOK */
    const char *jsonNoVer = "{\"deviceId\":\"id\",\"deviceName\":\"name\",\"type\":0}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    int32_t ret = ParseServiceDiscover((const uint8_t *)jsonNoVer, strlen(jsonNoVer), &dev, &remoteUrl);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B10 false + B11 false: JSON with valid short hicomversion → strcpy_s succeeds */
    const char *jsonVer = "{\"deviceId\":\"id\",\"deviceName\":\"name\",\"type\":0,\"hicomversion\":\"1.0.0.0\"}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    ret = ParseServiceDiscover((const uint8_t *)jsonVer, strlen(jsonVer), &dev, &remoteUrl);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B11 true: JSON with 16-char hicomversion → strcpy_s(dev->version,16,...) fails */
    const char *jsonLongVer =
        "{\"deviceId\":\"id\",\"deviceName\":\"name\",\"type\":0,\"hicomversion\":\"0123456789abcdef\"}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    ret = ParseServiceDiscover((const uint8_t *)jsonLongVer, strlen(jsonLongVer), &dev, &remoteUrl);
    EXPECT_NE(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxSetReservedInfoVersion001
 * @tc.desc: SetReservedInfoFromDeviceInfo with empty/non-empty version,
 *           covering ternary strlen==0 both outcomes (B12)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxSetReservedInfoVersion001, TestSize.Level1)
{
    NSTACKX_DeviceInfo deviceList;
    DeviceInfo deviceInfo;
    (void)memset_s(&deviceList, sizeof(deviceList), 0, sizeof(deviceList));
    (void)memset_s(&deviceInfo, sizeof(deviceInfo), 0, sizeof(deviceInfo));
    (void)strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "testId");
    (void)strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "testName");
    (void)strcpy_s(deviceInfo.deviceHash, sizeof(deviceInfo.deviceHash), "hash");
    (void)strcpy_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), "{}");

    /* B12 true: empty version → strlen==0 → uses NSTACKX_DEFAULT_VER */
    int32_t ret = SetReservedInfoFromDeviceInfo(&deviceList, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B12 false: non-empty version → uses deviceInfo->version */
    (void)strcpy_s(deviceInfo.version, sizeof(deviceInfo.version), "1.0.0.0");
    (void)memset_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), 0, sizeof(deviceList.reservedInfo));
    (void)strcpy_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), "{}");
    ret = SetReservedInfoFromDeviceInfo(&deviceList, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxGetNotifyDeviceInfoVersion001
 * @tc.desc: GetNotifyDeviceInfo with valid/non-terminated version,
 *           covering strcpy_s(version) success and failure (B14 both outcomes)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxGetNotifyDeviceInfoVersion001, TestSize.Level1)
{
    NSTACKX_DeviceInfo notifyDevice;
    DeviceInfo deviceInfo;
    (void)memset_s(&notifyDevice, sizeof(notifyDevice), 0, sizeof(notifyDevice));
    (void)memset_s(&deviceInfo, sizeof(deviceInfo), 0, sizeof(deviceInfo));
    (void)strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "testId");
    (void)strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "testName");
    (void)strcpy_s(deviceInfo.version, sizeof(deviceInfo.version), "1.0.0.0");

    /* B14 false: valid version → strcpy_s succeeds */
    int32_t ret = GetNotifyDeviceInfo(&notifyDevice, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B14 true: version not null-terminated (16 non-null chars) → strcpy_s fails */
    (void)memset_s(deviceInfo.version, sizeof(deviceInfo.version), 'a', sizeof(deviceInfo.version));
    (void)memset_s(&notifyDevice, sizeof(notifyDevice), 0, sizeof(notifyDevice));
    ret = GetNotifyDeviceInfo(&notifyDevice, &deviceInfo);
    EXPECT_NE(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxDfinderMgtUnpackLogVersion001
 * @tc.desc: DFinderMgtUnpackLog with valid DeviceInfo exercises UnpackLogToStr,
 *           covering DUMP_MSG_ADD_CHECK version line success outcome (B17 success)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxDfinderMgtUnpackLogVersion001, TestSize.Level1)
{
    DFinderSetMgtMsgLog(1);
    DeviceInfo dev;
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    (void)strcpy_s(dev.deviceId, sizeof(dev.deviceId), "testId");
    (void)strcpy_s(dev.deviceName, sizeof(dev.deviceName), "testName");
    (void)strcpy_s(dev.version, sizeof(dev.version), "1.0.0.0");
    dev.deviceType = 14;
    DFinderMgtUnpackLog(&dev);
    DFinderSetMgtMsgLog(0);
    SUCCEED();
}

/*
 * @tc.name: NstackxRegisterDeviceV2NoThreadVersionTooLong001
 * @tc.desc: NSTACKX_RegisterDeviceV2 with too-long version when thread is not initialized,
 *           covering CopyDeviceInfoV2 strcpy_s(version) failure (B7 failure outcome).
 *           Requires NSTACKX_Init without NSTACKX_ThreadInit so RegisterDeviceWithType
 *           takes the direct RegisterLocalDeviceV2 path.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxRegisterDeviceV2NoThreadVersionTooLong001, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    int32_t ret = NSTACKX_Init(&param);
    if (ret != NSTACKX_EOK) {
        GTEST_SKIP() << "NSTACKX_Init failed, skipping B7 coverage";
    }

    static NSTACKX_InterfaceInfo ifInfo;
    (void)memset_s(&ifInfo, sizeof(ifInfo), 0, sizeof(ifInfo));
    (void)strcpy_s(ifInfo.networkName, sizeof(ifInfo.networkName), "wlan0");
    (void)strcpy_s(ifInfo.networkIpAddr, sizeof(ifInfo.networkIpAddr), "192.168.1.1");
    /* 16-char version: CopyDeviceInfoV2 strcpy_s(dest,16,src) fails */
    NSTACKX_LocalDeviceInfoV2 info = {
        .name = "testName",
        .deviceId = "testDeviceId",
        .version = "0123456789abcdef",
        .localIfInfo = &ifInfo,
        .ifNums = 1,
        .deviceType = 0,
        .deviceHash = 0,
        .hasDeviceHash = true,
        .businessType = 0,
    };
    ret = NSTACKX_RegisterDeviceV2(&info);
    EXPECT_NE(ret, NSTACKX_EOK);

    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxUpdateDeviceInfoInnerVersion001
 * @tc.desc: UpdateRemoteNodeByDeviceInfo twice with same IP but different version,
 *           covering UpdateDeviceInfoInner strlen>0&&strcmp!=0 (B15 both outcomes)
 *           and strcpy_s(version) success/failure (B16 both outcomes)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(DiscCoapTest, NstackxUpdateDeviceInfoInnerVersion001, TestSize.Level1)
{
    DiscCoapMock discCoapMock;
    discCoapMock.SetupSuccessStub();
    EXPECT_CALL(discCoapMock, LnnGetLocalNumInfo(NUM_KEY_DEV_TYPE_ID, testing::_))
        .WillRepeatedly(DiscCoapMock::ActionOfLnnGetLocalNumInfo);
    g_discCoapFuncInterface = DiscCoapInit(&g_discInnerCb);
    ASSERT_NE(g_discCoapFuncInterface, nullptr);

    NSTACKX_InterfaceInfo ifInfo;
    (void)memset_s(&ifInfo, sizeof(ifInfo), 0, sizeof(ifInfo));
    (void)strcpy_s(ifInfo.networkName, sizeof(ifInfo.networkName), "wlan0");
    (void)strcpy_s(ifInfo.networkIpAddr, sizeof(ifInfo.networkIpAddr), "192.168.1.1");

    /* Helper: build DeviceInfo with given version, same IP (af+addr) so
     * FindRemoteNodeByRemoteIp matches the existing node on 2nd+ call */
    auto buildDev = [](DeviceInfo &dev, const char *version) {
        (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
        (void)strcpy_s(dev.deviceId, sizeof(dev.deviceId), "remoteDev1");
        (void)strcpy_s(dev.deviceName, sizeof(dev.deviceName), "remoteName");
        dev.deviceType = 14;
        dev.netChannelInfo.wifiApInfo.af = AF_INET;
        uint32_t ip = htonl(0x7f000001); /* 127.0.0.1 */
        (void)memcpy_s(&dev.netChannelInfo.wifiApInfo.addr,
            sizeof(dev.netChannelInfo.wifiApInfo.addr), &ip, sizeof(ip));
        if (version != nullptr) {
            (void)strcpy_s(dev.version, sizeof(dev.version), version);
        }
    };

    DeviceInfo dev1;
    int8_t updated = 0;
    /* 1st call: creates remote node with version "1.0.0.0" */
    buildDev(dev1, "1.0.0.0");
    (void)UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev1, &updated);

    /* 2nd call: same IP, different version "2.0.0.0" → B15 true, B16 success */
    DeviceInfo dev2;
    updated = 0;
    buildDev(dev2, "2.0.0.0");
    int32_t ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev2, &updated);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* 3rd call: same version "2.0.0.0" → B15 false (strcmp==0) */
    updated = 0;
    ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev2, &updated);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* 4th call: non-terminated version (16 non-null chars) → B15 true, B16 failure */
    DeviceInfo dev3;
    updated = 0;
    buildDev(dev3, nullptr);
    (void)memset_s(dev3.version, sizeof(dev3.version), 'a', sizeof(dev3.version));
    ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev3, &updated);
    EXPECT_NE(ret, NSTACKX_EOK);

    DiscCoapDeinit();
    g_discCoapFuncInterface = nullptr;
}
} // namespace OHOS