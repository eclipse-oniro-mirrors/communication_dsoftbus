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
 * @tc.desc: TransConvertNstackxErrCode maps a negative nstackx error code to
 *           SOFTBUS_TRANS_NSTACKX_ERR_BASE + |errCode| (AC-1.1).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_001, TestSize.Level1)
{
    EXPECT_EQ(TransConvertNstackxErrCode(-1), SOFTBUS_TRANS_NSTACKX_ERR_BASE + 1);
}

/*
 * @tc.name: TransConvertNstackxErrCodeTest_002
 * @tc.desc: TransConvertNstackxErrCode maps several negative nstackx error
 *           codes (-2, -17) to base + absolute value, never leaking the
 *           original nstackx value (AC-1.1, AC-1.3).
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
 * @tc.desc: TransConvertNstackxErrCode returns the base value for a zero error
 *           code (edge case; the Listener callback success path is handled
 *           separately by the caller and does not invoke this function).
 * @tc.type: FUNC
 * @tc.require:
 */
HWTEST_F(TransNstackxErrCodeTest, TransConvertNstackxErrCodeTest_003, TestSize.Level1)
{
    EXPECT_EQ(TransConvertNstackxErrCode(0), SOFTBUS_TRANS_NSTACKX_ERR_BASE);
}

} // namespace OHOS
