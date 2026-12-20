# cpptlm-tlm-unit-txn-runtime

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-txn-runtime
**siblings**: [cpptlm-tlm-unit-general-resolver, cpptlm-tlm-unit-root-cycle-detection, cpptlm-tlm-unit-blueprint-base, cpptlm-tlm-unit-typical-modules, cpptlm-tlm-unit-e2e-scenarios]

## Why

> **前置**：`cpptlm-tlm-unit-p5-leaf-shell-pilot` 先实施并归档（其改 `module_factory.cc`/`AGENTS.md` 与 `do_reset` 表述）；与 #1 串行合并（split §1 共享文件清单）。

现状事务运行时缺来源端口/`saved_cmd`/完成上下文/多 outstanding 记录，全局账本无生命周期协议（`decode_external_request` 无条件 upsert 会复活幽灵条目），无自发事务/多入回程，`tick()` 顺序不定，`do_reset` 缺契约。ADR-X.25 D25-3/D25-6 已定契约；本 change 落地 TlmUnit 并发事务运行时。

## What Changes

**In Scope**:

- 逐 handle 本地运行时表 `{saved_txn_block, saved_cmd, reply_route, completion_ctx, state}` + 基类 helper。
- 多入 Target 端口与回程路由（paired / legacy 分端口 `reply_route` / 转发单元 `handle→来源端口`）。
- 请求入口守卫（角色 3/4，只读）：冲突预检先于 `decode_external_request`；`Late` 排空不建账、`Unknown`/`handle==0` fail-loud；角色 1 `inboundMode()==ingress` 白名单自动分配；方向诊断优先级保留。
- 账本互斥四角色 + 收口时序（单笔 / `complete_child` / 复位错误清理含 `get_children`）；重复响应以根所有者本地墓碑为准；`Late` 排空；异常中途回滚。
- 单元自发事务、多 outstanding 乱序配对、同 tick 重入直回响应。
- `TlmUnit::tick()` 稳定顺序单一规则（完整实例路径字典序）+ 有界 watchdog 定义。
- 零延迟注册投递语义（send 入队/tick drain；无背压队列无界）。
- **`do_reset` / 端口析构契约**：基类默认 `do_reset` 排空 helper（子类覆写须调 helper 保全契约；多次 `do_reset` 幂等；端口析构释放队列未消费包回池）；**`TlmUnitPacketShell` 继承基类默认 `do_reset`**（不单独自写）并同批更新 `include/core/AGENTS.md` 旧「不补 do_reset」表述（裁决见 split §4.4）。
- **接口约束**：只读预检辅助放基类/新头，**`include/core/tlm_unit_codec.hh` 文件级零 diff**（split §3）；端口 `tick()` 保持空语义由基类 drain helper/模块驱动（裁定记入 tasks）。

**Out of Scope**:

- ⛔ 递归解析器/端口声明/别名（→ `cpptlm-tlm-unit-general-resolver`）；根级环检测（→ `cpptlm-tlm-unit-root-cycle-detection`）。
- ⛔ 蓝图基座/多 bank（→ `cpptlm-tlm-unit-blueprint-base`）；典型模块与端到端示例（→ `cpptlm-tlm-unit-typical-modules`、`cpptlm-tlm-unit-e2e-scenarios`）。
- ⛔ 不新增 cancel/epoch 字段（`TxnBlock` 8 字段冻结）；不提供生产 watchdog；不引入非零 latency/背压/retry/timing。

## Capabilities

- 多入回程无串扰、冲突 fail-loud 不污染账本、四角色收口/复位清理零泄漏。
- 自发事务/多 outstanding 乱序/重入正确配对；确定性 tick 顺序。
- 入口守卫防幽灵账本复活且保留方向诊断优先级。

## Impact

