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

#ifndef NSTACKX_DFILE_MTP_UTIL_H
#define NSTACKX_DFILE_MTP_UTIL_H

#ifdef DFILE_ADAPT_MTP
#include <stdint.h>
#include <stdbool.h>
#include <linux/tls.h>
#include <signal.h>
#include "nstackx_util.h"
#include "nstackx_dfile.h"
#include "nstackx_socket.h"
#include "nstackx_mintp.h"
#include "nstackx_event.h"
#include "nstackx_dfile_mtp_event.h"
#include "nstackx_file_manager.h"
#include "nstackx_dfile_log.h"
#ifdef ENABLE_IOURING
#include <liburing.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define DEFAULT_WAIT_TIME_MS               1000
// all ram can use 64MB
#define BUFFER_POOL_SIZE      128
#define BUFFER_SIZE          262144
#define READ_PIPE_NULL_PRINT_MAX 120
#define OPENFD_PRINT_MAX 50
#define OPENFD_INTERVAL 10
#define QUEUE_MAX_MASK (BUFFER_POOL_SIZE - 1)
#define MTP_MAX_PIPE_SIZE (4096 * 256)
#define IO_URING_THREAD_NUM 4
#define USE_IO_URING_MAX_FILESIZE 8388608

// 200KB
#define NO_USE_IO_URING_FILESIZE 204800

typedef struct MtpSession_ MtpSession;
typedef struct MtpSendTask_ MtpTransferTask;
typedef struct {
    uint8_t* data;
    int32_t size;
    int32_t bufferId;
    bool isDpaSocketData;
    uint16_t fileId;
    uint32_t blockSequence;
    uint32_t dataLen;
} Buffer;

typedef struct {
    Buffer queue[BUFFER_POOL_SIZE];
    uint8_t workQueue[BUFFER_POOL_SIZE];
    uint8_t readyQueue[BUFFER_POOL_SIZE];
    int32_t readyIndex;
    int32_t capacity;
    atomic_t_int front; // 默认就是 seq_cst 语义
    atomic_t_int rear;  // 默认就是 seq_cst 语义
    atomic_t_int cnt; // in use cnt
} LockFreeQueue;

typedef struct {
    PipeDesc pipeFd[PIPE_FD_NUM];
    mtpEpollTask *task;
    uint8_t isAddedInEpoll;
    atomic_t inPipeCnt;
} MtpMpDataPipe;

typedef struct MtpSocket_ {
    SocketProtocol protocol;
    uint8_t isServer;
    SocketDesc sockfd;
    struct sockaddr_mtp dstAddr;
    struct sockaddr_mtp srcAddr;
    mtpEpollTask *sockTask;
} MtpSocket;

typedef enum {
    MTP_SESSION_TYPE_CLIENT = 1,
    MTP_SESSION_TYPE_SERVER,
} MtpSessionType;

typedef enum {
    MTP_RECEIVER_STATUS_HEADER = 0,
    MTP_RECEIVER_STATUS_FILE,
    MTP_RECEIVER_STATUS_HEADER_NEXT,
    MTP_RECEIVER_STATUS_FAILED,
} MtpReceiverStatus;

typedef enum {
    FILE_PACKET = 0,
    DIRECT_SEND_PACKET,
} OnlySendPacketType;

typedef struct {
    int32_t filefd;
    uint64_t offset;
    uint32_t dataLen;
    uint32_t fileId;
    uint32_t blockSequence;
} OnlySendListFilePacket;

typedef struct MtpOnlySendListPacket {
    List list;
    OnlySendPacketType packetType;
    uint16_t transId;
    uint8_t *packet;
    uint32_t packetLen;
    OnlySendListFilePacket filePacket;
} MtpOnlySendListPacket;

typedef enum {
    EPOLL_OUT_NONE_SOCKET,
    EPOLL_OUT_DPA_SOCKET,
    EPOLL_OUT_DFILE_SOCKET,
} EpollOutType;

typedef struct MtpOnlySendThreadInfo {
    pthread_t tid;
    EpollDesc epollFd;
    mtpEventNode *node;
    int32_t epollTimeOut;
    uint8_t isValid;
    uint8_t canPostData;
    uint8_t isResourceVaild;
    Buffer *buffer;
    EpollOutType epollOutType;
    uint8_t isBufferRetry;
    uint32_t hasSent;
    uint8_t sendDoneBufferId;
} MtpOnlySendThreadInfo;

