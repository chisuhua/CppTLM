# Tasks: cpptlm-tlm-unit-v6-event-determinism

- [x] **T1（AC-1 / AC-2 代码）**：`include/core/event_queue.hh` 增 `EventPhase` + Event 字段（`phase_rank`/`stable_id`/`intra_id`/`seq`）；比较器改为 `(fire_time, phase_rank, stable_id, intra_id, seq)`；调度期重复完整 key / 匿名竞争 fail-loud（失败释放事件）；`SimObject::getStableId()` + `initiate_tick()` 填 `TickEvent.stable_id/intra_id`；`TickEvent` 构造置 `phase_rank=TICK`。
- [x] **T2（AC-3 代码）**：`EventQueue::~EventQueue()` 释放未处理事件；`pending_count()` 观测面；出队先 `untrack` 再 `process()`（支持自续）。
- [x] **T3（AC-1~AC-4 测试）**：`test/test_tlm_unit_kernel.cc` 新增 `V6-R2`（排序键/插入序无关/相位/重复 key/匿名竞争）、`V6-R3b`（析构清理 + run 归零）、`V6-AC`（ModuleFactory 两次运行 + JSON `modules` 乱序 hash 相同）。
- [x] **T4（AC-5 契约/文档）**：新增 main spec delta `specs/tlm-unit-kernel/spec.md`（`ADDED` requirement `tlm-unit-event-time-determinism` + TUK-10/11/12）；`openspec validate cpptlm-tlm-unit-v6-event-determinism --strict` valid；`ADR-X.20` V-6 `[x]` + SU；`docs/architecture/15-tlm-unit-architecture.md` P4 状态更新。
- [x] **T5（AC-5 验证）**：构建通过；`[tlm_unit]` / `[pcie]` / `[e2e]` 全绿；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-v6-event-determinism-verify.md`；归档 change 并回填 KPI/improvement 状态。
