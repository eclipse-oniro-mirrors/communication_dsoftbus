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

#include "auth_pre_link_json_mock.h"

#include "softbus_error_code.h"

namespace OHOS {
void *g_authPreLinkJsonInterface;

AuthPreLinkJsonInterfaceMock::AuthPreLinkJsonInterfaceMock()
{
    g_authPreLinkJsonInterface = reinterpret_cast<void *>(this);
}

AuthPreLinkJsonInterfaceMock::~AuthPreLinkJsonInterfaceMock()
{
    g_authPreLinkJsonInterface = nullptr;
}

static AuthPreLinkJsonInterfaceMock *GetInterface()
{
    return reinterpret_cast<AuthPreLinkJsonInterfaceMock *>(g_authPreLinkJsonInterface);
}

/*
 * GetFd and AddToAuthPreLinkList dispatch to the gmock instance.
 * FindAuthPreLinkNodeById stays an inert stub: the real one lives in the same
 * archive member (auth_pre_link.o) as AddToAuthPreLinkList, so letting the
 * linker resolve it would pull that member in and clash with the mock above.
 */
extern "C" {
int32_t GetFd(uint64_t connId)
{
    return GetInterface()->GetFd(connId);
}

int32_t AddToAuthPreLinkList(uint32_t requestId, int32_t fd, ConnectionAddr *connAddr)
{
    return GetInterface()->AddToAuthPreLinkList(requestId, fd, connAddr);
}

int32_t FindAuthPreLinkNodeById(uint32_t requestId, AuthPreLinkNode *reuseNode)
{
    (void)requestId;
    (void)reuseNode;
    return SOFTBUS_NOT_FIND;
}
}
} // namespace OHOS
