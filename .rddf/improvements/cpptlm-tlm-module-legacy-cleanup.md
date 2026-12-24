---
name: cpptlm-tlm-module-legacy-cleanup
priority: P1
phase: phase-10
category: refactor
type: chore
状态: ✅ **已实施并归档**（2026-12-16 · change `cpptlm-tlm-module-legacy-cleanup` 归档；验收报告 `.rddf/reviews/cpptlm-tlm-module-legacy-cleanup-verify.md` 15 AC PASS；决策源 = ADR-X.19 2026-12-16 A2 SU + ADR-X.7 2026-12-16 SU；ADR-X.20 V-14 闭环 SU 已追加）
created: 2026-12-01
---

# improvement: cpptlm-tlm-module-legacy-cleanup

**主题**：移除零生产派生类的 Legacy V2 遗留基类 `TLMModule`（`include/core/tlm_module.hh`）与 `FragmentBuffer`，**不**抽自由函数、**不**保留 `g_sub_tid{20000}`（子事务身份统一走 `ADR-X.20` 的 `TransactionTracker` 全局 `handle`），并清偿 4 个零断言空壳测试带来的假覆盖。

## 架构依据

| 依据 | 来源（一手） | 要点 |
|---|---|---|
| 决策真源 | `docs-archived/adr/ADR-X.19-tlm-module-legacy-removal.md`（**Proposed** · 2026-12-16 **A2 收窄 SU**） | **D1 删基类 / D3 删 `FragmentBuffer`（保留 `TransactionInfo`+`TransactionAction`）/ D4 测试处置 / D5 与 `TlmUnit` 体系解耦**；**D2/D2b 与 V-3/V-4/V-5/V-10 已撤回**（不抽 `create_sub_transaction`、不保留 `g_sub_tid`） |
| 身份真源 | `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（**Accepted** · D2/D3 + V-14/V-17） | 事务身份唯一真源 = `TransactionTracker` 全局单调 `handle`（单写者、无第二分配器）；唯一线上投影 = `TxnBlock` |
| 旧契约退役 | `docs/adr/ADR-X.7-transaction-handling.md` 2026-12-16 SU | `g_sub_tid{20000}` B 空间**正式退役**；子事务 id 统一走 `ADR-X.20` 全局 `handle` |
| Legacy 定位 | `docs/adr/ADR-X.7-transaction-handling.md:251` | 「子交易机制由 Legacy V2 模块的 `TLMModule` 基类提供」 |
| 服务对象已不存在 | `openspec/specs/legacy-modules-removal/spec.md` | Legacy V2 层（`include/modules/legacy/` + `BUILD_LEGACY_MODULES`）已于 v2.2 完全删除 |
| 零生产派生类（实测） | `grep -rn "\bTLMModule\b" include/ src/ examples/`（排除自身头） | 命中数 = 0（2026-12-01；2026-12-16 复核仍为 0） |
| 零生产调用者（实测） | `grep -rn "createSubTransaction" include/ src/ examples/` | 生产 0；仅 `tlm_module.hh` 定义 + 测试调用（Fix1/Fix3/A-31③） |
| 实施计划 | `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` | 按 **A2** 修订：先改测试、再删类与结构体、文档同步、闸与归档 |

### 背景事实（逐项 · 读码实测，2026-12-01；2026-12-16 按 A2 更新）

#### B-1 · `TLMModule` 的 4 项能力与真实使用者

| 能力 | 成员 | 生产使用者 | 测试使用者 |
|---|---|---|---|
| 交易生命周期钩子 | `onTransactionStart/Hop/End` | **0** | 仅旧 `TestTLM`/`Phase8TestTLM` 的 override |
| 子事务 | `createSubTransaction`（现行已走 `TransactionTracker::allocate_handle()` + `upsert` + `link_transactions`，**无 `g_sub_tid`**） | **0** | Fix1 / Fix3 / `test_tlm_unit_kernel.cc` A-31③ ×2 |
| 分片重组 | `enableFragmentReassembly` / `processWithFragmentation` / `onFragmentGroupComplete` / `fragment_buffers_` | **0** | T12.5（零断言） |
| reset 清理 | `do_reset` override | **0** | Fix2 实际测的是 `SimObject::reset` |

#### B-2 · 6 个引用它的测试逐项

| 测试 | 实质断言 | 真依赖 `TLMModule` | 处置（A2） |
|---|---|---|---|
| `P3.2-T12.5` Fragment Reassembly | ❌ 零断言（只调方法） | 是，但测不出 | 删 |
| `P3.2-T12.6` Reset Cleanup | ❌ 零断言（只 `SUCCEED`） | 是，但测不出 | 删 |
| `P3.2-T12.7` TransactionAction | ✅ 枚举 4 值 | ❌（测 `sim_object.hh`） | 保留、去 include |
| `Fix1` Child TID Uniqueness | ✅ 4 条 | ✅ `createSubTransaction` | 改调 `TransactionTracker` API（保留 4 条真断言） |
| `Fix2` Reset Ordering | ✅ 2 条 | ❌（测 `SimObject::reset`） | 改派生 `SimObject`、改名 |
| `Fix3` Lifecycle | ✅ 5 条 | ✅ `createSubTransaction` | 改调 `TransactionTracker` API（保留 5 条真断言） |

#### B-3 · 子事务 id 契约（2026-12-16 A2 更新）

- **原 ADR-X.19 D2 的五条等价语义（`g_sub_tid` / `stream_id` 级联 / ext 命中分支等）整体作废**（随 D2 撤回）。
- **现行契约**：子事务身份 = `ADR-X.20` 的全局 `handle`（唯一真源 `TransactionTracker`，单写者 `allocate_handle()` / `split_transaction()`）+ 唯一投影 `TxnBlock` + 账本 `upsert` / `link_transactions`。
- **不新增 `create_sub_transaction` 自由函数**，也不保留 `g_sub_tid{20000}`（避免新的孤儿 API 与第二分配器）。
- `Packet::get_transaction_id()` 读 `TxnBlock.handle`；`set_transaction_id()` 只写 `TxnBlock.handle`（不再写 `stream_id`、不再自动创建 `TransactionContextExt`，per `ADR-X.20` A-22④）。
- `test_tlm_unit_kernel.cc` 的 A-6④ 升级为「`include/core/tlm_module.hh` 不存在 + `include/`/`src/` 全树无 `g_sub_tid` + `allocate_handle()` 定义点唯一」；A-31③ 迁到 `TransactionTracker::split_transaction`（或 `allocate_handle` + `upsert` + `link_transactions`）并保留「非孤儿 / 父子关联 / 20000 边界不撞号 / 水位不跳 20001」。

#### B-4 · 分片的生产通路（与 `TLMModule` 无关）

- **标识字段**：事务级分片字段现由 `TxnBlock.sibling_index` / `sibling_total` 承载（ADR-X.20 D9；`Cache*` 族改名后字段已迁移）。
- **`FragmentMapper` 只做格式转写**：`Packet` + 事务元数据 ↔ RTL Beat，全 `static`、零数据成员（`include/rtl/fragment_mapper.hh`）⇒ **不是重组器**。
- **唯一调用方**：`HybridCacheWrapper`（`src/rtl/hybrid_cache_wrapper.cc`），走单拍 `serialize_beat_at(..., 0)`；仅 `BUILD_RTL=ON` 编译（**默认 OFF**），当前无 config 装配。
- **不要混淆**：`NICTLM::reassemble`（`src/tlm/nic_tlm.cc:151-205`）是 **NoC flit 层** packet 重组（默认 mesh 拓扑在用），以 flit 聚合、**不读** `fragment_*` 字段。
- **框架层追踪**：`TransactionTracker` 现有账本拆分/聚合 API（V-4/V-5/V-8/V-19 已落地）。

#### B-5 · 边界与隐藏假设

- `tlm_module.hh` **不在** 23 ABI 冻结面，也未登记为对外契约；「本仓零派生类 = 可删」对下游仓（ArchForge / examples）不构成证明 —— 若下游曾 include 该头，需其自行复核（本仓无法验证）。
- `FragmentBuffer` 为 header-only struct 无 ABI 符号；`sim_object.hh` 非冻结面。
- A2 不再保留任何 `g_sub_tid` / `create_sub_transaction` 符号，因此无跨 TU/DSO 唯一性边界问题。

#### B-6 · 原始计划/旧设计已过时

- 旧计划 `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` 与旧 improvement 的「抽自由函数 + `g_sub_tid{20000}` + 五条等价语义」按 2026-12-16 A2 裁决**整体作废**；实施以本文件与 ADR-X.19 A2 SU 为准。

#### B-7 · ADR 序号与相邻 change

- `ADR-X.18` 已由 `ADR-X.18-tlm-unit-forward-direction-contract.md` 占用（2026-12-04）；本 change 用 `ADR-X.19`，不重编号。
- 与 `TlmUnit` 体系（`ADR-X.20`）**删除独立、目标承接、逐步清退**。

## 范围

**In Scope**：

- 删 `include/core/tlm_module.hh`（`TLMModule` 整体）
- 删 `include/core/sim_object.hh` 的 `struct FragmentBuffer`；保留 `TransactionInfo` + `TransactionAction`；**保留 `<map>` include**（A-14）
- **不新增** `create_sub_transaction` 自由函数；**不保留** `g_sub_tid` / B 空间计数器
- 测试：
  - `test/test_tlm_unit_kernel.cc`：移除 `tlm_module.hh` include；`A-6④` 改为「文件不存在 + 全树无 `g_sub_tid` + 唯一 `allocate_handle` 定义」；`A-31③` 用例迁到 `TransactionTracker` API（保留原断言语义）；去 `TLMModule` 字样
  - `test/test_phase8_performance_stress.cc`：移除 `tlm_module.hh`；`Phase8TestTLM` 改派生 `SimObject`（删 `onTransactionHop`、`hop_count`、`using TLMModule::createSubTransaction`，仅保留 `tick()`）；`Fix1`/`Fix3` 改调 `TransactionTracker` API（标题/GIVEN 去 `TLMModule`）；`Fix2` 改名 `Fix2: SimObject Reset Ordering (No Pending State)`
  - `test/test_p3_2_tlm_integration.cc`：删 `TestTLM` 与 `P3.2-T12.5` / `T12.6`；`P3.2-T12.3` 改名 `P3.2-T12.3: CrossbarTLM Setup`；`T12.7` 去 include；文件头注释改写
  - `test/test_phase6_regression.cc:296` 注释改写
- 文档：`docs/architecture/02-transaction-architecture.md`（已由 architect 按 A2 改写：无 `TLMModule` / `create_sub_transaction` / `g_sub_tid`，改为 `TransactionTracker` 全局 handle + `TxnBlock`）；`docs/ONBOARDING.md:53/:134`；`include/core/AGENTS.md:36`；ADR-X.1/X.3/X.6/X.7/X.8 追加 2026-12-16 `## Status Update`（architect 已完成）；`ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）
- 归档后由 architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环

