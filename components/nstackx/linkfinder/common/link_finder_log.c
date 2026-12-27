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

#include "link_finder_log.h"

static uint32_t g_logLevel = NSTACKX_LOG_LEVEL_INFO;

uint32_t LFinderGetLogLevel(void)
{
    return g_logLevel;
}

void LFinderInnerSetLogLevel(uint32_t logLevel)
{
    if (logLevel >= NSTACKX_LOG_LEVEL_END) {
        LFLOGE("invalid loglevel:%u", logLevel);
        return;
    }
    g_logLevel = logLevel;
}
