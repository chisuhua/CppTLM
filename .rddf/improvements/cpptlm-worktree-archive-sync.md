---
name: cpptlm-worktree-archive-sync
priority: P1
phase: phase-12
category: tooling
type: fix
状态: "🟡 **本仓侧已实施**（2026-12-28 · 用户裁决「继续实施改进 1/2/3」· builder 侧：3 个**运行时依赖**的归档目录 force-add 入库 + 新增防复发闸 `archive_runtime_dep_check.py`（3 判据面 + 4 变异自测 · 已注册 ctest）+ 登记册 §0.1 刷新 + 台账 Entry #590；机制侧已转出 rdd-workflow `add-worktree-context-parity-check`（已立，待 planner 审查）；⛔ 残留见文末 §残留）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: 无
来源: 2026-12-27 C4 收尾实证（worktree 缺 102 个 gitignored 归档件 ⇒ CEP 契约测试 6 条假红；C3 亦有同因 3 条）
生成时间: 2026-12-27
---

# cpptlm-worktree-archive-sync: 消除 worktree 模式下的归档件缺失假红

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)

> ## 🔀 机制侧转出说明（2026-12-28 用户裁决）
>
> **通用件已转出**：本稿的**机制侧**诉求（worktree 建立时按声明式清单携带「被 gitignore 但被仓内判据依赖」的子树 +
> worktree ↔ 主仓的上下文 parity 机判检出 + doctor 识别 `openspec/` 下的子路径排除形态）改由 rdd-workflow 仓的
> improvement **`add-worktree-context-parity-check`** 承载
> （落点：`/workspace/main/rdd-workflow/.rddf/improvements/add-worktree-context-parity-check.md`，
> 2026-12-28 已立 · 状态「待批准 · 待 planner metis 审查」· delta = `added worktree-context-parity`）。
>
> **本仓侧保留的范围**（不变）：方案 A（纳入 git 跟踪）/ 方案 B（同步）的**取舍** + `.gitignore` 改动
> + CEP 契约测试的回归验证（读归档件作判据的语义不在本稿范围）。
> ⚠ **方案 A 与 `.gitignore:55-63` 的既有约定直接冲突**：那段注释要求「⏸ 暂存归档」必须 `git add -f` 入库
> （不入库则引用断链）⇒ A 实为「把例外升格为常态」⇒ 选 A 必须同时改那段注释与其契约。
>
> ⚠ **AC-3 的落点已改**：若选方案 B，「写入 builder/worktree 流程文档」的落点在 **rdd-workflow 仓**
> （`skills/rdd-builder/`），**不在本仓** ⇒ 本仓只能引用机制，不得声称已改本仓流程文档。

## 实施结果（2026-12-28 · builder 侧）

**处置口径 = 方案 A 的**收窄版**（只入库「运行时依赖面」的归档目录）**：

| 项 | 结果 |
|---|---|
| 入库目录（3 个 / 16 件） | `2026-10-25-cpptlm-cep-directory-ordering-plane`（6）· `2026-10-25-cpptlm-cep-stub-cache-core`（5）· `2026-10-25-cpptlm-cep-poc-spike`（5） |
| 选取口径 | **运行时读取面**（去注释后的源码字面量 + 按 change 名扫 archive）—— 这 3 个目录是 `test_cep_ordering_point_checker` / `test_cep_sharer_tracker_base` / `test_cep_stub_cache_core` / `test_cep_scenario_anchor_reconciliation` / `test_cep_poc_spike_verification` 的**判据输入** |
| ⛔ **未**做 | 全部 231 个目录入库（≈11 MB）—— 注释/文档引用面（**48 个目录 / 2.19 MB**）属「可解析性」面 ⇒ 归 backlog `cpptlm-arch-doc-proposal-adr-convergence`（改进 3），**另案** |
| ⛔ **未**改 | `.gitignore` 排除面（归档件「默认不入库」约定不动 —— 本次是 **force-add 例外**，与 2026-12-15 裁决同形）；任何 CEP 测试的**判据语义** |
| **防复发闸** | `scripts/test/archive_runtime_dep_check.py` —— 3 判据面（① 运行时字面量路径依赖 ② 按名扫描依赖 ③ ⏸ 暂存归档契约）+ 可审计排除台账 `archive_runtime_dep_exclude.txt` + **4 项决定性变异自测**（`--selftest` · fixture 仓零污染）；已注册 ctest（`archive_runtime_dep_check` + `..._selftest`） |
| **配套刷新** | 登记册 `obj-cep-platform-remaining.md` §0.1「OpenSpec」行：归档 **103 → 132**（CEP **44 → 47**）· 口径未变 · 台账 **Entry #590** |

**为什么此前无闸覆盖**：`cep_doc_ref_check.sh:165` 早已把 `openspec/changes/archive/` **整目录豁免**
（理由：未 force-add 的归档路径在干净 clone 中**不可判**）⇒ 「运行时依赖面」落在两个闸的间隙里 ⇒ 本次补闸。

