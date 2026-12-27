---
name: cpptlm-commit-gate-declaration
priority: P1
phase: phase-12
category: tooling
type: chore
状态: "🔀 **已转出机制侧**（2026-12-28 用户裁决：通用件 → rdd-workflow improvement `add-commit-gate-cmake-ctest-candidate`（已立，待 planner 审查）；本仓侧残留见文末 §残留 · 本稿原 AC 已按真实 schema 校正）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: 无
来源: 2026-12-27 C4 收尾实证（本仓 `.rddf/commit-gate.json` 不存在 ⇒ commit-gate 不设门禁；4 次提交均在“无验证”状态下完成）
生成时间: 2026-12-27
---

# cpptlm-commit-gate-declaration: 为本仓登记 commit-gate 验证声明

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)

> ## 🔀 转出说明（2026-12-28 用户裁决 · 机制侧 → rdd-workflow）
>
> **机制侧（通用件）已转出**：本稿的通用诉求（生成器覆盖 C++/CMake 形态、输出字段与治理仓 schema 对齐、
> 显式超时）改由 rdd-workflow 仓的 improvement **`add-commit-gate-cmake-ctest-candidate`** 承载
> （落点：`/workspace/main/rdd-workflow/.rddf/improvements/add-commit-gate-cmake-ctest-candidate.md`，
> 2026-12-28 已立 · 状态「待批准 · 待 planner metis 审查」· delta = `modified commit-gate-declaration-bootstrap`）。
> ⇒ **本仓不需要为通用件改任何代码**；R1 落地后重跑 `rddf commit-gate init` 即可。
>
> **本仓侧现状已消解原诉求**：`.rddf/commit-gate.json` **已存在且已 tracked**
> （引入 commit `b38c5691 chore(gate): 声明本仓 commit-gate（最小版：2 条秒级闸）`），
> 且两条已声明命令实测全绿（`weak_assertion_gate_check.sh` / `docs_sync_check.sh --strict`）
> ⇒ 原稿「本仓无声明 ⇒ 每次提交无机器级『已验证』前提」已不成立。
>
> **原稿 AC-1 与真实契约不符（已作废）**：治理仓 `lib/commit-gate.ts:1169-1184` 的 `CommitGateDeclaration`
> 只有 `verify_commands` / `timeout_ms?` / `known_failures?` / `inspection?` —— **无 `version` / `project_type` / `notes`**。
> 原 AC-1（「`version==1` + `project_type` + `notes`」）按字面**不可达**，已作废；
> 「分层/排除理由」的留痕落点改为**仓内文档**（原 AC-4 保留，落点不变）。
>
> **本仓侧残留（未完成，见 §残留）**：见文末。


## Why

**不做的代价**：`plugins/commit-gate.ts` 的明文语义是「未声明 ⇒ 三判据全不设门禁 ⇒ 放行」（`ADR-commit-verification-gate` D3:60）—— 这意味着本仓当前**每一次 `git commit` 都没有机器级“已验证”前提**；C4 本次 4 次提交能保持绿，靠的是执行者自律，而不是门禁。自律不抗遗忘、不中断、不可审计。

**为什么这是 P1 而不是“有空再说”**：本仓同时存在 (a) worktree-mode 并行 change、(b) 2851-case Catch2 全量回归耗时长、(c) 既有 6 条 CEP 基线红闸 —— 正是最容易出现“漏跑/误信/带红提交”的环境；门禁缺失会把这三者放大成静默回归。

**为什么不直接抄别的仓**：`verify_commands` 必须是**显式 argv** 且与本仓真实可执行入口一致；⛔ 不能用 `rddf commit-gate init` 生成的裸 `python3 -m pytest`（本仓 pytest 入口是 `cpptlm_config/tests/ cpptlm/tests/ test/python/`，且 `cpptlm/tests/` 是否纳入已由 C4 D1 裁决为“纳入”；同时 C++ 主回归是 `ctest`/Catch2，不是 pytest 单一入口）。


## What Changes

**In Scope**：

