# cpptlm-tlm-unit-v6-event-determinism

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-v6-event-determinism
**siblings**: []

## Why

`ADR-X.20` V-6（P4 时间层）仍未闭合：`include/core/event_queue.hh` 的比较器只比 `fire_time`（同拍顺序取决于插入/堆序 ⇒ 打乱 JSON `modules` 顺序结果会变）；`TickEvent` 无稳定逻辑身份；同一完整排序键重复不 fail-loud；`EventQueue` 析构不释放未处理事件（R3 只覆盖 `run()` 路径）。同配置两次运行的事件序列 hash 不可证伪。

决策真源 = `ADR-X.20` D5（R2 / R3 / R5）+ Verification V-6。

## What Changes

**In Scope**：

- `Event` 增 `phase_rank` / `stable_id` / `intra_id` / `seq`；新增 `EventPhase { DELIVERY=0, TICK=1 }`。
- `EventQueue` 比较器改为字典序 `(fire_time, phase_rank, stable_id, intra_id, seq)`；`DELIVERY < TICK`。
- 调度期 fail-loud：同一完整 key `(fire_time, phase_rank, stable_id, intra_id)` 两事件；空 `stable_id` 匿名事件与同 `(fire_time, phase_rank)` 事件竞争（R5）。失败时释放传入事件。
- `SimObject::getStableId()`（装配路径根→叶 `.` 连接）；`initiate_tick()` 给 `TickEvent` 赋 `stable_id=getStableId()`、`intra_id=0`；`TickEvent` 构造置 `phase_rank=TICK`。
- `EventQueue::~EventQueue()` 释放未处理事件；`pending_count()` 观测面。
- 测试：`V6-R2`（排序键/插入序无关/相位/重复 key/匿名竞争）、`V6-R3b`（析构清理 + run 归零）、`V6-AC`（ModuleFactory 两次运行 + JSON `modules` 乱序 hash 相同）。
- 文档：`openspec/specs/tlm-unit-kernel` 新增 `tlm-unit-event-time-determinism` requirement（delta）；`ADR-X.20` V-6 勾选 + SU；`docs/architecture/15-tlm-unit-architecture.md` P4 状态更新。

**Out of Scope**：

- R4（`tick()` 内 `delay=0` delivery 推下一拍）—— 当前无生产 delivery 调度点，另案。
- V-9 / V-20 / 其它 ADR 判据；D3~D6 / P5/P6 迁移；不新增模块类型注册（测试内注册的 `V6TickOrderModule` 仅测试用，不进生产注册表）。

## Capabilities

- 同一装配树事件调度确定性：同 `fire_time` 按 `phase_rank` → `stable_id` → `intra_id` → `seq` 排序，结果与 JSON `modules` 顺序无关。
- 排序键重复 / 匿名竞争 fail-loud，不依赖堆序或插入序。
- Event 生命周期闭环：`run()` 处理完释放、析构释放未处理事件。

## Impact

**受影响面**：`include/core/event_queue.hh` · `include/core/sim_object.hh` · `test/test_tlm_unit_kernel.cc` · `openspec/specs/tlm-unit-kernel/spec.md`（delta）· `docs/architecture/15-tlm-unit-architecture.md` · `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（SU+V-6 回填）。

**风险**：同拍 tick 顺序从插入/堆序改为稳定字典序（语义变更）⇒ 以 `[tlm_unit]` / `[pcie]` / `[e2e]` 回归兜底。

**回滚**：Event 字段 + 比较器 + 析构 + 测试单 change 可 revert。


## Acceptance

- [ ] **AC-1（R2 排序键）**：`EventQueue` 比较器为 `(fire_time, phase_rank, stable_id, intra_id, seq)`；`EventPhase::DELIVERY(0) < TICK(1)`；`stable_id` 相同按 `intra_id` 排序，插入序不影响结果；`V6-R2` 用例绿。
- [ ] **AC-2（fail-loud）**：同一完整 key `(fire_time, phase_rank, stable_id, intra_id)` 两事件 ⇒ 调度期抛异常；空 `stable_id` 匿名事件与同 `(fire_time, phase_rank)` 事件竞争 ⇒ 调度期抛异常（R5）；失败事件内存被释放；`V6-R2` 用例绿。
- [ ] **AC-3（Event 不泄漏）**：`run()` 后 `pending_count() == 0` 且事件析构；`EventQueue` 析构释放未处理事件；`V6-R3` + `V6-R3b` 用例绿。
- [ ] **AC-4（JSON modules 顺序无关 + hash）**：同一配置两次运行 / 打乱 `modules` 顺序 ⇒ tick 事件序列逐项相等且 hash 相同（`V6-AC` 用例绿）；`SimObject::initiate_tick` 的 `TickEvent.stable_id = getStableId()`、`phase_rank = TICK`。
- [ ] **AC-5（契约与零回归）**：`openspec validate cpptlm-tlm-unit-v6-event-determinism --strict` valid；`[tlm_unit]` / `[pcie]` / `[e2e]` 全绿；`docs_sync_check --strict` + `agents_md_lint --all --strict` 通过；`ADR-X.20` V-6 `[x]` + SU；`docs/architecture/15` P4 状态同步。
