---
name: cpptlm-tlm-unit-v6-event-determinism
priority: P2
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.20
来源: "`ADR-X.20` `## Verification` V-6（P4 时间层：Event 不泄漏 + 同配置事件序列 hash 稳定 + 打乱 JSON modules 顺序结果不变 + 同一完整 key 两事件 fail-loud）；D5 R2/R3/R5"
生成时间: 2026-12-16
状态: "✅ **已实施并归档**（2026-12-16 · change `cpptlm-tlm-unit-v6-event-determinism` 归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-v6-event-determinism-verify.md` 5/5 AC PASS）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-v6-event-determinism

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## Why

`ADR-X.20` V-6 仍未闭合：`EventQueue` 比较器只比 `fire_time`（同拍顺序依赖插入/堆序，打乱 JSON `modules` 顺序会改变 tick 顺序，无稳定事件序列 hash）；`TickEvent` 无稳定逻辑身份；同拍多事件无确定性 tiebreak、无重复 key fail-loud；`EventQueue` 析构不释放未处理事件（R3 只修了 `run()` 路径）。同配置两次运行的确定性不可证伪。

## What Changes

- `Event` 增 `phase_rank` / `stable_id` / `intra_id` / `seq`；`EventPhase { DELIVERY=0, TICK=1 }`。
- `EventQueue` 排序键改为 `(fire_time, phase_rank, stable_id, intra_id, seq)` 字典序（min-heap）；同一完整 key `(fire_time, phase_rank, stable_id, intra_id)` 重复 ⇒ 调度期 fail-loud；空 `stable_id` 匿名事件与同 `(fire_time, phase_rank)` 其它事件竞争 ⇒ 调度期 fail-loud（R5）。
- `SimObject::getStableId()` = 装配路径（根→叶 `.` 连接）；`SimObject::initiate_tick()` 给 `TickEvent` 填 `stable_id` + `intra_id=0`（相位 TICK）。`TickEvent` 构造即 `phase_rank=TICK`。
- `EventQueue` 析构释放未处理事件；`pending_count()` 观测面。
- 测试：排序键与插入序无关（`stable_id` / `intra_id` 两级）、`DELIVERY < TICK`、重复 key / 匿名竞争 fail-loud、run 后与析构泄漏归零、JSON `modules` 乱序 tick 序列 hash 相同。
- 文档：新增 main spec requirement（`tlm-unit-kernel` delta `ADDED`）；`ADR-X.20` V-6 勾选 + SU；`docs/architecture/15` P4 状态同步。

## Out of Scope

- R4（`tick()` 内 `delay=0` delivery 推下一拍）—— 当前无生产 delivery 调度点，另案。
- V-9（全量回归运行级判据）/ V-20（`check_send_result` 生产调用点）—— 不在本 change。
- 业务拓扑 / D3~D6 / P5/P6 迁移。

## Capabilities

- 同一装配树内事件调度**完全确定性**：同 `fire_time` 下按相位 → 稳定逻辑身份 → 单元内序号 → 插入序 tiebreak，结果与 JSON `modules` 顺序无关。
- 重复排序键与匿名竞争 fail-loud，不静默覆盖/依赖堆序。
- Event 生命周期闭环（`run()` 处理完释放；析构清理未处理事件）。

## Impact

- **代码**：`include/core/event_queue.hh`、`include/core/sim_object.hh`、`test/test_tlm_unit_kernel.cc`。
- **契约**：`openspec/specs/tlm-unit-kernel/spec.md` 新增 requirement（delta 随 change 归档合并）；ADR-X.20 V-6 回填。
- **风险**：同拍 tick 顺序从「插入/堆序」改为稳定字典序（确定性语义变更，需 `[tlm_unit]` / `[pcie]` / `[e2e]` 回归）。
- **回滚**：单 change 可 revert（Event 字段/比较器/析构 + 测试）。

## Acceptance

- [x] **AC-1（R2 排序键）**：`EventQueue` 比较器为 `(fire_time, phase_rank, stable_id, intra_id, seq)`；`EventPhase::DELIVERY(0) < TICK(1)`；`stable_id` 相同按 `intra_id` 排序，插入序不影响结果；`V6-R2` 用例绿。
- [x] **AC-2（fail-loud）**：同一完整 key `(fire_time, phase_rank, stable_id, intra_id)` 两事件 ⇒ 调度期抛异常；空 `stable_id` 匿名事件与同 `(fire_time, phase_rank)` 事件竞争 ⇒ 调度期抛异常（R5）；失败事件内存被释放；`V6-R2` 用例绿。
- [x] **AC-3（Event 不泄漏）**：`run()` 后 `pending_count() == 0` 且事件析构；`EventQueue` 析构释放未处理事件；`V6-R3` + `V6-R3b` 用例绿。
- [x] **AC-4（JSON modules 顺序无关 + hash）**：同一配置两次运行 / 打乱 `modules` 顺序 ⇒ tick 事件序列逐项相等且 hash 相同（`V6-AC` 用例绿）；`SimObject::initiate_tick` 的 `TickEvent.stable_id = getStableId()`、`phase_rank = TICK`。
- [x] **AC-5（契约与零回归）**：`openspec validate cpptlm-tlm-unit-v6-event-determinism --strict` valid；`[tlm_unit]` / `[pcie]` / `[e2e]` 全绿；`docs_sync_check --strict` + `agents_md_lint --all --strict` 通过；`ADR-X.20` V-6 `[x]` + SU；`docs/architecture/15` P4 状态同步。
