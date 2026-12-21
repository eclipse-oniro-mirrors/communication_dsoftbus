/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include <cstdint>

#include <gtest/gtest.h>

#include "trans_nstackx_errcode.c"

using namespace testing::ext;

namespace OHOS {

class TransNstackxErrCodeTest : public testing::Test {
public:
    TransNstackxErrCodeTest()
    {}
    ~TransNstackxErrCodeTest()
    {}
    static void SetUpTestCase(void)
    {}
    static void TearDownTestCase(void)
    {}
    void SetUp() override
    {}
    void TearDown() override
    {}
};

/*
 * @tc.name: TransConvertNstackxErrCodeTest_001
 * @tc.desc: -1 maps to base+1 (AC-1.1).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_001, TestSize.Level1)
{
    EXPECT_EQ(TransConvertNstackxErrCode(-1), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 1);
}

/*
 * @tc.name: TransConvertNstackxErrCodeTest_002
 * @tc.desc: -2/-17 map to base+|errCode|; raw value not leaked (AC-1.1, AC-1.3).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_002, TestSize.Level1)
{
    EXPECT_EQ(TransConvertNstackxErrCode(-2), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 2);
    EXPECT_EQ(TransConvertNstackxErrCode(-17), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 17);
    EXPECT_NE(TransConvertNstackxErrCode(-1), -1);
}

/*
 * @tc.name: TransConvertNstackxErrCodeTest_003
 * @tc.desc: 0 is out-of-bounds -> reserved base (4096th slot).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_003, TestSize.Level1)
{
    EXPECT_EQ(TransConvertNstackxErrCode(0), SOFTBUS_TRANS_NSTACKX_ERR_BASE);
}

/*
 * @tc.name: TransConvertNstackxErrCodeTest_004
 * @tc.desc: -4095 (max) -> base+4095; -4096/-10000 (out-of-range) -> base.
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_004, TestSize.Level1)
{
    int32_t reservedSlot = SOFTBUS_TRANS_NSTACKX_ERR_BASE;
    EXPECT_EQ(TransConvertNstackxErrCode(-4095), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 4095);
    EXPECT_EQ(TransConvertNstackxErrCode(-4094), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 4094);
    EXPECT_EQ(TransConvertNstackxErrCode(-4096), reservedSlot);
    EXPECT_EQ(TransConvertNstackxErrCode(-10000), reservedSlot);
}

} // namespace OHOS
