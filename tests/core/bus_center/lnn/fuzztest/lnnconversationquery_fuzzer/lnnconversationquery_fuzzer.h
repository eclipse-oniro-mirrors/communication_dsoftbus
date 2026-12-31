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

#ifndef LNNCONVERSATIONQUERY_FUZZER_H
#define LNNCONVERSATIONQUERY_FUZZER_H

#include <cstdint>
#include <cstring>
#include "auth_common.h"
#include "auth_manager.h"
#include "auth_session_fsm_struct.h"
#include "bus_center_manager.h"
#include "g_enhance_lnn_func.h"
#include "lnn_cloud_query_fragment.h"
#include "lnn_conversation_query.h"
#include "lnn_device_cloud_convergence_struct.h"
#include "lnn_distributed_net_ledger.h"
#include "lnn_feature_capability.h"
#include "lnn_fragment_recv.h"
#include "lnn_lane_interface.h"
#include "lnn_local_net_ledger.h"
#include "lnn_node_info.h"
#include "lnn_sync_info_manager_struct.h"
#include "securec.h"
#include "softbus_adapter_mem.h"
#include "softbus_common.h"
#include "softbus_error_code.h"

#define FUZZ_PROJECT_NAME "lnnconversationquery_fuzzer"

#define MAX_FUZZ_DATA_LEN 4096
#define MAX_FUZZ_STR_LEN 64
#define FUZZ_LOCAL_ACCOUNT_ID 12345
#define FUZZ_AUTH_ID 8888
#define FUZZ_MOCK_LANE_HANDLE 0x1234
#define FUZZ_ONLINE_NETWORK_ID "fuzzNetworkId01"
#define FUZZ_ONLINE_UDID "fuzzUdid01"
#define FUZZ_ONLINE_NETWORK_ID2 "fuzzNetworkId02"
#define FUZZ_ONLINE_UDID2 "fuzzUdid02"
#define FUZZ_ONLINE_NETWORK_ID3 "fuzzNetworkId03"
#define FUZZ_ONLINE_UDID3 "fuzzUdid03"
#define FUZZ_ONLINE_UUID "fuzzUuid01"
#define FUZZ_ONLINE_DEV_NAME "fuzzDeviceName"
#define FUZZ_ONLINE_MAC "aa:bb:cc:dd:ee:ff"
#define FUZZ_FAR_FIELD_MAGIC 0xBABEFACE
#define FUZZ_BYTE_SHIFT_24 24
#define FUZZ_BYTE_SHIFT_16 16
#define FUZZ_BYTE_SHIFT_8 8
#define FUZZ_BYTE_MASK 0xFF
#define FUZZ_BYTE_IDX_2 2
#define FUZZ_BYTE_IDX_3 3
#define FUZZ_BYTE_IDX_4 4
#define FUZZ_BYTE_IDX_5 5
#define FUZZ_BYTE_IDX_6 6
#define FUZZ_BYTE_IDX_7 7
#define FUZZ_NODE_HEARTBEAT_TIMESTAMP 5000
#define FUZZ_NODE_TS_FIRST 1000
#define FUZZ_NODE_TS_SECOND 2000
#define FUZZ_REMOTE_NODE_NUM 2
#define FUZZ_AUTH_ID2 8889
#define FUZZ_UNKNOWN_UDID "fuzzUdidUnknown"

