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

#ifndef DNET_CMD_H
#define DNET_CMD_H
#include <stdint.h>
#include "dnet.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOFTBUS_MODULE_DNET 1

#define DNET_BUF_OFFSET(off, ptr, len) do { \
    (off) += (len); \
    (ptr) += (len); \
} while (0)

typedef struct {
    DNetPolicyType type;
    DNetPolicyRuleHandler cb;
    void *obj;
    void *cmdPtr;
} DNetCmd;

typedef struct {
    int32_t retCode;
    const uint8_t *data;
    uint32_t dataLen;
} DNetCmdResult;

void DNetCmdCompleteNotify(int32_t seq, int32_t retCode, const uint8_t *data, uint32_t dataLen);
void DNetCmdEventNotify(const uint8_t *data, uint32_t dataLen);

#ifdef __cplusplus
}
#endif

#endif /* DNET_CMD_H */
