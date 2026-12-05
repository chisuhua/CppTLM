# cpptlm-tlm-unit-core-consolidation

> **状态**：Proposed（2026-12-05 立项）｜**类型**：core-impl / 去债务
> **来源**：2026-12-05 TlmUnit 全域代码审查（build agent）
> **前置**：`cpptlm-tlm-unit-subtopology`（已归档）· `cpptlm-tlm-unit-poc`（已提交 `1095710a`，架构一致性待证）
> **⚠️ 开工门槛（用户 2026-12-05 裁决）**：本 change 的 M1~M6 会把手头的 PoC 端口/所有权/边界语义**固化进 `include/core/`** ⇒ **开工前置 = PoC 架构一致性审查（critic / 等价独立取证）通过**。顺序固定为「**先证 PoC 概念符合架构期望 → 再重构（M1~M6）→ 最后补 CI（ASan 等正交安全网）**」；CI 可缓，架构取证不可缓。
> **后继**：`cpptlm-tlm-unit-json-assembly`（装配面；本 change 先稳定端口/所有权/边界契约）

## Why

PoC 是当前 `TlmUnit` **唯一**带外部 Packet 端口的实现，但它与 core 的 `TlmUnitPacketPort*` 形成**两套并行实现**，
并在 2026-12-05 的 P0 全量运行中直接引爆：

- `include/poc/poc_unit.hh` 的 `send_external_{request,response}` 在 `catch` 内 `PacketPool::release(pkt)`，
  而同步接收方的 `PacketReleaseGuard` 在异常展开时已释放同一包 ⇒ **二次释放** ⇒ `~PacketPool`
  退出期 `double free or corruption`（`poc_s03/s07/s16/s18/s19`）。
- 该 bug 已按用户裁决 **A1** 临时修复（删除 catch-release + `poc_s03` 池计数回归），
  但**根因仍在**：同一「外部 Packet 端口」被两套类实现，所有权约定各写各的。

同时审查确认以下结构性债务（详见 `design.md`）：

1. 边界校验三套深度（poc 端口 / core 端口 / codec）；`ingress` 模式在装配路径**不可达**。
2. `payload_type` 校验只在文档/ADR 里（`ADR-X.21 D2` / doc16 G3 / 主 spec），代码零实现；
   `payload_type_registry` 仅 PoC 使用。
3. `PacketReleaseGuard`、`ShellInPort<BundleT>` 等可复用件困在 `include/poc/`，生产代码无法复用。
4. 小债：`TlmUnit::tick` 复制 `SimModule::tick`；`txn_block.hh` 的 `narrow*` 抛 `std::runtime_error`；
   `encode_external_response` 缺 payload 静默 return；`TlmUnit` 内嵌 4 个测试专用 virtual。

## What Changes

| # | 改动 | 落点 | 说明 |
|:--:|---|---|---|
| M1 | **外部 Packet 端口唯一化** | `include/core/tlm_unit_packet_port.hh`、`include/poc/poc_unit.hh` | PoC 删除 `poc::PacketInPort/PacketOutPort`，改用 `TlmUnitPacketPortInitiator/Target`；投递 = `on_tick` 内 drain（最小改动，保留 core 队列模型） |
| M2 | **所有权守卫下沉** | 新 `include/core/tlm_unit_packet_guard.hh` | `PacketReleaseGuard` 从 poc 提升为 `tlm_unit::PacketReleaseGuard`（入向接收方释放的唯一载体） |
| M3 | **壳↔叶端口下沉** | 新 `include/core/tlm_unit_shell_port.hh` | `poc::ShellInPort<BundleT>` → `tlm_unit::ShellInletPort<BundleT>`；PoC 改为继承/别名 |
| M4 | **边界校验单一入口** | `tlm_unit_packet_port.hh`、`tlm_unit_codec.hh` | 端口只做「投递 + 所有权」，payload/方向/`validate_block` 统一由 `decode_external_*` 负责；`InboundMode` 由 `TlmUnit::inboundMode()` 提供（恢复 ingress 可达） |
| M5 | **`payload_type` 注册校验** | `payload_type_registry` + codec 边界 | `type_id` 必须已注册 ⇒ 否则 `TlmUnitBoundaryError`；注册表成为唯一真源（PoC 之外首次生产使用） |
| M6 | **小债清理** | `tlm_unit.hh`、`txn_block.hh`、`tlm_unit_codec.hh` | tick 复用 `SimModule::tick`；`narrow8/16` 改抛 `TlmUnitBoundaryError`；response 缺 payload 改 fail-loud；4 个测试探针移入 `#ifdef CPPTLM_TESTING` |

