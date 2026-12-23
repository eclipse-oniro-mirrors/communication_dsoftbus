/*
 * Copyright (c) 2021-2025 Huawei Device Co., Ltd.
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

#include "disc_ble.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <stdio.h>

#include "anonymizer.h"
#include "broadcast_scheduler.h"
#include "broadcast_dfx_event.h"
#include "common_list.h"
#include "disc_ble_constant.h"
#include "disc_ble_utils.h"
#include "disc_event.h"
#include "disc_log.h"
#include "disc_manager.h"
#include "g_enhance_adapter_func.h"
#include "g_enhance_disc_func.h"
#include "lnn_device_info.h"
#include "lnn_ohos_account.h"
#include "message_handler.h"
#include "securec.h"
#include "softbus_adapter_bt_common.h"
#include "softbus_adapter_crypto.h"
#include "softbus_adapter_mem.h"
#include "softbus_adapter_range.h"
#include "softbus_bitmap.h"
#include "softbus_error_code.h"
#include "legacy/softbus_hidumper_disc.h"
#include "legacy/softbus_hisysevt_discreporter.h"
#include "softbus_json_utils.h"
#include "softbus_utils.h"
#include "softbus_init_common.h"
#include "softbus_def.h"

#define BLE_PUBLISH                    0x0
#define BLE_SUBSCRIBE                  0x2
#define BLE_ACTIVE                     0x0
#define BLE_PASSIVE                    0x1
#define BLE_INFO_COUNT                 4
#define BLE_STATUS_ADVERTISER_ON       1
#define BLE_STATUS_ADVERTISER_OFF      0

#define BLE_CHANNLE_MAP                0x0

#define BLE_ADV_TX_POWER_DEFAULT       (-6)
#define BLE_ADV_TX_POWER_MAX           (-2)

#define CON_ADV_ID                     0x0
#define NON_ADV_ID                     0x1
#define NUM_ADVERTISER                 2
#define ADV_INTERNAL                   48

#define BLE_MSG_TIME_OUT               6000

// Defination of boardcast
#define BLE_VERSION                    4
#define DISTRIBUTE_BUSINESS            0x5
#define DEVICE_NAME_MAX_LEN            15

#define BIT_WAKE_UP                    0x01
#define BIT_CUST_DATA_TYPE             0x10
#define BIT_HEART_BIT                  0x20
#define BIT_CONNECT_BIT                0x40
#define BIT_CON                        0x80
#define BIT_CON_POS                    7
#define CAST_CAP_POS                   1

#define BLE_INFO_MANAGER "bleInfoManager"
#define BlE_ADVERTISER "bleAdvertiser"
#define RECV_MESSAGE_INFO "recvMessageInfo"

#define BLE_RANGING_APPROACH    0x02
#define INVALID_ADV_POWER       127

typedef enum {
    CON_FILTER_TYPE = 1,
    NON_FILTER_TYPE = 2,
    MAX_FILTER_TYPE,
} DiscBleFilterType;

typedef enum {
    PUBLISH_ACTIVE_SERVICE,
    PUBLISH_PASSIVE_SERVICE,
    UNPUBLISH_SERVICE,
    START_ACTIVE_DISCOVERY,
    START_PASSIVE_DISCOVERY,
    STOP_DISCOVERY,
    REPLY_PASSIVE_NON_BROADCAST,
    PROCESS_TIME_OUT,
    RECOVERY,
    TURN_OFF,
    DFX_DELAY_RECORD,
    BR_STATE_CHANGED,
    HANDLE_REPORT,
    UPDATE_CON_ADV,
    UPDATE_LOCAL_DEVICE_INFO,
} DiscBleMessage;

typedef enum {
    CAST_EVENT,
    OSD_EVENT,
    DVKIT_EVENT,
} EventType;

typedef enum {
    CAST_EVENT_CON,
    CAST_EVENT_NON,
    OSD_EVENT_CON,
    OSD_EVENT_NON,
    DVKIT_EVENT_CON,
    DVKIT_EVENT_NON,
    MAX_DISC_EVENT,
} DiscBleEventType;

typedef enum {
    SCAN_CAST_EVENT,
    SCAN_DVKIT_EVENT,
    SCAN_OSD_EVENT,
    MAX_SCAN_EVENT,
} ScanBleEventType;

typedef struct {
    bool isAdvertising;
    _Atomic bool isRspDataEmpty;
    int32_t channel;
    DeviceInfo deviceInfo;
    int32_t (*GetDeviceInfo)(DeviceInfo *info);
    DiscActionParam action;
} DiscBleAdvertiser;

typedef struct {
    uint8_t *capabilityData[CAPABILITY_MAX_BITNUM];
    uint32_t capDataLen[CAPABILITY_MAX_BITNUM];
    uint32_t capBitMap[CAPABILITY_NUM];
    int32_t freq[CAPABILITY_MAX_BITNUM];
    int32_t rangingRefCnt;
    int16_t capCount[CAPABILITY_MAX_BITNUM];
    bool needUpdate;
    bool needUpdateCap;
    bool isSameAccount[CAPABILITY_MAX_BITNUM];
    bool isWakeRemote[CAPABILITY_MAX_BITNUM];
} DiscBleInfo;

typedef struct {
    PublishOption *publishOption;
    SubscribeOption *subscribeOption;
} DiscBleOption;

typedef struct {
    int32_t scanWindow;
    int32_t scanInterval;
} ScanSetting;

typedef struct {
    ListNode node;
    uint32_t capBitMap[CAPABILITY_NUM];
    char key[SHA_HASH_LEN];
    bool needBrMac;
} RecvMessage;

typedef struct {
    uint32_t numNeedBrMac;
    uint32_t numNeedResp;
    ListNode node;
    SoftBusMutex lock;
} RecvMessageInfo;

typedef struct {
    int32_t stateListenerId;
    int32_t scanListenerId;
} DiscBleListener;

typedef struct {
    uint32_t optionCapBitMap[CAPABILITY_NUM];
    uint8_t *custData;
    uint32_t custDataLen;
    uint32_t freq;
    bool isSameAccount;
    bool isWakeRemote;
    bool ranging;
} BleOption;

typedef struct {
    uint8_t filterType;
    bool isSameAccount;
    bool isWakeRemote;
    uint8_t capabilityPos;
} DiscBleFilterOption;

typedef struct {
    int32_t devType;
    int32_t channel;
} BleActionStartParam;

static ScanSetting g_scanTable[FREQ_BUTT] = {
    {SOFTBUS_BC_SCAN_WINDOW_P2, SOFTBUS_BC_SCAN_INTERVAL_P2},
    {SOFTBUS_BC_SCAN_WINDOW_P10, SOFTBUS_BC_SCAN_INTERVAL_P10},
    {SOFTBUS_BC_SCAN_WINDOW_P25, SOFTBUS_BC_SCAN_INTERVAL_P25},
    {SOFTBUS_BC_SCAN_WINDOW_P75, SOFTBUS_BC_SCAN_INTERVAL_P75},
    {SOFTBUS_BC_SCAN_WINDOW_P100, SOFTBUS_BC_SCAN_INTERVAL_P100}
};

static DiscInnerCallback *g_discBleInnerCb = NULL;
static DiscBleInfo g_bleInfoManager[BLE_INFO_COUNT];
static SoftBusMutex g_bleInfoLock = {0};
static DiscBleAdvertiser g_bleAdvertiser[NUM_ADVERTISER];
static bool g_isScanning = false;
static SoftBusHandler g_discBleHandler = {};
static RecvMessageInfo g_recvMessageInfo = {};
static DiscBleListener g_bleListener = {
    .stateListenerId = -1,
    .scanListenerId = -1
};

static DiscEventDiscExtra g_bleDiscExtra[MAX_DISC_EVENT] = {};
static DiscEventScanExtra g_bleScanExtra[MAX_SCAN_EVENT] = {};
static uint32_t g_bleOldCap = 0;
static uint32_t g_handleId = 0;
static bool g_needActionListen = false;

// g_conncernCapabilityMask support capability of this ble discovery
static uint32_t g_concernCapabilityMask =
    1 << CASTPLUS_CAPABILITY_BITMAP |
    1 << DVKIT_CAPABILITY_BITMAP |
    1 << OSD_CAPABILITY_BITMAP |
    1 << COMM_SHARE_CAPABILITY_BITMAP;

static const int g_bleTransCapabilityMap[CAPABILITY_MAX_BITNUM] = {
    -1,
    CASTPLUS_CAPABILITY_BITMAP,
    DVKIT_CAPABILITY_BITMAP,
    -1,
    OSD_CAPABILITY_BITMAP,
    -1,
    -1,
    COMM_SHARE_CAPABILITY_BITMAP,
    -1,
    -1,
    -1,
    -1,
    -1,
    -1,
    -1,
    -1,
};

static SoftBusMessage *CreateBleHandlerMsg(int32_t what, uint64_t arg1, uint64_t arg2, void *obj);
static int32_t AddRecvMessage(const char *key, const uint32_t *capBitMap, bool needBrMac);
static int32_t MatchRecvMessage(const uint32_t *publishInfoMap, uint32_t *capBitMap, uint32_t len);
static RecvMessage *GetRecvMessage(const char *key);
static int32_t StartAdvertiser(int32_t adv);
static int32_t StopAdvertiser(int32_t adv);
static int32_t UpdateAdvertiser(int32_t adv);
static int32_t ReplyPassiveNonBroadcast(void);
static void ClearRecvMessage(void);
static int32_t StopScaner(void);
static void AssembleNonOptionalTlv(DeviceInfo *info, BroadcastData *broadcastData);
static int32_t BleInfoDump(int fd);
static int32_t BleAdvertiserDump(int fd);
static int32_t RecvMessageInfoDump(int fd);
static void DiscBleSetScanFilter(int32_t listenerId);
static void BleEventExtraInit(void);
static void CalcDurationTime(int32_t adv, uint32_t capabilityBitmap);
static void CalcCount(int32_t adv, uint32_t capabilityBitmap, bool result);

// This function is used to compatibled with mobile phone, will remove later
static int ConvertCapBitMap(int oldCap)
{
    switch (oldCap) {
        case 1 << OSD_CAPABILITY_BITMAP: // osdCapability
            return 0x10;
        case 1 << CASTPLUS_CAPABILITY_BITMAP:  // castPlus
            return 0x02;
        case 1 << DVKIT_CAPABILITY_BITMAP: // dvkit
            return 0x04;
        case 1 << COMM_SHARE_CAPABILITY_BITMAP: // commShare
            return 0x80;
        default:
            return oldCap;
    }
}

static void DeConvertBitMap(uint32_t *dstCap, uint32_t *srcCap, int nums)
{
    (void)nums;
    for (int32_t i = 0; i < CAPABILITY_MAX_BITNUM; i++) {
        if (!SoftbusIsBitmapSet(srcCap, i)) {
            continue;
        }
        int bleCapability = g_bleTransCapabilityMap[i];
        if (bleCapability >= 0) {
            SoftbusBitmapSet(dstCap, bleCapability);
        }
    }
    DISC_LOGD(DISC_BLE, "srcCap=%{public}u, dstCap=%{public}u", *srcCap, *dstCap);
}

static void UpdateInfoManager(int adv, bool needUpdate)
{
    DISC_LOGI(DISC_CONTROL, "enter");
    DISC_CHECK_AND_RETURN_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK, DISC_BLE, "lock fail");
    if (adv == NON_ADV_ID) {
        g_bleInfoManager[BLE_PUBLISH | BLE_ACTIVE].needUpdate = needUpdate;
        g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].needUpdate = needUpdate;
    } else {
        g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].needUpdate = needUpdate;
        g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].needUpdate = needUpdate;
    }
    SoftBusMutexUnlock(&g_bleInfoLock);
}

static bool GetNeedUpdateAdvertiser(int32_t adv)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        false, DISC_BLE, "lock fail");
    bool result = false;
    if (adv == NON_ADV_ID) {
        result = g_bleInfoManager[BLE_PUBLISH | BLE_ACTIVE].needUpdate ||
            g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].needUpdate;
    } else {
        result = g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].needUpdate ||
            g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].needUpdate;
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return result;
}

static void UpdateScannerInfoManager(bool needUpdateCap)
{
    DISC_LOGD(DISC_BLE, "enter");
    DISC_CHECK_AND_RETURN_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK, DISC_BLE, "lock fail");
    g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].needUpdateCap = needUpdateCap;
    g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].needUpdateCap = needUpdateCap;
    g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].needUpdateCap = needUpdateCap;
    SoftBusMutexUnlock(&g_bleInfoLock);
}

static bool GetNeedUpdateScanner(void)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        false, DISC_BLE, "lock fail");
    bool result = g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].needUpdateCap ||
        g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].needUpdateCap ||
        g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].needUpdateCap;
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return result;
}

static void BleAdvEnableCallback(int channel, int status)
{
    if (status == SOFTBUS_BT_STATUS_SUCCESS) {
        for (int32_t i = 0; i < NUM_ADVERTISER; i++) {
            if (g_bleAdvertiser[i].channel == channel) {
                g_bleAdvertiser[i].isAdvertising = true;
                DISC_LOGI(DISC_BLE, "enable ble advertiser adv=%{public}d", i);
            }
        }
    }
}

static void BleAdvDisableCallback(int channel, int status)
{
    if (status == SOFTBUS_BT_STATUS_SUCCESS) {
        for (int32_t i = 0; i < NUM_ADVERTISER; i++) {
            if (g_bleAdvertiser[i].channel == channel) {
                g_bleAdvertiser[i].isAdvertising = false;
                atomic_store_explicit(&(g_bleAdvertiser[i].isRspDataEmpty), true, memory_order_release);
                DISC_LOGI(DISC_BLE, "disable ble advertiser adv=%{public}d", i);
            }
        }
    }
}

static void BleAdvDataCallback(int channel, int status)
{
    DISC_LOGI(DISC_BLE, "channel=%{public}d, status=%{public}d", channel, status);
}

static void BleAdvUpdateCallback(int channel, int status)
{
    DISC_LOGI(DISC_BLE, "channel=%{public}d, status=%{public}d", channel, status);
}

static void GetScannerFilterType(uint8_t *type, uint32_t capBitMapPos)
{
    DISC_CHECK_AND_RETURN_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK, DISC_BLE, "lock fail");
    uint32_t conScanCapBit = g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].capBitMap[0];
    uint32_t nonScanCapBit = g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].capBitMap[0] |
                            g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].capBitMap[0];
    (void)SoftBusMutexUnlock(&g_bleInfoLock);

    if (CheckCapBitMapExist(CAPABILITY_NUM, &conScanCapBit, capBitMapPos)) {
        *type |= CON_FILTER_TYPE;
    }
    if (CheckCapBitMapExist(CAPABILITY_NUM, &nonScanCapBit, capBitMapPos)) {
        *type |= NON_FILTER_TYPE;
    }
}

static bool CheckScanner(void)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        false, DISC_BLE, "lock fail");
    uint32_t scanCapBit = g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].capBitMap[0] |
                            g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].capBitMap[0] |
                            g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].capBitMap[0];
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return scanCapBit != 0;
}

static int32_t ScanFilter(const BroadcastReportInfo *reportInfo)
{
    uint32_t advLen = reportInfo->packet.bcData.payloadLen;
    uint8_t *advData = reportInfo->packet.bcData.payload;

    DISC_CHECK_AND_RETURN_RET_LOGE(reportInfo->dataStatus == SOFTBUS_BC_DATA_COMPLETE,
        SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
        "dataStatus is invalid. dataStatus=%{public}u", reportInfo->dataStatus);
    DISC_CHECK_AND_RETURN_RET_LOGE(advData != NULL, SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
        "advData is null");
    DISC_CHECK_AND_RETURN_RET_LOGE(advLen >= POS_TLV, SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
        "advLen is too short, less than adv header length. advLen=%{public}u", advLen);

    DISC_CHECK_AND_RETURN_RET_LOGE(reportInfo->packet.bcData.type == BC_DATA_TYPE_SERVICE,
        SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
        "type is invalid. type=%{public}u", reportInfo->packet.bcData.type);
    DISC_CHECK_AND_RETURN_RET_LOGE(reportInfo->packet.bcData.id == SERVICE_UUID,
        SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
        "uuid is invalid. id=%{public}u", reportInfo->packet.bcData.id);
    DISC_CHECK_AND_RETURN_RET_LOGE(advData[POS_VERSION] == BLE_VERSION, SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL,
        DISC_BLE, "adv version is invalid. advVersion=%{public}hhu", advData[POS_VERSION]);
    if (reportInfo->packet.rspData.payload != NULL && reportInfo->packet.rspData.payloadLen != 0) {
        DISC_CHECK_AND_RETURN_RET_LOGE(reportInfo->packet.rspData.type == BC_DATA_TYPE_MANUFACTURER,
            SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
            "type is invalid. type=%{public}u", reportInfo->packet.rspData.type);
        DISC_CHECK_AND_RETURN_RET_LOGE(reportInfo->packet.rspData.id == MANU_COMPANY_ID,
            SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL, DISC_BLE,
            "companyId is invalid. companyId=%{public}u", reportInfo->packet.rspData.id);
    }

    if (!CheckScanner()) {
        DISC_LOGI(DISC_BLE, "no need to scan");
        (void)StopScaner();
        return SOFTBUS_DISCOVER_BLE_REPORT_FILTER_FAIL;
    }
    return SOFTBUS_OK;
}

static int32_t SoftbusBleGeneratePacketHash(char *key, const BroadcastReportInfo *reportInfo)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(key != NULL && reportInfo != NULL, SOFTBUS_INVALID_PARAM, DISC_BLE, "invalid param");
    uint8_t payload[ADV_DATA_MAX_LEN + REAL_RESP_DATA_MAX_LEN];
    uint16_t advLen = reportInfo->packet.bcData.payloadLen;
    uint16_t rspLen = reportInfo->packet.rspData.payloadLen;

    DISC_CHECK_AND_RETURN_RET_LOGE(advLen > 0 && advLen <= ADV_DATA_MAX_LEN, SOFTBUS_INVALID_PARAM,
        DISC_BLE, "invalid advLen");
    errno_t ret = memcpy_s(payload, sizeof(payload), reportInfo->packet.bcData.payload, advLen);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memcpy adv fail");

    if (rspLen > 0 && rspLen <= REAL_RESP_DATA_MAX_LEN) {
        ret = memcpy_s(payload + advLen, REAL_RESP_DATA_MAX_LEN, reportInfo->packet.rspData.payload, rspLen);
        DISC_CHECK_AND_RETURN_RET_LOGE(ret == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memcpy rsp fail");
    }
    return SoftBusGenerateStrHash(payload, advLen + rspLen, (unsigned char *)key);
}

static void ProcessDisConPacket(const BroadcastReportInfo *reportInfo, DeviceInfo *foundInfo)
{
    static uint32_t callCount = 0;
    DeviceWrapper device = {
        .info = foundInfo,
        .power = SOFTBUS_ILLEGAL_BLE_POWER
    };
    int32_t ret = GetDeviceInfoFromDisAdvData(&device, (uint8_t *)reportInfo, sizeof(BroadcastReportInfo));
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "GetDeviceInfoFromDisAdvData fail, ret=%{public}d", ret);
    DISC_CHECK_AND_RETURN_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK, DISC_BLE, "lock fail");
    if ((foundInfo->capabilityBitmap[0] & g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE].capBitMap[0]) == 0x0) {
        DISC_LOGD(DISC_BLE, "don't match passive publish capBitMap, callCount=%{public}u", callCount++);
        (void)SoftBusMutexUnlock(&g_bleInfoLock);
        return;
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);

    char key[SHA_HASH_LEN] = {0};
    ret = SoftbusBleGeneratePacketHash(key, reportInfo);
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "generate packetHash fail, ret=%{public}d", ret);
    if (DistActionProcessConPacketPacked(&device, (const uint8_t *)key, SHA_HASH_LEN)) {
        DISC_LOGD(DISC_BLE, "both support action, no need ble reply");
        return;
    }
    if (AddRecvMessage(key, foundInfo->capabilityBitmap, true) == SOFTBUS_OK) {
        ReplyPassiveNonBroadcast();
    }
}

static bool IsSameAccount(uint32_t pos)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        false, DISC_BLE, "lock fail");
    bool isSameAccount = false;
    if (g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].isSameAccount[pos] ||
        g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].isSameAccount[pos]) {
        isSameAccount = true;
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return isSameAccount;
}

static bool ProcessHashAccount(DeviceInfo *foundInfo)
{
    int32_t ret;
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        if (!CheckCapBitMapExist(CAPABILITY_NUM, foundInfo->capabilityBitmap, pos)) {
            continue;
        }
        if (!IsSameAccount(pos)) {
            return true;
        }
        uint8_t accountIdHash[SHORT_USER_ID_HASH_LEN] = {0};
        ret = DiscBleGetShortUserIdHash(accountIdHash, SHORT_USER_ID_HASH_LEN);
        DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, false,
            DISC_BLE, "DiscBleGetShortUserIdHash error, ret=%{public}d", ret);
        DISC_CHECK_AND_RETURN_RET_LOGE(!LnnIsDefaultOhosAccount(), false,
            DISC_BLE, "LnnIsDefaultOhosAccount, not the same account.");
        if (memcmp(accountIdHash, foundInfo->accountHash, SHORT_USER_ID_HASH_LEN) == 0) {
            return true;
        }
        DISC_LOGE(DISC_BLE, "err: not the same account.");
        return false;
    }
    return false;
}

static int32_t ConvertBleAddr(DeviceInfo *foundInfo)
{
    // convert ble bin mac to string mac before report
    char bleMac[BT_MAC_LEN] = {0};
    int32_t ret = ConvertBtMacToStr(bleMac, BT_MAC_LEN, (uint8_t *)foundInfo->addr[0].info.ble.bleMac, BT_ADDR_LEN);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, ret, DISC_BLE, "convert ble mac to string fail");
    errno_t retMem = memset_s(foundInfo->addr[0].info.ble.bleMac, BT_MAC_LEN, 0, BT_MAC_LEN);
    DISC_CHECK_AND_RETURN_RET_LOGE(retMem == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memset ble mac fail");
    retMem = memcpy_s(foundInfo->addr[0].info.ble.bleMac, BT_MAC_LEN, bleMac, BT_MAC_LEN);
    DISC_CHECK_AND_RETURN_RET_LOGE(retMem == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memcopy ble mac fail");
    return SOFTBUS_OK;
}

static int32_t RangeDevice(DeviceInfo *device, char rssi, int8_t power)
{
    int32_t range = -1;
    if (power != SOFTBUS_ILLEGAL_BLE_POWER) {
        SoftBusRangeParam param = {
            .rssi = *(signed char *)(&rssi),
            .power = power,
            .identity = {0}
        };
        errno_t retMem = memcpy_s(param.identity, SOFTBUS_DEV_IDENTITY_LEN,
            device->addr[0].info.ble.bleMac, BT_MAC_LEN);
        DISC_CHECK_AND_RETURN_RET_LOGE(retMem == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memcpy fail");

        int ret = SoftBusBleRangePacked(&param, &range);
        if (ret != SOFTBUS_OK) {
            DISC_LOGE(DISC_BLE, "range device fail, ret=%{public}d", ret);
            range = -1;
            // range failed should report device continually
        }
    }
    device->range = range;
    return SOFTBUS_OK;
}

static bool ReportOnDeviceFoundNonPacket(DeviceInfo *foundInfo, InnerDeviceInfoAddtions *add)
{
    uint32_t tempCap = 0;
    DeConvertBitMap(&tempCap, foundInfo->capabilityBitmap, foundInfo->capabilityBitmapNum);
    DISC_CHECK_AND_RETURN_RET_LOGE(tempCap != 0, false, DISC_BLE,
        "unsupported ble capability. capabilityBitmap=%{public}d", foundInfo->capabilityBitmap[0]);
    foundInfo->capabilityBitmap[0] = 0;
    foundInfo->capabilityBitmapNum = 1;
    for (uint32_t i = 0; i < CAPABILITY_MAX_BITNUM; i++) {
        if ((tempCap & (1U << i)) == 0) {
            continue;
        }
        foundInfo->capabilityBitmap[0] = 1U << i;
        g_discBleInnerCb->OnDeviceFound(foundInfo, add);
    }
    return true;
}

static void ProcessDisNonPacket(const BroadcastReportInfo *reportInfo, char rssi, DeviceInfo *foundInfo)
{
    static uint32_t callCount = 0;
    DeviceWrapper device = {
        .info = foundInfo,
        .power = SOFTBUS_ILLEGAL_BLE_POWER
    };
    int32_t ret = GetDeviceInfoFromDisAdvData(&device, (uint8_t *)reportInfo, sizeof(BroadcastReportInfo));
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "GetDeviceInfoFromDisAdvData fail, ret=%{public}d", ret);
    (void)SoftBusMutexLock(&g_bleInfoLock);
    uint32_t subscribeCap = g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].capBitMap[0] |
                            g_bleInfoManager[BLE_SUBSCRIBE | BLE_PASSIVE].capBitMap[0];
    if (subscribeCap & (uint32_t)(foundInfo->capabilityBitmap[0] == 0x0)) {
        DISC_LOGE(DISC_BLE, "capbitmap mismatch");
        (void)SoftBusMutexUnlock(&g_bleInfoLock);
        return;
    }
    foundInfo->capabilityBitmap[0] = subscribeCap & foundInfo->capabilityBitmap[0];
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    ret = ConvertBleAddr(foundInfo);
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "convert ble address fail, ret=%{public}d", ret);
    ret = RangeDevice(foundInfo, rssi, device.power);
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "range device fail, ret=%{public}d", ret);

    InnerDeviceInfoAddtions add;
    add.medium = BLE;

    if (ProcessHashAccount(foundInfo)) {
        char *anonyLocalBleMac = NULL;
        Anonymize(foundInfo->addr[0].info.ble.bleMac, &anonyLocalBleMac);
        DISC_LOGI(DISC_BLE, "start report found device, addrNum=%{public}u, addr[0].type=%{public}u,"
            "capabilityBitmap=%{public}u, bleMac=%{public}s, callCount=%{public}u", foundInfo->addrNum,
            foundInfo->addr[0].type, foundInfo->capabilityBitmap[0], AnonymizeWrapper(anonyLocalBleMac), callCount++);
        AnonymizeFree(anonyLocalBleMac);
        if (!ReportOnDeviceFoundNonPacket(foundInfo, &add)) {
            return;
        }
        SoftbusRecordDiscBleRssi(*(signed char *)(&rssi));
    }
}

static void ProcessDistributePacket(const BroadcastReportInfo *reportInfo)
{
    uint32_t advLen = reportInfo->packet.bcData.payloadLen;
    uint8_t *advData = reportInfo->packet.bcData.payload;
    DeviceInfo foundInfo;

    DISC_CHECK_AND_RETURN_LOGE(advData != NULL && advLen > POS_BUSINESS_EXTENSION,
        DISC_BLE, "scan report data null, len=%{public}d", advLen);
    (void)memset_s(&foundInfo, sizeof(foundInfo), 0, sizeof(foundInfo));
    foundInfo.addrNum = 1;
    foundInfo.addr[0].type = CONNECTION_ADDR_BLE;
    errno_t retMem = memcpy_s(foundInfo.addr[0].info.ble.bleMac, BT_ADDR_LEN, reportInfo->addr.addr, BC_ADDR_MAC_LEN);
    DISC_CHECK_AND_RETURN_LOGE(retMem == EOK, DISC_BLE, "memcpy_s fail");
    if ((advData[POS_BUSINESS_EXTENSION] & BIT_HEART_BIT) != 0) {
        return;
    }
    if ((advData[POS_BUSINESS_EXTENSION] & BIT_CON) != 0) {
        ProcessDisConPacket(reportInfo, &foundInfo);
    } else {
        ProcessDisNonPacket(reportInfo, reportInfo->rssi, &foundInfo);
    }
}

static void AccumulateBleScanNum(uint32_t capabilityBitmap)
{
    uint32_t tempCap = 0;
    DeConvertBitMap(&tempCap, &capabilityBitmap, 1);
    if (tempCap & 1 << CASTPLUS_CAPABILITY_BITMAP) {
        g_bleScanExtra[SCAN_CAST_EVENT].scanCount++;
    }
    if (tempCap & 1 << DVKIT_CAPABILITY_BITMAP) {
        g_bleScanExtra[SCAN_DVKIT_EVENT].scanCount++;
    }
    if (tempCap & 1 << OSD_CAPABILITY_BITMAP) {
        g_bleScanExtra[SCAN_OSD_EVENT].scanCount++;
    }
}

static void BleScanResultCallback(int listenerId, const BroadcastReportInfo *reportInfo)
{
    (void)listenerId;
    DISC_CHECK_AND_RETURN_LOGE(listenerId == g_bleListener.scanListenerId, DISC_BLE, "listenerId not match");
    DISC_CHECK_AND_RETURN_LOGE(reportInfo != NULL, DISC_BLE, "scan result is null");
    DISC_CHECK_AND_RETURN_LOGD(ScanFilter(reportInfo) == SOFTBUS_OK, DISC_BLE, "scan filter fail");

    uint8_t *advData = reportInfo->packet.bcData.payload;
    if ((reportInfo->packet.bcData.id == SERVICE_UUID) && (advData[POS_BUSINESS] == DISTRIBUTE_BUSINESS)) {
        SignalingMsgPrint("ble adv rcv", advData, reportInfo->packet.bcData.payloadLen, DISC_BLE);
        ProcessDistributePacket(reportInfo);
        AccumulateBleScanNum((uint32_t)advData[POS_CAPABILITY]);
    } else {
        DISC_LOGI(DISC_BLE, "ignore other business");
    }
}

static void BleOnScanStart(int listenerId, int status)
{
    DISC_CHECK_AND_RETURN_LOGE(listenerId == g_bleListener.scanListenerId, DISC_BLE,
        "unexpect scan start cb, localId=%{public}d, comingId=%{public}d", g_bleListener.scanListenerId, listenerId);
    DISC_CHECK_AND_RETURN_LOGE(status == SOFTBUS_BT_STATUS_SUCCESS, DISC_BLE,
        "unexpect scan start cb, status=%{public}d", status);
    DISC_LOGD(DISC_BLE, "BleOnScanStart");
    g_isScanning = true;
}

static void BleOnScanStop(int listenerId, int status)
{
    DISC_CHECK_AND_RETURN_LOGE(listenerId == g_bleListener.scanListenerId, DISC_BLE,
        "unexpect scan stop cb, localId=%{public}d, comingId=%{public}d", g_bleListener.scanListenerId, listenerId);
    DISC_CHECK_AND_RETURN_LOGE(status == SOFTBUS_BT_STATUS_SUCCESS, DISC_BLE,
        "unexpect scan stop cb, status=%{public}d", status);
    DISC_LOGD(DISC_BLE, "BleOnScanStop");
    g_isScanning = false;
}

static void BtOnStateChanged(int32_t listenerId, int32_t state)
{
    DiscEventExtra extra = { 0 };
    DiscEventExtraInit(&extra);
    extra.bleTurnState = state;
    DISC_EVENT(EVENT_SCENE_BLE, EVENT_STAGE_STATE_TURN, extra);
    (void)listenerId;
    SoftBusMessage *msg = NULL;
    switch (state) {
        case SOFTBUS_BLE_STATE_TURN_ON:
            DISC_LOGI(DISC_CONTROL, "ble turn on");
            msg = CreateBleHandlerMsg(RECOVERY, 0, 0, NULL);
            break;
        case SOFTBUS_BLE_STATE_TURN_OFF:
            DISC_LOGI(DISC_CONTROL, "ble turn off");
            msg = CreateBleHandlerMsg(TURN_OFF, 0, 0, NULL);
            break;
        case SOFTBUS_BR_STATE_TURN_ON:
            DISC_LOGI(DISC_CONTROL, "br turn on");
            msg = CreateBleHandlerMsg(BR_STATE_CHANGED, SOFTBUS_BR_STATE_TURN_ON, 0, NULL);
            break;
        case SOFTBUS_BR_STATE_TURN_OFF:
            DISC_LOGI(DISC_CONTROL, "br turn off");
            msg = CreateBleHandlerMsg(BR_STATE_CHANGED, SOFTBUS_BR_STATE_TURN_OFF, 0, NULL);
            break;
        default:
            return;
    }
    DISC_CHECK_AND_RETURN_LOGE(msg != NULL, DISC_CONTROL, "create msg fail");
    g_discBleHandler.looper->PostMessage(g_discBleHandler.looper, msg);
}

static BroadcastCallback g_advCallback = {
    .OnStartBroadcastingCallback = BleAdvEnableCallback,
    .OnStopBroadcastingCallback = BleAdvDisableCallback,
    .OnSetBroadcastingCallback = BleAdvDataCallback,
    .OnUpdateBroadcastingCallback = BleAdvUpdateCallback,
};

static ScanCallback g_scanListener = {
    .OnStartScanCallback = BleOnScanStart,
    .OnStopScanCallback = BleOnScanStop,
    .OnReportScanDataCallback = BleScanResultCallback,
};

static SoftBusBtStateListener g_stateChangedListener = {
    .OnBtStateChanged = BtOnStateChanged,
    .OnBtAclStateChanged = NULL,
};

static int32_t GetMaxExchangeFreq(void)
{
    int32_t maxFreq = 0;
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        maxFreq, DISC_BLE, "lock fail");
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        for (uint32_t index = 0; index < BLE_INFO_COUNT; index++) {
            maxFreq = (maxFreq > g_bleInfoManager[index].freq[pos]) ? maxFreq : g_bleInfoManager[index].freq[pos];
        }
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return maxFreq;
}

static bool GetWakeRemote(void)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        false, DISC_BLE, "lock fail");
    bool result = false;
    for (uint32_t index = 0; index < CAPABILITY_MAX_BITNUM; index++) {
        if (g_bleInfoManager[BLE_SUBSCRIBE | BLE_ACTIVE].isWakeRemote[index]) {
            result = true;
            break;
        }
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    return result;
}

static int32_t DiscBleGetCustData(DeviceInfo *info)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        SOFTBUS_LOCK_ERR, DISC_BLE, "lock fail.");
    DiscBleInfo passiveBleInfo = g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE];
    uint32_t pos = 0;
    for (pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        if (CheckCapBitMapExist(CAPABILITY_NUM, passiveBleInfo.capBitMap, pos)) {
            break;
        }
    }
    if (pos >= CAPABILITY_MAX_BITNUM) {
        DISC_LOGD(DISC_BLE, "not find capBitMap");
        (void)SoftBusMutexUnlock(&g_bleInfoLock);
        return SOFTBUS_DISCOVER_BLE_GET_DEVICE_INFO_FAIL;
    }
    cJSON *json = cJSON_ParseWithLength((const char *)passiveBleInfo.capabilityData[pos],
        passiveBleInfo.capDataLen[pos]);
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    DISC_CHECK_AND_RETURN_RET_LOGE(json != NULL, SOFTBUS_PARSE_JSON_ERR, DISC_BLE, "parse cJSON fail");

    char custData[DISC_MAX_CUST_DATA_LEN] = {0};
    if (!GetJsonObjectStringItem(json, g_capabilityMap[CASTPLUS_CAPABILITY_BITMAP].capability, custData,
        DISC_MAX_CUST_DATA_LEN)) {
        DISC_LOGE(DISC_BLE, "GetJsonObjectStringItem custData fail, custData=%{public}s", custData);
        cJSON_Delete(json);
        return SOFTBUS_PARSE_JSON_ERR;
    }
    if (strcpy_s(info->custData, DISC_MAX_CUST_DATA_LEN, custData) != EOK) {
        DISC_LOGE(DISC_BLE, "strcpy_s custData fail");
        cJSON_Delete(json);
        return SOFTBUS_STRCPY_ERR;
    }
    cJSON_Delete(json);
    return SOFTBUS_OK;
}

static int32_t GetConDeviceInfo(DeviceInfo *info)
{
    (void)memset_s(info, sizeof(DeviceInfo), 0x0, sizeof(DeviceInfo));
    uint32_t infoIndex = BLE_SUBSCRIBE | BLE_ACTIVE;
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        SOFTBUS_LOCK_ERR, DISC_BLE, "lock fail");
    if (CheckBitMapEmpty(CAPABILITY_NUM, g_bleInfoManager[infoIndex].capBitMap)) {
        DISC_LOGE(DISC_BLE, "all capbit is zero");
        (void)SoftBusMutexUnlock(&g_bleInfoLock);
        return SOFTBUS_DISCOVER_BLE_GET_DEVICE_INFO_FAIL;
    }
    bool isSameAccount = false;
    bool isWakeRemote = false;
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        isSameAccount = isSameAccount ? isSameAccount : g_bleInfoManager[infoIndex].isSameAccount[pos];
        isWakeRemote = isWakeRemote ? isWakeRemote : g_bleInfoManager[infoIndex].isWakeRemote[pos];
    }
    for (uint32_t pos = 0; pos < CAPABILITY_NUM; pos++) {
        info->capabilityBitmap[pos] = g_bleInfoManager[infoIndex].capBitMap[pos];
    }
    (void)SoftBusMutexUnlock(&g_bleInfoLock);
    if (DiscBleGetDeviceIdHash((uint8_t *)info->devId, DISC_MAX_DEVICE_ID_LEN) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceId fail");
    }
    if (DiscBleGetDeviceName(info->devName, sizeof(info->devName)) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceName fail");
    }
    info->devType = (DeviceType)DiscBleGetDeviceType();
    (void)memset_s(info->accountHash, MAX_ACCOUNT_HASH_LEN, 0x0, MAX_ACCOUNT_HASH_LEN);
    if (isSameAccount) {
        if (!LnnIsDefaultOhosAccount()) {
            DiscBleGetShortUserIdHash((uint8_t *)info->accountHash, SHORT_USER_ID_HASH_LEN);
        } else {
            DISC_LOGW(DISC_BLE, "Account not logged in during same account check");
        }
    }
    return SOFTBUS_OK;
}

static int32_t GetNonDeviceInfo(DeviceInfo *info)
{
    (void)memset_s(info, sizeof(DeviceInfo), 0x0, sizeof(DeviceInfo));
    if (DiscBleGetDeviceIdHash((uint8_t *)info->devId, DISC_MAX_DEVICE_ID_LEN) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceId fail");
    }

    if (DiscBleGetDeviceName(info->devName, sizeof(info->devName)) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceName fail");
    }
    info->devType = (DeviceType)DiscBleGetDeviceType();
    DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_bleInfoLock) == SOFTBUS_OK,
        SOFTBUS_LOCK_ERR, DISC_BLE, "lock fail.");
    DiscBleInfo passiveBleInfo = g_bleInfoManager[BLE_PUBLISH | BLE_PASSIVE];
    DiscBleInfo activeBleInfo = g_bleInfoManager[BLE_PUBLISH | BLE_ACTIVE];
    SoftBusMutexUnlock(&g_bleInfoLock);
    uint32_t passiveCapBitMap[CAPABILITY_NUM] = {0};
    int32_t ret = MatchRecvMessage(passiveBleInfo.capBitMap, passiveCapBitMap, CAPABILITY_NUM);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, SOFTBUS_DISCOVER_BLE_GET_DEVICE_INFO_FAIL,
        DISC_BLE, "MatchRecvMessage fail");
    for (uint32_t pos = 0; pos < CAPABILITY_NUM; pos++) {
        info->capabilityBitmap[pos] = activeBleInfo.capBitMap[pos] | passiveCapBitMap[pos];
    }
    if (DiscBleGetCustData(info) != SOFTBUS_OK) {
        DISC_LOGW(DISC_BLE, "get custData fail");
    }

    int32_t activeCnt = activeBleInfo.rangingRefCnt;
    int32_t passiveCnt = passiveBleInfo.rangingRefCnt;
    info->range = activeCnt + passiveCnt;

    DISC_CHECK_AND_RETURN_RET_LOGE(!CheckBitMapEmpty(CAPABILITY_NUM, info->capabilityBitmap),
        SOFTBUS_DISCOVER_BLE_GET_DEVICE_INFO_FAIL, DISC_BLE, "all capbit is zero");
    return SOFTBUS_OK;
}

static void DestroyBleConfigAdvData(BroadcastPacket *packet)
{
    SoftBusFree(packet->bcData.payload);
    SoftBusFree(packet->rspData.payload);
    packet->bcData.payload = NULL;
    packet->rspData.payload = NULL;
}

static int32_t BuildBleConfigAdvData(BroadcastPacket *packet, const BroadcastData *broadcastData)
{
    if (packet->bcData.payload != NULL || packet->rspData.payload != NULL) {
        DestroyBleConfigAdvData(packet);
    }
    packet->bcData.payload = (uint8_t *)SoftBusCalloc(ADV_DATA_MAX_LEN);
    DISC_CHECK_AND_RETURN_RET_LOGE(packet->bcData.payload != NULL, SOFTBUS_MALLOC_ERR,
        DISC_BLE, "malloc serviceData fail");

    packet->isSupportFlag = true;
    packet->flag = FLAG_AD_DATA;
    packet->bcData.type = BC_DATA_TYPE_SERVICE;
    packet->bcData.id = SERVICE_UUID;
    packet->bcData.payloadLen = (broadcastData->dataLen > ADV_DATA_MAX_LEN) ? ADV_DATA_MAX_LEN :
        broadcastData->dataLen;
    if (memcpy_s(&packet->bcData.payload[0], ADV_DATA_MAX_LEN, broadcastData->data.advData,
        packet->bcData.payloadLen) != EOK) {
        DISC_LOGE(DISC_BLE, "memcpy err");
        SoftBusFree(packet->bcData.payload);
        packet->bcData.payload = NULL;
        return SOFTBUS_MEM_ERR;
    }

    packet->rspData.payloadLen = broadcastData->dataLen - packet->bcData.payloadLen;
    if (packet->rspData.payloadLen == 0) {
        packet->rspData.payload = NULL;
        return SOFTBUS_OK;
    }

    packet->rspData.payload = (uint8_t *)SoftBusCalloc(RESP_DATA_MAX_LEN);
    if (packet->rspData.payload == NULL) {
        DISC_LOGE(DISC_BLE, "malloc fail");
        SoftBusFree(packet->bcData.payload);
        packet->bcData.payload = NULL;
        return SOFTBUS_MALLOC_ERR;
    }
    packet->rspData.type = BC_DATA_TYPE_MANUFACTURER;
    packet->rspData.id = MANU_COMPANY_ID;
    if (memcpy_s(&packet->rspData.payload[0], RESP_DATA_MAX_LEN, broadcastData->data.rspData,
        packet->rspData.payloadLen) != EOK) {
        DISC_LOGE(DISC_BLE, "memcpy err");
        DestroyBleConfigAdvData(packet);
        return SOFTBUS_MEM_ERR;
    }

    DISC_LOGI(DISC_BLE, "packet->rspData.payloadLen=%{public}d", packet->rspData.payloadLen);
    return SOFTBUS_OK;
}

static void AssembleCustData(DeviceInfo *info, BroadcastData *broadcastData)
{
    if ((info->capabilityBitmap[0] & 0x02) == 0) { // CastPlus
        return;
    }
    uint8_t custData[CUST_CAPABILITY_TYPE_LEN + CUST_CAPABILITY_LEN] = {0};
    custData[0] = CAST_PLUS;
    int32_t ret = ConvertHexStringToBytes(&custData[1], CUST_CAPABILITY_LEN, (const char *)info->custData,
        strlen(info->custData));
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE,
        "ConvertHexStringToBytes custData fail, ret=%{public}d", ret);
    (void)AssembleTLV(broadcastData, TLV_TYPE_CUST, (const void *)custData,
        CUST_CAPABILITY_LEN + CUST_CAPABILITY_TYPE_LEN);
}

static void AssembleNonOptionalTlv(DeviceInfo *info, BroadcastData *broadcastData)
{
    DISC_CHECK_AND_RETURN_LOGE(SoftBusMutexLock(&g_recvMessageInfo.lock) == SOFTBUS_OK, DISC_BLE, "lock failed");
    if (g_recvMessageInfo.numNeedBrMac > 0) {
        SoftBusBtAddr addr;
        if (SoftBusGetBrState() == BR_ENABLE && SoftBusGetBtMacAddr(&addr) == SOFTBUS_OK) {
            (void)AssembleTLV(broadcastData, TLV_TYPE_BR_MAC, (const void *)&addr.addr, BT_ADDR_LEN);
        }
    }
    (void)SoftBusMutexUnlock(&g_recvMessageInfo.lock);
#ifdef DISC_COMMUNITY
    if (info->range > 0) {
        int8_t power = SchedulerGetAdvPower(BLE_RANGING_APPROACH);
        if (power != INVALID_ADV_POWER) {
            (void)AssembleTLV(broadcastData, TLV_TYPE_RANGE_POWER, (const void *)&power, RANGE_POWER_TYPE_LEN);
        }
    }
#endif /* DISC_COMMUNITY */
    if (info->custData[0] != 0) {
        AssembleCustData(info, broadcastData);
    }
}

