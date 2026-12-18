/*
 * Copyright (c) 2023~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_MTP_TRANSFER_H
#define NSTACKX_DFILE_MTP_TRANSFER_H

#ifdef DFILE_ADAPT_MTP
#include <stdint.h>
#include <stdbool.h>
#include "nstackx_dfile_transfer.h"
#include "nstackx_dfile_mtp_file.h"
#include "nstackx_dfile_mtp_util.h"
#include "nstackx_mintp.h"
#include "nstackx_dfile_1_to_n.h"
#include "nstackx_dfile_session.h"

#ifdef __cplusplus
extern "C" {
#endif
#define DFILE_MTP_TRANSFER_THREAD_NAME "dfile_mtp_transfer"
#define MTP_BIND_CORE CPU_IDX_5
#define MTP_WAIT_FILE_OPEN_US 1000
#define MTP_WAIT_FILE_CAN_WRITE_US 5000
#define MTP_ATOM_FETCH_DEC(ptr) __sync_fetch_and_sub((ptr), 1)
#define MTP_MILLI_TICKS 1000
#define MTP_MICRO_TICKS 1000000
#define MTP_CONG_CONFIG_INIT_CWND 128
#define MTP_CONG_CONFIG_AVOID_RATIO 3
#define MTP_SPLICE_RETRY_MAX_TIMES 100
#define MTP_RECV_SEMWAIT_TIMEOUT_SEC 5
#define MTP_PRINTF_SOCKSTAT_PER_CNT 11
#define MTP_RECV_DATA_PER_ROUND 52428800
#ifndef MSG_SENDPAGE_NOPOLICY
#define MSG_SENDPAGE_NOPOLICY 0x10000
#endif /* MSG_SENDPAGE_NOPOLICY */
#define ACK_TIME_INTERVAL_MS 1000
typedef struct {
    SocketDesc sockfd;
    uint32_t fileRecvNum;
    uint32_t emptyFileNum;
    MtpSession *mtpSession;
    MtpFileCtx *mtpFileCtxArray;
} MtpRecvFileUnorderedCtx;

typedef struct MtpSendTask_ {
    List list;
    MtpSession *mtpSession;
    DFileTrans *dFileTrans;
    uint16_t transId;
    int32_t *fdList;
    char **receivedFileList;
    uint32_t fileNum;
    uint32_t emptyFileNum;
    uint64_t totalBytes;
    uint64_t bytesTransferred;
    uint64_t bytesTransferredLastRecord;
    uint64_t bytesTransferredMcast; // 组播数据
    uint64_t bytesTransferredLastRecordMcast;
    uint64_t bytesTransferredValidMcast; // 组播有效数据
    uint32_t bytesReceivedValidMcast; // 接收端一轮收到的组播有效数据量
    uint64_t bytesTransferredRetransMcast; // 组播重传数据
    uint64_t bytesTransferredUniMcast; // 组播中走单播数据
    uint64_t mcastTime; // 组播发送耗时
    uint64_t mcastRetransTime; // 组播重传耗时
    uint64_t mcastUniTime; // 组播纯单播耗时
    uint64_t mcastWaitAckTime; // 组播等待bitmap回复的时间
    uint64_t mcastRetransWaitAckTime; // 组播重传等待ack回复的时间
    uint8_t isTransferDone;
    struct timespec lastRecordTime;
    uint32_t *mtpFileIdList;
    uint32_t postEventCnt;
    FileUnorderTransInfo unorderTransInfo;
    MtpFileCtx *mtpFileCtxArray; // only used when unorderTrans is enabled
    uint32_t intervalSendCount;
    uint32_t amendSendRate;
    uint8_t periodRunning;
    struct timespec periodStartTime;
    struct timespec periodEndTime;
    int64_t overRun;
    uint32_t sendHeaderFlags;  // 判断当前socket有没有发送header
    uint32_t recvStatus;           // 目前task任务的状态
    uint32_t sendStatus;           // 接受端发送task任务的状态

    bool headerConfirm;    // 标志是否收到了headerconfirm
    uint16_t maxSendFileid;
    AckAndSockerr ackAndSockerr[NSTACKX_MULTI_PATH_NUM];
    int16_t errSockId;
    uint16_t AckTimeCount;
    List headerList;
    RecodeByTranferred recBytesTranferred[NSTACKX_MULTI_PATH_NUM];
    uint8_t mcastDone;
    uint8_t *packetBitmap[MCAST_N_BLOCK];          // 已接收block位图
    uint32_t packetBitmapLen[MCAST_N_BLOCK];   // per-task: 每个block的packet数量，不受全局mcastSendProgress batch清零影响
    uint64_t blockIndex[MCAST_N_BLOCK];        // per-task: 每个block的文件内block序号
    uint16_t fileId[MCAST_N_BLOCK];            // per-task: 每个block的fileId
    uint16_t fileHash;
    uint8_t mcasting;
    uint8_t isMcastBaseTask;
    uint8_t mcastFallback;      /* 组播失败回退到单播标志 */
    int32_t StartGlobalBlockIndex;  /* 任务开始时的全局block索引 */
    int32_t EndGlobalBlockIndex;    /* 任务结束时的全局block索引 */
    uint8_t mcastFirstBatchSent;
    MtpRecvFileUnorderedCtx *recvCtx;
    bool isFileCtxRetry;
    MtpFileCtx *lastFileCtx;
    pthread_mutex_t lock;
    atomic_t refCnt;
    uint32_t hasSentFileNum;
    bool hasPostTailBlockEvent;
    int32_t fastRetrySockId;
    uint8_t mtpMpWorkIndex;
    bool hasFileSendByMtp;
} MtpTransferTask;

