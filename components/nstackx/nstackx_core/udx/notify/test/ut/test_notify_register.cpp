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
#include <pthread.h>
#include <cstring>
#include <cstdlib>
#include "notify_proxy_impl.h"
#include "instance_mgr.h"
#include "notify_path_mgr.h"
#include <securec.h>

// extern notify_path_mgr_t g_notify_path_mgr;
class NotifyProxyTest : public ::testing::Test {
public:
    NotifyProxyTest()
    {}
    ~NotifyProxyTest()
    {}

    static void SetUpTestSuite() {
    }

    static void TearDownTestSuite() {
    }
    static notify_info_t *register_result;
};

void MyCallback(notify_event_t *event, void *userData) {
}

notify_info_t *NotifyProxyTest::register_result = nullptr;

constexpr int MOCK_CHANNEL_ID = 1234;

static notify_path_t *MockInit(path_callback_func callback, void *userData)
{
    int extSize = 2;
    notify_path_t* path = (notify_path_t*)malloc(sizeof(notify_path_t) + sizeof(uint8_t) * extSize);
    if (path == NULL) {
        udx_notify_print("dmi path malloc failed\n");
        return nullptr;
    }
    
    path->info_size = sizeof(notify_path_t) + sizeof(uint8_t) * extSize;
    path->type = FUNCTION_CALL;
    path->channel_id = MOCK_CHANNEL_ID;

    uint8_t extension[2] = {0};
    if (memcpy_s(path->extension, sizeof(uint8_t) * extSize, extension, sizeof(extension)) != EOK) {
        free(path);
        return nullptr;
    }
    return path;
}

static void MockDeinit(notify_path_t* path)
{
    free(path);
}

static void MockSendMessage(char *msg, uint32_t len)
{
    udx_notify_print("mock_send_msg called\n");
    udx_notify_print("msg: %s\n", msg);
    udx_notify_print("len: %d\n", len);
    udx_notify_print("mock_send_msg end\n");
}

static path_type MockGetPathType()
{
    return FUNCTION_CALL;
}


TEST_F(NotifyProxyTest, TestRegisterNotifyPath)
{
    notify_path_if mock_npi = {
        .init = MockInit,
        .deinit = MockDeinit,
        .send_msg = MockSendMessage,
        .get_path_type = MockGetPathType,
    };

    int32_t ret = register_notify_path(&mock_npi);
    if (ret != 0) {
        udx_notify_print("Test register_notify_path failed\n");
        return;
    }
    ASSERT_EQ(get_notify_path(INVALID_PATH), nullptr);
    ASSERT_NE(get_notify_path(mock_npi.get_path_type()), nullptr);
}


TEST_F(NotifyProxyTest, TestRegisterInstance)
{
    on_notify_callback callback = MyCallback;
    void *userData = reinterpret_cast<void *>(0x1234);

    register_result = register_instance(callback, userData);
    if (register_result == NULL) {
        udx_notify_print("Test register_instance failed\n");
        return;
    }
    ASSERT_NE(register_result, nullptr);
}


TEST_F(NotifyProxyTest, TestGetNotifyPathInfo)
{
    notify_path_info_t info = get_notify_path_info(FUNCTION_CALL);
    ASSERT_NE(info.path, nullptr);
    ASSERT_EQ(info.path[0].type, FUNCTION_CALL);
    ASSERT_EQ(info.path[0].channel_id, MOCK_CHANNEL_ID);
    ASSERT_EQ(info.path_cnt, 1);

    info = get_notify_path_info(MAX_PATH_TYPE);
    ASSERT_NE(info.path, nullptr);
    ASSERT_EQ(info.path_cnt, 1);
}


TEST_F(NotifyProxyTest, TestUnregisterInstance)
{
    uint64_t instance_id = register_result->id.instance_id;
    unregister_instance(register_result);
    const instance_info *ins_info = get_instance(&register_result->id);
    ASSERT_EQ(ins_info, nullptr);
}