static void AssembleActionTlv(DiscBleAdvertiser *advertiser, BroadcastData *broadcastData)
{
    DISC_CHECK_AND_RETURN_LOGE(advertiser != NULL && broadcastData != NULL, DISC_BLE, "invalid param");
    if (advertiser->action.channelId == 0) {
        return;
    }
    uint8_t action[ACTION_MAC_SIZE + ACTION_CHANNEL_SIZE] = { 0 };
    action[0] = advertiser->action.channelId;
    errno_t ret = memcpy_s(action + ACTION_CHANNEL_SIZE, ACTION_MAC_SIZE, advertiser->action.wifiMac, ACTION_MAC_SIZE);
    DISC_CHECK_AND_RETURN_LOGE(ret == EOK, DISC_BLE, "memcpy action fail");
    (void)AssembleTLV(broadcastData, TLV_TYPE_ACTION, action, ACTION_MAC_SIZE + ACTION_CHANNEL_SIZE);
}

static int32_t AssembleBroadcastData(DeviceInfo *info, int32_t advId, BroadcastData *broadcastData)
{
    bool isWakeRemote = GetWakeRemote();
    errno_t retMem = memset_s(broadcastData->data.data, BROADCAST_MAX_LEN, 0x0, BROADCAST_MAX_LEN);
    DISC_CHECK_AND_RETURN_RET_LOGE(retMem == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memset fail");
    broadcastData->data.data[POS_VERSION] = BLE_VERSION & BYTE_MASK;
    broadcastData->data.data[POS_BUSINESS] = DISTRIBUTE_BUSINESS & BYTE_MASK;
    broadcastData->data.data[POS_BUSINESS_EXTENSION] = BIT_CUST_DATA_TYPE;
    if (advId == CON_ADV_ID) {
        broadcastData->data.data[POS_BUSINESS_EXTENSION] |= BIT_CON;
        if (isWakeRemote) {
            broadcastData->data.data[POS_BUSINESS_EXTENSION] |= BIT_WAKE_UP;
        }
        retMem = memcpy_s(&broadcastData->data.data[POS_USER_ID_HASH], SHORT_USER_ID_HASH_LEN,
            info->accountHash, SHORT_USER_ID_HASH_LEN);
        DISC_CHECK_AND_RETURN_RET_LOGE(retMem == EOK, SOFTBUS_MEM_ERR, DISC_BLE, "memcpy fail");
    } else {
        DiscBleGetShortUserIdHash(&broadcastData->data.data[POS_USER_ID_HASH], SHORT_USER_ID_HASH_LEN);
    }
    broadcastData->data.data[POS_CAPABILITY] = info->capabilityBitmap[0] & BYTE_MASK;
    broadcastData->data.data[POS_CAPABILITY_EXTENSION] = 0x0;
    broadcastData->dataLen = POS_TLV;
    return SOFTBUS_OK;
}

static void AssembleDeviceNameWithPending(DeviceInfo *info, BroadcastData *broadcastData, int32_t advId)
{
    uint32_t remainLen = BROADCAST_MAX_LEN - broadcastData->dataLen - 1;
    uint32_t validLen = (strlen(info->devName) + 1 > remainLen) ? remainLen : strlen(info->devName) + 1;
    char deviceName[DISC_MAX_DEVICE_NAME_LEN] = {0};
    if (DiscBleGetDeviceName(deviceName, validLen) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceName fail");
    }
    uint32_t deviceNameLen = strlen(deviceName) + 1;
    if (validLen + broadcastData->dataLen <= ADV_DATA_MAX_LEN &&
        deviceNameLen != DISC_MAX_DEVICE_NAME_LEN &&
        !atomic_load_explicit(&(g_bleAdvertiser[advId].isRspDataEmpty), memory_order_acquire)) {
        deviceNameLen += remainLen - RESP_DATA_MAX_LEN - validLen + 1;
        atomic_store_explicit(&(g_bleAdvertiser[advId].isRspDataEmpty), false, memory_order_release);
    }
    (void)AssembleTLV(broadcastData, TLV_TYPE_DEVICE_NAME, (const void *)deviceName, deviceNameLen);
}

static int32_t GetBroadcastData(DiscBleAdvertiser *advertiser, int32_t advId, BroadcastData *broadcastData)
{
    DISC_CHECK_AND_RETURN_RET_LOGE(advertiser != NULL && broadcastData != NULL,
        SOFTBUS_INVALID_PARAM, DISC_BLE, "invalid param");
    DeviceInfo *info = &advertiser->deviceInfo;
    int32_t ret = AssembleBroadcastData(info, advId, broadcastData);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK,
        ret, DISC_BLE, "assemble broadcast fail, ret=%{public}d", ret);
    char deviceIdHash[SHORT_DEVICE_ID_HASH_LENGTH + 1] = {0};
    if (DiscBleGetDeviceIdHash((uint8_t *)deviceIdHash, SHORT_DEVICE_ID_HASH_LENGTH + 1) != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "get deviceId Hash fail");
    }
    (void)AssembleTLV(broadcastData, TLV_TYPE_DEVICE_ID_HASH, (const void *)deviceIdHash,
        SHORT_DEVICE_ID_HASH_LENGTH);
    uint16_t devType = info->devType;
    uint8_t sendDevType[DEVICE_TYPE_LEN] = {0};
    uint32_t devTypeLen = 1;
    sendDevType[0] = devType & DEVICE_TYPE_MASK;
    if (devType >= (1 << ONE_BYTE_LENGTH)) {
        sendDevType[1] = (devType >> ONE_BYTE_LENGTH) & DEVICE_TYPE_MASK;
        devTypeLen++;
    }
    (void)AssembleTLV(broadcastData, TLV_TYPE_DEVICE_TYPE, (const void *)sendDevType, devTypeLen);
    if (advId == NON_ADV_ID) {
        AssembleNonOptionalTlv(info, broadcastData);
    } else if (advId == CON_ADV_ID) {
        // failed ignore
        DistGetActionParamPacked(&advertiser->action);
        AssembleActionTlv(advertiser, broadcastData);
    }
    // The issue where an empty B package cannot be updated due to chip avoidance is resolved.
    // Therefore, when an empty B package needs to be updated, the device name is added to the B package.
    AssembleDeviceNameWithPending(info, broadcastData, advId);

    DISC_LOGD(DISC_BLE, "broadcastData->dataLen=%{public}d", broadcastData->dataLen);
    return SOFTBUS_OK;
}