struct DFileMcastSendProgress {
    uint16_t fileId[MCAST_N_BLOCK];
    uint64_t blockIndex[MCAST_N_BLOCK];
    uint32_t packetBitmapLen[MCAST_N_BLOCK];
    uint64_t globalBlockIndex[MCAST_N_BLOCK];
    uint64_t usetoMcastSent[MCAST_N_BLOCK];
    uint32_t batchProcessIndex;
    uint32_t curProcessIndex;
    uint64_t initialSend; // 已完成轮次的组播数据量（累加）
    pthread_mutex_t mcastNotifyLock;
    pthread_cond_t mcastNotifyCond;
    pthread_mutex_t mcastBatchLock;
    pthread_cond_t mcastBatchDone;
    McastNotifyType mcastNotifyFlag; // 0: 4MB done, 1: N block done, 2: all done
    uint8_t RtxdoneCnt;
    uint8_t RtxdoneCntResetDone;  /* 标记当前批次是否已重置RtxdoneCnt */
    pthread_mutex_t rtxDoneLock;   /* RtxdoneCnt 等待锁 */
    pthread_cond_t rtxDoneCond;    /* RtxdoneCnt 等待条件变量 */
    uint64_t curSend; // 当前轮次组播已发送
    uint32_t StartGlobalBlockIndex;
    uint32_t EndGlobalBlockIndex;
    uint16_t curSessionId;
    atomic_t McastingTaskNum;
    uint8_t tmpMcastingTaskNum;
    struct timespec lastMcastReceivedts;
    pthread_mutex_t mcastUpdateLock;
};
struct DFileMultiCastGroup {
    uint32_t groupId;
    List sessionChain;
    uint32_t sessionNum;
    void *mtpMcastSocket;
    uint8_t multicastKeyLen;
    uint8_t multicastKey[AES_256_KEY_LENGTH];
    uint8_t multicastMac[ETH_ALEN];
    uint8_t multicastPort;
    uint8_t multicastId;
    uint8_t grabFlag;
    CryptPara cryptPara;

    /* 组播线程控制块 */
    pthread_t mcastRecvThreadId;           // 组播接收线程ID
    atomic_t mcastRecvThreadRunning; // 组播接收线程运行状态
    pthread_t mcastSendThreadId;           // 组播发送线程ID
    atomic_t mcastSendThreadRunning; // 组播发送线程运行状态
    /* 组播进度管理 */
    uint64_t mcastBytesTransferredLastRecord;
    uint64_t mcastBytesTransferred;
    uint64_t mcastDurationTimeLastRecord;
    uint64_t mcastDurationTime;
    /* 组播切换控制 */
    struct DFileMcastSendProgress mcastSendProgress;

