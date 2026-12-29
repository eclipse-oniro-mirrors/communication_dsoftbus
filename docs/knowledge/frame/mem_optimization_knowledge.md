# libsoftbus_server.so 内存优化 精练知识库

> 路径：`core/frame/BUILD.gn` + `core/frame/libsoftbus_server_map` + `core/common/include/softbus_def.h`
> 关联 PR：[openharmony/communication_dsoftbus#12242](https://gitcode.com/openharmony/communication_dsoftbus/pull/12242)
> 汇总索引：[`内存优化总结.md`](../../../内存优化总结.md)

---

## 一、模块功能

缩减 `libsoftbus_server.so` 产物体积与运行期内存占用，同时不破坏 CFI 安全机制、不影响生产 `.so` 行为、保持全部 UT/Fuzz 测试可编译可链接。

**核心职责**：
- 符号裁剪：隐藏内部符号，仅白名单导出对外接口
- 测试链路解耦：符号裁剪后测试不能再依赖成品 `.so`，需静态链入真实源码
- Weak 条件宏：测试编译时将生产函数降级为弱符号，使强 mock 胜出，消除 duplicate symbol
- 显式导出宏：生产 `.so` 中精确标记需要对外暴露的符号

**优化前 `.so` 段分布（起点 3.49 MB）**：

| 段 | 大小 | 占比 | 裁剪手段 |
|---|---|---|---|
| `.text` | 2.04 MB | 59% | `-Os` / `-Oz` |
| `.rodata` | 940 KB | 27% | `-fmerge-all-constants` |
| `.dynstr` | 151 KB | 4% | `-fvisibility=hidden` + `version_script` |
| `.gnu_debugdata` | 94 KB | 3% | — |
| `.dynsym` | 71 KB | 2% | `-fvisibility=hidden` + `version_script` |
| `.plt` | 53 KB | 1.5% | — |
| `.hash` | 35 KB | 1% | `--hash-style=gnu` |
| 其余 | ~150 KB | ~4% | — |

**关键产物**：

| 产物 | 说明 |
|-----|------|
| `ohos_shared_library("softbus_server")` | 生产 `.so`，启用符号裁剪 + CFI |
| `ohos_static_library("softbus_server_test")` | 测试用静态库，定义 `DSOFTBUS_TEST_BUILD`，CFI 保留 |
| `libsoftbus_server_map` | version_script 白名单，`global:` 列出对外符号，`local: *;` 屏蔽其余 |
| `softbus_def.h` 中的 `SOFTBUS_VISIBILITY` | 条件宏：生产空展开 / 测试展开为 `__attribute__((weak))`，替代原 `softbus_mockable.h` |
| `softbus_def.h` 中的 `SOFTBUS_SYMBOL_EXPORT` | 显式导出宏：生产展开为 `__attribute__((visibility("default"), used, noinline))` / 测试空展开 |
| `softbus_server_test_config` | public_config，将 `DSOFTBUS_TEST_BUILD` 传播给所有依赖测试 target |

---

## 二、代码组织

```
core/frame/
├── BUILD.gn                        — 生产 .so / 测试 .a target 定义、符号裁剪 flag
├── libsoftbus_server_map           — version_script：global 白名单 + local: *;
├── common/
│   ├── include/                    — frame 公共头文件
│   └── src/                        — softbus_server_frame.c / softbus_ddos.c
├── init/
│   ├── include/                    — g_enhance_*_func 注册接口
│   └── src/                        — g_enhance_{adapter,auth,conn,disc,lnn,trans}_func*.c
├── mini/                           — mini 系统桩（liteos_m）
├── small/                          — small 系统实现（liteos_a）
└── standard/                       — standard 系统实现

core/common/include/
└── softbus_def.h                   — SOFTBUS_VISIBILITY / SOFTBUS_SYMBOL_EXPORT 条件宏定义
                                      （原 softbus_mockable.h 已移除，统一归入 softbus_def.h）

tests/
├── cfi_blocklist.txt               — CFI 间接调用白名单
├── sdk/BUILD.gn                    — softbus_client_static（加 DSOFTBUS_TEST_BUILD）
└── core/**/BUILD.gn                — 300 个测试 target，deps 指向 :softbus_server_test
```

**核心数据结构**：

| 结构 | 用途 |
|--------|------|
| `libsoftbus_server_map` | 链接器版本脚本：`global:` 段列出 ~827 个对外符号（C 接口 + C++ 类），`local: *;` 将其余全部隐藏 |
| `SOFTBUS_VISIBILITY` | 条件宏（定义于 `softbus_def.h`）：`#ifdef DSOFTBUS_TEST_BUILD` → `__attribute__((weak))`；否则空展开。替代原 `SOFTBUS_MOCKABLE` |
| `SOFTBUS_SYMBOL_EXPORT` | 显式导出宏（定义于 `softbus_def.h`）：生产 → `__attribute__((visibility("default"), used, noinline))`；测试 → 空展开。用于标记需要穿过 `-fvisibility=hidden` 导出的符号 |
| `softbus_server_test_config` | GN `config()`，`defines += ["DSOFTBUS_TEST_BUILD"]`，作为 `public_configs` 自动传播 |

---

## 三、符号裁剪三层机制

生产 `.so`（`ohos_shared_library("softbus_server")`）叠加三层裁剪：

```
┌─────────────────────────────────────────────────────────────┐
│  层 1：编译期 -fvisibility=hidden                            │
│  作用：所有函数默认 STB_LOCAL，仅显式 __attribute__((visibility("default")))  │
│        的符号进入动态符号表 → 裁剪 .dynsym/.dynstr            │
│  位置：cflags += ["-fvisibility=hidden"]                     │
│  配合：SOFTBUS_SYMBOL_EXPORT 标记需要导出的符号               │
└──────────────────────────────┬──────────────────────────────┘
                               ▼
┌─────────────────────────────────────────────────────────────┐
│  层 2：链接期 --exclude-libs,ALL                             │
│  作用：阻止依赖的静态库（.a）符号泄漏进动态符号表              │
│  位置：ldflags += ["-Wl,--exclude-libs,ALL"]                 │
└──────────────────────────────┬──────────────────────────────┘
                               ▼
┌─────────────────────────────────────────────────────────────┐
│  层 3：链接期 version_script                                  │
│  作用：白名单精确导出，global: 列出的符号保留，local: *; 其余  │
│        全部隐藏 → 二次兜底裁剪                                │
│  位置：version_script = "libsoftbus_server_map"              │
└─────────────────────────────────────────────────────────────┘
```

**体积优化 flag**：`cflags = ["-Os"]`（减小 `.text`）

> **GN 语法陷阱**：`SUPPORT_BUNDLENAME` 分支须用 `cflags += ["-DSUPPORT_BUNDLENAME"]`
> 而非 `cflags = [...]`，否则赋值覆盖会清空前设的 `-Os` / `-fvisibility=hidden`。

### SOFTBUS_SYMBOL_EXPORT 与三层裁剪的关系

`SOFTBUS_SYMBOL_EXPORT` 是层 1（`-fvisibility=hidden`）的配套宏：

```c
// softbus_def.h 定义
#ifdef DSOFTBUS_TEST_BUILD
#define SOFTBUS_SYMBOL_EXPORT
#else
#define SOFTBUS_SYMBOL_EXPORT __attribute__((visibility("default"), used, noinline))
#endif
```

- **生产 `.so`**：宏展开为 `visibility("default")` → 标记的符号穿过 `-fvisibility=hidden` 进入动态符号表
- **测试 `.a`**：宏空展开 → 不影响测试链接（测试不需要导出符号到动态符号表）
- **`used`**：防止编译器优化删除看似未引用的符号（如注册表、回调入口）
- **`noinline`**：防止内联导致符号消失，确保 version_script 能匹配到具体符号名

**使用场景**：需要被外部模块跨 `.so` 动态调用的函数（如 `JSON_CreateObject`、`DiscCoapAssembleCapData`、`SoftbusConfigAdapterInit` 等），在函数定义前加 `SOFTBUS_SYMBOL_EXPORT`。

---

## 四、测试链路解耦机制

### 问题根因

符号裁剪后，`version_script` 的 `local: *;` 屏蔽了测试需要的内部符号 → 测试链接成品 `.so` 时报 `undefined symbol`。测试必须静态链入真实源码。

### 解耦架构

```
生产链路：                         测试链路：
ohos_shared_library                ohos_static_library
  ("softbus_server")                 ("softbus_server_test")
  - 符号裁剪三层                     - defines += ["DSOFTBUS_TEST_BUILD"]
  - CFI                              - CFI（保留）
  - version_script                   - 无 version_script（全符号可见）
  - 不定义 DSOFTBUS_TEST_BUILD       - public_configs → 传播 define
        │                                   │
        ▼                                   ▼
  libsoftbus_server.so             softbus_server_test.a
  （安装到设备）                    （仅编译期，不安装）
                                          ▲
                                    300 个测试 target deps
```

**关键改动**：

| 改动 | 原因 |
|---|---|
| 新增 `ohos_static_library("softbus_server_test")` | 测试静态链入真实源码，绕过 version_script 屏蔽 |
| 测试 BUILD.gn deps 从 `:softbus_server` 换成 `:softbus_server_test` | 300 个测试 target |
| `softbus_server_test_config`（public_config）加 `DSOFTBUS_TEST_BUILD` | 自动传播给所有依赖它的测试 target |
| `tests/sdk/BUILD.gn` 的 `softbus_client_static` 加 `DSOFTBUS_TEST_BUILD` | 解决 `ClientBind` 等客户端符号仍为强符号的问题 |

---

## 五、Weak 条件宏机制（消除 duplicate symbol）

### 问题根因

测试静态库把整 server 源码链入 → 与测试自带的 mock 同名同框 → duplicate symbol。

### 方案选型决策

| 方案 | 否决原因 |
|---|---|
| A. `--allow-multiple-definition` | 掩盖真实重复 bug、看链接顺序、脆 |
| B. 改回 `shared_library` | 多一份 `.so` → 运行时增内存（与目标相悖） |
| C. 源码裸 `__attribute__((weak))` | 生产符号也变 weak → 安全风险 |
| D. `--wrap` 逐符号 | 753 符号 × 改名 + ldflag → 不 scale |
| E. `static_library`（.a）按需提取 | 只解"整文件 mock"，"部分 mock"仍撞 |
| F. `objcopy --weaken` + `-fno-lto` | PoC 可行，但 `-fno-lto` 与 CFI 互斥 |
| **G. 源码 weak + 条件宏 ★** | **唯一同时满足：保 CFI + 改 binding + 批量 + 不动生产行为** |

### 机制详解

**定义于** `core/common/include/softbus_def.h`（原 `softbus_mockable.h` 已移除，统一归入 `softbus_def.h`）：

```c
// SOFTBUS_VISIBILITY（替代原 SOFTBUS_MOCKABLE）
#ifdef DSOFTBUS_TEST_BUILD
#define SOFTBUS_VISIBILITY __attribute__((weak))
#else
#define SOFTBUS_VISIBILITY
#endif

// SOFTBUS_SYMBOL_EXPORT（新增：显式导出）
#ifdef DSOFTBUS_TEST_BUILD
#define SOFTBUS_SYMBOL_EXPORT
#else
#define SOFTBUS_SYMBOL_EXPORT __attribute__((visibility("default"), used, noinline))
#endif
```

**生产源码标注**：
- `SOFTBUS_VISIBILITY`：~188 个 `.c/.cpp` 文件、~1243 处函数定义加前缀，用于测试链路 weak 降级
- `SOFTBUS_SYMBOL_EXPORT`：需要跨 `.so` 动态调用的对外函数加前缀，用于精确控制导出

**双链路符号 binding**：

```
生产 .so 编译：                        测试 .a 编译：
DSOFTBUS_TEST_BUILD 未定义              DSOFTBUS_TEST_BUILD 已定义
        ▼                                      ▼
SOFTBUS_VISIBILITY → 空展开            SOFTBUS_VISIBILITY → __attribute__((weak))
SOFTBUS_SYMBOL_EXPORT → visibility      SOFTBUS_SYMBOL_EXPORT → 空展开
        ("default"), used, noinline
        ▼                                      ▼
符号 = STB_GLOBAL                       符号 = STB_WEAK
CFI / version_script 照常               强 mock（STB_GLOBAL）胜出
生产行为零影响                           不报 duplicate symbol
```

### 两个宏的职责对比

| 宏 | 生产展开 | 测试展开 | 用途 | 标注数量 |
|---|---|---|---|---|
| `SOFTBUS_VISIBILITY` | （空） | `__attribute__((weak))` | 测试链路 weak 降级，消除 duplicate symbol | ~1243 处 |
| `SOFTBUS_SYMBOL_EXPORT` | `visibility("default"), used, noinline` | （空） | 生产 `.so` 精确导出符号，穿过 `-fvisibility=hidden` | 按需标注 |

> **设计原则**：`SOFTBUS_VISIBILITY` 管"测试时可被 mock 覆盖"，`SOFTBUS_SYMBOL_EXPORT` 管"生产时可被外部调用"。两者正交，同一函数可同时标注（如需导出且需测试 mock 的函数）。

---

## 六、关键约束规则

| 规则 | 说明 |
|------|------|
| **static 函数不加 SOFTBUS_VISIBILITY** | static 已是 STB_LOCAL，与 weak 的 external linkage 要求矛盾，会编译错 |
| **static 函数加 SOFTBUS_SYMBOL_EXPORT 无效** | `visibility("default")` 对 static 函数无效，static 已限制为文件内可见 |
| **`_virtual.c` 桩文件需标注 SOFTBUS_VISIBILITY** | 返回 `SOFTBUS_NOT_IMPLEMENT` 的桩函数也要标，否则测试链路报 duplicate |
| **`#include "softbus_def.h"` 不能漏** | 标注 `SOFTBUS_VISIBILITY` 或 `SOFTBUS_SYMBOL_EXPORT` 的文件必须 include `softbus_def.h`，否则 `unknown type name` |
| **`.a` 需强制重建** | ccache/ninja 缓存可能导致改过的 `.c` 没重编，需 `touch` .c + 删 .o + 删 .a |
| **`DSOFTBUS_TEST_BUILD` 传播** | 只加在 `softbus_server_test` 不够，`softbus_client_static` 也要加（或通过 public_config 自动传播） |
| **CFI 必须保留** | 方案选型核心约束，不能用 `-fno-lto`（CFI 依赖 `-flto`） |
| **GN `+=` vs `=`** | 同一 scope 内 `cflags =`/`defines =`/`configs =` 二次赋值会覆盖，须改用 `+=` |
| **`extern "C"` 标注** | C++ mock 文件（如 `softbus_ble_mock.cpp`）的函数须加 `extern "C"`，确保符号名与 C 声明一致 |
| **SOFTBUS_SYMBOL_EXPORT 与 version_script 配合** | `SOFTBUS_SYMBOL_EXPORT` 标记的符号仍需在 `libsoftbus_server_map` 的 `global:` 段列出，否则 version_script 会将其隐藏 |

### 新增函数标注决策指南

新增函数时，按以下决策树判断是否需要加入 `libsoftbus_server_map` 及标注宏：

```
新增函数定义
    │
    ├─ Q1: 谁调用此函数？
    │   │
    │   ├─ 仅 softbus_server.so 内部（IPC handler 分发、跨模块内部调用）
    │   │     → 不加宏，不加 map
    │   │     → -fvisibility=hidden + local:* 自动隐藏
    │   │     例：DiscPublishService / TransOpenSession
    │   │
    │   ├─ softbus_server.so 外部直接链接调用（其它组件/进程 .so 依赖此符号）
    │   │     → 加 SOFTBUS_SYMBOL_EXPORT + 加入 map global:
    │   │     → 两道关卡均须通过（编译期 visibility + 链接期 version_script）
    │   │     例：AuthDevice / AddChannelStatisticsInfo
    │   │
    │   ├─ 通过 dlsym 动态加载（enhance 插件函数注册）
    │   │     → 加入 map global:（确保符号在动态符号表中，dlsym 可查找）
    │   │     → 若所在文件以 -fvisibility=hidden 编译，还需加 SOFTBUS_SYMBOL_EXPORT
    │   │     例：LnnTimeSyncImplInit / LnnUpdateDeviceData
    │   │
    │   └─ C++ IPC Stub 类（继承 IPCObjectStub，跨进程调用入口）
    │         → 在 map 的 extern "C++" 块加入 ClassName*
    │         → 不加源码宏（C++ 类符号由 extern "C++" 通配符控制）
    │         例：OHOS::SoftBusServer* / OHOS::SoftBusServerStub*
    │
    ├─ Q2: 测试是否需要 mock 此函数？
    │   │
    │   ├─ 是 → 加 SOFTBUS_VISIBILITY（测试编译时降级为 weak，强 mock 胜出）
    │   │      例：ConnConnectDevice / LnnUpdateDeviceData
    │   │
    │   └─ 否 → 不加 SOFTBUS_VISIBILITY
    │            例：AuthDevice（测试不需 mock）
    │
    └─ 结果组合（见下表）
```

**四种标注组合与适用场景**：

| 标注 | map global: | 适用场景 | 典型函数 |
|---|---|---|---|
| 无 | 不加 | 纯内部函数，测试不需 mock | `DiscPublishService`、`TransOpenSession` |
| `SOFTBUS_VISIBILITY` | 不加 | 内部函数，测试需 mock | `ConnConnectDevice`（注：部分内部函数也在 map 中） |
| `SOFTBUS_SYMBOL_EXPORT` | 加 | 对外接口，测试不需 mock | `AuthDevice`、`AddChannelStatisticsInfo` |
| `SOFTBUS_VISIBILITY` + `SOFTBUS_SYMBOL_EXPORT` | 加 | 对外接口，测试需 mock | `TransGetUidAndPid`、`SoftBusCheckIsAccessAndRecordAccessToken` |

**检查清单**（新增对外函数时逐项确认）：

1. 在函数定义的返回类型前加 `SOFTBUS_SYMBOL_EXPORT`（若需 mock 再加 `SOFTBUS_VISIBILITY`）
2. 确认所在 `.c/.cpp` 文件已 `#include "softbus_def.h"`（直接或间接）
3. 在 `core/frame/libsoftbus_server_map` 的 `global:` 段加入函数名（带 `;` 结尾）
4. 若是 C++ 类，在 `extern "C++"` 块加入 `ClassName*;`
5. 编译验证：`readelf -s libsoftbus_server.so | grep FuncName` 确认符号在 `.dynsym` 中且 `Bind=GLOBAL`、`Vis=DEFAULT`

---

## 七、级联 duplicate symbol 处理

`static_library` 按需提取：标注符号 X 为 weak → 链接器不再为 X 拉入 real.o → 但拉入其它 .o 时暴露新的未标注强符号 → 级联。

**典型级联曲线**：`1130 → 33 → 7 → 16 → 133 → 40 → 61 → 27 → 16 → 0`

**处理流程**：

```
1. 编译测试，从 build.log 提取剩余 duplicate symbol 列表
2. 逐个符号找到定义文件，加 SOFTBUS_VISIBILITY 前缀 + #include "softbus_def.h"
3. touch .c + 删 .o + 删 .a 强制重建
4. 重新编译，重复 1-3 直到 duplicate 清零
```

**迭代中的高频问题**：

| 问题 | 根因 | 修复 |
|---|---|---|
| `weak + static` 编译错 | 给 static 函数加了 SOFTBUS_VISIBILITY | 去掉 static 函数标注 |
| `unknown type name SOFTBUS_VISIBILITY` | 补标脚本漏加 `#include` | 给文件补 `#include "softbus_def.h"` |
| `.a` 没重建 | ccache/ninja 缓存命中 | touch .c + 删 .o + 删 .a |
| `ClientBind` 在 .a 里仍是 `T` | define 只加在 server 侧，client 侧没加 | `softbus_client_static` 也加 `DSOFTBUS_TEST_BUILD` |
| 标注脚本 regex 漏匹配 | `extern "C"` / 多行签名 / `.cpp` 未覆盖 | 放宽正则 + 加入 `.cpp` 与 `dfx/`/`br_proxy/` 目录 |

---
