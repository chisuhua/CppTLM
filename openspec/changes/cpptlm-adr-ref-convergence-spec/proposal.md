# cpptlm-adr-ref-convergence-spec

**ac_sharing**: full
**source_improvement**: cpptlm-arch-doc-proposal-adr-convergence
**siblings**: []

## Why

**不做的代价**：`openspec/specs/**`（**现役系统契约面**）里仍有 **39 处**按名引用 11 份已归档的
**📋 未签发提案** ADR（`ADR-DGPU-01..10` + `ADR-X-12`）—— 读者按「已签发契约」理解 ⇒
**追溯赋权**；且这些约束（23 ABI 冻结 / 单一 VRAM 真源 / 4 头冻结集 / doorbell 现状）真实来源
是 `ADR-088 §D5`（跨仓）/ 仓内现行文档 / 已签发 ADR，引用停在未签发提案上 ⇒ 约束链断在中间。

**为什么必须走 openspec change 载体（`ADR-GOV-02` D7a）**：
`openspec/specs/**` 是**现役契约面**，改写须经 OpenSpec 流程（delta → `openspec validate --strict` → archive 合并），
⛔ 不得直接编辑 main spec 正文。且本轮命中 **4 个 Requirement 标题** ⇒ 须 `RENAMED` delta；
其余命中都在 Requirement 正文/Scenario 内 ⇒ `MODIFIED` delta（whole requirement block，含全部 Scenario）。

**为什么不在本 change 里一次把其余面也做了**：`II_spec` 归本 change；`docs/architecture/**` /
`docs/designs/**`（architect 面 203 处）与 append-only 面（56 处）按 `ADR-GOV-02` D7 归别的责任面，
⛔ 越界；`docs/architecture/07` 等层 0 冻结面须走授权链；`ADR-088 §D5` 细节须经 Hub 核实（D7b）。

## What Changes

**In Scope**（`II_spec` 39 处 → **37 处**可由 delta 表达，**15 个 capability / 28 个 MODIFIED requirement 块 + 4 个 RENAMED**；余 2 处 delta 不可表达 — 见 Out of Scope）：

| 现行来源（D4 分支） | 处理 |
|---|---|
| **23 ABI 冻结 / 0 新增 ABI 约束** → `ADR-088 §D5`（**跨仓** Hub 仓 · 本仓无正文 · 须经 Hub 核实，`remote_backed`） | 改指（`needs_hub_verification=Y`） |
| **单一 VRAM 真源 / bound / 双 size** → `docs/pcie/driver-visible-minimal-soc.md` §3.1/§3.2/§3.5 | 改指（`in_repo_backed`） |
| **4 头冻结集** → `ADR-X.22` V22-20（2026-12-15 SU）/ `ADR-X.24` V24-7 | 改指（`in_repo_backed`） |
| **display 注入 / owner-injected 两级** → `docs/pcie/display-device-mvp.md` §v1.2 | 改指（`in_repo_backed`） |
| **doorbell 合成偏移现状** → `docs/designs/dgpu-soc/d3-evolution-roadmap.md` | 改指（`in_repo_backed`） |
| **destroy 析构 / 软失败** → `docs/designs/dgpu-board/architecture.md` | 改指（`in_repo_backed`） |
| **防劫持屏障** → 实现事实 + `docs/pcie/driver-visible-minimal-soc.md` §2.2 | `no_source`（标注原引未签发提案已归档、不承载决策效力） |

- **4 个 Requirement 标题**（`RENAMED` delta）：`display-device-injection-refactor` 1 个 +
  `minimal-dgpu-soc-architecture` 3 个 —— 去掉标题内的 `per ADR-DGPU-0X` 按名引用。
- **28 个 Requirement 块**（`MODIFIED` delta，whole block，含全部 Scenario）：改指现行来源 + 效力判定。
- **均不改变 Requirement 判据语义** —— 只换 citation / 补「现行依据」；⛔ 不动 Scenario 集（validate 强制校验 scenario 不丢失）。

**Out of Scope**：

- ⛔ **不直接改 `openspec/specs/**` main spec 正文**（archive 时由 `openspec archive` 合并 delta）。
- ⛔ **`openspec/specs/tlm-unit-kernel/spec.md:9`**（**前言 blockquote**，不在任何 Requirement 块内）——
  OpenSpec delta 只能承载 `ADDED/MODIFIED/REMOVED/RENAMED Requirements`（+ Purpose 仅新 spec 播种）⇒
  **无法用 delta 表达前言改写** ⇒ 本 change **不改**该 1 处，登记为 `II_spec` 的「delta 不可表达」残余
  （`ADR-DGPU-08` §2.4 → `ADR-X.22` / `ADR-X.24`）。
