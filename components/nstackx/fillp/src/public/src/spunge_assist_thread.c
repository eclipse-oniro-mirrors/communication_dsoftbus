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

#include "spunge_assist_thread.h"
#include "spunge_assist_msg_box.h"
#include "spunge_core.h"

#ifdef FILLP_SUPPORT_WIFI_RATE
#include "spunge_wifi.h"
#endif

#ifdef FILLP_LINUX
#include <errno.h>
#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
#include "nstackx_qdisc.h"
#endif /* FILLP_QDISC_READ_IN_ASSIST_THREAD */
#endif /* FILLP_LINUX */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef FILLP_ASSIST_THREAD
#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
static FILLP_BOOL SpungePcbQdiscInfoUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst,
    struct SpungeQdiscInfo *qDiscInfo, FILLP_UINT32 *freeLen)
{
    FILLP_BOOL found = FILLP_FALSE;

    if (strncmp(pcb->devName, qDiscInfo->devName, IFNAMESIZE) == 0) {
        found = FILLP_TRUE;
        if (freeLen != FILLP_NULL_PTR) {
            *freeLen = qDiscInfo->qDiscFreeLen;
        }

        qDiscInfo->wakeTs = inst->curTime;
        qDiscInfo->waitingProcess = FILLP_TRUE;
        SpungeAssistWakeUp(inst);
    }

    return found;
}

static void SpungeQdiscInfoNewNode(struct SpungeQdiscInfo *qDiscInfo, struct SpungeInstance *inst,
    struct SpungePcb *pcb)
{
    FILLP_INT32 ret = SYS_ARCH_SEM_WAIT(&qDiscInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT lock failed");
        return;
    }
    (void)strncpy_s(qDiscInfo->devName, IFNAMESIZE, pcb->devName, IFNAMESIZE - 1);
    qDiscInfo->qDiscFreeLen = QDISC_DEFAULT_LENGTH;
    qDiscInfo->ifIndex = pcb->ifIndex;
    qDiscInfo->wakeTs = inst->curTime;
    qDiscInfo->infoTs = 0;
    qDiscInfo->waitingProcess = FILLP_TRUE;
    ret = SYS_ARCH_SEM_POST(&qDiscInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST lock failed");
    }

    /* wakeup the assist thread */
    SpungeAssistWakeUp(inst);
}

FILLP_BOOL SpungeQdiscInfoUpdate(struct SpungePcb *pcb, struct SpungeInstance *inst, FILLP_UINT32 *freeLen)
{
    FILLP_INT32 i, ret;
    FILLP_BOOL found;
    struct SpungeQdiscInfo *unused = FILLP_NULL_PTR;
    struct SpungeQdiscInfo *oldest = FILLP_NULL_PTR;
    struct SpungeQdiscInfo *insert = FILLP_NULL_PTR;

    for (i = 0; i < FILLP_INST_QDISC_INFO_NUM; i++) {
        ret = SYS_ARCH_SEM_WAIT(&inst->qDiscInfo[i].lock);
        if (ret != 0) {
            FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
            continue;
        }

        if (inst->qDiscInfo[i].devName[0] == '\0') {
            if (unused == FILLP_NULL_PTR) {
                unused = &inst->qDiscInfo[i];
            }
            (void)SYS_ARCH_SEM_POST(&inst->qDiscInfo[i].lock);
            continue;
        } else {
            if (oldest == FILLP_NULL_PTR) {
                oldest = &inst->qDiscInfo[i];
            } else if (inst->qDiscInfo[i].wakeTs < oldest->wakeTs) {
                oldest = &inst->qDiscInfo[i];
            }
        }

        found = SpungePcbQdiscInfoUpdate(pcb, inst, &inst->qDiscInfo[i], freeLen);

        ret = SYS_ARCH_SEM_POST(&inst->qDiscInfo[i].lock);
        if (ret != 0) {
            FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
        }
        if (found == FILLP_TRUE) {
            return FILLP_TRUE;
        }
    }

    /* not found, add the node to inst->qDiscInfo */
    insert = (unused != FILLP_NULL_PTR) ? unused : oldest;
    if (insert == FILLP_NULL_PTR) {
        FILLP_LOGERR("find RES failure");
        return FILLP_FALSE;
    }
    SpungeQdiscInfoNewNode(insert, inst, pcb);
    return FILLP_FALSE;
}

