/*
 * Copyright (c) 2022 Huawei Device Co., Ltd.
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

#include <cstring>
#include <fcntl.h>

#include "bus_center_adapter.h"
#include "lnn_ip_utils_adapter.h"
#include "softbus_adapter_file.h"
#include "softbus_adapter_mem.h"
#include "softbus_error_code.h"
#include "gtest/gtest.h"

using namespace std;
using namespace testing::ext;

namespace OHOS {
const char *g_FileName = "/data/local/tmp/example.txt";

class AdapterDsoftbusOtherTest : public testing::Test {
protected:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};
void AdapterDsoftbusOtherTest::SetUpTestCase(void) { }
void AdapterDsoftbusOtherTest::TearDownTestCase(void)
{
    int32_t ret = remove(g_FileName);
    if (ret == 0) {
        return;
    }
}
void AdapterDsoftbusOtherTest::SetUp(void) { }
void AdapterDsoftbusOtherTest::TearDown(void) { }

/*
 * @tc.name: GetNetworkIpByIfName001
 * @tc.desc: ifName is illegal
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName001, TestSize.Level0)
{
    const char *ifName = "abcdefgh";
    char netmask[] = "abcdefd";
    char ip[32] = "0";
    int32_t len = 10;
    int32_t ret = GetNetworkIpByIfName(ifName, ip, netmask, len);
    EXPECT_EQ(SOFTBUS_NETWORK_OPEN_SOCKET_FAIL, ret);
}

/*
 * @tc.name: GetNetworkIpByIfName002
 * @tc.desc: ifName is nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName002, TestSize.Level0)
{
    const char *ifName = "abcdefgh";
    char netmask[] = "abcdefd";
    char ip[32] = "0";
    int32_t len = 10;
    int32_t ret = GetNetworkIpByIfName(nullptr, ip, netmask, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = GetNetworkIpByIfName(ifName, nullptr, netmask, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetNetworkIpByIfName003
 * @tc.desc: netmask is nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName003, TestSize.Level0)
{
    const char *ifName = "abcdefgh";
    char ip[32] = "0";
    int32_t len = 10;
    int32_t ret = GetNetworkIpByIfName(ifName, ip, nullptr, len);
    EXPECT_EQ(SOFTBUS_NETWORK_OPEN_SOCKET_FAIL, ret);
}

/*
 * @tc.name: GetNetworkIpv6ByIfName001
 * @tc.desc: ifname is nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpv6ByIfName001, TestSize.Level1)
{
    char ip[46] = "0";
    uint32_t len = 46;
    int32_t ret = GetNetworkIpv6ByIfName(nullptr, ip, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetNetworkIpv6ByIfName002
 * @tc.desc: ip is nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpv6ByIfName002, TestSize.Level1)
{
    const char *ifName = "wlan0";
    uint32_t len = 46;
    int32_t ret = GetNetworkIpv6ByIfName(ifName, nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetNetworkIpv6ByIfName003
 * @tc.desc: len is illegal
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpv6ByIfName003, TestSize.Level1)
{
    const char *ifName = "wlan0";
    char ip[46] = "0";
    uint32_t len = 40;
    int32_t ret = GetNetworkIpv6ByIfName(ifName, ip, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: GetNetworkIpv6ByIfName004
 * @tc.desc: ifname is illegal
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpv6ByIfName004, TestSize.Level1)
{
    const char *ifName = "abcde";
    char ip[46] = "0";
    uint32_t len = 46;
    int32_t ret = GetNetworkIpv6ByIfName(ifName, ip, len);
    EXPECT_EQ(SOFTBUS_NETWORK_PORT_PROCESS_FAILED, ret);
}

/*
 * @tc.name: GetLinkUpStateByIfName001
 * @tc.desc: ifname is nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetLinkUpStateByIfName001, TestSize.Level1)
{
    const char *ifName = nullptr;
    bool ret = GetLinkUpStateByIfName(ifName);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: GetLinkUpStateByIfName002
 * @tc.desc: ifname is illegal
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetLinkUpStateByIfName002, TestSize.Level1)
{
    const char *ifName = "abcde";
    bool ret = GetLinkUpStateByIfName(ifName);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: SoftBusAdapter_ReadFullFileTest_001
 * @tc.desc: Read File
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusReadFullFileTest001, TestSize.Level0)
{
    const char *writeBuf = "abcdef";
    char readbuf[1024] = { "\0" };
    int32_t maxLen = 100;
    int32_t ret = SoftBusWriteFile(g_FileName, writeBuf, strlen(writeBuf));
    EXPECT_EQ(SOFTBUS_OK, ret);

    ret = SoftBusReadFullFile(g_FileName, readbuf, maxLen);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SoftBusAdapter_ReadFullFileTest_002
 * @tc.desc: g_FileName is null
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusReadFullFileTest002, TestSize.Level0)
{
    char readbuf[1024] = { "\0" };
    int32_t maxLen = 100;
    int32_t ret = SoftBusReadFullFile(nullptr, readbuf, maxLen);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);

    ret = SoftBusReadFullFile(g_FileName, nullptr, maxLen);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_ReadFullFileTest_003
 * @tc.desc: maxLen is ivaild param
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusReadFullFileTest003, TestSize.Level0)
{
    char readbuf[1024] = { "\0" };
    int32_t maxLen = 0;
    int32_t ret = SoftBusReadFullFile(g_FileName, readbuf, maxLen);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_WriterFileTest_001
 * @tc.desc: writeBuf isn't nullptr
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusWriterFileTest001, TestSize.Level0)
{
    const char *writeBuf = "abcdef";
    int32_t ret = SoftBusWriteFile(g_FileName, writeBuf, strlen(writeBuf));
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: SoftBusAdapter_WriterFileTest_002
 * @tc.desc: g_FileName and writeBuf is null
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusWriterFileTest002, TestSize.Level0)
{
    const char *writeBuf = "abcdef";
    int32_t ret = SoftBusWriteFile(nullptr, writeBuf, strlen(writeBuf));
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);

    ret = SoftBusWriteFile(g_FileName, nullptr, strlen(writeBuf));
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_WriterFileTest_003
 * @tc.desc: len is illegal
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusWriterFileTest003, TestSize.Level0)
{
    const char *writeBuf = "abcdef";
    int32_t len = 0;
    int32_t ret = SoftBusWriteFile(g_FileName, writeBuf, len);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);

    int32_t len1 = -10;
    ret = SoftBusWriteFile(g_FileName, writeBuf, len1);
    EXPECT_EQ(SOFTBUS_FILE_ERR, ret);
}

/*
 * @tc.name: SoftBusAdapter_MallocTest_001
 * @tc.desc: size is zero
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusMallocTest001, TestSize.Level0)
{
    void *ret = SoftBusMalloc(0);
    EXPECT_TRUE(ret != nullptr);
    SoftBusFree(ret);
}

/*
 * @tc.name: SoftBusAdapter_MallocTest_002
 * @tc.desc: size is MAX_MALLOC_SIZE+1
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusMallocTest002, TestSize.Level0)
{
    void *ret = SoftBusMalloc(MAX_MALLOC_SIZE + 1);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusAdapter_MallocTest_003
 * @tc.desc: size is -1
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusMallocTest003, TestSize.Level0)
{
    void *ret = SoftBusMalloc(-1);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusAdapter_MallocTest_004
 * @tc.desc: size is MAX_MALLOC_SIZE
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusMallocTest004, TestSize.Level0)
{
    void *ret = SoftBusMalloc(12);
    EXPECT_TRUE(ret != nullptr);
    SoftBusFree(ret);
}

/*
 * @tc.name: SoftBusAdapter_FreeTest_001
 * @tc.desc: malloc size is 256
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusFreeTest001, TestSize.Level0)
{
    void *ret = SoftBusMalloc(256);
    EXPECT_TRUE(ret != nullptr);
    SoftBusFree(ret);
}

/*
 * @tc.name: SoftBusAdapter_CallocTest_001
 * @tc.desc: calloc size is zero
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusCallocTest001, TestSize.Level0)
{
    void *ret = SoftBusCalloc(0);
    EXPECT_TRUE(ret != nullptr);
    SoftBusFree(ret);
}

/*
 * @tc.name: SoftBusAdapter_CallocTest_002
 * @tc.desc: calloc size is 22
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusCallocTest002, TestSize.Level0)
{
    void *ret = SoftBusCalloc(22);
    EXPECT_TRUE(ret != nullptr);
    SoftBusFree(ret);
}

/*
 * @tc.name: SoftBusAdapter_CallocTest_003
 * @tc.desc: calloc size is 256
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusCallocTest003, TestSize.Level0)
{
    void *ret = SoftBusCalloc(-1);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusAdapter_CallocTest_004
 * @tc.desc: calloc size is 256
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusCallocTest004, TestSize.Level0)
{
    void *ret = SoftBusCalloc(MAX_MALLOC_SIZE + 1);
    EXPECT_EQ(nullptr, ret);
}

/*
 * @tc.name: SoftBusFreeNullTest005
 * @tc.desc: SoftBusFree do nothing when pt is null
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusFreeNullTest005, TestSize.Level1)
{
    void *ret = SoftBusMalloc(sizeof(int32_t));
    EXPECT_NE(nullptr, ret);
    SoftBusFree(ret);
    SoftBusFree(nullptr);
    EXPECT_EQ(nullptr, SoftBusCalloc(MAX_MALLOC_SIZE + 1));
}

/*
 * @tc.name: SoftBusClearFreeTest006
 * @tc.desc: SoftBusClearFree do nothing when pt is null and clear the buffer when pt is not null
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, SoftBusClearFreeTest006, TestSize.Level1)
{
    SoftBusClearFree(nullptr, sizeof(int32_t));
    void *buf = SoftBusMalloc(sizeof(int32_t));
    EXPECT_NE(nullptr, buf);
    SoftBusClearFree(buf, sizeof(int32_t));
    EXPECT_EQ(nullptr, SoftBusMalloc(MAX_MALLOC_SIZE + 1));
}

/*
 * @tc.name: GetNetworkIpByIfName004
 * @tc.desc: ifName is too long for ifr_name
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName004, TestSize.Level1)
{
    const char *ifName = "dsoftbus_ut_ifname01";
    char ip[32] = { 0 };
    char netmask[32] = { 0 };
    int32_t ret = GetNetworkIpByIfName(ifName, ip, netmask, sizeof(ip));
    EXPECT_EQ(SOFTBUS_STRCPY_ERR, ret);
}

/*
 * @tc.name: GetNetworkIpByIfName005
 * @tc.desc: get ip and netmask of loopback interface
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName005, TestSize.Level1)
{
    char ip[32] = { 0 };
    char netmask[32] = { 0 };
    bool isUp = GetLinkUpStateByIfName("lo");
    int32_t ret = GetNetworkIpByIfName("lo", ip, netmask, sizeof(ip));
    if (isUp) {
        EXPECT_EQ(SOFTBUS_OK, ret);
    } else {
        EXPECT_TRUE(ret == SOFTBUS_NETWORK_IFF_NOT_UP || ret == SOFTBUS_NETWORK_IOCTL_FAIL);
    }
}

/*
 * @tc.name: GetNetworkIpByIfName006
 * @tc.desc: netmask is null, only get ip of loopback interface
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpByIfName006, TestSize.Level1)
{
    char ip[32] = { 0 };
    bool isUp = GetLinkUpStateByIfName("lo");
    int32_t ret = GetNetworkIpByIfName("lo", ip, nullptr, sizeof(ip));
    if (isUp) {
        EXPECT_EQ(SOFTBUS_OK, ret);
    } else {
        EXPECT_TRUE(ret == SOFTBUS_NETWORK_IFF_NOT_UP || ret == SOFTBUS_NETWORK_IOCTL_FAIL);
    }
}

/*
 * @tc.name: GetNetworkIpv6ByIfName005
 * @tc.desc: get ipv6 of loopback interface
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetNetworkIpv6ByIfName005, TestSize.Level1)
{
    char ip[46] = { 0 };
    int32_t ret = GetNetworkIpv6ByIfName("lo", ip, sizeof(ip));
    EXPECT_NE(SOFTBUS_INVALID_PARAM, ret);
    EXPECT_EQ(SOFTBUS_NETWORK_PORT_PROCESS_FAILED, GetNetworkIpv6ByIfName("", ip, sizeof(ip)));
}

/*
 * @tc.name: GetLinkUpStateByIfName003
 * @tc.desc: ifname is too long for ifr_name
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetLinkUpStateByIfName003, TestSize.Level1)
{
    const char *ifName = "dsoftbus_ut_ifname01";
    bool ret = GetLinkUpStateByIfName(ifName);
    EXPECT_FALSE(ret);
}

/*
 * @tc.name: GetLinkUpStateByIfName004
 * @tc.desc: loopback interface is up
 * @tc.type: FUNC
 * @tc.require: 1
 */
HWTEST_F(AdapterDsoftbusOtherTest, GetLinkUpStateByIfName004, TestSize.Level1)
{
    bool ret = GetLinkUpStateByIfName("lo");
    EXPECT_TRUE(ret);
}

} // namespace OHOS
