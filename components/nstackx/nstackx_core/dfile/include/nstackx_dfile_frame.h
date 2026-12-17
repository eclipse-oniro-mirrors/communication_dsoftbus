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

#ifndef NSTACKX_DFILE_FRAME_H
#define NSTACKX_DFILE_FRAME_H

#include <stdint.h>
#include <time.h>
#include "nstackx_list.h"
#include "nstackx_file_list.h"
#include "nstackx_congestion.h"
#include "nstackx_dfile_dfx_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

/* RST_CODE */
#define NSTACKX_DFILE_NO_ERROR                200
#define NSTACKX_DFILE_WITHOUT_SETTING_ERROR   201
#define NSTACKX_DFILE_FILE_WRITE_ERROR        202
#define NSTACKX_DFILE_FILE_READ_ERROR         203
#define NSTACKX_DFILE_NO_ENOUGH_STORAGE_ERROR 204
#define NSTACKX_DFILE_INTERNAL_ERROR          209
#define NSTACKX_DFILE_CANCEL_ERROR            210

#define NSTACKX_DFILE_HEADER_FRAME_USER_DATA_FLAG 0x1
#define NSTACKX_DFILE_HEADER_FRAME_PATH_TYPE_FLAG 0x2
#define NSTACKX_DFILE_HEADER_FRAME_NO_SYNC_FLAG 0x4
#define NSTACKX_DFILE_HEADER_FRAME_VTRANS_FLAG 0x8
#define NSTACKX_DFILE_HEADER_FRAME_ESCAPE_FLAG 0x10

#define NSTACKX_DFILE_DATA_FRAME_START_FLAG 0x0
#define NSTACKX_DFILE_DATA_FRAME_CONTINUE_FLAG 0x1
#define NSTACKX_DFILE_DATA_FRAME_END_FLAG 0x3
#define NSTACKX_DFILE_DATA_FRAME_RETRAN_FLAG 0x4

#define NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG 0x1

#define NSTACKX_RESERVED_FILE_ID 0
#define NSTACKX_FIRST_FILE_ID 1

#define NSTACKX_MAX_FILE_SIZE               (0x7FFFFFFFFF) /* Max file size 512GB */
#define NSTACKX_MIN_MTU_SIZE                64

#define DFILE_CHECKSUM_SHIFT_1 1
#define DFILE_CHECKSUM_SHIFT_4 4
#define DFILE_CHECKSUM_SHIFT_5 5
#define DFILE_CHECKSUM_SHIFT_7 7
#define DFILE_CHECKSUM_SHIFT_8 8
#define DFILE_CHECKSUM_VECTOR  0xcbf29ce4U
#define DFILE_CHECKSUM_LENGTH  4

typedef enum {
    NSTACKX_DFILE_FILE_HEADER_FRAME = 1,
    NSTACKX_DFILE_FILE_HEADER_CONFIRM_FRAME,
    NSTACKX_DFILE_FILE_TRANSFER_REQ_FRAME,
    NSTACKX_DFILE_FILE_DATA_FRAME,
    NSTACKX_DFILE_FILE_DATA_ACK_FRAME,
    NSTACKX_DFILE_FILE_TRANSFER_DONE_FRAME,
    NSTACKX_DFILE_FILE_TRANSFER_DONE_ACK_FRAME,
    NSTACKX_DFILE_SETTING_FRAME,
    NSTACKX_DFILE_RST_FRAME,
    NSTACKX_DFILE_FLOW_CONTROL_FRAME,
    NSTACKX_DFILE_CONGESTION_CONTROL_FRAME,
    NSTACKX_DFILE_PEER_DOWN_FRAME,
    NSTACKX_DFILE_FILE_BACK_PRESSURE_FRAME,
    NSTACKX_DFILE_FILEID_SUCC_FRAME,
    NSTACKX_DFILE_FILE_HEADER_FRAME_V2,
	NSTACKX_DFILE_FILE_LARGE_DATA_FRAME,
    NSTACKX_DFILE_SESSION_OPT_FRAME,
    NSTACKX_DFILE_SESSION_MP_REQUEST,
    NSTACKX_DFILE_SESSION_MP_RESPONSE,
    NSTACKX_DFILE_ACK_AND_SOCKERR,
    // multicast
    NSTACKX_DFILE_MULTICAST_NEGOTIATE_FRAME,
    NSTACKX_DFILE_MULTICAST_NEGOTIATE_ACK_FRAME,
    NSTACKX_DFILE_FILE_TRANSFER_DONE_NOTIFY,
    NSTACKX_DFILE_ALL_FILE_TRANSFER_DONE_NOTIFY,
    NSTACKX_DFILE_RETRANSFER_ACK_FRAME,
    NSTACKX_DFILE_FILE_PACKET_BITMAP_FRAME,
    NSTACKX_DFILE_FILE_RTX_FILE_DATA_FRAME,
    // dpa
    NSTACKX_DFILE_MTP_DPA_FILE_LIST,
    NSTACKX_DFILE_MTP_DPA_ACK_FRAME,
    NSTACKX_DFILE_TYPE_MAX
} DFileFrameType;

