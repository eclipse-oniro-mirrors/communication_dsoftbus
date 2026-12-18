/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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
#include "kernel/notify_relay_server.h"
#include "instance_mgr.h"
#include "notify_path_mgr.h"
#include "mockcpp/mokc.h"
#include <securec.h>

#define TEST_CORE_ID 1
#define TEST_PID 8
#define TEST_INSTANCE_ID 888

extern "C" {
    int register_relay_instance(relay_req_msg *req, relay_resp_msg *resp, on_notify_callback cb, void *userData);
    int get_relay_path_info(relay_req_msg *req_msg, relay_resp_msg *resp);
}

class NotifyRelayServerTest : public ::testing::Test {
public:
    void SetUp() override {
    }
    void TearDown() override
    {
        GlobalMockObject::reset();
    }
};

// 模拟回调函数
void mockCallback(notify_event_t *event, void *userData)
{
    // 模拟回调函数的实现
}

TEST_F(NotifyRelayServerTest, RegisterInstanceSucc)
{
    notify_id_t id = {TEST_PID, TEST_CORE_ID, TEST_INSTANCE_ID};
    const notify_id_t *req_id;
    relay_req_msg req = {REGISTER_INSTANCE, sizeof(notify_id_t), {0}};
    relay_resp_msg resp;
    ASSERT_EQ(memcpy_s(req.data_buf, sizeof(req.data_buf), &id, sizeof(id)), EOK);

    MOCKER(add_instance)
    .expects(once())
    .with(spy(req_id), eq(&mockCallback), eq((void*)nullptr))
    .will(returnValue(0));

    int ret = register_relay_instance(&req, &resp, mockCallback, nullptr);
    EXPECT_EQ(ret, 0);
    EXPECT_EQ(resp.return_code, 0);
    EXPECT_EQ(resp.data_len, 0);
    EXPECT_EQ(req_id->core_id, id.core_id);
    EXPECT_EQ(req_id->pid, id.pid);
    EXPECT_EQ(req_id->instance_id, id.instance_id);
}

TEST_F(NotifyRelayServerTest, RegisterInstanceReqNull)
{
    relay_resp_msg resp;
    int ret = register_relay_instance(nullptr, &resp, mockCallback, nullptr);

    EXPECT_NE(ret, 0);
    EXPECT_NE(resp.return_code, 0);
    EXPECT_EQ(resp.data_len, 0);
}

TEST_F(NotifyRelayServerTest, RegisterInstanceRespNull)
{
    notify_id_t id = {TEST_PID, TEST_CORE_ID, TEST_INSTANCE_ID};
    const notify_id_t *req_id;
    relay_req_msg req = {REGISTER_INSTANCE, sizeof(notify_id_t), {0}};
    ASSERT_EQ(memcpy_s(req.data_buf, sizeof(req.data_buf), &id, sizeof(id)), EOK);

    MOCKER(add_instance)
    .expects(once())
    .with(spy(req_id), eq(&mockCallback), eq((void*)nullptr))
    .will(returnValue(0));

    int ret = register_relay_instance(&req, nullptr, mockCallback, (void*)nullptr);
    EXPECT_NE(ret, 0);
}

notify_path_t pathes[MAX_PATH_TYPE];
static notify_path_info_t get_notify_path_info_stub(path_type pt)
{
    if (pt > MAX_PATH_TYPE) {
        return {0, nullptr};
    }
    if (pt == MAX_PATH_TYPE) {
        return {MAX_PATH_TYPE, pathes};
    }
    return {1, &pathes[pt]};
}
