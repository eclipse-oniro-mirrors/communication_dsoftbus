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

#ifndef AUTH_PRE_LINK_JSON_MOCK_H
#define AUTH_PRE_LINK_JSON_MOCK_H

#include <gmock/gmock.h>

#include "auth_pre_link.h"
#include "softbus_common.h"

namespace OHOS {
class AuthPreLinkJsonInterface {
public:
    AuthPreLinkJsonInterface() {};
    virtual ~AuthPreLinkJsonInterface() {};

    virtual int32_t GetFd(uint64_t connId) = 0;
    virtual int32_t AddToAuthPreLinkList(uint32_t requestId, int32_t fd, ConnectionAddr *connAddr) = 0;
};

class AuthPreLinkJsonInterfaceMock : public AuthPreLinkJsonInterface {
public:
    AuthPreLinkJsonInterfaceMock();
    ~AuthPreLinkJsonInterfaceMock() override;

    MOCK_METHOD1(GetFd, int32_t(uint64_t));
    MOCK_METHOD3(AddToAuthPreLinkList, int32_t(uint32_t, int32_t, ConnectionAddr *));
};
} // namespace OHOS
#endif // AUTH_PRE_LINK_JSON_MOCK_H