**Out of Scope**：

- `TransactionInfo` / `TransactionAction` 删除（ADR-X.7 契约；`TransactionAction` 被 T12.7 依赖）
- 为子事务创建新增自由函数或生产调用者
- 可复用子拓扑蓝图化（由 `TlmUnit` 体系承接）
- 真源 02 的其余历史漂移（`RTLModule` / Legacy V2 类名）与 `docs/architecture/03/04/11` 的同类样例（ADR-X.19 已登记为范围外）
- 不碰 23 ABI / 4 冻结头 / `pcie_endpoint_ip.hh` 冻结面

## Why

- **零生产派生类**的 Legacy 基类仍在仓库里，且带着 4 个假覆盖测试（T12.5/T12.6 零断言；T12.7/Fix2 测的不是基类能力）。
- 原「保留子事务 TID 契约」的理由已随 `ADR-X.20` 全局 `handle`（唯一真源/单写者）和 `ADR-X.7` 正式退役 `g_sub_tid` 消失 ⇒ A2 直接删干净，不制造新的无调用者 API。
- 子事务创建的唯一现行路径 = `TransactionTracker`；删除旧类后测试迁移到该真源，消除第二分配器/假绿风险。
- 删除后闭合 `ADR-X.20` V-14 仓级②（`FragmentBuffer` 残留）。

