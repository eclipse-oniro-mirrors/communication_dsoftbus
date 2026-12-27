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

#include "nstackx_dfile_dfx_manager.h"
#include "nstackx_congestion.h"
#include "securec.h"

char g_localDeviceVersion[PROPERTY_VALUE_MAX] = {0};

uint32_t g_isSupport160M = 0;

uint32_t g_cpuNum = 0;

void InitDFileDfx(void)
{
    return;
}

DfileStatisticalEntry* CreateDfxInstance(uint32_t sessionId)
{
    (void)sessionId;
    return NULL;
}

float CalculateAccumulativeAverage(float curValue, float newValue, uint32_t count)
{
    (void)curValue;
    (void)newValue;
    (void)count;
    return 0;
}

void ReportDfxData(uint32_t sessionId)
{
    (void)sessionId;
    return;
}

char* GetLocalDeviceVersion(void)
{
    return "unknown";
}

DfileDfxTempData* GetDfileDfxTempData(uint32_t sessionId)
{
    (void)sessionId;
    return NULL;
}

void SetRemoteInfo(uint32_t sessionId, const char *remoteDeviceVersion, uint32_t isSupport160M)
{
    (void)sessionId;
    (void)remoteDeviceVersion;
    (void)isSupport160M;
    return;
}

void SetFileType(char *filePath, uint32_t sessionId)
{
    (void)filePath;
    (void)sessionId;
    return;
}

void SetLocalSupport160MStatus(uint8_t status)
{
    (void)status;
    return;
}

uint8_t GetLocalSupport160MStatus(void)
{
    return 0;
}

void SetCpuUsageInfo(uint32_t sessionId)
{
    (void)sessionId;
    return;
}

unsigned long long GetSystemTimeUs(void)
{
    return 0;
}

unsigned long long CalculateDiffForTimeUs(unsigned long long minuend, unsigned long long subtrahend)
{
    (void)minuend;
    (void)subtrahend;
    return 0;
}

void HandleGetMemoryInfo(MemoryInfo *memoryInfo)
{
    (void)memoryInfo;
    return;
}

void HandleGetTemp(uint32_t *temperature)
{
    (void)temperature;
    return;
}

void SetTransferStartTime(uint32_t sessionId)
{
    (void)sessionId;
    return;
}

void SetTransferDoneInfo(uint32_t sessionId, uint64_t totalRecvBytes, uint32_t totalRecvFileNum)
{
    (void)sessionId;
    (void)totalRecvBytes;
    (void)totalRecvFileNum;
    return;
}

void SetDfxAbmSwitchStatus(uint32_t sessionId, uint32_t abmSwitchStatus)
{
    (void)sessionId;
    (void)abmSwitchStatus;
    return;
}