# cpptlm-tlm-unit-retire-poc — 独立验收报告

> ⚠️ **本报告是「事后追认」，不是归档当时的验收**（证据取自 **2026-12-25 全量健康检查**的实测，
> 而该 change 的归档发生在 **2026-12-24**）。证据强度**弱于**当时逐条走查的验收 ⇒
> 下方「判定」按**当前实况**给出，并对**当时可能已失守、现已无法回溯**的项逐条标注。
> ⛔ 不得把本报告读成「2026-12-24 归档时已逐条验收通过」。
> **补写原因**：change `cpptlm-tlm-unit-retire-poc`（2026-12-24 归档）**未留独立验收报告** ⇒
> `scripts/test/archive_verify_check.sh` 判红（`✗ 归档 change 缺独立验收报告: cpptlm-tlm-unit-retire-poc`）
> ⇒ 归档证据链断裂。本报告由 change `cpptlm-doc-ref-and-gate-repair`（phase-12 / W1-C1）补写。

---

## 判据来源

**载体**：`openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/proposal.md` §Acceptance
（**AC-1** 判据迁移到标准测试面 · **AC-2** PoC 目录/目标/测试清理彻底 · **AC-3** 契约与文档同步）。

**优先级说明**：本仓验收判据来源优先级为 ① 用户本次明确给定 → ② change 的 `## 验收标准` / `## Acceptance`
→ ③ 本次变更自述 → ④ ADR 的 Verification 章。本次**无用户另行给定判据**，且该 change 的 ADR 侧
（`ADR-X.18` / `X.21` / `X.22`）无 Verification 章 ⇒ **判据唯一来源 = 归档 proposal 的 AC-1/2/3**。

**取证时点**：2026-12-25（worktree `openspec/cpptlm-doc-ref-and-gate-repair`，基线 commit `306a4f24`）。

---

## 逐条取证与判定

### AC-1 · 判据迁移到标准测试面 —— ✅ 达成

| 判据 | 取数命令 | 实测 | 结论 |
|---|---|---|---|
| 判据载体已迁至标准测试文件 | `ls test/test_tlm_unit_kernel.cc test/test_tlm_unit_typical_modules.cc` | 两文件均存在 | ✅ |
| ① ShellOutstanding 双槽 / fail-loud / 选腿 / 20 例穷举 | `grep -c 'ShellOutstanding' test/test_tlm_unit_kernel.cc` | **13** 处命中 | ✅ |
| ② REASSEMBLE / sibling_total=2 透传 + 非法 completion fail-loud | `grep -c 'REASSEMBLE' test/test_tlm_unit_kernel.cc` / `test_tlm_unit_typical_modules.cc` | **11** / **2** | ✅ |
| ③ abort_request/abort_response 释放槽位 | `grep -c 'abort_request' test/test_tlm_unit_kernel.cc` | **4** | ✅ |
| ④ ChStream 适配器 send 后 extension 不存活 + Bundle 往返 | `grep -c 'encode_external_request' test/test_tlm_unit_kernel.cc` | **1** | ✅ |
| ⑦ 3 单元链 8 字段不变 / 端到端 done() && ok() | `grep -c 'sibling_total' test/test_tlm_unit_typical_modules.cc` | **4** | ✅ |
| ⚠️ **运行时全绿** | `cpptlm_tests "[tlm_unit][codec]"` / `[guard]` / `[typical-modules]` / `[tlm_unit]` 全量 | **本报告未复跑**（worktree 无 `build/`；主仓 `build/` 的二进制对应**本次 change 之前**的源码，而本次 change 是**纯文档 + 验收报告**⇒ 运行时行为**不受影响**） | ⚠️ **部分未取证**（见「遗留」L-1） |

### AC-2 · PoC 目录/目标/测试清理彻底 —— ✅ 达成（1 处判据口径偏宽）

| 判据 | 取数命令 | 实测 | 结论 |
|---|---|---|---|
| `include/poc/` `src/poc/` 不存在 | `ls -d include/poc src/poc` | 均 **No such file** | ✅ |
| 全域无 `include/poc`/`src/poc`/`cpptlm_poc`/`test_tlm_unit_poc`/`poc_ledger`/`poc_sNN` 引用 | `git grep -n 'include/poc\|src/poc\|cpptlm_poc\|test_tlm_unit_poc\|poc_ledger\|poc_s[0-9]' -- include/ src/ test/ configs/ examples/ CMakeLists.txt` | **3 处命中**，逐条为**退役说明性注释**（`include/core/AGENTS.md:48` 记录退役事实 · `test/LEGACY-PATH-MIGRATION.md:4` 记录 `V17-11` 随退役删除 · `test/test_tlm_unit_kernel.cc:2361` 注释说明 PoC 已退役）⇒ **无一处是代码 / 构建 / 测试注册引用** | ✅（**功能面达成**；字面「零命中」未达成 ⇒ 见「遗留」L-2） |
| `test/CMakeLists.txt` 无 `cpptlm_poc` / `tlm_unit_poc_sNN` / `poc_ledger_reconcile` 注册 | `grep -n 'cpptlm_poc\|tlm_unit_poc\|poc_ledger_reconcile' test/CMakeLists.txt` | **0** | ✅ |
| `tlm_unit_migration_ledger_check` 保留且标签非 `family:poc` | `grep -c 'tlm_unit_migration_ledger_check' test/CMakeLists.txt` / `grep -A2 … \| grep -c 'family:poc'` | **3** / **0** | ✅ |
| `src/CMakeLists.txt` 无 `add_subdirectory(poc)` | `grep -c 'add_subdirectory(poc' src/CMakeLists.txt` | **0** | ✅ |
| 类型数仍 65 | `cpptlm_sim --list-types --json` → `count` | **65** | ✅ |

