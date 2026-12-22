---
name: cpptlm-tlm-unit-spec-doc-hygiene
priority: P1
phase: phase-1
category: governance
type: chore
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.25
  - cpptlm-tlm-unit-hardening
  - cpptlm-tlm-unit-reset
  - cpptlm-tlm-unit-port-helper
  - cpptlm-tlm-unit-consistency
来源: "TlmUnit hardening 提案（`.rddf/improvements/cpptlm-tlm-unit-hardening.md`）C4 / I8~I11；审查链 metis 1 轮 + oracle 2 轮 + critic 2 轮 APPROVE；user 2026-12-21 裁决 D1~D8 按推荐"
生成时间: 2026-12-21
状态: "✅ **已完成并归档**（2026-12-22 归档） · 原记录：✅ **已批准**（2026-12-21 user 裁决 D1~D8 按推荐；审查链 APPROVE；拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`；待 builder P0 生成 proposal）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-spec-doc-hygiene

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8（V25 判据）· `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` · 仓库文档真源原则（AGENTS.md §DOC HYGIENE）。
- 母提案：`.rddf/improvements/cpptlm-tlm-unit-hardening.md`（I8~I11 · AC-6~AC-8 · D2）；拆分规格：`.rddf/roadmap/tlm-unit-hardening-change-split.md`。
- 上游：C1 `cpptlm-tlm-unit-reset` / C2 `cpptlm-tlm-unit-port-helper` / C3 `cpptlm-tlm-unit-consistency` 已归档（本 change 文档同步覆盖其行为）。

## 范围

**In Scope**（I8 · I9 · I10 · I11）：

- **I8（`tlm-unit-packet-plane` 主 spec 收敛）**：把 `tlm-unit-packet-port`（`openspec/specs/tlm-unit-packet-plane/spec.md:22`，966 字符）与 `tlm-unit-assembly-cycle-detection`（`:116`，1082 字符）正文细则/边界例移到 scenarios 或拆条，**保留全部 SHALL 语义**（逐条 SHALL 列表比对不删减）。
- **I9（ADR / 架构文档状态同步，D2）**：
  - `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` Status 仍 `Proposed` → user 裁决 D2 转 `Accepted`（核对 `.rddf/reviews/ADR-X.25.md` 审稿记录指针齐全后执行；随后 `scripts/docs/gen_adr_index.py` 重生成 `docs/adr/README.md` 状态行）——属 architect 落点（planner 不写 ADR；实施时由 architect 落或按责任分工转交）；
  - `docs/architecture/15-tlm-unit-architecture.md:5`（「P5~P6 规划中」）与 `docs/architecture/16-tlm-unit-subtopology-system-design.md:5`（`P5/P6` 未完成）状态行同步为与归档现状一致（只改状态词，不动设计正文；独立提交）。
- **I10（TlmUnit 相关格式债）**：独立 format-only 提交，对 13 个文件用 `clang-format -style=file` 逐文件执行（`src/core/module_factory.cc`、`src/core/tlm_unit_packet_shell.cc`、`test/isolated/tlm_unit_payload_type_probe.cc`、`test/test_tlm_unit_{blueprint_contract,blueprint_registry,directional_cycle,json_assembly,kernel,leaf_shell_pilot,packet_plane,poc_topology,poc_verification,typical_modules}.cc`）；判据：该 commit 的 `git show --name-only --format= <commit>` 恰为这 13 个文件；C1/C2 触碰的 `.hh` 不新增格式告警；不以整仓 `format.sh --check` 充当通过条件（31 个既有债不在本项范围）。
- **I11（证据与索引沉淀）**：
  - `docs/validation/2026-12-20-tlm-unit-v25-verification.md` **只做索引 + 结论口径声明**（链接 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 doc20 §8，不复制判据/证据全文，明确证据真源 = `.rddf/reviews/...`，避免双真源）；
  - `include/core/AGENTS.md` 增加指向 `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` 与 `TLM_UNIT_EXAMPLES.md` 的指针；同步登记 `docs/validation/README.md` 与 `docs/README.md` 计数。

**Out of Scope**：

- ⛔ 不改生产代码/测试/冻结面/23 ABI/`TxnBlock`/codec 身份语义；不新增生产注册类型（`--list-types` 65）。
- ⛔ 不改 C1/C2/C3 的功能实现（发现缺陷走 `implementation_gap`/`plan_drift` 路由）。
- ⛔ 不清理其余 31 个既有无关格式债（不顺手扩大）。
- ⛔ 不改已签批 ADR 的决策正文（只允许 `## Status Update`/状态转换 + 索引重生成）。
- ⛔ I12 backlog（tick 排序缓存/探针）。

## Why

1. `openspec validate tlm-unit-packet-plane --type spec --strict` 当前 `valid=False`（2 条 requirement 超 500 字符：`spec.md:22` 966、`:116` 1082）。
2. `ADR-X.25` Status 仍 `Proposed`（6 change + p5 已归档；D2 已裁决转 Accepted）；doc15/doc16 状态行仍写 P5 规划中/未完成（P5 已于 2026-12-20 归档）。
3. `./scripts/build/format.sh --check` 报 44 文件待格式化（TlmUnit 相关 13 个）；整仓检查有 31 个既有债文件，不能以整仓结果作单项判据。
4. V25 映射证据仅在 `.rddf/reviews/`；`include/core/AGENTS.md` 缺两份新 guide 指针；`docs/validation/` 缺索引入口。

