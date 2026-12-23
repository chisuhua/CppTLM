---
name: cpptlm-tlm-unit-txn-runtime
priority: P1
phase: phase-1
category: core-impl
type: feature
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-general-resolver
  - ADR-X.25
  - ADR-X.20
  - ADR-X.18
  - ADR-X.21
来源: "ADR-X.25 v0.5（D25-3 事务运行时 + D25-6 零延迟注册投递）+ docs/architecture/20-tlm-unit-design-container-infrastructure.md v0.5 §4/§7"
生成时间: 2026-12-19
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：✅ **已批准**（2026-12-19 user 条件授权「审查通过后实施」；metis 1 轮 + critic 2 轮 APPROVE）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-txn-runtime

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## 架构依据

- 真源：`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` v0.5 D25-3（本地运行时表/多入回程/请求入口守卫/账本四角色/自发事务/重复 vs 迟到/多 outstanding/确定性）、D25-6（零延迟注册投递）。
- 契约正文：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` v0.5 §4.1~§4.5、§7。
- 判据：ADR-X.25 `V25-4`、`V25-5`、`V25-6`、`V25-10`（确定性部分）、`V25-8`（reset 作用域部分）。
- 既有决策边界：`ADR-X.18` D2（校验顺序）/ B-5/D7（本 ADR 扩展）/ B-4（handle 不改写）· `ADR-X.20` V-25/`TxnBlock` 8 字段/split/complete_child · `ADR-X.21`（Packet 平面/注册投递）· `ADR-X.23`（所有权）。

## 范围

- **In Scope**：
  - 逐 handle 本地事务运行时表 `{saved_txn_block, saved_cmd, reply_route, completion_ctx, state}`（基类 helper）；响应按 handle 配对，乱序 + 同 tick 重入直回响应正确配对。
  - 多入 Target 端口 + 回程路由（paired 同一 Target 端口 / legacy 分端口显式 `reply_route`）；转发单元 `handle→来源端口` 路由。
  - 请求入口守卫（仅角色 3/4；只读）：本地 active 冲突预检先于 `decode_external_request`；`classify_handle`：`Late` 排空不建账、`Unknown` fail-loud、`InLedger` 正常；角色 1 `inboundMode()==ingress` 白名单 `handle==0` 自动分配登记；角色 2 `allocate_handle`+`upsert`；角色 3/4 `handle==0` fail-loud；保留 `require_direction` 先于身份的方向诊断优先级。
  - 账本互斥四角色 + 收口时序（单笔/拆分聚合 `complete_child`/复位错误清理含 `get_children` 子树枚举）；重复响应以根所有者本地墓碑为准；`Late` 排空不投递不抛；异常中途回滚本地项/端口队列。
  - 单元自发事务（默认根身份/完成上下文/与入向并存）。
  - 多 outstanding N 笔在途（`ADR-X.20` V-25 仅壳内 ChStream 配对通道）；旧壳单在途语义不变。
  - `TlmUnit::tick()` 子模块稳定顺序单一规则（完整实例路径字典序；不同注册顺序同拓扑一致）；有界 tick watchdog 定义（最大 tick 数上界）。
  - 零延迟注册投递语义落地（`send` 入队/tick drain；模块可在后续 tick 处理/回响应；无背压队列无界登记）。
- **Out of Scope**：
  - ⛔ 递归解析器/端口声明/别名（→ `cpptlm-tlm-unit-general-resolver`）；根级环检测（→ `cpptlm-tlm-unit-root-cycle-detection`）。
  - ⛔ 蓝图基座/多 bank（→ `cpptlm-tlm-unit-blueprint-base`）；典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
  - ⛔ 不新增 cancel/epoch 字段（`TxnBlock` 8 字段冻结）；不提供生产 watchdog；不引入非零 latency/背压/retry/timing。

## Why

现状事务运行时无统一来源端口/`saved_cmd`/完成上下文/多 outstanding 记录；全局账本无 upsert/remove 生命周期协议；`decode_external_request` 无条件 upsert 会让复位/迟到请求复活幽灵条目；无自发事务/多入回程；`tick()` 遍历 `unordered_map` 顺序不定；`do_reset` 缺契约。ADR-X.25 D25-3/D25-6 已定契约；本 change 是 TlmUnit 并发事务能力的核心落地。

## What Changes

**In Scope**：见上「范围」。  
**Out of Scope**：见上。

## Capabilities

- 多入响应回正确来源端口、无串扰、同 handle 在途冲突 fail-loud 且不污染账本。
- 自发事务闭环、多 outstanding 乱序配对、重复 vs 迟到区分、复位/错误/异常清理无泄漏。
- 入口守卫防幽灵账本复活；四角色账本收口时序可机判。
- 确定性 tick 顺序 + 有界 watchdog。

## Impact

- **实现**：`include/core/tlm_unit.hh`（本地运行时表/入口守卫/helper/稳定 tick 排序/基类 `do_reset` 排空）、`include/core/tlm_unit_packet_port.hh`（端口队列/drain/reset）、`src/core/tlm_unit_packet_shell.cc`（`TlmUnitPacketShell` 继承基类默认 `do_reset` + 必要时公共 helper 收口）、可能 `src/core/tlm_unit.cc`、**只读预检辅助落基类或新头（`include/core/tlm_unit_codec.hh` 文件级零 diff）**；测试新增/扩展 `[tlm_unit]`（共享有界 tick watchdog helper）；`include/core/AGENTS.md` 更新旧「不补 do_reset」表述（split §4.4）。
- **契约同步**：`tlm-unit-packet-plane`/`tlm-unit-assembly-surface` delta（builder P0/P1 落，列明 Requirement/Scenario 名）；`ADR-X.18`/`ADR-X.20`/`ADR-X.21`/`ADR-X.25` SU 清单 + doc 指针。
- **零回归面**：按 split §3 共享门禁（`[tlm_unit]` 全量 + `--list-types --json` 快照 diff 为空 + 4 冻结头 + 23 ABI + `tlm_unit_codec.hh` 文件级零 diff + 回基线快照 + `TxnBlock` 8 字段不变）。
- **风险/回滚**：单 change 可 revert；`TxnBlock` 8 字段/身份 codec 语义冻结面须零 diff；入口守卫只读不推进水位的顺序断言为关键风险；与 #1 串行合并。

## Acceptance

- [ ] **AC-1（V25-4 多入回程 + 入口守卫 + 四角色账本）**：≥2 Target 端口；不同入端口响应按 handle 回正确来源端口无串扰；转发单元回程正确；同 handle 两 Target 端口在途冲突 fail-loud 且冲突预检先于 `decode_external_request`；守卫仅角色 3/4 且只读（`Late` 排空不建账、`Unknown`/`handle==0` fail-loud）；角色 1 `inboundMode()==ingress` `handle==0` 自动分配登记（不被 `Late` 排空）；`require_direction` 先于身份（方向错包报方向诊断且水位不推进）；**四角色逐一夹具** + 下游应答方不得提前 `remove`（全局条目保持）+ `split_transaction`/`complete_child`/`arrived_mask` 断言 + `get_children` 清理后无幽灵项；账本/池基线以测试前快照比较；旧单入示例通过。
- [ ] **AC-2（V25-5 自发事务 + 错误/复位/异常清理）**：无外部入向时 `tick()` 驱动经 Initiator 发起自发事务（唯一 handle、默认 `parent=0`/`sibling_total=1`/`completion=NONE`）；响应经同一 Initiator 端口回完成上下文；自发与入向并存；完成/复位/错误后 `ledger_size()` 回基线且不误删他人条目；**错误四类**（decode/`send`/业务校验/回声违例）+ 异常中途抛出后本地 active 表/端口队列/池清零；根所有者经 `get_children` 等清理全部在途子条目；**active 态第二份响应** fail-loud 与「正常完成后重复响应（以本地墓碑为准）」分别断言；复位后迟到响应排空不投递不抛；`do_reset` 契约（子类覆写调 helper、幂等、端口析构排空回池、`TlmUnitPacketShell` 继承默认 do_reset 并回归）；无泄漏。
- [ ] **AC-3（V25-6 多 outstanding 与重入）**：同一端口/链路 ≥2 笔 outstanding 乱序响应按 handle 配对（含混合多入）；逐 handle 断言 `cmd`+payload（专杀单标量）；同 `tick()` 调用栈立即回响应（重入）正确配对；不触发单 outstanding 错误、不丢响应、账本清理；旧壳内单在途 ChStream 语义不变；共享有界 tick watchdog helper（最大 tick 数上界定值）。
- [ ] **AC-4（V25-10 确定性 + 零延迟范围）**：`TlmUnit::tick()` 子模块按完整实例路径字典序单一稳定规则；不同注册顺序装配同一拓扑 tick 序列一致；子类覆写 `tick()` 不调基类时的确定性口径写明；零延迟注册投递正向时序断言（`send` 入队 → `tick` drain）；TlmUnit Packet 连接 `latency != 0` 硬错误（含 dotted/递归）；无 retry-queue/timing API/JSON 键承诺；无背压入向队列无界（资源边界记为文档约束，不作为可机判通过项）。
- [ ] **AC-5（V25-8 reset 作用域 + 契约同步）**：单 bank/子树 `do_reset` 不重置全局 handle 水位、邻 bank 在途正常完成、迟到响应 `Late` 排空且入口守卫不复活账本；builder 补齐后 main spec delta + `ADR-X.18`/`X.20`/`X.21`/`X.25` SU + doc 指针；`openspec validate cpptlm-tlm-unit-txn-runtime --strict` 通过。

## 审查轨迹（metis 1 轮 + critic 2 轮 · 2026-12-19）

- **critic（plan 档）**：第 1 轮 REJECT（1 BLOCKER：p5 前置/共享文件未列；3 SHOULD_FIX + 4 NIT）→ 已修 → 闭合复审 **APPROVE / mergeable: yes / scope_exceeded: false / 0 BLOCKER**。
- **metis（1 轮）**：

- metis 对本批 6 份合并审查（P0×10 / P1×5 / P2×3）；本份处置：已解 `tlm_unit_codec.hh` 文件级零 diff（预检辅助落基类/新头）；`TlmUnitPacketShell` 继承基类默认 `do_reset` 并同步 include/core/AGENTS.md（split §4.4）；补 active 态重复响应、四角色夹具、complete_child/arrived_mask、错误四类、do_reset/端口析构、tick 确定性细节与 watchdog helper；移除不可机判的「文档口径」AC。
- 拆分规格（V25 归属矩阵 / 共享门禁 / 裁决 / 依赖顺序）：`.rddf/roadmap/tlm-unit-general-infrastructure-change-split.md`。