- 新增 `.rddf/commit-gate.json`（仓根单一声明点），字段按 commit-gate 契约：`version` / `project_type` / `verify_commands[]`（每条为显式 argv 数组，⛔ 不用 shell 字符串）/ `notes`（可选）。
- `verify_commands` 分层（建议，待裁决）：
  1. **快速必跑（commit 前）**：`bash scripts/test/weak_assertion_gate_check.sh`（C4 新增闸，秒级）+ `bash scripts/test/docs_sync_check.sh --strict`（秒级）；
  2. **构建+定向回归**：`cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（⚠️ 含 shell 展开——**不可**直接写进 argv；需改为固定 `-j2` 或包装脚本）+ 受影响标签/`ctest --test-dir build --output-on-failure -j2`；
  3. **Python 侧**：`python3 -m pytest cpptlm_config/tests/ cpptlm/tests/ test/python/ -q`（与 C4 AC-6 一致）。
- 明确声明“未声明 = 不设门禁”的现状在落盘后消失，并在 `notes` 里写明豁免/分层理由。
- 对“本仓存在 6 条既存 CEP 基线红闸（99/100/110/149/167/197）”给出处置：**要么**把 commit-gate 的 ctest 命令限定到排除集，**要么**先清红再设全量 ctest（⛔ 不得把已知红闸伪装成绿门禁）。

**Out of Scope**：

- ⛔ 不修改 `plugins/commit-gate.ts` / 门禁语义（那是 opencode-config 仓）。
- ⛔ 不在本 change 内清 6 条 CEP 基线红闸（归优先级 3 台账条目）。
- ⛔ 不把 `git push` 纳入自动门禁（push 仍须用户确认）。


## Capabilities

- **新增**：本仓 commit 的机器级“已验证”前置（可审计、可复现）。
- **消除**：“未声明 ⇒ 放行但其实没验证”这一静默缺口。


## Impact

- **正面**：阻断“忘跑测试就提交”；把 C4 形成的自律变成机制。
- **负面 / 风险**：若 `verify_commands` 设计过重（全量 2851 case 每次 commit 都跑）会显著拖慢迭代；若设计过轻又会漏。**关键裁决**：commit-gate 跑“快速子集”还是“全量”——建议默认快速子集 + CI/归档前全量，且在 `notes` 写明分层。
- **待裁决（阻塞落盘）**：
  1. `verify_commands` 的粒度（快速子集 / 全量 / 分层）；
  2. ctest 命令是否排除 6 条既存基线红闸（以及排除清单的权威来源）；
  3. build 并发参数如何表达为**显式 argv**（`-j2` 固定值 vs 包装脚本）；


## Acceptance

> ⚠ **AC-1 已按真实 schema 校正（2026-12-28）**：治理仓 `CommitGateDeclaration` **无 `version` 字段**
> ⇒ 原「`version==1`」判据作废，改为「`verify_commands` 为非空数组、每条为显式 argv 数组」。

- [ ] **AC-1**（校正后）：`.rddf/commit-gate.json` 存在且 `verify_commands` 为非空数组、每条为**显式 argv 数组**（无 shell 字符串）⇒ **当前已满足**（含 `timeout_ms`）。
- [ ] **AC-2**：声明的每条命令在 worktree clean build 基线下 **rc=0**（或对已登记排除项有显式、可审计的排除机制）⇒ **当前已满足**（两条已声明闸实测全绿）。
- [ ] **AC-3**：`python3 -m pytest ...` 命令与 C4 AC-6 口径一致（含 `cpptlm/tests/`，不含未声明路径）⇒ ⛔ **本条已失效**：声明当前**不含** pytest 命令（pytest 未进 `verify_commands`）⇒ 该判据随 §残留-2 的裁决而废止或改写。
- [ ] **AC-4**：文档化“分层/排除”理由（**仓内文档**，⛔ 非声明文件的 `notes` 字段 —— 该字段不存在）。
- [ ] **AC-5**：在一条“故意不满足前置”的提交上可观测到门禁拒绝（红测证据）；在满足前置时放行。

## 残留（本仓侧 · 2026-12-28 用户裁决后仍需裁决的 3 项）

| # | 残留项 | 说明 |
|---|---|---|
| 1 | `verify_commands` 的**粒度** | 当前 = 2 条秒级闸（`weak_assertion_gate_check.sh` + `docs_sync_check.sh --strict`）。是否加入 `ctest` / `python3 -m pytest cpptlm_config/tests/ cpptlm/tests/ test/python/ -q`？⛔ 成本高（全量 2851 case）⇒ 建议**快速子集 + 归档前全量**，分层理由落**仓内文档**（AC-4）。 |
| 2 | 6 条既存 CEP 基线红闸（99/100/110/149/167/197） | 通用机制**已就位**（治理仓 ADR D10：`known_failures` + `inspection`）。若要把 ctest 进声明，则须手写 `inspection.carrier`（仓内 tracked 脚本）并登记这 6 条 ⇒ **本仓侧工作量**；⛔ 不得把已知红闸伪装成绿门禁。 |
| 3 | build 并发参数的 argv 表达 | `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` **含 shell 展开 ⇒ 不可直接写进 argv**。落地形态须在「固定 `-j2`」与「仓内包装脚本」之间裁决（包装脚本更优：可随预算变化，且 argv 仍是显式数组）。 |

> ⛔ **AC-5 的取证注意**：门禁拒绝属**工具层**行为（`plugins/commit-gate.ts`），不在本仓可观测 ⇒
> 该 AC 需在治理仓侧或用「提交一条不满足前置的提交」实测，**不得**凭声明存在就判通过。
