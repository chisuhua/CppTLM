# cpptlm-include-tlm-legacy-rename — 验收报告（追溯补验）

**追溯补验** · **原归档未验**（实施先于立项；本报告为补登记追认的独立复核）·
**角色**：general（build agent，验收时只读复核）

## 判据来源

1. 用户裁决：`include/tlm/` → `include/tlm_legacy/` 全量目录改名（纯路径迁移）。
2. `openspec/changes/cpptlm-include-tlm-legacy-rename/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-6）。
3. `obj-cep-platform.md` Entry #584 授权记录。
4. 既有 `AGENTS.md` ANTI-PATTERNS / `openspec/specs/legacy-modules-removal/spec.md`。

## 逐条判定

- **AC-1（目录改名 + 路径同步）**：PASS。
  - `ls -d include/tlm` ⇒ No such file or directory；`include/tlm_legacy/` 存在。
  - `git diff HEAD~1..fdad727f --name-status`：177 R + 648 M = 825 files。
  - 残留旧路径仅有意引用：3 个测试反 fixture 字符串（`test/test_cep_engine_and_numbering_contract.cc:89` / `test_cep_module_factory_seam.cc:103` / `test_cep_tilelink_adapter.cc:167`）、1 个基线路径（`test/test_tlm_unit_kernel.cc:1820`，基线 commit 位于改名之前）、`cep_doc_ref_check.sh` 别名/豁免、2 个台账检查兼容注释。
- **AC-2（零语义变更）**：PASS。
  - 3020 tracked 文件逐字节归一化比对：2812 等价；差异 = 运行时 `.rddf/state/*` + 规则缺陷修正，无逻辑/契约变更。
  - 37 件冻结件逐件 diff：28 份 spec +64/−64、9 件 +24/−24，非路径变更行 0（python difflib 复核）。
- **AC-3（闸脚本适配，判别力不降）**：PASS。
  - `ctest -R '^(cep_engine_capabilities_check|cep_litmus_naming_check|cep_protocol_bridge_reverse_verify|cep_invariant_batch1_ledger_check|cep_invariant_batch2_ledger_check|cep_doc_ref_check)$'` ⇒ 6/6 Passed。
- **AC-4（冻结面授权闭环）**：PASS。
  - `cep_freeze_check.sh --update --authorized-by "Entry #584"` 输出「新增 0 · 移出 0 · hash 变更 37」。
  - 无参 `cep_freeze_check.sh` rc=0；`artifact_count=105` / `globs=26` / `exclusions=[]` 不变；provenance 自检通过（commit `fdad727f`）。
- **AC-5（回归）**：PASS（含遗留说明）。
  - `./test.sh --mode off` ⇒ 21 passed / 0 failed（Catch2 2845 cases / 888825 assertions 全绿；Python 262 passed）。
  - `ctest` 235 项：本 change 相关闸全绿；余 5 项既有遗留（非本次引入）。
- **AC-6（追认登记）**：PASS。
  - `openspec validate cpptlm-include-tlm-legacy-rename --strict` ⇒ valid（skip_specs 提示）。
  - 三处互指：本 change · 本报告 · Entry #584。

## 遗留清扫

本次改动面内无 TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / skip 测试 / 未替换 mock。

**既有遗留（本次不做，另案裁决，非本 change 引入）**：
1. `cep_spec_strict_check`：openspec 1.14.3 口径（2 份冻结 spec Requirement >500 字符）。
2. `cep_registry_baseline_check`：活文档计数漂移（spec 152≠151 / 归档 103≠122）。
3. `archive_verify_check`：`2026-12-24-cpptlm-tlm-unit-retire-poc` 缺独立验收报告。
4. `cep_full_green_run_check`：append-only `test/cep_e2e_runs.jsonl` 的 `config_sha256` 失配（改名诱发，台账不可回改 ⇒ 待裁决）。
5. `docs_adr_index_check_selftest`：硬编码 `ADR-DGPU-01` 已迁 `docs-archived/adr`。
6. `docs/adr/ADR-*.md` 正文历史 `include/tlm/` 路径（43 件，ADR 不可变 ⇒ architect Status Update 处理）。

**已用轮次**：1（追溯补验，首次且唯一一次）。
