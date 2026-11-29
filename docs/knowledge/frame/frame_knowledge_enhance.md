# 增强插件接口层 (g_enhance)

## 概述

增强插件接口层是 DSoftBus 服务端与闭源增强插件（`/system/lib[64]/libdsoftbus_server_plugin.z.so`）协作的统一桥接层。服务端启动时 dlopen 插件并按表逐符号 dlsym，将闭源实现写入各模块 FuncList；开源调用方统一经 `<Sym>Packed` 包装函数访问，插件未加载或符号未注册时自动回落开源兜底。重构后整层由 X-macro 接口表驱动：一处表定义生成 typedef、FuncList 成员、dlsym 注册与包装函数。

**定位**：开闭源契约的唯一编队层；"行序=成员序=注册序"由机制保证，不靠人工同步。

## 核心功能

- **插件加载与注册**：`ServerFuncInit()` dlopen 插件，6 个模块 `XxxRegisterEnhanceFunc(soHandle)` 按表逐行 dlsym（offsetof 定位成员）
- **统一包装分发**：`<Sym>Packed` 包装 = 取列表 → 判空 → `SoftBusCheckFuncPointer` → 兜底 `fb` / 转发闭源实现
- **单一事实来源**：每模块一张 `g_enhance_<mod>_func_table.h`，一次定义、六处宏展开
- **MANUAL 行豁免**：特殊兜底逻辑的行只生成 typedef/成员/注册，包装手写
- **虚拟裁剪联动**：裁剪形态经 gni 守卫宏将 fallback 无着落的行从所有展开点整体剔除
- **反向注册**：`g_reg_*` 系列供闭源插件回调注册开源仓自身函数（`XxxOpenFuncInit`）
- **优雅降级**：插件缺失时打统一日志走开源兜底，服务端照常初始化

## 架构分层

| 层次 | 组件 | 职责 |
|------|------|------|
| 启动加载 | softbus_server_frame | dlopen 插件，驱动 Open/Enhance 双向注册 |
| 接口表 | g_enhance_<mod>_func_table.h | X-macro 行定义（单一事实来源） |
| 生成层 | g_enhance_<mod>_func.h / .c | typedef、FuncList、包装原型与函数体、dlsym 注册 |
| 反向注册 | g_reg_<mod>_func.h | 闭源插件 → 开源函数注册表 |
| 公共设施 | softbus_init_common | `SoftBusCheckFuncPointer` 统一指针检查 |

共 6 模块 400 符号（adapter 18、auth 25、conn 23、disc 54、lnn 248、trans 32），MANUAL 行 46（lnn 43、disc 2、adapter 1）。adapter 表的生成代码编译进 `libsoftbus_utils.z.so`，其余 5 模块编译进 `libsoftbus_server.z.so`。

**依赖**：dlfcn（dlopen/dlsym）、各模块业务类型头文件

**被依赖**：6 大模块全部上层调用方（全仓约 200 个文件 include `g_enhance_<mod>_func.h`）

## 新代码说明

### 行格式

```
(member, sym, ret, params, args, fb)
  member           FuncList 结构体成员名
  sym              dlsym 符号名；同时决定 typedef 名（<sym>Func）与包装名（<sym>Packed）
  ret/params/args  签名与转发参数表
  fb               兜底表达式（未注册或列表为 NULL 时返回；void 行为空）
```

### 展开点（一次定义、六处展开）

| 展开文件 | 生成物 |
|---|---|
| `g_enhance_<mod>_func.h` | typedef：`typedef ret(*symFunc) params` |
| `g_enhance_<mod>_func.h` | FuncList 结构体成员：`symFunc member` |
| `g_enhance_<mod>_func.h` | 包装原型：`ret symPacked params` |
| `g_enhance_<mod>_func.c` | 包装函数体（判空 → 检查 → 兜底/调用） |
| `g_enhance_<mod>_func.c` | dlsym 注册：`offsetof(FuncList, member)` 逐行写入 |

每个展开点的机械模式：`#define XXX_ENHANCE_FUNC(...)` → `#include` 表 → `#undef` 行宏与表自身 include guard（恢复表供下一处展开）。

### 包装生成模板

```c
SOFTBUS_VISIBILITY ret sym##Packed params
{
    XxxEnhanceFuncList *pfnXxxEnhanceFuncList = XxxEnhanceFuncListGet();
    if (pfnXxxEnhanceFuncList == NULL) {
        return fb;
    }
    if (SoftBusCheckFuncPointer((void *)(pfnXxxEnhanceFuncList->member)) != SOFTBUS_OK) {
        COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.", #sym);
        return fb;
    }
    return (pfnXxxEnhanceFuncList->member)args;
}
```

**兜底语义**：null-list ≡ 未注册，均返回 `fb`。生产环境 getter 永远返回静态全局地址，null 分支仅 mock 测试可触达（配有 null-getter 探针用例）。

### MANUAL 行

`XXX_ENHANCE_FUNC_MANUAL` 只生成 typedef/成员/dlsym 注册，包装手写在 `g_enhance_<mod>_func.c` 尾部。现存豁免理由：

- 参数校验 + 缺省值填充（`LnnGetOOBEStatePacked`）
- 兜底依赖编译宏（`LnnRegistBleHeartbeatMediumMgrPacked`，`#ifdef ENABLE_FEATURE_LNN_BLE`）
- 兜底含资源释放（`SendDeviceStateToMlpsPacked`，`SoftBusFree(para)`）
- lnn 其余 39 行为"仅注册"符号（开源仓无调用方，供闭源插件 dlsym 消费）