static FILLP_INT SpungeQdiscGetDevName(char *devName, FILLP_UINT32 devNameLen, struct SpungeQdiscInfo *qDiscInfo)
{
    FILLP_INT ret;
    ret = SYS_ARCH_SEM_WAIT(&qDiscInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
        return ERR_FAILURE;
    }

    if (qDiscInfo->waitingProcess == FILLP_FALSE) {
        ret = ERR_FAILURE;
        goto RELEASE_EXIT;
    }

    ret = memcpy_s(devName, devNameLen, qDiscInfo->devName, IFNAMESIZE);
    if (ret != EOK || devName[0] == '\0') {
        FILLP_LOGERR("dev name copy failed or dev name %s is empty", qDiscInfo->devName);
        ret = ERR_FAILURE;
        goto RELEASE_EXIT;
    }

    FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
    if (curTime > qDiscInfo->wakeTs &&
        (curTime - qDiscInfo->wakeTs) > FILLP_UTILS_MS2US(FILLP_DEFAULT_APP_KEEP_ALIVE_TIME)) {
        FILLP_LOGERR("qdisc info of dev %s do not update for more than %d ms, now reset it",
            qDiscInfo->devName, FILLP_UTILS_MS2US(FILLP_DEFAULT_APP_KEEP_ALIVE_TIME));
        /* reclaim the unused item */
        qDiscInfo->devName[0] = '\0';
        ret = ERR_FAILURE;
    }

RELEASE_EXIT:
    if (SYS_ARCH_SEM_POST(&qDiscInfo->lock) != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
    }

    return ret;
}

static void SpungeQdiscLenSave(struct SpungeQdiscInfo *qDiscInfo, FILLP_UINT32 qDiscFreeLen, const char *devName)
{
    FILLP_INT ret;
    ret = SYS_ARCH_SEM_WAIT(&qDiscInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_WAIT failed");
        return;
    }

    if (strncmp(devName, qDiscInfo->devName, IFNAMESIZE) == 0) {
        qDiscInfo->qDiscFreeLen = qDiscFreeLen;
        qDiscInfo->infoTs = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        qDiscInfo->waitingProcess = FILLP_FALSE;
    }

    ret = SYS_ARCH_SEM_POST(&qDiscInfo->lock);
    if (ret != 0) {
        FILLP_LOGERR("SYS_ARCH_SEM_POST failed");
    }
}

static void SpungeQdiscInfoGet(struct SpungeQdiscInfo *qDiscInfo)
{
    char devName[IFNAMESIZE] = {0};

    /* maybe block when getting qdisc, so get the dev name independantly  */
    FILLP_INT ret = SpungeQdiscGetDevName(devName, sizeof(devName), qDiscInfo);
    if (ret != FILLP_OK) {
        return;
    }

    FILLP_UINT32 qDiscFreeLen;
    ret = GetQdiscLeftLength(devName, -1, &qDiscFreeLen);
    if (ret != FILLP_OK) {
        FILLP_LOGERR("Get qDisc %s info failed", devName);
        return;
    }

    SpungeQdiscLenSave(qDiscInfo, qDiscFreeLen, devName);
}
#endif

static void SpungeAssistThread(void *p)
{
    struct SpungeInstance *inst = (struct SpungeInstance *)p;
    FILLP_INT ret;
    FILLP_UINT8 random;
    FILLP_CHAR threadName[SPUNGE_MAX_THREAD_NAME_LENGTH] = "\0";

    inst = (struct SpungeInstance *)p;
    random = (FILLP_UINT8)(FILLP_RAND() & 0xFF);
    ret = sprintf_s(threadName, sizeof(threadName), "%s_%u", "Fillp_ast", (FILLP_UINT32)random);
    if (ret < ERR_OK) {
        FILLP_LOGWAR("SpungeAssistThread sprintf_s thread name failed(%d), random(%u)", ret, random);
    }
    (void)SysSetThreadName(threadName, sizeof(threadName));

#if defined(FILLP_LINUX)
    {
        pthread_t self;
        self = pthread_self();
        FILLP_LOGINF("FillP assist threadId:%ld", self);
        /* thread resource will be auto recycled
           only this detach set if no other thread try to join it */
        if (pthread_detach(self)) {
            FILLP_LOGERR("Set Detach fail");
        }
    }
#endif

    while (inst->assistThreadRunning == FILLP_TRUE) {
        (void)SYS_ARCH_SEM_WAIT(&inst->assistMsgBoxSem);
        if (inst->assistThreadRunning == FILLP_FALSE) {
            break;
        }
        FILLP_LLONG curTime = SYS_ARCH_GET_CUR_TIME_LONGLONG();
        SYS_ARCH_ATOMIC_SET(&inst->lastWokenTimeMs, (FILLP_INT)(FILLP_UTILS_US2MS((FILLP_ULLONG)curTime)));

        SpungeHandleAssistMsgBox(inst);

#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
        FILLP_INT i;
        for (i = 0; i < FILLP_INST_QDISC_INFO_NUM; i++) {
            SpungeQdiscInfoGet(&inst->qDiscInfo[i]);
        }
#endif

#ifdef FILLP_SUPPORT_WIFI_RATE
        SpungeWifiEvent(inst);
#endif
    }
    SpungeAssistThreadFreeRes(inst);
    (void)SYS_ARCH_SEM_POST(&inst->assistExitSem);
    FILLP_LOGERR("SpungeAssistThread exit");
}

