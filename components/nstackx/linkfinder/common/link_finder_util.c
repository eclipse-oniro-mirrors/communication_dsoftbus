/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "link_finder_util.h"
#include "securec.h"
#include "nstackx_error.h"
#include "link_finder_log.h"
#include "link_finder_adapter_anonymizer.h"

#define LFINDER_HEXIFY_UNIT_LEN 2
#define LFINDER_UN_LFINDER_HEXIFY_LEN(len) ((len) / LFINDER_HEXIFY_UNIT_LEN)
#define LFINDER_HEXIFY_LEN(len) ((len)*LFINDER_HEXIFY_UNIT_LEN + 1)
#define LFINDER_HEX_MAX_NUM 16
#define LFINDER_DEC_MAX_NUM 10

#define LFINDER_TIMESPEC_TO_MS(ts) (((ts).tv_sec * 1000LL) + ((ts).tv_nsec / 1000000LL))

#define LFINDER_BT_ADDRESS_STR_LEN 17
#define LFINDER_BT_LAP_HIGH_BYTE 5
#define LFINDER_BT_LAP_MIDDLE_BYTE 4
#define LFINDER_BT_LAP_LOW_BYTE 3
#define LFINDER_BT_UAP_BYTE 2
#define LFINDER_BT_NAP_HIGH_BYTE 1
#define LFINDER_BT_NAP_LOW_BYTE 0

int32_t LFinderConvertBytesToHexString(int8_t *outBuf, uint32_t outBufLen, const uint8_t *inBuf, uint32_t inLen)
{
    if (outBufLen < LFINDER_HEXIFY_LEN(inLen)) {
        LFLOGE("outBufLen=%u inLen=%u", outBufLen, inLen);
        return NSTACKX_EINVAL;
    }

    while (inLen > 0) {
        uint8_t h = *inBuf / LFINDER_HEX_MAX_NUM;
        uint8_t l = *inBuf % LFINDER_HEX_MAX_NUM;
        if (h < LFINDER_DEC_MAX_NUM) {
            *outBuf++ = '0' + h;
        } else {
            *outBuf++ = 'a' + h - LFINDER_DEC_MAX_NUM;
        }
        if (l < LFINDER_DEC_MAX_NUM) {
            *outBuf++ = '0' + l;
        } else {
            *outBuf++ = 'a' + l - LFINDER_DEC_MAX_NUM;
        }
        ++inBuf;
        inLen--;
    }
    return NSTACKX_EOK;
}

void LFinderReverse(uint8_t arr[], uint32_t size)
{
    if (size == 0) {
        return;
    }
    uint32_t start = 0;
    uint32_t end = size - 1;

    while (start < end) {
        uint8_t temp = arr[start];
        arr[start] = arr[end];
        arr[end] = temp;
        start++;
        end--;
    }
}

uint64_t LFinderGetCurTimestamp(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME, &ts) == -1) {
        LFLOGE("unable to get current time: %d", errno);
        return 0;
    }
    return LFINDER_TIMESPEC_TO_MS(ts);
}

void LFinderDumpBtAddr(const char *desc, const uint8_t *addr, uint32_t size)
{
    char token[LFINDER_BT_ADDRESS_STR_LEN + 1] = {0};
    if (size != LFINDER_MAC_ADDR_LEN) {
        LFLOGE("bt addr len: %u invalid", size);
        return;
    }
    (void)sprintf_s(token, LFINDER_BT_ADDRESS_STR_LEN + 1, "%02X:%02X:%02X:%02X:%02X:%02X",
        addr[LFINDER_BT_NAP_LOW_BYTE], addr[LFINDER_BT_NAP_HIGH_BYTE], addr[LFINDER_BT_UAP_BYTE],
        addr[LFINDER_BT_LAP_LOW_BYTE], addr[LFINDER_BT_LAP_MIDDLE_BYTE], addr[LFINDER_BT_LAP_HIGH_BYTE]);

    char *anonyAddr = NULL;
    LFinderAnonymize(token, &anonyAddr);
    if (anonyAddr == NULL) {
        LFLOGE("anonymize mac addr fail");
        return;
    }
    LFLOGI("dump:%s, bt addr %s", desc, anonyAddr);
    LFinderAnonymizeFree(anonyAddr);
    anonyAddr = NULL;
}

void LFinderDumpRpaCommonInfo(const char *desc, const LFinderDumpRpaInfo *dump)
{
    int8_t hexStrBuf[LFINDER_HEX_DATA_STR_MAX_LEN] = {0};
    int32_t ret = LFinderConvertBytesToHexString(hexStrBuf, sizeof(hexStrBuf), dump->irk, dump->irkLen);
    if (ret != NSTACKX_EOK) {
        LFLOGE("irk covert bytes to hex string fail");
        return;
    }
    char *anonyIrk = NULL;
    LFinderAnonymize((const char *)hexStrBuf, &anonyIrk);
    if (anonyIrk == NULL) {
        LFLOGE("anonymize irk fail");
        return;
    }
    LFLOGI("dump:%s, irk hex string:%s", desc, anonyIrk);
    LFinderAnonymizeFree(anonyIrk);
    anonyIrk = NULL;

    (void)memset_s(hexStrBuf, sizeof(hexStrBuf), 0x00, sizeof(hexStrBuf));
    ret = LFinderConvertBytesToHexString(hexStrBuf, sizeof(hexStrBuf), dump->udidHash, dump->udidHashLen);
    if (ret != NSTACKX_EOK) {
        LFLOGE("udidHash covert bytes to hex string fail");
        return;
    }
    char *anonyUdidHash = NULL;
    LFinderAnonymize((const char *)hexStrBuf, &anonyUdidHash);
    if (anonyUdidHash == NULL) {
        LFLOGE("anonymize udid hash fail");
        return;
    }
    LFLOGI("dump:%s, udidHash hex string:%s", desc, anonyUdidHash);
    LFinderAnonymizeFree(anonyUdidHash);
    anonyUdidHash = NULL;

    LFinderDumpBtAddr(desc, dump->addr, dump->addrLen);
}
