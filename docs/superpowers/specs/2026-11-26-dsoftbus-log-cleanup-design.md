# Design: DSoftBus Log Cleanup Skill

## 概述

创建一个 opencode skill `dsoftbus-log-cleanup`，用于软总线日志整改。覆盖五类问题：日志措辞精简（case1）、消息中冗余的本函数名（case2）、消息中无关的其他函数名（case3）、单词拼写错误（case4）、日志内容与实际代码不符（case5）。

Skill 支持两种模式：
- **主动整改模式**：扫描指定范围（路径/模块名/全仓）的存量日志并修正。
- **提交前检查模式**：检查 `git show HEAD` diff 中新增/修改的日志行。

两种模式共用同一套规则（L1/L2/L3/L4/L5），仅扫描范围不同。

## 背景

DSoftBus 所有日志宏（`TRANS_LOG*`、`LNN_LOG*`、`DISC_LOG*`、`CONN_LOG*`、`AUTH_LOG*`、`COMM_LOG*`、`SOFTBUS_LOG*` 等）最终调用 `SOFTBUS_LOG_INNER` / `SOFTBUS_LOG*_INNER`，统一通过 `__FUNCTION__` 自动注入当前函数名（`dfx/interface/include/softbus_log.h:67`）。在 `BUILD_VARIANT_ENG` 构建下还额外注入 `FILE_NAME` 和 `__LINE__`。

因此，日志消息文本中重复函数名（字面或释义）纯属冗余——日志框架已自动记录。

## 与现有规则的关系

独立共存。`pr-compliance-check` skill 中的 R17（日志消息简洁性）和 R25（失败日志须打印返回值）保持不变。本 skill 在提交前检查模式下提供更细化的 case2/case3 检测，与 R17/R25 并行执行，重叠部分由 agent 自行去重，不相互排斥。

## 规则定义

### L1. 日志精简（case1）— 主观，报告待确认

**检测**：消息文本含冗余措辞——已被参数重复表达的信息、冗长连接词、可压缩描述。

**修复**：改写为更精简表达，关键数据值前置。

```c
// 违规 → 建议
"dmsPid does not match callingPid, dmsPid=%{public}d, callingPid=%{public}d"
→ "dmsPid=%{public}d does not match callingPid=%{public}d"
```

**输出**：报告（列出 文件:行号 + 原文 + 建议改法），用户确认后批量修改。

### L2. 不含本函数名（case2）— 客观，直接修复

**检测**：消息含**当前所在函数名**（字面或释义）。

两种子模式：
- **字面**：消息含函数名字符串。如 `TransAuthWithParaAddLaneReqToList` 中 `"TransAuthWithParaAddLaneReqToList success laneReqId=..."`。
- **释义**：消息含函数名的自然语言转述。如 `OnProxyChannelOpened` 中 `"proxy channel opened: channelId=..."`。

**修复**：移除函数名部分，保留操作语义 + 关键数据。移除后若消息失去核心含义，补充实际操作描述。

**注意**：不得用函数名的释义替换原函数名——释义同样会被 `__FUNCTION__` 覆盖，等于重复违规。正确做法是移除函数名/释义，仅保留结果与数据（如 `"success, laneReqId=%{public}u"`）。

```c
// 违规 → 修复（__FUNCTION__ 已记录 OnProxyChannelOpened）
TRANS_LOGE(TRANS_CTRL, "proxy channel opened app info invalid.");
→ TRANS_LOGE(TRANS_CTRL, "app info invalid.");

TRANS_LOGI(TRANS_CTRL, "proxy channel opened: channelId=%{public}d, appType=%{public}d, isServer=%{public}d", ...);
→ TRANS_LOGI(TRANS_CTRL, "channelId=%{public}d, appType=%{public}d, isServer=%{public}d", ...);

// 违规 → 修复（__FUNCTION__ 已记录 TransAuthWithParaAddLaneReqToList）
TRANS_LOGI(TRANS_SVC, "TransAuthWithParaAddLaneReqToList success laneReqId=%{public}u", laneReqId);
→ TRANS_LOGI(TRANS_SVC, "success, laneReqId=%{public}u", laneReqId);
```

**输出**：直接修复。

### L3. 不含无关函数名（case3）— 客观，直接修复

**检测**：消息含**非当前函数**的函数名（通常是调用方或其他函数名），且该名称与当前日志描述的操作无直接语义关系。

**修复**：移除无关函数名前缀/后缀，保留操作描述 + 关键数据。

```c
// 违规（在 FillTransAuthWithParaNode 中，打印调用方名称）→ 修复
TRANS_LOGE(TRANS_SVC, "TransAuthWithParaAddLaneReqToList: copy sessionName failed");
→ TRANS_LOGE(TRANS_SVC, "copy sessionName failed");
```