static void BuildAdvParam(BroadcastParam *advParam)
{
    advParam->minInterval = ADV_INTERNAL;
    advParam->maxInterval = ADV_INTERNAL;
    advParam->advType = SOFTBUS_BC_ADV_IND;
    advParam->ownAddrType = SOFTBUS_BC_PUBLIC_DEVICE_ADDRESS;
    advParam->peerAddrType = SOFTBUS_BC_PUBLIC_DEVICE_ADDRESS;
    advParam->channelMap = BLE_CHANNLE_MAP;
    advParam->txPower = BLE_ADV_TX_POWER_DEFAULT;
    advParam->businessType = BLE_RANGING_APPROACH;
    (void)memset_s(advParam->localAddr.addr, BC_ADDR_MAC_LEN, 0, BC_ADDR_MAC_LEN);
}

static void DfxRecordAdevertiserEnd(int32_t adv, int32_t reason)
{
    DiscEventExtra extra = { 0 };
    DiscEventExtraInit(&extra);
    extra.discType = BLE + 1;
    extra.broadcastType = adv + 1;
    extra.errcode = reason;
    extra.result = (reason == SOFTBUS_OK) ? EVENT_STAGE_RESULT_OK : EVENT_STAGE_RESULT_FAILED;
    DISC_EVENT(EVENT_SCENE_BLE, EVENT_STAGE_BROADCAST, extra);
}

