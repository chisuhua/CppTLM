# cpptlm-tlm-unit-core-consolidation

> **状态**：Proposed（2026-12-05 立项）｜**类型**：core-impl / 去债务
> **来源**：2026-12-05 TlmUnit 全域代码审查（build agent）
> **前置**：`cpptlm-tlm-unit-subtopology`（已归档）· `cpptlm-tlm-unit-poc`（已提交 `1095710a`，架构一致性待证）
> **⚠️ 开工门槛（用户 2026-12-05 裁决）**：本 change 的 **M1~M3**（外部 Packet 端口唯一化 + `PacketReleaseGuard` 下沉 + `ShellInletPort` 下沉，即「把 PoC 的端口/所有权/壳端口移入 `include/core/`」）会把手头的 PoC 端口/所有权语义**固化进 `include/core/`** ⇒ **开工前置 = PoC 架构一致性审查（critic / 等价独立取证）通过**。顺序固定为「**先证 PoC 概念符合架构期望 → 再重构（M1~M3）→ 最后补 CI**」。
> **范围收敛（2026-12-05，oracle+critic 共识）**：**M4（边界校验单一入口/ingress）、M5（`payload_type` 强制）、M6（小债）移出本 change，作为后续独立 change**（M4 需带 `tlm-unit-packet-plane ## MODIFIED` + `ADR-X.21` SU；M5 属边界；M6 债务独立）。本 change delta **只含 M1~M3 已实现能力**（`tlm-unit-port-ownership-single-source`），归档不冻未实现契约。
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
| M3 | **壳↔叶端口下沉** | 新 `include/core/tlm_unit_shell_port.hh` + `poc::ShellOutletPort` | `ShellInletPort<BundleT>` 下沉 + `ShellOutletPort:ChStreamInitiatorPort`；PoC `ShellInPort` 用**别名**（非继承，保 ADR-X.22:72 引用） |
| ~~M4~~ | ~~边界校验单一入口~~ | — | **→ 后续独立 change**（需 `tlm-unit-packet-plane ## MODIFIED` + `ADR-X.21` SU；违反 main spec:24 若不带） |
| ~~M5~~ | ~~`payload_type` 注册校验~~ | — | **→ 后续独立 change**（属边界校验） |
| ~~M6~~ | ~~小债清理~~ | — | **→ 后续独立 change**（tick 复用 / narrow 异常 / response fail-loud / 测试探针） |

## Out of Scope

- `on_assembled()` / `set_host()` / binder tag / parent 链 ⇒ `cpptlm-tlm-unit-json-assembly`（ADR-X.22 D2/D3b/D5）。
- `ShellOutstanding` 从 codec 头拆出（属 kernel 在飞工作，另行收口）。
- `TransactionTracker` 全局单例 / 测试隔离（另立 backlog）。
- 迁移 `include/poc/` 的拓扑/单元夹具到 core（ADR-X.22 D6：PoC 类保持零注册 + 手工夹具）。
- 冻结面（4 头 + `TxnBlock` 字段集 + Bundle 结构体）零改动。

## Capabilities

> 本 change（M1~M3）只交付「外部 Packet 端口唯一化 + 所有权单源 + 壳端口下沉」；下列标 → 的属 M4/M5/M6，**已移出为后续独立 change**。

- 外部 Packet 端口只有一个实现（core），PoC 与未来生产壳共用；所有权契约只有一条。
- （→ 后续独立 change，M4）边界校验只有一个入口（codec），`ingress` 模式可用、错误措辞一致。
- （→ 后续独立 change，M5）`payload_type` 从「文档声称」变成「机判强制」。

## Impact

- 触及 `include/core/` 新增 2 头（`tlm_unit_packet_guard.hh` / `tlm_unit_shell_port.hh`）+ `tlm_unit_packet_port.hh` + `include/poc/` + `test/test_tlm_unit_poc_*.cc`（+ `src/poc/` 若有）。
- 行为变化（仅 M1~M3）：外部 Packet 平面由组合投递改**注册队列 + tick drain**；PoC 异常路径不再二次释放（所有权单源）。
- （→ M4/M5）非法 `type_id` 变 fail-loud、`Target` 不再无条件 strict —— **不在本 change**。
- 回滚：**M2/M3 可独立 revert（纯加法）**；**M1 不独立 revert**（依赖 M3 的 `ShellOutletPort`；revert M1 需连 M3 一起，或先做临时 outlet 桩）。详见 `design.md §6` 回滚表。

## Acceptance

- [ ] **AC-1（端口唯一）**：`grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` == 0；PoC 单元引用 `TlmUnitPacketPort*`。
- [ ] **AC-2（PoC 全绿）**：`[tlm_unit][poc]` 22 cases 全绿且**退出码 0**；`poc_s03` 的池计数回归断言保留。
- [ ] **AC-3（所有权单一）**：`grep -rn "catch" -A2 include/poc/*.hh | grep -c release` == 0；core `send` 三路径一致（PPR-03/PPR-10 绿）。
- [ ] **AC-4（→ 后续独立 change）**：~~校验单一 + ingress~~（M4，移出本 change）。
- [ ] **AC-5（→ 后续独立 change）**：~~payload_type~~（M5，移出本 change）。
- [ ] **AC-6（→ 后续独立 change）**：~~债项~~（M6，移出本 change）。
- [ ] **AC-7（零回归）**：`[tlm_unit]` / `[simmodule]` 全绿；5 份具名配置 `rc=0`；`--list-types` 行数与**改动前快照**逐行一致（⛔ 不固化计数 —— 快照用 `./build/bin/cpptlm_sim --list-types | wc -l` 现取本次值做当次比对，不写进任何判据常量）。
- [ ] **AC-8（文档）**：`include/core/AGENTS.md` 增「端口所有权 + core/poc 边界」两条 + 登记 2 个新 core 头（`tlm_unit_packet_guard.hh` / `tlm_unit_shell_port.hh`）。