**L2 与 L3 的区分**：函数名 == 当前函数 → L2；函数名 != 当前函数 → L3。两者修复方式相同（移除函数名），检测时先匹配当前函数名，再匹配其他函数名。

**L3 合法例外**：当函数名是**失败操作的主体**时（如 `"RegisterListener failed, ret=%{public}d"`，当前函数调用了 `RegisterListener()` 且它失败了），函数名提供有价值的诊断信息，不算违规。区分启发式：
- 函数名作为前缀 + `:` 分隔 + 描述文本 → 冗余标签（违规）
- 函数名是 `"X failed/success/returned"` 的主语且 X 是被调用的外部函数 → 合法（保留）

### L4. 单词拼写正确（case4）— 客观，直接修复

**检测**：日志消息文本中含拼写错误的英文单词。常见 DSoftBus 日志词汇：failed/success/invalid/received/message/channel/session/listener/register/allocate/copy/encrypt/decrypt 等。

**修复**：更正为正确拼写。

```c
// 违规 → 修复（trans_proxy_process_data.c:61）
TRANS_LOGI(TRANS_INIT, "proxy auth byteSize=%{public}u, mesageSize=%{public}u", ...);
→ TRANS_LOGI(TRANS_INIT, "proxy auth byteSize=%{public}u, messageSize=%{public}u", ...);
```

**输出**：直接修复。

**注意**：仅检查日志消息文本中的英文单词，不检查变量名、宏名、格式说明符（`%{public}d` 等）。

### L5. 日志内容与代码一致（case5）— 客观，直接修复

**检测**：日志消息描述的操作或对象与实际代码不符。典型场景：
- 代码调用 `SoftBusCalloc` 失败，日志却打印 `"SoftBusMalloc failed"`（函数名不匹配）
- 代码操作对象为 A，日志描述为 B（对象不匹配）

**修复**：更正日志消息使其与实际代码一致。需读取日志语句周围的代码上下文，确认实际操作（调用了什么函数、操作了什么对象）。

```c
// 违规（trans_session_manager.c:413-416，代码调用 SoftBusCalloc，日志却说 Malloc）→ 修复
SessionServer *newPos = (SessionServer *)SoftBusCalloc(sizeof(SessionServer));
if (newPos == NULL) {
    TransListDelete(sessionServerList);
    TRANS_LOGE(TRANS_CTRL, "SoftBusMalloc failed");
    ...
}
→ TRANS_LOGE(TRANS_CTRL, "SoftBusCalloc failed");
```

**输出**：直接修复。

**检测要点**：对每条错误/失败日志（`*_LOGE`/`*_LOGW` 含 failed/err/error），回溯触发该日志的代码路径，确认日志描述的操作/对象与实际代码一致。

## 主动整改模式工作流

### 输入解析

用户可提供路径、模块名，或不提供（默认全仓根目录）：
- **路径**：直接作为扫描根（文件或目录）。
- **模块名**：映射到 `core/` 子目录 — `transmission`→`core/transmission/`、`lnn`→`core/lnn/`、`disc`→`core/disc/`、`connection`→`core/connection/`、`auth`→`core/authentication/`。
- **未指定**：扫描仓库根目录下所有 `.c`/`.cpp`。

### 扫描流程

1. 解析范围输入，Glob 收集范围内的 `.c`/`.cpp` 文件列表。
2. 逐文件 Read 全文。
3. 逐条日志宏调用：识别日志宏调用 + 所在函数名（向上回溯最近的函数定义签名）。
4. 对每条日志依次检查 L2 → L3 → L5 → L4 → L1（先客观后主观）。
5. L2/L3/L4/L5 违规 → 直接修复（Edit 工具）。L1 违规 → 收入报告列表。
6. 全部扫描完成后，汇总输出：L1 报告 + L2/L3/L4/L5 已修复清单。
7. 用户确认 L1 报告项后批量修复。

### 关键技术点 — 识别"所在函数名"

对每条日志宏调用，向上回溯找到最近的函数定义签名，提取函数名。这是 L2（匹配当前函数名）和 L3（排除当前函数名、匹配其他函数名）的前提。

### L3 跨文件函数名匹配

case3 的无关函数名通常来自同文件的其他函数（如调用方）。优先在同文件内匹配函数名；若消息中的 CamelCase 标识符不在同文件定义中，再用 Grep 全仓检索确认是否为函数名。匹配到且非当前函数 → L3 违规。

### 汇总输出格式

