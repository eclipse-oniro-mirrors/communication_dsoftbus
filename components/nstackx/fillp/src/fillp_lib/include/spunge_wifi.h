/*
 * Copyright (c) 2020~2026 Huawei Device Co., Ltd.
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

#ifndef SPUNGE_WIFI_H
#define SPUNGE_WIFI_H
#include "fillpinc.h"
#include "spunge.h"
#include "pcb.h"

#ifdef __cplusplus
extern "C" {
#endif

#define KB_SIZE 1024
#define INTERFACE_MAX 16
#define GET_WIFI_INFO_ITV (1000 * 1000)
#define NETLINK_BUFSIZE 512

#ifdef FILLP_SUPPORT_WIFI_RATE
void SpungeSendRateUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst);
void SpungeWifiEvent(struct SpungeInstance *inst);
FILLP_INT SpungeWifiInit(struct SpungeInstance *inst);
void SpungeWifiFreeResource(struct SpungeInstance *inst);
void SpungeWifiNetlinkRecv(struct SpungeInstance *inst);
#endif

#ifdef __cplusplus
}
#endif

#endif /* SPUNGE_WIFI_H */

