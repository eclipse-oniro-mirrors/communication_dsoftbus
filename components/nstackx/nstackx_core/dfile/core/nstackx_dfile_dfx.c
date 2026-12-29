/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#include "nstackx_dfile_dfx.h"
#include "securec.h"
#include "nstackx_dfile_log.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_getopt.h"

#define TAG "nStackXDFile"
#ifdef DFILE_ENABLE_HIDUMP

struct HidumpMainLoopEvtArg {
    DFileSession *session;
    char *message;
    bool *flag;
};

#define DFILE_DFX_DUMP_MAX_ARGC (20U)
static bool g_dfileDumpFrameSwitch = 0;

static int32_t HidumpHelp(char *message, size_t *size)
{
    int32_t ret = 0;
    ret = sprintf_s(message, DUMP_INFO_MAX,
        "\n-h   help information about the hidump dfile command.\n"
        "-l   Displays all session IDs.\n"
        "-m   signaling packet switch, 1:open, 0:close.\n"
        "-s   Displays information about the transmit end/receive end.\n"
        "     transmit end: capability, sending rate, I/O rate, send block number.\n"
        "     receive end: capability, I/O rate, retransmissions number, recev number, total number\n");
    if (ret == -1) {
        DFILE_LOGE(TAG, "write message failed");
        return NSTACKX_EFAILED;
    }

    *size = strlen(message) + 1;
    return NSTACKX_EOK;
}

static int32_t HidumpList(char *message, size_t *size)
{
    int32_t ret = 0, retTemp = 0;
    uint16_t count = 0;
    bool flag = 0;
    DFileSessionNode *node = NULL;
    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return 0;
    }
    List *pos = NULL;
    retTemp = sprintf_s(message + ret, DUMP_INFO_MAX - ret, "\nsession id list:\n");
    retTemp == -1 ? (flag = 1) : (ret = ret + retTemp);
    LIST_FOR_EACH(pos, &g_dFileSessionChain)
    {
        node = (DFileSessionNode *)pos;
        retTemp = sprintf_s(message + ret, DUMP_INFO_MAX - ret, "index %hu sessionId: %hu \n", count, node->sessionId);
        retTemp == -1 ? (flag = 1) : (ret = ret + retTemp);
        count++;
    }

    (void)SessionMtxUnlock();
    *size = strlen(message) + 1;

    if (flag == 1) {
        DFILE_LOGE(TAG, "write message failed");
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static void HidumpInfoClientEvt(void *arg)
{
    struct PostEvtBlockArg *blockArg = (struct PostEvtBlockArg *)arg;
    if (IsNotNeedToRunBlockEvt(blockArg->session)) {
        DFILE_LOGE(TAG, "not need to run HidumpInfoClientEvt");
        goto EXIT;
    }
    struct HidumpMainLoopEvtArg *evtArg = (struct HidumpMainLoopEvtArg *)blockArg->arg;
    int ret = 0;
    List *pos = NULL;
    PeerInfo *peerInfoTemp = NULL;

    int32_t retTemp =
        sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "\ncapability: %x\n", evtArg->session->capability);
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "amendSendRate: ");
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    LIST_FOR_EACH(pos, &evtArg->session->peerInfoChain) {
        peerInfoTemp = (PeerInfo *)pos;
        if (!peerInfoTemp->isValid) {
            DFILE_LOGE(TAG, "PeerInfo is not valid, index: %u", peerInfoTemp->socketIndex);
            continue;
        }
        retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "%d ", peerInfoTemp->amendSendRate);
        retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    }
    retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret,
        "\nIO read rate: %u KB/s\n", evtArg->session->fileManager->iorRate);
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "total send block num: %llu\n",
        NSTACKX_ATOM_FETCH(&(evtArg->session->totalSendBlocks)));
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
EXIT:
    BlockEvtBreak(blockArg->session);
    free(blockArg);
}

