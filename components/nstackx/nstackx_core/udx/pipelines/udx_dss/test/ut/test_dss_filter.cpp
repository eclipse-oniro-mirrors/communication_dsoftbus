/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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

#include <thread>
#include <chrono>
#include <vector>
#include <linux/dma-heap.h>
#include <fcntl.h>
#include "mock.h"
#include "buffer.h"
#include "pipeline.h"
#include "udx_dss_filter.h"

class TestDssFilter : public ::testing::Test {
protected:
    std::shared_ptr<UdxDssFilter> m_dssFilter = nullptr;
    int m_fd = -1;

protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }
};

TEST_F(TestDssFilter, TestDssFilterCreate)
{
    UdxPipeline pipeline = UdxPipeline();
    std::shared_ptr<UdxDssFilter> m_dssFilter =
        std::dynamic_pointer_cast<UdxDssFilter>(pipeline.CreateUdxFilter(UDX_DSS_FILTER_NAME, UDX_DSS_SERVICE_DEV));
    if (m_dssFilter == nullptr) {
        std::cerr << "CreatePipeline: failed to create dss filter."
                  << std::endl;
    }
    std::cerr << " create dss filter done." << std::endl;
    ASSERT_TRUE(m_dssFilter != nullptr);
}
