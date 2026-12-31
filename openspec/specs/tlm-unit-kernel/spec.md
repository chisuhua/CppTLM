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

### Requirement: tlm-unit-event-time-determinism

`EventQueue` SHALL 以字典序 `(fire_time, phase_rank, stable_id, intra_id, seq)` 调度事件，且 `EV_DELIVERY(0) < EV_TICK(1)`；`stable_id` SHALL 为模块装配路径（根→叶 `.` 连接），`intra_id` SHALL 为单元内确定性序号（⛔ 插入序）；同一完整排序键 `(fire_time, phase_rank, stable_id, intra_id)` 出现两个在队列事件 SHALL fail-loud；无 `stable_id` 的匿名事件 SHALL NOT 参与同 `(fire_time, phase_rank)` 竞争（调度期 fail-loud）；`run()` 处理完事件 SHALL 释放 Event，且 `EventQueue` 析构 SHALL 释放全部未处理事件。

#### Scenario: TUK-10 —— 排序键确定性与插入序无关

- **WHEN** 同 `fire_time` / 同 `phase_rank` 下以不同插入顺序调度 `stable_id` 为 `b` / `a` / `c` 的事件，或同 `stable_id` 下不同 `intra_id`
- **THEN** 处理顺序 SHALL 按 `(stable_id, intra_id)` 字典序，与插入顺序无关
- **AND** 同 `fire_time` 下 `DELIVERY(0)` SHALL 先于 `TICK(1)`（即使 DELIVERY 事件 `stable_id` 字典序更大）
- **AND** 两次运行（含打乱 JSON `modules` 顺序）的事件序列 SHALL 逐项相等且 hash 相同

#### Scenario: TUK-11 —— 重复 key 与匿名竞争 SHALL fail-loud

- **WHEN** 对同一完整排序键 `(fire_time, phase_rank, stable_id, intra_id)` 调度第二个在队列事件
- **THEN** `EventQueue::schedule` SHALL 抛出异常，且失败事件 SHALL 被释放
- **AND** 空 `stable_id` 的匿名事件与同 `(fire_time, phase_rank)` 的任何其它事件竞争 SHALL 在调度期 fail-loud

#### Scenario: TUK-12 —— Event 生命周期闭环

- **WHEN** 事件被 `EventQueue::run` 处理完，或 `EventQueue` 析构时队列仍有未处理事件
- **THEN** 事件 SHALL 被释放（`run()` 后 `pending_count() == 0`；析构后无未释放事件）

### Requirement: tlm-unit-txn-runtime

TlmUnit 事务运行时（本地表/入口守卫/四角色账本/自发/多 outstanding/确定性） SHALL 满足以下场景约束（ADR-X.25 / doc20 §8 为契约真源）。

#### Scenario: TXN-RUNTIME-01 —— WHEN 转发方/终端收到 Late/Unknown/handle==0 请求，或 ingress 域入口收到 hand

- **WHEN** 转发方/终端收到 Late/Unknown/handle==0 请求，或 ingress 域入口收到 handle==0 请求，或同 handle 多入口冲突
- **THEN** 守卫只读：Late 排空不建账、Unknown 与角色 3/4 handle==0 fail-loud、ingress 自动分配登记；冲突预检先于 decode_external_request 且不污染账本

#### Scenario: TXN-RUNTIME-02 —— WHEN 单元自发事务、多 outstanding 乱序响应、复位/错误清理或 tick 遍历子模块

- **WHEN** 单元自发事务、多 outstanding 乱序响应、复位/错误清理或 tick 遍历子模块
- **THEN** 默认根身份与完成归属正确、账本与池回收基线；重复响应以本地墓碑 fail-loud、迟到响应排空不抛；tick 按实例名稳定顺序

### Requirement: tlm-unit-consistency

`TlmUnit::beginSelfTxn` SHALL 先校验 `type_id` 容量（>255 fail-loud）与 payload 类型已注册，再分配 handle；失败 SHALL 零副作用（不推进 `next_issued`、不写账本/本地表），`beginLocalTxn` 抛错 SHALL 回滚账本。`MemoryUnit` SHALL 对非法 `cmd` 与 `len` fail-loud、异常安全释包、`pending_` 先摘后发。单 outstanding 违例文案 SHALL 在 `tlm_unit_codec.hh` 单源定义（REQ/RSP 原文本不变）。

#### Scenario: CONSISTENCY-01 —— beginSelfTxn 校验顺序、零副作用与账本回滚（I5）

- **WHEN** 以未注册 `type_id`（独立进程探针）或 `type_id > 255`（主二进制）调用 `beginSelfTxn`；或以合法已注册 `type_id` 调用且 `beginLocalTxn` 因同 handle 冲突抛错；或运行参考模块/测试的 `beginSelfTxn` 路径
- **THEN** 未注册 `type_id` SHALL 在 `allocate_handle` 之前 fail-loud（消息含 `payload_type`），`next_issued()`、`ledger_size()` 与本地表条目数 SHALL 保持不变；`type_id > 255` SHALL fail-loud（消息含 `type_id > 255`）且同样零副作用；`beginLocalTxn` 抛错时 SHALL `tracker.remove(handle)` 回滚账本条目且不误删既有本地条目；参考模块与测试 SHALL 用 main 前非 inline 静态 registrar 取得的 id（⛔ 不得硬编码 1/7），同进程先 `[registry]` 后 `[x25-typical]` 与 `--order rand` 抽查 SHALL 通过

#### Scenario: CONSISTENCY-02 —— MemoryUnit fail-loud、异常安全与 pending_ 先摘后发（I6）

- **WHEN** `MemoryUnit` 收到 `cmd == CMD_INVALID`、`TxnBlock.len == 0` 或 `len > 8` 的请求；或延迟响应到期时 `in_->send(rsp)` 抛错后执行 `reset`
- **THEN** 非法 `cmd`/`len` SHALL 抛 `TlmUnitBoundaryError` 且入口 `PacketReleaseGuard` 接管请求包使 `PacketPool::current_usage()` 回基线；延迟响应 SHALL 先从 `pending_` 摘除再 `send` ⇒ `send` 抛错后 `pending_` 不保留已释放指针，`reset` 不 double-free 且池计数保持基线

#### Scenario: CONSISTENCY-03 —— 单 outstanding 文案单源（I7）

- **WHEN** `ShellOutstanding::begin` / `begin_response` 触发单 outstanding 违例，或壳 `tick()` 的单在途预检触发，或调用 `single_outstanding_message(true/false)`
- **THEN** REQ/RSP 文案 SHALL 由 `tlm_unit_codec.hh` 的 `single_outstanding_message` 单源产生且与既有文本逐字一致（`单 outstanding 违例：同一配对通道（REQ/RSP）上多笔在途（ADR-X.18 D5）`）；壳预检 SHALL 共用该单源；既有 A-30 / P5 AC-5 判据 SHALL 保持通过
