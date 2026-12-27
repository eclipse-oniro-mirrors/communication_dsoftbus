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

#include <gtest/gtest.h>
#include "mockcpp/mokc.h"
#include "instance_mgr.h"
#include <pthread.h>

#define TEST_CORE_ID 2
#define TEST_PID 10
#define TEST_INS_ID 100
constexpr int TEST_INSTANCE_COUNT = 10;
class InstanceMgrTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        init_instance_mgr();
    }

    void TearDown() override
    {
        deinit_instance_mgr();
        GlobalMockObject::reset();
    }
};

// 测试添加
TEST_F(InstanceMgrTest, AddInstance)
{
    notify_id_t id = {TEST_PID, TEST_CORE_ID, TEST_INS_ID};
    on_notify_callback callback = [](notify_event_t *event, void *userData) {};
    void* userData = nullptr;

    instance_info* instance = get_instance(&id);
    ASSERT_EQ(instance, nullptr);

    int ret = add_instance(&id, callback, userData);
    EXPECT_EQ(ret, 0);

    instance = get_instance(&id);
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(instance->id.core_id, TEST_CORE_ID);
    EXPECT_EQ(instance->id.pid, TEST_PID);
    EXPECT_EQ(instance->id.instance_id, TEST_INS_ID);
}

// 添加后测试删除
TEST_F(InstanceMgrTest, DelInstance)
{
    notify_id_t id = {TEST_PID, TEST_CORE_ID, TEST_INS_ID};
    on_notify_callback callback = [](notify_event_t *event, void *userData) {};
    void* userData = nullptr;

    instance_info* instance = get_instance(&id);
    ASSERT_EQ(instance, nullptr);

    int ret = add_instance(&id, callback, userData);
    EXPECT_EQ(ret, 0);

    instance = get_instance(&id);
    ASSERT_NE(instance, nullptr);

    ret = del_instance(&id);
    EXPECT_EQ(ret, 0);

    instance = get_instance(&id);
    ASSERT_EQ(instance, nullptr);
}

// 测试添加10个ins，数量是否都正常
TEST_F(InstanceMgrTest, GetInstanceCnt)
{
    notify_id_t id = {TEST_PID, TEST_CORE_ID, TEST_INS_ID};
    on_notify_callback callback = [](notify_event_t *event, void *userData) {};
    void* userData = nullptr;
    int cnt = 0;

    int ret = get_instance_cnt();
    ASSERT_EQ(ret, cnt);

    for (int i = 0; i < TEST_INSTANCE_COUNT; ++i) {
        ret = add_instance(&id, callback, userData);
        ASSERT_EQ(ret, 0);
        cnt++;

        ret = get_instance_cnt();
        ASSERT_EQ(ret, cnt);
        id.instance_id++;
    }
}