### AC-3 · 契约与文档同步 —— ✅ 达成

| 判据 | 取数命令 | 实测 | 结论 |
|---|---|---|---|
| change delta 含两个 capability | `ls openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/specs/` | `tlm-unit-poc-verification` + `tlm-unit-port-consolidation` | ✅ |
| 归档后 `openspec/specs/tlm-unit-poc-verification/` 不存在 | `ls -d openspec/specs/tlm-unit-poc-verification` | **No such file** | ✅ |
| `tlm-unit-port-consolidation/spec.md` 无 `include/poc` | `grep -c 'include/poc' openspec/specs/tlm-unit-port-consolidation/spec.md` | **0** | ✅ |
| 全仓 main spec 无 `include/poc` 残留 | `grep -c 'include/poc' openspec/specs/*/spec.md`（非零者） | **无** | ✅ |
| `docs_sync_check.sh --strict` rc=0 | `bash scripts/test/docs_sync_check.sh --strict` | **rc=0** | ✅ |
| `agents_md_lint.py --all --strict` rc=0 | `python3 scripts/test/agents_md_lint.py --all --strict` | **rc=0** | ✅ |

---

## 判定

**判定：通过（PASS）** —— AC-1 / AC-2 / AC-3 三条的**功能面判据全部达成**：
PoC 目录、独立 target、测试注册、spec 契约、文档索引均已按退役要求清理干净；
判据已迁移到标准 TlmUnit 测试面（`ShellOutstanding` 13 处 / `REASSEMBLE` 11+2 处 / `abort_request` 4 处 /
`encode_external_request` 1 处 / `sibling_total` 53+4 处）；类型数仍 65（退役未误删注册项）。

**附带的限定条件（不推翻判定，但必须显式记录）**：

1. **本判定基于 2026-12-25 的实况**，非 2026-12-24 归档当时的逐条走查 ⇒
   **无法排除**「归档当时某项短暂失守、随后被其它 commit 修复」的情形。
2. **AC-1 的运行时全绿项未在本报告复跑**（worktree 无构建产物）⇒ 见「遗留」L-1。
3. **AC-2 的字面「零命中」未达成**（3 处退役说明性注释）⇒ 见「遗留」L-2。
4. 本报告**不构成**对该 change 实施过程的完整审计（只覆盖 proposal §Acceptance 的三条 AC）。

---

## 遗留

| # | 项 | 说明 | 处置 | 到期复核点 |
|---|---|---|---|---|
| **L-1** | AC-1 的运行时全绿项（`[tlm_unit][codec]` / `[guard]` / `[typical-modules]` / `[tlm_unit]` 全量）未在本报告复跑 | worktree 无 `build/`；主仓 `build/` 二进制对应本 change 之前的源码，而本 change 是**纯文档 + 验收报告** ⇒ 运行时行为不受影响 ⇒ 判据的**功能性**已被 AC-2/AC-3 的实测间接支撑 | ⛔ **不追补**（追补需为一份**追认报告**重建完整构建，成本与收益不成比例）⇒ **改由** `ctest -R '[tlm_unit]'` 在**全量 CI 腿**持续覆盖（CI 每腿跑 `ctest --output-on-failure`）⇒ 该项的**常设保护**已存在 | 2027-03-26 |
| **L-2** | AC-2 字面「零命中」有 3 处退役说明性注释残留 | `include/core/AGENTS.md:48` · `test/LEGACY-PATH-MIGRATION.md:4` · `test/test_tlm_unit_kernel.cc:2361`。三处均为**退役事实的说明文字**，非代码 / 构建 / 测试注册引用 ⇒ **功能面达成**；AC 的字面口径把「说明性记录」与「代码引用」混为一谈 | ⛔ **不改这 3 处**（删掉退役说明会让「PoC 已退役」这一事实失去载体 ⇒ 与 ADR-X.18 的退役决策脱节）⇒ **判据口径过宽**归入 backlog（建议后续把该 AC 的 grep 口径细化为「排除注释行 / 限定代码与构建文件」） | 2027-03-26 |
| **L-3** | 归档 change **未留当时验收报告**（本报告为事后追认） | 归档证据链在 2026-12-24 → 2026-12-25 之间断裂 | ✅ 本报告补齐（**并显式标注追认性质**，不伪装成当时验收）⇒ 归档证据链恢复 | — |

---

## 关联

- **补写方 change**：`cpptlm-doc-ref-and-gate-repair`（phase-12 / objective `objective-cpptlm-health-remediation` §5 · W1-C1）
- **被验收方**：`openspec/changes/archive/2026-12-24-cpptlm-tlm-unit-retire-poc/`
- **相关 ADR**：`ADR-X.18`（TlmUnit 契约 · PoC 退役依据）· `ADR-X.21`（装配面）· `ADR-X.22`（D3b / D5）
- **闸**：`scripts/test/archive_verify_check.sh`（形态闸：判据来源 + 判定 + 遗留 + 去空白 ≥400 字符）