static void BleEventExtraInit(void)
{
    for (int32_t i = 0; i < MAX_DISC_EVENT; i++) {
        g_bleDiscExtra[i].discType = BLE + 1;
        g_bleDiscExtra[i].minInterval = ADV_INTERNAL;
        g_bleDiscExtra[i].maxInterval = ADV_INTERNAL;
    }
    for (int32_t i = 0; i < MAX_SCAN_EVENT; i++) {
        g_bleScanExtra[i].scanType = BLE + 1;
    }

    g_bleDiscExtra[CAST_EVENT_CON].broadcastType = CON_ADV_ID + 1;
    g_bleDiscExtra[CAST_EVENT_CON].capabilityBit = CASTPLUS_CAPABILITY_BITMAP;
    g_bleDiscExtra[CAST_EVENT_NON].broadcastType = NON_ADV_ID + 1;
    g_bleDiscExtra[CAST_EVENT_NON].capabilityBit = CASTPLUS_CAPABILITY_BITMAP;
    g_bleDiscExtra[OSD_EVENT_CON].broadcastType = CON_ADV_ID + 1;
    g_bleDiscExtra[OSD_EVENT_CON].capabilityBit = OSD_CAPABILITY_BITMAP;
    g_bleDiscExtra[OSD_EVENT_NON].broadcastType = NON_ADV_ID + 1;
    g_bleDiscExtra[OSD_EVENT_NON].capabilityBit = OSD_CAPABILITY_BITMAP;
    g_bleDiscExtra[DVKIT_EVENT_CON].broadcastType = CON_ADV_ID + 1;
    g_bleDiscExtra[DVKIT_EVENT_CON].capabilityBit = DVKIT_CAPABILITY_BITMAP;
    g_bleDiscExtra[DVKIT_EVENT_NON].broadcastType = NON_ADV_ID + 1;
    g_bleDiscExtra[DVKIT_EVENT_NON].capabilityBit = DVKIT_CAPABILITY_BITMAP;
    g_bleScanExtra[SCAN_CAST_EVENT].capabilityBit = CASTPLUS_CAPABILITY_BITMAP;
    g_bleScanExtra[SCAN_DVKIT_EVENT].capabilityBit = DVKIT_CAPABILITY_BITMAP;
    g_bleScanExtra[SCAN_OSD_EVENT].capabilityBit = OSD_CAPABILITY_BITMAP;
}

