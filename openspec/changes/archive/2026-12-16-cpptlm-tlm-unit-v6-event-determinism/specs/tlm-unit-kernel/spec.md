## ADDED Requirements

### Requirement: tlm-unit-event-time-determinism

`EventQueue` SHALL 以字典序 `(fire_time, phase_rank, stable_id, intra_id, seq)` 调度事件，且 `EV_DELIVERY(0) < EV_TICK(1)`；`stable_id` SHALL 为模块装配路径（根→叶 `.` 连接），`intra_id` SHALL 为单元内确定性序号（⛔ 插入序）；同一完整排序键 `(fire_time, phase_rank, stable_id, intra_id)` 出现两个在队列事件 SHALL fail-loud；无 `stable_id` 的匿名事件 SHALL NOT 参与同 `(fire_time, phase_rank)` 竞争（调度期 fail-loud）；`run()` 处理完事件 SHALL 释放 Event，且 `EventQueue` 析构 SHALL 释放全部未处理事件。

#### Scenario: TUK-10 —— 排序键确定性与插入序无关

- **WHEN** 同 `fire_time` / 同 `phase_rank` 下以不同插入顺序调度 `stable_id` 为 `b` / `a` / `c` 的事件，或同 `stable_id` 下不同 `intra_id`
- **THEN** 处理顺序 SHALL 按 `(stable_id, intra_id)` 字典序，与插入顺序无关
- **AND** 同 `fire_time` 下 `DELIVERY(0)` SHALL 先于 `TICK(1)`（即使 DELIVERY 事件 `stable_id` 字典序更大）
- **AND** 两次运行（含打乱 JSON `modules` 顺序）的事件序列 SHALL 逐项相等且 hash 相同

#### Scenario: TUK-11 —— 重复 key 与匿名竞争 SHALL fail-loud

- **WHEN** 对同一完整排序键 `(fire_time, phase_rank, stable_id, intra_id)` 调度第二个在队列事件
- **THEN** `EventQueue::schedule` SHALL 抛出异常，且失败事件 SHALL 被释放
- **AND** 空 `stable_id` 的匿名事件与同 `(fire_time, phase_rank)` 的任何其它事件竞争 SHALL 在调度期 fail-loud

#### Scenario: TUK-12 —— Event 生命周期闭环

- **WHEN** 事件被 `EventQueue::run` 处理完，或 `EventQueue` 析构时队列仍有未处理事件
- **THEN** 事件 SHALL 被释放（`run()` 后 `pending_count() == 0`；析构后无未释放事件）
