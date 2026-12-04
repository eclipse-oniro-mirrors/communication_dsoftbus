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
#include <cstring>

#include "nstackx.h"
#include "nstackx_error.h"
#include "json_payload.h"
#include "nstackx_device.h"
#include "nstackx_device_remote.h"
#include "nstackx_dfinder_mgt_msg_log.h"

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
} // namespace OHOS