namespace OHOS {
class TestEnv {
public:
    TestEnv()
    {
        if (LnnInitLocalLedger() == SOFTBUS_OK) {
            (void)LnnSetLocalNum64Info(NUM_KEY_ACCOUNT_LONG, FUZZ_LOCAL_ACCOUNT_ID);
        }
        if (LnnInitDistributedLedger() == SOFTBUS_OK) {
            NodeInfo onlineNode;
            if (FillOnlineNode(onlineNode, FUZZ_ONLINE_NETWORK_ID, FUZZ_ONLINE_UDID)) {
                (void)LnnAddOnlineNode(&onlineNode);
            }
            NodeInfo onlineNode2;
            if (FillOnlineNode(onlineNode2, FUZZ_ONLINE_NETWORK_ID2, FUZZ_ONLINE_UDID2)) {
                (void)LnnAddOnlineNode(&onlineNode2);
            }
            NodeInfo nearFieldNode;
            if (FillNearFieldNode(nearFieldNode)) {
                (void)LnnAddOnlineNode(&nearFieldNode);
            }
        }
        DataFragmentInit();
        FragmentRecvInit();
        InitConversationQuery();
        LnnEnhanceFuncList *list = LnnEnhanceFuncListGet();
        if (list != nullptr) {
            list->farfieldParseModuleType = MockFarfieldParseModuleType;
            list->lnnGetAllRemoteDevInfo = MockGetAllRemoteDevInfo;
        }
        if (AuthCommonInit() == SOFTBUS_OK) {
            CreateFuzzAuthManager(FUZZ_AUTH_ID, FUZZ_ONLINE_UDID3);
            CreateFuzzAuthManager(FUZZ_AUTH_ID2, FUZZ_UNKNOWN_UDID);
        }
        LnnLaneManager *laneManager = GetLaneManager();
        if (laneManager != nullptr) {
            origGetLaneHandle_ = laneManager->lnnGetLaneHandle;
            origFreeLane_ = laneManager->lnnFreeLane;
            origAllocTargetLane_ = laneManager->lnnAllocTargetLane;
            laneManager->lnnGetLaneHandle = MockGetLaneHandle;
            laneManager->lnnFreeLane = MockFreeLane;
            laneManager->lnnAllocTargetLane = MockAllocTargetLane;
        }
        isInited_ = true;
    }

    ~TestEnv()
    {
        LnnLaneManager *laneManager = GetLaneManager();
        if (laneManager != nullptr) {
            laneManager->lnnGetLaneHandle = origGetLaneHandle_;
            laneManager->lnnFreeLane = origFreeLane_;
            laneManager->lnnAllocTargetLane = origAllocTargetLane_;
        }
        LnnEnhanceFuncList *list = LnnEnhanceFuncListGet();
        if (list != nullptr) {
            list->farfieldParseModuleType = nullptr;
            list->lnnGetAllRemoteDevInfo = nullptr;
        }
        DeinitConversationQuery();
        FragmentRecvDeinit();
        LnnDeinitDistributedLedger();
        LnnDeinitLocalLedger();
        AuthCommonDeinit();
        isInited_ = false;
    }

    bool IsInited(void)
    {
        return isInited_;
    }

private:
    static void CreateFuzzAuthManager(int64_t authId, const char *udid)
    {
        AuthSessionInfo sessionInfo;
        (void)memset_s(&sessionInfo, sizeof(AuthSessionInfo), 0, sizeof(AuthSessionInfo));
        sessionInfo.isServer = false;
        sessionInfo.connInfo.type = AUTH_LINK_TYPE_ENHANCED_P2P;
        if (strncpy_s(sessionInfo.udid, UDID_BUF_LEN, udid, strlen(udid)) == EOK) {
            (void)NewAuthManager(authId, &sessionInfo);
        }
    }

    static bool FillOnlineNode(NodeInfo &node, const char *networkId, const char *udid)
    {
        (void)memset_s(&node, sizeof(NodeInfo), 0, sizeof(NodeInfo));
        node.discoveryType = DISCOVERY_TYPE_BR;
        node.accountId = FUZZ_LOCAL_ACCOUNT_ID;
        node.authSeq[0] = 1;
        node.heartbeatTimestamp = FUZZ_NODE_HEARTBEAT_TIMESTAMP;
        node.deviceInfo.osType = HO_OS_TYPE;
        if (strncpy_s(node.networkId, NETWORK_ID_BUF_LEN, networkId, strlen(networkId)) != EOK ||
            strncpy_s(node.deviceInfo.deviceUdid, UDID_BUF_LEN, udid, strlen(udid)) != EOK ||
            strncpy_s(node.deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, FUZZ_ONLINE_DEV_NAME,
                strlen(FUZZ_ONLINE_DEV_NAME)) != EOK ||
            strncpy_s(node.uuid, UUID_BUF_LEN, FUZZ_ONLINE_UUID, strlen(FUZZ_ONLINE_UUID)) != EOK ||
            strncpy_s(node.connectInfo.macAddr, MAC_LEN, FUZZ_ONLINE_MAC, strlen(FUZZ_ONLINE_MAC)) != EOK) {
            return false;
        }
        (void)LnnSetFeatureCapability(&node.feature, BIT_SUPPORT_AGENT_COMMUNICATION);
        return true;
    }

