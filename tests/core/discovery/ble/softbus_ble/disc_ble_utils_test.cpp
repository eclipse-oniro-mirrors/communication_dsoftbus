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

#include <gtest/gtest.h>
#include <securec.h>

#include "bus_center_manager.h"
#include "disc_ble_constant.h"
#include "disc_ble_utils.h"
#include "disc_log.h"
#include "lnn_device_info_struct.h"
#include "softbus_adapter_crypto.h"
#include "softbus_broadcast_type.h"
#include "softbus_error_code.h"

static uint8_t g_vaildAdvData[] = { 0x04, 0x05, 0x10, 0x00, 0x00, 0x02, 0x00, 0x18, 0xE8, 0x31, 0xF7, 0x63, 0x0B, 0x76,
    0x19, 0xAE, 0x21, 0x0E, 0x56, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E};
static uint8_t g_vaildRspData[] = { 0x0F, 0x43, 0x01, 0xAA, 0x00, 0x61, 0x01, 0x3A, 0x4D, 0x79, 0x20, 0x44, 0x65, 0x76,
    0x69, 0x63, 0x65, 0x00, 0x77, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 };

static uint8_t g_invalidAdvData[] = { 0x00, 0x00 };
static uint8_t g_invalidRspData[] = { 0x00, 0x00 };

using namespace testing::ext;

static char g_testDevUdid[128] = {0};
static char g_testDevType[128] = {0};
static uint8_t g_testAccountHash[SHA_256_HASH_LEN] = {0};

extern "C" int32_t LnnSetLocalStrInfo(InfoKey key, const char *info)
{
    if (info == nullptr) {
        return SOFTBUS_INVALID_PARAM;
    }
    switch (key) {
        case STRING_KEY_DEV_UDID:
            return strncpy_s(g_testDevUdid, sizeof(g_testDevUdid), info, strlen(info)) == EOK ?
                SOFTBUS_OK : SOFTBUS_MEM_ERR;
        case STRING_KEY_DEV_TYPE:
            return strncpy_s(g_testDevType, sizeof(g_testDevType), info, strlen(info)) == EOK ?
                SOFTBUS_OK : SOFTBUS_MEM_ERR;
        default:
            return SOFTBUS_INVALID_PARAM;
    }
}

extern "C" int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    if (info == nullptr || len == 0) {
        return SOFTBUS_INVALID_PARAM;
    }
    switch (key) {
        case STRING_KEY_DEV_UDID:
            if (g_testDevUdid[0] == '\0') {
                return SOFTBUS_INVALID_PARAM;
            }
            return strncpy_s(info, len, g_testDevUdid, strlen(g_testDevUdid)) == EOK ?
                SOFTBUS_OK : SOFTBUS_MEM_ERR;
        case STRING_KEY_DEV_TYPE:
            if (g_testDevType[0] == '\0') {
                return SOFTBUS_INVALID_PARAM;
            }
            return strncpy_s(info, len, g_testDevType, strlen(g_testDevType)) == EOK ?
                SOFTBUS_OK : SOFTBUS_MEM_ERR;
        default:
            return SOFTBUS_INVALID_PARAM;
    }
}

extern "C" int32_t LnnSetLocalByteInfo(InfoKey key, const uint8_t *info, uint32_t len)
{
    if (info == nullptr || len != SHA_256_HASH_LEN) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (key == BYTE_KEY_ACCOUNT_HASH) {
        return memcpy_s(g_testAccountHash, sizeof(g_testAccountHash), info, len) == EOK ?
            SOFTBUS_OK : SOFTBUS_MEM_ERR;
    }
    return SOFTBUS_INVALID_PARAM;
}

extern "C" int32_t LnnGetLocalByteInfo(InfoKey key, uint8_t *info, uint32_t len)
{
    if (info == nullptr || len < SHA_256_HASH_LEN) {
        return SOFTBUS_INVALID_PARAM;
    }
    if (key == BYTE_KEY_ACCOUNT_HASH) {
        return memcpy_s(info, len, g_testAccountHash, SHA_256_HASH_LEN) == EOK ?
            SOFTBUS_OK : SOFTBUS_MEM_ERR;
    }
    return SOFTBUS_INVALID_PARAM;
}