static void ClearDiscEventExtra(int32_t index)
{
    for (int32_t i = 0; i < index; i++) {
        g_bleDiscExtra[i].successCnt = 0;
        g_bleDiscExtra[i].failCnt = 0;
        g_bleDiscExtra[i].costTime = 0;
    }
}

static void ClearScanEventExtra(int32_t index)
{
    for (int32_t i = 0; i < index; i++) {
        g_bleScanExtra[i].scanCount = 0;
    }
}

static void DfxDelayRecord(const SoftBusMessage *msg)
{
    BroadcastDiscEvent(EVENT_SCENE_BLE, EVENT_STAGE_BLE_PROCESS, g_bleDiscExtra, MAX_DISC_EVENT);
    BroadcastScanEvent(EVENT_SCENE_BLE, EVENT_STAGE_BLE_PROCESS, g_bleScanExtra, MAX_SCAN_EVENT);
    ClearDiscEventExtra(MAX_DISC_EVENT);
    ClearScanEventExtra(MAX_SCAN_EVENT);

    SoftBusMessage *dfxmsg = CreateBleHandlerMsg(DFX_DELAY_RECORD, 0, 0, NULL);
    if (dfxmsg == NULL) {
        DISC_LOGE(DISC_BLE, "create msg fail");
    }
    g_discBleHandler.looper->PostMessageDelay(g_discBleHandler.looper, dfxmsg, DELAY_TIME_DEFAULT);
}

