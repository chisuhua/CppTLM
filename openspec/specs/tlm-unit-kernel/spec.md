# tlm-unit-kernel Specification

## Purpose
定义 **TlmUnit 事务层内核（Phase 1）** 的可执行契约：**唯一事务身份真源（全局 `TransactionTracker`）+ 唯一线上投影（POD `TxnBlock`）**、`TlmUnit` 边界的 fail-loud 语义（缺身份 / 回声不匹配 / 未知 handle）、账本三态水位、`Cache*Bundle` 身份字段映射与 Fragment 层级归属。

**上游决策**：`docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Accepted，2026-12-02 修订版；D1~D9）。
**实施形态**：`openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/design.md`。

> **边界**：不改 `EventQueue` 排序语义（Phase 4）· 不改 `ADR-DGPU-08` §2.4 的 4 个冻结头 · 不实现聚合 / `TxnBoundary` / 时间层 tiebreak · 不动 RTL 拍字段名。
> **豁免**：`PcieTlpBundle.trans_id`（32-bit，PCIe tag 语义独立）与 CEP 本地事务命名空间（`kEvictTxnBase` 等）**显式豁免**，不与全局 `handle` 合并。

---

## Requirements

### Requirement: tlm-unit-transaction-identity

事务身份 SHALL 只有**一套**：唯一真源 = 进程级全局 `TransactionTracker`；唯一线上投影 = POD `TxnBlock`（8 字段：`handle`/`parent`/`sibling_index`/`sibling_total`/`completion`/`type_id`/`len`/`flags`）。跨边界 SHALL 只经**唯一转换对** `to_block()` / `from_block()`。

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

### Requirement: tlm-unit-handle-space

全局 `handle` SHALL 由全局单调计数器分配：**从 1 起**，`0` = invalid，上界 `< 2^62`（避开 CEP 预留段 `kEvictTxnBase = 1ULL << 62`）；触顶 SHALL fail-loud，**不得回绕**。`handle` SHALL 在事务全生命周期**逐位不变**。

#### Scenario: TUK-03 —— `handle` 单调、不复用、单写者

- **WHEN** 连续分配两个 `handle`
- **THEN** 第二个 SHALL **大于** 第一个，且两者均 `!= 0`
- **AND** `reset_for_testing` SHALL 在账本非空时 **fail-loud**（拒绝重置 ⇒ 旧 handle 不被复用）
- **AND** 把计数器置到 `(1ULL << 62) - 1` 后再分配 SHALL **抛异常**（不复用、不回绕）
- **AND** 非定义 DSO 的分配入口 SHALL **fail-loud**（单写者）

### Requirement: tlm-unit-boundary-fail-loud

`TlmUnit` 边界 SHALL 在**首个响应解码**即 fail-loud，异常类型 `TlmUnitBoundaryError`，消息模板 SHALL 为 `"[TlmUnit:<name>] <what>"`，`<name>` 取**装配路径**（同名单元不失效）。入向边界 SHALL **双向校验方向**（请求解码 SHALL 校验 `isRequest()`、响应解码 SHALL 校验 `isResponse()`），非事务类型包 SHALL 以「**非事务类型包**」措辞 fail-loud（⛔ 不得落进「缺失 payload」类误导措辞），出向响应 SHALL 打标 `PKT_RESP` 且 SHALL **保留 `Packet::cmd`**；壳内 outstanding SHALL 按**配对通道**分槽（两个独立槽 + 每槽带状态机；同一配对通道上同时至多 1 笔在途）。

#### Scenario: TUK-04 —— 缺身份 / 零 handle ⇒ fail-loud，合法身份 ⇒ 不抛

- **WHEN** `strict` 模式下响应 Packet **未携带** `TxnBlock`（或 `handle == 0`）
- **THEN** codec SHALL 抛 `TlmUnitBoundaryError`，消息 SHALL 含本单元名
- **AND** 壳内 ChStream 跳的 Bundle `txn_handle == 0`（而请求 `handle != 0`）SHALL 抛同类异常
- **AND** 同一 codec 处理**合法**响应 SHALL **不抛**（正向配套，防止「一律抛」通过判据）

#### Scenario: TUK-05 —— 回声不匹配 ⇒ fail-loud；叶子漏写由壳覆写兜底

- **WHEN** 壳收到叶子响应，其 `handle` **非 0 且不等于** outstanding 请求的 `handle`（或 `sibling_index` 不一致）
- **THEN** codec SHALL 抛 `TlmUnitBoundaryError`
- **AND** 叶子**漏写**（全 0）时，壳 SHALL 用 outstanding 的 `TxnBlock` **覆写**响应身份字段 ⇒ 外部可见响应 **不抛**
- **AND** **同一配对通道**上同时至多 1 笔在途被违反 ⇒ SHALL fail-loud
  （⚠️ 判据形式已由「壳同时持有多笔 outstanding」收敛为「**同一配对通道**上多笔」—— 收敛由 `ADR-X.18` D5 裁决，`ADR-X.20` 的 `## Status Update` 已登记该限定关系）
- **AND** 壳内 outstanding SHALL 暴露**两个独立槽**（请求通道 / 响应通道），每槽态 ∈ {空闲, 在途(期望句柄)}；同一壳 SHALL 可**同时**持有两槽在途
- **AND** 腿选择 SHALL 为**回声驱动**（⛔ 不得按时间序 / 最近 arm / 到达顺序猜测）；回声为 0 且两槽同时在途 ⇒ SHALL fail-loud（歧义）

