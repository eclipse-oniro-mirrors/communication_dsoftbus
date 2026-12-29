/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef DISC_SERVER_MOCK_H
#define DISC_SERVER_MOCK_H

#include <gmock/gmock.h>

namespace OHOS {
class DiscServerInterface {
public:
    DiscServerInterface() {};
    virtual ~DiscServerInterface() {};

    virtual int32_t SoftBusDlsym(const void *dllHandle, const char *funcName, void **funcHandle) = 0;
    virtual int32_t DiscMgrInit(void) = 0;
    virtual void DiscMgrDeinit(void) = 0;
    virtual void DiscMgrDeathCallback(const char *pkgName, int32_t pid) = 0;
};

class DiscServerInterfaceMock : public DiscServerInterface {
public:
    DiscServerInterfaceMock();
    ~DiscServerInterfaceMock() override;

    MOCK_METHOD3(SoftBusDlsym, int32_t(const void *, const char *, void **));
    MOCK_METHOD0(DiscMgrInit, int32_t(void));
    MOCK_METHOD0(DiscMgrDeinit, void(void));
    MOCK_METHOD2(DiscMgrDeathCallback, void(const char *, int32_t));
};
} // namespace OHOS
#endif // DISC_SERVER_MOCK_H
