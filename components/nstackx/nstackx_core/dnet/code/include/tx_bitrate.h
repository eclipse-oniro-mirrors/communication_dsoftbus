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

#ifndef DNET_TX_BITRATE_H
#define DNET_TX_BITRATE_H
#include <stdint.h>
#include <stdbool.h>
#include "helper.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t txBitrate; /* kbps */
    struct nl_sock *nlSocket;
    int nlId;
    uint32_t ifIndex;
    uint8_t ifMac[ETH_ALEN];
    uint32_t ifType;
    bool bitrateUpdate;
} TxBitrate;

bool BitrateInit(const char *ifName, TxBitrate *bitrate);
bool BitrateGetBitrate(TxBitrate *bitrate);
void BitrateDeint(TxBitrate *bitrate);

#ifdef __cplusplus
}
#endif

#endif /* DNET_TX_BITRATE_H */

