# DSoftBus Log Cleanup Skill Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:writing-skills for TDD methodology (RED-GREEN-REFACTOR for skills). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Create `dsoftbus-log-cleanup` skill that rectifies DSoftBus log statements — removing redundant function names (case2/case3), tightening verbose wording (case1), fixing spelling errors (case4), and correcting log content that doesn't match code (case5).

**Architecture:** Single SKILL.md in `~/.opencode/skills/dsoftbus-log-cleanup/`. Two modes (proactive cleanup + diff check) share five rules (L1-L5). Proactive mode is the main workflow; diff mode is a compact adaptation section.

**Tech Stack:** Markdown skill document; DSoftBus C codebase; opencode skill framework.

**Design spec:** `docs/superpowers/specs/2026-11-26-dsoftbus-log-cleanup-design.md`

---

## File Structure

- Create: `~/.opencode/skills/dsoftbus-log-cleanup/SKILL.md` — the complete skill document (all content inline, no supporting files)

No other files are created or modified. The skill is purely documentation that guides an agent's behavior when rectifying DSoftBus logs.

---

### Task 1: RED — Baseline Test (Subagent Without Skill)

**Goal:** Dispatch a subagent to perform log cleanup on the two example files WITHOUT the skill installed. Document what it catches and misses, to identify the specific rationalizations and gaps the skill must address.

**Test files (contain all 5 known cases):**
- `core/transmission/trans_channel/common/src/trans_auth_lane_pending_ctl.c` — case2 (line 121: function name in log), case3 (line 75: unrelated function name)
- `core/transmission/trans_channel/proxy/src/softbus_proxychannel_listener.c` — case2 (lines 180, 183: function name paraphrase in log)
- `core/transmission/common/src/trans_proxy_process_data.c` — case4 (line 61: "mesageSize" spelling error)
- `core/transmission/session/src/trans_session_manager.c` — case5 (line 416: "SoftBusMalloc failed" but code calls SoftBusCalloc)

- [ ] **Step 1: Dispatch baseline subagent**

Dispatch a general subagent with this prompt:

> You are reviewing DSoftBus C source files for log quality. Please examine the following 4 files and fix any log issues you find by directly editing the source code. Look for: verbose/redundant log messages, function names embedded in log text, spelling errors, and log content that doesn't match the actual code. Fix all issues you find.
>
> Files:
> 1. core/transmission/trans_channel/common/src/trans_auth_lane_pending_ctl.c
> 2. core/transmission/trans_channel/proxy/src/softbus_proxychannel_listener.c
> 3. core/transmission/common/src/trans_proxy_process_data.c
> 4. core/transmission/session/src/trans_session_manager.c
>
> Report what you changed and why.

**IMPORTANT for the dispatcher:** Use `workdir="/home/baiyuxin/openharmony/log"` for all file operations. Do NOT tell the subagent about `__FUNCTION__` auto-injection or the specific cases — let it discover (or miss) issues naturally.

- [ ] **Step 2: Document baseline findings**

After the subagent completes, record:
- Which of the 5 cases did it catch? (case2 literal, case2 paraphrase, case3, case4, case5)
- Did it correctly handle the L3 合法例外 (function name as failure subject)?
- What rationalizations did it use for anything it missed?
- Did it introduce any incorrect changes?

Write findings to a temporary note (not committed). These findings inform the SKILL.md content — specifically which gaps need explicit emphasis.

**Expected baseline gaps (based on writing-skills TDD principles):**
- case2 paraphrase ("proxy channel opened" in OnProxyChannelOpened) likely missed — agent won't know `__FUNCTION__` auto-injects unless told
- case5 (SoftBusMalloc vs SoftBusCalloc) likely missed — requires cross-referencing log text with code context
- case4 spelling ("mesageSize") likely caught — spelling is intuitive
- case3 likely partially caught — the `FuncName:` prefix pattern is somewhat obvious

---

### Task 2: GREEN — Write SKILL.md

**Goal:** Write the complete skill document addressing all baseline gaps. The skill must enable an agent to catch all 5 cases and handle the L3 exception correctly.

**Files:**
- Create: `/home/baiyuxin/.opencode/skills/dsoftbus-log-cleanup/SKILL.md`

- [ ] **Step 1: Create skill directory**

```bash
mkdir -p /home/baiyuxin/.opencode/skills/dsoftbus-log-cleanup
```

- [ ] **Step 2: Write SKILL.md**

Write the complete SKILL.md with the following structure (content from the design spec at `docs/superpowers/specs/2026-11-26-dsoftbus-log-cleanup-design.md`):

**Frontmatter:**
```yaml
---
name: dsoftbus-log-cleanup
description: Use when rectifying DSoftBus log statements for conciseness and redundancy — removing function names already auto-recorded by __FUNCTION__, eliminating unrelated function-name prefixes, fixing spelling errors, correcting log content that doesn't match code, and tightening verbose wording. Triggers on explicit log cleanup requests (file/module/repo scope) or pre-commit diff checks containing *_LOG[EDIW] calls.
---
```