- **实现**：`include/core/tlm_unit.hh`、`include/core/tlm_unit_packet_port.hh`、可能 `src/core/tlm_unit.cc`、`src/core/tlm_unit_packet_shell.cc`（只读预检辅助落基类/新头；**`include/core/tlm_unit_codec.hh` 文件级零 diff**）；新增/扩展 `[tlm_unit]` 测试（含共享有界 tick watchdog helper）。
- **契约同步**：`tlm-unit-packet-plane`/`tlm-unit-assembly-surface` delta；`ADR-X.18`/`X.20`/`X.21`/`X.25` SU；`docs/architecture/20-...`/README 状态指针。
- **零回归面**：按 split §3 共享门禁（`[tlm_unit]` 全量 + `--list-types --json` 快照 diff 为空 + 4 冻结头/23 ABI/`tlm_unit_codec.hh` 文件级零 diff + 回基线快照 + `TxnBlock` 8 字段不变）。
- **风险/回滚**：单 change 可 revert；守卫只读/不推进水位顺序为关键风险；与 #1 串行合并。

## Acceptance

- [ ] **AC-1（V25-4 多入/守卫/四角色）**：多入回程无串扰；冲突预检先于 decode（不污染账本）；守卫仅角色 3/4 只读（`Late` 排空不建账、`Unknown`/`handle==0` fail-loud）；角色 1 `inboundMode()==ingress` `handle==0` 自动分配登记；`require_direction` 先于身份（方向错包不推进水位并报方向诊断）；**四角色逐一夹具**：角色 4 正常完成只清本地并回响应（全局条目保持）、角色 3 回送上游后清本地、角色 1/2 根所有者收口；`split_transaction` + `complete_child` 的 `arrived_mask` 断言；`remove` 不级联 ⇒ 根所有者经 `get_children` 枚举后无幽灵项；账本/池基线以测试前快照比较。
- [ ] **AC-2（V25-5 自发 + 错误/异常/复位清理）**：自发事务身份/完成上下文/与入向并存；**错误四类全覆盖**（decode/`send`/业务校验/回声违例）+ `TlmUnitBoundaryError` 中途抛出后本地表/队列/池/账本回滚；根所有者清理全部在途子条目；**active 态第二份响应** fail-loud 与「正常完成后重复响应（以本地墓碑为准）」分别断言；复位后迟到响应 `Late` 排空不投递不抛；`do_reset` 契约（子类覆写调 helper、幂等、端口析构排空回池、`TlmUnitPacketShell` 继承默认 do_reset 并回归）；无泄漏。
- [ ] **AC-3（V25-6 多 outstanding 与重入）**：≥2 笔 outstanding 乱序按 handle 配对（含混合多入）；逐 handle 断言 `cmd`+payload（专杀单标量）；同 `tick()` 调用栈立即回响应（重入）正确配对；不触发单 outstanding 错误、不丢响应、账本清理；旧壳内单在途 ChStream 语义不变；共享有界 tick watchdog helper（最大 tick 数上界定值）。
- [ ] **AC-4（V25-10 确定性 + 零延迟范围）**：`TlmUnit::tick()` 按完整实例路径字典序单一稳定规则；不同注册顺序装配同一拓扑 tick 序列一致；子类覆写 `tick()` 不调基类时的确定性口径写明；零延迟注册投递正向时序断言（`send` 入队 → `tick` drain）；TlmUnit Packet `latency != 0`（含 dotted/递归）硬错误；无 retry-queue/timing API/JSON 键承诺；无背压入向队列无界（写明为资源边界，不作为可机判通过项亦不列为不可测判据）。
- [ ] **AC-5（V25-8 reset 作用域 + 契约同步）**：单 bank/子树 reset 不重置全局 `next_issued` 水位、邻 bank 在途正常完成、被排空迟到响应 `Late` 排空且入口守卫不复活账本；builder 补齐后 main spec delta + `ADR-X.18`/`X.20`/`X.21`/`X.25` SU + doc 指针；`openspec validate cpptlm-tlm-unit-txn-runtime --strict` 通过。
