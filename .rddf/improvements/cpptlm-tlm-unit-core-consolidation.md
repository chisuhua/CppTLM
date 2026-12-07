---
name: cpptlm-tlm-unit-core-consolidation
priority: P0
phase: phase-1
category: core-impl
type: refactor
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - cpptlm-tlm-unit-subtopology
  - cpptlm-tlm-unit-poc
来源: 2026-12-05 TlmUnit 全域代码审查（build agent）＋ P0 实测暴露的 PoC 异常路径二次释放
生成时间: 2026-12-05
状态: "✅ 已归档（2026-12-06 · openspec/changes/archive/2026-12-06-cpptlm-tlm-unit-core-consolidation；M1~M3 落地，M4~M6 移出为后续 change；见 .rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# improvement: cpptlm-tlm-unit-core-consolidation

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
**优先级**: P0 | **来源**: 2026-12-05 TlmUnit 审查 + PoC P0 运行事故
**阶段**: phase-1 | **分类**: core-impl | **类型**: refactor

## Why

`TlmUnit` 外部 Packet 端口目前有**两套实现**（core `TlmUnitPacketPort*` 与 `poc::PacketIn/OutPort`），
所有权约定各写各的。2026-12-05 的 P0 全量运行中，PoC 的 `send_external_*` 在 catch 内二次释放入向包
（接收方 `PacketReleaseGuard` 已释放）⇒ `~PacketPool` 退出期 `double free`。A1 已临时修复，
但双实现/双约定的根因仍在；同时审查确认边界校验三套深度、`payload_type` 校验缺失、
可复用件（释放守卫 / 壳侧端口）困在 `include/poc/`。

## What Changes

1. **M1 端口唯一化**：PoC 改用 `TlmUnitPacketPort*`，删除 `poc::PacketInPort/PacketOutPort`。
2. **M2/M3 可复用件下沉**：`PacketReleaseGuard` → `include/core/tlm_unit_packet_guard.hh`；
   `ShellInPort<BundleT>` → `include/core/tlm_unit_shell_port.hh`。
3. **M4 边界单入口**：端口只投递 + 所有权；方向/payload/`validate_block` 统一 codec；恢复 `ingress` 可达。
4. **M5 payload_type**：`type_id` 必须已注册，否则 `TlmUnitBoundaryError`。
5. **M6 小债**：tick 复用、narrow 异常类型、response 缺 payload fail-loud、测试探针隔离。

## Acceptance

见 `openspec/changes/cpptlm-tlm-unit-core-consolidation/proposal.md` 的 AC-1 ~ AC-8。关键三条：
`include/poc/` 无自有 Packet 端口类；`catch+release` 全域为 0；`ingress` 与未注册 `type_id` 正反双例可执行。

## Capabilities

- 外部 Packet 端口单一实现、单一所有权契约（PoC 与未来生产壳共用）。
- 边界校验单一入口；错误措辞一致；ingress 模式可用。
- `payload_type` 由文档声称变为机判强制。

## Impact

- 触及 `include/core/`（4 头）与 `include/poc/`（7 头）+ poc 测试；冻结面零改动。
- 行为变化：未注册 `type_id` fail-loud；PoC 异常路径不再二次释放；端口不再无条件 strict。
- 后继：为 `cpptlm-tlm-unit-json-assembly` 提供稳定的端口/所有权契约。
