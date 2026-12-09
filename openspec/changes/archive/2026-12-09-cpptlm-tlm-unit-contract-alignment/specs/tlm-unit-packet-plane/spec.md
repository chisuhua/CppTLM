## MODIFIED Requirements

### Requirement: tlm-unit-packet-port

外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。边界 `send` / `recv` SHALL 校验 `TxnBlock` 与 `payload_type`，越界 SHALL 抛 `TlmUnitBoundaryError`；`payload_type` 校验 SHALL 判定 `TxnBlock.type_id` ∈ `payload_type_registry` 的已注册集合（⛔ 不引入「未注册哨兵值」，合法区间为 0..255 全域），未注册 SHALL 抛 `TlmUnitBoundaryError`；边界校验 SHALL 按 **空包 → 事务类型 → payload 存在性 → `TxnBlock` 身份（handle != 0）→ `payload_type` 已注册** 的固定顺序执行（**本 Requirement 是该枚举的唯一真源**；`nullptr` 检查为**第 1 序**、第 4 序即 **`TxnBlock` 身份**；⛔ **本序不含方向序** —— 端口层只判**事务类型**（`is_transaction_type`），方向判定在 codec 层 `require_direction`（drain 阶段）⇒ 序标注**不得**把「方向」写进端口层）。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。

#### Scenario: PPR-02 —— 端口族与边界校验
- **WHEN** 编译期检查 `TlmUnitPacketPort`
- **THEN** `static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>)` 与 target 侧对称断言 SHALL 成立
- **AND** ⛔ SHALL NOT 存在第三端口族

#### Scenario: PPR-03 —— 纯数字标签即硬错误
- **WHEN** 一条 `connections[]` 引用 `unit.0`（`unit` 为 `TlmUnit`）
- **THEN** 装配 SHALL fail-loud 为硬错误（`connection_failed=true` + stderr + `instantiateAll` 返回 false）
- **AND** SHALL NOT 被解释为 Step 7b 的 ChStream 端口索引

#### Scenario: PPR-19 —— payload_type 未注册即拒绝

- **WHEN** 边界 `send` / `recv` 收到 `type_id` 未在 `payload_type_registry` 注册的包
- **THEN** SHALL 抛 `TlmUnitBoundaryError` 且消息含「payload_type」与该 `type_id` 数值；SHALL NOT 抛「缺失 payload」或「缺失 TxnBlock」类消息

### Requirement: tlm-unit-packet-ownership

跨 `TlmUnit` 边界的所有权 SHALL 按入向 / 出向分离：入向原包由接收方拥有并在处理完成后释放（**所有权仅在入队成功后转移**——校验阶段抛 ⇒ 未被接管 ⇒ **直接调用该端口方法的调用方仍持有**）；出向 SHALL 一律以 `clone_for_split()` 副本发出，成功则所有权转移给对端、失败则由**发送方释放**；发送方 `send` 返回后 SHALL NOT 再访问原 `Packet*` 及其 payload 别名。`send` 返回 false SHALL 抛 `TlmUnitBoundaryError`（fail-loud，不重试、不静默丢弃）。
**入向的 `recvReq` 与 `recvResp` SHALL 同规则**：任一入向方法的**校验阶段**抛 ⇒ 该包未入队、未被端口接管 ⇒ **调用方仍持有并负责释放** ⇒ 端口 SHALL NOT 释放它（与 `tlm-unit-port-ownership-single-source` 的 POR-01 一致；⛔ 本 Requirement 不再无条件声称「入向原包由接收方拥有」）。

#### Scenario: PPR-09 —— 无泄漏与无 UAF

- **WHEN** 跑含 `TlmUnit` 边界的收发用例（Debug + ASan）
- **THEN** `PacketPool::current_usage()` SHALL 归零、ASan SHALL 无 UAF / 泄漏报告
- **AND** `TxnBlock` 8 字段经边界往返 SHALL 逐字段相等

#### Scenario: PPR-10 —— 发送失败 fail-loud 且不泄漏

- **WHEN** `send` 返回 false
- **THEN** SHALL 抛 `TlmUnitBoundaryError`
- **AND** 未送达副本 SHALL 由发送方释放（池计数不增长）