    static bool FillNearFieldNode(NodeInfo &node)
    {
        (void)memset_s(&node, sizeof(NodeInfo), 0, sizeof(NodeInfo));
        node.discoveryType = DISCOVERY_TYPE_WIFI;
        node.accountId = FUZZ_LOCAL_ACCOUNT_ID;
        node.authSeq[0] = 1;
        node.heartbeatTimestamp = FUZZ_NODE_HEARTBEAT_TIMESTAMP;
        node.deviceInfo.osType = HO_OS_TYPE;
        node.aclState = ACL_CAN_WRITE;
        if (strncpy_s(node.networkId, NETWORK_ID_BUF_LEN, FUZZ_ONLINE_NETWORK_ID3,
            strlen(FUZZ_ONLINE_NETWORK_ID3)) != EOK ||
            strncpy_s(node.deviceInfo.deviceUdid, UDID_BUF_LEN, FUZZ_ONLINE_UDID3,
                strlen(FUZZ_ONLINE_UDID3)) != EOK ||
            strncpy_s(node.deviceInfo.deviceName, DEVICE_NAME_BUF_LEN, FUZZ_ONLINE_DEV_NAME,
                strlen(FUZZ_ONLINE_DEV_NAME)) != EOK) {
            return false;
        }
        (void)LnnSetFeatureCapability(&node.feature, BIT_SUPPORT_AGENT_COMMUNICATION);
        return true;
    }

    static int32_t MockGetAllRemoteDevInfo(NodeInfo **info, int32_t *nums)
    {
        if (info == nullptr || nums == nullptr) {
            return SOFTBUS_INVALID_PARAM;
        }
        NodeInfo *nodeList = static_cast<NodeInfo *>(SoftBusCalloc(sizeof(NodeInfo) * FUZZ_REMOTE_NODE_NUM));
        if (nodeList == nullptr) {
            return SOFTBUS_MALLOC_ERR;
        }
        if (!FillOnlineNode(nodeList[0], FUZZ_ONLINE_NETWORK_ID, FUZZ_ONLINE_UDID) ||
            !FillOnlineNode(nodeList[1], FUZZ_ONLINE_NETWORK_ID2, FUZZ_ONLINE_UDID2)) {
            SoftBusFree(nodeList);
            return SOFTBUS_MEM_ERR;
        }
        nodeList[0].lastCommTimestamp = FUZZ_NODE_TS_FIRST;
        nodeList[1].lastCommTimestamp = FUZZ_NODE_TS_SECOND;
        *info = nodeList;
        *nums = FUZZ_REMOTE_NODE_NUM;
        return SOFTBUS_OK;
    }

    static uint32_t MockGetLaneHandle(LaneType type)
    {
        (void)type;
        return FUZZ_MOCK_LANE_HANDLE;
    }

    static int32_t MockFreeLane(uint32_t laneHandle)
    {
        (void)laneHandle;
        return SOFTBUS_OK;
    }

    static int32_t MockAllocTargetLane(uint32_t laneHandle, const LaneAllocInfoExt *allocInfo,
        const LaneAllocListener *listener)
    {
        (void)laneHandle;
        (void)allocInfo;
        (void)listener;
        return SOFTBUS_OK;
    }

    static bool MockFarfieldParseModuleType(const uint8_t *data, uint32_t dataLen, uint32_t *moduleType)
    {
        if (data == nullptr || moduleType == nullptr || dataLen < FAR_FIELD_PKT_HEAD_SIZE) {
            return false;
        }
        uint32_t magic = (static_cast<uint32_t>(data[0]) << FUZZ_BYTE_SHIFT_24) |
            (static_cast<uint32_t>(data[1]) << FUZZ_BYTE_SHIFT_16) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_2]) << FUZZ_BYTE_SHIFT_8) |
            static_cast<uint32_t>(data[FUZZ_BYTE_IDX_3]);
        if (magic != FUZZ_FAR_FIELD_MAGIC) {
            return false;
        }
        *moduleType = (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_4]) << FUZZ_BYTE_SHIFT_24) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_5]) << FUZZ_BYTE_SHIFT_16) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_6]) << FUZZ_BYTE_SHIFT_8) |
            static_cast<uint32_t>(data[FUZZ_BYTE_IDX_7]);
        return true;
    }

    uint32_t (*origGetLaneHandle_)(LaneType) = nullptr;
    int32_t (*origFreeLane_)(uint32_t) = nullptr;
    int32_t (*origAllocTargetLane_)(uint32_t, const LaneAllocInfoExt *, const LaneAllocListener *) = nullptr;
    volatile bool isInited_;
};
} // namespace OHOS
#endif // LNNCONVERSATIONQUERY_FUZZER_H