static int32_t HidumpInfoClient(char *message, size_t *size, DFileSession *session)
{
    bool flag = false;
    struct HidumpMainLoopEvtArg evtArg;
    evtArg.message = message;
    evtArg.session = session;
    evtArg.flag = &flag;

    if (PostEventBlock(session, HidumpInfoClientEvt, &evtArg) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent failed");
        return NSTACKX_EFAILED;
    }
    *size = strlen(message) + 1;

    if (flag) {
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static void HidumpInfoServerEvt(void *arg)
{
    struct PostEvtBlockArg *blockArg = (struct PostEvtBlockArg *)arg;
    if (IsNotNeedToRunBlockEvt(blockArg->session)) {
        DFILE_LOGE(TAG, "not need to run HidumpInfoServerEvt");
        goto EXIT;
    }
    struct HidumpMainLoopEvtArg *evtArg = (struct HidumpMainLoopEvtArg *)blockArg->arg;
    int32_t ret = 0;
    List *pos = NULL;
    DFileTrans *transTemp = NULL;
    int32_t retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret,
        "\ncapability: %x\n", evtArg->session->capability);
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "IO write rate: %u KB/s\n",
        evtArg->session->fileManager->iowRate);
    retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    LIST_FOR_EACH(pos, &evtArg->session->dFileTransChain) {
        transTemp = (DFileTrans *)pos;
        retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "trans id: %hu\n", transTemp->transId);
        retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
        retTemp = sprintf_s(evtArg->message + ret, DUMP_INFO_MAX - ret, "allRetrySendCount:%u recev:%llu all:%llu\n",
            transTemp->allRetrySendCount, transTemp->receivedDataFrameCnt, transTemp->totalDataFrameCnt);
        retTemp == -1 ? (*evtArg->flag = true) : (ret = ret + retTemp);
    }
EXIT:
    BlockEvtBreak(blockArg->session);
    free(blockArg);
}

static int32_t HidumpInfoServer(char *message, size_t *size, DFileSession *session)
{
    bool flag = false;

    struct HidumpMainLoopEvtArg evtArg;
    evtArg.message = message;
    evtArg.session = session;
    evtArg.flag = &flag;

    if (PostEventBlock(session, HidumpInfoServerEvt, &evtArg) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "PostEvent failed");
        return NSTACKX_EFAILED;
    }
    *size = strlen(message) + 1;

    if (flag) {
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}

static int32_t HidumpInformation(char *message, size_t *size, char *opt)
{
    int32_t ret = 0;
    int64_t sessionId = 0;
    DFileSession *session = NULL;
    DFileSessionNode *node = NULL;

    sessionId = (int64_t)strtol(opt, NULL, DUMP_DECIMAL);
    if (sessionId > USHRT_MAX || sessionId <= 0) {
        (void)sprintf_s(message, DUMP_INFO_MAX, "session id is invalid");
        *size = strlen(message) + 1;
        return NSTACKX_EOK;
    }

    if (SessionMtxLock() != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "session mutex lock failed");
        return NSTACKX_EFAILED;
    }

    node = GetDFileSessionNodeById(sessionId);
    if (CheckDFileSessionNodeValid(node)) {
        (void)SessionMtxUnlock();
        ret = sprintf_s(message, DUMP_INFO_MAX, "find session by session id failed");
        return NSTACKX_EOK;
    }

    session = node->session;

    if (session->sessionType == DFILE_SESSION_TYPE_CLIENT) {
        ret = HidumpInfoClient(message, size, session);
    } else {
        ret = HidumpInfoServer(message, size, session);
    }

    if (ret != NSTACKX_EOK) {
        (void)SessionMtxUnlock();
        DFILE_LOGE(TAG, "write message failed");
        return NSTACKX_EFAILED;
    }

    (void)SessionMtxUnlock();
    return NSTACKX_EOK;
}

static void SetDfileDumpFrameSwitch(bool status)
{
    g_dfileDumpFrameSwitch = status;
}

int32_t HidumpMessage(char *message, size_t *size, char *opt)
{
    int ret = 0;
    int64_t input;
    char *end;
    input = (int64_t)strtol(opt, &end, DUMP_DECIMAL);
    if (input == 1) {
        SetDfileDumpFrameSwitch(1);
        ret = sprintf_s(message, DUMP_INFO_MAX, "Signaling packet switch is open");
    } else if (input == 0 && end != opt) {
        SetDfileDumpFrameSwitch(0);
        ret = sprintf_s(message, DUMP_INFO_MAX, "Signaling packet switch is close");
    } else {
        ret = sprintf_s(message, DUMP_INFO_MAX, "Invalid input");
    }
    if (ret == -1) {
        DFILE_LOGE(TAG, "write message failed");
        return NSTACKX_EFAILED;
    }

    *size = strlen(message) + 1;
    return NSTACKX_EOK;
}

