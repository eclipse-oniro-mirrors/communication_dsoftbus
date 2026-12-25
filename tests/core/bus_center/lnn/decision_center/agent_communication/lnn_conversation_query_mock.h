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

#ifndef LNN_CONVERSATION_QUERY_MOCK_H
#define LNN_CONVERSATION_QUERY_MOCK_H

#include "lnn_node_info.h"
#include "lnn_sync_info_manager_struct.h"
#include "softbus_bus_center.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool onlineState;
    bool isDefaultAccount;
    bool udidAuthorized;
    int32_t remoteNodeInfoRet;
    int32_t localNodeInfoRet;
    int32_t localNum64Ret;
    int64_t localAccountId;
    uint32_t msgId;
    int32_t judgeUserRet;
    int32_t dataCompressRet;
    int32_t regAuthTransRet;
    int32_t remoteStrRet;
    int64_t authId;
    int32_t getAllRemoteDevRet;
    int32_t remoteDevNum;
    int32_t getAllDevicesUdidRet;
    uint32_t udidCount;
    bool laneManagerNull;
    int32_t syncInfoSendRet;      /* LnnSendSyncInfoMsg 返回值 */
    int32_t laneCheckLinkValidRet; /* LaneCheckLinkValid 返回值 */
    int32_t regSyncInfoHandlerRet; /* LnnRegSyncInfoHandler 返回值 */
    int32_t dataSliceRet;          /* DataSlice 返回值 */
    bool aggregateComplete;        /* DataAggregate 模拟单片聚合完成 */
    uint32_t aggregateMsgId;       /* DataAggregate 模拟返回的 msgId */
    bool isProcExist;              /* IsProcExist 控制投递分支 */
    bool isRegisterListener;       /* IsRegisterListener 控制投递分支 */
} ConversationQueryMockFlags;

void SetConversationQueryMockFlags(const ConversationQueryMockFlags *flags);
void ResetConversationQueryMockFlags(void);
ConversationQueryMockFlags GetConversationQueryMockFlags(void);
void SetMockRemoteNodeInfo(const NodeInfo *info);
void SetMockLocalNodeInfo(const NodeInfo *info);
void SetMockRemoteDevInfo(NodeInfo *info, int32_t num);

/* LnnSendSyncInfoMsg 调用统计（供用例断言 sync-info 通道是否被使用） */
uint32_t GetSyncInfoMsgCallCount(void);
LnnSyncInfoType GetLastSyncInfoMsgType(void);
const char *GetLastSyncInfoMsgNetworkId(void);
/* OnConversationRecvMsg 调用统计（供用例断言消息投递） */
uint32_t GetOnRecvMsgCallCount(void);

#ifdef __cplusplus
}
#endif

#endif // LNN_CONVERSATION_QUERY_MOCK_H
