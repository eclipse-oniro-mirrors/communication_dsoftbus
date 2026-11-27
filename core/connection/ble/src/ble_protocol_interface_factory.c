/*
 * Copyright (c) 2023-2023 Huawei Device Co., Ltd.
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

#include "ble_protocol_interface_factory.h"
#include "conn_log.h"
#include "g_enhance_conn_func.h"
#include "softbus_init_common.h"
#include "softbus_common.h"
#include "softbus_conn_ble_connection.h"
#include "softbus_conn_ble_client.h"
#include "softbus_conn_ble_server.h"
#include "softbus_def.h"

/* COC dispatchers (ConnCoc*Packed) are generated from g_enhance_conn_func_table.h. */

static BleUnifyInterface g_bleUnifyInterface[BLE_PROTOCOL_MAX] = {
    [BLE_GATT] = {
        .bleClientConnect = ConnGattClientConnect,
        .bleClientDisconnect = ConnGattClientDisconnect,
        .bleClientSend = ConnGattClientSend,
        .bleClientUpdatePriority = ConnGattClientUpdatePriority,
        .bleServerStartService = ConnGattServerStartService,
        .bleServerStopService = ConnGattServerStopService,
        .bleServerSend = ConnGattServerSend,
        .bleServerDisconnect = ConnGattServerDisconnect,
        .bleServerConnect = ConnGattServerConnect,
        .bleClientInitModule = ConnGattInitClientModule,
        .bleServerInitModule = ConnGattInitServerModule,
    }
};

static void ConnCocInit(void)
{
    if (SoftbusServerPluginLoadedFlagGet()) {
#ifdef DSOFTBUS_FEATURE_CONN_COC
        g_bleUnifyInterface[BLE_COC].bleClientConnect = ConnCocClientConnectPacked;
        g_bleUnifyInterface[BLE_COC].bleClientDisconnect = ConnCocClientDisconnectPacked;
        g_bleUnifyInterface[BLE_COC].bleClientSend = ConnCocClientSendPacked;
        g_bleUnifyInterface[BLE_COC].bleClientUpdatePriority = ConnCocClientUpdatePriorityPacked;
        g_bleUnifyInterface[BLE_COC].bleServerStartService = ConnCocServerStartServicePacked;
        g_bleUnifyInterface[BLE_COC].bleServerStopService = ConnCocServerStopServicePacked;
        g_bleUnifyInterface[BLE_COC].bleServerSend = ConnCocServerSendPacked;
        g_bleUnifyInterface[BLE_COC].bleServerDisconnect = ConnCocServerDisconnectPacked;
        g_bleUnifyInterface[BLE_COC].bleServerConnect = ConnCocServerConnectPacked;
        g_bleUnifyInterface[BLE_COC].bleClientInitModule = ConnCocInitClientModulePacked;
        g_bleUnifyInterface[BLE_COC].bleServerInitModule = ConnCocInitServerModulePacked;
#endif
    }
    return;
}

SOFTBUS_VISIBILITY const BleUnifyInterface *ConnBleGetUnifyInterface(BleProtocolType type)
{
    if (type != BLE_GATT && type != BLE_COC) {
        CONN_LOGE(CONN_BLE, "fail to return type.");
        return NULL;
    }
    ConnCocInit();
    if (g_bleUnifyInterface[BLE_COC].bleClientConnect == NULL ||
        g_bleUnifyInterface[BLE_COC].bleClientDisconnect == NULL ||
        g_bleUnifyInterface[BLE_COC].bleClientSend == NULL ||
        g_bleUnifyInterface[BLE_COC].bleClientUpdatePriority == NULL ||
        g_bleUnifyInterface[BLE_COC].bleServerStartService == NULL ||
        g_bleUnifyInterface[BLE_COC].bleServerStopService == NULL ||
        g_bleUnifyInterface[BLE_COC].bleServerSend == NULL ||
        g_bleUnifyInterface[BLE_COC].bleServerDisconnect == NULL ||
        g_bleUnifyInterface[BLE_COC].bleClientInitModule == NULL ||
        g_bleUnifyInterface[BLE_COC].bleServerInitModule == NULL) {
        if (type == BLE_COC) {
            CONN_LOGE(CONN_BLE, "fail to return type, ble_coc not register.");
            return NULL;
        }
    }
    return &g_bleUnifyInterface[type];
}