## What Changes

按 A2 推进（每步可编译、可独立 revert）：

1. **S0 决策/提案**：ADR-X.19 A2 SU + ADR-X.7 SU + 5 ADR 引用同步 SU + `ADR-X-SUMMARY.md` 摘要行（不新增 SU 段）+ `docs/architecture/02`（architect 已完成，oracle→critic 审稿）；本 improvement + `.rddf/plans/20261201-tlm-module-legacy-cleanup.md` 更新；builder P0 生成 `openspec/changes/cpptlm-tlm-module-legacy-cleanup/`。
2. **S1 先改测试**：把 `A-6④` / `A-31③` ×2、`Fix1` / `Fix2` / `Fix3`、`P3.2-T12.3/5/6/7`、`test_phase6_regression.cc:296` 改为 A2 载体（去掉对 `TLMModule`/`createSubTransaction` 的依赖，迁到 `TransactionTracker`/`TxnBlock`/`SimObject`），此时旧类仍在、测试应全绿。
3. **S2 删旧类 + 结构体 + 文档面**：删 `include/core/tlm_module.hh`、删 `FragmentBuffer`（保留 `<map>`）；改写 `ONBOARDING.md:53/:134`、`include/core/AGENTS.md:36`；核对 `docs/architecture/02` 无残留（已由 architect 改写）。
4. **S3 验证 + 归档**：全量构建/测试 + `docs_sync_check --strict` + `agents_md_lint --all --strict` + `openspec validate`；归档 change；`ADR-X.20` 追加 V-14 闭环 SU；回填 ledger/objective。

