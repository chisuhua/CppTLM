# LEGACY-PATH-MIGRATION — 测试退役流水线入库清单

> **对账闸**：`scripts/test/tlm_unit_migration_ledger_check.sh`（ctest `tlm_unit_migration_ledger_check`）。
> （原 `test/test_tlm_unit_poc_verification.cc` 的 `V17-11` 用例已随 2026-12-23 PoC 退役删除。）
>
> **判据**：本清单条目数 == `[legacy-path]` 标签用例数（`grep 'TEST_CASE' test/*.cc | grep -c '\[legacy-path\]'`）。
>
> **规则**（**现行规则真源 = 本清单 + 对账闸 `scripts/test/tlm_unit_migration_ledger_check.sh`**；doc17 §7.3 仅为**历史出处**，已随 PoC 退役归档至 `docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md`）：
> 1. 迁移一个 legacy 测试 ⇒ 在下方表内**新增一行**（family × 用例名 × 目标 Phase × 状态），并给该用例打 `[legacy-path]` 标签；
> 2. 迁移**完成**的条目 SHALL 从本清单移除（保持「清单 == 现存 legacy 用例」）。
>
> **现状**：**0 条**。`cpptlm-tlm-unit-poc` **不迁移**任何既有测试（T7.5 显式出范围）⇒ 期望 **0 == 0**。

| family | 用例名 | 目标 Phase | 状态 |
|---|---|---|---|
