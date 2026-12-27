/*
 * Copyright (c) 2022~2026 Huawei Device Co., Ltd.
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

#ifndef NSTACKX_DFILE_DFX_MANAGER_H
#define NSTACKX_DFILE_DFX_MANAGER_H

#include <stdint.h>
#include "nstackx_util.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TRANSFER_RESULT_SUCC 1

#define TRANSFER_RESULT_FAIL 0

#define TRANSFER_FAIL_REASON_DEF (-1)

#define MEMORY_STR_LEN 32

#define CPU_USAGE_STR_LEN 64

#define CPU_NAME_LEN 5

#define BUFFER_STATUS_STR_LEN 32

#define VERSION_STR_LEN 64

#define MEMORY_PROC_LEN 16

#define CPU_USAGE_PROC_LEN 128

#define TEMP_PROC_LEN 16

#define TEMP_CONVERT 1000

#define FILE_TYPE_STR_LEN 1000

#define CPU_USAGE_INFO_MAX_NUM 8

#define CPU_USAGE_INFO_STATUS_EMPTY 0

#define CPU_USAGE_INFO_STATUS_FIRST 1

#define CPU_USAGE_INFO_STATUS_ALL 2

#define TIME_CONVERT 1000

#define MODE_ARRAY_LEN 10

#define TIME_US_MAX 1000000000

#define PERCENT_TIMES 100

#define EVENT_ID_STATISTICAL 950015104

#define BUFFER_LEVEL_INDEX_CONVERT 10

#define BUFFER_LEVEL_HIGH_TH 95

#define BUFFER_LEVEL_LOW_TH 5

#define PROPERTY_VALUE_MAX 1

extern char g_localDeviceVersion[PROPERTY_VALUE_MAX];
extern uint32_t g_isSupport160M;
extern uint32_t g_cpuNum;

typedef struct {
    uint32_t transferResult;
    int32_t transferFailReason;
    uint32_t totalFileNum;
    uint64_t totalFileSize;
    uint32_t transferTime;
    char fileType[FILE_TYPE_STR_LEN];
    uint32_t is160MHzSupported;
    int32_t signalIntensity;
    uint32_t negotiatedRate;
    uint32_t chload;
    char remoteDeviceVersion[VERSION_STR_LEN];
    char localDeviceRam[MEMORY_STR_LEN];
    char remoteDeviceRam[MEMORY_STR_LEN];
    char cpuUsage[CPU_USAGE_STR_LEN];
    uint32_t temperature;
    uint32_t abmSwitchStatus;
    char bufferStatus[BUFFER_STATUS_STR_LEN];
} DfileStatisticalEntry;

typedef struct {
    uint32_t user[CPU_USAGE_INFO_MAX_NUM];
    uint32_t nice[CPU_USAGE_INFO_MAX_NUM];
    uint32_t sys[CPU_USAGE_INFO_MAX_NUM];
    uint32_t idle[CPU_USAGE_INFO_MAX_NUM];
    uint32_t iowait[CPU_USAGE_INFO_MAX_NUM];
    uint32_t irq[CPU_USAGE_INFO_MAX_NUM];
    uint32_t softirq[CPU_USAGE_INFO_MAX_NUM];
} CpuUsageInfo;

typedef struct {
    unsigned long long highPercentDuration;
    unsigned long long lowPercentDuration;
    unsigned long long highPercentStartTime;
    unsigned long long lowPercentStartTime;
    uint32_t bufferValues[MODE_ARRAY_LEN];
    uint32_t preBufferLevel;
} BufferStatusPara;

typedef struct {
    bool isClient;
    unsigned long long transferStartTime;
    CpuUsageInfo firstTimeCpuUsageInfo;
    CpuUsageInfo secondTimeCpuUsageInfo;
    float averageCpuUsageInfo[CPU_USAGE_INFO_MAX_NUM];
    uint32_t cpuUsageInfoStatus;
    char localInterfaceName[PROPERTY_VALUE_MAX];
    bool isAlreadyReport;
    float averSignalIntensity;
    float averNegotiatedRate;
    uint32_t signalIntensityCount;
    uint32_t negotiatedRateCount;
    float localAvailableRam;
    uint32_t localTotalRam;
    uint32_t localAvailableRamCount;
    float remoteAvailableRam;
    uint32_t remoteTotalRam;
    uint32_t remoteAvailableRamCount;
    uint32_t temperatureCount;
    uint32_t cpuUsageCount;
    BufferStatusPara qdiscStatusPara;
    BufferStatusPara rmemStatusPara;
    BufferStatusPara wbStatusPara;
    DfileStatisticalEntry* dfileStatisticalEntry;
} DfileDfxTempData;

typedef struct {
    uint32_t availableRam;
    uint32_t totalRam;
} MemoryInfo;

typedef enum {
    PROC_INFO_GET_MEMORY_INFO,
    PROC_INFO_GET_CPU_USAGE,
    PROC_INFO_GET_TEMPERATURE,
} ProcInfoType;

void InitDFileDfx(void);

DfileStatisticalEntry* CreateDfxInstance(uint32_t sessionId);

float CalculateAccumulativeAverage(float curValue, float newValue, uint32_t count);

void ReportDfxData(uint32_t sessionId);

char* GetLocalDeviceVersion(void);

DfileDfxTempData* GetDfileDfxTempData(uint32_t sessionId);

void SetRemoteInfo(uint32_t sessionId, const char *remoteDeviceVersion, uint32_t isSupport160M);

void SetFileType(char *filePath, uint32_t sessionId);

void SetLocalSupport160MStatus(uint8_t status);

uint8_t GetLocalSupport160MStatus(void);

void SetCpuUsageInfo(uint32_t sessionId);

unsigned long long GetSystemTimeUs(void);

unsigned long long CalculateDiffForTimeUs(unsigned long long minuend, unsigned long long subtrahend);

void HandleGetMemoryInfo(MemoryInfo *memoryInfo);

void HandleGetTemp(uint32_t *temperature);

void SetTransferStartTime(uint32_t sessionId);

void SetTransferDoneInfo(uint32_t sessionId, uint64_t totalRecvBytes, uint32_t totalRecvFileNum);

void SetDfxAbmSwitchStatus(uint32_t sessionId, uint32_t abmSwitchStatus);

#ifdef __cplusplus
}
#endif

#endif // NSTACKX_DFILE_DFX_MANAGER_H
