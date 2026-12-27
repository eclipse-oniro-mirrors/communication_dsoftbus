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

#ifndef UDX_MOCK_TEST_H
#define UDX_MOCK_TEST_H

#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <securec.h>

#define STUB_FILE_SIZE 1024 * 2
#define STUB_DATA "StubData\n"
#define STUB_DATA_SIZE 10
#define STUB_URL ""
#define STUB_CONTENT_TYPE "text/plain; charset=utf-8"
#define STUB_COMPLETE_MSG ""
#define STUB_BUFFER_SIZE 128
#define STUB_BUFFER_COUNT 8
#define LOCAL_DOWNLOAD_FILE_PATH "/tmp/download_test.txt"
#define LOCAL_FILE_PATH "test/stub/test_upload.txt"

#endif  // UDX_MOCK_TEST_H