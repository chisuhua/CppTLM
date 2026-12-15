# Design: cpptlm-tlm-module-legacy-cleanup（A2）

## 1. 决策与范围

- 决策源：`ADR-X.19` 2026-12-16 **A2 SU**（撤回 D2/D2b/V-3/V-4/V-5/V-10；保留 D1/D3/D4/D5）+ `ADR-X.7` 2026-12-16 SU（`g_sub_tid{20000}` B 空间退役）+ `ADR-X.20` D2/D3/V-14/V-17。
- A2 = **只做删除面**：删 `include/core/tlm_module.hh`（`TLMModule`）+ `sim_object.hh::FragmentBuffer`；不抽 `create_sub_transaction`；不保留 `g_sub_tid`。
- 子事务身份唯一真源 = `TransactionTracker` 全局 `handle`；唯一线上投影 = `TxnBlock`。

## 2. 测试迁移矩阵（不降判别力）

| 测试 | 原载体 | A2 新载体 | 保留断言 |
|---|---|---|---|
| `A-6④`（`test_tlm_unit_kernel.cc`） | 读 `tlm_module.hh` 非空 + 文件内无 `g_sub_tid`/`20000` | 断言 `tlm_module.hh` **不存在**；`scan_tree("include"/"src"/"test", 拼接串 "g_sub_"+"tid")` 无命中；`scan_tree("include", "uint64_t allocate_handle()") == 1` | 无第二分配器 / 无 B 空间计数器 |
| `A-31③` ×2（`test_tlm_unit_kernel.cc`） | `struct SubTxnHost : TLMModule` 调 `createSubTransaction` | `TransactionTracker::create_transaction` + `split_transaction(parent, 1, AGGREGATE)`；Packet 用 `replace_txn_block(*pkt->payload, tracker.record(kid)->id)` | 非 0 + `InLedger` + 父子关联 + `next_issued <= issued_before+2` + 20000 边界不撞号 + 两账本条目互不覆盖 |
| `Fix1`（`test_phase8_performance_stress.cc`） | `Phase8TestTLM::createSubTransaction` | `tracker.create_transaction` + `split_transaction` + `TxnBlock` | 3 个 child tid 两两不等 + `child_tids[0] > 0`（4 条） |
| `Fix2`（同文件） | `TLMModule` 派生 `Phase8TestTLM` 的 `reset()` | `Phase8TestTLM : SimObject`（只保留 `tick()`）；标题改 `Fix2: SimObject Reset Ordering (No Pending State)` | `is_reset_pending() == false` 等原断言 |
| `Fix3`（同文件） | `Phase8TestTLM::createSubTransaction` | `tracker.create_transaction` + `split_transaction` + `replace_txn_block` | child != 0 / child != parent / `child->get_transaction_id()==child_tid` / `block.parent==parent_tid` / `tracker.contains(child_tid)` |
| `P3.2-T12.3` | 标题含 `TLMModule`（实际测 `CrossbarTLM`） | 改名 `P3.2-T12.3: CrossbarTLM Setup` | 原断言不变 |
| `P3.2-T12.5` / `T12.6` | 零断言空壳 | **删除** | 假覆盖清偿 |
| `P3.2-T12.7` | include `tlm_module.hh` | 去 include，保留枚举断言 | `TransactionAction` 4 值 |
| `T12.4` | 无 `TLMModule` 依赖 | 保留 | CacheTLM miss |
| `test_phase6_regression.cc:296` | 注释指向 `TLMModule` | 注释改写（不点名已删类） | — |

`test_tlm_unit_kernel.cc` 的 `A-31③` 用例名去掉 `createSubTransaction` 字样；全文件不再 include `core/tlm_module.hh`。`test_phase8_performance_stress.cc` 的 `Phase8TestTLM` 删除 `onTransactionHop` / `hop_count` / `using TLMModule::createSubTransaction`，保留 `tick()` 与 `SimObject` 基类。

