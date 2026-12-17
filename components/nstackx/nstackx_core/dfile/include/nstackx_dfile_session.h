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

#ifndef NSTACKX_DFILE_SESSION_H
#define NSTACKX_DFILE_SESSION_H
#include <signal.h>
#include "nstackx_event.h"
#include "nstackx_socket.h"
#include "nstackx_dfile.h"
#include "nstackx_file_manager.h"
#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_private.h"
#include "nstackx_timer.h"
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_dfile_mtp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_EPOLL_SIZE 128
#define MAX_PEERINFO_SIZE 10
#define MAX_SEND_TRANSFERDONE_ACK_FRAME_COUNT 14
#define MAX_TRANSFERDONE_ACK_NODE_COUNT 100
#define MAX_TRANSTATELISTSIZE           100
#define MP_SINGLE_MODE_OFF 255

#define INVALID_BUFFER_LEVEL (-1)
#define RMEM_LEVEL_DELTA 20
#define RMEM_LEVEL_DELTA_RE (-20)
#define RESULT_VALUE_DEFAULT 0x00
#define DEC_ERROR_MAX 3

typedef enum {
    DFILE_PEER_STATE_CONNECTED = 0,
    DFILE_PEER_STATE_CLOSED,
} DFilePeerConnectState;

typedef enum {
    DFILE_SESSION_TYPE_CLIENT = 1,
    DFILE_SESSION_TYPE_SERVER,
} DFileSessionType;

typedef enum {
    DFILE_SINGLE_PATH,
    PATH_MULTIPATH_UDP,
    PATH_MULTIPATH_MTP,
} DFilePathType;

typedef struct {
    List list;
    uint32_t sendLen;
    uint8_t *frame;
    size_t length;
    union {
        struct sockaddr_in peerAddr;
        struct sockaddr_in6 peerAddr6;
    };
    uint8_t socketIndex;
} QueueNode;

typedef struct {
    pthread_t senderTid;
    sem_t sendWait;
    sem_t semNewCycle;
} SendThreadPara;

typedef struct {
    List entry;
    void *addr;
    size_t len;
} IovList;

typedef struct {
    List list;
    uint16_t transId;
    uint16_t sendNum;
    PeerInfo *peerInfo;
    uint8_t *sendBuff;
    size_t sendBufferLength;
} TransferDoneAckNode;

typedef struct {
    uint8_t isWorking;
    uint16_t transId;
    PeerInfo *peerInfo;
} TransSlot;

typedef enum {
    DFILE_OPT_SET_SUCC,
    DFILE_OPT_SET_FAIL,
    DFILE_OPT_SET_OUT_OF_RANGE,
    DFILE_OPT_SET_RESULT_BUTT,
} DFileOptSetResType;

typedef enum {
    DFILE_SET_CLEAR_POLICY_STATE_NONE,
    DFILE_SET_CLEAR_POLICY_STATE_PROCESSING,
    DFILE_SET_CLEAR_POLICY_STATE_DONE,
} DFileSetClearPolicyState;

struct NotifyFileListStateArgs {
    DFileSession *session;
    DFileMsgType msgType;
    const DFileMsg *msg;
};
typedef enum {
    MTP_MP_PATH_NOT_INIT,
    MTP_MP_PATH_WORKING,
    MTP_MP_PATH_DELETING,
} MtpMpPathStatus;

struct RstTransferArgs {
    DFileSession *session;
    uint64_t breakPointSize;
    uint16_t fileId;
    uint16_t transId;
    int32_t errorType;
};

