# Tasks: cpptlm-tlm-unit-m4-boundary-single-entry

- [x] **T1（AC-1 端口只投递+所有权）**：删除 `tlm_unit_packet_port.hh` 的 `detail::validate_outbound_packet` 与端口 `send/recv` 校验；`send` 保留 nullptr 拒绝 / clone / 消费原包 / `check_send_result` fail-loud；`recvReq/recvResp` 只入队。
- [x] **T2（AC-2 codec 单一入口）**：`decode_external_request` / `decode_external_response` 固定序（空包 → 事务类型 → payload → 方向 → 身份 → payload_type → `validate_block`）；ingress 自动分配 handle 保留 type_id/len；未注册 payload_type 消息；`handle==0` 先于 payload_type。
- [x] **T3（AC-3 inboundMode 生产消费点）**：`TlmUnitPacketShell::tick()` / `PocTlmUnit` 入向解码改用 `inboundMode()`；新增生产壳 ingress 用例；ingress 字段保留断言。
- [x] **T4（AC-2/AC-5 测试迁移）**：重写 `test/isolated/tlm_unit_payload_type_probe.cc` 为 codec 校验矩阵；迁移 `test_tlm_unit_packet_plane.cc` / `test_tlm_unit_poc_topology.cc` / `test_tlm_unit_kernel.cc` 到新契约；补齐负控/正控。
- [x] **T5（AC-4 契约/ADR）**：`openspec/specs/tlm-unit-packet-plane/spec.md` delta（MODIFIED `tlm-unit-packet-port` + `tlm-unit-packet-ownership`）；`ADR-X.21` SU（D2 校验落点=codec）；`ADR-X.18` SU（D2 顺序句：类型优先 → payload → 方向 → 身份 → payload_type）；`ADR-X.20` V-20 生产调用点补记；`openspec validate --strict` valid。
- [x] **T6（AC-5 验证+归档）**：构建通过；`[tlm_unit]` / `[pcie]` / `[e2e]` / `tlm_unit_payload_type_probe` 全绿；`docs_sync_check.sh --strict` + `agents_md_lint.py --all --strict` 通过；验收报告 `.rddf/reviews/cpptlm-tlm-unit-m4-boundary-single-entry-verify.md`；归档 change + KPI/improvement 回填。