typedef enum {
    DFILE_RST_FRAME_TYPE_NOTIFY,
    DFILE_RST_FRAME_TYPE_ACK
} DFileRstFrameType;

#pragma pack(push, 1)
typedef struct {
    uint8_t type;
    uint8_t flag;
    uint16_t sessionId;
    uint16_t transId;
    uint16_t length;
} DFileFrameHeader;

#define NSTACKX_TCP_MAX_FRAME_SIZE          ((1 << (8 * sizeof(((DFileFrameHeader){0}).length))) - 1)
#define NSTACKX_UDP_MAX_FRAME_SIZE          14720
#define NSTACKX_UDP_MAX_FRAME_SIZE_V6       14520
#define NSTACKX_UDP_MAX_SEGMENT  (NSTACKX_UDP_MAX_FRAME_SIZE / NSTACKX_DEFAULT_FRAME_SIZE)
#define NSTACKX_UDP_MAX_SEGMENT_V6  (NSTACKX_UDP_MAX_FRAME_SIZE_V6 / NSTACKX_DEFAULT_FRAME_SIZE_V6)
#define NSTACKX_DEFAULT_FRAME_SIZE          1472
#define NSTACKX_DEFAULT_FRAME_SIZE_V6       1452
#define NSTACKX_SIZE_TRIPLE  3

#define DFILE_FRAME_HEADER_LEN sizeof(DFileFrameHeader)
#define DFILE_CTRL_FRAME_TS_LEN sizeof(uint64_t)
#define DFILE_CTRL_FRAME_EXT_LEN (DFILE_FRAME_HEADER_LEN + DFILE_CTRL_FRAME_TS_LEN)

#ifndef ETH_ALEN
#define ETH_ALEN 6
#endif
 
#ifndef AES_256_KEY_LENGTH
#define AES_256_KEY_LENGTH 32
#endif

typedef struct {
    uint16_t sockId;
    uint16_t fileId;
    uint32_t blockSequence;
    uint32_t datalen;
    uint8_t isError;
} AckAndSockerr;

typedef struct {
    DFileFrameHeader header;
    uint16_t ackNumber;
    AckAndSockerr ackAndSockerr[0];
} FileAckFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t ackNumber;
    AckAndSockerr ackAndSockerr[NSTACKX_MULTI_PATH_NUM];
} FileHostAckFrame;

typedef struct {
    uint16_t fileId;
    uint64_t fileSize;
    uint16_t fileNameLength;
    uint8_t fileName[0];
} FileInfoUnit;

typedef struct {
    uint16_t fileId;
    uint8_t specState;
    uint64_t fileSize;
    uint16_t fileNameLength;
    uint8_t fileName[0];
} FileInfoUnitV2;