static int32_t HidumpUnknowOpt(char *message, size_t *size)
{
    int32_t ret = 0, retTemp = 0;
    bool flag = 0;
    retTemp = sprintf_s(message + ret, DUMP_INFO_MAX - ret, "Parse option fail, please check your option!");
    retTemp == -1 ? (flag = 1) : (ret = ret + retTemp);
    retTemp = sprintf_s(message + ret, DUMP_INFO_MAX - ret,
        "\n-h   help information about the hidump dfile command.\n"
        "-l   Displays all session IDs.\n"
        "-m   signaling packet switch, 1:open, 0:close.\n"
        "-s   Displays information about the transmit end/receive end.\n"
        "     transmit end: capability, sending rate, I/O rate, send block number.\n"
        "     receive end: capability, I/O rate, retransmissions number, recev number, total number\n");
    retTemp == -1 ? (flag = 1) : (ret = ret + retTemp);
    if (flag == 1) {
        DFILE_LOGE(TAG, "write message failed");
        return NSTACKX_EFAILED;
    }

    *size = strlen(message) + 1;
    return NSTACKX_EOK;
}

static int32_t DFileDfxCheckArg(uint32_t argc, const char **arg, DFileDumpFunc dump)
{
    if (dump == NULL) {
        DFILE_LOGE(TAG, "dump is null");
        return NSTACKX_EFAILED;
    }
    if (argc <= 1 || argc > DFILE_DFX_DUMP_MAX_ARGC) {
        DFILE_LOGE(TAG, "argc is invalid %u", argc);
        return NSTACKX_EFAILED;
    }
    if (arg == NULL) {
        DFILE_LOGE(TAG, "argv is NULL");
        return NSTACKX_EFAILED;
    }
    for (uint32_t i = 0; i < argc; i++) {
        if (arg[i] == NULL) {
            DFILE_LOGE(TAG, "argv[%d] is NULL", i);
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

static int32_t DFileDfxDumpDoParseOpt(int32_t opt, NstackGetOptMsg optMsg, void *softObj, DFileDumpFunc dump,
    char *message)
{
    int32_t ret;
    size_t size = 0;
    char *optArg;
    switch (opt) {
        case 'h':
            ret = HidumpHelp(message, &size);
            break;
        case 'l':
            ret = HidumpList(message, &size);
            break;
        case 'm':
            optArg = (char *)NstackGetOptArgs(&optMsg);
            ret = HidumpMessage(message, &size, optArg);
            break;
        case 's':
            optArg = (char *)NstackGetOptArgs(&optMsg);
            ret = HidumpInformation(message, &size, optArg);
            break;
        default:
            (void)HidumpUnknowOpt(message, &size);
            ret = NSTACKX_EFAILED;
            break;
    }
    dump(softObj, message, size);
    (void)memset_s(message, DUMP_INFO_MAX, 0, DUMP_INFO_MAX);
    return ret;
}

int32_t DFileDfxDump(uint32_t argc, const char **arg, void *softObj, DFileDumpFunc dump)
{
    int32_t opt = 0, isParseOpt = 0;
    size_t size = 0;
    char *dumpFailMsg = "dump show failed!";
    char *message = (char *)calloc(1, DUMP_INFO_MAX * sizeof(char));
    if (message == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_EFAILED;
    }
    if (DFileDfxCheckArg(argc, arg, dump) != NSTACKX_EOK) {
        if (dump != NULL) {
            (void)HidumpUnknowOpt(message, &size);
            dump(softObj, message, size);
        }
        free(message);
        return NSTACKX_EFAILED;
    }

    NstackGetOptMsg optMsg;
    (void)NstackInitGetOptMsg(&optMsg);

    while ((opt = NstackGetOpt(&optMsg, argc, arg, "s:m:hl")) != NSTACK_GETOPT_END_OF_STR) {
        isParseOpt = 1;
        if (DFileDfxDumpDoParseOpt(opt, optMsg, softObj, dump, message) != NSTACKX_EOK) {
            dump(softObj, dumpFailMsg, strlen(dumpFailMsg) + 1);
            free(message);
            return NSTACKX_EFAILED;
        }
    }

    if (!isParseOpt) {
        (void)HidumpUnknowOpt(message, &size);
        dump(softObj, message, size);
        free(message);
        return NSTACKX_EFAILED;
    }
    free(message);
    return NSTACKX_EOK;
}
#endif

bool GetDfileDumpFrameSwitch(void)
{
#ifdef DFILE_ENABLE_HIDUMP
    return g_dfileDumpFrameSwitch;
#else
    return NSTACKX_FALSE;
#endif
}

static void EventAssemble(char *eventName, DFileEventType eventType, DFileEventLevel eventLevel, uint32_t eventNum,
    DFileEventParam *transParam)
{
    DFileEvent temp;
    DFileEvent *msg = &temp;
    if (strcpy_s(msg->eventName, DFILE_EVENT_NAME_LEN, eventName) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    msg->type = eventType;
    msg->level = eventLevel;
    msg->paramNum = eventNum;
    msg->params = transParam;
    NSTACKX_DFileAssembleFunc(NULL, msg);
}

void AckLossEvent(uint8_t lostAckCnt)
{
    char valueStr[DFILE_EVENT_NAME_LEN];
    char eventName[DFILE_EVENT_NAME_LEN] = "lostAck";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    if (sprintf_s(valueStr, DFILE_EVENT_NAME_LEN, "lostAck: %hhu", lostAckCnt) <= NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "lostAck") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_FAULT, DFile_EVENT_LEVEL_CRITICAL, 1, transParam);
}

void WaitFileHeaderTimeoutEvent(DFileTransErrorCode errorCode)
{
    char valueStr[DFILE_EVENT_NAME_LEN];
    char eventName[DFILE_EVENT_NAME_LEN] = "Header confirm timeout";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    if (sprintf_s(valueStr, DFILE_EVENT_NAME_LEN, "Errorcode: %u", errorCode) <= NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "Errorcode") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_FAULT, DFile_EVENT_LEVEL_CRITICAL, 1, transParam);
}

void ReceiverIdleTimeoutEvent(uint32_t elapseTime)
{
    char valueStr[DFILE_EVENT_NAME_LEN];
    char eventName[DFILE_EVENT_NAME_LEN] = "ReceiverIdleTimeout";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    if (sprintf_s(valueStr, DFILE_EVENT_NAME_LEN, "Over %u ms not recv data.", elapseTime) <= NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "ReceiverIdleTimeout") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_FAULT, DFile_EVENT_LEVEL_CRITICAL, 1, transParam);
}

void DFileServerCreateEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Server created";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "server string copy name failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "server string copy value failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void DFileClientCreateEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Client created";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "client string copy name failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "client string copy value failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void DFileSendFileBeginEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Send file begin";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send file string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "send file string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void PeerShuttedEvent(uint8_t socketIndex)
{
    char valueStr[DFILE_EVENT_NAME_LEN];
    char eventName[DFILE_EVENT_NAME_LEN] = "Peer shutted down";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    if (sprintf_s(valueStr, DFILE_EVENT_NAME_LEN, "SocketIndex: %hhu", socketIndex) <= NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "SocketIndex") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_FAULT, DFile_EVENT_LEVEL_CRITICAL, 1, transParam);
}

