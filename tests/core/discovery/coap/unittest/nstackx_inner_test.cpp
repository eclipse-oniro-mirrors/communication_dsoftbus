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

/* This test target deliberately avoids softbus headers to prevent the
 * DeviceInfo type-name conflict between nstackx_ctrl's struct DeviceInfo
 * and softbus_common.h's typedef DeviceInfo. Only nstackx headers are
 * included so the nstackx DeviceInfo is used unambiguously. */

#include <gtest/gtest.h>
#include <securec.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>

#include "nstackx.h"
#include "nstackx_error.h"
#include "json_payload.h"
#include "nstackx_device.h"
#include "nstackx_device_remote.h"
#include "nstackx_dfinder_mgt_msg_log.h"
#include "coap_discover.h"

using namespace testing::ext;

/* NSTACKX_RegisterDevice (V1) is declared in nstackx.h with DFINDER_EXPORT.
 * It calls RegisterDeviceWithDeviceHash -> CheckLocalDeviceInfo, covering B8. */

namespace OHOS {

class NstackxInnerTest : public testing::Test {
public:
    NstackxInnerTest() {}
    ~NstackxInnerTest() {}
    static void SetUpTestCase(void) {}
    static void TearDownTestCase(void) {}
    void SetUp() override {}
    void TearDown() override {}
};

static int g_serviceDataCbCount = 0;
static char g_serviceDataSrcIp[NSTACKX_MAX_IP_STRING_LEN] = {0};
static uint32_t g_serviceDataLength = 0;

static void OnServiceDataReceivedTest(const NSTACKX_ReportServiceData *data)
{
    g_serviceDataCbCount++;
    (void)strcpy_s(g_serviceDataSrcIp, sizeof(g_serviceDataSrcIp), data->srcip);
    g_serviceDataLength = data->length;
}

/*
 * Builds a stack-allocated coap_pdu_t carrying the given payload, without
 * relying on coap_pdu_init/coap_add_data. HndPostServiceData only reads, via
 * coap_get_data: pdu->body_data and pdu->data; if body_data is NULL it uses
 * pdu->data with a length of used_size - (data - token). By pointing token at
 * the same buffer as data, used_size at len (and body_data NULL), coap_get_data
 * returns the full payload of @p len bytes. coap_pdu_get_mid reads pdu->mid,
 * and coap_pdu_set_code writes pdu->code.
 */
static void InitPduWithData(coap_pdu_t *pdu, coap_mid_t mid, uint8_t *payload, size_t len)
{
    (void)memset_s(pdu, sizeof(*pdu), 0, sizeof(*pdu));
    pdu->mid = mid;
    pdu->token = payload;
    pdu->data = payload;
    pdu->used_size = len;
}

/* Builds a stack coap_pdu_t with no payload: coap_get_data returns 0 (no data). */
static void InitEmptyPdu(coap_pdu_t *pdu, coap_mid_t mid)
{
    (void)memset_s(pdu, sizeof(*pdu), 0, sizeof(*pdu));
    pdu->mid = mid;
    pdu->token = nullptr;
    pdu->data = nullptr;
    pdu->used_size = 0;
    pdu->body_data = nullptr;
    pdu->body_length = 0;
    pdu->body_offset = 0;
    pdu->body_total = 0;
}

/* Builds a stack coap_pdu_t used as the response target (code gets written). */
static void InitResponsePdu(coap_pdu_t *rsp)
{
    (void)memset_s(rsp, sizeof(*rsp), 0, sizeof(*rsp));
}

/*
 * Initializes nstackx with the service-data callback and resets the global
 * callback observer. Every HndPostServiceData case (success or failure) relies
 * on the callback state to tell whether the receive path was reached: the
 * callback is only invoked on the full success path, so a zero count/length
 * means the call returned abnormally without reaching NotifyServiceDataReceived.
 */
static int32_t InitWithServiceDataCallback(void)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    param.onServiceDataReceived = OnServiceDataReceivedTest;
    if (NSTACKX_Init(&param) != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    g_serviceDataCbCount = 0;
    g_serviceDataLength = 0;
    g_serviceDataSrcIp[0] = '\0';
    return NSTACKX_EOK;
}

/*
 * @tc.name: NstackxParseServiceDiscoverVersion001
 * @tc.desc: ParseServiceDiscover with JSON missing/valid/too-long hicomversion,
 *           covering ParseDeviceJsonData version branches (B10 both, B11 both)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxParseServiceDiscoverVersion001, TestSize.Level1)
{
    DeviceInfo dev;
    char *remoteUrl = nullptr;

    /* B10 true: JSON without hicomversion -> version not found, return EOK */
    const char *jsonNoVer = "{\"deviceId\":\"id\",\"devicename\":\"name\",\"type\":0}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    int32_t ret = ParseServiceDiscover(reinterpret_cast<const uint8_t *>(jsonNoVer), &dev, &remoteUrl);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B10 false + B11 false: JSON with valid short hicomversion -> strcpy_s succeeds */
    const char *jsonVer = "{\"deviceId\":\"id\",\"devicename\":\"name\",\"type\":0,\"hicomversion\":\"1.0.0.0\"}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    ret = ParseServiceDiscover(reinterpret_cast<const uint8_t *>(jsonVer), &dev, &remoteUrl);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B11 true: JSON with 16-char hicomversion -> strcpy_s(dev->version,16,...) fails */
    const char *jsonLongVer =
        "{\"deviceId\":\"id\",\"devicename\":\"name\",\"type\":0,\"hicomversion\":\"0123456789abcdef\"}";
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    ret = ParseServiceDiscover(reinterpret_cast<const uint8_t *>(jsonLongVer), &dev, &remoteUrl);
    EXPECT_NE(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxSetReservedInfoVersion001
 * @tc.desc: SetReservedInfoFromDeviceInfo with empty/non-empty version (B12 both outcomes)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSetReservedInfoVersion001, TestSize.Level1)
{
    NSTACKX_DeviceInfo deviceList;
    DeviceInfo deviceInfo;
    (void)memset_s(&deviceList, sizeof(deviceList), 0, sizeof(deviceList));
    (void)memset_s(&deviceInfo, sizeof(deviceInfo), 0, sizeof(deviceInfo));
    (void)strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "testId");
    (void)strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "testName");
    (void)strcpy_s(deviceInfo.deviceHash, sizeof(deviceInfo.deviceHash), "hash");
    deviceInfo.netChannelInfo.wifiApInfo.af = AF_INET;
    uint32_t ip1 = htonl(0x7f000001);
    (void)memcpy_s(&deviceInfo.netChannelInfo.wifiApInfo.addr,
        sizeof(deviceInfo.netChannelInfo.wifiApInfo.addr), &ip1, sizeof(ip1));
    (void)strcpy_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), "{}");

    /* B12 true: empty version -> strlen==0 -> uses NSTACKX_DEFAULT_VER */
    int32_t ret = SetReservedInfoFromDeviceInfo(&deviceList, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B12 false: non-empty version -> uses deviceInfo->version */
    (void)strcpy_s(deviceInfo.version, sizeof(deviceInfo.version), "1.0.0.0");
    deviceInfo.netChannelInfo.wifiApInfo.af = AF_INET;
    (void)memset_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), 0, sizeof(deviceList.reservedInfo));
    (void)strcpy_s(deviceList.reservedInfo, sizeof(deviceList.reservedInfo), "{}");
    ret = SetReservedInfoFromDeviceInfo(&deviceList, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxGetNotifyDeviceInfoVersion001
 * @tc.desc: GetNotifyDeviceInfo with valid/non-terminated version (B14 both outcomes)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxGetNotifyDeviceInfoVersion001, TestSize.Level1)
{
    NSTACKX_DeviceInfo notifyDevice;
    DeviceInfo deviceInfo;
    (void)memset_s(&notifyDevice, sizeof(notifyDevice), 0, sizeof(notifyDevice));
    (void)memset_s(&deviceInfo, sizeof(deviceInfo), 0, sizeof(deviceInfo));
    (void)strcpy_s(deviceInfo.deviceId, sizeof(deviceInfo.deviceId), "testId");
    (void)strcpy_s(deviceInfo.deviceName, sizeof(deviceInfo.deviceName), "testName");
    (void)strcpy_s(deviceInfo.version, sizeof(deviceInfo.version), "1.0.0.0");
    deviceInfo.netChannelInfo.wifiApInfo.af = AF_INET;
    uint32_t ip2 = htonl(0x7f000001);
    (void)memcpy_s(&deviceInfo.netChannelInfo.wifiApInfo.addr,
        sizeof(deviceInfo.netChannelInfo.wifiApInfo.addr), &ip2, sizeof(ip2));

    /* B14 false: valid version -> strcpy_s succeeds */
    int32_t ret = GetNotifyDeviceInfo(&notifyDevice, &deviceInfo);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B14 true: version not null-terminated (16 non-null chars) -> strcpy_s fails */
    (void)memset_s(deviceInfo.version, sizeof(deviceInfo.version), 'a', sizeof(deviceInfo.version));
    deviceInfo.netChannelInfo.wifiApInfo.af = AF_INET;
    (void)memset_s(&notifyDevice, sizeof(notifyDevice), 0, sizeof(notifyDevice));
    ret = GetNotifyDeviceInfo(&notifyDevice, &deviceInfo);
    EXPECT_NE(ret, NSTACKX_EOK);
}

