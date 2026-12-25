# cpptlm-include-tlm-legacy-rename

**siblings**: []
**retroactive**: true（补登记追认 —— 实施先于登记；授权/记录 = `obj-cep-platform.md` Entry #584）

## Why

1. `include/tlm/` 是后加的旁支目录，与既有 canonical 命名空间 `include/tlm_legacy/` 不一致（`AGENTS.md` ANTI-PATTERNS：「新代码一律走 `include/tlm_legacy/`」；`openspec/specs/legacy-modules-removal/spec.md` 已确立 `include/tlm_legacy/` 为权威路径）。
2. 按用户裁决已完成 `include/tlm/` → `include/tlm_legacy/` 全量目录改名（commit `fdad727f`：177 件 `git mv` + 648 件活跃文件路径同步），但**改名前未立 OpenSpec change**，与 `AGENTS.md`「架构性变更需 OpenSpec」相冲突。
3. 本 change 为**补登记追认**：把已发生的变更事实、范围、判据与验证登记为可追溯记录；不重做实施、不改写既有 commit。

## What Changes

**In Scope**:

- **目录改名**：`include/tlm/**` → `include/tlm_legacy/**`（177 件 `git mv`）。
- **活跃文件路径同步**：`#include` 前缀 / include 路径 / 配置与脚本引用同步改写（648 件 modified）。
- **闸脚本最小适配**（纯路径等价，保留判据判别力）：
  - 影子/临时 include 路径：`scripts/test/cep_engine_capabilities_check.sh`、`cep_litmus_naming_check.sh`、`cep_protocol_bridge_reverse_verify.sh`；
  - 历史台账旧路径归一化：`scripts/test/cep_invariant_batch{1,2}_ledger_check.py`；
  - 历史文档旧路径别名回落 + 4 条豁免：`scripts/test/cep_doc_ref_check.sh`。
- **冻结面同步**：37 件冻结产物 hash 变更（28 spec +64/−64 与 9 件 +24/−24，非路径变更行 0）；由 `obj-cep-platform.md` Entry #584 授权 `--update`，`artifact_count` / `globs` / `exclusions` 不变。
- **可追溯记录**：Entry #584 · `.rddf/reviews/cpptlm-include-tlm-legacy-rename-verify.md`。

**Out of Scope**:

- ⛔ 不改 `src/tlm/`（与 `include/tlm/` 无关，历史保留）；
- ⛔ 不改 `docs/adr/ADR-*.md` 正文历史路径（ADR 不可变纪律，需 architect 以 Status Update 追加）；
- ⛔ 不改历史归档件 / `.rddf/state/**` 运行时状态；
- ⛔ 不修既有遗留闸债（`cep_spec_strict_check` / `cep_registry_baseline_check` / `archive_verify_check` / `cep_full_green_run_check` / `docs_adr_index_check_selftest`，另案裁决）；
- ⛔ 不 `git push`（待用户确认）。

## Capabilities

- 无 capability 语义变更（纯路径迁移）⇒ `.openspec.yaml::skip_specs: true`，无 delta spec。

## Impact

- **改动面**：825 files（177 rename + 648 modified）；其中冻结面 37 件（hash 变、非路径行 0）。
- **回归面**：`./test.sh --mode off` 21 passed / 0 failed（Catch2 2845 cases / 888825 assertions 全绿 · Python 262 passed）；`ctest` 235 项中本 change 相关闸全绿，余 5 项既有遗留（非本次引入）。
- **风险 / 回滚**：低。回滚 = revert `fdad727f`（及 Entry #584 / 冻结清单 commit），改名前后经逐字节归一化比对证明语义等价。

## Acceptance

- [x] **AC-1（目录改名 + 路径同步）**：`include/tlm/` 不存在；`include/tlm_legacy/` 存在且含原 177 件；活跃代码/配置/脚本无遗漏旧路径（仅保留 3 个测试反 fixture 字符串、1 个基线路径、`cep_doc_ref_check` 别名/豁免、台账兼容注释等有意引用）。
- [x] **AC-2（零语义变更）**：3020 tracked 文件逐字节归一化比对（HEAD 旧树 × 同一替换规则 vs 工作树）⇒ 2812 等价；差异仅为路径改写 + 运行时 `.rddf/state/*`，无契约/逻辑变更；37 件冻结件非路径变更行 0。
- [x] **AC-3（闸脚本适配，判别力不降）**：3 个影子路径脚本复绿（probe 变异重新生效）；batch1/2 台账检查复绿；`cep_doc_ref_check` 复绿。
- [x] **AC-4（冻结面授权闭环）**：Entry #584 落盘；`cep_freeze_check.sh --update --authorized-by "Entry #584"` 仅 37 件 hash 变更；无参复核 rc=0（provenance 通过）；`artifact_count=105` / `globs=26` / `exclusions=[]` 不变。
- [x] **AC-5（回归）**：`./test.sh --mode off` 21/0；`[cep]` / 相关 ctest 闸绿；遗留 5 项既有闸债已登记。
- [x] **AC-6（追认登记）**：本 change（`skip_specs: true`）+ `.rddf/reviews/cpptlm-include-tlm-legacy-rename-verify.md` + Entry #584 三处互指。