typedef struct {
    uint16_t fileId;
    uint64_t fileSize;
    uint16_t fileNameLength;
    uint64_t startOffset;
    uint8_t fileName[0];
} FileInfoUnitMp;

typedef struct {
    uint16_t pathType;
    uint8_t userData[0];
} UserDataUnit;

typedef struct {
    DFileFrameHeader header;
    uint16_t nodeNumber;
    uint8_t fileInfoUnit[0];
} FileHeaderFrame, FileHeaderFrameV2;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileNum;
    uint16_t fileIdList[0];
} MtpDpaFileListFrame;

typedef enum {
    MTP_DPA_FILE_ACK,
    MTP_DPA_FILE_ERROR,
    MTP_DPA_FATAL_ERROR,
} MtpDpaAckFrameType;

typedef struct {
    DFileFrameHeader header;
    uint8_t type;
    uint16_t fileId;
} MtpDpaFileAckFrame;

typedef struct {
    uint16_t vtransRealTransId;
    uint16_t vtransTotalNum;
    uint16_t vtransRealFileId;
    uint16_t vtransTotalFileNum;
    uint64_t vtransTotalFileSize;
    uint16_t nodeNumber;
} FileHeaderInfoMp;

typedef struct {
    DFileFrameHeader header;
    FileHeaderInfoMp info;
    uint8_t fileInfoUnit[0];
} FileHeaderFrameMp;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId[0];
} FileHeaderConfirmFrame, FileIdSuccFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId[0];
} FileTransferReqFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId;
    uint32_t blockSequence;
    uint8_t blockPayload[0];
} FileDataFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId;
    uint32_t blockSequence;
    uint64_t payloadLen;
    uint8_t blockPayload[0];
} FileLargeDataFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId;
    uint16_t packetIndex;
    uint32_t fileBlockSequence; // 文件粒度
    uint64_t globalBlockIndex; // 0-256
    uint16_t payloadLen;
    uint8_t blockPayload[0];
} McastFileDataFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId;
    uint32_t globalBlockIndex;
    uint16_t packetIndex;
    uint32_t fileBlockSequence;
    uint16_t payloadLen;
    uint8_t packetPayload[0];
} RtxFileLargeDataFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t notifyType;
    uint32_t StartGlobalBlockIndex;
    uint32_t EndGlobalBlockIndex;
    uint32_t payloadLen;
    uint8_t bitmaplenPayload[0];
} FileTransferNotifyDoneFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId;
    uint32_t blockSequence;
    uint32_t linkSequence;
    uint8_t socketIndex;
    uint8_t blockPayload[0];
} FileDataFrameZS;

typedef struct {
    uint16_t fileId;
    uint32_t blockSequence;
} DataRetryUnit;

typedef struct {
    uint32_t start;
    uint32_t count;
} DataRetryUnitZS;

typedef struct {
    uint16_t recvFrameRate;
    uint32_t curRetryCount;
} DataRetryFeedback;

typedef struct {
    uint16_t recvFrameRate;
    uint32_t curRetryCount;
    uint32_t maxSequence;
    uint8_t socketIndex;
} DataRetryFeedbackZS;

typedef struct {
    uint8_t recvListOverIo;
    uint8_t recvBufThreshold; /* for reserved */
    uint32_t stopSendPeriod;
} DataBackPressure;

typedef struct {
    DFileFrameHeader header;
    DataRetryFeedback feedback;
    DataRetryUnit retryUnit[0];
} FileDataAckFrame;

typedef struct {
    DFileFrameHeader header;
    DataRetryFeedbackZS feedback;
    DataRetryUnitZS linkSequence[0];
} FileDataAckFrameZS;

typedef struct {
    uint16_t recvFrameRate;
    uint32_t curRetryCount;
    uint32_t rmemBufferLevel;
    uint16_t writeBufferLevel;
} DataRetryFeedbackV2;

