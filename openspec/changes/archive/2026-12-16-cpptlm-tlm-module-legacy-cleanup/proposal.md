# cpptlm-tlm-module-legacy-cleanup

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-module-legacy-cleanup
**siblings**: []

> **决策真源** = `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md` 2026-12-16 **A2 收窄 SU**（撤回 D2/D2b 与 V-3/V-4/V-5/V-10，只保留删除面）+ `docs/adr/ADR-X.7-transaction-handling.md` 2026-12-16 SU（`g_sub_tid{20000}` B 空间正式退役）+ `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md` D2/D3 + V-14/V-17（全局 handle 唯一真源）。

## Why

`include/core/tlm_module.hh` 的 `TLMModule` 是**零生产派生类**的 Legacy V2 遗留基类（`include/`、`src/`、`examples/` 均无派生；仅两个测试内局部子类），其 4 项能力中 3 项零有效使用者；6 个引用测试中 2 个零断言空壳、2 个测的是别的东西 ⇒ 假覆盖。`include/core/sim_object.hh` 的 `struct FragmentBuffer` 全仓唯一使用者就是待删的 `TLMModule`，同时它是 `ADR-X.20` V-14 仓级② 未闭合的残留。

原 ADR-X.19 D2 要求把 `createSubTransaction` 抽为 `packet.hh` 自由函数并保留 `g_sub_tid{20000}` 局部计数器；但 `ADR-X.20`（Accepted，2026-12-02）已把事务身份统一为 `TransactionTracker` 全局单调 `handle`（单写者、无第二分配器），`ADR-X.7` 2026-12-02 SU 亦已禁止再用 `g_sub_tid` 作为新增子事务 id 依据（正式取代待 X.20 转已决）。现行 `TLMModule::createSubTransaction` 已改走全局 handle，仓内 `createSubTransaction` 零生产调用者。照旧 D2 实施会重新引入第二分配器，撞 `A-6④`/`A-31③`/V-14/V-17。

**用户裁决（2026-12-16，方案 A2）**：只做删除面 —— 删 `TLMModule` + `FragmentBuffer`；**不抽自由函数、不保留 `g_sub_tid`**；测试迁移到 `TransactionTracker` API / `TxnBlock` / `SimObject`；同步文档与 ADR 引用。

## What Changes

**In Scope**：

- 删除 `include/core/tlm_module.hh`（`TLMModule` 整体）。
- 从 `include/core/sim_object.hh` 删除 `struct FragmentBuffer`；保留 `TransactionInfo` + `TransactionAction`；保留 `<map>` include。
- 不新增 `create_sub_transaction` 自由函数；不保留 `g_sub_tid` / B 空间计数器。
- 测试迁移：
  - `test/test_tlm_unit_kernel.cc`：移除 `core/tlm_module.hh` include；`A-6④` 改为「`tlm_module.hh` 不存在 + `include/`/`src/`/`test/` 全树无 `g_sub_tid` + `allocate_handle()` 定义唯一」；`A-31③` ×2 迁到 `TransactionTracker::split_transaction`（保留非孤儿/InLedger、父子关联、20000 边界不撞号、水位不跳 20001 断言）。
  - `test/test_phase8_performance_stress.cc`：移除 `tlm_module.hh`；`Phase8TestTLM` 改派生 `SimObject`（删 `onTransactionHop` / `hop_count` / `using TLMModule::...`，仅保留 `tick()`）；`Fix1` / `Fix3` 改调 `TransactionTracker` API 并保留真断言；`Fix2` 改名 `Fix2: SimObject Reset Ordering (No Pending State)`。
  - `test/test_p3_2_tlm_integration.cc`：删 `TestTLM` 与 `P3.2-T12.5` / `T12.6`；`P3.2-T12.3` 改名 `P3.2-T12.3: CrossbarTLM Setup`；`T12.7` 去 include；文件头注释改写。
  - `test/test_phase6_regression.cc:296` 注释改写。
