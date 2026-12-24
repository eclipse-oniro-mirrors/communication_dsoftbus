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

#include "spunge_assist_msg_box.h"
#include "res.h"
#include "fillp_common.h"

#ifdef FILLP_SUPPORT_MP
#include "mp_adapter.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef FILLP_ASSIST_THREAD

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
#define FILLP_APP_EVT_POOL_INIT_SIZE  10
#endif

typedef void (*spungeAssistMsgHandler)(void *value, struct SpungeInstance *inst);

#define ASSIST_THREAD_DOWN_DETECT_THRESH (10000U) /* 10 sec */
#define ASSIST_THREAD_DOWN_CB_BLOCK_THRESH (500000LL) /* 500 ms */
void SpungeAssistWakeUp(struct SpungeInstance *inst)
{
    FILLP_INT ret;
    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    FILLP_UINT32 lastWokenTimeMs = (FILLP_UINT32)(SYS_ARCH_ATOMIC_READ(&inst->lastWokenTimeMs));
    FILLP_LLONG diffMs = (FILLP_LLONG)inst->lastWakeUpTimeMs - (FILLP_LLONG)lastWokenTimeMs;
    if (diffMs >= 0 && diffMs <= (FILLP_LLONG)FILLP_MAX_INT_VALUE &&
        diffMs >= (FILLP_LLONG)ASSIST_THREAD_DOWN_DETECT_THRESH) {
        FILLP_LOGWAR("lastWakeUpTime: %u, lastWokenTime: %u", inst->lastWakeUpTimeMs, lastWokenTimeMs);
        FILLP_LOGWAR("assist thread did not wake for a long time, report FT_EVT_ASSIST_THREAD_DOWN");
        FILLP_LLONG cbkInvokeTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        FILLP_LOGINF("invloking callbacks for FT_EVT_ASSIST_THREAD_DOWN at %lld", cbkInvokeTime);
        FtEventCbkInfo info;
        (void)memset_s(&info, sizeof(info), 0, sizeof(info));
        info.evt = FT_EVT_ASSIST_THREAD_DOWN;
        struct HlistNode *pos = FILLP_NULL_PTR;
        struct HlistNode *next = FILLP_NULL_PTR;
        HLIST_FOREACH_SAFE(pos, next, &inst->mainOnlyEvtHandlerList) {
            struct SpungeMainOnlyEvtNode *n = (struct SpungeMainOnlyEvtNode *)pos;
            if (n->evtCbkFunc != FILLP_NULL_PTR) {
                n->evtCbkFunc(FILLP_CONFIG_ALL_SOCKET, &info);
            }
        }
        FILLP_LLONG cbkReturnTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        FILLP_LOGINF("all callbacks returned at %lld", cbkReturnTime);
        if (cbkReturnTime - cbkInvokeTime > ASSIST_THREAD_DOWN_CB_BLOCK_THRESH) {
            FILLP_LOGWAR("callbacks for FT_EVT_ASSIST_THREAD_DOWN blocked for %lld us", cbkReturnTime - cbkInvokeTime);
        }
    }
    inst->lastWakeUpTimeMs = (FILLP_UINT32)(FILLP_UTILS_US2MS((FILLP_ULLONG)curTime));
    ret = SYS_ARCH_SEM_POST(&inst->assistMsgBoxSem);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST assistMsgBoxSem failed");
    }
}

static FillpErrorType SpungeAssistPostMsg(struct SpungeInstance *inst, void *value, FILLP_INT type,
    FILLP_BOOL block)
{
    struct SpungeMsg *msg = FILLP_NULL_PTR;
    FillpErrorType err;

    if ((inst == FILLP_NULL_PTR) || (value == FILLP_NULL_PTR) || (inst->msgPoolAssist == FILLP_NULL_PTR) ||
        (inst->assistThreadRunning != FILLP_TRUE)) {
        FILLP_LOGERR("invalid input params");
        return ERR_PARAM;
    }

    err = DympAlloc(inst->msgPoolAssist, (void **)&msg, FILLP_FALSE);
    if ((err != ERR_OK) || (msg == FILLP_NULL_PTR)) {
        FILLP_LOGERR("failed to allocate the msgPoolAssist");
        return err;
    }

    if (block == FILLP_TRUE) {
        (void)SYS_ARCH_ATOMIC_INC(&inst->msgAssistUsingCount, 1);
    }
    msg->msgType = type;
    msg->value = value;
    msg->block = block;

    err = FillpQueuePush(inst->msgBoxAssist, (void *)&msg, FILLP_FALSE, 1);
    if (err != ERR_OK) {
        FILLP_LOGERR("Failed to push the message in assist msgBox queue , MessageType = %d", type);
        DympFree(msg);
        if (block == FILLP_TRUE) {
            (void)SYS_ARCH_ATOMIC_DEC(&inst->msgAssistUsingCount, 1);
        }
        return err;
    }

    SpungeAssistWakeUp(inst);

    if (block == FILLP_TRUE) {
        if (SYS_ARCH_SEM_WAIT(&msg->syncSem)) {
            FILLP_LOGWAR("sem wait failed");
            (void)SYS_ARCH_ATOMIC_DEC(&inst->msgAssistUsingCount, 1);
            return ERR_COMM;
        }

        DympFree(msg);
        (void)SYS_ARCH_ATOMIC_DEC(&inst->msgAssistUsingCount, 1);
    }
    return ERR_OK;
}

