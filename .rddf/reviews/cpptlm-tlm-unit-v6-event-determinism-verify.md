# verify · cpptlm-tlm-unit-v6-event-determinism

> **change**: `cpptlm-tlm-unit-v6-event-determinism`
> **判据来源**: `proposal.md` `## Acceptance`（AC-1 ~ AC-5）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `5441833adc3e3f52bd227f402c34b538b270ca49`（lightweight 实施直接落 main；验证前补建 `openspec/cpptlm-tlm-unit-v6-event-determinism` 锚点分支指向该 commit，base 记 `be24d0b8`）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-v6-event-determinism.json`（schema v2，`verification_state=passed`，`failed_acs=[]`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 1. 判定汇总

**5 / 5 AC pass，0 fail**。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | R2 排序键 + 相位 + 插入序无关 | pass | `event_queue.hh` 排序键/`EventPhase`/`getStableId`；`V6-R2` 绿（`[v6]` 3 cases / 24 assertions） |
| AC-2 | 重复 key / 匿名竞争 fail-loud | pass | `EventKey` set + `live_slots_/live_anonymous_`；失败释放事件；`V6-R2` 断言抛 + `destroyed` 计数 |
| AC-3 | Event 不泄漏 | pass | `run()` unique_ptr 释放 + `~EventQueue()` drain；`V6-R3` + `V6-R3b` 绿；`pending_count()` |
| AC-4 | 同配置 hash + JSON modules 乱序无关 | pass | `SimObject::initiate_tick` 赋 `stable_id/intra_id`；`V6-AC`（两配置 hash 相等 + 前 3 项 m_a/m_b/m_c）绿 |
| AC-5 | 契约/文档/零回归 | pass | `openspec validate --strict` valid；`[tlm_unit]` 169/1461、`[pcie]` 453/36777、`[e2e]` 159/7548 绿；docs/agents 闸 rc=0；ADR-X.20 V-6 `[x]` + SU；doc15 P4 状态更新 |

## 2. 逐条取证（实测命令）

- **AC-1**：`grep -n "phase_rank\|stable_id\|intra_id\|EventKey" include/core/event_queue.hh` → 字段与比较器 `(fire_time, phase_rank, stable_id, intra_id, seq)` 在 `:26/:71-75`；`EventPhase { DELIVERY=0, TICK=1 }`；`SimObject::getStableId()` `:247-256` 装配路径；`./build/bin/cpptlm_tests "[tlm_unit][guard][v6]" -r compact` → `All tests passed (24 assertions in 3 test cases)`（`V6-R2` 断言 `b,a,c` 插入序与 `c,b,a` 插入序结果均 `a,b,c`、hash 相等；`z(DELIVERY)` 先于 `a(TICK)`；同 stable_id 按 intra_id）。
- **AC-2**：`include/core/event_queue.hh:98-152` 重复 `EventKey` 插入失败 throw、匿名 slot 竞争 throw；失败路径 `delete ev`；`V6-R2` 用 `REQUIRE_THROWS_AS(..., std::runtime_error)` 与 `destroyed` 计数（1 → run 后 2）验证；匿名 + named 同 slot 抛、队列保留 1 项。
- **AC-3**：`include/core/event_queue.hh:108-114` `~EventQueue()` 弹出 delete；`run()` `unique_ptr<Event>` 释放（R3）；`V6-R3` 与 `V6-R3b`（析构 `destroyed==1`、run 后 `pending_count()==0`）绿。
- **AC-4**：`include/core/sim_object.hh:104-108` `initiate_tick()` 设置 `stable_id=getStableId()` / `intra_id=0`；`TickEvent` 构造 `phase_rank=TICK`；`V6-AC` 用 `ModuleFactory` 两配置（`modules` 正序/乱序）+ `startAllTicks` + `run(5)`：`l1 == l2`、FNV hash 相等、`l1[0..2] == m_a,m_b,m_c`。
- **AC-5**：`openspec validate cpptlm-tlm-unit-v6-event-determinism --strict` → valid；`openspec validate --changes --strict` → 2 passed；`[tlm_unit]` → `All tests passed (1461 assertions in 169 test cases)`；`[pcie]` → 453/36777；`[e2e]` → 159/7548；`docs_sync_check.sh --strict` rc=0；`agents_md_lint.py --all --strict` rc=0；`docs/adr/ADR-X.20` V-6 行 `[x]` + 2026-12-16 SU；`docs/architecture/15` §7 P4 行 `✅ 已实施`。

## 3. 失败项与路由

无（`failed_acs = []`），未触发回环（1/3 轮）。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 改动文件 grep 0 命中 |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无 |
| 被 skip 的测试 | 无 |
| 未替换的 mock | 无 |
| 临时 fallback 分支 | 无 |

## 5. 备注

- **R4 不在本 change**：`tick()` 内 `delay=0` delivery 推下一拍目前无生产调度点（仅 `TickEvent` 自续 delay=1），已在 design §7 登记为后续 backlog。
- 同拍 tick 顺序由插入/堆序改为稳定字典序（语义变更）；`[pcie]`/`[e2e]` 全绿验证无回归。