/*
 * @tc.name: NstackxDfinderMgtUnpackLogVersion001
 * @tc.desc: DFinderMgtUnpackLog with valid DeviceInfo (B17 success outcome)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxDfinderMgtUnpackLogVersion001, TestSize.Level1)
{
    DFinderSetMgtMsgLog(1);
    DeviceInfo dev;
    (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
    (void)strcpy_s(dev.deviceId, sizeof(dev.deviceId), "testId");
    (void)strcpy_s(dev.deviceName, sizeof(dev.deviceName), "testName");
    (void)strcpy_s(dev.version, sizeof(dev.version), "1.0.0.0");
    dev.deviceType = 14;
    dev.netChannelInfo.wifiApInfo.af = AF_INET;
    uint32_t ip3 = htonl(0x7f000001);
    (void)memcpy_s(&dev.netChannelInfo.wifiApInfo.addr,
        sizeof(dev.netChannelInfo.wifiApInfo.addr), &ip3, sizeof(ip3));
    DFinderMgtUnpackLog(&dev);
    DFinderSetMgtMsgLog(0);
    EXPECT_EQ(dev.deviceType, 14u);
    EXPECT_STREQ(dev.version, "1.0.0.0");
    DFinderSetMgtMsgLog(0);
}

/*
 * @tc.name: NstackxRegisterLocalDeviceVersionEof001
 * @tc.desc: NSTACKX_RegisterLocalDevice (V1) with non-terminated version,
 *           covering CheckLocalDeviceInfo !StringHasEOF(version) (B8)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxRegisterLocalDeviceVersionEof001, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    int32_t ret = NSTACKX_Init(&param);
    if (ret != NSTACKX_EOK) {
        GTEST_SKIP() << "NSTACKX_Init failed";
    }

    NSTACKX_LocalDeviceInfo info;
    (void)memset_s(&info, sizeof(info), 0, sizeof(info));
    (void)strcpy_s(info.deviceId, sizeof(info.deviceId), "testId");
    (void)strcpy_s(info.name, sizeof(info.name), "testName");
    (void)strcpy_s(info.networkIpAddr, sizeof(info.networkIpAddr), "192.168.1.1");
    (void)strcpy_s(info.networkName, sizeof(info.networkName), "wlan0");
    info.ifNums = 0;
    /* Fill version with 16 non-null chars (no terminator) -> StringHasEOF false */
    (void)memset_s(info.version, sizeof(info.version), 'a', sizeof(info.version));

    ret = NSTACKX_RegisterDevice(&info);
    EXPECT_NE(ret, NSTACKX_EOK);

    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxUpdateDeviceInfoInnerVersion001
 * @tc.desc: UpdateRemoteNodeByDeviceInfo twice with same IP different version,
 *           covering UpdateDeviceInfoInner strlen>0&&strcmp!=0 (B15 both)
 *           and strcpy_s(version) success/failure (B16 both)
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxUpdateDeviceInfoInnerVersion001, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    int32_t ret = NSTACKX_Init(&param);
    if (ret != NSTACKX_EOK) {
        GTEST_SKIP() << "NSTACKX_Init failed";
    }

    NSTACKX_InterfaceInfo ifInfo;
    (void)memset_s(&ifInfo, sizeof(ifInfo), 0, sizeof(ifInfo));
    (void)strcpy_s(ifInfo.networkName, sizeof(ifInfo.networkName), "wlan0");
    (void)strcpy_s(ifInfo.networkIpAddr, sizeof(ifInfo.networkIpAddr), "192.168.1.1");

    auto buildDev = [](DeviceInfo &dev, const char *version) {
        (void)memset_s(&dev, sizeof(dev), 0, sizeof(dev));
        (void)strcpy_s(dev.deviceId, sizeof(dev.deviceId), "remoteDev1");
        (void)strcpy_s(dev.deviceName, sizeof(dev.deviceName), "remoteName");
        dev.deviceType = 14;
        dev.netChannelInfo.wifiApInfo.af = AF_INET;
        uint32_t ip = htonl(0x7f000001);
        (void)memcpy_s(&dev.netChannelInfo.wifiApInfo.addr,
            sizeof(dev.netChannelInfo.wifiApInfo.addr), &ip, sizeof(ip));
        if (version != nullptr) {
            (void)strcpy_s(dev.version, sizeof(dev.version), version);
        }
    };

    DeviceInfo dev1;
    int8_t updated = 0;
    buildDev(dev1, "1.0.0.0");
    (void)UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev1, &updated);

    /* B15 true + B16 success: different version */
    DeviceInfo dev2;
    updated = 0;
    buildDev(dev2, "2.0.0.0");
    ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev2, &updated);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B15 false: same version */
    updated = 0;
    ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev2, &updated);
    EXPECT_EQ(ret, NSTACKX_EOK);

    /* B15 true + B16 failure: non-terminated version */
    DeviceInfo dev3;
    updated = 0;
    buildDev(dev3, nullptr);
    (void)memset_s(dev3.version, sizeof(dev3.version), 'a', sizeof(dev3.version));
    ret = UpdateRemoteNodeByDeviceInfo("remoteDev1", &ifInfo, &dev3, &updated);
    EXPECT_NE(ret, NSTACKX_EOK);

    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataInvalidParam001
 * @tc.desc: NSTACKX_SendServiceData rejects empty and invalid parameters
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataInvalidParam001, TestSize.Level1)
{
    EXPECT_LT(NSTACKX_SendServiceData(nullptr), NSTACKX_EOK);

    NSTACKX_ServiceDataParam data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    EXPECT_LT(NSTACKX_SendServiceData(&data), NSTACKX_EOK);

    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "invalid-ip");
    data.msg = reinterpret_cast<const uint8_t *>("data");
    data.length = 4;
    EXPECT_LT(NSTACKX_SendServiceData(&data), NSTACKX_EOK);
}