struct DFileSession {
    List list;
    uint16_t sessionId; /* reserve for multi session */
    DFileSessionType sessionType;
    SocketProtocol protocol;
    pthread_t tid;
    EpollDesc epollfd;
    List eventNodeChain;
    pthread_mutex_t eventChainLock;
    uint8_t closeFlag;
    uint8_t resetFlag;
    uint8_t isMultiPath;
    uint8_t isMultiPathMtp;
    int8_t isMultiPathMtpV2; /* suporrt senddoneframe and unorder send data */
    pthread_mutex_t socketLock; /*only protect source when transfer thread clear and mpReqFrame or mpResFrame useing*/
    uint8_t mpSingleMode;
    uint32_t vtransDefaultSize;
    List vtransManagerList;
    pthread_mutex_t transIdLock;
    BindType bindType;
    DFileMsgReceiver msgReceiver;
    OnDFileRenameFile onRenameFile;
    uint16_t lastDFileTransId; /* for client, server will use client trans id */
    uint16_t wantTransId; /* for server to get next trans id */
    List dFileTransChain;
    List peerInfoChain;
    MutexList transferDoneAckList; /* DATA:FileListTask */
    uint32_t peerInfoCnt;
    FileManager *fileManager;
    SendThreadPara sendThreadPara[NSTACKX_MAX_CLIENT_SEND_THREAD_NUM];
    uint8_t addiSenderCloseFlag;
    volatile uint8_t tos;
    pthread_t receiverTid;
    pthread_t controlTid;
    List inboundQueue;
    pthread_mutex_t inboundQueueLock;
    uint64_t inboundQueueSize;
    List pendingFileLists;
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    List smallFileLists;
#endif
    uint32_t fileListProcessingCnt;
    uint32_t fileListPendingCnt;
    uint32_t smallListProcessingCnt;
#ifdef NSTACKX_SMALL_FILE_SUPPORT
    uint32_t smallListPendingCnt;
#endif
    /*
     * Receiver thread is blocking at "select" most of time.
     * This "receiverPipe" is used to unblock "select" and terminate receiver thread during NSTACKX_DFileClose(),
     * decreasing the closing time.
     */
    struct timespec measureBefore;
    PipeDesc receiverPipe[PIPE_FD_NUM];
    uint64_t recvBlockNumDirect;
    uint64_t recvBlockNumInner;
    atomic_t totalSendBlocks;
    atomic_t totalRecvBlocks;
    uint8_t partReadFlag;
    atomic_t sendBlockListEmptyTimes;
    uint16_t clientSendThreadNum;
    uint8_t cycleRunning[2];
    struct timespec startTs;
    uint64_t bytesTransferred;
    uint32_t transCount;
    atomic_t unprocessedReadEventCount;
    uint8_t mainLoopActiveReadFlag;
    List freeIovList[NSTACKX_MAX_CLIENT_SEND_THREAD_NUM];
    uint8_t transFlag;
    uint32_t abmSwitchStatus; // 1: on; 0: off
    uint32_t capability;
    uint32_t internalCaps;
    uint32_t capsCheck;
    MutexList tranIdStateList;
    uint32_t wlanCategory;
    TransSlot transSlot[NSTACKX_FILE_MANAGER_THREAD_NUM];
    int32_t allTaskCount;
    uint32_t maxFrameSize;
    uint32_t decContinuousError;
    bool decSuccess;
    uint8_t listIndex;
    pthread_mutex_t backPressLock;
    uint32_t stopSendCnt[NSTACKX_MAX_CLIENT_SEND_THREAD_NUM];
    uint8_t notifyResumed;
    uint32_t totalRecvFileNum; /* DFX */
#ifdef DFILE_ADAPT_MTP
    uint8_t isSupportMtp;
    uint8_t useMtpFlag;
    uint8_t isBothSupportMulticast;
    uint8_t multicastGroupId;
    uint32_t mtpCapability;
    uint32_t peerMtpCapability;
    MtpSession *mtpSession;
    uint8_t mtpSessionCreateState;
    uint64_t startCpu;
    MtpSocket *volatile mtpSocket[NSTACKX_MULTI_PATH_NUM];
    atomic_t mtpMpPathStatus[NSTACKX_MULTI_PATH_NUM];
    uint8_t toUseMcast;
    uint8_t isJoinMultiGroup;
    uint8_t mcastNegotiateAcked;
    uint8_t mcastNegotiateTimeout;
    struct sockaddr_mtp mcastPeerAddr;
#endif
    uint8_t localUseHeaderEnc;
    uint8_t remoteUseHeaderEnc;
    uint8_t settingUseHeaderEnc;
    pid_t allTid[DFILE_MAX_THREAD_NUM]; /* thread pos io_0, io_1, io_2, send_0, send_1, send_2, recv, mainloop */
    int32_t detailErrorCode;
    DFileSetClearPolicyState setClearPolicyState;
    DFileOptSetResType setClearPolicyRes;
    bool notParallelCtrl; /* 0: parallele transfer 1: not parallel transfer */
    sem_t setClearPolicyWait;
    volatile bool setClearPolicyWaitInited;
    DFileOptValueClearPolicy clearPolicy;
    volatile bool hasReportFilesState;
    sem_t blockEvtSem;
    volatile bool hasReportConnSucc;
    volatile bool hasReportMpAddPathConnSucc;
    uint32_t speedLimit;
    atomic_t sessionOpenFdCount;
    DFileFileCallback fileCallbacks;
    uint32_t cipherCapability;
    CryptPara cryptPara;
    uint64_t lastCtrlMsgTs;
    uint8_t plaintBuff[NSTACKX_DEFAULT_FRAME_SIZE];
    uint8_t sendBuff[NSTACKX_DEFAULT_FRAME_SIZE];
    sem_t rstFrameAckWait;

