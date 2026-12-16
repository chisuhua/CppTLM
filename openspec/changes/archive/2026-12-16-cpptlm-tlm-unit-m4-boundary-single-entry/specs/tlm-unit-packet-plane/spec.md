## MODIFIED Requirements

### Requirement: tlm-unit-packet-port

外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。端口层 SHALL **只负责投递 + 所有权**（`send` clone 副本、恒消费原包、投递失败 `check_send_result` fail-loud；`recvReq` / `recvResp` 入队即转移所有权），⛔ SHALL NOT 在端口层做 payload / `TxnBlock` / 方向 / `payload_type` 校验。边界校验 SHALL 有**唯一入口** = codec 的 `decode_external_request` / `decode_external_response`，固定顺序 SHALL 为 **空包 → 事务类型 → payload 存在性 → 方向（`require_direction`）→ `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册 → `validate_block`**（`nullptr` 检查为第 1 序；类型先于 payload 防止 credit 包被「缺失 payload」截胡；方向先于身份防止方向错的包推进水位）。`payload_type` 校验 SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`（消息含「payload_type」与 `type_id` 数值，⛔ 不得抛「缺失 payload」或「缺失 TxnBlock」类消息）；`TxnBlock` 身份缺失 SHALL 先于 `payload_type` 报出。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。

#### Scenario: PPR-02 —— 端口族与边界校验

- **WHEN** 编译期检查 `TlmUnitPacketPort`
- **THEN** `static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>)` 与 target 侧对称断言 SHALL 成立
- **AND** ⛔ SHALL NOT 存在第三端口族
- **AND** 端口 `send` / `recv` SHALL NOT 调用 payload / `TxnBlock` / 方向 / `payload_type` 校验（校验在 codec 解码入口）

#### Scenario: PPR-03 —— 纯数字标签即硬错误

- **WHEN** 一条 `connections[]` 引用 `unit.0`（`unit` 为 `TlmUnit`）
- **THEN** 装配 SHALL fail-loud 为硬错误（`connection_failed=true` + stderr + `instantiateAll` 返回 false）
- **AND** SHALL NOT 被解释为 Step 7b 的 ChStream 端口索引

#### Scenario: PPR-19 —— payload_type 未注册即拒绝

- **WHEN** `decode_external_request` / `decode_external_response` 收到 `type_id` 未在 `payload_type_registry` 注册的包
- **THEN** SHALL 抛 `TlmUnitBoundaryError` 且消息含「payload_type」与该 `type_id` 数值；SHALL NOT 抛「缺失 payload」或「缺失 TxnBlock」类消息
- **AND** 校验顺序 SHALL 满足：空包 → 事务类型 → payload 存在性 → 方向 → `TxnBlock` 身份 → `payload_type`

### Requirement: tlm-unit-packet-ownership

跨 `TlmUnit` 边界的所有权 SHALL 按入向 / 出向分离：入向原包由接收方拥有并在处理完成后释放（**所有权在入队成功时转移** —— 端口层只投递不校验，因此 `recvReq` / `recvResp` 入队成功即由接收方接管）；出向 SHALL 一律以 `clone_for_split()` 副本发出，成功则所有权转移给对端、失败则由**发送方释放**；发送方 `send` 返回后 SHALL NOT 再访问原 `Packet*` 及其 payload 别名。`send` 返回 false SHALL 抛 `TlmUnitBoundaryError`（fail-loud，不重试、不静默丢弃）。
**入向 `recvReq` 与 `recvResp` SHALL 同规则**：入向包入队后由接收方在消费（codec 解码 / `PacketReleaseGuard`）时释放；边界校验失败（方向 / 身份 / `payload_type` 等）发生在接收方 codec 解码入口，已入队原包 SHALL 由接收方释放（⛔ 端口不得在入队前校验/拒收）。

#### Scenario: PPR-09 —— 无泄漏与无 UAF

- **WHEN** 跑含 `TlmUnit` 边界的收发用例（Debug + ASan）
- **THEN** `PacketPool::current_usage()` SHALL 归零、ASan SHALL 无 UAF / 泄漏报告
- **AND** `TxnBlock` 8 字段经边界往返 SHALL 逐字段相等

#### Scenario: PPR-10 —— 发送失败 fail-loud 且不泄漏

- **WHEN** `send` 返回 false
- **THEN** SHALL 抛 `TlmUnitBoundaryError`
- **AND** 未送达副本 SHALL 由发送方释放（池计数不增长）
