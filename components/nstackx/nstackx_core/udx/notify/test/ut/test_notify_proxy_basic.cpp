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
#include "notify_proxy_if.h"
#include <cstring>
#include <securec.h>

#include "notify_proxy_if.h"

#include "notify_path_mgr.h"
#include "notify_path.h"
#include <cstdlib>
#include <cstring>
// Mock path implementation for testing
static notify_path_t* mock_path_init(path_callback_func cb, void* userData)
{
    notify_path_t* path = (notify_path_t*)malloc(sizeof(notify_path_t));
    if (path != NULL) {
        path->info_size = sizeof(notify_path_t);
        path->type = FUNCTION_CALL;
        path->channel_id = 0;
    }
    return path;
}

static void mock_path_deinit(notify_path_t* path)
{
    if (path != NULL) {
        free(path);
    }
}

static void mock_path_send_msg(char *msg, uint32_t len)
{
    // Mock implementation - do nothing
}

static path_type mock_path_get_path_type()
{
    return FUNCTION_CALL;
}

// Mock path interface
static notify_path_if mock_path_interface = {
    .init = mock_path_init,
    .deinit = mock_path_deinit,
    .send_msg = mock_path_send_msg,
    .get_path_type = mock_path_get_path_type
};

#define MAX_INSTANCE_NUM 256
constexpr int INVALID_CORE_ID = 99;
// Mock callback function for testing
static bool g_callbackCalled = false;
static notify_event_t g_received_event;

void mock_callback(notify_event_t *event, void *userData)
{
    g_callbackCalled = true;
    EXPECT_EQ(memcpy_s(&g_received_event, sizeof(g_received_event), event, sizeof(notify_event_t)), EOK);
}

// Test fixture for notify proxy
class NotifyProxyTest : public ::testing::Test {
protected:
    notify_info_t* instance1;
    notify_info_t* instance2;
    
    void SetUp() override
    {
        // Initialize test variables
        g_callbackCalled = false;
        register_notify_path((notify_path_if *)&mock_path_interface);
        ASSERT_EQ(memset_s(&g_received_event, sizeof(g_received_event), 0, sizeof(notify_event_t)), EOK);
        
        // Register two instances for testing
        instance1 = register_instance(mock_callback, nullptr);
        instance2 = register_instance(mock_callback, nullptr);
    }
    
    void TearDown() override
    {
        // Unregister instances
        if (instance1 != nullptr) {
            unregister_instance(instance1);
        }
        if (instance2 != nullptr) {
            unregister_instance(instance2);
        }
    }
};

// Test register_instance function
TEST_F(NotifyProxyTest, RegisterInstanceTest)
{
    // Test successful registration
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    
    // Test registration with null callback
    notify_info_t* null_instance = register_instance(nullptr, nullptr);
    ASSERT_EQ(null_instance, nullptr);
}

// Test unregister_instance function
TEST_F(NotifyProxyTest, UnregisterInstanceTest)
{
    // Test successful unregistration
    ASSERT_NE(instance1, nullptr);
    unregister_instance(instance1);
    instance1 = nullptr; // Mark as unregistered
    
    // Test unregistering null instance
    unregister_instance(nullptr);
}

// Test link_instance function
TEST_F(NotifyProxyTest, LinkInstanceTest)
{
    // Test successful linking
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    
    int32_t result = link_instance(instance1, instance2);
    EXPECT_EQ(result, 0);
    
    // Test linking with null parameters
    result = link_instance(nullptr, instance2);
    EXPECT_EQ(result, -1);
    
    result = link_instance(instance1, nullptr);
    EXPECT_EQ(result, -1);
}

// Test unlink_instance function
TEST_F(NotifyProxyTest, UnlinkInstanceTest)
{
    // Link first, then unlink
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    
    link_instance(instance1, instance2);
    unlink_instance(instance1, instance2);
    
    // Test unlinking with null parameters
    unlink_instance(nullptr, instance2);
    unlink_instance(instance1, nullptr);
}

// Test notify function
TEST_F(NotifyProxyTest, NotifyTest)
{
    // Test notify without linking
    ASSERT_NE(instance1, nullptr);
    notify_event_t event;
    ASSERT_EQ(memset_s(&event, sizeof(event), 0, sizeof(event)), EOK);
    event.sender_id = instance1->id;
    event.receiver_id = instance2->id;
    
    int32_t result = notify(&(instance1->id), &event);
    EXPECT_EQ(result, -1);  // Should fail because not linked
    
    // Link instances and test notify
    link_instance(instance1, instance2);
    result = notify(&(instance1->id), &event);
    EXPECT_NE(result, -1);
    
    result = notify(&(instance1->id), nullptr);
    EXPECT_EQ(result, -1);
}

// Test invalid core ID in notify
TEST_F(NotifyProxyTest, NotifyInvalidCoreTest)
{
    ASSERT_NE(instance1, nullptr);
    notify_event_t event;
    ASSERT_EQ(memset_s(&event, sizeof(event), 0, sizeof(event)), EOK);
    
    // Modify core ID to invalid value
    notify_id_t invalid_id = instance1->id;
    invalid_id.core_id = INVALID_CORE_ID;
    
    int32_t result = notify(&invalid_id, &event);
    EXPECT_EQ(result, -1);
}

// Test duplicate instance unregistration
TEST_F(NotifyProxyTest, DuplicateUnregisterTest)
{
    ASSERT_NE(instance1, nullptr);
    
    // First unregister
    unregister_instance(instance1);
    instance1 = nullptr;
    
    // Second unregister of same instance - should not crash
    unregister_instance(instance1);
}

// Test notify with valid but unlinked instance
TEST_F(NotifyProxyTest, NotifyUnlinkedInstanceTest)
{
    ASSERT_NE(instance1, nullptr);
    notify_event_t event;
    ASSERT_EQ(memset_s(&event, sizeof(event), 0, sizeof(event)), EOK);
    
    // Try to notify unlinked instance - should fail
    int32_t result = notify(&(instance1->id), &event);
    EXPECT_EQ(result, -1);
}

// Test link same instance to itself
TEST_F(NotifyProxyTest, LinkSelfTest)
{
    ASSERT_NE(instance1, nullptr);
    
    // Link instance to itself - should fail
    int32_t result = link_instance(instance1, instance1);
    EXPECT_EQ(result, -1);
}

// Test link with already linked instances
TEST_F(NotifyProxyTest, LinkAlreadyLinkedTest)
{
    ASSERT_NE(instance1, nullptr);
    ASSERT_NE(instance2, nullptr);
    
    // Link instances first time
    int32_t result = link_instance(instance1, instance2);
    EXPECT_EQ(result, 0);
    
    // Link again - should succeed (overwrites)
    result = link_instance(instance1, instance2);
    EXPECT_EQ(result, 0);
}