void TransferCompleteEvent(const double rate)
{
    char valueStr[DFILE_EVENT_NAME_LEN];
    char eventName[DFILE_EVENT_NAME_LEN] = "transferring completed";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    if (sprintf_s(valueStr, DFILE_EVENT_NAME_LEN, "rate: %.2f MB/s", rate) <= NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "transrate") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_STATISTIC, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void AcceptSocketEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Accept socket success";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "accept string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "accept string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

#ifdef DFILE_ADAPT_MTP
void MtpServerCreateEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Mintp Server created";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "server string copy name failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "server string copy value failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void MtpClientCreateEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Mintp Client created";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "client string copy name failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "client string copy value failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_BEHAVIOR, DFile_EVENT_LEVEL_MINOR, 0, transParam);
}

void MtpPeerShuttedEvent(void)
{
    char valueStr[DFILE_EVENT_NAME_LEN] = "";
    char eventName[DFILE_EVENT_NAME_LEN] = "Mintp Peer shutted down";

    DFileEventParam temp;
    DFileEventParam *transParam = &temp;
    transParam->type = DFile_PARAM_TYPE_STRING;

    if (strcpy_s(transParam->name, DFILE_EVENT_NAME_LEN, "NA") != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }
    if (strcpy_s(transParam->value.str, DFILE_EVENT_NAME_LEN, valueStr) != NSTACKX_EOK) {
        DFILE_LOGE(TAG, "string copy failed");
        return;
    }

    EventAssemble(eventName, DFile_EVENT_TYPE_FAULT, DFile_EVENT_LEVEL_CRITICAL, 0, transParam);
}
#endif