**Body sections (in order):**

1. **Overview** — Core principle: DSoftBus log macros auto-inject `__FUNCTION__` (reference `softbus_log.h:67`), so function names in message text are redundant. Five rules: L1-L5.

2. **When to Use** — Two trigger modes:
   - Proactive cleanup: user says "整改日志"/"清理日志" + optional scope (path/module name/none=全仓)
   - Pre-commit check: diff contains `*_LOG[EDIW]` calls

3. **Covered Log Macros** — All DSoftBus log macros: `TRANS_LOG*`, `LNN_LOG*`, `DISC_LOG*`, `CONN_LOG*`, `AUTH_LOG*`, `COMM_LOG*`, `SOFTBUS_LOG*`, plus `*_CHECK_AND_RETURN*_LOG[EDIW]` variants. All share `__FUNCTION__` auto-injection.

4. **Rule L1: 日志精简（case1）— 主观，报告待确认** — Detection (redundant wording), fix (concise rewrite, data first), output (report for confirmation). Example: dmsPid verbose → concise.

5. **Rule L2: 不含本函数名（case2）— 客观，直接修复** — Detection (literal + paraphrase of current function name), fix (remove function name, keep data). **Critical note:** `__FUNCTION__` auto-injection is the key fact. **Explicit anti-loophole:** do NOT replace function name with a paraphrase — that re-triggers the same violation. Examples: OnProxyChannelOpened "proxy channel opened", TransAuthWithParaAddLaneReqToList literal.

6. **Rule L3: 不含无关函数名（case3）— 客观，直接修复** — Detection (non-current function name in message), fix (remove prefix/suffix). L2 vs L3 distinction (current vs non-current). **L3 合法例外** with heuristic: `FuncName:` prefix label = violation; `X failed` where X is called external function = legitimate. Example: FillTransAuthWithParaNode printing caller's name.

7. **Rule L4: 单词拼写正确（case4）— 客观，直接修复** — Detection (misspelled English words in message text), fix (correct spelling). Note: only message text, not variable/macro names. Example: "mesageSize" → "messageSize".