namespace OHOS {
class DiscBleUtilsTest : public testing::Test {
public:
    DiscBleUtilsTest() { }
    ~DiscBleUtilsTest() { }
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp() override
    {
        /* reset the ledger test doubles so every case starts from a clean state */
        EXPECT_EQ(memset_s(g_testDevUdid, sizeof(g_testDevUdid), 0, sizeof(g_testDevUdid)), EOK);
        EXPECT_EQ(memset_s(g_testDevType, sizeof(g_testDevType), 0, sizeof(g_testDevType)), EOK);
        EXPECT_EQ(memset_s(g_testAccountHash, sizeof(g_testAccountHash), 0, sizeof(g_testAccountHash)), EOK);
    }
    void TearDown() override { }
};
void DiscBleUtilsTest::SetUpTestCase(void) { }

void DiscBleUtilsTest::TearDownTestCase(void) { }

/*
 * @tc.name: CheckBitMapEmptyTest_001
 * @tc.desc: Test CheckBitMapEmpty should return true when all capBitMap are 0
 * @tc.type: FUNC
 * @tc.require:Check bitMap is empty
 */
HWTEST_F(DiscBleUtilsTest, CheckBitMapEmptyTest_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckBitMapEmptyTest_001, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;

    bool ret = CheckBitMapEmpty(info.capabilityBitmapNum, info.capabilityBitmap);
    EXPECT_TRUE(ret);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckBitMapEmptyTest_001, End");
}

/*
 * @tc.name: CheckBitMapEmptyTest_002
 * @tc.desc: Test CheckBitMapEmpty should return false when capBitMap is not 0
 * @tc.type: FUNC
 * @tc.require:Check bitMap is not empty
 */
HWTEST_F(DiscBleUtilsTest, CheckBitMapEmptyTest_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckBitMapEmptyTest_002, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = INT32_MAX_BIT_NUM;
    SetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);

    bool ret = CheckBitMapEmpty(info.capabilityBitmapNum, info.capabilityBitmap);
    EXPECT_FALSE(ret);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckBitMapEmptyTest_002, End");
}

/*
 * @tc.name: CheckCapBitMapExistTest_001
 * @tc.desc: Test CheckCapBitMapExist should return false when pos greater than or equal to capBitMapNum
 * @tc.type: FUNC
 * @tc.require:Check cap bitMap pos is invaild
 */
