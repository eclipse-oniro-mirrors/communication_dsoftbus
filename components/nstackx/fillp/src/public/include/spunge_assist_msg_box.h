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

#ifndef SPUNGE_ASSIST_MSG_BOX_H
#define SPUNGE_ASSIST_MSG_BOX_H

#include "spunge.h"
#include "spunge_message.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef FILLP_ASSIST_THREAD
#ifdef FILLP_ASSIST_THREAD_APP_EVENT
struct SpungeEvtCbMsg {
    FILLP_INT ret;
    FILLP_INT fd;
    FillpEvtCbkFunc evtCbkFunc;
};

struct SpungeEvtMsg {
    FILLP_INT fd;
    FtEventCbkInfo info;
};
#endif

enum SpungeAssistMsgType {
    MSG_ASSIST_TYPE_REG_EVT_CB,
    MSG_ASSIST_TYPE_UNREG_EVT_CB,
    MSG_ASSIST_TYPE_EVT,
    MSG_ASSIST_TYPE_MP,
    MSG_ASSIST_TYPE_END
};

FillpErrorType SpungeAssistPostInnerMsg(struct SpungeInstance *inst, void *value, FILLP_INT type);
FillpErrorType SpungeAssistPostBlockMsg(struct SpungeInstance *inst, void *value, FILLP_INT type);
void SpungeAssistWakeUp(struct SpungeInstance *inst);
void SpungeHandleAssistMsgBox(struct SpungeInstance *inst);
FILLP_INT SpungeInstAssistMsgBoxInit(struct SpungeInstance *inst);
void SpungeFreeInstAssistMsgBox(struct SpungeInstance *inst);

#endif /* FILLP_ASSIST_THREAD */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* SPUNGE_ASSIST_MSG_BOX_H */