typedef struct {
    DFileFrameHeader header;
    DataRetryFeedbackV2 feedback;
    DataRetryUnit retryUnit[0];
} FileDataAckFrameV2;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId[0];
} FileTransferDoneFrame;

typedef struct {
    DFileFrameHeader header;
} FileRetransferAckFrame;

typedef struct {
    uint16_t fileId;
    uint32_t blockSequence;
    uint32_t packetBitmapLen;
    uint8_t lossBitmap[0];
} PacketLostDetail;

typedef struct {
    DFileFrameHeader header;
    uint32_t StartGlobalBlockIndex; //
    uint32_t EndGlobalBlockIndex;
    uint32_t payloadLen; // detail总长度
    uint32_t mcastValidByteRound;
    uint8_t detail[0];
} FileReTransferPacketFrame;

typedef struct {
    DFileFrameHeader header;
    uint32_t maxSequence[2];
    uint16_t fileId[0];
} FileTransferDoneFrameZS;

typedef struct {
    DFileFrameHeader header;
    uint16_t fileId[0];
} FileTransferDoneAckFrame;

typedef struct {
    DFileFrameHeader header;
    uint16_t mtu;
    uint16_t connType;
    uint32_t dFileVersion;
    uint32_t abmCapability; /* keep the same format of SettingFrame with Hicomm branch */
    uint32_t capability;
    uint32_t dataFrameSize;
    uint32_t capsCheck;
    char productVersion[VERSION_STR_LEN]; /* DFX */
    uint8_t isSupport160M;
    uint8_t isSupportMtp;
    uint8_t mtpPort;
    uint8_t headerEnc;
    uint32_t mtpCapability;
    uint32_t cipherCapability;
    uint16_t dpaPort;
    uint8_t hasDpa;
} SettingFrame;

typedef struct {
    DFileFrameHeader header;
    uint8_t multicastKeyLen;
    uint8_t multicastKey[AES_256_KEY_LENGTH];
    uint8_t multicastMac[ETH_ALEN];
    uint8_t multicastPort;
    uint8_t multicastId;
} MulticastNegotiateFrame;
 
typedef struct {
    DFileFrameHeader header;
    uint16_t peerTransId;
    uint8_t multicastCreateSuccess;
} MulticastNegotiateAck;

typedef struct {
    DFileFrameHeader header;
    uint64_t totalSend;
    int32_t errorType;
    uint16_t fileId;
    uint8_t type;
} RstFrame;

typedef struct {
    uint16_t transId;
    uint64_t totalSend;
    int32_t errorType;
    uint16_t fileId;
    uint8_t type;
} RstFramePara;

typedef struct {
    DFileFrameHeader header;
    uint8_t socketIndex;
} PeerDownFrame;

typedef struct {
    DFileFrameHeader header;
    DataBackPressure backPressure;
} BackPressureFrame;

typedef struct {
    DFileFrameHeader header;
    WifiStationInfo wifiStationInfo;
    RamInfo ramInfo;
} CongestionControlFrame;
#pragma pack(pop)

typedef struct {
    uint32_t flowCtrlType;
    uint32_t kernelRecvQueueDropPacket;
    uint32_t kernelRecvQueueRate;
    uint32_t appProcessQueueRatio;
    uint32_t appProcessQueueRate;
    uint32_t sysTemperature;
} FlowCtrlInfo;

#pragma pack(push, 1)
typedef struct {
    DFileFrameHeader header;
    FlowCtrlInfo flowCtrlInfo;
} FlowCtrlFrame;

typedef struct {
    DFileFrameHeader header;
    uint8_t payload[0];
} DFileFrame;
#pragma pack(pop)

typedef struct {
    List list;
    uint8_t isRetrySend;
    struct timespec startTs;
    DataRetryUnit retryUnit;
} RetryNode;

typedef struct {
    List list;
    uint16_t fileId;
    struct timespec startTs;
    uint16_t sendTimes;
} ResetNode;

