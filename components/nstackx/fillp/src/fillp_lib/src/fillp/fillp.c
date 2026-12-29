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

#include "fillp_algorithm.h"
#include "opt.h"

#ifdef __cplusplus
extern "C" {
#endif

struct FillpAlgFuncs g_fillpAlg0 = {
    FillpAlg0FcInit,
    FillpAlg0FcDeinit,
    FillpAlg0CalPackInterval,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FillpAlg0AnalysePack,
#ifdef FILLP_SUPPORT_WIFI_RATE
    FILLP_NULL_PTR,
#endif
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
};

struct FillpAlgFuncs g_fillpAlg1 = {
    FillpAlg1FcInit,
    FillpAlg1FcDeinit,
    FillpAlg1CalPackInterval,
    FillpAlg1PackTimer,
    FILLP_NULL_PTR,
    FillpAlg1AnalysePack,
#ifdef FILLP_SUPPORT_WIFI_RATE
    FILLP_NULL_PTR,
#endif
    FillpAlg1GetRedunCount,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
};

struct FillpAlgFuncs g_fillpAlg2 = {
    FillpAlg2FcInit,
    FillpAlg2FcDeinit,
    FillpAlg2CalPackInterval,
    FillpAlg2PackTimer,
    FillpAlg2HdlPackFlag,
    FillpAlg2AnalysePack,
#ifdef FILLP_SUPPORT_WIFI_RATE
    FILLP_NULL_PTR,
#endif
    FillpAlg2GetRedunCount,
    FILLP_NULL_PTR,
    FillpAlg2FcTimer,
    FILLP_NULL_PTR,
};

struct FillpAlgFuncs g_fillpAlg3 = {
    FillpAlg3FcInit,
    FillpAlg3FcDeinit,
    FillpAlg3CalPackInterval,
    FillpAlg3PackTimer,
    FillpAlg3HdlPackFlag,
    FillpAlg3AnalysePack,
#ifdef FILLP_SUPPORT_WIFI_RATE
    FILLP_NULL_PTR,
#endif
    FillpAlg2GetRedunCount,
    FillpAlg3UpdateExpectSendBytes,
#if FILLP_DEFAULT_FC3_RTT_PROBE_EN
    FillpAlg3FcTimer,
#else
    FILLP_NULL_PTR,
#endif
    FIllpAlg3FcGetSrtt,
};

struct FillpAlgFuncs g_fillpAlgMsg = {
    FillpAlgMsgInit,
    FillpAlgMsgDeinit,
    FillpMsgCalPackInterval,
    FillpMsgPackTimer,
    FILLP_NULL_PTR,
    FillpAlgMsgAnalysePack,
#ifdef FILLP_SUPPORT_WIFI_RATE
    FillpAlgMsgAnalyseNack,
#endif
    FillpAlg2GetRedunCount,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
    FILLP_NULL_PTR,
};

#ifdef __cplusplus
}
#endif