- 文档同步：`docs/architecture/02-transaction-architecture.md`（architect 已完成：无 `TLMModule` / `create_sub_transaction` / `g_sub_tid`，改为 `TransactionTracker` 全局 handle + `TxnBlock`）；`docs/ONBOARDING.md:53/:134`；`include/core/AGENTS.md:36`；5 份 ADR（X.1/X.3/X.6/X.7/X.8）的 2026-12-16 SU（architect 已完成）+ `ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）。
- 归档后由 architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环。

**Out of Scope**：

- `TransactionInfo` / `TransactionAction` 删除（ADR-X.7 契约；`TransactionAction` 被 T12.7 依赖）。
- 为子事务创建新增自由函数或生产调用者。
- 可复用子拓扑蓝图化（由 `TlmUnit` 体系承接）。
- 真源 02 其余历史漂移（`RTLModule` / Legacy V2 类名）与 `docs/architecture/03/04/11` 的同类样例（ADR-X.19 已登记范围外）。
- 不改 23 ABI / 4 冻结头 / `pcie_endpoint_ip.hh` 冻结面。

## Capabilities

- 框架层不再保留零生产使用者的 Legacy 基类 `TLMModule` 及 `FragmentBuffer` 残留。
- 子事务身份统一走 `TransactionTracker` 全局 `handle` + `TxnBlock`（无第二分配器、无 `g_sub_tid` B 空间、无新孤儿自由函数）。
- 零断言空壳测试清偿，真实断言迁移到唯一真源 API。

## Impact

- **代码**：删除 1 个头文件 + 1 个 struct；无新增函数/变量；4 个测试文件改写/注释同步。
- **构建**：零新增 include / 零新增源文件；`sim_object.hh` 保留 `<map>`。
- **ABI**：无冻结头改动；`tlm_module.hh` / `FragmentBuffer` 非 ABI 面（下游仓若 include `tlm_module.hh` 需自行复核）。
- **文档**：`docs/architecture/02` + `ONBOARDING` + `include/core/AGENTS.md` + 5 ADR SU + `ADR-X-SUMMARY.md` 摘要行。
- **回滚**：恢复删除的文件/struct + 回滚测试/文档即可（单 change 可 revert）。

## 验收标准

- [ ] **AC-1（= A-1）**：`include/core/tlm_module.hh` 不存在；`grep -rn "tlm_module\.hh" include/ src/ test/ examples/` = 0；`grep -rn "\bTLMModule\b" include/ src/ test/ examples/` = 0（含测试标题/GIVEN/注释改写；不含 `docs-archived/` / `docs/archive/`）。
- [ ] **AC-2（= A-2）**：不新增 `create_sub_transaction` 自由函数（`grep -rn "create_sub_transaction" include/ src/ test/ examples/` = 0）；`g_sub_tid` 在 `include/` `src/` `test/` 全树无命中；全仓 `allocate_handle()` 定义点唯一（仍 1 处）。
- [ ] **AC-3（= A-3，测试迁移不降判别力）**：`Fix1` 保留 4 条真断言；`Fix3` 保留真断言（child != 0 / child != parent / `get_transaction_id` / `child_block.parent == parent_tid` / `contains(child)`）；`A-31③` 迁到 `split_transaction` 并保留非孤儿/InLedger、父子关联、20000 边界不撞号、水位不跳 20001；`A-6④` 为文件不存在 + 全树无 `g_sub_tid` + 唯一分配器。
- [ ] **AC-4（= A-4）**：`P3.2-T12.7`（`TransactionAction` 枚举）仍绿。
- [ ] **AC-5（= A-5）**：`P3.2-T12.5` / `T12.6` 已不存在；`Fix1` / `Fix2` / `Fix3` 各含 ≥1 条 `REQUIRE`；`P3.2-T12.3` 标题不含 `TLMModule`；`T12.4` / `T12.7` 仍绿。
- [ ] **AC-6（= A-6）**：`FragmentBuffer` 已从 `sim_object.hh` 移除；`TransactionInfo` + `TransactionAction` 仍保留；`Packet::is_fragmented` / `get_group_key` 仍在并在 `design.md` 孤儿清单点名；5 份 ADR（X.1/X.3/X.6/X.7/X.8）已追加 2026-12-16 `## Status Update`（正文零 diff）；`ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）。
- [ ] **AC-7（= A-7）**：`docs/architecture/02-transaction-architecture.md` 不含 `TLMModule` / `create_sub_transaction` / `g_sub_tid` / 「TLM 侧自动重组」；`docs/ONBOARDING.md:53/:134` 与 `include/core/AGENTS.md:36` 已改写。
- [ ] **AC-8（= A-8）**：`./build.sh && ./test.sh` 全绿（或全量 ctest 全绿）；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` + `archive_verify_check.sh` 通过。
- [ ] **AC-9（= A-9/A-11/A-12）**：A2 人工确认：未新增自由函数/API；`Phase8TestTLM` 改派生 `SimObject` 并删除 `onTransactionHop`/`hop_count`/`using`；`design.md` 含已知孤儿 API 清单。
- [ ] **AC-10（= A-10/A-13/A-14）**：`openspec validate cpptlm-tlm-module-legacy-cleanup --strict` 通过；`docs/architecture/03/04/11` 残留登记确认；`sim_object.hh` `<map>` 保留。change 归档后 KPI 活口径回填一致。
- [ ] **AC-11（= A-15）**：归档后 architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环（并记 B 空间退役取代正文「并存登记」行）；improvement 状态回填。
