# Design: cpptlm-tlm-unit-m4-boundary-single-entry

## 1. 决策来源

- `core-consolidation` tasks.md:51-58（M4 移出项）：T4.1 端口去 payload/`get_txn_block`/方向校验，仅投递+所有权；T4.2 入向解码统一 `decode_external_*` + `inboundMode()` 生产消费点；T4.3 codec 类型优先（已在 2026-12-15 覆盖补全落地）；T4.4 ingress 正反例（已落地）。
- `ADR-X.21` D2 / D5 / D6 / D7；`ADR-X.18` D2；`ADR-X.20` V-20；main spec `tlm-unit-packet-plane`。

## 2. 端口层（T4.1）

| 方法 | 改后语义 |
|---|---|
| `Initiator::send(pkt)` | `nullptr` ⇒ `TlmUnitBoundaryError("send(nullptr)")`；`clone_for_split()` 副本；`release(pkt)`（恒消费原包）；`MasterPort::send(copy)`；失败 ⇒ `release(copy)` + `tlm_unit::check_send_result(false, unit_name)` fail-loud；成功返回 true。不做任何 payload/TxnBlock/方向/payload_type 校验。 |
| `Target::send(pkt)` | 同上（`SimplePort::send(copy)`）。 |
| `Initiator::recvResp(pkt)` | 只入队 `inbound_`；`nullptr` ⇒ 返回 false（不入队）；返回 true 即所有权转移。 |
| `Target::recvReq(pkt)` | 只入队 `inbound_`；`nullptr` ⇒ 返回 false；返回 true 即所有权转移。 |

`detail::validate_outbound_packet` 从 `tlm_unit_packet_port.hh` **删除**（唯一入口迁到 codec）。

## 3. codec 单一入口（T4.1 / T4.2）

### 3.1 固定校验序

`decode_external_request` / `decode_external_response`：

1. 空包（`!pkt`）
2. 事务类型（`is_transaction_type`）→「非事务类型包（type=…）」（T4.3：先于 payload，credit 包无 payload 不被「缺失 payload」截胡）
3. payload 存在性（`!pkt->payload`）
4. 方向（`require_direction`：请求要求 `PKT_REQ` / 响应要求 `PKT_RESP`）—— **先于身份**（方向错的包不得推进水位，ADR-X.18 D2）
5. `TxnBlock` 身份：`handle == 0` ⇒ strict 抛「strict 模式<请求/响应>缺失 TxnBlock（handle == 0）」；ingress（仅请求）自动 `allocate_handle()`（**保留既有 `type_id`/`len`/`sibling_index`/`flags`**，`sibling_total == 0` 时置 1）并写回 extension
6. `payload_type`：`!registry.contains_id(block.type_id)` ⇒ `TlmUnitBoundaryError("payload_type 未注册（type_id=N）")`
7. `validate_block(block, unit_name)`（响应另有三态：未知 handle ⇒ 孤儿 fail-loud；合法迟到不抛）

### 3.2 ingress 字段保留修正

原 ingress 路径 `block = TxnBlock{}` 清空后仅设 handle/sibling_total ⇒ 丢失调用方提供的 `type_id`/`len`。M4 改为仅补 `handle`（+ 必要 `sibling_total=1`），保留其他字段，使 `payload_type` 校验对 ingress 有意义。

## 4. `inboundMode()` 生产消费点（T4.2）

- `TlmUnitPacketShell::tick()`：`decode_external_request(pkt, inboundMode(), unitName(), TransactionTracker::instance())`（原硬编码 `InboundMode::strict`）。
- `PocTlmUnit::on_external_request_packet`：同样用 `inboundMode()`。
- `TlmUnit::inboundMode()` 已是 `virtual`（默认 strict）；子类可覆写为 ingress。新增测试 `IngressShell` 覆写 `inboundMode()==ingress`，提交缺 TxnBlock 请求 ⇒ 自动分配 handle、不抛、登记账本。

## 5. 错误消息兼容

- 旧端口错误消息（「缺失 TxnBlock」「非事务类型包」「payload_type 未注册」）在新入口保持同措辞（前缀可能带「strict 模式」）；测试期望按新契约迁移。
- `send(nullptr)` 消息保持 `send(nullptr)`；未绑定投递失败保持「send 失败（事务不得在链路上静默消失）」。

## 6. 测试迁移与判别力

| 载体 | 变更 |
|---|---|
| `test/isolated/tlm_unit_payload_type_probe.cc` | 改为对 `decode_external_request`/`decode_external_response` 做校验矩阵（空注册表 / 未注册 / credit 类型优先 / 缺 TxnBlock / handle==0 先于 payload_type / 正例已注册 / 所有权 `PacketReleaseGuard` 释放）；不再依赖端口 `send/recv` 校验。 |
| `test/test_tlm_unit_packet_plane.cc` | PPR-02/03 改为验证端口只投递+所有权（missing TxnBlock 的包可投递；校验在 decode）；保留 `send(nullptr)` 抛、未绑定 send 失败；新增 codec decode 拒绝用例。 |
| `test/test_tlm_unit_poc_topology.cc` | 缺身份/未知 handle 判据从「recvReq 当场抛」迁到「入队 + tick/drain 点抛」（所有权由 `PacketReleaseGuard` 释放）。 |
| `test/test_tlm_unit_kernel.cc` | M4-T4.3/T4.4 保留；新增 ingress 生产壳用例 + ingress 字段保留断言；`payload_type` 注册前置。 |

## 7. 范围边界

- 不改变 `validate_block` / registry 规则；不改变 `encode_external_*` 的 D3/D3b 行为；不改事务身份/账本/EventQueue。
- 端口 `recvReq`/`recvResp` 不做运行时校验（非法包在接收方 decode 入口 fail-loud，由 `PacketReleaseGuard` 释放）。