    Socket *volatile socket[NSTACKX_MULTI_PATH_NUM];
    Socket *volatile acceptSocket[NSTACKX_MULTI_PATH_NUM];
    DFileLinkType linkType[NSTACKX_MULTI_PATH_NUM];
    uint8_t mpPeerState[NSTACKX_MULTI_PATH_NUM];
    pthread_t senderTid[NSTACKX_MULTI_PATH_NUM];
    List outboundQueue[NSTACKX_MULTI_PATH_NUM];
    pthread_mutex_t outboundQueueLock[NSTACKX_MULTI_PATH_NUM];
    sem_t outboundQueueWait[NSTACKX_MULTI_PATH_NUM];
    uint64_t outboundQueueSize[NSTACKX_MULTI_PATH_NUM];
    uint8_t *recvBuffer[NSTACKX_MULTI_PATH_NUM];
    uint32_t recvLen[NSTACKX_MULTI_PATH_NUM];
    uint8_t acceptFlag[NSTACKX_MULTI_PATH_NUM];
    uint8_t sendRemain[NSTACKX_MULTI_PATH_NUM];
    volatile SettingState state;
    uint32_t maxRate;
    bool hasDpa;
    uint8_t isUseDpa; // 是否使用dpa
    uint8_t localUseDpa;
    uint8_t remoteUseDpa;
    bool notUseIoUring;
    atomic_t transIdSendDone;
    bool hasRealPathCheck;
};

#define MCAST_N_BLOCK 512
#define MCAST_HALF_N_BLOCK (MCAST_N_BLOCK>>1)
typedef enum {
    MCAST_NOTIFY_TYPE_BLOCK = 0,
    MCAST_NOTIFY_TYPE_NBLOCK,
    MCAST_NOTIFY_TYPE_ALLDONE,
    MCAST_NOTIFY_TYPE_MAX
} McastNotifyType;

int32_t DFileWriteHandle(const uint8_t *frame, size_t len, void *context);
void NotifyMsgRecver(DFileSession *session, DFileMsgType msgType, const DFileMsg *msg);
void TerminateMainThreadInner(void *arg);
void *DFileMainLoop(void *arg);
void *DFileSenderHandle(void *arg);
void *DFileReceiverHandle(void *arg);
void NotifyPipeEvent(const DFileSession *session);
void DestroyReceiverPipe(DFileSession *session);
int32_t CreateReceiverPipe(DFileSession *session);

int32_t CreateFileManager(DFileSession *session, const uint8_t *key, uint32_t keyLen, uint8_t isSender,
    ConnectType connType);
int32_t DFileStartTrans(DFileSession *session, FileListInfo *fileListInfo);
int32_t StartDFileThreadsInner(DFileSession *session);
void DFileSessionSendSetting(PeerInfo *peerInfo);
int32_t DFileSessionSendOption(PeerInfo *peerInfo, const DFileOpt *opt);
void CalculateSessionTransferRatePrepare(DFileSession *session);

