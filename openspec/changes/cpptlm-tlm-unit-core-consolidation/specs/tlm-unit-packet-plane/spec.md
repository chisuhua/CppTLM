## MODIFIED Requirements

### Requirement: tlm-unit-packet-port

外部 Packet 端口 SHALL 由 `TlmUnitPacketPort`（initiator / target 两个方向）承载，且 SHALL 是 `MasterPort` / `SlavePort` 的薄子类；SHALL NOT 继承 `ChStreamModuleBase`、SHALL NOT 走 `StreamAdapter`。**边界（端口 + `tlm_unit_codec.hh` 入口作为一个整体）SHALL 校验 `TxnBlock` 与 `payload_type`，越界 SHALL 抛 `TlmUnitBoundaryError`。** 校验可集中于 codec 单一入口（端口只做投递与所有权，⛔ 不重复实现 `get_txn_block`/`validate_block`），但**边界 SHALL NOT 因 locus 迁移而放弃校验义务**；校验顺序 SHALL 为 **类型类别（四值分派）→ payload 存在性 → 方向 → 身份**。`TlmUnit` 端点标签 SHALL 非空且 SHALL NOT 为纯数字（与 Step 7b 数字索引语法消歧）。

#### Scenario: PPR-02 —— 端口族与边界校验

- **WHEN** 编译期检查 `TlmUnitPacketPort`
- **THEN** `static_assert(std::is_base_of<MasterPort, TlmUnitPacketPortInitiator>)` 与 target 侧对称断言 SHALL 成立
- **AND** ⛔ SHALL NOT 存在第三端口族

#### Scenario: PPR-03 —— 纯数字标签即硬错误

- **WHEN** 一条 `connections[]` 引用 `unit.0`（`unit` 为 `TlmUnit`）
- **THEN** 装配 SHALL fail-loud 为硬错误（`connection_failed=true` + stderr + `instantiateAll` 返回 false）
- **AND** SHALL NOT 被解释为 Step 7b 的 ChStream 端口索引

#### Scenario: PPR-06 —— 边界校验义务不因 locus 迁移而放弃（新增，修 BLOCKER-1）

- **WHEN** 一个缺 `TxnBlock`（`handle == 0`）的 `PKT_REQ` 到达 `TlmUnit` 边界（无论由端口层或 codec 入口检出）
- **THEN** 边界 SHALL 抛 `TlmUnitBoundaryError`
- **AND** 端口实现 SHALL NOT 重复实现 `get_txn_block`/`validate_block`（校验可由 codec 单入口履行）——但边界整体校验义务不因 locus 迁移而放弃
- **AND** 不带 payload 的 `PKT_CREDIT_RETURN`/`PKT_STREAM_DATA` ⇒ 报「非事务类型包」而非「缺失 payload」（类型优先，与 `tlm-unit-port-consolidation` 的 POR-04 一致）
