/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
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
#include <securec.h>
#include "disc_nstackx_adapter_mock.h"
#include "lnn_ohos_account.h"
#include "nstackx_error.h"
#include "softbus_error_code.h"

using testing::_;
using testing::Invoke;
using testing::Return;

AdapterMock::AdapterMock()
{
    mock.store(this);
    ON_CALL(*this, NSTACKX_StartDeviceDiscovery(_)).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_StopDeviceFind()).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_ThreadInit()).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_RegisterDeviceV2(_)).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_RegisterDeviceName(_)).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_RegisterDeviceHash(_)).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, NSTACKX_RegisterBusinessData(_)).WillByDefault(Return(NSTACKX_EFAILED));
    ON_CALL(*this, LnnGetLocalStrInfo(_, _, _)).WillByDefault(Return(SOFTBUS_INVALID_PARAM));
    ON_CALL(*this, LnnGetLocalNumInfo(_, _)).WillByDefault(Return(SOFTBUS_INVALID_PARAM));
    ON_CALL(*this, LnnGetLocalNumInfoByIfnameIdx(_, _, _)).WillByDefault(Return(SOFTBUS_INVALID_PARAM));
    ON_CALL(*this, LnnGetLocalNum64Info(_, _)).WillByDefault(Return(SOFTBUS_INVALID_PARAM));
    ON_CALL(*this, LnnIsDefaultOhosAccount()).WillByDefault(Return(false));
}

AdapterMock::~AdapterMock()
{
    mock.store(nullptr);
}

int32_t NSTACKX_Init(const NSTACKX_Parameter *parameter)
{
    return AdapterMock::ActionOfNstackInit(parameter);
}

int32_t NSTACKX_RegisterCapability(uint32_t capabilityBitmapNum, uint32_t capabilityBitmap[])
{
    return SOFTBUS_OK;
}

int32_t NSTACKX_SetFilterCapability(uint32_t capabilityBitmapNum, uint32_t capabilityBitmap[])
{
    return SOFTBUS_OK;
}

int32_t NSTACKX_SendDiscoveryRsp(const NSTACKX_ResponseSettings *responseSettings)
{
    return SOFTBUS_OK;
}

int32_t LnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx)
{
    return AdapterMock::ActionOfLnnGetLocalStrInfoByIfnameIdx(key, info, len, ifIdx);
}

int32_t NSTACKX_StartDeviceDiscovery(const NSTACKX_DiscoverySettings *discoverySettings)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_StartDeviceDiscovery(discoverySettings) : NSTACKX_EFAILED;
}

int32_t NSTACKX_StopDeviceFind()
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_StopDeviceFind() : NSTACKX_EFAILED;
}

int32_t NSTACKX_ThreadInit()
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_ThreadInit() : NSTACKX_EFAILED;
}

int32_t NSTACKX_RegisterDeviceV2(const NSTACKX_LocalDeviceInfoV2 *localDeviceInfo)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_RegisterDeviceV2(localDeviceInfo) : NSTACKX_EFAILED;
}

int32_t NSTACKX_RegisterDeviceName(const char *devName)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_RegisterDeviceName(devName) : NSTACKX_EFAILED;
}

int32_t NSTACKX_RegisterDeviceHash(uint64_t deviceHash)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_RegisterDeviceHash(deviceHash) : NSTACKX_EFAILED;
}

int32_t NSTACKX_RegisterBusinessData(const char *businessData)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->NSTACKX_RegisterBusinessData(businessData) : NSTACKX_EFAILED;
}

int32_t LnnGetLocalStrInfo(InfoKey key, char *info, uint32_t len)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->LnnGetLocalStrInfo(key, info, len) : SOFTBUS_INVALID_PARAM;
}

int32_t LnnGetLocalNumInfo(InfoKey key, int32_t *info)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->LnnGetLocalNumInfo(key, info) : SOFTBUS_INVALID_PARAM;
}

int32_t LnnGetLocalNumInfoByIfnameIdx(InfoKey key, int32_t *info, int32_t ifIdx)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->LnnGetLocalNumInfoByIfnameIdx(key, info, ifIdx) :
        SOFTBUS_INVALID_PARAM;
}

int32_t LnnGetLocalNum64Info(InfoKey key, int64_t *info)
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->LnnGetLocalNum64Info(key, info) : SOFTBUS_INVALID_PARAM;
}

bool LnnIsDefaultOhosAccount()
{
    AdapterMock *adapterMock = AdapterMock::GetMock();
    return (adapterMock != nullptr) ? adapterMock->LnnIsDefaultOhosAccount() : false;
}

int32_t AdapterMock::ActionOfNstackInit(const NSTACKX_Parameter *parameter)
{
    deviceFoundCallback_ = *parameter;
    return SOFTBUS_OK;
}

int32_t AdapterMock::ActionOfLnnGetLocalStrInfoByIfnameIdx(InfoKey key, char *info, uint32_t len, int32_t ifIdx)
{
    if (info == NULL) {
        return SOFTBUS_INVALID_PARAM;
    }
    
    (void)strncpy_s(info, len, "wlan0", strlen("wlan0"));
    return SOFTBUS_OK;
}

void AdapterMock::InjectDeviceFoundEvent(const NSTACKX_DeviceInfo *deviceInfo, uint32_t deviceCount)
{
    if (deviceFoundCallback_.onDeviceListChanged) {
        deviceFoundCallback_.onDeviceListChanged(deviceInfo, deviceCount);
    }
}

void AdapterMock::InjectNotificationEvent(const NSTACKX_NotificationConfig *notification)
{
    if (deviceFoundCallback_.onNotificationReceived) {
        deviceFoundCallback_.onNotificationReceived(notification);
    }
}