## 3. 已知孤儿 API 清单（保留，不删）

| API | 位置 | 保留理由 | 日期 |
|---|---|---|---|
| `TransactionInfo` | `include/core/sim_object.hh` | `ADR-X.7` 契约同族；`ADR-X.19` D3 显式登记保留（当前无使用者） | 2026-12-01 / 2026-12-16 确认 |
| `TransactionAction` | `include/core/sim_object.hh` | `ADR-X.7` 契约；`P3.2-T12.7` 直接依赖 4 枚举值 | 同上 |
| `Packet::is_fragmented()` | `include/core/packet.hh` | 随 `TLMModule` 删除后生产侧零调用；`ADR-X.19` D3 登记保留 | 2026-12-16 确认 |
| `Packet::get_group_key()` | `include/core/packet.hh` | 同上（不再回退 `stream_id`，ADR-X.20 V-14） | 2026-12-16 确认 |

## 4. 文档同步

- `docs/architecture/02-transaction-architecture.md`：§4.1 转换型行改为 `TransactionTracker` 全局 handle + `TxnBlock`；§4.2 改 A2 说明 + 正确 `split_transaction` 示例；§6.2 示例去掉自由函数；§6.3 注释去 `TLMModule` 字样（architect 已落盘，零残留）。
- `docs/ONBOARDING.md:53/:134`：移除 `tlm_module.hh` 引用（base 类列表与关键文件表）。
- `include/core/AGENTS.md:36`：删除 `tlm_module.hh` 行（或含 ANNOTATIONS；本 change 选择删除该行），保持 agents_md_lint 绿。
- 5 份 ADR（X.1/X.3/X.6/X.7/X.8）：2026-12-16 `## Status Update` 已由 architect 追加（正文零 diff）；`ADR-X-SUMMARY.md` 按自身 v8.0 纪律更新摘要行（不新增 SU 段）。
- 归档后：architect 在 `ADR-X.20` 追加 SU 记 V-14 仓级② 闭环。

## 5. 风险与取舍

- **R1 测试改写弱化**：A-3/A-5 钉住真断言数；A-31③ 迁 `split_transaction` 保留 4 类判别（non-orphan / parent / 20000 collision / watermark）。
- **R2 `A-6④` 判据形态变更**：从文件内容扫描升级为「文件不存在 + 全树无 `g_sub_tid` + 唯一分配器」；已在 ADR-X.19 SU 与 AC-2/AC-3 登记。
- **R3 文档悬空**：`ONBOARDING` 的两处路径删除由 `docs_sync_check --strict` 兜底；`include/core/AGENTS.md` 行删除由 `agents_md_lint --all --strict` 兜底。
- **R4 `sim_object.hh <map>`**：保留 include（A-14），不扩大下游传递 include 断裂面。
- **R5 下游仓 include `tlm_module.hh`**：非 23 ABI/4 冻结头；本仓无法验证，已在 ADR-X.19 Impact/SU 登记下游需复核。
- **回滚**：恢复 `include/core/tlm_module.hh` + `FragmentBuffer` + 回退测试/文档/ADR SU 即可；单 change 可 revert。

## 6. 验证载体

- `./build/bin/cpptlm_tests "[tlm_unit]" -r compact`（含 `A-6④`/`A-31③`）
- `./build/bin/cpptlm_tests "Fix*" -r compact` 与 `./build/bin/cpptlm_tests "*T12*" -r compact`（覆盖 Fix1/Fix2/Fix3 与 T12.3/T12.4/T12.7）
- `./build/bin/cpptlm_tests "[pcie]" -r compact` 等零回归
- `bash scripts/test/docs_sync_check.sh --strict`
- `python3 scripts/test/agents_md_lint.py --all --strict`
- `openspec validate cpptlm-tlm-module-legacy-cleanup --strict`
- `bash scripts/test/archive_verify_check.sh`（归档后）
- grep 判据（AC-1/AC-2/AC-7）逐条取证
