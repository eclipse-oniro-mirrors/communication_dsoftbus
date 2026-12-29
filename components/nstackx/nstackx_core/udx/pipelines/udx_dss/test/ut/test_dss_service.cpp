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
#include "udx_dss.h"

class TestDssService : public ::testing::Test {
protected:

protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }
};

TEST_F(TestDssService, TestDssServiceInit)
{
    int ret;
    UdxDssService dssService = UdxDssService();
    ret = dssService.Init();

    std::cerr << " create dss service done." << std::endl;
    ASSERT_TRUE(ret != -1);
}

TEST_F(TestDssService, TestDssServicePrepare)
{
    int ret;
    UdxDssService dssService = UdxDssService();
    ret = dssService.Init();
    if (ret == -1) {
        std::cerr << " create dss service failed." << std::endl;
        return;
    }
    ret = dssService.Prepare();
    std::cerr << " prepare dss service done." << std::endl;
    ASSERT_TRUE(ret != -1);
}

TEST_F(TestDssService, TestDssServiceStart)
{
    int ret;
    UdxDssService dssService = UdxDssService();
    ret = dssService.Init();
    if (ret == -1) {
        std::cerr << " create dss service failed." << std::endl;
        return;
    }
    ret = dssService.Prepare();

    ret = dssService.Start();
    std::cerr << " start dss service done." << std::endl;
    ASSERT_TRUE(ret != -1);
}

TEST_F(TestDssService, TestDssServiceStop)
{
    int ret;
    UdxDssService dssService = UdxDssService();
    ret = dssService.Init();
    if (ret == -1) {
        std::cerr << " create dss service failed." << std::endl;
        return;
    }
    ret = dssService.Prepare();
    ret = dssService.Start();
    ret = dssService.Stop();
    std::cerr << " stop dss service done." << std::endl;
    ASSERT_TRUE(ret != -1);
}