FillpErrorType SpungeAssistPostInnerMsg(struct SpungeInstance *inst, void *value, FILLP_INT type)
{
    return SpungeAssistPostMsg(inst, value, type, FILLP_FALSE);
}

FillpErrorType SpungeAssistPostBlockMsg(struct SpungeInstance *inst, void *value, FILLP_INT type)
{
    return SpungeAssistPostMsg(inst, value, type, FILLP_TRUE);
}

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
static void SpungeHandleAssistMsgRegEvtCb(void *value, struct SpungeInstance *inst)
{
    struct SpungeEvtCbMsg *msg = FILLP_NULL_PTR;
    if (value == FILLP_NULL_PTR) {
        FILLP_LOGERR("Invalid value");
        return;
    }

    msg = (struct SpungeEvtCbMsg *)value;
    if (msg->evtCbkFunc == FILLP_NULL_PTR) {
        msg->ret = ERR_NULLPTR;
        return;
    }

    if (inst->appEvt.evtCbkFunc != FILLP_NULL_PTR) {
        FILLP_LOGERR("the evt cb has been registered");
    }

    FILLP_LOGINF("the evt cb is registered.");

    inst->appEvt.evtCbkFunc = msg->evtCbkFunc;
    inst->appEvt.fd = msg->fd;
    msg->ret = ERR_OK;
}

static void SpungeHandleAssistMsgUnregEvtCb(void *value, struct SpungeInstance *inst)
{
    struct SpungeEvtCbMsg *msg = FILLP_NULL_PTR;
    if (value == FILLP_NULL_PTR) {
        FILLP_LOGERR("Invalid value");
        return;
    }

    FILLP_LOGINF("the evt cb is unregistered.");
    msg = (struct SpungeEvtCbMsg *)value;
    inst->appEvt.evtCbkFunc = FILLP_NULL_PTR;
    inst->appEvt.fd = 0;
    msg->ret = ERR_OK;
}

static void SpungeHandleAssistMsgEvt(void *value, struct SpungeInstance *inst)
{
    struct SpungeEvtMsg *msg = FILLP_NULL_PTR;
    if (value == FILLP_NULL_PTR) {
        FILLP_LOGERR("Invalid value");
        return;
    }

    msg = (struct SpungeEvtMsg *)value;
    if (inst->appEvt.evtCbkFunc == FILLP_NULL_PTR) {
        DympFree(msg);
        return;
    }

    FILLP_LOGINF("evt sent");
    FILLP_LLONG cbkStartTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    (void)inst->appEvt.evtCbkFunc(msg->fd, &msg->info);

    FILLP_REG_CB_BLOCK_TIME_CHECK(cbkStartTime, "assist msg event");
    DympFree(msg);
}
#endif

#ifdef FILLP_SUPPORT_MP
static void SpungeHandleAssistMsgMpCb(void *value, struct SpungeInstance *inst)
{
    FillpMpHandleMsg(inst, value);
}
#endif

static spungeAssistMsgHandler g_assistMsgHandler[MSG_ASSIST_TYPE_END] = {
#ifdef FILLP_ASSIST_THREAD_APP_EVENT
    SpungeHandleAssistMsgRegEvtCb,
    SpungeHandleAssistMsgUnregEvtCb,
    SpungeHandleAssistMsgEvt,
#else
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
#endif
#ifdef FILLP_SUPPORT_MP
    SpungeHandleAssistMsgMpCb,
#else
    FILLP_NULL_PTR,
#endif
};

void SpungeHandleAssistMsgBox(struct SpungeInstance *inst)
{
    struct SpungeMsg *msg = FILLP_NULL_PTR;
    FILLP_INT ret;
    FILLP_ULONG i;

    FILLP_ULONG boxItems = FillpQueueValidOnes(inst->msgBoxAssist);

    for (i = 0; i < boxItems; i++) {
        ret = FillpQueuePop(inst->msgBoxAssist, (void *)&msg, 1);
        if (ret <= 0) {
            break;
        }

        if ((msg->msgType >= 0) && (msg->msgType < MSG_ASSIST_TYPE_END) &&
            (g_assistMsgHandler[msg->msgType] != FILLP_NULL_PTR)) {
            g_assistMsgHandler[msg->msgType](msg->value, inst);
        }

        if (!msg->block) {
            DympFree(msg);
        } else {
            (void)SYS_ARCH_SEM_POST(&msg->syncSem);
        }
    }
}