static void CalcCount(int32_t adv, uint32_t capabilityBitmap, bool result)
{
    uint32_t tempCap = 0;
    DeConvertBitMap(&tempCap, &capabilityBitmap, 1);
    if (adv == CON_ADV_ID) {
        if (tempCap & 1 << CASTPLUS_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[CAST_EVENT_CON].successCnt++ : g_bleDiscExtra[CAST_EVENT_CON].failCnt++;
        }
        if (tempCap & 1 << OSD_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[OSD_EVENT_CON].successCnt++ : g_bleDiscExtra[OSD_EVENT_CON].failCnt++;
        }
        if (tempCap & 1 << DVKIT_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[DVKIT_EVENT_CON].successCnt++ : g_bleDiscExtra[DVKIT_EVENT_CON].failCnt++;
        }
    }
    if (adv == NON_ADV_ID) {
        if (tempCap & 1 << CASTPLUS_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[CAST_EVENT_NON].successCnt++ : g_bleDiscExtra[CAST_EVENT_NON].failCnt++;
        }
        if (tempCap & 1 << OSD_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[OSD_EVENT_NON].successCnt++ : g_bleDiscExtra[OSD_EVENT_NON].failCnt++;
        }
        if (tempCap & 1 << DVKIT_CAPABILITY_BITMAP) {
            result ? g_bleDiscExtra[DVKIT_EVENT_NON].successCnt++ : g_bleDiscExtra[DVKIT_EVENT_NON].failCnt++;
        }
    }
}