## Out of Scope

- `on_assembled()` / `set_host()` / binder tag / parent 链 ⇒ `cpptlm-tlm-unit-json-assembly`（ADR-X.22 D2/D3b/D5）。
- `ShellOutstanding` 从 codec 头拆出（属 kernel 在飞工作，另行收口）。
- `TransactionTracker` 全局单例 / 测试隔离（另立 backlog）。
- 迁移 `include/poc/` 的拓扑/单元夹具到 core（ADR-X.22 D6：PoC 类保持零注册 + 手工夹具）。
- 冻结面（4 头 + `TxnBlock` 字段集 + Bundle 结构体）零改动。

## Capabilities

- 外部 Packet 端口只有一个实现（core），PoC 与未来生产壳共用；所有权契约只有一条。
- 边界校验只有一个入口（codec），`ingress` 模式可用、错误措辞一致。
- `payload_type` 从「文档声称」变成「机判强制」。

## Impact

- 触及 `include/core/` 4 个头 + `include/poc/` 7 个头 + `test/test_tlm_unit_poc_*.cc` + `src/poc/`（若有）。
- 行为变化：非法 `type_id` 由「静默通过」变 fail-loud；PoC 异常路径不再二次释放；
  `TlmUnitPacketPortTarget` 不再无条件 strict。
- 回滚：M1~M3 可按「恢复 poc 端口类 + 保留 core 端口」回滚；M4/M5 为边界语义，回滚需保留原行为断言。

## Acceptance

- [ ] **AC-1（端口唯一）**：`grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` == 0；PoC 单元引用 `TlmUnitPacketPort*`。
- [ ] **AC-2（PoC 全绿）**：`[tlm_unit][poc]` 22 cases 全绿且**退出码 0**；`poc_s03` 的池计数回归断言保留。
- [ ] **AC-3（所有权单一）**：`grep -rn "catch" -A2 include/poc/*.hh | grep -c release` == 0；core `send` 三路径一致（PPR-03/PPR-10 绿）。
- [ ] **AC-4（校验单一 + ingress）**：端口类内 `get_txn_block` / `validate_block` 零调用；新增用例：`InboundMode::ingress` 下缺 handle 的请求 ⇒ 自动分配并通过（strict 下仍抛）。
- [ ] **AC-5（payload_type）**：未注册 `type_id` ⇒ `TlmUnitBoundaryError`；已注册 ⇒ 通过（正反双例）。
- [ ] **AC-6（债项）**：tick 复用后 `on_tick` 仍恰调用一次；`narrow8(256)` 抛 `TlmUnitBoundaryError`；`encode_external_response` 无 payload ⇒ 抛。
- [ ] **AC-7（零回归）**：`[tlm_unit]` / `[simmodule]` 全绿；5 份具名配置 `rc=0`；`--list-types` 行数与**改动前快照**逐行一致（⛔ 不固化计数 —— 快照用 `./build/bin/cpptlm_sim --list-types | wc -l` 现取本次值做当次比对，不写进任何判据常量）。
- [ ] **AC-8（文档）**：`include/core/AGENTS.md` 增「端口所有权 + core/poc 边界」两条；`ADR-X.21` 追加 `## Status Update`（D2 payload_type 落地），不改正文。
