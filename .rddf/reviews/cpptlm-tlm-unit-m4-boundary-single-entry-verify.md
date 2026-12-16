# verify · cpptlm-tlm-unit-m4-boundary-single-entry

> **change**: `cpptlm-tlm-unit-m4-boundary-single-entry`
> **判据来源**: `proposal.md` `## Acceptance`（AC-1 ~ AC-5）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `428849bda272aca8e88ffc8a0f992ca36dfdfd73`（lightweight 实施直接落 main；验证前补建 `openspec/cpptlm-tlm-unit-m4-boundary-single-entry` 锚点分支指向该 commit，base = `c65e590884d072861e76d8dd4764d460bc7679c1`）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-m4-boundary-single-entry.json`（schema v2，`verification_state=passed`，`failed_acs=[]`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 1. 判定汇总

**5 / 5 AC pass，0 fail**。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | 端口只投递 + 所有权 | pass | `validate_outbound_packet` 全仓 0 命中；端口无 payload/get_txn_block/payload_type 校验；`send` 仅 clone/消费/fail-loud；`[tlm_unit][packet-plane]` 27/87 绿 |
| AC-2 | codec 单一入口 + 固定序 | pass | `decode_external_*` 固定序（类型→payload→方向→身份→payload_type→validate_block）；ingress 保留 type_id/len；isolated probe PASS；M4-T4.3 15 assertions 绿 |
| AC-3 | inboundMode 生产消费点 | pass | `src/core/tlm_unit_packet_shell.cc:124` 与 `include/poc/poc_unit.hh:452` 使用 `inboundMode()`；grep 无 `InboundMode::strict`；M4-AC3 13 assertions 绿 |
| AC-4 | 契约与 ADR | pass | `openspec validate --strict` valid；delta 含 2 个 MODIFIED requirement；`ADR-X.21` / `ADR-X.18` / `ADR-X.20` 2026-12-16 SU 已落盘 |
| AC-5 | 零回归 | pass | `[tlm_unit]` 170/1481、`[pcie]` 453/36777、`[e2e]` 159/7548 绿；probe PASS；ctest 9 项 Green；docs/agents 闸 rc=0 |

## 2. 逐条取证（实测命令）

- **AC-1**：`grep -rn "validate_outbound_packet" include src test` → 无命中；`include/core/tlm_unit_packet_port.hh` 不再 include `payload_type_registry.hh`；`send` 仅 `if (!pkt) throw` → clone → release 原包 → `MasterPort/SimplePort::send(copy)` → 失败 release 副本 + `tlm_unit::check_send_result`；`recvReq/recvResp` 仅 `inbound_.push(pkt)`（`nullptr` 返回 false）；`./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact` → `All tests passed (87 assertions in 27 test cases)`。
- **AC-2**：`include/core/tlm_unit_codec.hh:103-176` 顺序 = `!pkt` → `is_transaction_type` → `!payload` → `require_direction` → handle/ingress 分配（`if (block.sibling_total == 0) block.sibling_total = 1; block.handle = allocate`，保留其余字段）→ `require_registered_payload_type` → `validate_block`；`./build/bin/cpptlm_tlm_unit_payload_type_probe` → `All payload_type/codec probe checks passed`（空注册表拒绝 / 未注册消息含 id / 类型优先 / handle==0 先于 payload_type / 方向先于身份 / ingress 字段保留 / 正例）；`./build/bin/cpptlm_tests "M4-T4.3/T4.4*" -r compact` → `All tests passed (15 assertions in 1 test case)`。
- **AC-3**：`grep -rn "InboundMode::strict" src/core/tlm_unit_packet_shell.cc include/poc/poc_unit.hh` → 无命中；`:124` / `:452` 调用 `inboundMode()`；`./build/bin/cpptlm_tests "M4-AC3*" -r compact` → `All tests passed (13 assertions in 1 test case)`（生产壳 `IngressShell` 覆写 `inboundMode()`、提交缺 handle 请求 → 自动分配、保留 type_id/len、登记账本、外部响应返回）。
- **AC-4**：`openspec validate cpptlm-tlm-unit-m4-boundary-single-entry --strict` → valid；delta `specs/tlm-unit-packet-plane/spec.md` 含 `tlm-unit-packet-port` + `tlm-unit-packet-ownership` 两个 `### Requirement:`（MODIFIED，场景名与现行 spec 一一保留）；`docs/adr/ADR-X.21-...md` 2026-12-16 SU（D2 校验落点 = codec）；`docs/adr/ADR-X.18-...md` 2026-12-16 SU（D2 顺序句）；`docs/adr/ADR-X.20-...md` 2026-12-16 SU（V-20 生产调用点 = `check_send_result`）。
- **AC-5**：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (1481 assertions in 170 test cases)`；`[pcie]` 453/36777；`[e2e]` 159/7548；`ctest -R "tlm_unit_payload_type_probe|tlm_unit_kernel|tlm_unit_packet_plane|module_group|step7b|virtual_channel|stats_accuracy|vram_controller_tlm"` → 9/9 Passed；`bash scripts/test/docs_sync_check.sh --strict` rc=0；`python3 scripts/test/agents_md_lint.py --all --strict` rc=0。

## 3. 失败项与路由

无（`failed_acs = []`），未触发回环（1/3 轮）。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 改动面 grep 0 命中 |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无 |
| 被 skip 的测试 | 无 |
| 未替换的 mock | 无 |
| 临时 fallback 分支 | 无 |

## 5. 备注

- 语义变化（已登记于 design §2/§5）：端口不再即时拒绝非法包（校验落点为接收方 codec 解码入口，所有权入队即转移；decode 失败由 `PacketReleaseGuard` 释放）；未绑定端口 `send` 统一报「send 失败」（不再先报缺 TxnBlock）。
- `M4-T4.3` 类型优先与 `T4.4` ingress 正反例沿用既有用例并随 codec 单一入口验证。
