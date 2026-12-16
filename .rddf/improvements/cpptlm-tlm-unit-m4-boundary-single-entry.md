---
name: cpptlm-tlm-unit-m4-boundary-single-entry
priority: P2
phase: phase-1
category: core-impl
type: refactor
主题: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
依赖:
  - ADR-X.21
  - ADR-X.18
  - cpptlm-tlm-unit-payload-type-validation
来源: "`core-consolidation` 移出项 M4（`tasks.md:51-58` T4.1~T4.4）+ `ADR-X.21` D2 + main spec `tlm-unit-packet-plane` 边界校验条款"
生成时间: 2026-12-16
状态: "✅ **已实施并归档**（2026-12-16 · change `cpptlm-tlm-unit-m4-boundary-single-entry` 归档；验收报告 `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md` 5/5 AC PASS）"
roadmap_ref:
  project_id: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成
  phase: phase-1
---

# cpptlm-tlm-unit-m4-boundary-single-entry

**主题**: 通用基础架构 (事务/错误/复位/拓扑/metrics) v1.2 治理完成

## Why

M5 把 `payload_type` 校验落在 `TlmUnitPacketPort`（过渡落点），与「边界校验单一入口」目标冲突：端口现在同时承担投递/所有权 + 5 序校验（`validate_outbound_packet`），方向/身份/类型判定散落端口层；`decode_external_*`（codec）是第二套校验且未消费 `payload_type`。`TlmUnit::inboundMode()` 无生产消费点（`TlmUnitPacketShell::tick` 硬编码 `strict`，ingress 不可达）。`check_send_result` 只有测试调用点（V-20 事实张力）。

## What Changes

- **T4.1 端口只投递 + 所有权**：删除 `tlm_unit_packet_port.hh` 的 `detail::validate_outbound_packet` 与 `send/recv` 校验调用；`send` 保留消费契约（nullptr 拒绝、clone、释放原包、失败释放副本并 `check_send_result` fail-loud）；`recvReq/recvResp` 只入队（所有权在入队时转移）。
- **T4.1 codec 单一入口**：`decode_external_request` / `decode_external_response` 成为唯一边界校验入口；固定序 = 空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0；ingress 自动分配且保留既有 type_id/len）→ `payload_type` 已注册 → `validate_block`（响应再判未知 handle）。
- **T4.2 ingress 生产消费点**：`TlmUnitPacketShell::tick()` 用 `inboundMode()` 替代硬编码 `InboundMode::strict`；`TlmUnit::inboundMode()` 成为生产可覆写点（ingress 路径可达）；Poc 消费点同步使用 `inboundMode()`。
- **测试迁移**：`test/isolated/tlm_unit_payload_type_probe.cc` 改为对 codec 解码入口做 5 序/未注册/正例/所有权矩阵；`test/test_tlm_unit_packet_plane.cc` / `test_tlm_unit_poc_topology.cc` / `test_tlm_unit_kernel.cc` 同步新契约（端口投递不校验 ⇒ 校验在 decode 入口）；新增 `inboundMode()` 生产消费用例。
- **契约**：`tlm-unit-packet-plane` MODIFIED delta（`tlm-unit-packet-port` + `tlm-unit-packet-ownership`）；`ADR-X.21` SU（D2 边界校验落点）;`ADR-X.18` SU（D2 顺序句：类型优先 → payload → 方向 → 身份 → payload_type）；`ADR-X.20` V-20 补生产调用点说明。

## Out of Scope

- 新校验语义变更（仍为 M5 的 `payload_type ∈ registry`、`handle != 0`、`validate_block` 等；只搬落点/统一入口）。
- `encode_external_request` 行为（保留既有）；`tlm-unit-kernel` 事务身份/账本；D3~D6 / P5/P6。

## Capabilities

- 边界校验唯一入口 = codec 的 `decode_external_request` / `decode_external_response`；端口只剩投递 + 所有权。
- 固定校验序可机判（空包 → 类型 → payload → 方向 → 身份 → payload_type；类型优先不被 payload 截胡；身份先于 payload_type）。
- `inboundMode()` 生产可达（ingress 自动分配 handle 且保留类型/长度字段）。

## Impact

- **代码**：`include/core/tlm_unit_packet_port.hh` · `include/core/tlm_unit_codec.hh` · `src/core/tlm_unit_packet_shell.cc` · `include/poc/poc_unit.hh` · 测试 4 件（packet_plane / kernel / poc_topology / isolated probe）。
- **契约**：`openspec/specs/tlm-unit-packet-plane/spec.md` 两 requirement MODIFIED（delta）；ADR-X.21 SU + ADR-X.18 SU。
- **风险**：端口不再即时拒绝非法包 ⇒ 校验推迟到接收方 decode 入口（inbound 队列可能短暂持非法包；所有权在入队时转移，decode 失败由 `PacketReleaseGuard` 释放）；`send` 校验失败消息从具体原因改为统一「send 失败」。
- **回滚**：单 change 可 revert。

## Acceptance

- [x] **AC-1（T4.1 端口只投递+所有权）**：`tlm_unit_packet_port.hh` 无 `validate_outbound_packet` / `get_txn_block` / `payload_type_registry` 校验逻辑；`send` 仅 clone/释放原包/投递/失败 `check_send_result` fail-loud；`recvReq/recvResp` 只入队；`send(nullptr)` 仍抛；`[tlm_unit][packet-plane]` 绿。
- [x] **AC-2（codec 单一入口 + 固定序）**：`decode_external_request` / `decode_external_response` 为唯一校验入口，顺序 = 空包 → 事务类型 → payload → 方向 → TxnBlock 身份 → payload_type 注册 → `validate_block`；未注册 `payload_type` 消息含「payload_type」与 type_id；credit/非事务包消息含「非事务类型包」且不被 payload 截胡；`handle==0` 先于 payload_type；ingress 自动分配且保留 type_id/len；独立 probe + kernel M4 用例绿。
- [x] **AC-3（T4.2 inboundMode 生产消费点）**：`TlmUnitPacketShell::tick()` 使用 `inboundMode()`（grep 无硬编码 `InboundMode::strict`）；Poc 消费点用 `inboundMode()`；新增生产壳 ingress 使用用例绿（缺 TxnBlock 自动分配并登记）。
- [x] **AC-4（契约与 ADR）**：`openspec validate cpptlm-tlm-unit-m4-boundary-single-entry --strict` valid；delta 含 `tlm-unit-packet-port` 与 `tlm-unit-packet-ownership` 的 MODIFIED；`ADR-X.21` SU（D2 边界校验落点 = codec）与 `ADR-X.18` SU（D2 顺序句）已落盘；`ADR-X.20` V-20 生产调用点已补。
- [x] **AC-5（零回归）**：`[tlm_unit]` / `[pcie]` / `[e2e]` 全绿；`ctest -R tlm_unit_payload_type_probe` 绿；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md`；归档 change 并回填 KPI。