## Acceptance

- [x] **A-1**（ADR V-1/V-2）：`include/core/tlm_module.hh` 不存在；`grep -rn "tlm_module\.hh" include/ src/ test/ examples/` = 0；`grep -rn "\bTLMModule\b" include/ src/ test/ examples/` = 0（含测试标题/GIVEN/注释改写；不含 `docs-archived/` / `docs/archive/`）。
- [x] **A-2**（A2 撤回 D2/V-3/V-4/V-5/V-10）：**不新增** `create_sub_transaction` 自由函数（`grep -rn "create_sub_transaction" include/ src/ test/ examples/` = 0）；`g_sub_tid` 在 `include/` `src/` `test/` 全树无命中；全仓 `allocate_handle()` 定义点唯一（仍 1 处）。
- [x] **A-3**（测试迁移 · 不降判别力）：`Fix1` 保留 4 条真断言（非 0 + 两两唯一，走 `TransactionTracker`）；`Fix3` 保留 5 条真断言（child != parent / child_block.handle == child_tid / child_block.parent == parent_tid 等）；`A-31③` 迁移到 `TransactionTracker::split_transaction`（或 `allocate_handle`+`upsert`+`link_transactions`）并保留：非孤儿/`InLedger`、父子关联、20000 边界不撞号、水位不跳 20001；`A-6④` 改为「文件不存在 + 全树无 `g_sub_tid` + 唯一分配器」。
- [x] **A-4**（ADR V-6）：`P3.2-T12.7`（`TransactionAction` 枚举）仍绿。
- [x] **A-5**（ADR V-7，按具名用例，非文件级）：`P3.2-T12.5` / `P3.2-T12.6` 已不存在；`Fix1` / `Fix2` / `Fix3` 各含 ≥1 条 `REQUIRE`；`P3.2-T12.3` 标题不含 `TLMModule`；`P3.2-T12.7` / `T12.4` 仍绿。⚠️ `T10.3` 零 `REQUIRE` 为既有测试债，另立 change。
- [x] **A-6**（ADR V-8 部分）：`struct FragmentBuffer` 已从 `include/core/sim_object.hh` 移除；`TransactionInfo` + `TransactionAction` 仍保留；`Packet::is_fragmented` / `Packet::get_group_key` 仍在且已在 design.md「已知孤儿 API 清单」点名；5 份 ADR（X.1/X.3/X.6/X.7/X.8）已追加 2026-12-16 `## Status Update`（正文零 diff）；`ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）。
- [x] **A-7**（ADR V-8 部分）：真源 `docs/architecture/02-transaction-architecture.md` 不再含 `TLMModule` / `create_sub_transaction` / `g_sub_tid` / 「TLM 侧自动重组」；`docs/ONBOARDING.md:53/:134` 与 `include/core/AGENTS.md:36` 已改写（文件路径不再悬空；`include/core/AGENTS.md` 行删除或含 ANNOTATIONS 标记）。
- [x] **A-8**（ADR V-9）：`./build.sh && ./test.sh` 全绿（或全量 ctest 全绿）；`bash scripts/test/docs_sync_check.sh --strict` + `python3 scripts/test/agents_md_lint.py --all --strict` 通过；`bash scripts/test/archive_verify_check.sh` 通过。
- [x] **A-9**（A2 人工评审项）：确认未新增自由函数/API，且 ADR-X.19 / ADR-X.7 SU 已记录 A2 撤回与退役；`docs/architecture/02` 的示例与实际 `TransactionTracker` 签名一致。
- [x] **A-10**：`openspec validate cpptlm-tlm-module-legacy-cleanup --strict` 通过；change 归档后 KPI 活口径回填一致。
- [x] **A-11**：`Phase8TestTLM` 改派生 `SimObject` 后，`onTransactionHop` 整段 + `hop_count` + `using TLMModule::createSubTransaction` 均已删除，仅保留 `tick()`。
- [x] **A-12**：「已知孤儿 API 清单」（`TransactionInfo` / `Packet::is_fragmented` / `Packet::get_group_key`，含保留理由 + 日期）已落在 `design.md`。
- [x] **A-13**：`docs/architecture/03/04/11` 的 `class ...V2 : public TLMModule` 残留已在 ADR-X.19 登记为范围外（不要求本 change 改写，但须确认登记存在）。
- [x] **A-14**：`sim_object.hh` 的 `<map>` include 保留（删除 `FragmentBuffer` 后如需删除须单独说明并全量重编译验证）。
- [x] **A-15**（收口）：change 归档后 architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环；improvement 状态回填。

## Capabilities

- 框架层不再保留「看起来可用实则无对象」的 Legacy 基类 API（`TLMModule`）及 `FragmentBuffer` 残留。
- 子事务身份统一由 `TransactionTracker` 全局 `handle` + `TxnBlock` 承载（无第二分配器 / 无 `g_sub_tid` B 空间 / 无新孤儿自由函数）。
- 4 个零断言空壳测试清偿，测试迁移到唯一真源 API ⇒ 假覆盖归零且判别力保留。

## Impact

- **代码**：删除 1 个头文件 + 1 个 struct；无新增函数/变量；测试改写（`test_tlm_unit_kernel.cc`、`test_phase8_performance_stress.cc`、`test_p3_2_tlm_integration.cc`、`test_phase6_regression.cc` 注释）。
- **构建**：零新增 include / 零新增源文件；`sim_object.hh` 保留 `<map>`。
- **ABI**：无冻结头改动；`FragmentBuffer` / `tlm_module.hh` 非 ABI 面。下游仓若 include `tlm_module.hh` 需自行复核（隐藏假设外化）。
- **文档**：`docs/architecture/02`（architect 已改）+ `ONBOARDING` + `include/core/AGENTS.md` + 5 ADR（architect 已追加 SU）+ `ADR-X-SUMMARY.md` 摘要行 + 本 change 工件。
- **风险**：低；测试迁移需防止弱化断言（A-3/A-5 已钉住）；`docs_sync_check` 会抓 ONBOARDING 悬空路径；归档后补 `ADR-X.20` V-14 SU。
- **回滚**：恢复删除的文件/struct + 回滚测试与文档即可（单 change 可 revert）。

## V-14 仓级关闭条件（ADR-X.20 派生 · 2026-12-09 追加；A2 更新）

> 来源：`ADR-X.20` 2026-12-09 `## Status Update` 的 `criterion=V-14`（`owner=cpptlm-tlm-module-legacy-cleanup`，即本载体）。A2 不改删除面。