typedef struct MtpOnlySendThreadCtx {
    MtpSession *mtpSession;
    uint8_t sockId;
} MtpOnlySendThreadCtx;

typedef struct MtpOnlyRecvThreadInfo {
    pthread_t tid;
    EpollDesc epollFd;
    mtpEventNode *node;
    atomic_t isValid; // has init
    atomic_t canRecvData; // recv thread whether has recv buffer
    atomic_t isResourceVaild; // check resource is valid
    Buffer buffer;
    Buffer *recvBuf;
    bool retryRecv;
    uint32_t hasRecv;
} MtpOnlyRecvThreadInfo;

typedef struct MtpBreakQueueNode {
    List list;
    uint64_t breakPointSize;   // 记录跳过文件的断点位置
    uint16_t breakFileId;      // 记录跳过文件的Id
    uint16_t breakTransId;     // 记录跳过文件所属传输任务的Id
    int32_t breakErrorType;   // 记录跳过文件错误类型
} MtpBreakQueueNode;

typedef struct MtpOnlyRecvThreadCtx {
    MtpSession *mtpSession;
    uint8_t sockId;
} MtpOnlyRecvThreadCtx;

#ifdef ENABLE_IOURING
typedef struct LibUring {
    struct io_uring ring;
    atomic_t noConsumeEntries;
    uint32_t maxEntries;
    int32_t eventfd;
    mtpEpollTask *task;
    uint8_t isAddedInEpoll;
} LibUring;
#endif

typedef struct MtpDpaCtx_ MtpDpaCtx;
typedef struct MtpFileCtx_ MtpFileCtx;
typedef struct MtpRecvFileCtx_ MtpRecvFileCtx;

typedef struct {
    List list;
    uint16_t fileId;
    uint32_t blockSequence;
    uint32_t dataLen;
    uint16_t transId;
} FileDataPacket;

typedef struct MtpSession_ {
    volatile uint8_t closeFlag;
    uint8_t isSupportMtp;
    uint8_t useMtpFlag;
    MtpSessionType sessionType;
    DFileSession *dFileSession;
    uint8_t *mtpBuffer;
    uint32_t maxFrameSize;
    MtpSocket *volatile mtpSocket[NSTACKX_MULTI_PATH_NUM];
    MtpSocket *volatile mtpAcceptSocket[NSTACKX_MULTI_PATH_NUM];
    uint8_t acceptFlag[NSTACKX_MULTI_PATH_NUM];
    uint8_t socketCanSendData[NSTACKX_MULTI_PATH_NUM];
    struct tls12_crypto_info_aes_gcm_128 tlsKey[NSTACKX_MULTI_PATH_NUM];
    pthread_t mtpTransferTid;
    pthread_t mtpFileTid;
    PipeDesc mtpPipe[PIPE_FD_NUM];
    /* mtp transfer task queue */
    List mtpTransferTaskQueue;
    pthread_mutex_t mtpTransferTaskQueueLock;
    uint64_t mtpTransferTaskQueueSize;
    sem_t mtpTransferTaskQueueWait;
    /* mtp file task queue */
    List mtpFileTaskQueue;
    pthread_mutex_t mtpFileTaskQueueLock;
    uint64_t mtpFileTaskQueueSize;
    sem_t mtpFileTaskQueueWait;
    volatile MtpReceiverStatus receiverStatus;
    sem_t mtpReceiverWait;
    FileManager *fileManager;
    PipeDesc mtpFileFdPipe[PIPE_FD_NUM];
    sem_t mtpFileThreadExitWait;
    uint32_t mtpFileId;
    List mtpBreakQueue;

    EpollDesc epollFd;         // Epoll实例
    int32_t epollTimeOut;
    mtpEventNode *node;
    uint32_t activePathFlags;  // 记录成功注册到epoll的路径
    volatile uint32_t needToClearFlags;
    uint32_t handleSockFailFlags;
    size_t msgSize;
    uint8_t nextSockId;
    uint8_t unorderTransSupport :   1,
            unorderTransBackoff :   1,
            useFileBufManager   :   1;
    MtpOnlySendThreadInfo onlySendInfo[NSTACKX_MULTI_PATH_NUM];
    MtpOnlySendThreadCtx onlySendThreadCtx[NSTACKX_MULTI_PATH_NUM];
    MtpOnlyRecvThreadInfo onlyRecvInfo[NSTACKX_MULTI_PATH_NUM];
    MtpOnlyRecvThreadCtx onlyRecvThreadCtx[NSTACKX_MULTI_PATH_NUM];
    int bufferPoolSize;
    int bufferSize;
    LockFreeQueue freeQueueBuffers[NSTACKX_MULTI_PATH_NUM];
    MtpMpDataPipe dataPipe[NSTACKX_MULTI_PATH_NUM];
    DFileUSBType usbType;
    bool isRemoveInHeaderLoop;
    pthread_mutex_t transferThreadWorkingLock;
    uint8_t isTransferThreadWorking;
    uint32_t isUseDpa; // 协商结果，这个只是能力，还需要判断是否建立了wifi链路，初始化了dpa相关资源
    bool localUseDpa; // local能力
    bool isDpaEnable; // 存在wifi链路，dpa线程初始化完成标志
    MtpDpaCtx *dpaCtx;
    List mtpSendInfoList[NSTACKX_MULTI_PATH_NUM];
    FileDataPacket SendInfoLastPacket[NSTACKX_MULTI_PATH_NUM];
    int32_t transferDoneTransId;
    uint8_t needToSwapList[NSTACKX_MULTI_PATH_NUM];
// 0 for get sendinfolist in sendthread, 1 for fastretry in transferthread
    List swapMtpSendInfoList[NSTACKX_MULTI_PATH_NUM];
    pthread_mutex_t swapMtpSendInfoListLock;
#ifdef ENABLE_IOURING
    LibUring libUring[NSTACKX_MULTI_PATH_NUM];
#endif
    MtpTransferTask *mtpTransferTask;
    uint16_t transIdSendDone;
    uint8_t USBSockId;
    uint64_t mtpMpBytesTransferred[NSTACKX_MULTI_PATH_NUM];
    bool canPrintLog[NSTACKX_MULTI_PATH_NUM];
    int32_t cpuStartIdx;
    atomic_t posingWakeUpTransfer;
    uint32_t sendLimit[NSTACKX_MULTI_PATH_NUM];
    bool sendLimitBlock[NSTACKX_MULTI_PATH_NUM];
    struct timespec lastSendLimitTime[NSTACKX_MULTI_PATH_NUM];
    uint32_t sendLimitBlockTime[NSTACKX_MULTI_PATH_NUM];
    uint32_t writeLimit[NSTACKX_MULTI_PATH_NUM];
    bool writeLimitBlock[NSTACKX_MULTI_PATH_NUM];
    struct timespec lastWriteLimitTime[NSTACKX_MULTI_PATH_NUM];
    uint32_t writeLimitBlockTime[NSTACKX_MULTI_PATH_NUM];
} MtpSession;