FILLP_INT SpungeInstAssistMsgBoxInit(struct SpungeInstance *inst)
{
    if (inst->assistThreadRunning == FILLP_TRUE) {
        return ERR_OK;
    }

    (void)SYS_ARCH_ATOMIC_SET(&inst->msgAssistUsingCount, 0);
    inst->assistThreadRunning = FILLP_FALSE;

    inst->msgBoxAssist = FillpQueueCreate("spunge_assist_msg_box", g_spunge->resConf.maxAssistMsgItemNum,
                                          SPUNGE_ALLOC_TYPE_MALLOC);
    if (inst->msgBoxAssist == FILLP_NULL_PTR) {
        FILLP_LOGERR("Init inst->msgBoxAssist Fail");
        return ERR_NORES;
    }

    FillpQueueSetConsSafe(inst->msgBoxAssist, FILLP_TRUE);
    FillpQueueSetProdSafe(inst->msgBoxAssist, FILLP_TRUE);

    inst->msgPoolAssist = SpungeMsgCreatePool((int)g_spunge->resConf.maxAssistMsgItemNum,
                                              (int)g_spunge->resConf.maxAssistMsgItemNum);
    if (inst->msgPoolAssist == FILLP_NULL_PTR) {
        FILLP_LOGERR("create assist msg pool fail");
        return ERR_NORES;
    }

    DympSetConsSafe(inst->msgPoolAssist, FILLP_TRUE);
    DympSetProdSafe(inst->msgPoolAssist, FILLP_TRUE);

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
    (void)memset_s(&inst->appEvt, sizeof(inst->appEvt), 0, sizeof(inst->appEvt));
    DympoolItemOperaCbSt itemOperaCb = {FILLP_NULL_PTR, FILLP_NULL_PTR};
    inst->evtPool = DympCreatePool(FILLP_APP_EVT_POOL_INIT_SIZE, (int)g_spunge->resConf.maxAssistMsgItemNum,
                                   sizeof(struct SpungeEvtMsg), FILLP_TRUE, &itemOperaCb);
    if (inst->evtPool == FILLP_NULL_PTR) {
        FILLP_LOGERR("create assist evt pool fail");
        return ERR_NORES;
    }

    DympSetConsSafe(inst->evtPool, FILLP_TRUE);
    DympSetProdSafe(inst->evtPool, FILLP_TRUE);
#endif

    return ERR_OK;
}

void SpungeFreeInstAssistMsgBox(struct SpungeInstance *inst)
{
    if (inst->assistThreadRunning == FILLP_TRUE) {
        inst->assistThreadRunning = FILLP_FALSE;
        (void)SYS_ARCH_SEM_POST(&inst->assistMsgBoxSem);
        (void)SYS_ARCH_SEM_WAIT(&inst->assistExitSem);
        (void)SYS_ARCH_SEM_DESTROY(&inst->assistMsgBoxSem);
        (void)SYS_ARCH_SEM_DESTROY(&inst->assistExitSem);
    }

    struct HlistNode *pos = FILLP_NULL_PTR;
    struct HlistNode *next = FILLP_NULL_PTR;
    HLIST_FOREACH_SAFE(pos, next, &inst->mainOnlyEvtHandlerList) {
        struct SpungeMainOnlyEvtNode *n = (struct SpungeMainOnlyEvtNode *)pos;
        HlistDelete(&inst->mainOnlyEvtHandlerList, pos);
        FILLP_FREE(n);
    }

    if (inst->msgBoxAssist != FILLP_NULL_PTR) {
        FillpQueueDestroy(inst->msgBoxAssist);
        inst->msgBoxAssist = FILLP_NULL_PTR;
    }

    while (SYS_ARCH_ATOMIC_READ(&inst->msgAssistUsingCount) > 0) {
        FILLP_SLEEP_MS(1);
    }

    if (inst->msgPoolAssist != FILLP_NULL_PTR) {
        SpungeMsgPoolDestroy(inst->msgPoolAssist);
        inst->msgPoolAssist = FILLP_NULL_PTR;
    }

#ifdef FILLP_ASSIST_THREAD_APP_EVENT
    if (inst->evtPool != FILLP_NULL_PTR) {
        DympDestroyPool(inst->evtPool);
        inst->evtPool = FILLP_NULL_PTR;
    }
#endif
}

#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */
