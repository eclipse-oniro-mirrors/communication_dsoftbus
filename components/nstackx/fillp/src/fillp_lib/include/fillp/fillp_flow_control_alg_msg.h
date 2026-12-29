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

#ifndef FILLP_FC_ALG_MSG_H
#define FILLP_FC_ALG_MSG_H

#include "fillp_pcb.h"
#include "fillp.h"
#include "fillp_flow_control.h"

#ifdef FILLP_SUPPORT_WIFI_RATE
#include "nstackx_config.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef NSTACKX_2_4G_WIFI
#define DEFAULT_SEND_RATE    20000 /* in Kbps */
#define FILLP_DEFAULT_MAX_SEND_RATE        20000 /* in Kbps */
#else
#define DEFAULT_SEND_RATE    300000 /* in Kbps */
#define FILLP_DEFAULT_MAX_SEND_RATE        FILLP_DEFAULT_FC3_MAX_RATE
#endif

#ifdef __cplusplus
}
#endif

#endif