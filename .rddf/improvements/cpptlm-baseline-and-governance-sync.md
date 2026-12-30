---
name: cpptlm-baseline-and-governance-sync
priority: P2
phase: phase-12
category: governance
type: fix
状态: "✅ **已批准**（2026-12-26 · user 会话指令「切 planner 起草 objective → 起提案 → 立项」· metis gap 分析已内联完成（6 检查面落盘于本文件六段）· 待 rdd-builder P0 生成 openspec proposal）"
主题: 工程健康度与技术债治理 (Health / Debt Remediation)
依赖: ADR-commit-verification-gate
来源: 2026-12-25 全量健康检查（登记册计数漂移 · commit-gate 未声明 · AGENTS.md ABI 自相矛盾 · deferral 无载体）
生成时间: 2026-12-26
---

# cpptlm-baseline-and-governance-sync: 基线数字归真 + commit 门禁落地 + 治理面载体补齐

**主题**: 工程健康度与技术债治理 (Health / Debt Remediation)


## 架构依据

### 4.1 登记册 §0.1 的活基线计数漂移（ctest 失败）

`cep_registry_baseline_check` 实测（2026-12-25）：

```
✗ [全仓主 spec] spec 总数: 文档 **152** ≠ 实测 151
✗ [全仓主 spec] 非 cep-* 数: 文档 **97** ≠ 实测 96
✓ [闸族] cep_*.sh 数=61 · cep_*.py 数=14 · 闸族合计=75
✓ [CEP 测试] test_cep_*.cc 数=90
✗ [OpenSpec] 已入库归档 change 目录数: 文档 **103** ≠ 实测 123
基线比对失败：2 项
```

载体 = `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` §0.1（per `obj-cep-platform.md` 的分工：
「本册 = **当前有效**的残余登记；台账 §11 的历史 Entry 里的 `R-*` 编号属**历史快照**」）。

⚠️ **实测口径校准**（2026-12-25 复核）：
- `ls -d openspec/specs/*/ | wc -l` = **151** ✓（文档写 152）
- `ls openspec/specs/ | wc -l` = **151** ✓
- 非 cep-* = 151 − 55 = **96** ✓（文档写 97）
- 已入库归档 change = `ls -d openspec/changes/archive/*/ | wc -l` = **123**（文档写 103，**差 20**）

⇒ **3 个数字全部需要刷新**，其中归档 change 数差 20（⇒ 近一个月的归档未被登记）。

### 4.2 `.rddf/commit-gate.json` 未声明 ⇒ commit 从不跑验证

`rddf doctor` 实测：

```
⚠️  [commit-gate] .rddf/commit-gate.json
    declaration missing
    Fix: 未声明 ⇒ 门禁三判据不设门禁（ADR D3 明文决策）⇒ 该仓的 commit 没有跑过任何验证命令。
```

per `ADR-commit-verification-gate` D3:60 —— 「未声明」是**明文决策**（不是 bug），
但**后果**是：⛔ **本仓所有 commit 从未跑过任何验证命令**（工具层三判据全不设门禁）。

⚠️ **陷阱**（2026-12-25 实测）：`rddf commit-gate init` 生成的默认是

```json
{"verify_commands": [["python3", "-m", "pytest"]]}
```

**裸 `pytest` 从仓根跑会收集 `cpptlm/tests/`** ⇒ 会撞上那 2 个失败 ⇒ 门禁恒红 ⇒ 团队会绕过门禁。
⇒ 必须**手写** `verify_commands`（给显式 argv：具体测试路径）。

### 4.3 AGENTS.md 的「23 ABI 冻结」与实际矛盾

AGENTS.md **KEY INVARIANTS** 节写：

> **23 ABI 冻结**：`include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 与 `include/abi/cpptlm_emulator.h` 零修改
> （仅可加 `[[deprecated]]` 属性）—— per ADR-DGPU-08 §2.3 / ADR-088 §D5。

**实测**：① `include/abi/cpptlm_emulator.h` 现有 **15 个** `cpptlm_emulator_*` 导出函数；
② 该文件在近 90 天被改过 **2 次** —— `5f25c012 feat(abi-slim): T-ABI-2 22→18 函数精简` 与
`241b7237 feat(abi-slim): P5-2 ABI 二级精简 18→15 + 宏化`；
③ 对应的 change `cpptlm-abi-slimming`（2026-09-16）与 `cpptlm-abi-secondary-slimming`（2026-09-17）
**均已归档** ⇒ 精简**有授权**（`ADR-DGPU-08` 已随之归档到 `docs-archived/adr/`）；
④ **AGENTS.md 自己的 D-AXI 段**写的是「**15 ABI** + 3 BAR」⇒ **同一文件内自相矛盾**；
⑤ `include/tlm_legacy/cluster/AGENTS.md` + `include/tlm_legacy/pcie/AGENTS.md` 也写「23 ABI 冻结」。

⇒ **不是「有人违规改了 ABI」，而是「AGENTS.md 的不变式声明没跟上授权过的变更」** ⇒ 本 change 改**声明**，
⛔ **不改 ABI**（15 个函数零改动）。

### 4.4 132 条 deferral 欠账没有汇总载体

`rddf doctor` 实测：

```
ℹ️  [deferral-registration] docs/audit/deferral-registration-census-2026-12-24.md
   count=132 terminal/historical deferrals (census)
