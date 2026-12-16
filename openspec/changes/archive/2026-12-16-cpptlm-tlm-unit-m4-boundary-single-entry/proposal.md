# cpptlm-tlm-unit-m4-boundary-single-entry

**ac_sharing**: full
**source_improvement**: cpptlm-tlm-unit-m4-boundary-single-entry
**siblings**: []

## Why

M4（边界校验单一入口 + ingress 恢复）仍未立项：M5 的 `payload_type` 校验落在端口（`detail::validate_outbound_packet`），端口同时承担投递/所有权 + 5 序校验；codec `decode_external_*` 是第二套校验且不消费 `payload_type`。`TlmUnit::inboundMode()` 无生产消费点（`TlmUnitPacketShell::tick` 硬编码 `strict`，ingress 不可达）；`check_send_result` 只有测试调用点（V-20 事实张力）。

决策源：`core-consolidation` 移出项 M4（`tasks.md:51-58` T4.1~T4.4，T4.3/T4.4 已在 2026-12-15 覆盖补全落地）；`ADR-X.21` D2；`ADR-X.18` D2；main spec `tlm-unit-packet-plane`。

## What Changes

**In Scope**：

- **T4.1 端口只投递 + 所有权**：`TlmUnitPacketPortInitiator/Target` 的 `send` 仅保留消费契约（nullptr 拒绝 / clone / 释放原包 / 投递 / 失败 `check_send_result`）；`recvReq`/`recvResp` 只入队（所有权在入队时转移）；删除 `validate_outbound_packet` 与端口内 payload/`get_txn_block`/方向校验。
- **T4.1 codec 单一入口**：`decode_external_request` / `decode_external_response` 统一校验，固定序 = 空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0；ingress 自动分配且保留 type_id/len）→ `payload_type` 已注册 → `validate_block`（响应再判未知 handle/迟到三态）。
- **T4.2 inboundMode 生产消费点**：`TlmUnitPacketShell::tick()` 用 `inboundMode()`；`PocTlmUnit` 入向解码用 `inboundMode()`；新增生产壳 ingress 用例。
- **测试迁移**：`test/isolated/tlm_unit_payload_type_probe.cc` 改测 codec 解码入口（5 序 + 未注册 + 正例 + 所有权）；`test/test_tlm_unit_packet_plane.cc` / `test/test_tlm_unit_poc_topology.cc` / `test/test_tlm_unit_kernel.cc` 同步新契约。
- **契约**：`openspec/specs/tlm-unit-packet-plane/spec.md` delta（MODIFIED `tlm-unit-packet-port` + `tlm-unit-packet-ownership`）；`ADR-X.21` SU（D2 校验落点 = codec）；`ADR-X.18` SU（D2 顺序句：类型优先 → payload → 方向 → 身份 → payload_type）；`ADR-X.20` V-20 生产调用点补记。

**Out of Scope**：

- 不改校验语义（`payload_type ∈ registry` / `handle != 0` / `validate_block` 规则不变）。
- 不改 `encode_external_request` 行为 / `tlm-unit-kernel` 身份与账本 / D3~D6 / P5~P6。
- 不对端口 `recv` 新增运行时校验（端口只投递）。

## Capabilities

- 边界校验**唯一入口** = codec `decode_external_request` / `decode_external_response`；端口薄子类只负责投递 + 所有权。
- 固定校验序可机判：空包 → 事务类型 → payload 存在性 → 方向 → 身份 → `payload_type` → `validate_block`（类型优先不被 payload 截胡；身份先于 payload_type；方向先于身份以防误推进水位）。
- `inboundMode()` 成为生产可覆写消费点：ingress 模式缺 TxnBlock 自动分配 handle 且保留 type_id/len。

## Impact

**受影响面**：`include/core/tlm_unit_packet_port.hh` · `include/core/tlm_unit_codec.hh` · `src/core/tlm_unit_packet_shell.cc` · `include/poc/poc_unit.hh` · `test/isolated/tlm_unit_payload_type_probe.cc` · `test/test_tlm_unit_packet_plane.cc` · `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_kernel.cc` · `openspec/specs/tlm-unit-packet-plane/spec.md`（delta）· `docs/adr/ADR-X.21-tlm-unit-packet-plane-contract.md`（SU）· `docs/adr/ADR-X.18-tlm-unit-forward-direction-contract.md`（SU）。

**风险**：端口不再即时拒绝非法包（校验推迟至接收方 decode 入口；inbound 队列可能短暂持有非法包，decode 失败由 `PacketReleaseGuard` 释放）；`send` 对未绑定端口的错误消息统一为「send 失败」（具体原因由接收方 decode 报告）。

**回滚**：单 change 可 revert。


## Acceptance

- [ ] **AC-1（T4.1 端口只投递+所有权）**：`tlm_unit_packet_port.hh` 无 `validate_outbound_packet` / `get_txn_block` / `payload_type_registry` 校验逻辑；`send` 仅 clone/释放原包/投递/失败 `check_send_result` fail-loud；`recvReq/recvResp` 只入队；`send(nullptr)` 仍抛；`[tlm_unit][packet-plane]` 绿。
- [ ] **AC-2（codec 单一入口 + 固定序）**：`decode_external_request` / `decode_external_response` 为唯一校验入口，顺序 = 空包 → 事务类型 → payload → 方向 → TxnBlock 身份 → payload_type 注册 → `validate_block`；未注册 `payload_type` 消息含「payload_type」与 type_id；credit/非事务包消息含「非事务类型包」且不被 payload 截胡；`handle==0` 先于 payload_type；ingress 自动分配且保留 type_id/len；独立 probe + kernel M4 用例绿。
- [ ] **AC-3（T4.2 inboundMode 生产消费点）**：`TlmUnitPacketShell::tick()` 使用 `inboundMode()`（grep 无硬编码 `InboundMode::strict`）；Poc 消费点用 `inboundMode()`；新增生产壳 ingress 使用用例绿（缺 TxnBlock 自动分配并登记）。
- [ ] **AC-4（契约与 ADR）**：`openspec validate cpptlm-tlm-unit-m4-boundary-single-entry --strict` valid；delta 含 `tlm-unit-packet-port` 与 `tlm-unit-packet-ownership` 的 MODIFIED；`ADR-X.21` SU（D2 边界校验落点 = codec）与 `ADR-X.18` SU（D2 顺序句）已落盘；`ADR-X.20` V-20 生产调用点已补。
- [ ] **AC-5（零回归）**：`[tlm_unit]` / `[pcie]` / `[e2e]` 全绿；`ctest -R tlm_unit_payload_type_probe` 绿；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md`；归档 change 并回填 KPI。