## 残留（仍待裁决）

| # | 残留项 | 说明 |
|---|---|---|
| 1 | **方案 A 的完整口径** | 本次只入库**运行时依赖面**；是否把**全部**归档目录入库（解 `.gitignore:64` 的例外条款）或把「例外条款」改成「默认入库」⇒ 需裁决（影响 ≈11 MB 仓库体积 + `.gitignore` 契约文本）。 |
| 2 | **注释/文档引用面的 48 个目录 / 2.19 MB** | 「读者按旧路径打不开」的可解析性问题 ⇒ 归改进 3（`cpptlm-arch-doc-proposal-adr-convergence`）的 D6 闸面，**不在本稿**。 |
| 3 | **机制侧通用件** | rdd-workflow `add-worktree-context-parity-check`（已立 · 待 planner 审查）—— 本仓的清单式 carry + parity 检出依赖它落地。 |


## Why

**不做的代价**：`openspec/changes/archive/` 被 `.gitignore:64` 忽略（`openspec/changes/archive/`），而 builder 的 worktree 由 `git worktree add` 从 HEAD 建立 ⇒ **gitignored 归档件不会出现在 worktree**。但仓内 CEP 契约测试（如 `test_cep_ordering_point_checker.cc` / `test_cep_scenario_anchor_reconciliation.cc` / `test_cep_stub_cache_core.cc`）会读取归档目录下的 spec/设计件作为判据输入 ⇒ worktree 内**必然假红**。

**实证（不是推测）**：
- C4（2026-12-27）：worktree 首轮全量测试 6 条失败（`[cep][ordering-point]` / `[cep][scenario-reconciliation]` / `[cep][stub-cache-core]`），根因均为读不到归档件；从主仓 `cp -rn openspec/changes/archive/` 到 worktree 后复跑 **344 assertions / 26 cases 全绿**。失败集合与 C4 改动无关。
- C3（2026-12-26）：worktree 基线 9 条失败中有 3 条为 archive 缺失特有（`cep_stub_cache_core` / `cep_scenario_anchor_reconciliation` / `cep_all`）。
- 主仓实测：`git ls-files openspec/changes/archive | wc -l` = 607（tracked 记录），但 `ls openspec/changes/archive | wc -l` = 128；worktree 中缺失 102 个目录（`comm -23` 计数）。

**危害**：每个 worktree-mode change 都要先“人肉识别并剔除假红”，否则 AC-8「无新增失败」无法判定；这会把真实回归淹没在环境噪声里。


## What Changes

**In Scope**（二选一裁决后落地其一）：

- **方案 A（推荐）**：把 `openspec/changes/archive/` **纳入 git 跟踪**（移除/收窄 `.gitignore:64`，把现存归档件 `git add`）。优点：worktree 天然一致、无需同步脚本；与 C3/C4 已实际 `git add -f` 补归档件的做法一致。代价：仓库体积增加（当前 archive ~11MB）。
- **方案 B**：保留 gitignore，但在 worktree 创建/phase2 进入时**自动同步**归档件（`rsync -a --ignore-existing <main>/openspec/changes/archive/ <wt>/openspec/changes/archive/` 或等价），并在 `phase2_execute`/builder 文档里固化。代价：多一条隐式前置，离线/裸拷贝场景仍可能漏。

**Out of Scope**：

- ⛔ 不修改 CEP 测试的判据语义（测试读归档件是合理的契约锚定）。
- ⛔ 不顺手清理 archive 内容。


## Capabilities

- **新增**：worktree-mode 下 `ctest`/Catch2 基线可直接与 main 对照（无环境假红）。
- **消除**：C3/C4 式“先复制 102 个目录再重跑”的手工步骤。


## Impact

- **正面**：AC-8 判定可机判；降低并行 change 的验证成本。
- **负面 / 风险**：方案 A 增加仓库体积；方案 B 增加 worktree 生命周期耦合。
- **待裁决**：A 或 B；若 A，是否只跟踪 `spec.md/proposal.md/design.md/tasks.md` 等契约文件而继续忽略大体积附件（需先盘点 archive 内容类型/体积）。


## Acceptance

- [ ] **AC-1**：从 main 新建一个 worktree 后，`ctest` 中不再出现“缺归档件导致的 CEP 契约测试失败”（以 C4 复现集 `test_cep_ordering_point_checker` / `test_cep_scenario_anchor_reconciliation` / `test_cep_stub_cache_core` 为回归样本）。
- [ ] **AC-2**：所选方案对既有 `cep_freeze_check` / archive 相关闸无回归。
- [ ] **AC-3**：方案写入 builder/worktree 流程文档（或以 git 跟踪本身消除该前置），不再依赖口头约定。