typedef struct {
    MtpSession *mtpSession;
    uint8_t sockId;
    uint16_t fileId;
    uint32_t seq;
    uint16_t transId;
    uint8_t isError;
} ClearSendInfoListCtx;

typedef struct {
    MtpSession *mtpSession;
    int32_t transId;
} MtpMpTransferdoneCtx;

#define DEFAULT_MTP_WAIT_TIME_MS 1000
#define NSTACKX_MTP_SOCKET_BUFFER_SIZE (8 * 1024 * 1024)

/* for function */
void CloseMtpSocket(MtpSocket *MtpSocket);
void MtpThreadSetSigusr2(void);
void SetMtpKeepAlive(SocketDesc fd);
uint64_t GetCpuCount(void);
int32_t SetMtpSocketMsgSize(SocketDesc fd);
int32_t CreateMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId);
void StopMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId);
void ClearMtpOnlySendThreadResource(MtpSession *mtpSession, uint8_t sockId);
void DestroyMtpOnlySendThread(MtpSession *mtpSession, uint8_t sockId);
void *DFileMtpOnlySenderHandle(void *arg);
void PostPacketToSender(void *arg);
int32_t AddSocketToSendThread(MtpSession *mtpSession, uint8_t sockId);
void PostWakeUpTransferThead(void *arg);
void SendPostErrorToTransferThead(void *arg);
void PostErrorToSendThead(void *arg);
/* Buffer Pool */
int32_t BufferInit(Buffer *buf, int32_t bufferSize, int32_t id);
void BufferDestroy(Buffer *buf);
/* LockFree Queue */
int32_t LfQueueInit(LockFreeQueue *queue, int32_t capacity, int32_t bufferSize);
void LfQueueDestroy(LockFreeQueue *queue);
void LfQueueGetRear(LockFreeQueue *queue, Buffer **buf);
void LfQueueGetFront(LockFreeQueue *queue, Buffer **buf);
void LfQueueUpdateRear(LockFreeQueue *queue);
void LfQueueUpdateFront(LockFreeQueue *queue, uint8_t id);
int32_t CheckSocketEventError(uint32_t eventFlags, uint8_t sockId);
int32_t LfQueueGetCnt(LockFreeQueue *queue);
int32_t MtpMpInitDataPipe(MtpSession *mtpSession);
int32_t MtpMpReadDataPipe(MtpSession *mtpSession, uint8_t sockId, Buffer **buffer);
int32_t MtpMpWriteDataPipe(MtpSession *mtpSession, uint8_t sockId, uint8_t idx);
void MtpMpDestroyDataPipe(MtpSession *mtpSession, uint8_t sockId);
void MtpMpCloseDataPipe(MtpSession *mtpSession, uint8_t sockId);
void ClearMtpDataPipe(MtpSession *mtpSession, uint8_t sockId);
bool IsMultipathRunning(const MtpSession *mtpSession);
int32_t RecordSendInfo(MtpSession *mtpSession,
    uint16_t sockId, uint16_t fileId, uint32_t seq, int dataLen, uint16_t transId);
