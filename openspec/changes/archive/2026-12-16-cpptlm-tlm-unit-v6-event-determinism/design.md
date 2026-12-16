# Design: cpptlm-tlm-unit-v6-event-determinism

## 1. 决策来源

`ADR-X.20` D5：
- **R2**：`Event` 增 `phase_rank` + `stable_id`（模块名/端口路径）+ `intra_id`（单元内确定性序号）+ 单调 `seq`；比较器 `(fire_time, phase_rank, stable_id, intra_id, seq)`，`DELIVERY < TICK`；仅插入序不满足 JSON 顺序无关；同一完整 key 两事件 ⇒ fail-loud。
- **R3**：`run()` 必须释放 Event（已在 2026-12-15 覆盖补全落地，本 change 补 `EventQueue` 析构清未处理事件）。
- **R5**：无 `stable_id` 的匿名 Event 不得参与同 `(fire_time, phase_rank)` 竞争；调度期 fail-loud。

## 2. 排序键与字段

| 字段 | 类型 | 来源 / 语义 |
|---|---|---|
| `fire_time` | `uint64_t` | `cur_cycle + delay`（R1：仅由 `EventQueue::run` 推进 `cur_cycle`） |
| `phase_rank` | `uint8_t` | `EventPhase::DELIVERY=0 < TICK=1`；`TickEvent` 构造置 `TICK` |
| `stable_id` | `std::string` | `SimObject::getStableId()` = 根→叶装配路径（`.` 连接）；空 = 匿名 |
| `intra_id` | `uint64_t` | 单元内确定性序号（TickEvent = 0；同 stable_id 多事件用端口索引/事件种类/确定性事件序） |
| `seq` | `uint64_t` | `EventQueue` 单调插入序号（仅最后 tiebreak，⛔ 不作为确定性来源） |

比较器（min-heap）：逐级 `>` 比较，等价于按元组升序弹出。

## 3. fail-loud 判据

- **重复完整 key**：`EventQueue` 维护 `std::set<EventKey>`（`EventKey = (fire_time, phase_rank, stable_id, intra_id)`，不含 `seq`）；调度时插入失败 ⇒ `throw std::runtime_error`。
- **R5 匿名竞争**：维护 `live_slots_[(fire_time, phase_rank)]` 计数与 `live_anonymous_` 计数：
  - 匿名事件调度时，同 slot 已有任何在队列事件 ⇒ throw；
  - 命名事件调度时，同 slot 已有匿名事件 ⇒ throw。
  - 单个匿名事件在无同 slot 竞争时允许（不破坏既有 `EventQueue` 简单用法）。
- **所有权**：`schedule(Event*, delay)` 接管指针；校验失败时 `delete ev` 后抛出（避免失败路径泄漏）。事件出队时先 `untrack` 再 `process()`（允许 `process()` 内复用同一 key 重新调度，如 TickEvent 自续）。

## 4. 与 `SimObject` / JSON `modules` 顺序无关

`ModuleFactory::startAllTicks()` 遍历 `instances`（unordered_map 顺序不稳定）为每个顶层对象调度 `TickEvent`。改为 `TickEvent.stable_id = obj->getStableId()`（装配路径）后，同拍 tick 顺序由 `stable_id` 字典序决定，与 `modules` JSON 数组顺序及 map 遍历顺序无关；`intra_id=0`、`seq` 只在同一 `stable_id` 下兜底（正常同模块每拍只有一个 TickEvent）。

## 5. 泄漏闭环

- `run()`：出队 → `untrack` → `unique_ptr<Event>` 持有 → `process()` → 离开作用域 delete（R3 既有）。
- `~EventQueue()`：弹出并 `delete` 所有未处理事件。
- `pending_count()` 暴露队列大小作为观测面。

## 6. 测试设计（判别力）

| 用例 | 判据 | 判别力（改前必红） |
|---|---|---|
| `V6-R2` | 同 fire_time、同 phase、不同 stable_id/intra_id 与不同插入序 ⇒ 输出按 `(stable_id, intra_id)` 排序；`DELIVERY < TICK`；重复 key 抛；匿名竞争抛 | 改前比较器只比 fire_time ⇒ 不保证字典序 / 不抛异常 |
| `V6-R3b` | 析构释放未处理事件；`run()` 后 `pending_count()==0` | 改前析构不释放 ⇒ 析构计数器为 0 |
| `V6-AC` | `ModuleFactory` 两配置（`modules` 正序/乱序）tick 序列逐项相等 + FNV hash 相等 + 前 3 项按名字排序 | 改前同拍顺序依赖插入/堆序 ⇒ 乱序可不同（且无 stable_id tiebreak） |

## 7. 范围边界

- **R4**（`tick()` 内 `delay=0` delivery 推下一拍）不在本 change：当前生产代码无 delivery 调度点（仅 `TickEvent` 每拍自续 delay=1）；留待出现真实 delivery 调度时另案。
- 不改 `cur_cycle` 推进语义（R1）；不改 `DGpuBoard` 每卡独立 EQ（V-7 已守）。