/*
 * @tc.name: NstackxSendServiceDataEmptyIfName002
 * @tc.desc: NSTACKX_SendServiceData rejects empty localNetworkName
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataEmptyIfName002, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataOverLongIfName003
 * @tc.desc: NSTACKX_SendServiceData rejects over-long localNetworkName
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataOverLongIfName003, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)memset_s(data.localNetworkName, sizeof(data.localNetworkName), 'a', sizeof(data.localNetworkName));
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataEmptyIp004
 * @tc.desc: NSTACKX_SendServiceData rejects empty remoteIp
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataEmptyIp004, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataOverLongIp005
 * @tc.desc: NSTACKX_SendServiceData rejects over-long remoteIp
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataOverLongIp005, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)memset_s(data.remoteIp, sizeof(data.remoteIp), 'a', sizeof(data.remoteIp));
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataNullMsg006
 * @tc.desc: NSTACKX_SendServiceData rejects null msg
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataNullMsg006, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = nullptr;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataZeroLength007
 * @tc.desc: NSTACKX_SendServiceData rejects zero length
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataZeroLength007, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = msgBuf;
    data.length = 0;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataOverLimitLength008
 * @tc.desc: NSTACKX_SendServiceData rejects length over NSTACKX_MAX_SERVICE_DATA_SEND_LEN
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataOverLimitLength008, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = msgBuf;
    data.length = NSTACKX_MAX_SERVICE_DATA_SEND_LEN + 1;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataInvalidIp009
 * @tc.desc: NSTACKX_SendServiceData rejects invalid remote ip
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataInvalidIp009, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "invalid-ip");
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EINVAL);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxSendServiceDataSuccess010
 * @tc.desc: NSTACKX_SendServiceData valid args reaches PostEvent success path,
 *           covering ServiceDataCtxCreate, SendServiceDataInner and FreeServiceDataCtx
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxSendServiceDataSuccess010, TestSize.Level1)
{
    NSTACKX_Parameter param;
    (void)memset_s(&param, sizeof(param), 0, sizeof(param));
    param.maxDeviceNum = NSTACKX_DEFAULT_DEVICE_NUM;
    if (NSTACKX_Init(&param) != NSTACKX_EOK || NSTACKX_ThreadInit() != NSTACKX_EOK) {
        NSTACKX_Deinit();
        GTEST_SKIP() << "NSTACKX init failed";
    }
    NSTACKX_ServiceDataParam data;
    uint8_t msgBuf[4] = {0};
    (void)memset_s(&data, sizeof(data), 0, sizeof(data));
    (void)strcpy_s(data.localNetworkName, sizeof(data.localNetworkName), "wlan0");
    (void)strcpy_s(data.remoteIp, sizeof(data.remoteIp), "192.168.1.1");
    data.msg = msgBuf;
    data.length = 4;
    EXPECT_EQ(NSTACKX_SendServiceData(&data), NSTACKX_EOK);
    usleep(100000);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataInvalidParam001
 * @tc.desc: HndPostServiceData rejects null request, null response and screen-off.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataInvalidParam001, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    coap_pdu_t req;
    coap_pdu_t rsp;
    uint8_t payload[] = {'a'};
    InitPduWithData(&req, 1, payload, sizeof(payload));
    InitResponsePdu(&rsp);

    /* request == NULL -> early return, callback not reached */
    HndPostServiceData(nullptr, nullptr, nullptr, nullptr, nullptr);
    EXPECT_EQ(g_serviceDataLength, 0u);

    /* response == NULL -> early return, callback not reached */
    HndPostServiceData(nullptr, nullptr, &req, nullptr, nullptr);
    EXPECT_EQ(g_serviceDataLength, 0u);

    /* screen off -> early return, callback not reached */