    uint8_t sendThreadInited;
    List mcastSendTaskQueue;
    pthread_mutex_t mcastSendTaskQueueLock;
    pthread_cond_t mcastSendTaskQueueCond;
    uint64_t mcastSendTaskQueueSize;

    /* 组播任务队列管理：ActiveTaskList + PendingTaskList */
    List mcastActiveTaskList;            /* 正在执行的组播任务链表，所有任务fileHash相同 */
    List mcastPendingTaskList;           /* 等待组播任务链表，fileHash与当前不同 */
    uint64_t mcastActiveTaskListSize;    /* ActiveTaskList 任务数量 */
    uint64_t mcastPendingTaskListSize;   /* PendingTaskList 任务数量 */
    uint16_t currentFileHash;            /* 当前组播任务的fileHash */
    uint8_t hasCurrentHash;              /* 是否有当前Hash */

    uint8_t recvThreadInited;
    List mcastRecvTaskQueue;
    pthread_mutex_t mcastRecvTaskQueueLock;
    uint64_t mcastRecvTaskQueueSize;
    sem_t mcastRecvTaskQueueWait;
};

typedef enum {
    MTP_EVENT_DEFAULT,
    // 发送端状态
    STATE_PROCESSING_FILE_HEADER_CONFIRM,       // 处理头文件验证信息
    MTP_EVENT_RETRANSMIT_FILE,                  // 重新发送file
    STATE_SENDING_EVENT_DATA,                   // 发文件内容
    MTP_EVENT_FAST_RETRY_FILE,                  // 重新发送file
//  state with dpa
    MTP_EVENT_DFILE_SEND_DONE,                  // 有dpa时，dfile侧发送完成, 且收到所有ack
    MTP_EVENT_RETRANSMIT_DPA_ERROR_FILE,        // DPA有文件失败，需要transfer重新发
    MTP_EVENT_RETRANSMIT_DPA_ERR_FILE_FINISH,   // 有重传文件，发送完成，但需要等待对端ack
    MTP_EVENT_DPA_ERROR,                        // dpa发送异常
    
    // 接收端
    MTP_EVENT_TRANSMIT_ACK,                     // 1s或收齐主动发ack
    MTP_EVENT_TRANSMIT_HEADER_CONFIRM_FRAME,    // 发送头文件验证

    // 公共
    STATE_PROCESSING_ACK_OR_SOCKERR,            // 处理ackorsockerr
    MTP_EVENT_SET_DONE,                         // 数据收发完（无论有无dpa）
    MTP_PEER_RECV_DONE,                         // peer收完（可能有空文件在管道没处理）
} MtpEventType;

typedef struct {
    List list;
    uint8_t *ptr;
    size_t sendBufferLength;
} FileHeaderList;

typedef struct {
    DFileTrans *dFileTrans;
    uint16_t fileId;
} SendFileIdSuccFramCtx;

typedef struct MtpRecvFileCtx_ {
    PipeDesc pipeOut;
    PipeDesc pipeIn;
    int32_t fileFd;
    SocketDesc sockfd;
    uint64_t totalRecv;
    uint64_t totalWrite;
    uint64_t fileRecvSize;
    uint64_t bytesTransferredBeforeCurrentFile;
    MtpSession *mtpSession;
    MtpTransferTask *mtpTransferTask;
    uint32_t fileRecvNum;
    uint16_t maxFileIndex;
    uint32_t recvDataPerRound;
} MtpRecvFileCtx;

typedef struct {
    List list;
    MtpTransferTask *task;
    DFileSession *session;
    uint16_t fileHash;          /* 任务的fileHash，用于任务队列管理 */
} McastSendTaskNode;

