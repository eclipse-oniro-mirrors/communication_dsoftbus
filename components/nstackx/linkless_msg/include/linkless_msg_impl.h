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

#ifndef LINKLESS_MSG_IMPL_H
#define LINKLESS_MSG_IMPL_H

#include <cstdint>
#include <memory>
#include "nstackx_struct.h"

namespace TongTu {
namespace LinklessMsg {

#ifndef DISALLOW_COPY_AND_ASSIGN
#define DISALLOW_COPY_AND_ASSIGN(TypeName)   \
    TypeName(const TypeName&) = delete;      \
    void operator=(const TypeName&) = delete
#endif

class Linkless {
public:
    Linkless();
    ~Linkless();
    static Linkless& GetInstance();

    int32_t ModuleInit(const LinklessInitParam *param);
    int32_t ModuleDeinit(void);
    bool ModuleIsInited(void);

    void RegisterCallback(const LinklessRegisterCbParam *param);
    int32_t UnregisterCallback(uint16_t appId);

    int32_t StartTx(LinklessParam *param);
    int32_t StopTx(const uint16_t appId);
    int32_t StartRx(const LinklessRecvParam *param);

    int32_t ActionDirectSend(const LinklessActionSendParam *param);
    const LinklessInitParam* GetActionOperation(void);
    int32_t OnActionDataRecv(const LinklessActionRecvParam *param);
    void OnActionStateChange(const LinklessActionStateChangeParam *param);

    void OnVirtualRecv(LinklessParam *param);
    void OnVirtualLinkStatusChanged(const LinklessVirtualConn *conn, uint32_t state);

private:
    struct impl;
    std::unique_ptr<impl> pimpl_;

    DISALLOW_COPY_AND_ASSIGN(Linkless);
};

} // end namespace LinklessMsg
} // end namespace TongTu

#endif