static FILLP_INT SpungeAssistThreadCreate(struct SpungeInstance *inst)
{
    FILLP_INT ret;
    FILLP_THREAD threadId;

    ret = SYS_ARCH_SEM_INIT(&inst->assistMsgBoxSem, 0);
    if (ret != FILLP_OK) {
        FILLP_LOGERR("assistMsgBoxSem init fail.");
        return ERR_NORES;
    }

    ret = SYS_ARCH_SEM_INIT(&inst->assistExitSem, 0);
    if (ret != FILLP_OK) {
        FILLP_LOGERR("assistExitSem init fail.");
        (void)SYS_ARCH_SEM_DESTROY(&inst->assistMsgBoxSem);
        return ERR_NORES;
    }

    inst->assistThreadParam.func = SpungeAssistThread;
    inst->assistThreadParam.param = inst;
    inst->assistThreadRunning = FILLP_TRUE;
    ret = FILLP_SYS_START_NEWTHREAD(&inst->assistThreadParam, &threadId);
    if (ret != ERR_OK) {
        FILLP_LOGERR("create SpungeAssistThread fail");
        inst->assistThreadRunning = FILLP_FALSE;
        (void)SYS_ARCH_SEM_DESTROY(&inst->assistExitSem);
        (void)SYS_ARCH_SEM_DESTROY(&inst->assistMsgBoxSem);
        return ERR_NORES;
    }

    return ERR_OK;
}

FILLP_INT SpungeAssistThreadInit(struct SpungeInstance *inst)
{
    FILLP_INT ret;

    if (inst->assistThreadRunning == FILLP_TRUE) {
        return ERR_OK;
    }

#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
    FILLP_INT i;

    (void)memset_s(inst->qDiscInfo, sizeof(inst->qDiscInfo), 0, sizeof(inst->qDiscInfo));
    for (i = 0; i < FILLP_INST_QDISC_INFO_NUM; i++) {
        ret = SYS_ARCH_SEM_INIT(&inst->qDiscInfo[i].lock, 1);
        if (ret != FILLP_OK) {
            while (i > 0) {
                (void)SYS_ARCH_SEM_DESTROY(&inst->qDiscInfo[i - 1].lock);
                i--;
            }
            return ERR_NORES;
        }
    }
#endif

#ifdef FILLP_SUPPORT_WIFI_RATE
    ret = SpungeWifiInit(inst);
    if (ret != ERR_OK) {
        FILLP_LOGERR("SpungeWifiInit ret %d", ret);
    }
#endif

    ret = SpungeAssistThreadCreate(inst);
    if (ret != ERR_OK) {
        SpungeAssistThreadFreeRes(inst);
        return ERR_NORES;
    }

    return ERR_OK;
}

void SpungeAssistThreadFreeRes(struct SpungeInstance *inst)
{
#ifdef FILLP_QDISC_READ_IN_ASSIST_THREAD
    FILLP_INT i;
    for (i = 0; i < FILLP_INST_QDISC_INFO_NUM; i++) {
        (void)SYS_ARCH_SEM_DESTROY(&inst->qDiscInfo[i].lock);
    }
#endif

#ifdef FILLP_SUPPORT_WIFI_RATE
    SpungeWifiFreeResource(inst);
#endif

    inst->assistThreadRunning = FILLP_FALSE;
}

#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