void ClearMtpMpAckList(MtpSession *mtpSession, int sockId, uint16_t maxFileId,
    uint32_t maxBlockSequence, uint8_t isError, uint16_t transId);
void ClearMtpSendInfoList(List *mtpPacketList);
void LfQueueReset(LockFreeQueue *queue);
bool MatchFileSuffixStrict(const char *filepath, const char *suffix);
int32_t ProcessPacketList(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags);
void RmOutEvtAndAddDataEvt(MtpSession *mtpSession, uint8_t sockId);
void AddOutEvtAndRmDataEvt(MtpSession *mtpSession, uint8_t sockId, EpollOutType type);
void RmOutEvtAndDataEvt(MtpSession *mtpSession, uint8_t sockId);
#ifdef ENABLE_IOURING
void ClearSendInfoByAckFrame(void *arg);
int32_t LibUringInit(MtpSession *mtpSession, int32_t capacity, uint8_t sockId);
int32_t MtpMpReadSQE(MtpSession *mtpSession, int32_t fileFd, uint64_t offset,
    uint8_t sockId, uint64_t readLen, Buffer *buffer);
int32_t MtpMpWriteSQE(MtpSession *mtpSession, int32_t fileFd, uint64_t offset,
    uint64_t writeLen, uint8_t sockId, Buffer *buffer);
int32_t MtpMpConsumeAllCQE(MtpSession *mtpSession, uint8_t sockId);
int32_t MtpMpWaitConsumeAllCQE(MtpSession *mtpSession, uint8_t sockId);
void LibUringDestroy(MtpSession *mtpSession, uint8_t sockId);
int32_t MtpMpGetCQE(MtpSession *mtpSession, uint8_t sockId, Buffer **buffer);
int32_t MtpMpFillReadyQueueByCQE(MtpSession *mtpSession, uint8_t sockId);
int32_t MoveReadyQueueToSendInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId);
int32_t MoveReadyQueueToSendInfoListByTailBlock(MtpSession *mtpSession, uint8_t sockId, uint16_t transId);
void SwapSendInfoListToSwapInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId);
void ClearSendInfoByTailBlock(void *arg);
void SwapInfoListChange(MtpSession *mtpSession);
void SetSendStatusByTailBlock(void *arg);
int32_t AddUringToEpoll(MtpSession *mtpSession, uint8_t sockId);
int32_t ProcessPacketListByUring(MtpSession *mtpSession, uint8_t sockId, uint32_t eventFlags, int32_t taskType);
void ModIoUringEvt(MtpSession *mtpSession, uint8_t sockId, __poll_t events);
int32_t AddUringToSendEpoll(MtpSession *mtpSession, uint8_t sockId, EpollDesc epollFd);
int32_t FillReadyQueueByError(MtpSession *mtpSession, uint8_t sockId);
int32_t MoveReadyQueueToSendInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId);
void PostToClearSendInfoByTailBlock(MtpTransferTask *mtpTransferTask, uint8_t sockId);
int32_t ClearQueueByClose(MtpSession *mtpSession, uint8_t sockId);
int32_t ClearQueueByRecvDone(MtpSession *mtpSession, uint8_t sockId);
int32_t MoveDataPipeToSendInfoList(MtpSession *mtpSession, uint8_t sockId, uint16_t transId);
#endif
#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_UTIL_H */