#ifdef DFINDER_SUPPORT_SET_SCREEN_STATUS
    SetScreenStatus(false);
    HndPostServiceData(nullptr, nullptr, &req, nullptr, &rsp);
    EXPECT_EQ(g_serviceDataLength, 0u);
    SetScreenStatus(true);
#endif
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataNoData002
 * @tc.desc: HndPostServiceData rejects empty payload (coap_get_data returns 0).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataNoData002, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    coap_pdu_t req;
    coap_pdu_t rsp;
    InitEmptyPdu(&req, 2);
    InitResponsePdu(&rsp);
    HndPostServiceData(nullptr, nullptr, &req, nullptr, &rsp); /* empty payload -> IncStatistics path */
    EXPECT_EQ(g_serviceDataLength, 0u);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataNoSession003
 * @tc.desc: HndPostServiceData rejects null session (remote addr unavailable).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataNoSession003, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    coap_pdu_t req;
    coap_pdu_t rsp;
    uint8_t payload[] = {'a', 'b', 'c', 'd'};
    InitPduWithData(&req, 3, payload, sizeof(payload));
    InitResponsePdu(&rsp);
    HndPostServiceData(nullptr, nullptr, &req, nullptr, &rsp); /* session == NULL -> IncStatistics path */
    EXPECT_EQ(g_serviceDataLength, 0u);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataSuccessIpv4_004
 * @tc.desc: HndPostServiceData IPv4 success path covering AF_INET, inet_ntop,
 *           strcpy_s and the NotifyServiceDataReceived callback.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataSuccessIpv4_004, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);

    coap_session_t session;
    (void)memset_s(&session, sizeof(session), 0, sizeof(session));
    session.addr_info.remote.size = sizeof(struct sockaddr_in);
    session.addr_info.remote.addr.sin.sin_family = AF_INET;
    session.addr_info.remote.addr.sin.sin_addr.s_addr = htonl(0x7f000001);

    coap_pdu_t req;
    coap_pdu_t rsp;
    uint8_t payload[] = {'s', 'e', 'r', 'v'};
    InitPduWithData(&req, 4, payload, sizeof(payload));
    InitResponsePdu(&rsp);

    HndPostServiceData(nullptr, &session, &req, nullptr, &rsp);

    EXPECT_EQ(g_serviceDataCbCount, 1);
    EXPECT_STREQ(g_serviceDataSrcIp, "127.0.0.1");
    EXPECT_EQ(g_serviceDataLength, sizeof(payload));
    EXPECT_EQ(coap_pdu_get_code(&rsp), COAP_RESPONSE_CODE_CREATED);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataSuccessIpv6_005
 * @tc.desc: HndPostServiceData IPv6 success path covering the AF_INET6 branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataSuccessIpv6_005, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);

    coap_session_t session;
    (void)memset_s(&session, sizeof(session), 0, sizeof(session));
    session.addr_info.remote.size = sizeof(struct sockaddr_in6);
    session.addr_info.remote.addr.sin6.sin6_family = AF_INET6;
    ASSERT_EQ(inet_pton(AF_INET6, "::1", &session.addr_info.remote.addr.sin6.sin6_addr), 1);

    coap_pdu_t req;
    coap_pdu_t rsp;
    uint8_t payload[] = {'v', '6'};
    InitPduWithData(&req, 5, payload, sizeof(payload));
    InitResponsePdu(&rsp);

    HndPostServiceData(nullptr, &session, &req, nullptr, &rsp);

    EXPECT_EQ(g_serviceDataCbCount, 1);
    EXPECT_STREQ(g_serviceDataSrcIp, "::1");
    EXPECT_EQ(g_serviceDataLength, sizeof(payload));
    EXPECT_EQ(coap_pdu_get_code(&rsp), COAP_RESPONSE_CODE_CREATED);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataInvalidFamily006
 * @tc.desc: HndPostServiceData rejects unsupported remote address family.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataInvalidFamily006, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    coap_session_t session;
    (void)memset_s(&session, sizeof(session), 0, sizeof(session));
    session.addr_info.remote.size = sizeof(struct sockaddr);
    session.addr_info.remote.addr.sa.sa_family = AF_UNIX;

    coap_pdu_t req;
    coap_pdu_t rsp;
    uint8_t payload[] = {'a', 'b'};
    InitPduWithData(&req, 6, payload, sizeof(payload));
    InitResponsePdu(&rsp);
    HndPostServiceData(nullptr, &session, &req, nullptr, &rsp); /* unsupported family -> IncStatistics path */
    EXPECT_EQ(g_serviceDataLength, 0u);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataOverSize007
 * @tc.desc: HndPostServiceData rejects payload larger than COAP_RXBUFFER_SIZE.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataOverSize007, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    static uint8_t payload[COAP_RXBUFFER_SIZE + 2];
    (void)memset_s(payload, sizeof(payload), 'x', sizeof(payload));
    coap_pdu_t req;
    coap_pdu_t rsp;
    InitPduWithData(&req, 7, payload, sizeof(payload));
    InitResponsePdu(&rsp);
    HndPostServiceData(nullptr, nullptr, &req, nullptr, &rsp); /* over-size -> IncStatistics path */
    EXPECT_EQ(g_serviceDataLength, 0u);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataZeroSize009
 * @tc.desc: HndPostServiceData rejects a zero-length payload. coap_get_data
 *           returns 1 (data != NULL) but the computed size is 0 because
 *           token == data and used_size == 0, hitting the size == 0 branch.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataZeroSize009, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);
    uint8_t payload[] = {'z'};
    coap_pdu_t req;
    coap_pdu_t rsp;
    (void)memset_s(&req, sizeof(req), 0, sizeof(req));
    req.mid = 9;
    req.token = payload;
    req.data = payload;
    req.used_size = 0;
    InitResponsePdu(&rsp);
    HndPostServiceData(nullptr, nullptr, &req, nullptr, &rsp); /* size == 0 -> IncStatistics path */
    EXPECT_EQ(g_serviceDataLength, 0u);
    NSTACKX_Deinit();
}

