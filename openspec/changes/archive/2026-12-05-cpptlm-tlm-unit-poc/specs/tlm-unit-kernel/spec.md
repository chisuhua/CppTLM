## MODIFIED Requirements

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