void DestroyQueueNode(QueueNode *queueNode);
PeerInfo *ClientGetPeerInfoByTransId(uint16_t transId, DFileSession *session);
PeerInfo *GetPeerInfoBySocketIndex(uint8_t socketIndex, const DFileSession *session);
void NotifySessionProgress(DFileSession *session);
int32_t DFileSessionHandleReadBuffer(DFileSession *session, const uint8_t *buf, size_t bufLen,
                                     struct sockaddr_in *peerAddr, uint8_t socketIndex);
int32_t DFileSessionBufferEnqueue(DFileSession *session, const uint8_t *buf,
                                  size_t bufLen, struct sockaddr_in *peerAddr,
                                  DFileFrame **dFileFrame);
void DFileRecvCalculateRate(DFileSession *session, DFileFrame *dFileFrame,
                            struct sockaddr_in *peerAddr);
void PostReadEventToMainLoop(DFileSession *session);
int32_t DFileAcceptSocket(DFileSession *session, uint8_t index);
void HandlePeerDown(DFileSession *session, uint8_t socketIndex, int32_t errorCode);

int32_t WaitSocketEvent(const DFileSession *session, SocketDesc fd, uint32_t timeoutMs,
    uint8_t *canRead, uint8_t *canWrite);

int32_t CheckFdSetSize(SocketDesc sock);
void FreeTransFileListInfo(FileListInfo *fileListInfo);
void StartPendingTrans(DFileSession *session, uint8_t smallFlag);
int32_t NSendFile(BlockFrame *block, int tofd, int fromfd, int64_t offset, size_t count);
DFileTrans *SearchDFileTransNode(List *dFileTransChain, uint16_t transId);
DFileTrans *CreateTrans(uint16_t transId, DFileSession *session, PeerInfo *peerInfo, uint8_t isSender);
void PostFatalEvent(DFileSession *session, int32_t errorCode);
int32_t DFileSessionSendRstFrame(PeerInfo *peerInfo, RstFramePara *rstFramePara);
int32_t NotifyFilesState(const DFileSession *session, DFileMsgType msgType, const DFileMsg *msg);
void NotifyCreateTransFailed(DFileSession *session);
PeerInfo *SearchMpPeerInfoByIndex(const DFileSession *session, uint8_t socketIndex);
void InitSettingFrame(const PeerInfo *peerInfo, SettingFrame *settingFramePara, uint8_t socketIndex);
void EnableSettingTimer(PeerInfo *peerInfo, DFileMsg* data);
void EnableAddPathTimer(PeerInfo *peerInfo, DFileMsg* data);

#define DFILE_SESSION_TERMINATE_FLAG 0x01
#define DFILE_SESSION_FATAL_FLAG     0x02
#define DFILE_SESSION_RESET_FLAG     0x01

static inline void DFileSessionSetFatalFlag(struct DFileSession *session)
{
    session->closeFlag |= DFILE_SESSION_FATAL_FLAG;
}

static inline void DFileSessionSetTerminateFlag(struct DFileSession *session)
{
    session->closeFlag |= DFILE_SESSION_TERMINATE_FLAG;
}

static inline int32_t DFileSessionCheckFatalFlag(const struct DFileSession *session)
{
    return session->closeFlag & DFILE_SESSION_FATAL_FLAG;
}

static inline void DFileSessionSetResetFlag(struct DFileSession *session)
{
    session->resetFlag |= DFILE_SESSION_RESET_FLAG;
}

static inline void ClearSessionStats(struct DFileSession *session)
{
    NSTACKX_ATOM_SET(&(session->sendBlockListEmptyTimes), 0);
}

static inline bool InMpEscape(const struct DFileSession *session)
{
    return session->mpSingleMode != MP_SINGLE_MODE_OFF;
}

static inline bool CapsGSO(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_UDP_GSO;
}

static inline bool PeerSupportGSO(const struct DFileSession *session, const PeerInfo *peerInfo)
{
    return session->socket[peerInfo->socketIndex]->supportGSO == NSTACKX_TRUE;
}

static inline bool CapsLinkSeq(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_LINK_SEQUENCE;
}