## What Changes

见上「范围」In Scope（I8~I11）。

## Capabilities

- `tlm-unit-packet-plane` spec strict valid（failed-spec 集合差集恰为该 spec；无新增失败 spec；SHALL 不删减；C1 delta 合并后无新增 >500 字符 requirement）。
- ADR-X.25 状态与架构文档状态行与归档现状一致；TlmUnit 相关 13 文件格式清零（独立 commit）；V25 证据索引入 `docs/validation/`（单真源）；`docs` 三闸全过。

## Impact

- **文档/规格面**：`openspec/specs/tlm-unit-packet-plane/spec.md` · `docs/adr/ADR-X.25-…`（Status/SU，architect 落点）· `docs/adr/README.md`（索引重生成）· `docs/architecture/15-…`/`16-…` 状态行 · `docs/validation/2026-12-20-tlm-unit-v25-verification.md` · `docs/validation/README.md` · `docs/README.md` · `include/core/AGENTS.md` · 13 个 TlmUnit 相关源/测试文件（format-only commit）。
- **回归面**：见拆分规格 §3（`[tlm_unit]` 250/2501 基线 + 横向门禁 + ASan/LSan ≤ 基线 + 冻结面零 diff + `--list-types` 65 + `docs_index_consistency_check` / `docs_sync_check --strict` / `markdown_link_check` 三闸）。
- **风险/回滚**：低；各子项独立提交可分别 revert；I9 的 ADR 状态转换按 D2 已获 user 裁决，由 architect 落（planner 不写 ADR）。

## Acceptance

- [ ] **AC-1（I8 spec，沿用 hardening AC-6）**：`openspec validate tlm-unit-packet-plane --type spec --strict --json` → `valid=true`；**failed-spec 集合差集恰为 `{tlm-unit-packet-plane}`**（无新增失败 spec）；改动前后 SHALL 条目逐条比对无删减；C1（及各含 delta 的 change）delta 合并后主 spec 无新增 >500 字符 requirement（`test/CMakeLists.txt:438-440` 指出 `validate <change>` 不查 MODIFIED 长度，须在合并后校验主 spec）。
- [ ] **AC-2（I9 + D8 文档/规格同步，沿用 hardening AC-7）**：ADR-X.25 Status 已按 D2 转 `Accepted` 并同步（核对 `.rddf/reviews/ADR-X.25.md` 审稿记录指针齐全后执行 `scripts/docs/gen_adr_index.py`；或 `## Status Update`），审稿记录指针在位；`docs/architecture/15-…`/`16-…` 状态行与归档现状一致（独立提交）；`include/core/AGENTS.md:60-61`、`docs/architecture/19-…:158`、`openspec/specs/tlm-unit-assembly-surface/spec.md`（LEAF-SHELL-08 delta）与 C1 行为一致（C1 已落时本项复核）。
- [ ] **AC-3（I10+I11 卫生，沿用 hardening AC-8）**：独立 format commit 上 `git show --name-only --format= <commit>` 恰为 TlmUnit 相关 13 个文件（`clang-format -style=file` 逐文件；不以整仓 `format.sh --check` 为判据）；C1/C2 触碰的 `.hh` 不新增格式告警；`docs/validation/2026-12-20-tlm-unit-v25-verification.md` 只做索引（单真源声明）；`docs/validation/README.md` 与 `docs/README.md` 计数同步；`include/core/AGENTS.md` 含两份 guide 指针；`bash scripts/test/docs_index_consistency_check.sh`、`bash scripts/test/docs_sync_check.sh --strict`、`bash scripts/test/markdown_link_check.sh` 全过。
- [ ] **AC-4（共享门禁，沿用 hardening AC-9）**：`[tlm_unit]`（既有 250 cases / 2501 assertions 基线全绿，新增用例单独计数，失败 0）、`[pcie]`、`[cep]`、`[dgpu_soc_timing]`、`[simmodule],[chstream],[phase6]` 全绿；Debug+ASan：`ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]"` 无 `ERROR: AddressSanitizer`、`port_manager.hh` 帧 0，LSan **≤** `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4 基线（`261066 byte(s) leaked in 1667 allocation(s)`）；冻结面零 diff 清单：`include/abi/cpptlm_emulator.h` · `include/tlm/gpu/pcie_endpoint_tlm.h` · `include/bundles/pcie_bundles_tlm.hh` · `include/tlm/gpu/pcie_display_device.hh`（`git diff --exit-code`），`TxnBlock` 8 字段不变，`tlm_unit_codec.hh` 身份字段/语义不变（允许文案常量改动）；`./build/bin/cpptlm_sim --list-types --json` count==65。

## 审查记录

母提案审查链：metis 1 轮 + oracle 2 轮（最终闭合）+ critic 2 轮 APPROVE（mergeable: yes / scope_exceeded: false）；D2（ADR-X.25 转 Accepted）由 user 2026-12-21 按推荐裁决。详见 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` §metis 结论 / §oracle 审查 / §critic 审查。