/*
 * @tc.name: NstackxHndPostServiceDataRepeatedMid008
 * @tc.desc: HndPostServiceData drops a repeated message id via RefreshMsgIdList.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(NstackxInnerTest, NstackxHndPostServiceDataRepeatedMid008, TestSize.Level1)
{
    ASSERT_EQ(InitWithServiceDataCallback(), NSTACKX_EOK);

    coap_session_t session;
    (void)memset_s(&session, sizeof(session), 0, sizeof(session));
    session.addr_info.remote.size = sizeof(struct sockaddr_in);
    session.addr_info.remote.addr.sin.sin_family = AF_INET;
    session.addr_info.remote.addr.sin.sin_addr.s_addr = htonl(0x7f000001);

    const uint8_t payload[] = {'r', 'p', 't'};
    for (int i = 0; i < 2; i++) {
        coap_pdu_t req;
        coap_pdu_t rsp;
        InitPduWithData(&req, 8, const_cast<uint8_t *>(payload), sizeof(payload));
        InitResponsePdu(&rsp);
        HndPostServiceData(nullptr, &session, &req, nullptr, &rsp);
    }
    /* first mid delivered once; second identical mid is dropped by RefreshMsgIdList */
    EXPECT_EQ(g_serviceDataCbCount, 1);
    EXPECT_EQ(g_serviceDataLength, sizeof(payload));
    NSTACKX_Deinit();
}

} // namespace OHOS
