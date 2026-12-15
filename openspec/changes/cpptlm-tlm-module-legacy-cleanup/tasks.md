# Tasks: cpptlm-tlm-module-legacy-cleanup（A2）

- [ ] **T1（A2 测试迁移）**：`test/test_tlm_unit_kernel.cc` 移除 `core/tlm_module.hh`；`A-6④` 改「文件不存在 + 全树无 `g_sub_tid` + 唯一 `allocate_handle` 定义」；`A-31③` ×2 迁到 `TransactionTracker::split_transaction`（保留全部原断言）；`test/test_phase8_performance_stress.cc` 去 `tlm_module.hh`、`Phase8TestTLM` 改派生 `SimObject`（删 `onTransactionHop`/`hop_count`/`using`）、`Fix1`/`Fix3` 改调 tracker API、`Fix2` 改名；`test/test_p3_2_tlm_integration.cc` 删 `TestTLM`/T12.5/T12.6、T12.3 改名、T12.7 去 include、文件头注释改写；`test/test_phase6_regression.cc:296` 注释改写。
- [ ] **T2（删除面）**：删除 `include/core/tlm_module.hh`；从 `include/core/sim_object.hh` 删除 `struct FragmentBuffer`（保留 `<map>`；保留 `TransactionInfo`/`TransactionAction`）。
- [ ] **T3（文档面）**：`docs/ONBOARDING.md:53/:134` 去 `tlm_module.hh`；`include/core/AGENTS.md:36` 删除该行；复核 `docs/architecture/02-transaction-architecture.md` 无 `TLMModule`/`create_sub_transaction`/`g_sub_tid`；确认 5 份 ADR（X.1/X.3/X.6/X.7/X.8）的 2026-12-16 SU 已落盘，且 `ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）。
- [ ] **T4（构建 + 定向测试）**：`./build.sh` 通过；`[tlm_unit]` 与 `Fix*` / `*T12*` 定向测试全绿，A-6④/A-31③/Fix1/Fix2/Fix3/T12.3/T12.4/T12.7 逐条取证；grep 判据（AC-1/AC-2/AC-7）全部为 0/唯一。
- [ ] **T5（全量回归 + 闸）**：`./test.sh`（或全量 ctest）全绿；`docs_sync_check.sh --strict`、`agents_md_lint.py --all --strict` 通过；`openspec validate cpptlm-tlm-module-legacy-cleanup --strict` 通过。
- [ ] **T6（验收 + 归档）**：验收报告落 `.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md`（逐条 AC + 证据 + 遗留清扫）；归档 change；KPI 活口径回填一致；`archive_verify_check.sh` 通过。
- [ ] **T7（收口）**：architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环；improvement `cpptlm-tlm-module-legacy-cleanup.md` 状态回填为已归档。
