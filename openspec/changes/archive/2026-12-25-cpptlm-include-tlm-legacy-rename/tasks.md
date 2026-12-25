# Tasks: cpptlm-include-tlm-legacy-rename

## 1. 改名与路径同步（已实施 · 追溯登记）

- [x] 1.1 `include/tlm/**` → `include/tlm_legacy/**`（177 件 `git mv`）
- [x] 1.2 活跃文件路径同步（648 件 modified：`#include` / include 路径 / 配置 / 脚本）
- [x] 1.3 提交 `fdad727f`（825 files · 已排除 `.rddf/state/*`）

## 2. 闸脚本最小适配

- [x] 2.1 `cep_engine_capabilities_check.sh` / `cep_litmus_naming_check.sh` / `cep_protocol_bridge_reverse_verify.sh` 影子临时 include 路径 → `tlm_legacy/cep`
- [x] 2.2 `cep_invariant_batch{1,2}_ledger_check.py` 历史 Entry 旧路径归一化
- [x] 2.3 `cep_doc_ref_check.sh` 旧路径别名回落 + 4 条历史豁免

## 3. 冻结面授权与同步

- [x] 3.1 追加 `obj-cep-platform.md` Entry #584 授权（`878cbc69`，标题等价修正 `c6e76419`）
- [x] 3.2 `cep_freeze_check.sh --update --authorized-by "Entry #584"`（37 件 hash，`2dc380a2`）
- [x] 3.3 无参复核 `cep_freeze_check.sh` rc=0；范围字段（`artifact_count` / `globs` / `exclusions`）不变

## 4. 验证与收口

- [x] 4.1 `./test.sh --mode off` 21/0（Catch2 2845 cases / 888825 assertions；Python 262 passed）
- [x] 4.2 相关 ctest 闸复绿：`cep_freeze_check` / `cep_docs_sync_check` / `cep_freeze_reverse_verify` / `cep_flow_support_reverse_verify` / `cep_iag_gate_reconcile_check` / `cep_engine_capabilities_check` / `cep_litmus_naming_check` / `cep_protocol_bridge_reverse_verify` / `cep_invariant_batch{1,2}_ledger_check` / `cep_doc_ref_check` / `tlm_unit_kernel`
- [x] 4.3 验证报告 `.rddf/reviews/cpptlm-include-tlm-legacy-rename-verify.md`
- [x] 4.4 补登记追认归档（`skip_specs: true`）+ 归档基线更新 + force-add 归档目录