HWTEST_F(DiscBleUtilsTest, CheckCapBitMapExistTest_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_001, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = info.capabilityBitmapNum * INT32_MAX_BIT_NUM;

    bool ret = CheckCapBitMapExist(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    EXPECT_FALSE(ret);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_001, End");
}

/*
 * @tc.name: CheckCapBitMapExistTest_002
 * @tc.desc: Test CheckCapBitMapExist should return false when capBitMap is all 0
 * @tc.type: FUNC
 * @tc.require:Check cap bitMap not exist
 */
HWTEST_F(DiscBleUtilsTest, CheckCapBitMapExistTest_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_002, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = INT32_MAX_BIT_NUM;

    bool ret = CheckCapBitMapExist(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    EXPECT_FALSE(ret);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_002, End");
}

/*
 * @tc.name: CheckCapBitMapExistTest_003
 * @tc.desc: Test CheckCapBitMapExist should return true when the pos offset in capBitMap is 1
 * @tc.type: FUNC
 * @tc.require:Check cap bitMap pos offset exist
 */
HWTEST_F(DiscBleUtilsTest, CheckCapBitMapExistTest_003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_003, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = INT32_MAX_BIT_NUM;
    SetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);

    bool ret = CheckCapBitMapExist(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    EXPECT_TRUE(ret);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, CheckCapBitMapExistTest_003, End");
}

/*
 * @tc.name: SetCapBitMapPosTest_001
 * @tc.desc: Test SetCapBitMapPos should failed when pos greater than or equal to capBitMapNum
 * @tc.type: FUNC
 * @tc.require:Set cap bitMap pos is invaild
 */
HWTEST_F(DiscBleUtilsTest, SetCapBitMapPosTest_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, SetCapBitMapPosTest_001, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = info.capabilityBitmapNum * INT32_MAX_BIT_NUM;
    SetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);

    for (int32_t i = 0; i < info.capabilityBitmapNum; i++) {
        EXPECT_EQ(info.capabilityBitmap[i], 0x0);
    }

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, SetCapBitMapPosTest_001, End");
}

/*
 * @tc.name: SetCapBitMapPosTest_002
 * @tc.desc: Test SetCapBitMapPos should success when set cap bit map at pos offset
 * @tc.type: FUNC
 * @tc.require:Set cap bitMap at pos offset success
 */
HWTEST_F(DiscBleUtilsTest, SetCapBitMapPosTest_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, SetCapBitMapPosTest_002, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = INT32_MAX_BIT_NUM;

    SetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    for (int32_t i = 0; i < info.capabilityBitmapNum; i++) {
        if (i == (pos / INT32_MAX_BIT_NUM)) {
            EXPECT_EQ(info.capabilityBitmap[i], 0x1);
        } else {
            EXPECT_EQ(info.capabilityBitmap[i], 0x0);
        }
    }

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, SetCapBitMapPosTest_002, End");
}

/*
 * @tc.name: UnsetCapBitMapPosTest_001
 * @tc.desc: Test UnsetCapBitMapPos should failed when pos greater than or equal to capBitMapNum
 * @tc.type: FUNC
 * @tc.require:Unset cap bitMap pos is invaild
 */
HWTEST_F(DiscBleUtilsTest, UnsetCapBitMapPosTest_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, UnsetCapBitMapPosTest_001, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = info.capabilityBitmapNum * INT32_MAX_BIT_NUM;

    UnsetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    for (int32_t i = 0; i < info.capabilityBitmapNum; i++) {
        EXPECT_EQ(info.capabilityBitmap[i], 0x0);
    }

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, UnsetCapBitMapPosTest_001, End");
}

/*
 * @tc.name: UnsetCapBitMapPosTest_002
 * @tc.desc: Test UnsetCapBitMapPos should success when SetCapBitMapPos is successfully set at the pos offset,
 *           UnsetCapBitMapPos successfully unset the pos offset
 * @tc.type: FUNC
 * @tc.require:Unset cap bitMap success at pos offset
 */
HWTEST_F(DiscBleUtilsTest, UnsetCapBitMapPosTest_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, UnsetCapBitMapPosTest_002, Start");

    DeviceInfo info = { { 0 } };
    info.capabilityBitmapNum = DISC_MAX_CAPABILITY_NUM;
    uint32_t pos = INT32_MAX_BIT_NUM;

    SetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    for (int32_t i = 0; i < info.capabilityBitmapNum; i++) {
        if (i == (pos / INT32_MAX_BIT_NUM)) {
            EXPECT_EQ(info.capabilityBitmap[i], 0x1);
        } else {
            EXPECT_EQ(info.capabilityBitmap[i], 0x0);
        }
    }
    UnsetCapBitMapPos(info.capabilityBitmapNum, info.capabilityBitmap, pos);
    for (int32_t i = 0; i < info.capabilityBitmapNum; i++) {
        EXPECT_EQ(info.capabilityBitmap[i], 0x0);
    }

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, UnsetCapBitMapPosTest_002, End");
}

/*
 * @tc.name: DiscBleGetDeviceName_001
 * @tc.desc: Test DiscBleGetDeviceName should return SOFTBUS_INVALID_PARAM when deviceName is nullptr or size is zero
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceName_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_001, Start");

    char deviceName[DISC_MAX_DEVICE_NAME_LEN] = { 0 };
    int32_t ret = DiscBleGetDeviceName(nullptr, DISC_MAX_DEVICE_NAME_LEN);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscBleGetDeviceName(deviceName, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_001, End");
}

/*
 * @tc.name: DiscBleGetDeviceIdHash_001
 * @tc.desc: Test DiscBleGetDeviceIdHash should return SOFTBUS_INVALID_PARAM when devIdHash is nullptr or len is greater
 *           then DISC_MAX_DEVICE_ID_LEN
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceIdHash_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_001, Start");

    uint8_t devIdHash[DISC_MAX_DEVICE_ID_LEN] = { 0 };
    int32_t ret = DiscBleGetDeviceIdHash(nullptr, DISC_MAX_DEVICE_ID_LEN);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscBleGetDeviceIdHash(devIdHash, DISC_MAX_DEVICE_ID_LEN + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_001, End");
}

/*
 * @tc.name: DiscBleGetShortUserIdHash_001
 * @tc.desc: Test DiscBleGetShortUserIdHash should return false when hashStr is nullptr or len is greater
 *           then SHORT_USER_ID_HASH_LEN
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetShortUserIdHash_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetShortUserIdHash_001, Start");

    uint8_t hashStr[SHORT_USER_ID_HASH_LEN] = { 0 };
    int32_t ret = DiscBleGetShortUserIdHash(nullptr, SHORT_USER_ID_HASH_LEN);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    ret = DiscBleGetShortUserIdHash(hashStr, SHORT_USER_ID_HASH_LEN + 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetShortUserIdHash_001, End");
}

/*
 * @tc.name: AssembleTLVTest_001
 * @tc.desc: Test AssembleTLV should return SOFTBUS_DISCOVER_BLE_ASSEMBLE_DATA_FAIL when remainLen equals 0
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, AssembleTLVTest_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_001, Start");

    BroadcastData broadcastData = { { { 0 } } };
    broadcastData.dataLen = BROADCAST_MAX_LEN;
    char deviceIdHash[SHORT_DEVICE_ID_HASH_LENGTH + 1] = { 0 };
    int32_t ret =
        AssembleTLV(&broadcastData, TLV_TYPE_DEVICE_ID_HASH, (const void *)deviceIdHash, SHORT_DEVICE_ID_HASH_LENGTH);
    EXPECT_EQ(ret, SOFTBUS_DISCOVER_BLE_ASSEMBLE_DATA_FAIL);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_001, End");
}

/*
 * @tc.name: AssembleTLVTest_002
 * @tc.desc: Test AssembleTLV should return SOFTBUS_OK when assemble deviceName length more then 15
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, AssembleTLVTest_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_002, Start");

    BroadcastData broadcastData = { { { 0 } } };
    char deviceName[] = "longlonglongdeviceName";
    int32_t ret = AssembleTLV(&broadcastData, TLV_TYPE_DEVICE_NAME, (const void *)deviceName, strlen(deviceName) + 1);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_002, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_001
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when bcLen is greater then
 *           ADV_DATA_MAX_LEN
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_001, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_invalidAdvData[0];
    reportInfo.packet.bcData.payloadLen = ADV_DATA_MAX_LEN + 1; // bcLen > ADV_DATA_MAX_LEN
    reportInfo.packet.rspData.payload = &g_invalidRspData[0];
    reportInfo.packet.rspData.payloadLen = REAL_RESP_DATA_MAX_LEN;

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_001, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_002
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when bcLen is less then POS_TLV
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_002, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_invalidAdvData[0];
    reportInfo.packet.bcData.payloadLen = sizeof(g_invalidAdvData); // bcLen < POS_TLV
    reportInfo.packet.rspData.payload = &g_invalidRspData[0];
    reportInfo.packet.rspData.payloadLen = REAL_RESP_DATA_MAX_LEN;

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_002, End");
}

/*
 * @tc.name: TestGetNeedUpdateAdvertiser001
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when rspLen is greater then
 *           REAL_RESP_DATA_MAX_LEN
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_003, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_vaildAdvData[0];
    reportInfo.packet.bcData.payloadLen = sizeof(g_vaildAdvData);
    reportInfo.packet.rspData.payload = &g_vaildRspData[0];
    reportInfo.packet.rspData.payloadLen = REAL_RESP_DATA_MAX_LEN + 1; // rspLen > REAL_RESP_DATA_MAX_LEN

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_003, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_004
 * @tc.desc: Test GetNeedUpdateAdvertiser should return SOFTBUS_BC_MGR_UNEXPECTED_PACKETS when rspData.payload
 *           is nullptr
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_004, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_004, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_vaildAdvData[0];
    reportInfo.packet.bcData.payloadLen = sizeof(g_vaildAdvData);
    reportInfo.packet.rspData.payload = nullptr;
    reportInfo.packet.rspData.payloadLen = sizeof(g_vaildRspData);

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_BC_MGR_UNEXPECTED_PACKETS);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_004, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_005
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_BC_MGR_UNEXPECTED_PACKETS
 *           when rspLenis equals zero
 * @tc.type: FUNC
 * @tc.require:Invalid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_005, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_005, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_vaildAdvData[0];
    reportInfo.packet.bcData.payloadLen = sizeof(g_vaildAdvData);
    reportInfo.packet.rspData.payload = &g_vaildRspData[0];
    reportInfo.packet.rspData.payloadLen = 0;

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_BC_MGR_UNEXPECTED_PACKETS);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_005, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_006
 * @tc.desc: Test GetNeedUpdateAdvertiser should return SOFTBUS_OK when paramter is vaild
 * @tc.type: FUNC
 * @tc.require:Valid input parameter test
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_006, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_006, Start");

    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.id = SERVICE_UUID;
    reportInfo.packet.bcData.type = BC_DATA_TYPE_SERVICE;
    reportInfo.packet.rspData.id = MANU_COMPANY_ID;
    reportInfo.packet.rspData.type = BC_DATA_TYPE_MANUFACTURER;
    reportInfo.packet.bcData.payload = &g_vaildAdvData[0];
    reportInfo.packet.bcData.payloadLen = sizeof(g_vaildAdvData);
    reportInfo.packet.rspData.payload = &g_vaildRspData[0];
    reportInfo.packet.rspData.payloadLen = sizeof(g_vaildRspData);

    int32_t ret = GetDeviceInfoFromDisAdvData(
        &device, reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.channelId, 0x01);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_006, End");
}

/*
 * @tc.name: DiscSoftbusBleBuildReportJson001
 * @tc.desc: Test DiscSoftbusBleBuildReportJson
 * @tc.type: FUNC
 */
HWTEST_F(DiscBleUtilsTest, DiscSoftbusBleBuildReportJson001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscSoftbusBleBuildReportJson001, Start");

    DeviceInfo device = { { 0 } };
    uint32_t handleId  = 1;

    int32_t ret = DiscSoftbusBleBuildReportJson(nullptr, handleId);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DiscSoftbusBleBuildReportJson(&device, 0);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    ret = DiscSoftbusBleBuildReportJson(&device, handleId);
    EXPECT_EQ(ret, SOFTBUS_OK);

    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscSoftbusBleBuildReportJson001, End");
}

static uint8_t g_supAdvPayload[ADV_DATA_MAX_LEN] = {0};
static uint8_t g_supRspPayload[REAL_RESP_DATA_MAX_LEN] = {0};

static void BuildTlvReportInfo(BroadcastReportInfo &reportInfo, const uint8_t *tlv, uint32_t tlvLen,
    uint16_t userIdHash)
{
    if (memset_s(g_supAdvPayload, sizeof(g_supAdvPayload), 0, sizeof(g_supAdvPayload)) != EOK ||
        memset_s(g_supRspPayload, sizeof(g_supRspPayload), 0, sizeof(g_supRspPayload)) != EOK) {
        reportInfo.packet.bcData.payload = nullptr;
        reportInfo.packet.rspData.payload = nullptr;
        return;
    }
    g_supAdvPayload[POS_VERSION] = 0x04;
    g_supAdvPayload[POS_USER_ID_HASH] = static_cast<uint8_t>(userIdHash);
    g_supAdvPayload[POS_USER_ID_HASH + 1] = static_cast<uint8_t>(userIdHash >> ONE_BYTE_LENGTH);
    g_supAdvPayload[POS_CAPABILITY] = 0x02;
    uint32_t advTlvCap = ADV_DATA_MAX_LEN - POS_TLV;
    uint32_t advTlvLen = (tlvLen > advTlvCap) ? advTlvCap : tlvLen;
    if (advTlvLen > 0 && memcpy_s(&g_supAdvPayload[POS_TLV], advTlvCap, tlv, advTlvLen) != EOK) {
        reportInfo.packet.bcData.payload = nullptr;
        reportInfo.packet.rspData.payload = nullptr;
        return;
    }
    reportInfo.packet.bcData.payload = g_supAdvPayload;
    reportInfo.packet.bcData.payloadLen = POS_TLV + advTlvLen;
    reportInfo.packet.rspData.payload = g_supRspPayload;
    reportInfo.packet.rspData.payloadLen = 0;
    if (tlvLen > advTlvLen) {
        uint32_t rspTlvLen = tlvLen - advTlvLen;
        if (rspTlvLen > REAL_RESP_DATA_MAX_LEN) {
            rspTlvLen = REAL_RESP_DATA_MAX_LEN;
        }
        if (memcpy_s(g_supRspPayload, sizeof(g_supRspPayload), tlv + advTlvLen, rspTlvLen) != EOK) {
            reportInfo.packet.bcData.payload = nullptr;
            reportInfo.packet.rspData.payload = nullptr;
            return;
        }
        reportInfo.packet.rspData.payloadLen = rspTlvLen;
    }
}

static void SetDefaultAccountHash(void)
{
    uint8_t hash[SHA_256_HASH_LEN] = {0};
    (void)SoftBusGenerateStrHash(reinterpret_cast<const uint8_t *>("0"), 1, hash);
    (void)LnnSetLocalByteInfo(BYTE_KEY_ACCOUNT_HASH, hash, SHA_256_HASH_LEN);
}

/*
 * @tc.name: DiscBleGetDeviceType_001
 * @tc.desc: Test DiscBleGetDeviceType should return TYPE_UNKNOW_ID when local device type is not set
 * @tc.type: FUNC
 * @tc.require: local ledger has no device type
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceType_001, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceType_001, Start");
    uint16_t ret = DiscBleGetDeviceType();
    EXPECT_EQ(ret, static_cast<uint16_t>(TYPE_UNKNOW_ID));
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceType_001, End");
}

/*
 * @tc.name: DiscBleGetDeviceType_002
 * @tc.desc: Test DiscBleGetDeviceType should return device type id when local device type is PHONE
 * @tc.type: FUNC
 * @tc.require: local ledger has device type PHONE
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceType_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceType_002, Start");
    int32_t ret = LnnSetLocalStrInfo(STRING_KEY_DEV_TYPE, "PHONE");
    EXPECT_EQ(ret, SOFTBUS_OK);
    uint16_t typeId = DiscBleGetDeviceType();
    EXPECT_EQ(typeId, static_cast<uint16_t>(TYPE_PHONE_ID));
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceType_002, End");
}

/*
 * @tc.name: DiscBleGetDeviceName_002
 * @tc.desc: Test DiscBleGetDeviceName should return SOFTBUS_OK with empty local display name
 * @tc.type: FUNC
 * @tc.require: local display name is empty
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceName_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_002, Start");
    char deviceName[DISC_MAX_DEVICE_NAME_LEN] = { 0 };
    int32_t ret = DiscBleGetDeviceName(deviceName, DISC_MAX_DEVICE_NAME_LEN);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(deviceName[0], '\0');
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_002, End");
}

/*
 * @tc.name: DiscBleGetDeviceName_003
 * @tc.desc: Test DiscBleGetDeviceName should fail when size exceeds DISPLAY_NAME_BUF_LEN
 * @tc.type: FUNC
 * @tc.require: DiscGetDisplayName fails with overlong remainLen
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceName_003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_003, Start");
    char deviceName[DISC_MAX_DEVICE_NAME_LEN + 100] = { 0 };
    int32_t ret = DiscBleGetDeviceName(deviceName, sizeof(deviceName));
    EXPECT_NE(ret, SOFTBUS_OK);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceName_003, End");
}

/*
 * @tc.name: DiscBleGetDeviceIdHash_002
 * @tc.desc: Test DiscBleGetDeviceIdHash should return SOFTBUS_OK and hash prefix of local udid
 * @tc.type: FUNC
 * @tc.require: local udid is set
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceIdHash_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_002, Start");
    const char *udid = "1234567890";
    int32_t ret = LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, udid);
    EXPECT_EQ(ret, SOFTBUS_OK);
    uint8_t expectHash[SHA_HASH_LEN] = {0};
    ret = SoftBusGenerateStrHash(reinterpret_cast<const uint8_t *>(udid), strlen(udid), expectHash);
    EXPECT_EQ(ret, SOFTBUS_OK);
    uint8_t devIdHash[DISC_MAX_DEVICE_ID_LEN] = {0};
    ret = DiscBleGetDeviceIdHash(devIdHash, DISC_MAX_DEVICE_ID_LEN);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(memcmp(devIdHash, expectHash, SHORT_DEVICE_ID_HASH_LENGTH), 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_002, End");
}

/*
 * @tc.name: DiscBleGetDeviceIdHash_003
 * @tc.desc: Test DiscBleGetDeviceIdHash should return SOFTBUS_MEM_ERR when len is shorter than hash
 * @tc.type: FUNC
 * @tc.require: copy hash into a buffer whose length is less than SHORT_DEVICE_ID_HASH_LENGTH
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetDeviceIdHash_003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_003, Start");
    int32_t ret = LnnSetLocalStrInfo(STRING_KEY_DEV_UDID, "1234567890");
    EXPECT_EQ(ret, SOFTBUS_OK);
    uint8_t devIdHash[DISC_MAX_DEVICE_ID_LEN] = {0};
    ret = DiscBleGetDeviceIdHash(devIdHash, SHORT_DEVICE_ID_HASH_LENGTH - 1);
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetDeviceIdHash_003, End");
}

/*
 * @tc.name: DiscBleGetShortUserIdHash_002
 * @tc.desc: Test DiscBleGetShortUserIdHash should return SOFTBUS_OK when local account hash exists
 * @tc.type: FUNC
 * @tc.require: local ledger account hash is readable
 */
HWTEST_F(DiscBleUtilsTest, DiscBleGetShortUserIdHash_002, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetShortUserIdHash_002, Start");
    uint8_t account[SHA_256_HASH_LEN] = {0};
    (void)SoftBusGenerateStrHash(reinterpret_cast<const uint8_t *>("testsuite"), strlen("testsuite"), account);
    int32_t ret = LnnSetLocalByteInfo(BYTE_KEY_ACCOUNT_HASH, account, SHA_256_HASH_LEN);
    EXPECT_EQ(ret, SOFTBUS_OK);
    uint8_t hashStr[SHORT_USER_ID_HASH_LEN] = {0};
    ret = DiscBleGetShortUserIdHash(hashStr, SHORT_USER_ID_HASH_LEN);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(hashStr[0], account[0]);
    EXPECT_EQ(hashStr[1], account[1]);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, DiscBleGetShortUserIdHash_002, End");
}

/*
 * @tc.name: AssembleTLVTest_003
 * @tc.desc: Test AssembleTLV should write type and len into the head byte when dataLen <= 15
 * @tc.type: FUNC
 * @tc.require: short TLV value branch
 */
HWTEST_F(DiscBleUtilsTest, AssembleTLVTest_003, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_003, Start");
    BroadcastData broadcastData = { { { 0 } } };
    uint8_t hash[SHORT_DEVICE_ID_HASH_LENGTH] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
    int32_t ret = AssembleTLV(&broadcastData, TLV_TYPE_DEVICE_ID_HASH, hash, SHORT_DEVICE_ID_HASH_LENGTH);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(broadcastData.dataLen, SHORT_DEVICE_ID_HASH_LENGTH + 1);
    EXPECT_EQ(broadcastData.data.data[0], (TLV_TYPE_DEVICE_ID_HASH << 4) | SHORT_DEVICE_ID_HASH_LENGTH);
    EXPECT_EQ(memcmp(&broadcastData.data.data[1], hash, SHORT_DEVICE_ID_HASH_LENGTH), 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_003, End");
}

/*
 * @tc.name: AssembleTLVTest_004
 * @tc.desc: Test AssembleTLV should truncate value when remainLen is not enough
 * @tc.type: FUNC
 * @tc.require: truncation branch
 */
HWTEST_F(DiscBleUtilsTest, AssembleTLVTest_004, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_004, Start");
    BroadcastData broadcastData = { { { 0 } } };
    broadcastData.dataLen = BROADCAST_MAX_LEN - 10;
    char deviceName[] = "longlonglongdeviceName";
    uint32_t dataLen = strlen(deviceName) + 1;
    int32_t ret = AssembleTLV(&broadcastData, TLV_TYPE_DEVICE_NAME, deviceName, dataLen);
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(broadcastData.dataLen, BROADCAST_MAX_LEN - 10 + 1 + (10 - 1));
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_004, End");
}

/*
 * @tc.name: AssembleTLVTest_005
 * @tc.desc: Test AssembleTLV should return SOFTBUS_MEM_ERR when only one byte remains:
 *           remainLen(1) is consumed by the TLV header, validLen becomes 0 and
 *           memcpy_s(dst, 0, value, 0) fails on the zero destMax, so the function
 *           propagates SOFTBUS_MEM_ERR.
 * @tc.type: FUNC
 * @tc.require: remainLen boundary branch + memcpy failure branch
 */
HWTEST_F(DiscBleUtilsTest, AssembleTLVTest_005, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_005, Start");
    BroadcastData broadcastData = { { { 0 } } };
    broadcastData.dataLen = BROADCAST_MAX_LEN - 1;
    char deviceName[] = "device";
    int32_t ret = AssembleTLV(&broadcastData, TLV_TYPE_DEVICE_NAME, deviceName, strlen(deviceName));
    EXPECT_EQ(ret, SOFTBUS_MEM_ERR);
    EXPECT_EQ(broadcastData.dataLen, BROADCAST_MAX_LEN);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, AssembleTLVTest_005, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_007
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when device is nullptr
 * @tc.type: FUNC
 * @tc.require: null device branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_007, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_007, Start");
    BroadcastReportInfo reportInfo = { 0 };
    int32_t ret = GetDeviceInfoFromDisAdvData(nullptr,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_007, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_008
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when dataLen mismatches
 * @tc.type: FUNC
 * @tc.require: dataLen check branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_008, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_008, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo) - 1);
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_008, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_009
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_INVALID_PARAM when payload is nullptr
 * @tc.type: FUNC
 * @tc.require: null payload branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_009, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_009, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    reportInfo.packet.bcData.payload = nullptr;
    reportInfo.packet.bcData.payloadLen = POS_TLV;
    reportInfo.packet.rspData.payload = nullptr;
    reportInfo.packet.rspData.payloadLen = 0;
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_INVALID_PARAM);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_009, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_010
 * @tc.desc: Test GetDeviceInfoFromDisAdvData should return SOFTBUS_OK directly when bcTlvLen is zero
 * @tc.type: FUNC
 * @tc.require: no TLV branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_010, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_010, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    BuildTlvReportInfo(reportInfo, nullptr, 0, 0x1234);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.info->accountHash[0], static_cast<char>(0x34));
    EXPECT_EQ(device.info->accountHash[1], static_cast<char>(0x12));
    EXPECT_EQ(device.info->capabilityBitmap[0], 0x02);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_010, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_011
 * @tc.desc: Test variable-length device name TLV should be resolved by strlen
 * @tc.type: FUNC
 * @tc.require: CopyDeviceNameValue variable length branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_011, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_011, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x30, 'M', 'y', 'D', '\0', 0x61, 0x05 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_STREQ(device.devName, "MyD");
    EXPECT_EQ(device.devNameLen, strlen("MyD") + 1);
    EXPECT_EQ(device.power, 0x05);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_011, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_012
 * @tc.desc: Test nickname TLV with default account, display name should contain Chinese hyphen
 * @tc.type: FUNC
 * @tc.require: CopyNicknameValue and SpliceDisplayName default account branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_012, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_012, Start");
    SetDefaultAccountHash();
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x64, 'n', 'i', 'c', 'k', 0x31, 'A'};
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0x5678);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_STREQ(device.nickname, "nick");
    EXPECT_EQ(device.nicknameLen, strlen("nick"));
    EXPECT_EQ(strncmp(device.info->devName, "nick", strlen("nick")), 0);
    size_t devNameLen = strlen(device.info->devName);
    EXPECT_GE(devNameLen, strlen("nick") + strlen("A"));
    EXPECT_EQ(strcmp(device.info->devName + devNameLen - strlen("A"), "A"), 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_012, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_013
 * @tc.desc: Test nickname TLV with same account, display name should drop nickname and hyphen
 * @tc.type: FUNC
 * @tc.require: SpliceDisplayName same account branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_013, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_013, Start");
    uint8_t account[SHA_256_HASH_LEN] = {0};
    (void)SoftBusGenerateStrHash(reinterpret_cast<const uint8_t *>("accountA"), strlen("accountA"), account);
    int32_t ret = LnnSetLocalByteInfo(BYTE_KEY_ACCOUNT_HASH, account, SHA_256_HASH_LEN);
    EXPECT_EQ(ret, SOFTBUS_OK);
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x64, 'n', 'i', 'c', 'k', 0x31, 'A'};
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv),
        static_cast<uint16_t>((account[1] << ONE_BYTE_LENGTH) | account[0]));
    ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_STREQ(device.info->devName, "A");
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_013, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_014
 * @tc.desc: Test nickname TLV with different account, display name should use nickname and hyphen
 * @tc.type: FUNC
 * @tc.require: SpliceDisplayName different account branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_014, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_014, Start");
    uint8_t account[SHA_256_HASH_LEN] = {0};
    (void)SoftBusGenerateStrHash(reinterpret_cast<const uint8_t *>("accountB"), strlen("accountB"), account);
    (void)LnnSetLocalByteInfo(BYTE_KEY_ACCOUNT_HASH, account, SHA_256_HASH_LEN);
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x64, 'n', 'i', 'c', 'k', 0x31, 'A'};
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0xBEEF);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(strncmp(device.info->devName, "nick", strlen("nick")), 0);
    size_t devNameLen = strlen(device.info->devName);
    EXPECT_GE(devNameLen, strlen("nick") + strlen("A"));
    EXPECT_EQ(strcmp(device.info->devName + devNameLen - strlen("A"), "A"), 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_014, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_015
 * @tc.desc: Test fixed-length nickname TLV should be copied by CopyNicknameValue
 * @tc.type: FUNC
 * @tc.require: CopyNicknameValue fixed-length branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_015, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_015, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x64, 'b', 'o', 'b', '\0' };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_STREQ(device.nickname, "bob");
    EXPECT_EQ(device.nicknameLen, strlen("bob") + 1);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_015, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_016
 * @tc.desc: Test two-byte device type TLV should be combined
 * @tc.type: FUNC
 * @tc.require: ParseDeviceType double byte branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_016, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_016, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x22, 0x01, 0x02 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.info->devType, (0x02 << ONE_BYTE_LENGTH) | 0x01);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_016, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_017
 * @tc.desc: Test device id hash TLV with max 15 bytes value
 * @tc.type: FUNC
 * @tc.require: CopyDeviceIdHashValue boundary length
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_017, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_017, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x1F, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(strlen(device.info->devId), 2 * 15);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_017, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_018
 * @tc.desc: Test cust data TLV whose head is not CAST_PLUS should be ignored
 * @tc.type: FUNC
 * @tc.require: ParseCustData non-castPlus ignore branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_018, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_018, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x42, 0x00, 0x55 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.info->custData[0], '\0');
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_018, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_019
 * @tc.desc: Test cust data TLV shorter than CUST_CAPABILITY_LEN, error is swallowed by design
 * @tc.type: FUNC
 * @tc.require: ParseCustData short length branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_019, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_019, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x41, 0x01 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_019, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_020
 * @tc.desc: Test br mac TLV shorter than BT address length, conversion fails and is swallowed
 * @tc.type: FUNC
 * @tc.require: CopyBrAddrValue convert failure branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_020, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_020, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x53, 0x01, 0x02, 0x03 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.info->addrNum, 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_020, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_021
 * @tc.desc: Test br mac TLV when address array is already full
 * @tc.type: FUNC
 * @tc.require: CopyBrAddrValue full address branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_021, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_021, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    info.addrNum = CONNECTION_ADDR_MAX;
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x56, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.info->addrNum, CONNECTION_ADDR_MAX);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_021, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_022
 * @tc.desc: Test action TLV with invalid length should be rejected and swallowed
 * @tc.type: FUNC
 * @tc.require: CopyActionValue invalid length branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_022, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_022, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x75, 0x01, 0x02, 0x03, 0x04, 0x05 };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.channelId, 0);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_022, End");
}