static void CalcDurationTime(int32_t adv, uint32_t capabilityBitmap)
{
    uint32_t tempCap = 0;
    DeConvertBitMap(&tempCap, &capabilityBitmap, 1);
    uint64_t stamptime = SoftBusGetSysTimeMs();

    const uint32_t event[] = {
        adv == CON_ADV_ID ? CAST_EVENT_CON : CAST_EVENT_NON,
        adv == CON_ADV_ID ? OSD_EVENT_CON : OSD_EVENT_NON,
        adv == CON_ADV_ID ? DVKIT_EVENT_CON : DVKIT_EVENT_NON
    };

    if ((tempCap & (1 << CASTPLUS_CAPABILITY_BITMAP)) && g_bleDiscExtra[event[CAST_EVENT]].isOn == 0) {
        g_bleDiscExtra[event[CAST_EVENT]].startTime = stamptime;
        g_bleDiscExtra[event[CAST_EVENT]].isOn = 1;
    } else if (((tempCap & 1 << CASTPLUS_CAPABILITY_BITMAP) == 0) && g_bleDiscExtra[event[CAST_EVENT]].isOn == 1) {
        g_bleDiscExtra[event[CAST_EVENT]].stopTime = stamptime;
        g_bleDiscExtra[event[CAST_EVENT]].isOn = 0;
        g_bleDiscExtra[event[CAST_EVENT]].costTime +=
            (g_bleDiscExtra[event[CAST_EVENT]].stopTime - g_bleDiscExtra[event[CAST_EVENT]].startTime);
    }

    if ((tempCap & (1 << OSD_CAPABILITY_BITMAP)) && g_bleDiscExtra[event[OSD_EVENT]].isOn == 0) {
        g_bleDiscExtra[event[OSD_EVENT]].startTime = stamptime;
        g_bleDiscExtra[event[OSD_EVENT]].isOn = 1;
    } else if (((tempCap & 1 << OSD_CAPABILITY_BITMAP) == 0) && g_bleDiscExtra[event[OSD_EVENT]].isOn == 1) {
        g_bleDiscExtra[event[OSD_EVENT]].stopTime = stamptime;
        g_bleDiscExtra[event[OSD_EVENT]].isOn = 0;
        g_bleDiscExtra[event[OSD_EVENT]].costTime +=
            (g_bleDiscExtra[event[OSD_EVENT]].stopTime - g_bleDiscExtra[event[OSD_EVENT]].startTime);
    }

    if ((tempCap & (1 << DVKIT_CAPABILITY_BITMAP)) && g_bleDiscExtra[event[DVKIT_EVENT]].isOn == 0) {
        g_bleDiscExtra[event[DVKIT_EVENT]].startTime = stamptime;
        g_bleDiscExtra[event[DVKIT_EVENT]].isOn = 1;
    } else if (((tempCap & 1 << DVKIT_CAPABILITY_BITMAP) == 0) && g_bleDiscExtra[event[DVKIT_EVENT]].isOn == 1) {
        g_bleDiscExtra[event[DVKIT_EVENT]].stopTime = stamptime;
        g_bleDiscExtra[event[DVKIT_EVENT]].isOn = 0;
        g_bleDiscExtra[event[DVKIT_EVENT]].costTime +=
            (g_bleDiscExtra[event[DVKIT_EVENT]].stopTime - g_bleDiscExtra[event[DVKIT_EVENT]].startTime);
    }
}

static void updateIsRspDataEmpty(uint16_t payloadLen, int32_t adv)
{
    if (payloadLen == 0) {
        atomic_store_explicit(&(g_bleAdvertiser[adv].isRspDataEmpty), true, memory_order_release);
    } else {
        atomic_store_explicit(&(g_bleAdvertiser[adv].isRspDataEmpty), false, memory_order_release);
    }
}

static int32_t StartAdvertiser(int32_t adv)
{
    DISC_LOGD(DISC_BLE, "enter");
    DiscBleAdvertiser *advertiser = &g_bleAdvertiser[adv];
    if (advertiser->isAdvertising) {
        if (GetNeedUpdateAdvertiser(adv)) {
            DISC_LOGI(DISC_BLE, "advertising need update");
            return UpdateAdvertiser(adv);
        } else {
            DISC_LOGI(DISC_BLE, "advertising no need update");
            return SOFTBUS_OK;
        }
    }
    int32_t ret = advertiser->GetDeviceInfo(&advertiser->deviceInfo);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, StopAdvertiser(adv),
        DISC_BLE, "advertiser GetConDeviceInfo fail. adv=%{public}d", adv);
    BroadcastData broadcastData;
    (void)memset_s(&broadcastData, sizeof(BroadcastData), 0, sizeof(BroadcastData));
    ret = GetBroadcastData(advertiser, adv, &broadcastData);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, SOFTBUS_DISCOVER_BLE_GET_BROADCAST_DATA_FAIL,
        DISC_BLE, "get broadcast data fail");
    BroadcastPacket packet = {};
    ret = BuildBleConfigAdvData(&packet, &broadcastData);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, SOFTBUS_DISCOVER_BLE_BUILD_CONFIG_ADV_DATA_FAIL,
        DISC_BLE, "BuildBleConfigAdvData fail, ret=%{public}d", ret);
    (void)updateIsRspDataEmpty(packet.rspData.payloadLen, adv);
    BroadcastParam advParam = {};
    BuildAdvParam(&advParam);

    SignalingMsgPrint("ble adv send", (uint8_t *)packet.bcData.payload, (uint8_t)packet.bcData.payloadLen,
        DISC_BLE);
    BroadcastContentType contentType = (adv == CON_ADV_ID) ? BC_TYPE_DISTRIB_CON : BC_TYPE_DISTRIB_NON;
    ret = SchedulerStartBroadcast(advertiser->channel, contentType, &advParam, &packet);
    if (ret != SOFTBUS_OK) {
        DfxRecordAdevertiserEnd(adv, ret);
        CalcCount(adv, advertiser->deviceInfo.capabilityBitmap[0], false);
        DestroyBleConfigAdvData(&packet);
        DISC_LOGE(DISC_BLE, "start adv fail, adv=%{public}d", adv);
        return SOFTBUS_DISCOVER_BLE_START_BROADCAST_FAIL;
    }
    CalcCount(adv, advertiser->deviceInfo.capabilityBitmap[0], true);
    CalcDurationTime(adv, advertiser->deviceInfo.capabilityBitmap[0]);
    DfxRecordAdevertiserEnd(adv, SOFTBUS_OK);
    UpdateInfoManager(adv, false);
    DestroyBleConfigAdvData(&packet);
    return SOFTBUS_OK;
}

static int32_t StopAdvertiser(int32_t adv)
{
    DiscBleAdvertiser *advertiser = &g_bleAdvertiser[adv];
    if (!advertiser->isAdvertising) {
        DISC_LOGI(DISC_BLE, "advertiser adv is already stopped. adv=%{public}d", adv);
        return SOFTBUS_OK;
    }
    int32_t ret = SchedulerStopBroadcast(advertiser->channel);
    if (ret != SOFTBUS_OK) {
        DISC_LOGE(DISC_BLE, "stop advertiser fail. advId=%{public}d, ret=%{public}d", adv, ret);
    }
    if (adv == NON_ADV_ID) {
        DISC_CHECK_AND_RETURN_RET_LOGE(SoftBusMutexLock(&g_recvMessageInfo.lock) == SOFTBUS_OK,
            SOFTBUS_LOCK_ERR, DISC_BLE, "Lock fail");
        ClearRecvMessage();
        (void)SoftBusMutexUnlock(&g_recvMessageInfo.lock);
    }
    return SOFTBUS_OK;
}

static int32_t UpdateAdvertiser(int32_t adv)
{
    DiscBleAdvertiser *advertiser = &g_bleAdvertiser[adv];
    int32_t ret = advertiser->GetDeviceInfo(&advertiser->deviceInfo);
    if (ret != SOFTBUS_OK) {
        CalcDurationTime(adv, advertiser->deviceInfo.capabilityBitmap[0]);
        DISC_LOGE(DISC_BLE, "advertiser adv GetConDeviceInfo fail. adv=%{public}d", adv);
        StopAdvertiser(adv);
    }
    BroadcastData broadcastData = {};
    ret = GetBroadcastData(advertiser, adv, &broadcastData);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK,  SOFTBUS_DISCOVER_BLE_GET_BROADCAST_DATA_FAIL,
        DISC_BLE, "GetBroadcastData fail, ret=%{public}d", ret);
    BroadcastPacket packet = {};
    ret = BuildBleConfigAdvData(&packet, &broadcastData);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK, SOFTBUS_DISCOVER_BLE_BUILD_CONFIG_ADV_DATA_FAIL,
        DISC_BLE, "BuildBleConfigAdvData fail, ret=%{public}d", ret);
    (void)updateIsRspDataEmpty(packet.rspData.payloadLen, adv);
    BroadcastParam advParam = {0};
    BuildAdvParam(&advParam);
    ret = SchedulerUpdateBroadcast(advertiser->channel, &advParam, &packet);
    if (ret != SOFTBUS_OK) {
        CalcCount(adv, advertiser->deviceInfo.capabilityBitmap[0], false);
        DestroyBleConfigAdvData(&packet);
        DISC_LOGE(DISC_BLE, "UpdateAdv fail, ret=%{public}d", ret);
        return SOFTBUS_DISCOVER_BLE_START_BROADCAST_FAIL;
    }
    CalcCount(adv, advertiser->deviceInfo.capabilityBitmap[0] - g_bleOldCap, true);
    CalcDurationTime(adv, advertiser->deviceInfo.capabilityBitmap[0]);
    UpdateInfoManager(adv, false);
    DestroyBleConfigAdvData(&packet);
    return SOFTBUS_OK;
}