```

⚠️ **机制澄清**（2026-12-25 实测源码）：
`skills/rdd-doctor/scripts/checks/deferral_registration_check.py:54` 是
`CENSUS_DOC = "docs/audit/deferral-registration-census-2026-12-24.md"`（**硬编码的仓内相对路径**），
且该 check **从不写盘**（无 `write_text`）⇒
① **本仓没有**汇总清单 ⇒ 132 条欠账散落在 `.rddf/improvements/`（124 份）与 `.rddf/reviews/`（245 份）里；
② doctor 给的 hint 指向的那个文件**实际存在于 rdd-workflow 工具仓**（内容是**另一个项目**的 108 条清单）
⇒ **指向错位**（修这个工具缺陷属于 **rdd-workflow 仓**，不在本仓 scope）。

⇒ 本 change 只需在**本仓**产出一份汇总载体，让 planner 能排期。

### 4.5 `cep_full_green_run_check` 红（已入库 run 的配置 hash 漂移）

实测输出：`✗ 非拓扑级 E2E run: config_sha256 与磁盘不一致` ⇒ 闸在 **exit 2**（基线不绿 ⇒ 变异无意义）。
⇒ 已入库的 `experimental/run-*/simulation_config.json` 记录的配置 hash 与**当前磁盘上的 config** 不一致。

## 范围

- **In-Scope**：
  1. **登记册 §0.1 三个计数**刷新为实测值（151 / 96 / 123）+ 标注**取数命令与日期**（per AGENTS.md「计数一律用命令取」）。
  2. **`.rddf/commit-gate.json` 手写声明**（⛔ **不用** `init` 的默认）⇒ `verify_commands` 给**显式 argv**：
     ctest 关键条目 + pytest 显式路径（⛔ 不含 `cpptlm/tests/`）。
  3. **AGENTS.md 的 ABI 不变式声明**修正为 15（含 `include/AGENTS.md` / `include/tlm_legacy/cluster/AGENTS.md` /
     `include/tlm_legacy/pcie/AGENTS.md` 的同款表述），并说明「23 → 18 → 15」有授权的演进史。
  4. **本仓 deferral 汇总清单**：`docs/audit/deferral-registration-census-2026-12-26.md`
     （⛔ **不指向**工具仓的另一份清单）。
  5. `cep_full_green_run_check` 的 **config_sha256 基线**对齐（按实测刷新已入库 run 的记录，或把漂移的 run 重新入库）。
- **Out-Scope**：
  - ⛔ **不改 `include/abi/cpptlm_emulator.h`**（15 个函数零改动 —— 这是**声明修正**，不是 ABI 变更）。
  - ⛔ **不改 rdd-workflow 工具仓**（doctor 的 hint 路径缺陷属于**那个仓**的 issue ⇒ 只在本仓产出自己的载体）。
  - ⛔ **不改 `obj-cep-platform.md` 的台账 §11**（append-only，且归 planner 维护 —— 本仓内改，但不改历史行）。
  - ⛔ **不删任何 deferral 条目**（本 change 只**汇总**，不裁决）。
  - ⛔ **不清理 `.git/lost-found`（451M）/ 分支 / `output/` 生成产物 / `compile_commands.json` symlink**
    ⇒ 这些是**独立的仓库卫生项**，见 backlog（objective §11 登记）。

## Why

**不做的代价**：① 登记册是 **CEP 的「剩余任务单一真源」**（其自述）⇒ 它的计数漂了 20 个归档 change
⇒ 任何依赖它做排期的决策都基于过期数据；② commit 门禁未声明 ⇒ **本仓的质量保证完全依赖人工自觉**
⇒ 本仓的评审文化（oracle→critic 双审）无法在 commit 层强制；③ AGENTS.md 是**每个 agent 都会读**的上下文
⇒ 它写着「23 ABI 冻结」而实际是 15 ⇒ 读它的 agent 会基于错误前提做判断（AGENTS.md 的注入成本 = 每会话 token）；
④ 132 条 deferral 无载体 ⇒ planner 永远知道「有 132 条」但**无法排期**。

**为什么 commit-gate 必须手写而不是 `init`**：`init` 的默认 `python3 -m pytest` 从仓根跑会收集
`cpptlm/tests/`（2 个失败）⇒ 门禁恒红 ⇒ 团队必然 `--no-verify` ⇒ **门禁比没有门禁更坏**。
⇒ `verify_commands` 必须给**显式 argv**（明确的测试集合）。

**为什么「只改声明不改 ABI」**：ABI 精简**有授权**（2 个已归档 change）⇒ 问题不在 ABI，在**声明没跟上**
⇒ 改声明是 1 行；改 ABI 是 0 行（不动）⇒ 改声明是唯一正确解。

**为什么 deferral 只汇总不裁决**：132 条里有大量是**已被后续 change 消解**的历史条目（终态文档里的旧措辞）⇒
逐条裁决需要逐份读 improvement + reviews（≈370 份文档）⇒ 是**独立工程量**⇒ 本 change 只产出载体 + 计数，
裁决交 planner 按 objective §10 排期。

**为什么 `output/` 生成产物 / `.git/lost-found` / 分支清理不做**：它们**不影响任何判据**
（不影响 ctest / pytest / 编译）⇒ 混进来会让本 change 的 AC 变模糊 ⇒ 单独登记为 backlog。

## What Changes

| # | 变更 | 文件 | 约束 |
|:--:|---|---|---|
| 1 | 登记册 §0.1 三计数刷新 | `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` | 每处附**取数命令** + 实测日期；⛔ 不得写死无出处的数字 |
| 2 | **手写** commit-gate 声明 | `.rddf/commit-gate.json`（新建 + tracked） | `verify_commands` 给显式 argv；⛔ 不得用 `init` 默认值；⛔ 不得含 `cpptlm/tests/` |
| 3 | ABI 不变式声明修正 | `AGENTS.md` · `include/AGENTS.md` · `include/tlm_legacy/cluster/AGENTS.md` · `include/tlm_legacy/pcie/AGENTS.md` | 「23 ABI 冻结」→「**15 ABI**（23→18→15 已授权演进，per `cpptlm-abi-slimming` / `cpptlm-abi-secondary-slimming`）」；⛔ 零 ABI 代码改动 |
| 4 | 本仓 deferral 汇总清单 | `docs/audit/deferral-registration-census-2026-12-26.md`（新建） | 逐条：来源文档 + 行号 + 短语 + 终态判定 + 建议动作；⛔ 不得复制工具仓那份的内容 |
| 5 | `cep_full_green_run_check` 基线对齐 | `experimental/run-*/simulation_config.json`（已入库的那几个）· 或该闸的基线文件 | 按实测重算；⛔ 不得改闸的判据 |

**第 2 项的门禁内容选择**：建议 `verify_commands` = ① `ctest --test-dir build -R '<关键条目集>'`
② `python3 -m pytest cpptlm_config/tests/ test/python/ -q` ⇒ **全绿且快**（⛔ 不含全量 ctest 17 分钟）。

## 关键场景

- **S1 登记册三计数归真**：GIVEN 当前 `obj-cep-platform-remaining.md` §0.1 的过期计数（152 / 97 / 103），WHEN 刷新为实测值并标注取数命令与日期，THEN `ctest -R cep_registry_baseline_check` 由 Failed 转 Passed，且每处计数旁有命令 + 日期。
- **S2 commit-gate 手写声明**：GIVEN `.rddf/commit-gate.json` 已 tracked，WHEN 读声明并逐条执行 `verify_commands`，THEN 为显式 argv、不含 `cpptlm/tests/`、不含裸 `python3 -m pytest`，且逐条 rc=0。
- **S3 ABI 声明归真**：GIVEN `include/abi/cpptlm_emulator.h` 实测 15 个导出函数，WHEN 改 4 份 AGENTS.md 的声明，THEN `grep -rn '23 ABI'` 输出为空且 `include/abi/` 零 diff。
- **S4 deferral 汇总载体**：GIVEN 132 条历史 deferral，WHEN 新建 `docs/audit/deferral-registration-census-2026-12-26.md`，THEN 条目数 ≥132、每条含 {来源文档, 行号, 短语, 终态判定, 建议动作} 五要素、不含工具仓「共 108 条」字样。
- **S5 基线对齐与无回归**：GIVEN 已入库 run 的 config hash 漂移，WHEN 对齐基线并跑全量 ctest，THEN `cep_full_green_run_check` 由 Failed 转 Passed、全量 ctest 失败集 ⊆ 修复前 7 条（预期移出 2 条）、未新增 `.gitignore` 规则。

## Acceptance

- [ ] **AC-1**：**登记册三计数 == 实测** —— 取数：`ctest --test-dir build -R cep_registry_baseline_check` → **Passed**
      （基线：Failed，报「文档 152≠151 / 97≠96 / 103≠123」）。
- [ ] **AC-2**：登记册每个计数**旁附取数命令与日期** —— 取数：人工核对 §0.1 的 3 处计数各带
      `ls -d openspec/specs/*/ | wc -l` / `ls openspec/changes/archive/*/ | wc -l` 之类的命令与实测日期。
- [ ] **AC-3**：**`.rddf/commit-gate.json` 存在且 tracked** —— 取数：`ls .rddf/commit-gate.json` 成功
      **且** `git ls-files .rddf/commit-gate.json` 有输出。
- [ ] **AC-4**：**commit-gate 的 verify_commands 是显式 argv 且不含 `cpptlm/tests/`** —— 取数：
      读 `.rddf/commit-gate.json`；⛔ 若 `verify_commands` 含裸 `python3 -m pytest`（无路径）⇒ 判失败；
      ⛔ 若含 `cpptlm/tests` ⇒ 判失败。
- [ ] **AC-5**：**commit-gate 的验证命令当前全绿** —— 取数：逐条执行 `verify_commands` ⇒ rc 全为 0。
- [ ] **AC-6**：**AGENTS.md 的 ABI 声明 == 实测** —— 取数：
      `grep -o 'cpptlm_emulator_[a-z_]*(' include/abi/cpptlm_emulator.h | sort -u | wc -l` == 15
      **且** `grep -rn '23 ABI' AGENTS.md include/AGENTS.md include/tlm_legacy/*/AGENTS.md` 输出为空
      （⛔ 仍写「23 ABI」判失败）。
- [ ] **AC-7**：**ABI 零 diff** —— 取数：`git diff --name-only | grep 'include/abi/'` 输出为空；
      `git diff --stat -- include/abi/cpptlm_emulator.h` 为空。
- [ ] **AC-8**：**deferral 汇总清单存在且条数 == 132** —— 取数：清单存在，条目行数 ≥ 132，
      且每条含 {来源文档, 行号, 短语, 终态判定, 建议动作} 五要素；⛔ 清单内**不得**出现工具仓那份的
      「共 108 条」字样（那是指向错位）。
- [ ] **AC-9**：`ctest --test-dir build -R cep_full_green_run_check` → **Passed**（基线：Failed）。
- [ ] **AC-10**：**ctest 无回归** —— 取数：全量 ctest 的失败条目集合 ⊆ 修复前的 7 条
      （**预期移出 `cep_registry_baseline_check` 与 `cep_full_green_run_check` 两条**）。
- [ ] **AC-11**：**未新增任何全局忽略** —— 取数：`git diff --name-only | grep -E '\.gitignore$'` 输出为空
      （本 change 不动忽略规则；`.git/lost-found` 等清理走 backlog）。

## Capabilities

- **新增**：
  - **commit 层的验证门禁**（`.rddf/commit-gate.json`）—— 本仓首次具备「commit 必跑验证」的机器面。
  - **本仓 deferral 欠账的汇总载体**（132 条 · 可排期）。
- **恢复**：登记册作为「CEP 剩余任务单一真源」的**计数可信度** · AGENTS.md 作为 agent 上下文的**事实准确性**。
- **澄清**：ABI 15 个函数的**授权演进史**（23 → 18 → 15，各有已归档 change 背书）。

## Impact

- **正面**：
  - commit 从此**必跑验证** ⇒ 质量保证从「流程约定」变「机器强制」。
  - 登记册计数归真 ⇒ CEP 排期基于真数据（当前差 20 个归档 change）。
  - AGENTS.md 不再自相矛盾 ⇒ 减少每个 agent 会话的一次错误前提（AGENTS.md 注入成本 = 每会话 token）。
  - 132 条 deferral 可排期 ⇒ 长期欠账从「数字」变成「清单」。
- **负面 / 风险**：
  - **commit 门禁会让提交变慢**（验证命令耗时）⇒ `verify_commands` 刻意只选**关键且快**的集合
    ⇒ ⛔ 不得塞全量 ctest（17 分钟）。
  - **门禁一旦恒红，团队会绕过** ⇒ AC-5 要求「当前全绿」；⛔ 若某条验证命令在本机红 ⇒ 先修再声明。
  - **132 条清单的「终态判定」需要逐份读文档** ⇒ 374 份（124 + 245）⇒ 是**中等工程量**；
    ⚠️ 若工期不足 ⇒ 按 §10 登记 deferral（⛔ 不得产出「只抄数量、不逐条判定」的清单 —— 那等于把 doctor 的
    错位引用搬进本仓）。
- **影响面**：`AGENTS.md`（+3 个子目录 AGENTS.md）· `.rddf/roadmap/objectives/obj-cep-platform-remaining.md` ·
  `.rddf/commit-gate.json`（新建）· `docs/audit/`（新建）· `experimental/run-*/`（少量）。
  **零生产代码改动** · **零 ABI 改动**。