/*
 * @tc.name: GetDeviceInfoFromDisAdvData_023
 * @tc.desc: Test the maximum 4-bit fixed-length nickname (15 bytes) is copied without overflow
 * @tc.type: FUNC
 * @tc.require: CopyNicknameValue maximum fixed-length branch
 */
HWTEST_F(DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_023, TestSize.Level1)
{
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_023, Start");
    DeviceInfo info = { { 0 } };
    DeviceWrapper device = { .info = &info };
    BroadcastReportInfo reportInfo = { 0 };
    uint8_t tlv[] = { 0x6F, 'n', 'i', 'c', 'k', 'n', 'a', 'm', 'e', 'n', 'i', 'c', 'k', 'n', 'a', 'm' };
    BuildTlvReportInfo(reportInfo, tlv, sizeof(tlv), 0);
    int32_t ret = GetDeviceInfoFromDisAdvData(&device,
        reinterpret_cast<const uint8_t *>(&reportInfo), sizeof(BroadcastReportInfo));
    EXPECT_EQ(ret, SOFTBUS_OK);
    EXPECT_EQ(device.nicknameLen, 15);
    DISC_LOGI(DISC_TEST, "DiscBleUtilsTest, GetDeviceInfoFromDisAdvData_023, End");
}
} // namespace OHOS
