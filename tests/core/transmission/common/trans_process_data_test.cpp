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

#include "gtest/gtest.h"
#include <securec.h>

#include "trans_proxy_process_data.h"
#include "trans_proxy_process_data.c"
#include "trans_tcp_process_data.h"
#include "trans_tcp_process_data.c"

using namespace testing::ext;

namespace OHOS {
#define TEST_CHANNEL_ID 1124
#define TEST_SEQ 1
#define TEST_DATA "121212"
#define TEST_SESSION_KEY "121212"
#define TEST_BUF_LEN_10 10
#define TEST_HEAD_SIZE_4 4

class TransProcessDataTest : public testing::Test {
public:
    TransProcessDataTest(void)
    {}
    ~TransProcessDataTest(void)
    {}
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp(void) override
    {}
    void TearDown(void) override
    {}
};

void TransProcessDataTest::SetUpTestCase(void) {}

void TransProcessDataTest::TearDownTestCase(void) {}

/*
 * @tc.name: TransUnPackHeadNullParamTest001
 * @tc.desc: test TransUnPackTlvPackHead and TransUnPackSliceHead with null param
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransUnPackHeadNullParamTest001, TestSize.Level1)
{
    TransUnPackTlvPackHead(nullptr);
    TransUnPackSliceHead(nullptr);

    DataHeadTlvPacketHead tlvHead = {};
    TransUnPackTlvPackHead(&tlvHead);
    EXPECT_EQ(0, tlvHead.dataLen);

    SliceHead sliceHead = {};
    TransUnPackSliceHead(&sliceHead);
    EXPECT_EQ(0, sliceHead.sliceNum);
}

/*
 * @tc.name: TransProxyPackBytesTest001
 * @tc.desc: test TransProxyPackBytes returns SOFTBUS_INVALID_PARAM when dataInfo is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackBytesTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    SessionPktType flag = TRANS_SESSION_BYTES;
    int32_t seq = TEST_SEQ;
    int32_t ret = TransProxyPackBytes(channelId, nullptr, nullptr, flag, seq);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyPackBytesTest002
 * @tc.desc: test TransProxyPackBytes returns encrypt error with valid dataInfo but no session key data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackBytesTest002, TestSize.Level1)
{
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    int32_t channelId = TEST_CHANNEL_ID;
    SessionPktType flag = TRANS_SESSION_BYTES;
    int32_t seq = TEST_SEQ;
    const char *sessionkey = "testSessionKey";
    int32_t ret = TransProxyPackBytes(channelId, dataInfo, sessionkey, flag, seq);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SESS_ENCRYPT_ERR, ret);
    SoftBusFree(dataInfo);
}

/*
 * @tc.name: ProxyBuildTlvDataHeadTest001
 * @tc.desc: test ProxyBuildTlvDataHead returns SOFTBUS_INVALID_PARAM when pktHead is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, ProxyBuildTlvDataHeadTest001, TestSize.Level1)
{
    int32_t finalSeq = TEST_SEQ;
    int32_t flagTest = TEST_SEQ;
    uint32_t dataLen = TEST_SEQ;
    int32_t tlvBufferSize = TEST_SEQ;
    int32_t ret = ProxyBuildTlvDataHead(nullptr, finalSeq, flagTest, dataLen, &tlvBufferSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyPackTlvBytesTest001
 * @tc.desc: test TransProxyPackTlvBytes returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvBytesTest001, TestSize.Level1)
{
    const char *sessionKey = "testSessionKey";
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    DataHeadTlvPacketHead *info = static_cast<DataHeadTlvPacketHead *>(SoftBusCalloc(sizeof(DataHeadTlvPacketHead)));
    ASSERT_NE(nullptr, info);
    SessionPktType flag = TRANS_SESSION_BYTES;
    int32_t seq = TEST_SEQ;

    int32_t ret = TransProxyPackTlvBytes(nullptr, sessionKey, flag, seq, info);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPackTlvBytes(dataInfo, nullptr, flag, seq, info);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyPackTlvBytes(dataInfo, sessionKey, flag, seq, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(dataInfo);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyPackTlvBytesTest002
 * @tc.desc: test TransProxyPackTlvBytes returns encrypt error with valid params but no input data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvBytesTest002, TestSize.Level1)
{
    const char *sessionKey = "testSessionKey";
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    DataHeadTlvPacketHead *info = static_cast<DataHeadTlvPacketHead *>(SoftBusCalloc(sizeof(DataHeadTlvPacketHead)));
    ASSERT_NE(nullptr, info);
    SessionPktType flag = TRANS_SESSION_BYTES;
    int32_t seq = TEST_SEQ;

    int32_t ret = TransProxyPackTlvBytes(dataInfo, sessionKey, flag, seq, info);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SESS_ENCRYPT_ERR, ret);
    SoftBusFree(dataInfo);
    SoftBusFree(info);
}

/*
 * @tc.name: TransProxyPackDataTest001
 * @tc.desc: test TransProxyPackData returns nullptr when dataInfo is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackDataTest001, TestSize.Level1)
{
    uint32_t sliceNum = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    uint32_t cnt = TEST_SEQ;
    uint32_t dataLen = TEST_SEQ;
    EXPECT_EQ(nullptr, TransProxyPackData(nullptr, sliceNum, pktType, cnt, &dataLen));
}

/*
 * @tc.name: TransProxyPackDataTest002
 * @tc.desc: test TransProxyPackData returns nullptr when dataLen output is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackDataTest002, TestSize.Level1)
{
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    uint32_t sliceNum = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    uint32_t cnt = TEST_SEQ;
    EXPECT_EQ(nullptr, TransProxyPackData(dataInfo, sliceNum, pktType, cnt, nullptr));
    SoftBusFree(dataInfo);
}

/*
 * @tc.name: TransProxyNoSubPacketProcTest001
 * @tc.desc: test TransProxyNoSubPacketProc returns SOFTBUS_INVALID_PARAM when head or data is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyNoSubPacketProcTest001, TestSize.Level1)
{
    uint32_t len = TEST_SEQ;
    const char *data = TEST_DATA;
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t ret = TransProxyNoSubPacketProc(nullptr, len, data, channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    PacketHead *head = static_cast<PacketHead *>(SoftBusCalloc(sizeof(PacketHead)));
    ASSERT_NE(nullptr, head);
    ret = TransProxyNoSubPacketProc(head, len, nullptr, channelId);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyNoSubPacketProcTest002
 * @tc.desc: test TransProxyNoSubPacketProc returns SOFTBUS_INVALID_DATA_HEAD when len is too small
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyNoSubPacketProcTest002, TestSize.Level1)
{
    PacketHead *head = static_cast<PacketHead *>(SoftBusCalloc(sizeof(PacketHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t len = 1000;
    int32_t ret = TransProxyNoSubPacketProc(head, len, data, channelId);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyNoSubPacketProcTest003
 * @tc.desc: test TransProxyNoSubPacketProc returns SOFTBUS_INVALID_DATA_HEAD when magicNumber is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyNoSubPacketProcTest003, TestSize.Level1)
{
    uint32_t len = 1000;
    PacketHead *head = static_cast<PacketHead *>(SoftBusCalloc(sizeof(PacketHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    int32_t channelId = TEST_CHANNEL_ID;
    head->magicNumber = 0xBABEFACE;
    head->dataLen = TEST_SEQ;
    int32_t ret = TransProxyNoSubPacketProc(head, len, data, channelId);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyProcessSessionDataTest001
 * @tc.desc: test TransProxyProcessSessionData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyProcessSessionDataTest001, TestSize.Level1)
{
    const char *data = TEST_DATA;
    PacketHead dataHead = {};
    int32_t ret = TransProxyProcessSessionData(nullptr, &dataHead, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    ret = TransProxyProcessSessionData(dataInfo, nullptr, data);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyProcessSessionData(dataInfo, &dataHead, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(dataInfo);
}

/*
 * @tc.name: TransProxyClearProcessorTest001
 * @tc.desc: test TransProxyClearProcessor with null and valid processor
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyClearProcessorTest001, TestSize.Level1)
{
    TransProxyClearProcessor(nullptr);

    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    processor->data = static_cast<char *>(SoftBusCalloc(sizeof(char)));
    ASSERT_NE(nullptr, processor->data);
    TransProxyClearProcessor(processor);
    EXPECT_EQ(nullptr, processor->data);
    SoftBusFree(processor);
}

/*
 * @tc.name: TransProxyDecryptPacketDataTest001
 * @tc.desc: test TransProxyDecryptPacketData returns SOFTBUS_INVALID_PARAM when dataInfo or sessionKey is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyDecryptPacketDataTest001, TestSize.Level1)
{
    const char *sessionKey = "1111";
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    int32_t seq = TEST_SEQ;

    int32_t ret = TransProxyDecryptPacketData(seq, nullptr, sessionKey);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyDecryptPacketData(seq, dataInfo, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(dataInfo);
}

/*
 * @tc.name: TransProxyDecryptPacketDataTest002
 * @tc.desc: test TransProxyDecryptPacketData returns SOFTBUS_DECRYPT_ERR with valid params but no encrypted data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyDecryptPacketDataTest002, TestSize.Level1)
{
    const char *sessionKey = "1111";
    ProxyDataInfo *dataInfo = static_cast<ProxyDataInfo *>(SoftBusCalloc(sizeof(ProxyDataInfo)));
    ASSERT_NE(nullptr, dataInfo);
    int32_t seq = TEST_SEQ;
    int32_t ret = TransProxyDecryptPacketData(seq, dataInfo, sessionKey);
    EXPECT_EQ(SOFTBUS_DECRYPT_ERR, ret);
    SoftBusFree(dataInfo);
}

/*
 * @tc.name: TransProxyFirstSliceProcessTest001
 * @tc.desc: test TransProxyFirstSliceProcess returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyFirstSliceProcessTest001, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;
    bool supportTlv = true;

    int32_t ret = TransProxyFirstSliceProcess(nullptr, head, data, len, supportTlv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyFirstSliceProcess(processor, nullptr, data, len, supportTlv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyFirstSliceProcess(processor, head, nullptr, len, supportTlv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyFirstSliceProcessTest002
 * @tc.desc: test TransProxyFirstSliceProcess returns SOFTBUS_INVALID_DATA_HEAD when sliceNum is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyFirstSliceProcessTest002, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;
    bool supportTlv = true;
    head->priority = PROXY_CHANNEL_PRIORITY_MESSAGE;
    head->sliceNum = -1;
    int32_t ret = TransProxyFirstSliceProcess(processor, head, data, len, supportTlv);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyFirstSliceProcessTest003
 * @tc.desc: test TransProxyFirstSliceProcess returns SOFTBUS_OK with valid params and supportTlv true
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyFirstSliceProcessTest003, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;
    bool supportTlv = true;
    head->sliceNum = TEST_SEQ;
    int32_t ret = TransProxyFirstSliceProcess(processor, head, data, len, supportTlv);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyFirstSliceProcessTest004
 * @tc.desc: test TransProxyFirstSliceProcess returns SOFTBUS_OK with valid params and supportTlv false
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyFirstSliceProcessTest004, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;
    bool supportTlv = false;
    head->sliceNum = TEST_SEQ;
    int32_t ret = TransProxyFirstSliceProcess(processor, head, data, len, supportTlv);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxySliceProcessChkPkgIsValidTest001
 * @tc.desc: test TransProxySliceProcessChkPkgIsValid returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxySliceProcessChkPkgIsValidTest001, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;

    int32_t ret = TransProxySliceProcessChkPkgIsValid(nullptr, head, data, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxySliceProcessChkPkgIsValid(processor, nullptr, data, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxySliceProcessChkPkgIsValidTest002
 * @tc.desc: test TransProxySliceProcessChkPkgIsValid returns SOFTBUS_OK with valid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxySliceProcessChkPkgIsValidTest002, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    const char *data = TEST_DATA;
    uint32_t len = TEST_SEQ;
    head->sliceNum = TEST_SEQ;
    processor->sliceNumber = TEST_SEQ;
    head->sliceSeq = TEST_SEQ;
    processor->expectedSeq = TEST_SEQ;
    processor->dataLen = 5;
    processor->bufLen = TEST_BUF_LEN_10;
    processor->data = static_cast<char *>(SoftBusCalloc(sizeof(char)));
    ASSERT_NE(nullptr, processor->data);

    int32_t ret = TransProxySliceProcessChkPkgIsValid(processor, head, data, len);
    EXPECT_EQ(SOFTBUS_OK, ret);
    SoftBusFree(processor->data);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: SliceHeadNullParamTest001
 * @tc.desc: test TransProxyCheckSliceHead and TransGetActualDataLen with null params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, SliceHeadNullParamTest001, TestSize.Level1)
{
    int32_t ret = TransProxyCheckSliceHead(nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    uint32_t actualDataLen = 0;
    ret = TransGetActualDataLen(nullptr, &actualDataLen);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGetActualDataLen(nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyNormalSliceProcessTest001
 * @tc.desc: test TransProxyNormalSliceProcess returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyNormalSliceProcessTest001, TestSize.Level1)
{
    SliceProcessor *processor = static_cast<SliceProcessor *>(SoftBusCalloc(sizeof(SliceProcessor)));
    ASSERT_NE(nullptr, processor);
    SliceHead *head = static_cast<SliceHead *>(SoftBusCalloc(sizeof(SliceHead)));
    ASSERT_NE(nullptr, head);
    uint32_t len = TEST_SEQ;

    int32_t ret = TransProxyNormalSliceProcess(nullptr, nullptr, nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyNormalSliceProcess(processor, head, nullptr, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(processor);
    SoftBusFree(head);
}

/*
 * @tc.name: TransProxyNoSubPacketTlvProcTest001
 * @tc.desc: test TransProxyNoSubPacketTlvProc returns SOFTBUS_INVALID_PARAM when data is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyNoSubPacketTlvProcTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t len = TEST_SEQ;
    uint32_t newPktHeadSize = TEST_SEQ;
    int32_t ret = TransProxyNoSubPacketTlvProc(channelId, len, nullptr, newPktHeadSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: MoveNodeTest001
 * @tc.desc: test MoveNode returns SOFTBUS_INVALID_PARAM when node is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, MoveNodeTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t dataLen = TEST_SEQ;
    int32_t pkgHeadSize = TEST_SEQ;
    int32_t ret = MoveNode(channelId, nullptr, dataLen, pkgHeadSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: MoveNodeTest002
 * @tc.desc: test MoveNode returns SOFTBUS_MEM_ERR with valid node but insufficient buffer
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, MoveNodeTest002, TestSize.Level1)
{
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    node->data = static_cast<char *>(SoftBusCalloc(sizeof(char)));
    ASSERT_NE(nullptr, node->data);
    node->w = static_cast<char *>(SoftBusCalloc(sizeof(char)));
    ASSERT_NE(nullptr, node->w);
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t dataLen = TEST_SEQ;
    int32_t pkgHeadSize = TEST_SEQ;

    int32_t ret = MoveNode(channelId, node, dataLen, pkgHeadSize);
    EXPECT_EQ(SOFTBUS_MEM_ERR, ret);
    SoftBusFree(node->w);
    SoftBusFree(node->data);
    SoftBusFree(node);
}

/*
 * @tc.name: TransTdcRecvFirstDataTest001
 * @tc.desc: test TransTdcRecvFirstData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvFirstDataTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = 0;
    size_t len = TEST_SEQ;
    int32_t ret = TransTdcRecvFirstData(channelId, nullptr, nullptr, fd, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    char *recvBuf = static_cast<char *>(SoftBusCalloc(len));
    ASSERT_NE(nullptr, recvBuf);
    int32_t recvLen = 0;
    ret = TransTdcRecvFirstData(channelId, recvBuf, nullptr, fd, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcRecvFirstData(channelId, nullptr, &recvLen, fd, len);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(recvBuf);
}

/*
 * @tc.name: TransTdcRecvFirstDataTest002
 * @tc.desc: test TransTdcRecvFirstData returns SOFTBUS_TRANS_INVALID_DATA_LENGTH with valid params but no data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvFirstDataTest002, TestSize.Level1)
{
    size_t len = TEST_SEQ;
    char *recvBuf = static_cast<char *>(SoftBusCalloc(len));
    ASSERT_NE(nullptr, recvBuf);
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = 0;
    int32_t recvLen = 0;
    int32_t ret = TransTdcRecvFirstData(channelId, recvBuf, &recvLen, fd, len);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
    SoftBusFree(recvBuf);
}

/*
 * @tc.name: TransTdcSendDataTest001
 * @tc.desc: test TransTdcSendData returns SOFTBUS_INVALID_PARAM when lenInfo or buf is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcSendDataTest001, TestSize.Level1)
{
    bool supportTlv = true;
    int32_t fd = 0;
    uint32_t len = TEST_SEQ;
    int32_t ret = TransTdcSendData(nullptr, supportTlv, fd, len, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    DataLenInfo *lenInfo = static_cast<DataLenInfo *>(SoftBusCalloc(sizeof(DataLenInfo)));
    ASSERT_NE(nullptr, lenInfo);
    ret = TransTdcSendData(lenInfo, supportTlv, fd, len, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(lenInfo);
}

/*
 * @tc.name: TransTdcSendDataTest002
 * @tc.desc: test TransTdcSendData returns SOFTBUS_ENCRYPT_ERR with valid params but encryption fails
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcSendDataTest002, TestSize.Level1)
{
    DataLenInfo *lenInfo = static_cast<DataLenInfo *>(SoftBusCalloc(sizeof(DataLenInfo)));
    ASSERT_NE(nullptr, lenInfo);
    lenInfo->outLen = TEST_SEQ;
    char buf[64] = "1212";
    bool supportTlv = true;
    int32_t fd = 0;
    uint32_t len = TEST_SEQ;
    int32_t ret = TransTdcSendData(lenInfo, supportTlv, fd, len, buf);
    EXPECT_EQ(SOFTBUS_ENCRYPT_ERR, ret);
    SoftBusFree(lenInfo);
}

/*
 * @tc.name: TdcPackBuildNullParamTest001
 * @tc.desc: test TransTdcPackAllData and BuildDataHead return error when info or pktHead is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TdcPackBuildNullParamTest001, TestSize.Level1)
{
    int32_t flag = FLAG_ACK;
    EXPECT_EQ(nullptr, TransTdcPackAllData(nullptr, nullptr, nullptr, flag, nullptr));

    int32_t finalSeq = TEST_SEQ;
    int32_t flags = TEST_SEQ;
    uint32_t dataLen = TEST_SEQ;
    int32_t ret = BuildDataHead(nullptr, finalSeq, flags, dataLen, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcPackAllDataTest002
 * @tc.desc: test TransTdcPackAllData returns non-null with valid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcPackAllDataTest002, TestSize.Level1)
{
    TransTdcPackDataInfo *info = static_cast<TransTdcPackDataInfo *>(SoftBusCalloc(sizeof(TransTdcPackDataInfo)));
    ASSERT_NE(nullptr, info);
    info->len = TEST_SEQ;
    info->seq = TEST_SEQ;
    info->supportTlv = true;
    DataLenInfo *lenInfo = static_cast<DataLenInfo *>(SoftBusCalloc(sizeof(DataLenInfo)));
    ASSERT_NE(nullptr, lenInfo);
    int32_t flag = FLAG_ACK;
    const char *sessionKey = TEST_SESSION_KEY;
    const char *data = "1111";

    char *result = TransTdcPackAllData(info, sessionKey, data, flag, lenInfo);
    EXPECT_NE(nullptr, result);
    SoftBusFree(result);
    SoftBusFree(info);
    SoftBusFree(lenInfo);
}

/*
 * @tc.name: TransTdcPackTlvDataFailTest001
 * @tc.desc: test tlvElement points to the end of elements when TransTdcPackTlvData returns failure
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcPackTlvDataFailTest001, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = BuildDataHead(&pktHead, TEST_SEQ, FLAG_ACK, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = BuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    char *buf = TransTdcPackTlvData(&pktHead, 0, 0);
    EXPECT_EQ(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransTdcPackTlvDataFailTest002
 * @tc.desc: test tlvElement points to the end of elements when TransTdcPackTlvData fails before the loop
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcPackTlvDataFailTest002, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = BuildDataHead(&pktHead, TEST_SEQ, FLAG_ACK, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = BuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    char *buf = TransTdcPackTlvData(&pktHead, -static_cast<int32_t>(MAGICNUM_SIZE + TLVCOUNT_SIZE), 0);
    EXPECT_EQ(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransTdcPackTlvDataSuccTest001
 * @tc.desc: test tlvElement points to the end of elements when TransTdcPackTlvData succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcPackTlvDataSuccTest001, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = BuildDataHead(&pktHead, TEST_SEQ, FLAG_ACK, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = BuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    char *buf = TransTdcPackTlvData(&pktHead, tlvBufferSize, TEST_SEQ);
    EXPECT_NE(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    SoftBusFree(buf);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransTdcPackTlvDataNullElementTest001
 * @tc.desc: test TransTdcPackTlvData with null tlvElement and zero tlvCount
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcPackTlvDataNullElementTest001, TestSize.Level1)
{
    DataHead pktHead = { };

    char *buf = TransTdcPackTlvData(&pktHead, 0, 0);
    EXPECT_NE(nullptr, buf);
    EXPECT_EQ(nullptr, pktHead.tlvElement);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransProxyPackTlvDataFailTest001
 * @tc.desc: test tlvElement points to the end of elements when TransProxyPackTlvData returns failure
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvDataFailTest001, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = ProxyBuildTlvDataHead(&pktHead, TEST_SEQ, TEST_SEQ, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = ProxyBuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    uint8_t *buf = TransProxyPackTlvData(&pktHead, 0, 0);
    EXPECT_EQ(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransProxyPackTlvDataFailTest002
 * @tc.desc: test tlvElement points to the end of elements when TransProxyPackTlvData fails before the loop
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvDataFailTest002, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = ProxyBuildTlvDataHead(&pktHead, TEST_SEQ, TEST_SEQ, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = ProxyBuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    uint8_t *buf = TransProxyPackTlvData(&pktHead, -static_cast<int32_t>(MAGICNUM_SIZE + TLVCOUNT_SIZE), 0);
    EXPECT_EQ(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransProxyPackTlvDataSuccTest001
 * @tc.desc: test tlvElement points to the end of elements when TransProxyPackTlvData succeeds
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvDataSuccTest001, TestSize.Level1)
{
    DataHead pktHead = {};
    int32_t tlvBufferSize = 0;
    int32_t ret = ProxyBuildTlvDataHead(&pktHead, TEST_SEQ, TEST_SEQ, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    ret = ProxyBuildNeedAckTlvData(&pktHead, true, TEST_SEQ, &tlvBufferSize);
    ASSERT_EQ(SOFTBUS_OK, ret);
    uint8_t *base = pktHead.tlvElement;
    uint8_t tlvCount = pktHead.tlvCount;

    uint8_t *buf = TransProxyPackTlvData(&pktHead, tlvBufferSize, TEST_SEQ);
    EXPECT_NE(nullptr, buf);
    EXPECT_EQ(base + static_cast<size_t>(tlvCount) * sizeof(TlvElement), pktHead.tlvElement);
    SoftBusFree(buf);
    ReleaseDataHeadResource(&pktHead);
}

/*
 * @tc.name: TransProxyPackTlvDataNullElementTest001
 * @tc.desc: test TransProxyPackTlvData with null tlvElement and zero tlvCount
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackTlvDataNullElementTest001, TestSize.Level1)
{
    DataHead pktHead = {};

    uint8_t *buf = TransProxyPackTlvData(&pktHead, 0, 0);
    EXPECT_NE(nullptr, buf);
    EXPECT_EQ(nullptr, pktHead.tlvElement);
    SoftBusFree(buf);
}

/*
 * @tc.name: TransTdcUnPackAllTlvDataTest001
 * @tc.desc: test TransTdcUnPackAllTlvData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllTlvDataTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    uint32_t headSize = TEST_SEQ;
    bool flag = true;
    TcpDataTlvPacketHead head = {};
    DataBuf node = {};

    int32_t ret = TransTdcUnPackAllTlvData(channelId, nullptr, &headSize, &node, &flag);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackAllTlvData(channelId, &head, nullptr, &node, &flag);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackAllTlvData(channelId, &head, &headSize, nullptr, &flag);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackAllTlvData(channelId, &head, &headSize, &node, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: CheckBufLenAndCopyDataTest001
 * @tc.desc: test CheckBufLenAndCopyData returns SOFTBUS_DATA_NOT_ENOUGH when bufLen is less than headSize
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, CheckBufLenAndCopyDataTest001, TestSize.Level1)
{
    uint32_t bufLen = 0;
    uint32_t headSize = TEST_SEQ;
    char data[] = "test";
    int32_t ret = CheckBufLenAndCopyData(bufLen, headSize, data, nullptr);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);
}

/*
 * @tc.name: TransTdcUnPackDataTest001
 * @tc.desc: test TransTdcUnPackData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackDataTest001, TestSize.Level1)
{
    uint32_t plainLen = TEST_BUF_LEN_10;
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    node->data = static_cast<char *>(SoftBusCalloc(sizeof(char) * plainLen));
    ASSERT_NE(nullptr, node->data);
    node->w = static_cast<char *>(SoftBusCalloc(sizeof(char) * plainLen));
    ASSERT_NE(nullptr, node->w);
    const char *sessionKey = TEST_SESSION_KEY;
    char plain[TEST_BUF_LEN_10] = "testPlain";
    int32_t channelId = TEST_CHANNEL_ID;

    int32_t ret = TransTdcUnPackData(channelId, nullptr, plain, &plainLen, node);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackData(channelId, sessionKey, nullptr, &plainLen, node);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackData(channelId, sessionKey, plain, nullptr, node);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackData(channelId, sessionKey, plain, &plainLen, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(node->w);
    SoftBusFree(node->data);
    SoftBusFree(node);
}

/*
 * @tc.name: TransTdcParseTlvTest001
 * @tc.desc: test TransTdcParseTlv returns SOFTBUS_DATA_NOT_ENOUGH when data is insufficient
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcParseTlvTest001, TestSize.Level1)
{
    TcpDataTlvPacketHead *head = static_cast<TcpDataTlvPacketHead *>(SoftBusCalloc(sizeof(TcpDataTlvPacketHead)));
    ASSERT_NE(nullptr, head);
    char data[] = "testDataStringValue";
    uint32_t bufLen = strlen(data);
    uint32_t headSize = TEST_HEAD_SIZE_4;

    int32_t ret = TransTdcParseTlv(bufLen, data, head, &headSize);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);
    SoftBusFree(head);
}

/*
 * @tc.name: TransTdcUnPackAllDataTest001
 * @tc.desc: test TransTdcUnPackAllData returns SOFTBUS_INVALID_PARAM when node or flag is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllDataTest001, TestSize.Level1)
{
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    int32_t channelId = TEST_CHANNEL_ID;

    int32_t ret = TransTdcUnPackAllData(channelId, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcUnPackAllData(channelId, node, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    bool flag = true;
    ret = TransTdcUnPackAllData(channelId, nullptr, &flag);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    SoftBusFree(node);
}

/*
 * @tc.name: TransTdcUnPackAllDataTest002
 * @tc.desc: test TransTdcUnPackAllData returns SOFTBUS_INVALID_DATA_HEAD with valid node but no data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllDataTest002, TestSize.Level1)
{
    uint32_t plainLen = TEST_BUF_LEN_10;
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    node->data = static_cast<char *>(SoftBusCalloc(sizeof(char) * plainLen));
    ASSERT_NE(nullptr, node->data);
    node->w = static_cast<char *>(SoftBusCalloc(sizeof(char) * plainLen));
    ASSERT_NE(nullptr, node->w);
    char plain[TEST_BUF_LEN_10] = "testPlain";
    int32_t channelId = TEST_CHANNEL_ID;
    node->channelId = channelId;
    node->size = TEST_BUF_LEN_10;
    node->fd = TEST_SEQ;
    (void)strcpy_s(node->data, TEST_BUF_LEN_10, plain);
    (void)strcpy_s(node->w, TEST_BUF_LEN_10, plain);

    bool flag = true;
    int32_t ret = TransTdcUnPackAllData(channelId, node, &flag);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
    SoftBusFree(node->w);
    SoftBusFree(node->data);
    SoftBusFree(node);
}

/*
 * @tc.name: TransProxyPackD2DDataTest001
 * @tc.desc: test TransProxyPackD2DData returns nullptr when dataInfo is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DDataTest001, TestSize.Level1)
{
    uint32_t sliceNum = 0;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    uint32_t cnt = 0;
    uint32_t dataLen = 0;
    EXPECT_EQ(nullptr, TransProxyPackD2DData(nullptr, sliceNum, pktType, cnt, &dataLen));
}

/*
 * @tc.name: TransProxyPackD2DDataTest002
 * @tc.desc: test TransProxyPackD2DData returns nullptr when dataLen output is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DDataTest002, TestSize.Level1)
{
    uint32_t sliceNum = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    uint32_t cnt = 0;
    ProxyDataInfo dataInfo = {};
    EXPECT_EQ(nullptr, TransProxyPackD2DData(&dataInfo, sliceNum, pktType, cnt, nullptr));
}

/*
 * @tc.name: TransProxyPackD2DDataTest003
 * @tc.desc: test TransProxyPackD2DData returns nullptr with valid params but no output data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DDataTest003, TestSize.Level1)
{
    uint32_t sliceNum = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    uint32_t cnt = 0;
    uint32_t dataLen = 0;
    ProxyDataInfo dataInfo = {};
    EXPECT_EQ(nullptr, TransProxyPackD2DData(&dataInfo, sliceNum, pktType, cnt, &dataLen));
}

/*
 * @tc.name: TransProxyProcessD2DDataTest001
 * @tc.desc: test TransProxyProcessD2DData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyProcessD2DDataTest001, TestSize.Level1)
{
    PacketD2DHead dataHead = {};
    char data[] = "11111";
    int32_t businessType = 0;
    ProxyDataInfo dataInfo = {};

    int32_t ret = TransProxyProcessD2DData(nullptr, &dataHead, data, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyProcessD2DData(&dataInfo, nullptr, data, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyProcessD2DData(&dataInfo, &dataHead, nullptr, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyProcessD2DDataTest002
 * @tc.desc: test TransProxyProcessD2DData returns SOFTBUS_TRANS_INVALID_DATA_LENGTH when dataLen is zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyProcessD2DDataTest002, TestSize.Level1)
{
    ProxyDataInfo dataInfo = {};
    PacketD2DHead dataHead = {};
    char data[] = "11111";
    dataHead.dataLen = 0;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyProcessD2DData(&dataInfo, &dataHead, data, businessType);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
}

/*
 * @tc.name: TransProxyProcessD2DDataTest003
 * @tc.desc: test TransProxyProcessD2DData returns SOFTBUS_OK with valid data and D2D_VOICE type
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyProcessD2DDataTest003, TestSize.Level1)
{
    ProxyDataInfo dataInfo = {};
    PacketD2DHead dataHead = {};
    char data[] = "11111";
    dataHead.dataLen = 8;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyProcessD2DData(&dataInfo, &dataHead, data, businessType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    if (dataInfo.outData != nullptr) {
        SoftBusFree(dataInfo.outData);
    }
}

/*
 * @tc.name: TransProxyDecryptD2DDataTest001
 * @tc.desc: test TransProxyDecryptD2DData returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyDecryptD2DDataTest001, TestSize.Level1)
{
    int32_t businessType = 0;
    ProxyDataInfo dataInfo = {};
    char sessionKey[SHORT_SESSION_KEY_LENGTH] = "11111";
    unsigned char sessionCommonIv[BLE_BROADCAST_IV_LEN] = "111111";

    int32_t ret = TransProxyDecryptD2DData(businessType, nullptr, sessionKey, sessionCommonIv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyDecryptD2DData(businessType, &dataInfo, nullptr, sessionCommonIv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyDecryptD2DData(businessType, &dataInfo, sessionKey, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyDecryptD2DDataTest002
 * @tc.desc: test TransProxyDecryptD2DData returns SOFTBUS_INVALID_PARAM with D2D_VOICE and short input
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyDecryptD2DDataTest002, TestSize.Level1)
{
    char sessionKey[SHORT_SESSION_KEY_LENGTH] = "11111";
    unsigned char sessionCommonIv[BLE_BROADCAST_IV_LEN] = "111111";
    ProxyDataInfo dataInfo = {};
    dataInfo.inData = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>("11111"));
    dataInfo.inLen = 6;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyDecryptD2DData(businessType, &dataInfo, sessionKey, sessionCommonIv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyDecryptD2DDataTest003
 * @tc.desc: test TransProxyDecryptD2DData returns SOFTBUS_INVALID_PARAM with D2D_MESSAGE and short input
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyDecryptD2DDataTest003, TestSize.Level1)
{
    char sessionKey[SHORT_SESSION_KEY_LENGTH] = "11111";
    unsigned char sessionCommonIv[BLE_BROADCAST_IV_LEN] = "111111";
    ProxyDataInfo dataInfo = {};
    dataInfo.inData = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>("11111"));
    dataInfo.inLen = 6;
    int32_t businessType = BUSINESS_TYPE_D2D_MESSAGE;
    int32_t ret = TransProxyDecryptD2DData(businessType, &dataInfo, sessionKey, sessionCommonIv);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyD2DFirstSliceProcessTest001
 * @tc.desc: test TransProxyD2DFirstSliceProcess returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstSliceProcessTest001, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    int32_t businessType = 0;

    int32_t ret = TransProxyD2DFirstSliceProcess(nullptr, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyD2DFirstSliceProcess(&sliceProcessor, nullptr, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyD2DFirstSliceProcess(&sliceProcessor, &head, nullptr, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyD2DFirstSliceProcessTest002
 * @tc.desc: test TransProxyD2DFirstSliceProcess returns SOFTBUS_OK with PRIORITY_BYTES and valid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstSliceProcessTest002, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    head.priority = PROXY_CHANNEL_PRIORITY_BYTES;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2DFirstSliceProcess(&sliceProcessor, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    if (sliceProcessor.data != nullptr) {
        SoftBusFree(sliceProcessor.data);
    }
}

/*
 * @tc.name: TransProxyD2DFirstSliceProcessTest003
 * @tc.desc: test TransProxyD2DFirstSliceProcess returns SOFTBUS_INVALID_DATA_HEAD when sliceNum is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstSliceProcessTest003, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    head.priority = PROXY_CHANNEL_PRIORITY_MESSAGE;
    head.sliceNum = -1;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2DFirstSliceProcess(&sliceProcessor, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
}

/*
 * @tc.name: TransProxyPackD2DBytesTest001
 * @tc.desc: test TransProxyPackD2DBytes returns SOFTBUS_INVALID_PARAM when dataInfo or sessionKey is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DBytesTest001, TestSize.Level1)
{
    char sessionKey[] = "11111";
    SessionPktType flag = TRANS_SESSION_BYTES;
    int32_t ret = TransProxyPackD2DBytes(nullptr, sessionKey, flag, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ProxyDataInfo dataInfo = {};
    ret = TransProxyPackD2DBytes(&dataInfo, nullptr, flag, false);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyPackD2DBytesTest002
 * @tc.desc: test TransProxyPackD2DBytes returns encrypt error with valid params but no input data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DBytesTest002, TestSize.Level1)
{
    char sessionKey[] = "11111";
    SessionPktType flag = TRANS_SESSION_BYTES;
    ProxyDataInfo dataInfo = {};
    int32_t ret = TransProxyPackD2DBytes(&dataInfo, sessionKey, flag, false);
    EXPECT_EQ(SOFTBUS_TRANS_PROXY_SESS_ENCRYPT_ERR, ret);
}

/*
 * @tc.name: TransProxyPackD2DBytesTest003
 * @tc.desc: test TransProxyPackD2DBytes returns SOFTBUS_OK with valid input data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackD2DBytesTest003, TestSize.Level1)
{
    char sessionKey[] = "11111";
    SessionPktType flag = TRANS_SESSION_BYTES;
    ProxyDataInfo dataInfo = {};
    dataInfo.inData = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>("1111"));
    dataInfo.inLen = 4;
    int32_t ret = TransProxyPackD2DBytes(&dataInfo, sessionKey, flag, false);
    EXPECT_EQ(SOFTBUS_OK, ret);
    if (dataInfo.outData != nullptr) {
        SoftBusFree(dataInfo.outData);
    }
}

/*
 * @tc.name: TransProxyD2dDataLenCheckTest001
 * @tc.desc: test TransProxyD2dDataLenCheck returns error when len exceeds max for D2D types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2dDataLenCheckTest001, TestSize.Level1)
{
    uint32_t len = TEST_SEQ;
    BusinessType type = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2dDataLenCheck(len, type);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
    type = BUSINESS_TYPE_D2D_MESSAGE;
    ret = TransProxyD2dDataLenCheck(len, type);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
}

/*
 * @tc.name: TransProxyD2dDataLenCheckTest002
 * @tc.desc: test TransProxyD2dDataLenCheck returns SOFTBUS_OK with valid len for all types
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2dDataLenCheckTest002, TestSize.Level1)
{
    uint32_t len = 0;
    BusinessType type = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2dDataLenCheck(len, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = BUSINESS_TYPE_D2D_MESSAGE;
    ret = TransProxyD2dDataLenCheck(len, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
    type = BUSINESS_TYPE_MESSAGE;
    ret = TransProxyD2dDataLenCheck(len, type);
    EXPECT_EQ(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransProxyPackNewHeadD2DDataTest001
 * @tc.desc: test TransProxyPackNewHeadD2DData returns nullptr when dataInfo or dataLen is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackNewHeadD2DDataTest001, TestSize.Level1)
{
    uint16_t sliceNum = TEST_SEQ;
    int32_t cnt = 0;
    uint16_t dataLen = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    ProxyDataInfo dataInfo = {};

    EXPECT_EQ(nullptr, TransProxyPackNewHeadD2DData(&dataInfo, sliceNum, pktType, cnt, nullptr));
    EXPECT_EQ(nullptr, TransProxyPackNewHeadD2DData(nullptr, sliceNum, pktType, cnt, &dataLen));
}

/*
 * @tc.name: TransProxyPackNewHeadD2DDataTest002
 * @tc.desc: test TransProxyPackNewHeadD2DData returns non-null with valid output data
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyPackNewHeadD2DDataTest002, TestSize.Level1)
{
    uint16_t sliceNum = TEST_SEQ;
    int32_t cnt = 0;
    uint16_t dataLen = TEST_SEQ;
    SessionPktType pktType = TRANS_SESSION_BYTES;
    ProxyDataInfo dataInfo = {};
    dataInfo.outData = const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>("1111"));
    dataInfo.outLen = 4;

    uint8_t *sliceData = TransProxyPackNewHeadD2DData(&dataInfo, sliceNum, pktType, cnt, &dataLen);
    EXPECT_NE(nullptr, sliceData);
    SoftBusFree(sliceData);
}

/*
 * @tc.name: TransProxyD2DFirstNewHeadSliceProcessTest001
 * @tc.desc: test TransProxyD2DFirstNewHeadSliceProcess returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstNewHeadSliceProcessTest001, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    int32_t businessType = 0;

    int32_t ret = TransProxyD2DFirstNewHeadSliceProcess(nullptr, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyD2DFirstNewHeadSliceProcess(&sliceProcessor, nullptr, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyD2DFirstNewHeadSliceProcess(&sliceProcessor, &head, nullptr, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransProxyD2DFirstNewHeadSliceProcessTest002
 * @tc.desc: test TransProxyD2DFirstNewHeadSliceProcess returns SOFTBUS_INVALID_DATA_HEAD when sliceNum is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstNewHeadSliceProcessTest002, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    head.sliceNum = -1;
    int32_t businessType = 0;
    int32_t ret = TransProxyD2DFirstNewHeadSliceProcess(&sliceProcessor, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_INVALID_DATA_HEAD, ret);
}

/*
 * @tc.name: TransProxyD2DFirstNewHeadSliceProcessTest003
 * @tc.desc: test TransProxyD2DFirstNewHeadSliceProcess returns SOFTBUS_OK with PRIORITY_BYTES and valid params
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstNewHeadSliceProcessTest003, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    head.sliceNum = TEST_SEQ;
    head.priority = PROXY_CHANNEL_PRIORITY_BYTES;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2DFirstNewHeadSliceProcess(&sliceProcessor, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    if (sliceProcessor.data != nullptr) {
        SoftBusFree(sliceProcessor.data);
    }
}

/*
 * @tc.name: TransProxyD2DFirstNewHeadSliceProcessTest004
 * @tc.desc: test TransProxyD2DFirstNewHeadSliceProcess returns SOFTBUS_OK with PRIORITY_MESSAGE
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransProxyD2DFirstNewHeadSliceProcessTest004, TestSize.Level1)
{
    SliceProcessor sliceProcessor = {};
    SliceHead head = {};
    char data[] = "11111";
    uint32_t len = 6;
    head.sliceNum = TEST_SEQ;
    head.priority = PROXY_CHANNEL_PRIORITY_MESSAGE;
    int32_t businessType = BUSINESS_TYPE_D2D_VOICE;
    int32_t ret = TransProxyD2DFirstNewHeadSliceProcess(&sliceProcessor, &head, data, len, businessType);
    EXPECT_EQ(SOFTBUS_OK, ret);
    if (sliceProcessor.data != nullptr) {
        SoftBusFree(sliceProcessor.data);
    }
}

/*
 * @tc.name: TransTdcDecryptTest001
 * @tc.desc: test TransTdcDecrypt returns SOFTBUS_INVALID_PARAM when any param is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcDecryptTest001, TestSize.Level1)
{
    char outBuf[32] = {0};
    int32_t ret = TransTdcDecrypt(nullptr, nullptr, 0, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcDecrypt("key", nullptr, 0, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcDecrypt("key", "in", 0, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcDecrypt("key", "in", 0, outBuf, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcEncryptWithSeqTest001
 * @tc.desc: test TransTdcEncryptWithSeq returns SOFTBUS_INVALID_PARAM when sessionKey or info is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcEncryptWithSeqTest001, TestSize.Level1)
{
    EncrptyInfo enInfo = {};
    int32_t ret = TransTdcEncryptWithSeq("key", 0, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransTdcEncryptWithSeq(nullptr, 0, &enInfo);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TlvParseNullParamTest001
 * @tc.desc: test TransProxyParseTlv and TransTdcParseTlv return SOFTBUS_INVALID_PARAM when params are null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TlvParseNullParamTest001, TestSize.Level1)
{
    DataHeadTlvPacketHead head = {};
    int32_t ret = TransProxyParseTlv(0, nullptr, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyParseTlv(0, "data", nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransProxyParseTlv(0, "data", &head, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    ret = TransTdcParseTlv(0, nullptr, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    char testData[] = "data";
    ret = TransTdcParseTlv(0, testData, nullptr, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: BuildNeedAckTlvDataTest001
 * @tc.desc: test BuildNeedAckTlvData returns SOFTBUS_INVALID_PARAM when pktHead or tlvBufferSize is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, BuildNeedAckTlvDataTest001, TestSize.Level1)
{
    int32_t tlvBufferSize = TEST_SEQ;
    int32_t ret = BuildNeedAckTlvData(nullptr, true, 0, &tlvBufferSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    DataHead head = {};
    ret = BuildNeedAckTlvData(&head, false, 0, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = BuildNeedAckTlvData(nullptr, true, 0, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: ProxyBuildNeedAckTlvDataTest001
 * @tc.desc: test ProxyBuildNeedAckTlvData returns SOFTBUS_INVALID_PARAM when pktHead is null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, ProxyBuildNeedAckTlvDataTest001, TestSize.Level1)
{
    int32_t tlvBufferSize = TEST_SEQ;
    int32_t ret = ProxyBuildNeedAckTlvData(nullptr, true, 0, &tlvBufferSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = ProxyBuildNeedAckTlvData(nullptr, false, 0, &tlvBufferSize);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = ProxyBuildNeedAckTlvData(nullptr, true, 0, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: D2DBytesUtilityNullParamTest001
 * @tc.desc: test TransPackD2DToBytesExtraData, TransPackNewHeadD2DToBytesExtraData,
 *           and TransGenerateToBytesRandIv return SOFTBUS_INVALID_PARAM when params are null
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, D2DBytesUtilityNullParamTest001, TestSize.Level1)
{
    int32_t ret = TransPackD2DToBytesExtraData(nullptr, TRANS_SESSION_BYTES, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransPackNewHeadD2DToBytesExtraData(nullptr, TRANS_SESSION_BYTES, 0);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    unsigned char iv = 0;
    uint32_t nonce = TEST_SEQ;
    ret = TransGenerateToBytesRandIv(nullptr, &nonce);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
    ret = TransGenerateToBytesRandIv(&iv, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcRecvFirstDataTest003
 * @tc.desc: test TransTdcRecvFirstData returns SOFTBUS_TRANS_INVALID_DATA_LENGTH when len is zero
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvFirstDataTest003, TestSize.Level1)
{
    size_t len = 0;
    char recvBuf[TEST_BUF_LEN_10] = {0};
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = 0;
    int32_t recvLen = 0;
    int32_t ret = TransTdcRecvFirstData(channelId, recvBuf, &recvLen, fd, len);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
}

/*
 * @tc.name: TransTdcRecvMtpMsgTest001
 * @tc.desc: test TransTdcRecvMtpMsg returns SOFTBUS_INVALID_PARAM when any param is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvMtpMsgTest001, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = 0;
    int32_t recvLen = 0;
    char buf[TEST_BUF_LEN_10] = {0};
    SoftBusIovec iov = {};
    iov.iov_base = buf;
    iov.iov_len = sizeof(buf);

    int32_t ret = TransTdcRecvMtpMsg(channelId, fd, nullptr, &recvLen);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    SoftBusMsgHdr msg = {};
    ret = TransTdcRecvMtpMsg(channelId, fd, &msg, &recvLen);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    ret = TransTdcRecvMtpMsg(channelId, fd, &msg, nullptr);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);

    msg.msg_iov = nullptr;
    ret = TransTdcRecvMtpMsg(channelId, fd, &msg, &recvLen);
    EXPECT_EQ(SOFTBUS_INVALID_PARAM, ret);
}

/*
 * @tc.name: TransTdcRecvMtpMsgTest002
 * @tc.desc: test TransTdcRecvMtpMsg returns SOFTBUS_TRANS_INVALID_DATA_LENGTH with invalid iov_len
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvMtpMsgTest002, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = 0;
    int32_t recvLen = 0;
    char buf[TEST_BUF_LEN_10] = {0};
    SoftBusIovec iov = {};
    iov.iov_base = buf;
    iov.iov_len = 0;
    SoftBusMsgHdr msg = {};
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    int32_t ret = TransTdcRecvMtpMsg(channelId, fd, &msg, &recvLen);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);

    iov.iov_len = g_dataBufferMaxLen + TEST_BUF_LEN_10;
    ret = TransTdcRecvMtpMsg(channelId, fd, &msg, &recvLen);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);
}

/*
 * @tc.name: TransTdcRecvMtpMsgTest003
 * @tc.desc: test TransTdcRecvMtpMsg returns recv failure error when fd is invalid
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcRecvMtpMsgTest003, TestSize.Level1)
{
    int32_t channelId = TEST_CHANNEL_ID;
    int32_t fd = -1;
    int32_t recvLen = 0;
    char buf[TEST_BUF_LEN_10] = {0};
    SoftBusIovec iov = {};
    iov.iov_base = buf;
    iov.iov_len = sizeof(buf);
    SoftBusMsgHdr msg = {};
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    uint32_t oldMaxLen = g_dataBufferMaxLen;
    g_dataBufferMaxLen = MIN_BUF_LEN;
    int32_t ret = TransTdcRecvMtpMsg(channelId, fd, &msg, &recvLen);
    g_dataBufferMaxLen = oldMaxLen;
    EXPECT_NE(SOFTBUS_OK, ret);
}

/*
 * @tc.name: TransTdcParseTlvTest002
 * @tc.desc: test TransTdcParseTlv skips unknown tlv type and returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcParseTlvTest002, TestSize.Level1)
{
    char data[] = {
        0, 0, 0, 0,
        static_cast<char>(1),
        static_cast<char>(0xFF),
        static_cast<char>(2),
        static_cast<char>(0xAA),
        static_cast<char>(0xBB),
    };
    uint32_t bufLen = sizeof(data);
    TcpDataTlvPacketHead head = {};
    uint32_t headSize = 0;

    int32_t ret = TransTdcParseTlv(bufLen, data, &head, &headSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(bufLen, headSize);
}

/*
 * @tc.name: TransTdcParseTlvTest003
 * @tc.desc: test TransTdcParseTlv parses multi tlv elements and returns SOFTBUS_OK
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcParseTlvTest003, TestSize.Level1)
{
    char data[] = {
        0, 0, 0, 0,
        static_cast<char>(3),
        static_cast<char>(TLV_TYPE_INNER_SEQ),
        static_cast<char>(4),
        static_cast<char>(0x01), static_cast<char>(0x02), static_cast<char>(0x03), static_cast<char>(0x04),
        static_cast<char>(TLV_TYPE_FLAG),
        static_cast<char>(4),
        static_cast<char>(0x05), static_cast<char>(0x06), static_cast<char>(0x07), static_cast<char>(0x08),
        static_cast<char>(TLV_TYPE_NEED_ACK),
        static_cast<char>(1),
        static_cast<char>(0x01),
    };
    uint32_t bufLen = sizeof(data);
    TcpDataTlvPacketHead head = {};
    uint32_t headSize = 0;

    int32_t ret = TransTdcParseTlv(bufLen, data, &head, &headSize);
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(bufLen, headSize);
    EXPECT_EQ(0x04030201, head.seq);
    EXPECT_EQ(0x08070605u, head.flags);
    EXPECT_EQ(true, head.needAck);
}

/*
 * @tc.name: TransTdcParseTlvTest004
 * @tc.desc: test TransTdcParseTlv returns SOFTBUS_DATA_NOT_ENOUGH when tlv value is incomplete
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcParseTlvTest004, TestSize.Level1)
{
    char data[] = {
        0, 0, 0, 0,
        static_cast<char>(1),
        static_cast<char>(TLV_TYPE_DATA_SEQ),
        static_cast<char>(4),
        static_cast<char>(0x01),
        static_cast<char>(0x02),
    };
    uint32_t bufLen = sizeof(data);
    TcpDataTlvPacketHead head = {};
    uint32_t headSize = 0;

    int32_t ret = TransTdcParseTlv(bufLen, data, &head, &headSize);
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);
}

/*
 * @tc.name: TransTdcUnPackAllDataTest003
 * @tc.desc: test TransTdcUnPackAllData returns SOFTBUS_TRANS_INVALID_DATA_LENGTH with illegal dataLen
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllDataTest003, TestSize.Level1)
{
    char data[DC_DATA_HEAD_SIZE + TEST_BUF_LEN_10] = {0};
    DataBuf node = {};
    node.data = data;
    node.w = data + sizeof(data);
    node.size = sizeof(data);
    node.channelId = TEST_CHANNEL_ID;
    bool flag = false;
    uint32_t oldMaxLen = g_dataBufferMaxLen;

    TcpDataPacketHead head = {};
    head.magicNumber = SoftBusHtoLl(MAGIC_NUMBER);
    head.seq = static_cast<int32_t>(SoftBusHtoLl(TEST_SEQ));
    head.flags = SoftBusHtoLl(TEST_SEQ);
    head.dataLen = SoftBusHtoLl(TEST_BUF_LEN_10);
    ASSERT_EQ(EOK, memcpy_s(data, sizeof(data), &head, sizeof(TcpDataPacketHead)));
    g_dataBufferMaxLen = 0;
    int32_t ret = TransTdcUnPackAllData(TEST_CHANNEL_ID, &node, &flag);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);

    head.dataLen = SoftBusHtoLl(static_cast<uint32_t>(MIN_BUF_LEN));
    ASSERT_EQ(EOK, memcpy_s(data, sizeof(data), &head, sizeof(TcpDataPacketHead)));
    g_dataBufferMaxLen = MIN_BUF_LEN;
    ret = TransTdcUnPackAllData(TEST_CHANNEL_ID, &node, &flag);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);

    head.dataLen = SoftBusHtoLl(OVERHEAD_LEN);
    ASSERT_EQ(EOK, memcpy_s(data, sizeof(data), &head, sizeof(TcpDataPacketHead)));
    ret = TransTdcUnPackAllData(TEST_CHANNEL_ID, &node, &flag);
    EXPECT_EQ(SOFTBUS_TRANS_INVALID_DATA_LENGTH, ret);

    g_dataBufferMaxLen = oldMaxLen;
}

/*
 * @tc.name: TransTdcUnPackAllDataTest004
 * @tc.desc: test TransTdcUnPackAllData resizes data buffer when pkgLen exceeds node size
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllDataTest004, TestSize.Level1)
{
    uint32_t nodeSize = DC_DATA_HEAD_SIZE + TEST_BUF_LEN_10;
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    node->data = static_cast<char *>(SoftBusCalloc(nodeSize));
    ASSERT_NE(nullptr, node->data);
    uint32_t bufLen = DC_DATA_HEAD_SIZE + TEST_HEAD_SIZE_4;
    node->w = node->data + bufLen;
    node->size = nodeSize;
    node->channelId = TEST_CHANNEL_ID;

    TcpDataPacketHead head = {};
    head.magicNumber = SoftBusHtoLl(MAGIC_NUMBER);
    head.seq = static_cast<int32_t>(SoftBusHtoLl(TEST_SEQ));
    head.flags = SoftBusHtoLl(TEST_SEQ);
    head.dataLen = SoftBusHtoLl(OVERHEAD_LEN + TEST_BUF_LEN_10);
    ASSERT_EQ(EOK, memcpy_s(node->data, nodeSize, &head, sizeof(TcpDataPacketHead)));

    uint32_t oldMaxLen = g_dataBufferMaxLen;
    g_dataBufferMaxLen = MIN_BUF_LEN;
    bool flag = false;
    int32_t ret = TransTdcUnPackAllData(TEST_CHANNEL_ID, node, &flag);
    g_dataBufferMaxLen = oldMaxLen;
    EXPECT_EQ(SOFTBUS_OK, ret);
    EXPECT_EQ(true, flag);
    EXPECT_EQ(OVERHEAD_LEN + TEST_BUF_LEN_10 + DC_DATA_HEAD_SIZE, node->size);
    EXPECT_EQ(bufLen, static_cast<uint32_t>(node->w - node->data));
    SoftBusFree(node->data);
    SoftBusFree(node);
}

/*
 * @tc.name: TransTdcUnPackAllDataTest005
 * @tc.desc: test TransTdcUnPackAllData returns SOFTBUS_DATA_NOT_ENOUGH when bufLen less than pkgLen
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransProcessDataTest, TransTdcUnPackAllDataTest005, TestSize.Level1)
{
    uint32_t nodeSize = MIN_BUF_LEN;
    DataBuf *node = static_cast<DataBuf *>(SoftBusCalloc(sizeof(DataBuf)));
    ASSERT_NE(nullptr, node);
    node->data = static_cast<char *>(SoftBusCalloc(nodeSize));
    ASSERT_NE(nullptr, node->data);
    uint32_t bufLen = DC_DATA_HEAD_SIZE + TEST_HEAD_SIZE_4;
    node->w = node->data + bufLen;
    node->size = nodeSize;
    node->channelId = TEST_CHANNEL_ID;

    TcpDataPacketHead head = {};
    head.magicNumber = SoftBusHtoLl(MAGIC_NUMBER);
    head.seq = static_cast<int32_t>(SoftBusHtoLl(TEST_SEQ));
    head.flags = SoftBusHtoLl(TEST_SEQ);
    head.dataLen = SoftBusHtoLl(OVERHEAD_LEN + TEST_BUF_LEN_10);
    ASSERT_EQ(EOK, memcpy_s(node->data, nodeSize, &head, sizeof(TcpDataPacketHead)));

    uint32_t oldMaxLen = g_dataBufferMaxLen;
    g_dataBufferMaxLen = MIN_BUF_LEN;
    bool flag = false;
    int32_t ret = TransTdcUnPackAllData(TEST_CHANNEL_ID, node, &flag);
    g_dataBufferMaxLen = oldMaxLen;
    EXPECT_EQ(SOFTBUS_DATA_NOT_ENOUGH, ret);
    SoftBusFree(node->data);
    SoftBusFree(node);
}
} // namespace OHOS