static inline bool CapsMpLinkSeq(const struct DFileSession *session)
{
    return session->isMultiPath && CapsLinkSeq(session);
}

static inline bool CapsNoRW(const struct DFileSession *session)
{
    return session->internalCaps & NSTACKX_INTERNAL_CAPS_NORW;
}

static inline bool CapsMemLog(const struct DFileSession *session)
{
    return session->internalCaps & NSTACKX_INTERNAL_CAPS_MEMLOG;
}

static inline bool CapsTcp(const struct DFileSession *session)
{
    return ((session->capability & NSTACKX_CAPS_WLAN_CATEGORY) && (session->wlanCategory == NSTACKX_WLAN_CAT_TCP));
}

static inline bool CapsNoRtt(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_NO_RTT;
}

static inline bool CapsTcpNoRtt(const struct DFileSession *session)
{
    return (CapsTcp(session) && CapsNoRtt(session));
}

static inline bool CapsRecvFeedback(const struct DFileSession *session)
{
    return session->capsCheck & NSTACKX_INTERNAL_CAPS_RECV_FEEDBACK;
}

static inline bool CapsCrcCheck(const struct DFileSession *session)
{
    return ((session->capsCheck & NSTACKX_INTERNAL_CAPS_CRC_CHECK) &&
        (session->capsCheck & NSTACKX_INTERNAL_CAPS_DEVICE_L2));
}

static inline bool CapsEmptyDir(const struct DFileSession *session)
{
#ifdef BUILD_FOR_WINDOWS
    return false;
#else
    return session->capsCheck & NSTACKX_INTERNAL_CAPS_EMPTY_DIR;
#endif
}

static inline bool CapsAlgNoRate(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_ALG_NORATE;
}

static inline bool CapsResumableTrans(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_RESUMABLE_TRANS;
}

static inline bool CapsZeroCopy(const struct DFileSession *session)
{
    return (CapsTcp(session) && (session->capability & NSTACKX_CAPS_ZEROCOPY));
}

static inline bool CapsMpV2(const struct DFileSession *session)
{
    return session->capability & NSTACKX_CAPS_MULTIPATH_MTP;
}

static inline bool CapsClearPolicy(const struct DFileSession *session)
{
    return (session->capsCheck & NSTACKX_INTERNAL_CAPS_CLEAR_POLICY);
}

static inline bool CapsSoftDpa(const struct DFileSession *session)
{
    return (session->capsCheck & NSTACKX_INTERNAL_CAPS_DPA);
}

static inline bool CapsEncryptCtrlMsg(const struct DFileSession *session)
{
    return (session->capsCheck & NSTACKX_INTERNAL_CAPS_ENCRYPT_CTRLMSG);
}

static inline bool CapsRecvMmsg(const struct DFileSession *session)
{
    return (session->capsCheck & NSTACKX_INTERNAL_CAPS_RECVMMSG);
}

static inline bool CapsChaCha(const struct DFileSession *session)
{
    return (session->fileManager->keyLen == CHACHA20_KEY_LENGTH) &&
           (session->cipherCapability & NSTACKX_CIPHER_CHACHA);
}

void NSTACKX_DFileAssembleFunc(void *softObj, const DFileEvent *info);
void DFileSetEvent(void *softObj, DFileEventFunc func);

static inline int32_t CheckDfileType(uint8_t type)
{
    if (type >= NSTACKX_DFILE_TYPE_MAX || type < NSTACKX_DFILE_FILE_HEADER_FRAME) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static inline int32_t CheckSessionType(DFileSessionType type)
{
    if (type < DFILE_SESSION_TYPE_CLIENT || type > DFILE_SESSION_TYPE_SERVER) {
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

static inline bool UseHeaderEnc(const struct DFileSession *session)
{
    return session != NULL && session->settingUseHeaderEnc == NSTACKX_TRUE && session->fileManager->keyLen > 0;
}

PeerInfo *SearchPeerInfoNode(const DFileSession *session, const struct sockaddr_in *peerAddr);

void SetPeerInfoStateNegotiated(PeerInfo *peerInfo);

#ifdef __cplusplus
}
#endif
#endif // NSTACKX_DFILE_SESSION_H