typedef struct {
    uint16_t fileId;
    uint16_t transId;
    uint32_t blockSequence;
    uint32_t linkSequence;
    union {
        uint8_t socketIndex;
        uint32_t dummy;
    };
} LinkRetryUnit;

typedef struct {
    List list;
    uint8_t isRetrySend;
    struct timespec startTs;
    LinkRetryUnit retryUnit;
} RetryNodeZS;

typedef struct {
    DFileFrameHeader header;
    uint16_t type;
    uint8_t data[0];
} SessionOptFrame;

static inline void SetDfileFrameTransID(DFileFrame *dFileFrame, uint16_t value)
{
    (dFileFrame)->header.transId = htons(value);
    return;
}

static inline void SetDfileFrameUserDataFlag(DFileFrameHeader *header)
{
    header->flag |= NSTACKX_DFILE_HEADER_FRAME_USER_DATA_FLAG;
    return;
}

static inline void SetDfileFramePathTypeFlag(DFileFrameHeader *header)
{
    header->flag |= NSTACKX_DFILE_HEADER_FRAME_PATH_TYPE_FLAG;
    return;
}

static inline void SetDfileFrameNoSyncFlag(DFileFrameHeader *header)
{
    header->flag |= NSTACKX_DFILE_HEADER_FRAME_NO_SYNC_FLAG;
}

static inline void SetDfileFrameVtransFlag(DFileFrameHeader *header)
{
    header->flag |= NSTACKX_DFILE_HEADER_FRAME_VTRANS_FLAG;
}

static inline void SetDfileFrameEscapeFlag(DFileFrameHeader *header)
{
    header->flag |= NSTACKX_DFILE_HEADER_FRAME_ESCAPE_FLAG;
}

static inline void EncodeEscapeSocketIndex(FileDataFrameZS *frame, uint8_t socketIndex)
{
    frame->socketIndex = socketIndex;
}

static inline bool CheckDfileFrameEscapeFlag(const DFileFrameHeader *header)
{
    return (header->flag & NSTACKX_DFILE_HEADER_FRAME_ESCAPE_FLAG) != 0;
}

static inline uint8_t CheckDfileFrameEndFlag(const FileDataFrame *fileDataFrame)
{
    return (((fileDataFrame)->header.flag & NSTACKX_DFILE_DATA_FRAME_END_FLAG) == NSTACKX_DFILE_DATA_FRAME_END_FLAG);
}

static inline uint8_t CheckDfileAckRetranFileFlag(const FileDataAckFrame *ackFrame)
{
    return (((ackFrame)->header.flag & NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG) == NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG);
}

static inline uint8_t CheckDfileAckRetranFileFlagV2(const FileDataAckFrameV2 *ackFrame)
{
    return (((ackFrame)->header.flag & NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG) == NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG);
}

static inline void ClearDfileAckRetransFileFlag(DFileFrame *f)
{
    f->header.flag &= ~NSTACKX_DFILE_ACK_RETRAN_FILE_FLAG;
}

static inline uint8_t IsDfileBlockDataFrame(const FileDataFrame *frame)
{
    return (frame->header.type == NSTACKX_DFILE_FILE_DATA_FRAME);
}

static inline uint16_t GetHeaderEncLen(void)
{
    FileDataFrame frame;
    return sizeof(frame.fileId) + sizeof(frame.blockSequence) + sizeof(frame.header.transId);
}

struct PeerInfo;

void DFilePrintControlFrame(const DFileFrame *dFileFrame, uint8_t isSend);
void EncodeFileHeaderFrame(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length, size_t *frameLength);
void EncodeFileHeaderFrameV2(FileList *fileList, int32_t *fileId, uint8_t *buffer, size_t length, size_t *frameLength);
void EncodeFileHeaderConfirmFrame(FileList *fileList, uint16_t *fileId, uint8_t *buffer, size_t length,
                                  size_t *frameLength);
int32_t EncodeRetryFileDataFrame(FileList *fileList, const RetryNode *retryNode, uint8_t *buffer, size_t length,
                                 size_t *frameLength);
