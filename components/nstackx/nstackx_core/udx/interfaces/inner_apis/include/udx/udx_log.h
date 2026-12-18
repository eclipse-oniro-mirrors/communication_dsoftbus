/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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
#ifndef _UDX_LOG_H_
#define _UDX_LOG_H_

#if (defined(OHOS_BUILD) && !defined(UDX_TEST))
#include <hilog/log.h>
#else
#include <stdio.h>
#endif

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#undef LOG_TAG
#define LOG_TAG "UDX_FWK"
#undef UDX_LOG_DOMAIN
#define UDX_LOG_DOMAIN 0x5A5A

#if (defined(OHOS_BUILD) && !defined(UDX_TEST))
#define UDX_DEBUG(fmt, args...) \
    HILOG_DEBUG(LOG_APP, "[%s:%d]: " fmt "\n", __FUNCTION__, __LINE__, ##args)
#define UDX_INFO(fmt, args...) \
    HILOG_INFO(LOG_APP, "[%s:%d]: " fmt "\n", __FUNCTION__, __LINE__, ##args)
#define UDX_WARN(fmt, args...) \
    HILOG_WARN(LOG_APP, "[%s:%d]: " fmt "\n", __FUNCTION__, __LINE__, ##args)
#define UDX_ERR(fmt, args...) \
    HILOG_ERROR(LOG_APP, "[%s:%d]: " fmt "\n", __FUNCTION__, __LINE__, ##args)
#define UDX_FATAL(fmt, args...) \
    HILOG_FATAL(LOG_APP, "[%s:%d]: " fmt "\n", __FUNCTION__, __LINE__, ##args)
#else
#define UDX_DEBUG(fmt, args...) \
    printf("%s: [%s:%d]: " fmt "\n", LOG_TAG, __FUNCTION__, __LINE__, ##args)
#define UDX_INFO(fmt, args...) \
    printf("%s: [%s:%d]: " fmt "\n", LOG_TAG, __FUNCTION__, __LINE__, ##args)
#define UDX_WARN(fmt, args...) \
    printf("%s: [%s:%d]: " fmt "\n", LOG_TAG, __FUNCTION__, __LINE__, ##args)
#define UDX_ERR(fmt, args...) \
    printf("%s: [%s:%d]: " fmt "\n", LOG_TAG, __FUNCTION__, __LINE__, ##args)
#define UDX_FATAL(fmt, args...) \
    printf("%s: [%s:%d]: " fmt "\n", LOG_TAG, __FUNCTION__, __LINE__, ##args)
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif