# 传输模块 (transmission)

## 概述

传输模块承载软总线通道的建立/关闭、权限校验、链路切换与数据收发，提供跨设备数据传输能力，实现 Session/Socket 两套 SDK 接口到四种通道（UDP / TCP 直连 / Proxy / Auth）的映射。

### 接口对比

| 接口 | 连接方式 | 适用场景 |
|------|----------|----------|
| Session (v1.0) | OpenSession (异步) | 简单场景 |
| Socket (v2.0) | Bind (同步阻塞) | 需同步等待 |

### 四种通道

| 通道 | 场景 | 特点 |
|------|------|------|
| UDP | 流/大文件 | QoS、高带宽 |
| TCP | 消息/小文件 | WiFi P2P、可靠 |
| Proxy | 蓝牙/受限 | 服务端中继 |
| Auth | 认证阶段 | 加密传输 |

## 知识库列表

传输模块知识库统一收敛于 `docs/knowledge/transmission/`，各子知识库与本文件同目录：

| 知识库 | 内容 | 加载场景 |
|--------|------|----------|
| [core_knowledge.md](core_knowledge.md) | 整体架构、接口、IPC、权限 | 理解模块整体设计 |
| [udp_knowledge.md](udp_knowledge.md) | UDP通道、QoS机制 | UDP传输问题、流数据、大文件 |
| [tcp_knowledge.md](tcp_knowledge.md) | TCP通道、WiFi P2P | TCP连接问题、消息传输 |
| [proxy_knowledge.md](proxy_knowledge.md) | Proxy通道、蓝牙链路 | Proxy转发问题、蓝牙传输 |
| [manager_knowledge.md](manager_knowledge.md) | 通道选择、链路管理 | 选路问题、链路切换 |

快速选择：

```
整体架构理解      → ./core_knowledge.md
UDP传输问题       → ./udp_knowledge.md
TCP连接问题       → ./tcp_knowledge.md
蓝牙/Proxy问题    → ./proxy_knowledge.md
选路问题          → ./manager_knowledge.md
```

## 目录结构

| 路径 | 职责 |
|------|------|
| `core/transmission/session/` | 会话服务器管理、链路断开通知分发（`TransOnLinkDown` 在 `trans_session_manager.c`） |
| `core/transmission/trans_channel/manager/` | 通道管理器、WifiDirect 状态监听（`trans_link_listener.c`） |
| `core/transmission/trans_channel/tcp_direct/` | TCP 直连/P2P 通道 |
| `core/transmission/trans_channel/proxy/` | Proxy 通道 |
| `core/transmission/trans_channel/udp_negotiation/` | UDP 通道协商 |
| `tests/core/transmission/trans_channel/manager/` | 上述管理器单测与公共 mock |

## WifiDirect 设备离线链路清理（trans_link_listener.c）

`ReqLinkListener()` 向 WifiDirect 管理器注册 `OnWifiDirectDeviceOffline` 回调。回调收到 `peerUuid`，但**该参数的取值有两种形态**：部分设备传真实 uuid，部分设备传 networkId（metaNodeId）。清理流程（按序）：

1. `LnnGetRemoteNodeInfoById(peerUuid, CATEGORY_UUID)` 查在线节点；失败则视为 meta 节点走 `FillNodeInfoAsMeta`，并置 `isMetaNode = true`。
2. `FillNodeInfoAsMeta` 中 `LnnGetOsTypeByNetworkId(peerUuid)` 若失败（说明传入的是真实 uuid 而非 networkId），先 `LnnGetNetworkIdByUuid(peerUuid, buf, len)` 换取真实 networkId，再重试 `LnnGetOsTypeByNetworkId(networkId)`；两级转换均失败才返回错误中断清理。osType 须为 `OTHER_OS_TYPE`。无论走哪条路径，nodeInfo 的 networkId/uuid/masterUdid 三个字段均填**原始入参**（不填转换后的 networkId）。
3. 按 `IsHmlIpAddr(localIp)` 分支清理本地资源（HML：`ClearHmlListenerByUuid`；P2P：`StopP2pListenerByRemoteUuid` + `ClearIpInfo`），并确定 `connType`。
4. 非 meta 节点：单次 `TransOnLinkDown(nodeInfo.networkId, ...)`。
5. meta 节点：`TransOnLinkDownAsMetaNode` 调 `AuthGetAllNetworkId(peerUuid, &networkIds, &count)`（**参数名虽为 udid，meta 场景需传 uuid**；内部先查在线 ledger，再回落闭源插件 `AuthMetaGetNetworkIdsPacked`），成功后以 `NETWORK_ID_BUF_LEN`(65) 为步长 for 循环对每个 networkId 各调一次 `TransOnLinkDown`；失败/空结果则退回单次 `TransOnLinkDown(nodeInfo.networkId, ...)`。

### 资源 ownership 与错误语义

- `AuthGetAllNetworkId` 输出的 `networkIds` 缓冲区由 ledger 侧 `SoftBusCalloc` 分配、**调用方负责 `SoftBusFree`**；出参按 NULL 初始化传入（防野指针的标准写法，与 `lnn_lane_link.c:500-502` 既有用法一致）。开源路径失败时输出参数不被写入；`TransOnLinkDownAsMetaNode` 的**失败分支在回退 `TransOnLinkDown` 前也做一次 `SoftBusFree(networkIds)` 防御性释放**（`SoftBusFree(NULL)` 为空操作），防闭源插件"部分写入后返回错误"导致泄漏。
- `TransOnLinkDown(networkId, uuid, udid, peerIp, type)` 中 `type` 为 `COMBINE_TYPE(routeType, connType)`（routeType=WIFI_P2P，connType 取 `TRANS_CONN_P2P/HML`），低位 routeType、第 8 位起 connType。
- 持锁回调约束：上述流程无锁持有，`AuthGetAllNetworkId` 内部自持 ledger 锁。

## 单测与 mock 机制（重要约束）

`tests/core/transmission/trans_channel/manager/mock/trans_manager_mock.h/.cpp` 为 manager 目录三个测试目标共用 mock，覆盖 `LnnGetRemoteNodeInfoById`、`LnnGetOsTypeByNetworkId`、`LnnGetNetworkIdByUuid`、`AuthGetAllNetworkId` 等 LNN 接口。

- **弱符号覆盖机制**：`core/frame:softbus_server_test` 静态库定义 `DSOFTBUS_TEST_BUILD`，使真实实现编译为弱符号（`SOFTBUS_VISIBILITY = __attribute__((weak))`，见 `core/common/include/softbus_def.h`）。mock 的强符号定义可安全覆盖归档中的真实实现。**未带 `SOFTBUS_VISIBILITY` 的服务内部函数（如 `TransOnLinkDown`）是强符号，不可 mock**，只能通过真实实现验证（`g_sessionServerList` 为 NULL 时 `TransOnLinkDown` 安全早退）。
- `trans_link_listener_test.cpp` 直接 `#include "trans_link_listener.c"` 编译被测源文件；mock 接口在 mock 对象析构后指针为 NULL，新加 mock 包装函数须做空指针保护并返回 `SOFTBUS_NOT_FIND`（参照 `TransGetUidAndPid` 的修复先例）。
- 新增 mock 需同步检查共用该 mock 的其余测试目标（`trans_channel_manager_test`、`trans_auth_negotiation_test`）是否受默认返回值影响。

## 问题定位指南

| 问题 | 定位文件 |
|------|----------|
| OpenSession失败 | `softbus_server_stub.cpp::CheckOpenSessionPermission()` |
| IPC问题 | `trans_server_proxy.cpp` / `trans_client_proxy.cpp` |
| 回调未触发 | `client_trans_session_callback.c` |
| UDP问题 | `trans_udp_negotiation.c` |
| TCP问题 | `trans_tcp_direct_manager.c` |
| Proxy问题 | `softbus_proxychannel_manager.c` |
| 选路问题 | `trans_lane_manager.c` |

## 后续修改约束

| 约束 | 说明 |
|------|------|
| `FillNodeInfoAsMeta` 的 uuid 重试链不可拆 | uuid→networkId→osType 的两级回退是"真实 uuid 导致链路不清理"缺陷的修复核心，删除任一环会回退缺陷 |
| `AuthGetAllNetworkId` meta 场景传 uuid | 参数名义上是 udid，传 udid 在 meta 场景查不到（ledger 的 CATEGORY_UDID 与 uuid 是不同 id 空间） |
| networkId 缓冲区步长 | 多 networkId 缓冲区按 `NETWORK_ID_BUF_LEN` 定长排布（与 `lnn_lane_link.c` 的 `GetServerSideNetworkIds` 用法一致），勿按 strlen 遍历 |
| 回调内禁持锁 | `OnWifiDirectDeviceOffline` 是 WifiDirect 状态回调，进入时不得持有 ledger/通道锁 |
| 知识库收敛位置 | 传输知识库统一存放于 `docs/knowledge/transmission/`，禁止再在 `core/transmission/` 下新增知识文档 |
