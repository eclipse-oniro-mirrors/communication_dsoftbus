/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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

#ifndef FILLP_ALGORITHM_H
#define FILLP_ALGORITHM_H

#include "fillptypes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Calculate fillp pack interval */
typedef void (*fillpAlgCalPackInterval)(void *argPcb);
typedef void (*fillpAlgPackTimer)(void *argPcb);
typedef void (*fillpAlgAnalysePack)(void *argPcb, FILLP_CONST void *argPack);
typedef void (*fillpAlgAnalyseNack)(void *argPcb, FILLP_CONST void *argNack);
typedef void (*fillpAlgHdlPackFlag)(void *argPcb, FILLP_CONST void *argPack);
typedef FILLP_INT (*fillpAlgFcInit)(void *argPcb);
typedef void (*fillpAlgFcDeinit)(void *argPcb);
typedef FILLP_UINT16 (*fillpAlgGetRedunCount)(void *argPcb, void *item);
typedef void (*fillpAlgFcUpdateExpectSendBytes)(void *argPcb, FILLP_UINT32 *expectBytes);
typedef void (*fillpAlgFcTimer)(void *argPcb);
typedef FILLP_UINT32 (*fillpAlgFcGetSrtt)(void *argPcb);

struct FillpAlgFuncs {
    fillpAlgFcInit fcInit;
    fillpAlgFcDeinit fcDeinit;
    fillpAlgCalPackInterval calPackInterval;
    fillpAlgPackTimer packTimer;
    fillpAlgHdlPackFlag hdlPackFlag;
    fillpAlgAnalysePack analysisPack;
#ifdef FILLP_SUPPORT_WIFI_RATE
    fillpAlgAnalyseNack analysisNack;
#endif
    fillpAlgGetRedunCount getRedunCount;
    fillpAlgFcUpdateExpectSendBytes updateExpectSendBytes;
    fillpAlgFcTimer fcTime;
    fillpAlgFcGetSrtt getSrtt;
};

extern struct FillpAlgFuncs g_fillpAlg0;
extern struct FillpAlgFuncs g_fillpAlg1;
extern struct FillpAlgFuncs g_fillpAlg2;
extern struct FillpAlgFuncs g_fillpAlg3;
extern struct FillpAlgFuncs g_fillpAlgMsg;

FILLP_INT FillpAlg0FcInit(void *argPcb);
FILLP_INT FillpAlg1FcInit(void *argPcb);
FILLP_INT FillpAlg2FcInit(void *argPcb);
FILLP_INT FillpAlg3FcInit(void *argPcb);
FILLP_INT FillpAlgMsgInit(void *argPcb);

void FillpAlg0FcDeinit(void *argPcb);
void FillpAlg1FcDeinit(void *argPcb);
void FillpAlg2FcDeinit(void *argPcb);
void FillpAlg3FcDeinit(void *argPcb);
void FillpAlgMsgDeinit(void *argPcb);

void FillpAlg0CalPackInterval(void *argPcb);
void FillpAlg1CalPackInterval(void *argPcb);
void FillpAlg2CalPackInterval(void *argPcb);
void FillpAlg3CalPackInterval(void *argPcb);
void FillpMsgCalPackInterval(void *argPcb);

void FillpAlg1PackTimer(void *argPcb);
void FillpAlg2PackTimer(void *argPcb);
void FillpAlg3PackTimer(void *argPcb);
void FillpMsgPackTimer(void *argPcb);

void FillpAlg2HdlPackFlag(void *argPcb, FILLP_CONST void *argPack);
void FillpAlg3HdlPackFlag(void *argPcb, FILLP_CONST void *argPack);

void FillpAlg0AnalysePack(void *argPcb, FILLP_CONST void *argPack);
void FillpAlg1AnalysePack(void *argPcb, FILLP_CONST void *argPack);
void FillpAlg2AnalysePack(void *argPcb, FILLP_CONST void *argPack);
void FillpAlg3AnalysePack(void *argPcb, FILLP_CONST void *argPack);
void FillpAlgMsgAnalysePack(void *argPcb, FILLP_CONST void *pack);

#ifdef FILLP_SUPPORT_WIFI_RATE
void FillpAlgMsgAnalyseNack(void *argPcb, FILLP_CONST void *argPack);
#endif

FILLP_UINT16 FillpAlg1GetRedunCount(void *argPcb, void *argItem);
FILLP_UINT16 FillpAlg2GetRedunCount(void *argPcb, void *argItem);

void FillpAlg3UpdateExpectSendBytes(void *argPcb, FILLP_UINT32 *expectBytes);

void FillpAlg2FcTimer(void *argPcb);
void FillpAlg3FcTimer(void *argPcb);

FILLP_UINT32 FIllpAlg3FcGetSrtt(void *argPcb);

#ifdef __cplusplus
}
#endif

#endif /* FILLP_ALGORITHM_H */
