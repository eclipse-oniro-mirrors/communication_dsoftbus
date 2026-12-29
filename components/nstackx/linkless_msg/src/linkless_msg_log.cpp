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

#include "linkless_msg_log.h"
#include "linkless_msg_api.h"
#include "nstackx_struct.h"

namespace TongTu {
namespace LinklessMsg {

static uint32_t g_logLevel = LinklessLogLevel::LINKLESS_LOG_LEVEL_DEBUG;

int32_t LinklessSetLogLevel(uint32_t logLevel)
{
    if (logLevel >= LinklessLogLevel::LINKLESS_LOG_LEVEL_END) {
        LMLOGE("try to set invalid log level: %u", logLevel);
        return LinklessErrorCode::LINKLESS_ERRNO_INVALID_PARAM;
    }
    g_logLevel = logLevel;

    LMLOGI("set log level to: %u", g_logLevel);
    return LinklessErrorCode::LINKLESS_ERRNO_SUCCESS;
}

uint32_t LinklessGetLogLevel(void)
{
    return g_logLevel;
}

} // end namespace LinklessMsg
} // end namespace TongTu