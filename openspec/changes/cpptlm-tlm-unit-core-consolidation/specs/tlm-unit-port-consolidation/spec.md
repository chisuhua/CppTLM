## ADDED Requirements

### Requirement: tlm-unit-port-ownership-single-source

跨 `TlmUnit` 外部 Packet 端口的所有权 SHALL 只有**一条**契约，由 `include/core/` 的端口实现承载：
入向原包由接收方用统一 RAII 守卫释放；出向 `send()` 一经调用即**消费原包**（成功 / 校验失败 / 发送失败三路径一致），
仅「未投递」（端口未绑定）由发送方释放。⛔ SHALL NOT 存在第二套 Packet 端口实现（含 `include/poc/`）；
⛔ 调用方 SHALL NOT 在 `catch` 中释放已进入 `send` 的包。

#### Scenario: POR-01 —— 异常展开不二次释放

- **WHEN** 接收方在同步 `recv` 内抛异常（业务对拍失败 / 通道违例）
- **THEN** 该入向包 SHALL 只被释放一次（由接收方守卫），发送方 SHALL NOT 再释放
- **AND** 进程退出时 `~PacketPool` SHALL NOT 报告 `double free`（池 freelist 无重复指针）

#### Scenario: POR-02 —— 只有 core 端口实现

- **WHEN** 扫描 `include/poc/` 与 `include/core/`
- **THEN** `grep -rn "class PacketInPort\|class PacketOutPort" include/poc/` SHALL 为 0
- **AND** PoC 单元的外部 Packet 端口 SHALL 是 `TlmUnitPacketPortInitiator/Target` 的实例

### Requirement: tlm-unit-boundary-single-source

`TlmUnit` 边界的**校验**（payload 存在性 / 方向 / `TxnBlock` 合法性 / 账本 / `payload_type`）SHALL 只有**一个入口**：
`tlm_unit_codec.hh` 的 `decode_external_*` 与 `encode_external_*`。端口实现 SHALL 只负责投递与所有权；
⛔ SHALL NOT 在端口内重复实现 `get_txn_block` / `validate_block` / 方向判定。入站模式 SHALL 由单元
`inboundMode()` 决定（strict / ingress），⛔ SHALL NOT 在端口层无条件按 strict 处理。

#### Scenario: POR-03 —— ingress 模式可达

- **WHEN** 单元 `inboundMode()` 返回 `ingress`，请求包 `handle == 0`
- **THEN** 边界 SHALL 自动分配 handle 并登记，事务 SHALL 成功（不抛）
- **AND** 同一输入在 `strict` 模式下 SHALL 抛 `TlmUnitBoundaryError`

#### Scenario: POR-04 —— 非事务类型包措辞正确

- **WHEN** `PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 到达边界
- **THEN** SHALL 报「非事务类型包（type=<名>）」
- **AND** ⛔ SHALL NOT 落入「缺失 payload」类误导措辞

### Requirement: tlm-unit-payload-type-registration

边界 SHALL 校验 `TxnBlock.type_id` **已在** `payload_type_registry` 注册；未注册 SHALL 为
`TlmUnitBoundaryError`（消息含单元名与 `type_id`）。注册表 SHALL 是载荷类型的唯一真源
（⛔ 不以「255 以内」代替注册校验）。

#### Scenario: POR-05 —— 未注册 type_id 被拒

- **WHEN** 入向/出向包携带未注册的 `type_id`
- **THEN** 边界 SHALL 抛 `TlmUnitBoundaryError`
- **AND** 同一 check 对已注册 `type_id` SHALL 通过（正向配套）

#### Scenario: POR-06 —— PoC 注册项仍可用

- **WHEN** PoC 使用其已注册的 `poc.tlm_unit.payload`
- **THEN** 22 个 `[tlm_unit][poc]` 用例 SHALL 全绿且进程退出码为 0
