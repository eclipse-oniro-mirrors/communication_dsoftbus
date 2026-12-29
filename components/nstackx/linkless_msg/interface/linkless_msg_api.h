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

#ifndef LINKLESS_MSG_API_H
#define LINKLESS_MSG_API_H

#include <stdint.h>
#include "nstackx_struct.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  LinklessMsg 模块初始化
 * @param  [in] param, 向 LinklessMsg 注册的 action 操作回调
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessInit(const LinklessInitParam *param);

/**
 * @brief  LinklessMsg 模块销毁
 * @param  void
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessDeinit(void);

/**
 * @brief  LinklessMsg 业务回调注册
 * @param  [in] param, 业务(appId) -> LinklessMsg 注册的数据收发完成事件回调
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessRegisterCallback(const LinklessRegisterCbParam *param);

/**
 * @brief  LinklessMsg 业务回调解除注册
 * @param  [in] appId, 业务(appId) -> LinklessMsg，标识具体业务
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessUnregisterCallback(uint16_t appId);

/**
 * @brief  LinklessMsg 启动一次发送任务
 * @param  [in] param, 业务(appId) -> LinklessMsg 的与发送任务相关的配置信息
 * @note   1. 配合enableListen字段，当取值为 true 时，param->channel 及 param->mac 作为出参
 *         2. 配合enableListen字段，当取值为 false 时，param->channel 及 param->mac 作为入参
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessSend(LinklessParam *param);

/**
 * @brief  LinklessMsg 停止指定的发送任务
 * @param  [in] appId, 标识需要取消发送任务的业务
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessStopSend(uint16_t appId);

/**
 * @brief  LinklessMsg 启动消息接收
 * @param  [in] param, 调用方需配置的启动接收参数
 * @note   1. 本接口用于push模型下启动接收，并使能 action 监听，param->channel 需传递目标监听信道
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessRecv(const LinklessRecvParam *param);

/**
 * @brief  当 wifi action 模块收到数据并确认和 LinklessMsg 相关时，需要调用此接口通知后者处理
 * @param  [in] param, wifi action -> LinklessMsg 的接收数据信息
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessOnActionDataRecv(const LinklessActionRecvParam *param);

/**
 * @brief  当 wifi action 模块识别到状态变化并确认和 LinklessMsg 相关时，需要调用此接口通知后者处理
 * @param  [in] param, wifi action -> LinklessMsg 的状态变化信息
 * @return 接口调用错误码，LINKLESS_ERRNO_SUCCESS 标识成功，其它标识具体异常
 */
int32_t LinklessOnActionStateChange(const LinklessActionStateChangeParam *param);

/**
 * @brief  当 wifi action 模块识别到其它高优先级 wifi 操作在进行中/需要进行时，可调用此接口告知 LinklessMsg
 * @param  [in] param, wifi action -> LinklessMsg 传递的 wifi 状态信息
 * @return 无
 */
void LinklessSetActionRunningStatus(LinklessWifiStatus status);

/**
 * @brief  接收到虚连接数据时，可调用此接口告知 LinklessMsg
 * @param  [in] param, 传递给LinklessMsg的数据
 * @note   param->peerNetworkId 需为以 '\0' 结尾的字符串（长度不超过 LINKLESS_NETWORK_ID_BUF_LEN - 1），
 *         不满足终止性要求的输入会被丢弃
 * @return 无
 */
void LinklessVirtualRecv(LinklessParam *param);

/**
 * @brief  虚连接状态变化时，可调用此接口告知 LinklessMsg
 * @param  [in] conn, 通知LinklessMsg的连接信息
 * @param  [in] state, 通知LinklessMsg的连接状态
 * @note   conn->networkId/mac/ip 需为以 '\0' 结尾的字符串，长度分别不超过
 *         LINKLESS_NETWORK_ID_BUF_LEN - 1 / NSTACKX_MAX_MAC_STRING_LEN - 1 / NSTACKX_MAX_IP_STRING_LEN - 1，
 *         不满足终止性要求的输入会被丢弃
 * @return 无
 */
void LinklessVirtualNotifyConnStatus(const LinklessVirtualConn *conn, uint32_t state);

#ifdef __cplusplus
}
#endif

#endif
