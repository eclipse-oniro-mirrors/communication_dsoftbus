/*
 * Copyright (c) 2020~2026 Huawei Device Co., Ltd.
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

#ifdef FILLP_LINUX
#include <ifaddrs.h>
#endif

#include "fillp_flow_control_alg_msg.h"
#include "res.h"
#include "fillp_algorithm.h"

#if defined(FILLP_SUPPORT_QDISC) || defined(FILLP_SUPPORT_WIFI_RATE)
#include "nstackx_congestion.h"
#endif

#ifdef FILLP_SUPPORT_GSO
#include "check_gso_support.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

FILLP_INT FillpAlgMsgInit(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    pcb->send.flowControl.sendRate = DEFAULT_SEND_RATE;
    FillpCalSendInterval(pcb);
#ifdef FILLP_SUPPORT_GSO
    CheckGSOSupport();
#endif
#ifdef FILLP_SUPPORT_WIFI_RATE
    pcb->selfWifiTxRate = 0;
    pcb->selfWifiRxRate = 0;
    pcb->peerWifiRate = 0;
    pcb->maxWifiSendRate = 0;
    pcb->sendRateTs = 0;
    pcb->nackLoss = FILLP_FALSE;
#endif
    return 0;
}

void FillpAlgMsgDeinit(void *argPcb)
{
    (void)argPcb;
}

void FillpAlgMsgAnalysePack(void *argPcb, FILLP_CONST void *argPack)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    struct FillpFlowControl *flowControl = &pcb->send.flowControl;

    flowControl->sendRate = FILLP_DEFAULT_MAX_SEND_RATE;
#ifdef FILLP_SUPPORT_WIFI_RATE
    struct FillpPktPack *pack = (struct FillpPktPack *)argPack;
    if (pcb->maxWifiSendRate != 0) {
        FILLP_UINT32 percent = 100;
        if (pack->pktLoss > 0 && pack->pktLoss <= FILLP_MAX_LOSS_PERCENTAGE) {
            /* percent = 100 - 20 - pack->pktLoss/2 */
            percent -= (pack->pktLoss >> 1);
            percent -= 20;
        } else {
            pcb->nackLoss = FILLP_FALSE;
        }
        flowControl->sendRate = pcb->maxWifiSendRate * percent / 100;
    }
#else
    (void)argPack;
#endif
    FillpCalSendInterval(pcb);
}

#ifdef FILLP_SUPPORT_WIFI_RATE
void FillpAlgMsgAnalyseNack(void *argPcb, FILLP_CONST void *argNack)
{
    (void)argNack;
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    if (pcb->nackLoss == FILLP_FALSE) {
        struct FillpFlowControl *flowControl = &pcb->send.flowControl;
        pcb->nackLoss = FILLP_TRUE;
        if (pcb->maxWifiSendRate != 0) {
            /* reduce maxWifiSendRate to 80% */
            flowControl->sendRate = pcb->maxWifiSendRate * 80 / 100;
        }
        FillpCalSendInterval(pcb);
    }
}
#endif

void FillpMsgCalPackInterval(void *argPcb)
{
    struct FillpPcb *pcb = (struct FillpPcb *)argPcb;
    FILLP_UINT32 packInterval = FillpGetSockPackInterval(pcb);
#ifdef PDT_MIRACAST
    pcb->statistics.pack.packInterval = packInterval;
#else
    if ((pcb->rtt / FILLP_FC_RTT_PACK_RATIO) < packInterval) {
        // The min rtt that supported
        pcb->statistics.pack.packInterval = packInterval;
    } else {
        pcb->statistics.pack.packInterval = (FILLP_UINT32)(pcb->rtt / FILLP_FC_RTT_PACK_RATIO);
    }
#endif

    pcb->send.packMoveToUnrecvThreshold = FILLP_FC_RTT_PACK_RATIO - 1;
}

void FillpMsgPackTimer(void *argPcb)
{
    (void)argPcb;
}

#ifdef __cplusplus
}
#endif
