## MODIFIED Requirements

### Requirement: tlm-unit-transaction-identity

事务身份 SHALL 只有**一套**：唯一真源 = 进程级全局 `TransactionTracker`；唯一线上投影 = POD `TxnBlock`（8 字段：`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）。跨边界 SHALL 只经**唯一转换对** `to_block()` / `from_block()`。**「唯一」的约束对象 SHALL 限于交易事务身份/元数据载体**；业务专属内容字段 SHALL 允许由业务族专属 `tlm_extension<T>` 承载（须不含 `TxnBlock` 8 字段）；三处 grep 禁令（`TxnIdExt`/`ProtoMetaExt`/`TxnRole`）SHALL 保留

#### Scenario: TUK-01 —— `TxnBlock` SHALL 是 POD，且 SHALL 是唯一 extension 载荷
- **WHEN** 对 `TxnBlock` 做编译期检查
- **THEN** `std::is_trivially_copyable_v<TxnBlock>` SHALL 为真，`std::is_standard_layout_v<TxnBlock>` SHALL 为真
- **AND** `TxnBlock{}` SHALL 全 0（`sibling_total == 0` 为哨兵/非法；真实事务由 ingress/父显式置 `sibling_total >= 1`，与 ADR-X.20 V-21 一致）
- **AND** 仓内 SHALL **不存在** `TxnIdExt` / `ProtoMetaExt` / `TxnRole`（`grep` 无命中）
- **AND** 仓内事务身份 extension SHALL **只有一个**（`TxnBlockExt`）

#### Scenario: TUK-02 —— 旧身份载体 SHALL 退役
- **WHEN** 扫描 `include/ext/transaction_context_ext.hh`
- **THEN** `transaction_id` / `parent_id` / `fragment_id` / `fragment_total` SHALL **不存在**（注释除外）
- **AND** `include/core/sim_object.hh` 的 `TransactionInfo` 身份字段 SHALL **不存在**
- **AND** `Packet` 的 `get_transaction_id()` / `get_group_key()` SHALL **不回退** `stream_id`（`return stream_id` 无命中）
- **AND** `Packet::set_transaction_id()` SHALL **不自动创建** `TransactionContextExt`

#### Scenario: TUK-01a —— 业务专属 extension SHALL 不受「唯一」约束

- **WHEN** 仓内存在业务族专属 `tlm_extension<T>`（如 `MemMappedReqExt`/`MemMappedRespExt`）
- **THEN** 该 extension SHALL 允许存在且 SHALL NOT 含 `TxnBlock` 8 字段；仓内 `TxnIdExt`/`ProtoMetaExt`/`TxnRole` grep 仍 SHALL 无命中

### Requirement: tlm-unit-payload-metadata

载荷元数据（`type_id` / `len` / `flags`）SHALL 并入 `TxnBlock`，**不再有第二个承载交易事务的 extension**；**业务专属内容 extension SHALL 不受此限**；`type_id` SHALL 由**单一定义单元**的显式注册表分配

#### Scenario: TUK-09 —— 容量边界与注册表判别力
- **WHEN** 越界值到达边界或注册表溢出
- **THEN** `type_id > 255` / `len > 65535` / `flags != 0`（Phase 1）SHALL fail-loud
- **AND** 第 **257** 个 `register_type` SHALL 抛异常（合法 id `0..255`）
- **AND** 同名注册两次 SHALL 返回同一 id，异名 SHALL 返回不同 id（排除「恒返回 0」）
- **AND** 全局注册在 `main` 之前完成后 SHALL **可见**（Meyers singleton，无 SIOF）

#### Scenario: TUK-09a —— 业务专属内容 extension SHALL 不受此限

- **WHEN** 仓内存在业务族专属 `tlm_extension<T>`（承载业务协议字段）
- **THEN** 该 extension SHALL 允许存在；「不再有第二个 extension」的禁令 SHALL 限于承载交易事务（身份/元数据）的 extension

