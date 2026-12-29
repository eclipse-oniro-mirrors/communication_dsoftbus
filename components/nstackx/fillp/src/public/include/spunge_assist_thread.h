/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef SPUNGE_ASSIST_THREAD_H
#define SPUNGE_ASSIST_THREAD_H

#include "spunge.h"
#include "pcb.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef FILLP_ASSIST_THREAD
FILLP_BOOL SpungeQdiscInfoUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst, FILLP_UINT32 *freeLen);
FILLP_INT SpungeAssistThreadInit(struct SpungeInstance *inst);
void SpungeAssistThreadFreeRes(struct SpungeInstance *inst);
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* SPUNGE_ASSIST_THREAD_H */