static void DiscOnHmlEnable(void)
{
    SoftBusMessage *msg = CreateBleHandlerMsg(UPDATE_CON_ADV, 0, 0, NULL);
    DISC_CHECK_AND_RETURN_LOGE(msg != NULL, DISC_BLE, "CreateBleHandlerMsg fail");
    g_discBleHandler.looper->PostMessage(g_discBleHandler.looper, msg);
}

static int32_t DiscUpdateBleAdv(void)
{
    SoftBusMessage *msg = CreateBleHandlerMsg(UPDATE_CON_ADV, 0, 0, NULL);
    DISC_CHECK_AND_RETURN_RET_LOGE(msg != NULL, SOFTBUS_MALLOC_ERR, DISC_BLE, "CreateBleHandlerMsg fail");
    g_discBleHandler.looper->PostMessage(g_discBleHandler.looper, msg);
    return SOFTBUS_OK;
}

static void InitScanner(void)
{
    g_isScanning = false;
}

static int32_t GetScannerParam(int32_t freq, BcScanParams *scanParam)
{
    scanParam->scanInterval = (uint16_t)g_scanTable[freq].scanInterval;
    scanParam->scanWindow = (uint16_t)g_scanTable[freq].scanWindow;
    scanParam->scanType = SOFTBUS_BC_SCAN_TYPE_ACTIVE;
    scanParam->scanPhy = SOFTBUS_BC_SCAN_PHY_1M;
    scanParam->scanFilterPolicy = SOFTBUS_BC_SCAN_FILTER_POLICY_ACCEPT_ALL;
    return SOFTBUS_OK;
}

static void DfxRecordScanEnd(int32_t reason)
{
    DiscEventExtra extra = { 0 };
    DiscEventExtraInit(&extra);
    extra.scanType = BLE + 1;
    extra.errcode = reason;
    extra.result = (reason == SOFTBUS_OK) ? EVENT_STAGE_RESULT_OK : EVENT_STAGE_RESULT_FAILED;
    DISC_EVENT(EVENT_SCENE_BLE, EVENT_STAGE_SCAN, extra);
}

static void UpdateScannerFilter(bool isStopScan)
{
    if (isStopScan) {
        int32_t ret = SchedulerStopScan(g_bleListener.scanListenerId);
        DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "StopScanner fail, ret=%{public}d", ret);
    }
    DiscBleSetScanFilter(g_bleListener.scanListenerId);
}

static void StartScaner()
{
    if (!CheckScanner()) {
        DISC_LOGD(DISC_BLE, "no need to start scanner");
        (void)StopScaner();
        return;
    }

    if (g_isScanning) {
        if (GetNeedUpdateScanner()) {
            UpdateScannerFilter(true);
        } else {
            DISC_LOGI(DISC_BLE, "scanner already start, no need start again");
            return;
        }
    } else {
        if (GetNeedUpdateScanner()) {
            UpdateScannerFilter(false);
        } else {
            DISC_LOGI(DISC_BLE, "no need update filter, start scan"); // when bt turn on or off
        }
    }

    BcScanParams scanParam;
    int32_t maxFreq = GetMaxExchangeFreq();
    int32_t ret = GetScannerParam(maxFreq, &scanParam);
    DISC_CHECK_AND_RETURN_LOGE(ret == SOFTBUS_OK, DISC_BLE, "GetScannerParam fail");
    ret = SchedulerStartScan(g_bleListener.scanListenerId, &scanParam);
    if (ret != SOFTBUS_OK) {
        DfxRecordScanEnd(ret);
        DISC_LOGE(DISC_BLE, "start scan fail");
        return;
    }
    UpdateScannerInfoManager(true);
    DfxRecordScanEnd(SOFTBUS_OK);
    DISC_LOGD(DISC_BLE, "StartScanner success");
}

static int32_t StopScaner(void)
{
    if (!g_isScanning) {
        DISC_LOGI(DISC_BLE, "already stop scanning");
        return SOFTBUS_OK;
    }
    int32_t ret = SchedulerStopScan(g_bleListener.scanListenerId);
    DISC_CHECK_AND_RETURN_RET_LOGE(ret == SOFTBUS_OK,
        SOFTBUS_DISCOVER_BLE_END_SCAN_FAIL, DISC_BLE, "StopScaner fail, ret=%{public}d", ret);
    DISC_LOGD(DISC_BLE, "success");
    return SOFTBUS_OK;
}

static void GetBleOption(BleOption *bleOption, const DiscBleOption *option)
{
    if (option->publishOption != NULL) {
        bleOption->optionCapBitMap[0] = (uint32_t)ConvertCapBitMap(option->publishOption->capabilityBitmap[0]);
        bleOption->custDataLen = option->publishOption->dataLen;
        bleOption->custData = option->publishOption->capabilityData;
        bleOption->isSameAccount = false;
        bleOption->isWakeRemote = false;
        bleOption->freq = (uint32_t)(option->publishOption->freq);
        bleOption->ranging = option->publishOption->ranging;
    } else {
        bleOption->optionCapBitMap[0] = (uint32_t)ConvertCapBitMap(option->subscribeOption->capabilityBitmap[0]);
        bleOption->custDataLen = option->subscribeOption->dataLen;
        bleOption->custData = option->subscribeOption->capabilityData;
        bleOption->isSameAccount = option->subscribeOption->isSameAccount;
        bleOption->isWakeRemote = option->subscribeOption->isWakeRemote;
        bleOption->freq = (uint32_t)(option->subscribeOption->freq);
        bleOption->ranging = false;
    }
}

static void FreePreparedCapabilityData(uint8_t **newCapData)
{
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        SoftBusFree(newCapData[pos]);
        newCapData[pos] = NULL;
    }
}

static int32_t PrepareCapabilityData(uint8_t **newCapData, const uint32_t *optionCapBitMap,
    const uint8_t *custData, uint32_t custDataLen)
{
    if (custData == NULL) {
        return SOFTBUS_OK;
    }
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        if (!CheckCapBitMapExist(CAPABILITY_NUM, optionCapBitMap, pos)) {
            continue;
        }
        uint8_t *buf = (uint8_t *)SoftBusCalloc(MAX_CAPABILITYDATA_LEN);
        if (buf == NULL) {
            DISC_LOGE(DISC_BLE, "calloc capability data failed, please check memory, pos=%{public}u", pos);
            FreePreparedCapabilityData(newCapData);
            return SOFTBUS_MALLOC_ERR;
        }
        if (memcpy_s(buf, MAX_CAPABILITYDATA_LEN, custData, custDataLen) != EOK) {
            DISC_LOGE(DISC_BLE, "memcpy capability data failed, please check capabilityData, "
                "pos=%{public}u, custDataLen=%{public}u", pos, custDataLen);
            SoftBusFree(buf);
            FreePreparedCapabilityData(newCapData);
            return SOFTBUS_MEM_ERR;
        }
        newCapData[pos] = buf;
    }
    return SOFTBUS_OK;
}

static void CommitCapability(DiscBleInfo *info, const BleOption *bleOption, uint8_t **newCapData)
{
    const uint32_t *optionCapBitMap = bleOption->optionCapBitMap;
    uint32_t custDataLen = bleOption->custDataLen;
    uint32_t freq = bleOption->freq;
    for (uint32_t pos = 0; pos < CAPABILITY_MAX_BITNUM; pos++) {
        if (!CheckCapBitMapExist(CAPABILITY_NUM, optionCapBitMap, pos)) {
            continue;
        }
        if (!CheckCapBitMapExist(CAPABILITY_NUM, info->capBitMap, pos)) {
            SetCapBitMapPos(CAPABILITY_NUM, info->capBitMap, pos);
            info->needUpdate = true;
        }
        info->capCount[pos] += 1;
        info->isSameAccount[pos] = bleOption->isSameAccount;
        info->isWakeRemote[pos] = bleOption->isWakeRemote;
        info->freq[pos] = (int32_t)freq;
        if (newCapData[pos] != NULL) {
            SoftBusFree(info->capabilityData[pos]);
            info->capabilityData[pos] = newCapData[pos];
            newCapData[pos] = NULL;
            info->capDataLen[pos] = custDataLen;
        } else {
            info->capDataLen[pos] = 0;
        }
    }
    if (bleOption->ranging) {
        info->rangingRefCnt += 1;
        info->needUpdate = true;
    }
}

static int32_t RegisterCapability(DiscBleInfo *info, const DiscBleOption *option)
{
    BleOption bleOption;
    (void)memset_s(&bleOption, sizeof(BleOption), 0, sizeof(BleOption));
    GetBleOption(&bleOption, option);
    uint8_t *newCapData[CAPABILITY_MAX_BITNUM] = {NULL};
    int32_t status = PrepareCapabilityData(newCapData, bleOption.optionCapBitMap, bleOption.custData,
        bleOption.custDataLen);
    if (status != SOFTBUS_OK) {
        return status;
    }
    CommitCapability(info, &bleOption, newCapData);
    FreePreparedCapabilityData(newCapData);
    return SOFTBUS_OK;
}
