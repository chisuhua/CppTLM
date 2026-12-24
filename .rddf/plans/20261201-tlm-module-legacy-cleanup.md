# TLMModule Legacy 遗留基类清理（A2 实施计划）

> 2026-12-16 按用户裁决 A2 修订。决策源 = `docs-archived/adr/ADR-X.19` 2026-12-16 A2 SU + `ADR-X.7` 2026-12-16 SU（`g_sub_tid{20000}` 退役）+ `ADR-X.20` D2/D3/V-14/V-17。
> A2 边界：只删 `TLMModule` + `FragmentBuffer`；**不**抽 `create_sub_transaction`、**不**保留 `g_sub_tid`；子事务身份统一走 `TransactionTracker` 全局 `handle` + `TxnBlock`。

## TDD 步骤

1. **测试迁移（先于删除，可编译）**
   - `test/test_tlm_unit_kernel.cc`：去 `core/tlm_module.hh` include；`A-6④` 改「文件不存在 + `include/`/`src/`/`test/` 全树无 `g_sub_tid` + `allocate_handle()` 定义唯一」；`A-31③` ×2 迁到 `TransactionTracker::split_transaction`（保留原断言：非孤儿/InLedger、父子关联、20000 边界不撞号、水位不跳 20001）。
   - `test/test_phase8_performance_stress.cc`：去 `tlm_module.hh`；`Phase8TestTLM : SimObject`（删 `onTransactionHop`/`hop_count`/`using TLMModule::...`，仅留 `tick()`）；`Fix1`/`Fix3` 改调 tracker API（`create_transaction` + `split_transaction` + `replace_txn_block`）；`Fix2` 改名 `Fix2: SimObject Reset Ordering (No Pending State)`。
   - `test/test_p3_2_tlm_integration.cc`：删 `TestTLM`、`P3.2-T12.5`、`P3.2-T12.6`；`P3.2-T12.3` 改名 `P3.2-T12.3: CrossbarTLM Setup`；`T12.7` 去 include；文件头注释改写。
   - `test/test_phase6_regression.cc:296` 注释改写。
2. **删除面**：删 `include/core/tlm_module.hh`；删 `sim_object.hh::FragmentBuffer`（保留 `<map>`；保留 `TransactionInfo`/`TransactionAction`）。
3. **文档面**：`docs/ONBOARDING.md:53/:134` 去 `tlm_module.hh`；`include/core/AGENTS.md:36` 删该行；复核 `docs/architecture/02-transaction-architecture.md` 无残留；确认 5 份 ADR（X.1/X.3/X.6/X.7/X.8）的 2026-12-16 SU 已落盘，且 `ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）（architect 已完成）。
4. **验证**：`./build.sh` + 定向测试 + 全量 ctest；`docs_sync_check.sh --strict`；`agents_md_lint.py --all --strict`；`openspec validate cpptlm-tlm-module-legacy-cleanup --strict`；grep 判据。
5. **验收/归档/收口**：验收报告 → `openspec archive` → KPI 活口径回填 → `archive_verify_check.sh`；architect 追加 `ADR-X.20` V-14 SU；improvement 状态回填。