void EncodeFileDataAckFrame(uint8_t *buffer, size_t length, uint8_t flag, uint32_t remoteDFileVersion);
void EncodeFileTransferDoneFrame(uint8_t *buffer, size_t length, uint16_t fileIdList[], uint32_t fileIdNum,
                                 size_t *frameLength);
void EncodeFileTransferDoneAckFrame(uint8_t *buffer, size_t length, uint16_t transId, size_t *frameLength);
void EncodeSettingFrame(uint8_t *buffer, size_t length, size_t *frameLength, const SettingFrame *settingFramePara);
void EncodeMpSettingFrame(uint8_t *buffer, size_t length, size_t *frameLength,
    const SettingFrame *settingFramePara, uint8_t type);
void EncodeRstFrame(uint8_t *buffer, size_t length, size_t *frameLength, RstFramePara *rstFramePara);
void EncodePeerDownFrame(uint8_t *buffer, size_t length, size_t *frameLength, uint8_t socketIndex);
void EncodeBackPressFrame(uint8_t *buffer, size_t length, size_t *frameLength, uint8_t recvListOverIo);
void EncodeCongestionControlFrame(uint8_t *buffer, size_t length, size_t *frameLength,
    const WifiStationInfo *wifiStationInfo, MemoryInfo *localMemoryInfo);
void EncodeSessionOptFrame(uint8_t *buffer, size_t length, size_t *frameLength, const DFileOpt *opt);
int32_t DecodeDFileFrame(const uint8_t *buffer, size_t bufferLength, DFileFrame **frame);
int32_t DecodeFileHeaderConfirmFrame(FileList *fileList, FileHeaderConfirmFrame *confirmFrame);
int16_t GetFileIdFromFileDataFrame(const FileList *fileList, const FileDataFrame *fileDataFrame);
int32_t DecodeFileDataAckFrame(FileDataAckFrame *dataAckFrame, DataRetryUnit **retryUnitList, uint32_t *retryListCount,
                               DataRetryFeedback *dDataRetryFeedback, bool isIp6);
int32_t DecodeFileDataAckFrameV2(FileDataAckFrameV2 *dataAckFrame, DataRetryUnit **retryUnitList,
    uint32_t *retryListCount, DataRetryFeedbackV2 *dDataRetryFeedback, bool isIp6);
int32_t DecodeFileDataAckFrameZS(struct PeerInfo *peerInfo, FileDataAckFrameZS *ackFrame, DataRetryUnitZS **pinterval,
                                 uint32_t *pcount, DataRetryFeedbackZS *feedback);
int32_t DecodeSettingFrame(SettingFrame *netSettingFrame, SettingFrame *hostSettingFrame);
int32_t DecodeCongestionControlFrame(const CongestionControlFrame *congestCtrlFrame, WifiStationInfo *wifiStaInfo,
    MemoryInfo *memoryInfo);
void AddAbmCapability(SettingFrame *settingFrame, uint32_t abmSwitchStatus, uint16_t localMtu);
int32_t DecodeRstFrame(RstFrame *frame);
int32_t DecodePeerDownFrame(PeerDownFrame *frame, uint8_t *socketIndex);
int32_t DecodeBackPressFrame(const BackPressureFrame *backPressFrame, DataBackPressure *backPressInfo);
int32_t DecodeSessionOptFrame(SessionOptFrame *frame);
void EncodeFileIdSuccFrame(uint8_t *buffer, size_t *length, uint16_t fileId);
uint32_t DFileCheckSum32(uint8_t *buf, uint32_t len);
uint32_t DFileGetFrameLen(const struct sockaddr_in *addr);
const char *GetFrameName(DFileFrameType frameType);
void CalFileInfo(
    FileList *fileList, uint16_t fileId, const char **fileName, uint16_t *fileNameLen, uint64_t *filesTotalLen);
#ifdef __cplusplus
}
#endif

#endif  /* #ifndef NSTACKX_DFILE_FRAME_H */