- ⛔ **`openspec/specs/driver-visible-minimal-soc/spec.md:406`**（**`## Status Update` 段**，不在任何 Requirement 块内）——
  同上：非 Requirement 文本 delta 不可表达（原 `Freeze Surface Untouched` MODIFIED 块与 main 逐字相同 = no-op ⇒ 已删）⇒
  本 change **不改**该 1 处，登记为第二处「delta 不可表达」残余（`per ADR-DGPU-10` → 现行依据 `docs/pcie/display-device-mvp.md` §v1.2）。
- ⛔ `test/spec_purpose_batch3_attribution.json`（`II_script` 2 处）是 `minimal-dgpu-soc-architecture`
  Requirement 标题的**机器镜像**（`cep_spec_purpose_batch3_check.py` 校验 `carrier_matches_spec`）⇒
  须在本 change **archive 合并之后**随之同步（本 change 的 tasks 列出）；⛔ 不在 delta 前单独改。
- ⛔ architect 面 203 处 · append-only 面 56 处 · Hub 核实 186 处 · `pcie_display_device.hh` 5 处冻结头
  （均属改进 3 的其它分派面，按 `ADR-GOV-02` D7 各归其位）。
- ⛔ 不改任何 `docs/adr/**` 正文（I 类走文末 SU 另案）。

## Capabilities

- **修改**：ADR 引用可解析性与效力链 —— 现役 spec 面不再把 11 份未签发提案当「已签发契约」引用；
  仍有效的约束（23 ABI 冻结 / 单一 VRAM 真源 / 4 头冻结集 / doorbell 现状）改指**真实来源**。
- **新增**：II_spec 引用的逐条 delta 承载（RENAMED × 4 + MODIFIED × 28）。

## Acceptance

- [ ] **AC-1**：`openspec validate cpptlm-adr-ref-convergence-spec --strict` → `Change ... is valid`（rc=0）。
- [ ] **AC-2**：delta 覆盖 `II_spec` **39 处中的 37 处**（4 处标题走 `RENAMED`；其余走 `MODIFIED` 的 28 个 requirement 块，
      每块含全部既有 Scenario）；剩余 **2 处** = `tlm-unit-kernel/spec.md:9`（前言 blockquote）+
      `driver-visible-minimal-soc/spec.md:406`（`## Status Update` 段）—— 均 delta 不可表达，已登记 Out of Scope。
- [ ] **AC-3**：**0 语义扩展** —— 与 main spec 逐块比对：除 citation/来源指针与「现行依据」标注外，
      Scenario 名称集合不变（`openspec validate --strict` 强制 `missing scenarios == ∅`），⚠ 无新增/删除 SHALL 判据。
- [ ] **AC-4**：**main specs 在本 change 未 archive 前零改动** —— `git diff --name-only -- openspec/specs` 为空。
- [ ] **AC-5**：archive 合并后（下一阶段）：`grep -rnE 'ADR-DGPU-(0[1-9]|10)|ADR-X\.12' openspec/specs/` 命中 **2**
      （基线 39；2 处均为已登记「delta 不可表达」残余：`tlm-unit-kernel:9` 前言 + `driver-visible-minimal-soc:406` Status Update 行 — 见 §残余）。
- [ ] **AC-6**：archive 合并后：`python3 scripts/test/cep_spec_purpose_batch3_check.py` 14/14 通过
      （需先同步 `test/spec_purpose_batch3_attribution.json:314/315` 的 requirement_titles 镜像）。
- [ ] **AC-7**：archive 合并后：`bash scripts/test/cep_registry_baseline_check.py` / `rddf_stage_gate.sh` /
      `docs_sync_check.sh --strict` / `cep_doc_ref_check.sh --strict` 全绿。
- [ ] **AC-8**：逐条处置记录入 `.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`（B4 行）—— 39 行逐条有处置。

## Impact

- **正面**：现役契约面（`openspec/specs/**`）停止对未签发提案的「追溯赋权」；有效约束的引用链回到真实来源
  （仓内现行文档 / 已签发 ADR / 跨仓 `ADR-088 §D5` 并标 `needs_hub_verification`）。
- **负面 / 风险**：15 个 capability / 28 个 requirement 块 —— delta 体积大（whole block 复制）⇒ 须经 `--strict`
  校验；（改动仅在 citation 层，Scenario/判据语义零变）；`openspec archive` 之后 `validate --specs --strict`
  的既有红（58 份：非 CEP Purpose 占位 / 正文 >500）**不因本 change 改变**（⛔ 不宣称变绿）。
- **回滚**：revert 本 change（delta 文件）即可；main spec 在 archive 前完全未动。