#### Scenario: 方向违例 ⇒ fail-loud，且根因措辞正确

- **WHEN** `type == PKT_REQ` 的 Packet 进入响应解码
- **THEN** SHALL 抛 `TlmUnitBoundaryError`，消息 SHALL 含**单元装配路径**与**实际 type 名**
- **AND** `type == PKT_CREDIT_RETURN` / `PKT_STREAM_DATA` 的包到达边界 SHALL 抛且消息含「**非事务类型包**」
- **AND** ⛔ 该消息 SHALL **不得**是「缺失 payload」类**误导性**措辞
- **AND** 校验顺序 SHALL 为 **payload 存在性 → 方向类别 → 身份**（方向错的包 SHALL **不推进水位**）

#### Scenario: 出向响应 SHALL 打标 `PKT_RESP` 且保留 `cmd`

- **WHEN** 响应经出向路径离开单元
- **THEN** `Packet::type` SHALL 为 `PKT_RESP`（出向打标是**幂等规范化**）
- **AND** `Packet::cmd` SHALL **保留**（读事务 `CMD_READ` / 写事务 `CMD_WRITE`）
- **AND** 壳 SHALL 在**入向请求**时记住 `cmd` 并在出向时**还原**（响应方向的载体**无**读写标志字段 ⇒ 无法从载体取到读写语义）
- **AND** `clone_for_split()` 复制 `type` 后，上述结论 SHALL **仍成立**

#### Scenario: 方向校验与出向打标 SHALL 同批落地

- **WHEN** 实施入向方向校验
- **THEN** 出向响应打标 SHALL **同批**落地
- **AND** 理由 SHALL 记录：拆包 SHALL 复制方向字段 ⇒ 无打标则克隆出的响应**继承请求的方向** ⇒ **合法响应会被误判为违例**
- **AND** ⛔ 仅落其一 SHALL 被判红

### Requirement: tlm-unit-ledger-lifecycle

账本条目 SHALL 在事务**完成且无待收响应**后**真删**；「已完成 / 过期 / 未知」三态 SHALL 由单调水位 `next_issued_` 判别。

#### Scenario: TUK-06 —— 迟到响应不得被判孤儿

- **WHEN** 一笔事务已完成（条目已出账本），随后收到**同一 `handle`** 的迟到响应
- **THEN** 该响应 SHALL 被判为「已完成 / 过期」（`handle < next_issued_`）⇒ **不** fail-loud
- **AND** `handle >= next_issued_` 且不在账本 ⇒ SHALL 被判为「未知（孤儿）」⇒ fail-loud
- **AND** 账本 SHALL **不持有**裸 payload 指针（`tlm_generic_payload*` 无命中），跨 `PacketPool::release` 无 UAF
- **AND** 并发分配 / 登记 SHALL 无重复 `handle`、无账本撕裂（内部 `std::mutex`）

### Requirement: tlm-unit-bundle-identity-mapping

`Cache*Bundle` 的身份字段 SHALL 与 `TxnBlock` **逐项一致**（8 字段），且 SHALL **不含**事务级 fragment 字段。

#### Scenario: TUK-07 —— 字段映射与禁词

- **WHEN** 检查 `CacheReqBundle` / `CacheRespBundle` 的字段集
- **THEN** 字段 SHALL 为 `txn_handle`(64) / `parent_handle`(64) / `sibling_index`(8) / `sibling_total`(8) / `completion`(8) / `type_id`(8) / `payload_len`(16) / `flags`(8)
- **AND** `parent_id` / `fragment_id` / `fragment_total` SHALL **不存在**（注释除外）
- **AND** 拍语义字段 `first` / `last` SHALL **保留**（不得被判红）
- **AND** `to_block` / `from_block` 往返 SHALL 逐字段相等

#### Scenario: TUK-08 —— 窄字段路径不得承载全局 handle

- **WHEN** 检查其余 Bundle 族
- **THEN** `Cr*`(8-bit) / `Dma*`(32-bit tag) / `PcieTlpBundle`(32-bit `trans_id`) / `PcieDllp*` / `Dgpu*` SHALL **不出现** `txn_handle` / `parent_handle`
- **AND** CEP 本地事务命名空间（`kEvictTxnBase` 等）与全局 `handle` SHALL **并存且不冲突**（CEP 事务不被判孤儿）

### Requirement: tlm-unit-payload-metadata

载荷元数据（`type_id` / `len` / `flags`）SHALL 并入 `TxnBlock`，**不再有第二个 extension**；`type_id` SHALL 由**单一定义单元**的显式注册表分配。

#### Scenario: TUK-09 —— 容量边界与注册表判别力

- **WHEN** 越界值到达边界或注册表溢出
- **THEN** `type_id > 255` / `len > 65535` / `flags != 0`（Phase 1）SHALL fail-loud
- **AND** 第 **257** 个 `register_type` SHALL 抛异常（合法 id `0..255`）
- **AND** 同名注册两次 SHALL 返回同一 id，异名 SHALL 返回不同 id（排除「恒返回 0」）
- **AND** 全局注册在 `main` 之前完成后 SHALL **可见**（Meyers singleton，无 SIOF）