- **V-14 仓级双层判定② 的关闭条件** = `ADR-X.19` V-8 落地：删除 `struct FragmentBuffer{parent_id, fragment_total}`（`include/core/sim_object.hh:50-58`）+ `TLMModule::fragment_buffers_`。
- **本载体与之一致**：本 change 的 D3/V-8（删除 `FragmentBuffer` + `TLMModule` 及其 `fragment_buffers_`）**就是** V-14 关闭所需的删除面 ⇒ **本 change 归档 = V-14 仓级② 的关闭条件满足**。
- **关闭动作**：本 change 归档后，由 **architect** 在 `ADR-X.20` 追加 `## Status Update` 记 V-14 闭环（planner/builder ⛔ 不改 ADR 正文）。
- **⛔ 不新建重复议题**：V-14 关闭挂在本载体（既有），不另立 improvement。

## metis 结论

> metis 1 轮（2026-12-01）已完成（13 条建议已按原口径处置）。**2026-12-16 用户裁决 A2 后**：原 P0-1/P0-2/P1-5/P1-6 等针对「自由函数 + `g_sub_tid`」的条目随 D2 撤回而**整体作废**；本 improvement 按 A2 重写范围/AC，**不新增 metis 轮次**（该 improvement 预算已用完），A2 决策变更由用户确认并落 ADR-X.19/X.7 SU。