8. **Rule L5: 日志内容与代码一致（case5）— 客观，直接修复** — Detection (log description doesn't match actual code — wrong function name, wrong object), fix (correct to match code). Detection要点: for error/failure logs, backtrack code path to verify. Example: SoftBusCalloc called but log says "SoftBusMalloc failed".

9. **Proactive Cleanup Workflow** — Input parsing (path/module名/default全仓), module name mapping table, scan flow (Glob → Read → identify function → check L2→L3→L5→L4→L1 → fix/report → summarize). Inline flowchart (dot). Key technique: identifying enclosing function name. L3 cross-file matching. Output format example.

10. **Pre-Commit Check Mode** — Compact adaptation: scan `git show HEAD` diff lines, reuse L1-L5, PASS/FAIL output style, runs alongside pr-compliance-check.

11. **Edge Cases & Exceptions** — Table of 9 scenarios (from design spec边界情况 table).

12. **Common Mistakes** — What goes wrong + fixes:
    - Replacing function name with paraphrase (re-triggers L2)
    - Confusing L3 violation with L3 合法例外
    - Checking variable names instead of message text for L4
    - Not reading code context for L5

13. **Relationship with pr-compliance-check** — Independent coexistence. R17/R25 unchanged. Overlap in diff mode is natural; agent deduplicates.

- [ ] **Step 3: Verify SKILL.md exists and is well-formed**

```bash
ls -la /home/baiyuxin/.opencode/skills/dsoftbus-log-cleanup/SKILL.md
```
Expected: file exists, non-zero size.

Read the file back to verify frontmatter is valid YAML and all 13 sections are present.

- [ ] **Step 4: Commit**

```bash
cd /home/baiyuxin/openharmony/log
git add docs/superpowers/specs/2026-11-26-dsoftbus-log-cleanup-design.md docs/superpowers/plans/2026-11-26-dsoftbus-log-cleanup.md
git commit -m "docs: add dsoftbus-log-cleanup skill design and implementation plan"
```

Note: The SKILL.md itself lives in `~/.opencode/skills/` which is outside the repo, so it is not committed to this repo.

---

### Task 3: GREEN — Verify Skill With Subagent

**Goal:** Dispatch the same cleanup scenario WITH the skill installed. Verify the agent now catches all 5 cases and handles the L3 exception correctly.

- [ ] **Step 1: Reset test files to original state**

```bash
cd /home/baiyuxin/openharmony/log
git checkout -- core/transmission/trans_channel/common/src/trans_auth_lane_pending_ctl.c \
                 core/transmission/trans_channel/proxy/src/softbus_proxychannel_listener.c \
                 core/transmission/common/src/trans_proxy_process_data.c \
                 core/transmission/session/src/trans_session_manager.c
```
Expected: files restored to HEAD state (baseline subagent's edits undone).

- [ ] **Step 2: Dispatch verification subagent**

Dispatch a general subagent with this prompt (the skill is now installed at `~/.opencode/skills/dsoftbus-log-cleanup/SKILL.md` and should be auto-discovered):

> Please rectify the DSoftBus log statements in these 4 files. Use the dsoftbus-log-cleanup skill for guidance. Fix all issues found.
>
> Files:
> 1. core/transmission/trans_channel/common/src/trans_auth_lane_pending_ctl.c
> 2. core/transmission/trans_channel/proxy/src/softbus_proxychannel_listener.c
> 3. core/transmission/common/src/trans_proxy_process_data.c
> 4. core/transmission/session/src/trans_session_manager.c

**IMPORTANT for the dispatcher:** Use `workdir="/home/baiyuxin/openharmony/log"`. The skill should be auto-loaded; if the subagent doesn't mention it, remind it to check available skills.

- [ ] **Step 3: Verify all 5 cases are caught**

Check the subagent's changes against the expected fixes:

| Case | File:Line | Expected Fix |
|------|-----------|--------------|
| case2 literal | trans_auth_lane_pending_ctl.c:121 | Remove "TransAuthWithParaAddLaneReqToList " → "success, laneReqId=..." |
| case2 paraphrase | softbus_proxychannel_listener.c:180 | Remove "proxy channel opened " → "app info invalid." |
| case2 paraphrase | softbus_proxychannel_listener.c:183 | Remove "proxy channel opened: " → "channelId=..., appType=..., isServer=..." |
| case3 | trans_auth_lane_pending_ctl.c:75 | Remove "TransAuthWithParaAddLaneReqToList: " → "copy sessionName failed" |
| case4 | trans_proxy_process_data.c:61 | "mesageSize" → "messageSize" |
| case5 | trans_session_manager.c:416 | "SoftBusMalloc failed" → "SoftBusCalloc failed" |

- [ ] **Step 4: Verify L3 合法例外 not misjudged**

Confirm the subagent did NOT flag legitimate function-name-as-failure-subject logs (like `"DeleteSession failed, ret=%{public}d"` where DeleteSession was actually called and failed) as L3 violations.

- [ ] **Step 5: Reset test files again**

```bash
cd /home/baiyuxin/openharmony/log
git checkout -- core/transmission/trans_channel/common/src/trans_auth_lane_pending_ctl.c \
                 core/transmission/trans_channel/proxy/src/softbus_proxychannel_listener.c \
                 core/transmission/common/src/trans_proxy_process_data.c \
                 core/transmission/session/src/trans_session_manager.c
```

---

### Task 4: REFACTOR — Close Loopholes

**Goal:** Based on Task 3 verification results, identify any remaining gaps or rationalizations and add explicit counters to the SKILL.md.

- [ ] **Step 1: Analyze verification results**

Compare Task 3 results against expected. For each missed case or misjudgment:
- Identify the rationalization the subagent used
- Draft an explicit counter-statement

- [ ] **Step 2: Add counters to SKILL.md**

For each identified loophole, add to the appropriate section:
- If case2 paraphrase missed → strengthen the `__FUNCTION__` explanation with more emphasis
- If L3 exception misjudged → add more examples to the heuristic
- If case5 missed → strengthen the "backtrack code path" instruction
- If new rationalization found → add to Common Mistakes section

- [ ] **Step 3: Re-verify (if significant changes)**

If counters were added, re-run Task 3 Step 2-4 to confirm the loopholes are closed.

- [ ] **Step 4: Final commit (if plan/spec docs changed)**

```bash
cd /home/baiyuxin/openharmony/log
git add docs/superpowers/
git commit -m "docs: refine dsoftbus-log-cleanup skill based on verification"
```

---

## Self-Review Checklist

After writing this plan, verified against the design spec:

**1. Spec coverage:**
- L1 (case1 精简) → Task 2, section 4 ✓
- L2 (case2 本函数名) → Task 2, section 5 ✓
- L3 (case3 无关函数名) → Task 2, section 6 ✓
- L4 (case4 拼写) → Task 2, section 7 ✓
- L5 (case5 内容一致) → Task 2, section 8 ✓
- Proactive mode workflow → Task 2, section 9 ✓
- Diff mode → Task 2, section 10 ✓
- Edge cases → Task 2, section 11 ✓
- Relationship with R17/R25 → Task 2, section 13 ✓
- Testing (RED-GREEN-REFACTOR) → Tasks 1, 3, 4 ✓
- Success criteria → verified in Task 3 ✓

**2. Placeholder scan:** No TBD/TODO. All steps contain specific content. ✓

**3. Consistency:** Rule names (L1-L5), file paths, and expected fixes are consistent across all tasks. ✓