/* 组播任务队列管理函数 */
int32_t McastSubmitTask(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task);
void McastTaskComplete(struct DFileMultiCastGroup *mcastGroup, MtpTransferTask *task);
MtpTransferTask *McastGetNextActiveTask(struct DFileMultiCastGroup *mcastGroup);
void McastRemoveSessionTasks(struct DFileMultiCastGroup *mcastGroup, DFileSession *session);

void McastRemoveSession(DFileSession *session);
int32_t PushMtpMulticastTransferTask(MtpTransferTask *mtpTransferTask);
int32_t CreateMtpServer(MtpSocket *serverSocket, const struct sockaddr_in *sockAddr);
int32_t ConnectMtpServerWithTargetDev(DFileSession *dFileSession, MtpSocket *clientSocket,
    const struct sockaddr_in *serverAddr, const struct sockaddr_in *clientAddr, uint8_t skIndex);
void *DFileMtpTransferHandle(void *arg);
MtpTransferTask *CreateMtpTransferTask(DFileTrans *dFileTrans, MtpFileTask *mtpFileTask);
PeerInfo *MtpSearchPeerInfoNode(const DFileSession *session);
int32_t PushMtpTransferTask(MtpSession *mtpSession, MtpTransferTask *mtpTransferTask);
void DestroyMtpTransferTask(MtpTransferTask *mtpTransferTask);
int32_t MtpSocketSend(const MtpSession *mtpSession, SocketDesc sockfd,
    const uint8_t *buf, int length, size_t msgSize);
int32_t PostSendFileIdSuccFrameEvent(
    MtpTransferTask *mtpTransferTask, DFileTrans *dFileTrans, MtpFileCtx *curMtpFileCtx);
int32_t MtpWriteFile(MtpRecvFileCtx *ctx, const uint8_t *buf, int length);
void MtpRefreshBytesTransferredMcast(MtpTransferTask *mtpTransferTask, uint64_t curSendBytes,
    uint64_t curSendBytesMcast, bool canBeIgnore);
void MtpRefreshBytesTransferred(MtpTransferTask *mtpTransferTask, uint64_t curSendBytes,
    uint64_t curSendByteMp, int16_t sockId);
int32_t IsNeedToCloseSocket(MtpSession *mtpSession, uint8_t sockId);
void ClearHeaderList(List *headerList);
int32_t MtpProcessDFileFrame(MtpSession *mtpSession, uint8_t *frame);
void MtpUpdataDFileTransFSM(DFileSession *dFileSession, DFileTrans *trans, bool setMtpRecvDoneFlag);
int32_t SendMtpFrame(MtpTransferTask *mtpTransferTask, uint8_t *frame,
    size_t length, bool multiPathSend, int sockId);
int32_t MtpRecvFileNonZeroCopy(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx, MtpRecvFileCtx *ctx);
int32_t MtpSendFileNonZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx);
int32_t MtpSendFileLargeDataFrameHeader(MtpTransferTask *mtpTransferTask, uint16_t fileId, uint64_t dataLen,
    uint32_t blockIndex);
int32_t MtpSpliceToFile(MtpRecvFileCtx *ctx, uint64_t length);
int32_t MtpSpliceFromSocket(MtpRecvFileCtx *ctx, uint64_t length);
int32_t MtpSendFileZeroCopy(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx);
int32_t ProssSendData(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray);
int32_t HandleRecvEpollEvent(MtpTransferTask *mtpTransferTask, int sockId, uint32_t eventFlags);
int32_t HandleSendEpollEvent(MtpTransferTask *mtpTransferTask, int sockId,
    uint32_t eventFlags, MtpFileCtx *mtpFileCtxArray);
int32_t IsFileSizeChange(MtpTransferTask *mtpTransferTask,
    MtpFileCtx *mtpFileCtx, uint64_t totalSend, bool isOrder);
uint64_t GetMinFrameSize(uint64_t a, uint64_t b);
int32_t MtpWriteFileFromPipe(MtpRecvFileCtx *ctx);
bool HasEnoughBufferToRecv(MtpSession *mtpSession, int sockId);
int32_t CheckHeaderFrameVaild(MtpSession *mtpSession, int sockId,
    uint8_t *frame, int32_t ret);
