/*
 * Copyright (c) 2026~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_MTP_DPA_H
#define NSTACKX_DFILE_MTP_DPA_H

#ifdef DFILE_ADAPT_MTP
#include <stdint.h>
#include <stdbool.h>
#include "nstackx_dfile_mtp_transfer.h"
#include "nstackx_dfile_mtp_file.h"
#include "nstackx_dfile_mtp_event.h"
#include "udx_dss_intf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPA_REAL_FILE_NAME_MAX_LEN 256
#define DPA_FILE_LIST_MAX_NUM 500
#define DFILE_MTP_DPA_SEND_CNT 2
#define DFILE_DPA_SPEED_LIMIT_PROPORTION (1 / 4)
#define DFILE_MTP_USB_SPEED_LIMIT_PROPORTION (3 / 4)

#define HMFS_IOCTL_MAGIC		0xf5

#define HMFS_IOC_CDFS_BEFORE_SEND  _IO(HMFS_IOCTL_MAGIC, 20) // 发端发文件前判断，文件是否可以下沉
#define HMFS_IOC_CDFS_AFTER_SEND  _IO(HMFS_IOCTL_MAGIC, 21) // 发端发完判断，判断文件是否在发送过程中有修改，如果有重传
#define HMFS_IOC_CDFS_AFTER_RECV  _IO(HMFS_IOCTL_MAGIC, 22) // 收端收完调用，不用管返回值，用于解锁文件，失败成功都需要调用

#define MAX_SCHEDULE_FILE_NUM_PER_ROUND 100
#define SCHEDULE_FILE_DIV_NUM 10
#define MAX_CUR_HAS_SCHEDULE_CNT 2 // add when dpa send filelist, sub when dpa notify send done

typedef struct {
    uint16_t scheduleFileNum;
    uint16_t recordFileNum;
    uint16_t recordFileId[NSTACKX_DFILE_MAX_FILE_NUM];
} DpaRecordCtx;

typedef struct {
    MtpTransferTask *curTransferTask;
    MtpRecvFileCtx *recvFileCtx;
    MtpFileCtxArr *fileCtxArr;
    // uint32_t hasSentFileNum; // how many files has sent by dpa and dfile
    uint32_t hasRecvFileNumByDpa;
    uint32_t hasScheduleCnt; // how many times call udx dpa send/recv
    DpaRecordCtx recordCtx;
} MtpDpaTransInfo;

typedef struct {
    Socket *socket;
    mtpEpollTask *sockTask;
    uint8_t sockId;
} DpaSocket;

typedef enum {
    DPA_TRANS_START,
    DPA_TRANS_SEND_SCHEDULE,
    DPA_TRANS_SEND_SCHEDULE_STOP,
    DPA_TRANS_SEND_EAGAIN,
    DPA_TRANS_SEND_SCHEDULE_FINISH, // 所有文件都分发完成, 等ack(有可能最后的文件是dfile侧发的，ack是先于置状态到的)
    DPA_TRANS_SEND_DONE,

    DPA_TRANS_RECV_DONE,
    DPA_TRANS_ERROR,
    DPA_TRANS_DESTROY,
} DpaTransState;

typedef struct {
    bool isFileCtxRetry;
    MtpFileCtx *lastFileCtx;
} DpaRetrySendCtx;

typedef struct {
    uint16_t fileNum;
    uint16_t fileId[MAX_SCHEDULE_FILE_NUM_PER_ROUND];
} DpaSuccFileIdRecord;

typedef struct {
    DFileTrans *dFileTrans;
    DpaSuccFileIdRecord record;
} DpaSuccFileIdCtx;

typedef struct MtpDpaCtx_ {
    pthread_t tid;
    EpollDesc epollFd;
    mtpEventNode *node;
    pthread_mutex_t lock;
    pthread_mutex_t bufferQueueLock; // 发端dpa线程和transfer线程(双径usb断开，走hml重传)对bufferqueue可能竞争
    mtpEpollTask *task;
    MtpSocket *mtpDpaCtlSocket;
    MtpSocket *mtpDpaCtlAcceptSocket;
    MtpDpaTransInfo transInfo;
    sem_t transSem;
    List unAckFileList;
    List unSentFileList;
    List unRecvFileList;
    List retranFileList;
    uint32_t unSentFileNum;
    DpaSocket dpaSock;
    DpaSocket dpaAcceptSock;
    bool dpaAcceptFlag;
    bool hasConn;
    uint16_t dpaPort;
    DpaTransState state;
    bool isNeedAddToEpoll; // client without local dpa, need add tcp socket to send thread epoll
    bool needWakeUp;
    bool dpaSendDone; // use in transfer thread
    bool isDpaError;
    bool hasNotifyErr;
    int32_t errCode; // only use in transfer thread
    uint8_t *frameBuff;
    sem_t transDoneSem;
    DpaRetrySendCtx retryCtx;
    DpaSuccFileIdRecord fileIdrecord;
} MtpDpaCtx;

typedef struct {
    int msgType;
    int transId;
    uint64_t sendBytes;
    uint64_t totalBytes;
    int32_t errorCode;
} DpaToDfileMsg;

typedef struct {
    MtpSession *mtpSession;
    uint16_t fileId;
} UpdateRecvFileListCtx;

void ResetLocalMtpWitDpaCtx(void);
int32_t CreateMtpDpaThread(MtpSession *mtpSession);
void StopMtpDpaThread(MtpSession *mtpSession);
void ClearMtpDpaThreadResource(MtpSession *mtpSession, bool isIniting);
int AddDpaSocketToEpoll(EpollDesc epollFd, DpaSocket *sock, mtpEpollTaskType type, __poll_t events);
void NotifyDpaThreadUpdateRecvFileList(void *arg);
#ifdef __cplusplus
}
#endif
#endif  /* DFILE_ADAPT_MTP */
#endif  /* #ifndef NSTACKX_DFILE_MTP_DPA_H */