### 虚拟裁剪守卫

表内 `#if !defined(__G_ENHANCE_<MOD>_FUNC_PACK_*_VIRTUAL)` 包裹 fallback 引用开源实现的行：

| 守卫宏 | 定义处（gni） | 触发条件 |
|---|---|---|
| `__G_ENHANCE_DISC_FUNC_PACK_BROADCAST_MGR_VIRTUAL` | conn_ble.gni | 无 BT 且 `!softbus_config_enhance` |
| `__G_ENHANCE_DISC_FUNC_PACK_INNER_DISC_COAP_VIRTUAL` | disc_coap.gni | inner CoAP 裁剪 |

宏经 `core/frame/BUILD.gn` 以 target 级 defines 下发（仅 `!softbus_config_enhance` 时生效），保证同一二进制内所有 TU 的 FuncList 布局一致。

### fallback 虚拟接口桩

`g_enhance_disc_func.c` 内 static 桩（`BleXxx` 11 个、`UsbDiscXxx` 11 个，返回 `SOFTBUS_NOT_IMPLEMENT`/`SOFTBUS_OK`）构建 `g_virtualBleInterface`/`g_usbDiscInterface`，作为 touch/oop/share/vlink/pcCollaboration/usb 发现初始化行的 `fb`——插件缺失时返回全桩接口：调用不崩溃、能力不可用。

## 对外接口

| 接口类别 | 命名 | 说明 |
|---------|------|------|
| 包装函数 | `<Sym>Packed` | 开源调用方唯一入口，`SOFTBUS_VISIBILITY` 导出 |
| dlsym 符号 | `<Sym>` | 开闭源契约，由闭源插件实现 |
| 列表访问 | `XxxEnhanceFuncListGet()` | mock 测试与模块内包装取列表 |
| 注册入口 | `XxxRegisterEnhanceFunc(void *soHandle)` | `SOFTBUS_SYMBOL_EXPORT`，启动链路调用 |

## 代码位置

| 目录/文件 | 说明 |
|------|------|
| `core/frame/init/include/g_enhance_<mod>_func_table.h` | X-macro 接口表（单一事实来源） |
| `core/frame/init/include/g_enhance_<mod>_func.h` | 生成的 typedef / FuncList / 包装原型 |
| `core/frame/init/src/g_enhance_<mod>_func.c` | 生成的包装体 / dlsym 注册 / 手写 MANUAL 包装 / 虚拟接口桩 |
| `core/frame/init/include/g_reg_<mod>_func.h` | 反向（闭源→开源）注册表 |
| `core/frame/common/src/softbus_server_frame.c` | dlopen 启动链路（`ServerFuncInit`，行 156 起） |
| `core/common/src/softbus_init_common.c` | `SoftBusCheckFuncPointer`（行 103） |

## 后续修改约束

| 约束 | 说明 |
|------|------|
| 行只可表尾追加 | 行序=成员序=注册序；FuncList 布局跨 TU 共享，中间插入/删除/重排 = 偏移错位，编译期无感知、运行期静默错乱 |
| 新增接口只改表一处 | 常规行加行即全（typedef/成员/注册/原型/包装五套配套自动生成）；MANUAL 行需另在 func.c 手写包装并保留"判空→fb"语义 |
| dlsym 符名与签名不可变更 | `<sym>` 是开闭源契约，改名/改签名 = 与存量插件不互通（跨设备/跨仓兼容性，须人工确认） |
| 特性宏写在表内行上 | 特性宏（如 `DSOFTBUS_FEATURE_DISC_COAP`）包裹表行，struct/注册/包装三处天然同守卫；禁止在展开点单独加宏（历史守卫错位曾留结构体空洞） |
| 虚拟裁剪宏走 gni→target defines | `__G_ENHANCE_*_VIRTUAL` 必须对整个 target 一致，禁止只在个别源文件定义 |
| 包装命名统一 `<sym>Packed` | 禁止自创名或大小写漂移（`IsCipherManagerFindKeyPk` 等 4 处历史个例已收敛） |
| null 分支返回 fb | null-list ≡ 未注册，不得自创返回值 |
| 禁止绕过包装直连 FuncList 成员 | conn 的 11 个 `ConnCoc*` 曾直连 `pfnConnEnhanceFuncList->member` 绕过判空兜底，重构已收敛，不得回退 |
| 未注册日志文案统一 | `COMM_LOGE(COMM_INIT, "enhance function %{public}s not register.")`，保证按关键词检索闭源接口缺失 |
| static 桩双份同步 | `g_enhance_disc_func.c` 与 `disc_ble.c`/`disc_ble_virtual.c`/`disc_usb_virtual.c` 存在同名 static 桩（内部链接合法、互不冲突），修改返回语义需两处同步 |
| 不得新增模块内 static 包装 | `wifi_direct_utils.cpp`（static `LnnGetRecommendChannelPacked` 等与生成导出包装同名、TU 内遮蔽统一兜底）与 `lnn_network_manager.c`（2 处）为未收编遗留，兜底语义未统一，禁止模仿 |
| 新增展开点沿用机械模式 | 表展开后必须 `#undef` 行宏与表自身 guard（`G_ENHANCE_<MOD>_FUNC_TABLE_H`），漏 `#undef` 会使后续展开拿到空表 |