```
日志整改结果 [范围: core/transmission/]:
== L1 待确认（主观精简）==
- trans_proxy_process_data.c:573
  原文: "unmatched normal slice received, head sliceNum=%{public}d, sliceSeq=%{public}d, ..."
  建议: "unmatched slice, sliceNum=%{public}d, sliceSeq=%{public}d"
  [确认修改?]

== L2/L3/L4/L5 已修复（直接）==
- trans_auth_lane_pending_ctl.c:75  L3: 移除无关函数名 "TransAuthWithParaAddLaneReqToList: "
- trans_auth_lane_pending_ctl.c:121 L2: 移除本函数名 "TransAuthWithParaAddLaneReqToList "
- softbus_proxychannel_listener.c:180 L2: 移除本函数名释义 "proxy channel opened "
- softbus_proxychannel_listener.c:183 L2: 移除本函数名释义 "proxy channel opened: "
- trans_proxy_process_data.c:61     L4: 拼写错误 "mesageSize" → "messageSize"
- trans_session_manager.c:416       L5: 内容不符 "SoftBusMalloc" → "SoftBusCalloc"（代码调用 SoftBusCalloc）

共修复 6 处, 待确认 1 处。
```

## 提交前检查模式

复用 L1/L2/L3/L4/L5 五条规则，仅扫描范围不同：
- **扫描对象**：`git show HEAD` 中新增/修改的行（`+` 开头），提取其中 `*_LOG[EDIW]` / `*_CHECK_AND_RETURN*_LOG[EDIW]` 调用。
- **函数名识别**：仍需回溯所属函数（通过 Read 该行所在文件的上下文）。
- **输出**：与 pr-compliance-check 同风格，逐条 PASS/FAIL + 建议改法。L2/L3/L4/L5 违规直接修正，L1 标注"建议精简，待确认"。
- **触发**：提交后、推送/PR 前；与 pr-compliance-check 并行执行，不互斥。

## 边界情况与例外

| 场景 | 处理 | 理由 |
|------|------|------|
| 函数名是失败操作主体（`"RegisterListener failed, ret=%d"`，当前函数调用了 RegisterListener） | 保留，不算 L3 违规 | 函数名提供诊断价值（哪个操作失败） |
| 函数名作为前缀标签（`"FuncName: copy failed"`） | L3 违规，移除 | 纯冗余标签，`:` 前缀是噪声信号 |
| 日志消息完全由函数名组成（移除后为空） | 移除函数名后补充实际操作语义 | 不能留空消息 |
| 多行日志宏（字符串跨行拼接） | 合并后整体检查 | 避免漏检跨行函数名 |
| 非函数名的 CamelCase 单词（如 `ProxyChannelInfo` 类型名） | 不算违规 | 类型名/变量名非函数名，需 Grep 确认是否为函数定义 |
| `TRANS_LOGD`（DEBUG 级） | 同样适用 L1/L2/L3/L4/L5 | DEBUG 日志也经 `__FUNCTION__` 注入，规则一致 |
| 纯数据日志无文字描述（如 `"laneReqId=%{public}u"`） | 不算 L1 违规 | 已是最精简形式 |
| 变量名/宏名含拼写不规范（如 `mesageSize` 作为变量名） | 不算 L4 违规 | L4 仅检查日志消息文本，不检查代码标识符 |
| 日志描述的函数名与代码一致但与函数语义有别（如代码用 `SoftBusCalloc`，日志说 `"calloc failed"`） | 不算 L5 违规 | 日志描述准确反映了实际调用 |

## Skill 结构

单 skill，主动整改为主线，提交前检查为末尾紧凑适配节。规则 L1/L2/L3/L4/L5 定义一次，两种模式共用。

```
~/.opencode/skills/dsoftbus-log-cleanup/
  SKILL.md    # 全部内容内联
```

## 测试方法

遵循 writing-skills 的 RED-GREEN-REFACTOR 方法论：
- **RED**：用 subagent 在无 skill 状态下运行整改场景（如"整改 trans_auth_lane_pending_ctl.c 的日志"），记录 baseline 行为——agent 是否遗漏 case2 释义型、是否误判 L3 合法例外、是否检测到 case4 拼写和 case5 内容不符。
- **GREEN**：写入 skill 后重跑同样场景，验证 agent 合规。
- **REFACTOR**：针对新发现 rationalization 补充明确反制。

## 成功标准

1. 主动整改模式能正确识别并修复 5 个已知案例（OnProxyChannelOpened case2、TransAuthWithParaAddLaneReqToList case2、FillTransAuthWithParaNode case3、mesageSize case4、TransListCopy SoftBusCalloc/Malloc case5）。
2. L1 主观项报告待确认，L2/L3/L4/L5 客观项直接修复。
3. 提交前检查模式正确从 diff 提取日志行并应用相同规则。
4. L3 合法例外（函数名是失败操作主体）不被误判为违规。
5. 覆盖所有 DSoftBus 日志宏前缀（TRANS/LNN/DISC/CONN/AUTH/COMM/SOFTBUS 等）。