int32_t ProcessReceivedFrame(MtpSession *mtpSession);
int32_t GetRetInSocketError(uint32_t eventFlags, int sockId, MtpSession *mtpSession);
uint8_t DFileMtpAcceptSocket(MtpSession *mtpSession, int sockId);
int32_t RecvMtpFrame(MtpSession *mtpSession, uint8_t *frame, size_t *length, int sockId);
void MtpProcessDFileFrameHandle(void *arg);
void WaitMtpTransferTask(const MtpTransferTask *mtpTransferTask, MtpSession *session);
int32_t PopFrontMtpTransferTaskQueue(MtpSession *session, MtpTransferTask **curMtpSendTask);
int32_t ProcessMtpUnorderRecvTask(MtpTransferTask *mtpTransferTask);
int32_t ProcessMtpMpRecvTask(MtpTransferTask *mtpTransferTask);
int32_t ProcessMtpRecvTask(MtpTransferTask *mtpTransferTask);
void DFileMtpSenderHandle(MtpSession *mtpSession);
int32_t GetRetBySocketError(int sockId, MtpSession *mtpSession);
MtpSocket *CreateMtpMulticastSocket(MtpSession *mtpSession);
uint8_t DFileGrabAndCreateMulticastGroup(DFileSession *session, MulticastNegotiateFrame *multicastNegotiateFrame);
void CopyKeyAndAddrFromMulticastGruop(MulticastNegotiateFrame *multicastNegotiateFrame);
int AddSessionToMulcastGroup(DFileSession *session);
int AddServerToMulcastClient(DFileSession *session);
void DestroyAllPacketBitmaps(MtpTransferTask *mtpTransferTask);
void McastRemoveTransferTask(MtpTransferTask *task);
void EncodeFileLargeDataFrame(MtpTransferTask *mtpTransferTask, FileLargeDataFrame *fileLargeDataFrame,
    MtpFileCtx *mtpFileCtx, uint16_t fileId, int readRet);
int32_t CheckReadValid(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx, int32_t readRet);
void InitMtpMpSendFileCtx(MtpFileCtx *mtpFileCtx, MtpTransferTask *mtpTransferTask);
int32_t ProssDpaErrorFilesData(MtpTransferTask *mtpTransferTask);
MtpSocket *AcceptMtpSocket(MtpSession *mtpSession, int sockId);
int32_t CheckInvalidFd(const MtpSession *session, const MtpFileCtx *curMtpFileCtx);
int32_t CheckTwoLinkWork(const MtpTransferTask *mtpTransferTask);
int32_t GetNextFileCtx(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtxArray,
    uint16_t fileId, MtpRecvFileCtx *ctx);
bool JudgeTransferHasDone(MtpTransferTask *mtpTransferTask);
void PrintMtpSockStat(MtpSession *mtpSession);
void PrintMtpErrorLog(MtpSession *mtpSession);
#ifndef ENABLE_IOURING
void SetStatusByAckFrame(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe);
#else
int32_t PrepareAndSendDataByUring(MtpTransferTask *mtpTransferTask, MtpFileCtx *mtpFileCtx,
    uint16_t workSockId, uint64_t wantRead);
void PostToClearAckList(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe,
    uint8_t sockId, uint8_t isError);
void SetStatusByAckFrameByUring(MtpTransferTask *mtpTransferTask, FileHostAckFrame *hostackframe);
int32_t ReadAndSendPacketByUring(MtpTransferTask *mtpTransferTask, int32_t sockId, FileDataPacket *packet);
int32_t MtpRetrySendByUring(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray);
void ClearNoEqualTransId(MtpSession *mtpSession, uint16_t transId, List *mtpPacketList);
int32_t MtpFastRetrySendInner(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray);
int32_t MtpFastRetrySend(MtpTransferTask *mtpTransferTask, int sockId, MtpFileCtx *mtpFileCtxArray);
#endif
#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_TRANSFER_H */
